#pragma once
#include"lz4.h"
#include"MVP.h"
#include"upgraded_list.h"
#include"bimap.hpp"
#include"json.hpp"
//#include <cpr/cpr.h>
#include<array>
#include<cfloat>
#include<charconv>
#include<chrono>
#include<cmath>
#include<filesystem>
#include<fstream>
#include<memory>
#include<sstream>
#include"concurrency.h"//平台并发能力抽象：单线程平台定义 SMS_NO_THREADS 即可切换
#include<optional>
#include<stdexcept>
#include<string>
#include<system_error>
#include<unordered_map>
#include<unordered_set>
#if defined(__OHOS__)
// OHOS 的 libc++（clang 15）未提供 <source_location>；错误位置改由调用方消息描述。
#else
#include<source_location>
#endif
#include <stdexcept>
#include <cstring>
#include <numeric>
#include "ft2build.h"
#include FT_FREETYPE_H
#if !defined(__EMSCRIPTEN__)
#include<iconv.h>
#endif
#include<iostream>
#include<atomic>
#if defined(__EMSCRIPTEN__)
#if defined(SMS_WEB) && defined(SMS_WECHAT_GAME)
#error "SMS_WEB and SMS_WECHAT_GAME are mutually exclusive"
#endif
#if !defined(SMS_WEB) && !defined(SMS_WECHAT_GAME)
#error "Emscripten build must define SMS_WEB or SMS_WECHAT_GAME"
#endif
#endif
#if (defined(SMS_WEB) || defined(SMS_WECHAT_GAME)) && !defined(__EMSCRIPTEN__)
#error "SMS_WEB / SMS_WECHAT_GAME are only valid for Emscripten builds"
#endif
#ifdef _WIN32
#include"Windows.h"
bool region_inited=true;
counting_semaphore<3> region_init(3);
#define default_font GBK

#elif defined(__ANDROID__)
#include <game-activity/GameActivity.h>
#include <game-activity/native_app_glue/android_native_app_glue.h>
//#include <game-text-input/gamecommon.h>   // GameCommonInsetsType 定义
#include <android/rect.h>
#include <android/log.h>
#include <unistd.h>
#include "AndroidOut.h"
#include "AndroidJNIHelper.h"
#define LOGI(...) ((void)__android_log_print(ANDROID_LOG_INFO, "SMS3Dmap", __VA_ARGS__))
#define LOGE(...) ((void)__android_log_print(ANDROID_LOG_ERROR, "SMS3Dmap", __VA_ARGS__))
#define cout aout
#define printf LOGI
bool region_inited=false;
counting_semaphore<3> region_init(0);
struct android_app* g_app=nullptr;
JavaVM* g_javaVM=nullptr;
jobject g_activity=nullptr;
#define default_font UTF_8
#define WHEEL_DELTA 120

#elif defined(SMS_IOS) || defined(SMS_MACOS)
#include <unistd.h>
#include <cstdarg>
#include <cstdio>
#if defined(SMS_MACOS)
#include "MacBridge.h"
#else
#include "SMS3DBridge.h"
#endif
inline void ios_log(FILE* stream,const char* fmt,...) {
    va_list args;
    va_start(args,fmt);
    vfprintf(stream,fmt,args);
    va_end(args);
    fputc('\n',stream);
}
#define LOGI(...) ios_log(stdout,__VA_ARGS__)
#define LOGE(...) ios_log(stderr,__VA_ARGS__)
bool region_inited=false;
sms::semaphore<3> region_init(0);
#define default_font UTF_8
#define WHEEL_DELTA 120

#elif defined(__OHOS__)
#include <unistd.h>
#include <cstdarg>
#include <cstdio>
#include <ctime>
#include "ohos/ohos_log.h"
#include "ohos/clipboard.h"
// 与 Android 侧 LOGI/LOGE 的使用方式保持一致：printf 风格 -> vsnprintf -> hilog。
inline void ohos_log_printf(int level,const char* fmt,...) {
    char buffer[1024]={0};
    va_list args;
    va_start(args,fmt);
    vsnprintf(buffer,sizeof(buffer),fmt,args);
    va_end(args);
    if(level==0)SMS3D_LOGI("%{public}s",buffer);
    else SMS3D_LOGE("%{public}s",buffer);
}
#define LOGI(...) ohos_log_printf(0,__VA_ARGS__)
#define LOGE(...) ohos_log_printf(1,__VA_ARGS__)
#define printf LOGI
bool region_inited=false;
counting_semaphore<3> region_init(0);
#define default_font UTF_8
#define WHEEL_DELTA 120
#elif defined(__EMSCRIPTEN__)
// 网页端（Emscripten/WASM）：没有窗口系统与 EGL，画布与上下文由 JS 侧创建
#include <emscripten.h>
#define LOGI(...) printf(__VA_ARGS__)
#define LOGE(...) printf(__VA_ARGS__)
bool region_inited=false;
counting_semaphore<3> region_init(0);
#define default_font UTF_8
#define WHEEL_DELTA 120
#endif

/// @brief 纹理分类完成门闩：初始为 0，直到 LoadTextureArray() 填充完
///        cutout_block / translucent_block 后才放行区块计算（merge_faces）。
/// @note 不能复用 region_init：它在 Windows 上初始值为 3（永不阻塞），无法保证
///       纹理先于区块计算就绪，故必须单独设一道门闩。
sms::semaphore<1> textures_ready{0};
/// @brief 防止 LoadTextureArray() 被重复调用时重复 release 导致计数溢出。
std::atomic<bool> textures_classified{false};

using namespace std;
using namespace chrono;
using json=nlohmann::json;
namespace fs=filesystem;

enum class Facing:uint8_t {
    Down=0,
    Up=1,
    North=2,
    South=3,
    West=4,
    East=5,
    COUNT
};
Facing& operator++(Facing& a,int) {
    if(a==Facing::COUNT)throw out_of_range("错误：Facing溢出");
    a=Facing(uint8_t(a)+1);
    return a;
}
enum class BlockType:uint16_t { //<方块类型>
    air=0,
    unknown=1,
    cube,
    brick,
    glass,
    gray_brick,
    grass_block,
    black_glass_pane,
    red_and_yellow_brick,
    stairs,
    marble,
    polished_andesite,
    smooth_stone_slab,
    water,
    polished_deepslate_slab,
    brown_block,yellow_block,green_block,blue_block,white_block,
    ceiling,
    acacia_leaves,jungle_leaves,spruce_leaves,
    acacia_log,
    white_concrete_powder,
    light_blue_terracotta,
    calcite,
    red_block,
    gray_concrete_powder,
    green_wool,
    blue_terracotta,
    polished_granite,
    andesite,
    polished_andesite_slab,
    polished_andesite_stairs,
    brick_wall,
    granite_stairs,
    smooth_stone,
    red_terracotta,
    prismarine,
    polished_diorite,
    polished_diorite_slab,
    oak_log,
    oak_leaves,
    planks,
    cyan_stained_glass,
    scaffolding,
    lime_concrete,
    bookshelf,
    pink_concrete,
    iron_block,
    quartz_pillar,
    brown_carpet,
    light_gray_carpet,
    red_carpet,
    lime_carpet,
    oak_stairs,
    smooth_quartz_stairs,
    oak_fence,
    spruce_fence,
    acacia_fence,
    white_carpet,
    cyan_carpet,
    light_gray_concrete,
    light_gray_wool,
    light_blue_concrete,
    gray_stained_glass,
    COUNT//方块总数（必须放在最后）
};

inline bimap<BlockType,string> block_map={
    {BlockType::air,"空气"},
    {BlockType::unknown,"未知方块"},
    {BlockType::cube,"立方体"},
    {BlockType::brick,"红砖块"},
    {BlockType::glass,"玻璃"},
    {BlockType::gray_brick,"灰色砖块"},
    {BlockType::grass_block,"草方块"},
    {BlockType::black_glass_pane,"黑框玻璃板"},
    {BlockType::red_and_yellow_brick,"红黄砖块"},
    {BlockType::stairs,"楼梯"},
    {BlockType::marble,"大理石"},
    {BlockType::polished_andesite,"磨制安山岩"},
    {BlockType::smooth_stone_slab,"平滑石头台阶"},
    {BlockType::water,"水"},
    {BlockType::polished_deepslate_slab,"磨制深板岩台阶"},
    {BlockType::brown_block,"棕色方块"},
    {BlockType::yellow_block,"黄色方块"},
    {BlockType::green_block,"绿色方块"},
    {BlockType::blue_block,"蓝色方块"},
    {BlockType::white_block,"白色方块"},
    {BlockType::ceiling,"天花板"},
    {BlockType::acacia_leaves,"金合欢树叶"},
    {BlockType::jungle_leaves,"丛林树叶"},
    {BlockType::spruce_leaves,"云杉树叶"},
    {BlockType::acacia_log,"金合欢原木"},
    {BlockType::white_concrete_powder,"白色混凝土粉末"},
    {BlockType::light_blue_terracotta,"淡蓝色陶瓦"},
    {BlockType::calcite,"方解石"},
    {BlockType::red_block,"红色方块"},
    {BlockType::gray_concrete_powder,"灰色混凝土粉末"},
    {BlockType::green_wool,"绿色羊毛"},
    {BlockType::blue_terracotta,"蓝色陶瓦"},
    {BlockType::polished_granite,"磨制花岗岩"},
    {BlockType::andesite,"安山岩"},
    {BlockType::polished_andesite_slab,"磨制安山岩台阶"},
    {BlockType::polished_andesite_stairs,"磨制安山岩楼梯"},
    {BlockType::brick_wall,"红砖墙"},
    {BlockType::granite_stairs,"花岗岩楼梯"},
    {BlockType::smooth_stone,"平滑石头"},
    {BlockType::red_terracotta,"红色陶瓦"},
    {BlockType::prismarine,"海晶石"},
    {BlockType::polished_diorite,"磨制闪长岩"},
    {BlockType::polished_diorite_slab,"磨制闪长岩台阶"},
    {BlockType::oak_log,"橡木原木"},
    {BlockType::oak_leaves,"橡木树叶"},
    {BlockType::planks,"木板"},
    {BlockType::cyan_stained_glass,"青色染色玻璃"},
    {BlockType::scaffolding,"脚手架"},
    {BlockType::lime_concrete,"黄绿色混凝土"},
    {BlockType::bookshelf,"书架"},
    {BlockType::pink_concrete,"粉红色混凝土"},
    {BlockType::iron_block,"铁块"},
    {BlockType::quartz_pillar,"石英柱"},
    {BlockType::brown_carpet,"棕色地毯"},
    {BlockType::light_gray_carpet,"淡灰色地毯"},
    {BlockType::red_carpet,"红色地毯"},
    {BlockType::lime_carpet,"黄绿色地毯"},
    {BlockType::oak_stairs,"橡木楼梯"},
    {BlockType::smooth_quartz_stairs,"平滑石英楼梯"},
    {BlockType::oak_fence,"橡木栅栏"},
    {BlockType::spruce_fence,"云杉木栅栏"},
    {BlockType::acacia_fence,"金合欢木栅栏"},
    {BlockType::white_carpet,"白色地毯"},
    {BlockType::cyan_carpet,"青色地毯"},
    {BlockType::light_gray_concrete,"淡灰色混凝土"},
    {BlockType::light_gray_wool,"淡灰色羊毛"},
    {BlockType::light_blue_concrete,"淡蓝色混凝土"},
    {BlockType::gray_stained_glass,"灰色染色玻璃"},
};
string to_str(BlockType type) {
    if(block_map.contains(type))return block_map[type];
    throw out_of_range("不存在的方块种类");
}
BlockType& operator++(BlockType& a,int) {
    if(a==BlockType::COUNT)throw out_of_range("错误：BlockType溢出");
    a=BlockType(uint16_t(a)+1);
    return a;
}
//#define performance_wait//由于性能问题，需要限制实例方块的数量
#ifndef performance_wait
#define performance_wait_manager ,BlockType::polished_deepslate_slab
#else
#define performance_wait_manager
#endif
// 用于走 Box 拆解面合并的不规则方块（如楼梯、半砖）
unordered_set<BlockType>entity_block={BlockType::stairs,BlockType::smooth_stone_slab performance_wait_manager};
// cutout_block / translucent_block 由 LoadTextureArray() 扫描纹理 alpha 自动填充
// （见 renderAPI.h 的 ClassifyAlpha）：仅含 0/255 且有透明像素 → cutout；含中间值 → translucent
unordered_set<BlockType>cutout_block;
unordered_set<BlockType>translucent_block;

unordered_set<BlockType>clear_block={BlockType::air performance_wait_manager};//为了兼容新方块写入器，暂保留此处，但不再使用

/// @brief 判断方块是否"非不透明"，即不遮挡相邻方块的面
/// @param type 待判断的方块类型
/// @return true 表示该方块不遮挡相邻面
/// @note 必须包含 air：空气邻居不能被当作遮挡，否则所有暴露在空气中的外露面
///       都会被剔除，导致整个世界渲染为空。
inline bool is_clear_block(BlockType type){
    return type==BlockType::air
        ||cutout_block.contains(type)
        ||translucent_block.contains(type);
}

// ============================ 导航方块规则 ============================
// 不可行走方块：站在这种方块上不合法（水、树叶等），寻路时不会作为落脚点
unordered_set<BlockType> nav_unwalkable_blocks;
// 方块权重：行走在该方块上时附加到移动代价上的数值（默认 1 表示不改变原有代价）
unordered_map<BlockType,float> nav_block_weights;
// 权重调色板：下标 0 恒为默认权重 1，其余为出现过的非默认权重
vector<float> nav_weight_palette{1.0f};
// 方块类型 -> 调色板下标（0 表示默认权重）
unordered_map<BlockType,uint8_t> nav_weight_class;

inline float nav_block_weight(BlockType type){
    auto it=nav_block_weights.find(type);
    return it==nav_block_weights.end()?1.0f:it->second;
}
inline bool nav_is_unwalkable(BlockType type){
    return nav_unwalkable_blocks.contains(type);
}
inline uint8_t nav_weight_class_of(BlockType type){
    auto it=nav_weight_class.find(type);
    return it==nav_weight_class.end()?uint8_t(0):it->second;
}

/// 按中文名建立不可行走方块与方块权重表（在 Init() 中调用）
inline void init_nav_block_rules(){
    nav_unwalkable_blocks.clear();
    nav_block_weights.clear();
    nav_weight_class.clear();
    nav_weight_palette.assign(1,1.0f);
    for(BlockType type=BlockType::air;type!=BlockType::COUNT;type++){//BlockType 只定义了后缀自增
        string name;
        try{ name=to_str(type); }
        catch(...){ continue; }
        // 不可行走：水、名字里带“树叶”的方块
        if(name=="水"||name.find("树叶")!=string::npos)
            nav_unwalkable_blocks.insert(type);
        // 方块权重：草方块 5，其余保持默认 1（与原来一致）
        float weight=1.0f;
        if(name=="草方块")weight=5.0f;
        if(weight==1.0f)continue;
        nav_block_weights[type]=weight;
        uint8_t cls=0;
        for(size_t i=1;i<nav_weight_palette.size();++i)
            if(nav_weight_palette[i]==weight){ cls=uint8_t(i); break; }
        if(cls==0){
            if(nav_weight_palette.size()<16){
                nav_weight_palette.push_back(weight);
                cls=uint8_t(nav_weight_palette.size()-1);
            }
        }
        if(cls)nav_weight_class[type]=cls;
    }
}
enum class gamemode {
    visitor,
    creative,
    spectator
};

struct Block{//<方块ID，方块特殊值>
    BlockType type=BlockType::air;
    uint8_t sv=0;
    Block()=default;
	Block(BlockType type,uint8_t sv=0):type(type),sv(sv){}
	bool operator==(const Block& other)const{return type==other.type&&sv==other.sv;}
};
using Chunk=array<array<array<Block,16>,128>,16>;

inline int first_run;//程序于下载后初始化程度。0->首次运行，1->区块文件已从assets中加载
inline string g_path;//可写数据目录，Windows中为空，表示相对路径
inline string g_epath;//用户配置、点位与日志目录
inline string g_bundle_path;//iOS 只读资源包目录，其他平台为空
inline const int max_chunks_size=512;//内存中最大区块数
inline const int max_chunk_size=256;
inline const string chunk_extension=".cck";//区块文件扩展名
inline const float fovy=80;//视野角度
inline const int Ydelta=63;
inline const int max_Y=127-Ydelta;//世界最高高度
#ifdef mobile_debug
inline int window_width=2800/4;
inline int window_height=1280/4;
#else
inline int window_width=800;
inline int window_height=600;
#endif
inline float aspect=float(window_width)/window_height;//宽高比
inline int view_distance=15;//渲染距离
inline float speed=6.0;
inline float sight_height=1.62;//视点高度
inline float player_height=1.8;//玩家高度
inline vec3 world_spawn={289,-53,268};//世界出生点
inline const string GameVersion="0.5.0.0";
inline array<u8ivec4,size_t(BlockType::COUNT)>block_top_average_color;//方块顶面平均颜色（用于小地图）
/// <summary>
/// 已成功从 assets 同步到本地存储的数据版本。
/// 与 GameVersion 严格区分：GameVersion 表示当前程序版本，
/// 本变量表示本地数据实际同步完成时的那个版本，只在解压全部成功后更新，
/// 避免解压中途失败却被 save() 抢先写成新版本号、导致下次启动不再重试。
/// </summary>
inline string data_version;
inline int GLES_minor_version;
#define SPEED min<float>(speed/FPS.get()*(1+player[Effect::speed]*0.2/*每级速度效果提供20%速度加成*/),100)
inline size_t auto_walk_index=0;//自动行走当前目标节点下标（只增不减，避免进度抖动导致来回横跳）
fs::path Path(string p){ return fs::path(g_path)/fs::path(p); }
fs::path ePath(string p){ return fs::path(g_epath)/fs::path(p); }

// ==================== 移动端定位（Android LocationManager / iOS CoreLocation） ====================
struct Gps_Fix{
    bool ready=false;
    double lat=0.0,lng=0.0;
    double accuracy=1e9;//米
};
inline Gps_Fix gps_fix;

#if defined(SMS_WEB)
// 网页端异步导入（剪贴板 / 文件选择）的结果缓冲区：
// JS 读取完成后调用导出的 web_import_result() 写入，C++ 在设置页轮询消费。
inline string webImportText;
inline bool webImportReady=false;
inline bool webImportOk=false;
#endif

inline void gps_poll(){
#if defined(__ANDROID__)
    static bool started=false;
    if(!started){ started=true; callAndroid<bool>("startLocationUpdates"); }
    static auto last=chrono::steady_clock::now()-chrono::seconds(10);
    const auto now=chrono::steady_clock::now();
    if(now-last<chrono::milliseconds(500))return;
    last=now;
    Gps_Fix f;
    f.ready=callAndroid<bool>("hasLocation");
    if(f.ready){
        f.lat=callAndroid<double>("getLatitude");
        f.lng=callAndroid<double>("getLongitude");
        f.accuracy=double(callAndroid<float>("getAccuracy"));
    }
    gps_fix=f;
#elif defined(SMS_IOS) || defined(SMS_MACOS)
    static bool started=false;
    if(!started){
        started=true;
        SMS3DStartLocationUpdates();
    }
    Gps_Fix f;
    f.ready=SMS3DLocationReady();
    if(f.ready){
        f.lat=SMS3DLocationLatitude();
        f.lng=SMS3DLocationLongitude();
        f.accuracy=SMS3DLocationAccuracy();
    }
    gps_fix=f;
#elif defined(__EMSCRIPTEN__)
#if defined(SMS_WECHAT_GAME)
    // 微信小游戏：定位由 JS 侧（wx.getLocation / onLocationChange）获取，这里只做节流读取
    static bool started=false;
    if(!started){
        started=true;
        EM_ASM({ if(typeof Module!=='undefined'&&Module.wxStartLocation)Module.wxStartLocation(); });
    }
#elif defined(SMS_WEB)
    // 网页端：定位由 JS 侧（navigator.geolocation）获取；授权请求在用户点击“定位”时发起，
    // 这里只做节流读取，避免页面一打开就弹出定位授权。
#endif
    static auto last=chrono::steady_clock::now()-chrono::seconds(10);
    const auto now=chrono::steady_clock::now();
    if(now-last<chrono::milliseconds(500))return;
    last=now;
    Gps_Fix f;
    f.ready=EM_ASM_INT({ return (typeof Module!=='undefined'&&Module.wxLoc&&Module.wxLoc.ready)?1:0; });
    if(f.ready){
        f.lat=EM_ASM_DOUBLE({ return (typeof Module!=='undefined'&&Module.wxLoc)?Module.wxLoc.lat:0.0; });
        f.lng=EM_ASM_DOUBLE({ return (typeof Module!=='undefined'&&Module.wxLoc)?Module.wxLoc.lng:0.0; });
        f.accuracy=EM_ASM_DOUBLE({ return (typeof Module!=='undefined'&&Module.wxLoc)?Module.wxLoc.accuracy:1e9; });
    }
    gps_fix=f;
#endif
}

// ==================== 经纬度 -> 软件坐标 锚点映射 ====================
struct Geo_Anchor{ double lat=0.0,lng=0.0; float x=0.0f,z=0.0f; };
inline vector<Geo_Anchor> geo_anchors;
inline optional<ivec3> geo_pending_teleport;//定位确认后待传送的目标
inline bool preview_free_camera=false;//自由相机是否由搜索页“预览”临时开启（进入搜索页时只回收这种）

inline string geo_anchor_file(){ return ePath("location_anchors.json").string(); }

inline void geo_anchors_load(){
    geo_anchors.clear();
    const string p=geo_anchor_file();
    if(!fs::exists(p))return;
    try{
        ifstream in(p);
        json j; in>>j;
        if(!j.is_array())return;
        for(auto& it:j)
            geo_anchors.push_back({it.value("lat",0.0),it.value("lng",0.0),
                it.value("x",0.0f),it.value("z",0.0f)});
    }catch(...){}
}

inline bool geo_anchors_append(double lat,double lng,float x,float z){
    geo_anchors.push_back({lat,lng,x,z});
    try{
        json j=json::array();
        for(auto& a:geo_anchors)
            j.push_back(json{{"lat",a.lat},{"lng",a.lng},{"x",a.x},{"z",a.z}});
        ofstream out(geo_anchor_file());
        if(!out)return false;
        out<<j.dump(4);
        return true;
    }catch(...){ return false; }
}

/// 用附近锚点做局部仿射（>=3）或相似（2）或 1:1 平移（1）映射
inline bool geo_to_world(double lat,double lng,float& ox,float& oz){
    const size_t n=geo_anchors.size();
    if(n==0)return false;
    const double kLat=111320.0;
    const double kLng=111320.0*cos(lat*M_PI/180.0);
    auto east=[&](const Geo_Anchor& a){ return (a.lng-lng)*kLng; };
    auto north=[&](const Geo_Anchor& a){ return (a.lat-lat)*kLat; };

    if(n>=3){
        vector<size_t> idx(n); iota(idx.begin(),idx.end(),0);
        sort(idx.begin(),idx.end(),[&](size_t i,size_t j){
            const double ei=east(geo_anchors[i]),ni=north(geo_anchors[i]);
            const double ej=east(geo_anchors[j]),nj=north(geo_anchors[j]);
            return ei*ei+ni*ni<ej*ej+nj*nj;});
        const size_t k=min<size_t>(idx.size(),8);
        double S[3][3]={},Bx[3]={},Bz[3]={};
        for(size_t t=0;t<k;t++){
            const Geo_Anchor& a=geo_anchors[idx[t]];
            const double r[3]={east(a),north(a),1.0};
            for(int i=0;i<3;i++){
                for(int j=0;j<3;j++)S[i][j]+=r[i]*r[j];
                Bx[i]+=r[i]*a.x; Bz[i]+=r[i]*a.z;
            }
        }
        auto solve=[&](double M[3][3],double B[3],double out[3])->bool{
            double A[3][4];
            for(int i=0;i<3;i++){ for(int j=0;j<3;j++)A[i][j]=M[i][j]; A[i][3]=B[i]; }
            for(int i=0;i<3;i++){
                int p=i; for(int r=i+1;r<3;r++) if(fabs(A[r][i])>fabs(A[p][i]))p=r;
                if(fabs(A[p][i])<1e-9)return false;
                if(p!=i)for(int j=0;j<4;j++)swap(A[i][j],A[p][j]);
                for(int r=0;r<3;r++){ if(r==i)continue; const double f=A[r][i]/A[i][i]; for(int j=i;j<4;j++)A[r][j]-=f*A[i][j]; }
            }
            for(int i=0;i<3;i++)out[i]=A[i][3]/A[i][i];
            return true;
        };
        double sx[3],sz[3];
        if(solve(S,Bx,sx)&&solve(S,Bz,sz)){ ox=float(sx[2]); oz=float(sz[2]); return true; }
    }
    if(n>=2){
        const Geo_Anchor& a=geo_anchors[0];
        const Geo_Anchor& b=geo_anchors[1];
        const double p0e=east(a),p0n=north(a);
        const double dE=east(b)-p0e,dN=north(b)-p0n;
        const double den=dE*dE+dN*dN;
        if(den>1e-6){
            // 相似变换：p=(E,N) 对应 q=(x,-z)（屏幕 y 向上、世界 z 向下）
            const double qx0=a.x,qy0=-a.z,qx1=b.x,qy1=-b.z;
            const double dqx=qx1-qx0,dqy=qy1-qy0;
            const double wr=(dqx*dE+dqy*dN)/den;// w = (dqx + i*dqy)/(dE + i*dN)
            const double wi=(dqy*dE-dqx*dN)/den;
            const double zr=-p0e,zi=-p0n;
            const double qr=qx0+(wr*zr-wi*zi);
            const double qi=qy0+(wr*zi+wi*zr);
            ox=float(qr); oz=float(-qi);
            return true;
        }
    }
    {
        const Geo_Anchor& a=geo_anchors[0];
        ox=a.x+float(east(a));
        oz=a.z-float(north(a));
        return true;
    }
}
void renderFrame(bool interact=true);
#ifdef NO_RENDER
void renderFrame(bool interact){}
#endif

inline void Log(const string& message){
    ofstream fout(ePath("log.txt"),ios::app);
#if defined(__OHOS__) || defined(SMS_IOS) || defined(SMS_MACOS)
    // 移动平台 libc++ 的 std::format 支持不一致，统一使用 C 时间格式化。
    const chrono::system_clock::time_point now=chrono::system_clock::now();
    const time_t seconds=chrono::system_clock::to_time_t(now);
    tm local_time{};
    localtime_r(&seconds,&local_time);
    char time_buffer[32]={0};
    strftime(time_buffer,sizeof(time_buffer),"%Y-%m-%d %H:%M:%S",&local_time);
    fout<<time_buffer<<' ';
#else
    fout<<format("{:%Y-%m-%d %H:%M:%S} ",chrono::system_clock::now());//添加时间
#endif
    fout<<message<<endl;
}
class FPS_struct {
private:
    int Count=0;float fps=60;
    chrono::high_resolution_clock::time_point lastTime=chrono::high_resolution_clock::now();
public:
    void count() {
        Count++;
        auto currentTime=chrono::high_resolution_clock::now();
        float deltaTime=chrono::duration<float>(currentTime-lastTime).count();
        if(deltaTime>=0.2f) {
            fps=max<float>(Count/deltaTime,1);
            Count=0;
            lastTime=currentTime;
        }
    }
    float get()const {
        return fps;
    }
}; inline FPS_struct FPS;
inline bool in_rect(ivec2 dot,ivec2 pos,int width,int height){
    return pos.x-width/2<=dot.x&&dot.x<=pos.x+width/2
        &&pos.y-height/2<=dot.y&&dot.y<=pos.y+height/2;
}
inline bool in_rounded_rectangle(ivec2  dot,ivec2 pos,int width,int height,int r){
    //if(r==0)
    return in_rect(dot,pos,width,height);
}
//判断a是否在[left,right]区间内
template<typename T>
inline constexpr bool contains(const T& a,const T& left,const T& right){
    return left<=a&&a<=right;
}

template<class X>// 将基础算术类型映射为 double，其他类型保持原样
using normalize_t=conditional_t<
    is_arithmetic_v<remove_cvref_t<X>>,
    double,remove_cvref_t<X>
>;

//线性映射
template<typename T>
inline constexpr auto linear_map(double n,double l1,double r1,T l2,T r2){
    auto L2=normalize_t<T>(l2),R2=normalize_t<T>(r2);
    return r1==l1?L2:(n-l1)*(R2-L2)/(r1-l1)+L2;
}

inline int to_sign(bool y){ return y?1:-1; }

enum Encoding{//编码方案
    UTF_8,GBK,UTF_16,UTF_32
};
inline string to_str(Encoding encoding){
    switch(encoding){
    case UTF_8:return "UTF-8";
    case GBK:return "GBK";
    case UTF_16:return "UTF-16LE";
    case UTF_32:return "UTF-32LE";
	default: throw out_of_range("不存在的编码方案");
    }
}
#if defined(__EMSCRIPTEN__)
// ============================================================================
// 网页端没有 iconv 系统库。本平台默认编码是 UTF-8，
// 业务上只需要 "UTF-8" <-> "UTF-32LE" 的无状态转换，这里直接实现，
// 从而完全去掉对 iconv 的依赖（UTF-16 仅 Windows 输入法使用，wasm 不会走到）。
// ============================================================================
inline uint32_t web_utf8_decode_one(const string& s,size_t& i){
    const unsigned char c=static_cast<unsigned char>(s[i]);
    if(c<0x80){ ++i; return c; }
    int extra=0; uint32_t cp=0;
    if((c&0xE0)==0xC0){ extra=1; cp=c&0x1Fu; }
    else if((c&0xF0)==0xE0){ extra=2; cp=c&0x0Fu; }
    else if((c&0xF8)==0xF0){ extra=3; cp=c&0x07u; }
    else throw runtime_error("UTF-8 非法字节序列");
    if(i+size_t(extra)>=s.size())throw runtime_error("UTF-8 输入不完整");
    for(int k=1;k<=extra;++k){
        const unsigned char cc=static_cast<unsigned char>(s[i+k]);
        if((cc&0xC0)!=0x80)throw runtime_error("UTF-8 非法字节序列");
        cp=(cp<<6)|(cc&0x3Fu);
    }
    i+=size_t(extra)+1;
    return cp;
}
inline void web_utf8_encode_one(uint32_t cp,string& out){
    if(cp<0x80)out.push_back(static_cast<char>(cp));
    else if(cp<0x800){
        out.push_back(static_cast<char>(0xC0|(cp>>6)));
        out.push_back(static_cast<char>(0x80|(cp&0x3F)));
    }else if(cp<0x10000){
        out.push_back(static_cast<char>(0xE0|(cp>>12)));
        out.push_back(static_cast<char>(0x80|((cp>>6)&0x3F)));
        out.push_back(static_cast<char>(0x80|(cp&0x3F)));
    }else{
        out.push_back(static_cast<char>(0xF0|(cp>>18)));
        out.push_back(static_cast<char>(0x80|((cp>>12)&0x3F)));
        out.push_back(static_cast<char>(0x80|((cp>>6)&0x3F)));
        out.push_back(static_cast<char>(0x80|(cp&0x3F)));
    }
}
inline string web_convert_encoding(const string& input,const char* from_enc,const char* to_enc){
    const string from=from_enc,to=to_enc;
    const bool from32=from=="UTF-32LE"||from=="UTF-32";
    const bool to32=to=="UTF-32LE"||to=="UTF-32";
    if(from32){
        string out; out.reserve(input.size());
        for(size_t i=0;i+3<input.size();i+=4){
            const uint32_t cp=uint32_t(uint8_t(input[i]))
                |(uint32_t(uint8_t(input[i+1]))<<8)
                |(uint32_t(uint8_t(input[i+2]))<<16)
                |(uint32_t(uint8_t(input[i+3]))<<24);
            web_utf8_encode_one(cp,out);
        }
        return out;
    }
    if(to32){
        string out; out.reserve(input.size()*2);
        size_t i=0;
        while(i<input.size()){
            const uint32_t cp=web_utf8_decode_one(input,i);
            out.push_back(static_cast<char>(cp&0xFF));
            out.push_back(static_cast<char>((cp>>8)&0xFF));
            out.push_back(static_cast<char>((cp>>16)&0xFF));
            out.push_back(static_cast<char>((cp>>24)&0xFF));
        }
        return out;
    }
    throw runtime_error(string("web: 不支持的编码转换 ")+from+" -> "+to);
}
#endif

inline string convert_encoding(const string& input,const char* from_enc,const char* to_enc) {
    if(input.empty()) return {};
    if(string(from_enc)==string(to_enc))return input;
#if defined(__EMSCRIPTEN__)
    return web_convert_encoding(input,from_enc,to_enc);
#else
    iconv_t cd=iconv_open(to_enc,from_enc);
    if(cd==(iconv_t)-1) {
        throw runtime_error("iconv_open failed: "+string(from_enc)+" -> "+string(to_enc));
    }

    // 调用 iconv 前必须清零 errno，避免上一次调用的残留值干扰判断
    errno=0;

    // 输入缓冲区（iconv 可能会修改指针，但不会修改内容，因此 const_cast 安全）
    const char* in_buf=input.data();
    size_t in_bytes_left=input.size();

    // 初始输出缓冲区大小（取输入大小的 2 倍 + 32，至少 64 字节）
    size_t out_buf_size=max(input.size()*2+32,size_t(64));
    vector<char> out_buf(out_buf_size);
    char* out_ptr=out_buf.data();
    size_t out_bytes_left=out_buf_size;

    // 循环转换，处理输出缓冲区不足的情况
    while(in_bytes_left>0) {

#ifndef ICONV_CONST
#   ifdef _WIN32
#       define ICONV_CONST const
#   elif defined(__ANDROID__) || defined(__OHOS__) || defined(SMS_IOS) || defined(SMS_MACOS)
#       define ICONV_CONST
#   endif
#endif

        size_t last_in=in_bytes_left;
        size_t last_out=out_bytes_left;
        size_t ret=iconv(cd,(ICONV_CONST char**)&in_buf,&in_bytes_left,&out_ptr,&out_bytes_left);

        if(ret!=(size_t)-1) continue;                       // 成功推进

        if(errno==EILSEQ) { iconv_close(cd); throw runtime_error("iconv: 非法字节序列"); }
        if(errno==EINVAL) { iconv_close(cd); throw runtime_error("iconv: 输入不完整"); }

        if(errno==E2BIG||out_bytes_left<8){               // E2BIG：errno 可靠或数值兜底
            size_t current_pos=out_ptr-out_buf.data();
            out_buf_size*=2;
            out_buf.resize(out_buf_size);
            out_ptr=out_buf.data()+current_pos;
            out_bytes_left=out_buf_size-current_pos;
            continue;
        }

        // errno 被 CRT 隔离时兜底：用“输入是否推进”判断
        if(in_bytes_left==last_in&&out_bytes_left==last_out){
            iconv_close(cd);
            throw runtime_error("iconv conversion failed: "+system_category().message(errno));
        }
        // 有推进就继续
    }

    // 刷新转换器状态（某些编码需要结尾处理）
    while(true) {
        size_t ret=iconv(cd,nullptr,nullptr,&out_ptr,&out_bytes_left);
        if(ret!=(size_t)-1) break;                          // 刷新完成

        if(errno==E2BIG||out_bytes_left<8){               // 缓冲区不足，扩容重试
            size_t current_pos=out_ptr-out_buf.data();
            out_buf_size*=2;
            out_buf.resize(out_buf_size);
            out_ptr=out_buf.data()+current_pos;
            out_bytes_left=out_buf_size-current_pos;
            continue;
        }
        // 本项目所有编码（UTF-8/GBK/UTF-16LE/UTF-32LE）均为无状态编码，
        // 刷新阶段不会产生输出，到这里即视为完成。
        // 既避开了 Windows 上 errno 被 CRT 隔离误判的风险，也保留了对 E2BIG 的兜底。
        break;
    }
    iconv_close(cd);

    // 提取最终转换结果
    size_t final_size=out_ptr-out_buf.data();
    return string(out_buf.data(),final_size);
#endif
}

template<typename T>
concept available_string=is_same_v<T,string>||is_same_v<T,u32string>||is_same_v<T,u16string>||is_same_v<T,wstring>||is_same_v<T,u8string>;

/// <summary>
/// 字符串编码转换。如需指定返回类型，请使用 convert_encoding<outT>(input,from,to) 的形式调用
/// </summary>
/// <typeparam name="outT">返回值类型，默认为string</typeparam>
/// <typeparam name="inT">输入值类型，无需手动指定</typeparam>
/// <param name="input">输入字符串</param>
/// <param name="from">源编码</param>
/// <param name="to">目标编码</param>
/// <returns>转换后的字符串</returns>
template<available_string outT=string,available_string inT>
outT convert_encoding(const inT& input,Encoding from,Encoding to=default_font){
    unique_ptr<string>owned;
    const string* content;//const修饰string而不是content
    if constexpr(is_same_v<inT,string>){
        if(from==UTF_8&&input.size()>=3&&//去掉BOM，否则会有乱码
            static_cast<uint8_t>(input[0])==0xEF&&
            static_cast<uint8_t>(input[1])==0xBB&&
            static_cast<uint8_t>(input[2])==0xBF){
            owned=make_unique<string>(input.substr(3));
            content=owned.get();
        }
        else content=&input;
    }
    else{
        owned=make_unique<string>(reinterpret_cast<const char*>(input.data()),input.size()*sizeof(typename inT::value_type));
        content=owned.get();
    }
    string result=convert_encoding(*content,to_str(from).c_str(),to_str(to).c_str());
    if constexpr(is_same_v<outT,string>)return result;
    else return outT(reinterpret_cast<const typename outT::value_type*>(result.data()),result.size()/sizeof(typename outT::value_type));
}

//缓动函数：三次贝塞尔曲线
class Cubic_Bezier {
private:
    double x1,y1; // 第一个控制点 P1
    double x2,y2; // 第二个控制点 P2
    steady_clock::time_point start=steady_clock::now();
    double time=0;//滑动时长

    // 计算贝塞尔曲线 x 分量：x(t)
    double sampleX(double t) const {
        double mt=1.0-t;
        return 3.0*mt*mt*t*x1+3.0*mt*t*t*x2+t*t*t;
    }

    // 计算贝塞尔曲线 y 分量：y(t)
    double sampleY(double t) const {
        double mt=1.0-t;
        return 3.0*mt*mt*t*y1+3.0*mt*t*t*y2+t*t*t;
    }

    // 计算 x(t) 对 t 的导数
    double sampleDX(double t) const {
        double mt=1.0-t;
        return 3.0*mt*mt*x1+6.0*mt*t*(x2-x1)+3.0*t*t*(1.0-x2);
    }

    // 牛顿迭代求 t，使 x(t)=x
    double solveT(double x) const {
        constexpr int kMaxIter=8;
        constexpr double kEps=1e-9;
        constexpr double kMinDer=1e-12;

        double t=x;
        for(int i=0;i<kMaxIter;++i){
            double dx=sampleX(t)-x;
            if(abs(dx)<kEps) break;
            double d=sampleDX(t);
            if(abs(d)<kMinDer) break;
            t=clamp(t-dx/d,0.0,1.0);
        }
        return t;
    }
    void set(double x1,double y1,double x2,double y2){
        this->x1=clamp(x1,0.0,1.0);
        this->x2=clamp(x2,0.0,1.0);
        this->y1=y1;
        this->y2=y2;
    }
public:
    inline static array<double,4>linear={0,0,1,1},//线性缓动
        ease={0.25,0.1,0.25,1},//标准缓动
        ease_in={0.42,0,1,1},//缓入：慢开始，快结束
        ease_out={0,0,0.58,1},//缓出：快开始，慢结束
        ease_inout={0.42,0,0.58,1},//慢-快-慢，比ease重
        standard={0.2,0.0,0.0,1.0};//（最常用）标准缓动曲线，类似ease，但更快

    //设置控制点并开始动画计时。其中P同CSS cubic-bezier(x1,y1,x2,y2)（可用类内的预设），time为缓动时长
    void set(array<double,4>P=standard,double time=0.5){
        set(P[0],P[1],P[2],P[3]);
        this->time=time;
        start=steady_clock::now();
    }


    //"除非是按位置过渡，否则无参的get会更好用哟"
    double get(double time) const {// 给定时间/空间比例 time∈[0,1]，返回动画进度 y
        if(time<=0.0) return 0.0;
        if(time>=1.0) return 1.0;
        return sampleY(solveT(time));
    }

    //按时间返回动画进度
    double get()const{
        return get(duration_cast<milliseconds>(steady_clock::now()-start).count()/(time*1000));
    }

    bool easing()const{ return duration_cast<milliseconds>(steady_clock::now()-start).count()<time*1000; }
};
enum class Effect{
    speed,jump_boost,
    COUNT
};
Effect& operator++(Effect& a,int) {
    if(a==Effect::COUNT)throw out_of_range("错误：Effect溢出");
    a=Effect(int(a)+1);
    return a;
}
string to_str(Effect effect){
    switch(effect){
    case Effect::speed:return "速度";
    case Effect::jump_boost:return "跳跃提升";
    default:throw out_of_range("不存在的效果");
    }
}
/// <summary>
/// 位置代理：自由相机模式下指向相机坐标，否则指向玩家坐标。
/// 支持隐式转换为 vec3（右值副本）、operator() 取引用、x()/y()/z()，
/// 以及 = / += / -= 写回当前解析到的坐标，从而避免在每个调用处判断模式。
/// </summary>
struct position_proxy{
    vec3* player_position=nullptr;
    vec3* camera_position_ptr=nullptr;
    bool* free_camera_flag=nullptr;

    position_proxy()=default;
    position_proxy(vec3& pp,vec3& cp,bool& fc):
        player_position(&pp),camera_position_ptr(&cp),free_camera_flag(&fc){}

    bool free_camera() const { return free_camera_flag&&*free_camera_flag; }
    vec3& get(){ return free_camera()?*camera_position_ptr:*player_position; }
    const vec3& get() const { return free_camera()?*camera_position_ptr:*player_position; }

    operator vec3() const { return get(); }   // 隐式转 vec3（右值副本）
    vec3& operator()(){ return get(); }       // 显式取引用
    const vec3& operator()() const { return get(); }

    float x() const { return get().x; }
    float y() const { return get().y; }
    float z() const { return get().z; }

    position_proxy& operator=(const vec3& v){ get()=v; return *this; }
    position_proxy& operator+=(const vec3& v){ get()+=v; return *this; }
    position_proxy& operator-=(const vec3& v){ get()=get()-v; return *this; }
};

struct player_data {
    union {
        vec3 position;//位置向量
        struct {
            float x,y,z;
        };
    };

    vec3 camera;//自由相机位置（仅 free_camera 为真时使用）
    bool free_camera=false;//自由相机模式：相机可脱离人物自由移动
    position_proxy camera_position{position,camera,free_camera};//按模式解析到的“相机位置”

    vec3 direction;//方向向量（长度为1）
    gamemode mode;
    float vy=0;
    bool w_pressing=0,a_pressing=0,s_pressing=0,d_pressing=0,space_pressing=0,shift_pressing=0;
    // 访客模式“双击跳跃时飞行”运行时状态（不写入存档）
    bool visitor_flight=false; // 当前处于双击跳跃切换的飞行状态；触地、关闭设置或切换模式时取消
    bool visitor_jump_valid=false; // 上一次跳跃按下是否可作为 0.25 秒双击窗口的起点
    bool visitor_on_ground=false; // 上一帧控制更新后是否接触地面
    chrono::steady_clock::time_point visitor_last_jump_press; // 上一次跳跃按下的时刻
    float advance,lateral;//前进分量与横移分量
    /// <summary>
    /// 鼠标滚轮待消费量，单位：Win32 原始 delta（一格 = WHEEL_DELTA = 120，向前为正）。
    /// 由 WndProc 的 WM_MOUSEWHEEL 累加，mouse_control 每帧取走并清零。
    /// 放在 player_data 而非 Mouse_State：滚轮与指针 id 无关，且不应被 GetCursorPos 覆写。
    /// </summary>
    int wheel=0;

    struct Mouse_State{
        bool pressing;
        chrono::steady_clock::time_point downTime;
        ivec2 last_pos,this_pos;
        Mouse_State(bool pressing=false,
            chrono::steady_clock::time_point downTime=chrono::steady_clock::now(),
            ivec2 last_pos={0,0},ivec2 this_pos={0,0}):
            pressing(pressing),downTime(downTime),last_pos(last_pos),this_pos(this_pos){}
    };
    unordered_map<int,Mouse_State>ms;

    unordered_map<Effect,uint8_t>effects;
    player_data(vec3 pos,gamemode mode=gamemode::visitor):
        position(pos),camera(pos),direction(0,0,-1),mode(mode) {
        ms[0]={}; ms[1]={};
        for(Effect effect=Effect(0); effect<Effect::COUNT; effect++)
            effects[effect]=0;
    }
    uint8_t& operator[](Effect effect){
        return effects[effect];
    }
    void init();
}; inline player_data player(world_spawn,gamemode::visitor);
inline bool auto_walking=false;//导航中是否自动行走（由主页面的“自动/手动行走”键切换）

enum class Config{
    confirm,error,ask,consistent
};
class Message_Box{
private:
    bool init=0;
    int height;
    vector<string>messages;
    int width;
    static int& pad,& th;//即text_height，消息内容单行文本高度
    string message,title;
    optional<bool>choose=nullopt;
    float consistent_time=0;//消息框持续时长（仅consistent模式）
    chrono::steady_clock::time_point last_time;
public:
    unordered_set<Config>config;
    Encoding message_CE,title_CE;
    void set(string message,string title="提示",const unordered_set<Config>& config={},Encoding message_CE=default_font,Encoding title_CE=default_font);
    void draw();
    Message_Box(){}
    /// <summary>
    /// 判断点击位置是否落在消息框范围内
    /// </summary>
    /// <param name="pos">待检测的点击位置</param>
    /// <returns>位于消息框矩形内返回 true</returns>
    bool in(ivec2 pos=player.ms[0].this_pos){
        return contains(pos.x,-width/2,width/2)
        	&&contains(pos.y,-height/2,height/2);
    }
    bool interact(ivec2 pos=player.ms[0].this_pos){
        if(config.contains(Config::confirm)||config.contains(Config::ask)){
            bool click_confirm=in_rounded_rectangle(pos,{width/4,-height/2+pad*2+th/2},width/2-pad*2,th+pad*2,pad);
            if(click_confirm){ init=0;choose=true;return 1; }
        }
        if(config.contains(Config::ask)){
            bool click_cancel=in_rounded_rectangle(pos,{-width/4,-height/2+pad*2+th/2},width/2-pad*2,th+pad*2,pad);
            if(click_cancel){ init=0;choose=false;return 1; }
        }
        return 0;
    }
    optional<bool>get_choice(){
        auto result=choose;choose=nullopt;
        return result;
    }
    void set_consistent_time(float time){
        last_time=chrono::steady_clock::now();
        consistent_time=time;
    }
    bool wait()const{ return init&&(config.contains(Config::confirm)||config.contains(Config::ask)); }
    inline void close(){ init=0; }
};
class Selection_Box{
private:
    static int& pad,& height;
    Message_Box box;//可选的说明提示框，用于在选项列表上方说明本次选择的目的
    vector<string>selections;
    optional<size_t>selection;
    int state=0;//0表示已关闭，1表示正在开启，2表示已开启，-1表示正在关闭
    int up=0;
    size_t max_up;
public:
    /// <summary>
    /// 设置选项列表并开启选择框
    /// </summary>
    /// <param name="selections">选项文本列表，按显示顺序排列</param>
    /// <param name="hint">说明文字，非空时会在选项列表上方弹出提示框说明本次选择的目的</param>
    /// <param name="encoding">selections 与 hint 的源编码</param>
    void set(const vector<string>selections,string hint="",Encoding encoding=default_font){
        this->selections.clear();this->selections.reserve(selections.size());
        for(const string& i:selections)this->selections.push_back(convert_encoding(i,encoding,UTF_8));
        up=0;max_up=(height+pad*2)*selections.size();
        if(!hint.empty())box.set(hint,"请选择",{Config::confirm},encoding);
        state=1;
    }
    void Draw();
    void interact(ivec2 pos=player.ms[0].this_pos){
        //提示框还在等待确认时，点击只用于关掉提示框，避免误触到下方的选项
        if(box.wait()&&box.in(pos)){
            box.interact(pos);
            return;
        }
        int k=floor(float(-window_height/2+up-pos.y)/(height+pad*2));
        if(contains<int>(k,0,selections.size()-1))selection=k;
        state=-1;box.close();
    }
    optional<int> get(){//nullopt表示还未做出选择，-1表示已放弃选择，>=0表示正常选择
        if(!state&&!selection)return -1;
        auto result=selection;selection=nullopt;
        if(result)return *result;
        return nullopt;
    }
    inline bool on()const{ return state!=0; }
};
#ifdef NO_RENDER//在不使用渲染API的环境中，占位以避免编译错误
inline int dummy_int=0;//用哑元变量提供引用定义，保证编译通过
inline int& Message_Box::pad=dummy_int;
inline int& Message_Box::th=dummy_int;
inline int& Selection_Box::pad=dummy_int;
inline int& Selection_Box::height=dummy_int;

inline void Message_Box::set(string message,string title,const unordered_set<Config>& config,Encoding message_CE,Encoding title_CE){}
inline void Message_Box::draw(){}
inline void Selection_Box::Draw(){}
#endif
enum class Page{
    world,
    search,
    settings
};
class Input{
private:
    string content;
public:
    string* get(){ return &content; }
    bool on()const;//当前正在输入该content
    string read()const;
    void write(const string& text);
};
// Location 需定义于 Stage 之前：World 以 Location 存储完整目的地（单点或区域）
struct Location{
    ivec3 min_pos=player.position;//单点时坐标存于此；区域时为最小坐标
    ivec3 max_pos=player.position;//区域时的最大坐标
    bool is_area=false;//是否为区域（允许 1*1*1 的区域）
    string id=convert_encoding<string,string>("无编号",default_font,UTF_8);//点位编号
    string name=convert_encoding<string,string>("无名称",default_font,UTF_8);//点位名称
    Location()=default;
	Location(string id,string name,Encoding encoding=default_font,ivec3 pos=player.position):
        min_pos(pos),max_pos(pos),id(move(convert_encoding(id,encoding,UTF_8))),name(move(convert_encoding(name,encoding,UTF_8))){}
    /// 代表点：区域取中点，单点取坐标本身（距离显示等用途；导航已按区域寻路，见 NavigateToArea）
    ivec3 center()const{ return is_area?(min_pos+max_pos)/2:min_pos; }
    /// 实际是否按区域导航：仅有区域标志且对角两角不同才算（1*1*1 的区域按单点处理）
    bool effective_area()const{ return is_area&&!(min_pos==max_pos); }
};

bool operator==(const Location& a,const Location& b) {
    return a.min_pos==b.min_pos&&a.max_pos==b.max_pos&&a.is_area==b.is_area&&a.id==b.id&&a.name==b.name;
}

namespace std {
    template <>
    struct hash<Location> {
        std::size_t operator()(const Location& loc) const noexcept {
            std::size_t seed=0;
            hash_combine(seed,std::hash<std::string>{}(loc.id));
            hash_combine(seed,std::hash<std::string>{}(loc.name));
            hash_combine(seed,std::hash<ivec3>{}(loc.min_pos));
            hash_combine(seed,std::hash<ivec3>{}(loc.max_pos));
            hash_combine(seed,std::hash<bool>{}(loc.is_area));
            return seed;
        }
    };
} // namespace std

struct Stage{
    Page page;
    Message_Box error;
    atomic<int>keyboardHeight{0};
    struct Input_manager{
        sms::shared_mutex protect;
        string* content=nullptr;
        string read(){
            if(content==nullptr)return "";
            shared_lock<sms::shared_mutex>lock(protect);
            return *content;
        }
        void write(const string& text){
            if(content==nullptr)return;
            lock_guard<sms::shared_mutex>lock(protect);
            *content=text;
        }
        atomic<bool>on{false};
        atomic<size_t> cursor{0};
    }input;
    struct World{
        sms::shared_mutex protect_route;
        bool navigating=0;
        float auto_walk_speed=1.0f;//自动行走速度倍率：0.1~3.0，1.0 表示与手动行走一致
        vector<ivec3>route;
        size_t route_index=0;//当前应该前往的路线节点下标（之前的是已走过的），用于让路线显示保持稳定
        Location destination;//完整目的地（单点或区域），导航以其为准；取代表点用 destination.center()
        Input chat_text;
        Message_Box message;
        atomic<size_t>navigation_bar_right{0};//导航栏在右侧占据的宽度
        // /time 世界时间（Minecraft 语义）：daylight_time 为 daylight cycle time（可跨日总刻），game_time 为游戏刻总数。
        long long daylight_time=0;
        long long game_time=0;
        bool time_override=false; // /time 接管天空明暗
        bool time_dirty=false;    // 命令修改后下一帧强制刷新 sky_color（不落盘）
    }world;
    struct Search{
        int roll_y=0,roll_vy=0;
        bool first_to_search=true;
        Message_Box message;
    }search;
    struct Settings{
        bool Chinese_numerical_mapping=true;//中文数字映射
        bool allow_diagonal_movement=true;//允许导航寻路走对角线
        bool sneak_to_floor=false;//潜行时回到地面
        bool double_jump_flight=false;//双击跳跃时飞行（访客模式 0.25 秒内双击跳跃切换飞行，触地取消）
        bool enhanced=true; // 实验版校园材质、环境光和植被
        bool smooth_edges=false;
        bool sky_follow_time=true;//天空颜色是否跟随当前时间：关闭后天空固定为晴天极浅天蓝色
        /// 小地图：开启后在屏幕左上角绘制世界顶面颜色小地图
        bool minimap=true;
        size_t navigation_mode=0;
        size_t huge_open_air_weight=2;//极大避雨权重
        size_t render_distance_mode=2;//渲染距离模式，0为曼哈顿距离，1为切比雪夫距离，2为欧几里得距离
        bool is_tester=false;//是否为测试人员（开启后可用“定位”键采集经纬度锚点）

        int roll_y=0,roll_vy=0,roll_maxy=INT_MAX;
        Message_Box message;
        Selection_Box selection;
    }settings;
    Stage(Page page):page(page){}
}; inline Stage stage(Page::world);
inline bool Input::on()const{ return stage.input.on&&stage.input.content==&content; }
inline string Input::read()const{
    if(on())return stage.input.read();//外部写入可能不在同一线程（如Android端）
    else return content;
}
inline void Input::write(const string& text){
    if(on()) stage.input.write(text);
    else content=text;
}

class User_Data {
private:
    static gamemode to_gamemode(int v) {
        switch(v) {
        case 1: return gamemode::creative;
        case 2: return gamemode::spectator;
        default: return gamemode::visitor;
        }
    }
    /// <summary>
    /// 效果 -> 存档中使用的稳定英文键名
    /// </summary>
    /// <param name="e">待查询的效果枚举值</param>
    /// <returns>对应的英文键名；未知效果（如 COUNT）返回 nullptr</returns>
    static const char* effect_key(Effect e) {
        switch(e) {
        case Effect::speed:      return "speed";
        case Effect::jump_boost: return "jump_boost";
        default:                 return nullptr;
        }
    }
    /// <summary>
    /// 存档键名 -> 效果枚举值
    /// </summary>
    /// <param name="key">存档 JSON 中的键名</param>
    /// <param name="out">识别成功时写入对应的效果枚举值，失败时保持不变</param>
    /// <returns>键名可识别返回 true，否则返回 false</returns>
    static bool effect_from_key(const string& key,Effect& out) {
        if(key=="speed")      { out=Effect::speed;      return true; }
        if(key=="jump_boost") { out=Effect::jump_boost; return true; }
        return false;
    }
public:
    vec3& position=player.position;
    vec3& direction=player.direction;
    gamemode& mode=player.mode;

    /// 玩家效果等级表：效果 -> 等级（0 表示未获得该效果），与 player.effects 共享同一份数据
    unordered_map<Effect,uint8_t>& effects=player.effects;

    // ---- 设置页面（Stage::Settings）中需要持久化到 player_data.json 的用户设置项 ----
    // 以引用方式直接绑定 Stage 中的实际字段：读写这些成员等价于操作界面上的设置项，
    // 因此无需在设置页与存档之间做同步拷贝，也不会出现两处状态不一致。
    /// 中文数字映射：搜索时是否把汉字“零”~“九”当作对应阿拉伯数字参与匹配
    bool& Chinese_numerical_mapping=stage.settings.Chinese_numerical_mapping;
    /// 允许导航寻路走对角线：开启后寻路可斜向穿行，关闭则只走四个正交方向
    bool& allow_diagonal_movement=stage.settings.allow_diagonal_movement;
    /// 潜行时回到地面：潜行状态下是否把视点吸附回地面高度
    bool& sneak_to_floor=stage.settings.sneak_to_floor;
    /// 双击跳跃时飞行：访客模式双击跳跃后关闭重力，直到触地
    bool& double_jump_flight=stage.settings.double_jump_flight;
    /// 天空颜色跟随时间：开启后天空明暗随太阳高度角变化，关闭则始终使用晴天极浅天蓝色
    bool& sky_follow_time=stage.settings.sky_follow_time;
    /// 小地图开关：引用绑定 stage.settings.minimap，读写等价于操作设置页开关
    bool& minimap=stage.settings.minimap;
    bool& is_tester=stage.settings.is_tester;//是否为测试人员
    /// 导航模式：路线规划算法分支的选择项下标
    size_t& navigation_mode=stage.settings.navigation_mode;
    /// 极大避雨权重：避雨路径计算中“极大开阔空间”的权重，有效范围从 1 开始
    size_t& huge_open_air_weight=stage.settings.huge_open_air_weight;
    /// 渲染距离模式：0 曼哈顿距离、1 切比雪夫距离、2 欧几里得距离
    size_t& render_distance_mode=stage.settings.render_distance_mode;
    /// 渲染距离：以玩家所在区块为中心向外渲染的区块半径（单位：区块）
    /// 该设置项目前只由控制台命令 /renderdistance 修改，不在 stage.settings 中，
    /// 因此以引用方式绑定全局变量 view_distance，读写它等价于直接操作渲染距离本身
    int& view_distance=::view_distance;

    void save() const {
#if defined(__ANDROID__) || defined(__OHOS__) || defined(SMS_IOS) || defined(SMS_MACOS)
        if(g_epath.empty()) return;
#endif
        json j;
        j["version"]=GameVersion;
        j["position"]=json::array({position.x,position.y,position.z});
        j["direction"]=json::array({direction.x,direction.y,direction.z});
        j["mode"]=int(mode);
        j["free_camera"]=player.free_camera;
        j["auto_walk_speed"]=stage.world.auto_walk_speed;
        j["camera"]=json::array({player.camera.x,player.camera.y,player.camera.z});
        j["first_run"]=first_run;
        j["data_version"]=data_version;
        j["world_time"]=json::object({
            {"daylight_time",stage.world.daylight_time},
            {"game_time",stage.world.game_time},
            {"override",stage.world.time_override}
        });

        // 效果表：以稳定英文键名落盘（而非枚举下标），这样将来调整 Effect 枚举顺序
        // 也不会让旧存档的等级错位到别的效果上；等级为 0 的效果不必写入，加载时按默认 0 处理
        json effects_json=json::object();
        for(Effect effect=Effect(0); effect<Effect::COUNT; effect++) {
            const char* key=effect_key(effect);
            auto it=effects.find(effect);
            if(key==nullptr||it==effects.end()||it->second==0) continue;
            effects_json[key]=int(it->second);
        }
        j["effects"]=effects_json;

        // 设置页面的用户设置项集中写入 settings 子对象，与玩家状态一起落盘，
        // 这样后续新增设置项只需在这里增删键值，不改动文件结构
        j["settings"]=json::object({
            {"Chinese_numerical_mapping",Chinese_numerical_mapping},
            {"allow_diagonal_movement",allow_diagonal_movement},
            {"sneak_to_floor",sneak_to_floor},
            {"double_jump_flight",double_jump_flight},
            {"enhanced",stage.settings.enhanced},
            {"smooth_edges",stage.settings.smooth_edges},
            {"sky_follow_time",sky_follow_time},
            {"navigation_mode",navigation_mode},
            {"huge_open_air_weight",huge_open_air_weight},
            {"render_distance_mode",render_distance_mode},
            {"minimap",minimap},
            {"is_tester",is_tester},
            {"view_distance",view_distance}
            });

        ofstream fout(ePath("player_data.json"));
        if(!fout) return;
        fout<<j.dump(4);
    }

    bool load() {
        ifstream fin(ePath("player_data.json"));
        if(!fin) return false;
        json j=json::parse(fin,nullptr,false);
        if(j.is_discarded()||!j.is_object()) return false;

        auto read_vec3=[](const json& arr,float& x,float& y,float& z) {
            if(arr.is_array()&&arr.size()==3) {
                x=arr[0].get<float>();
                y=arr[1].get<float>();
                z=arr[2].get<float>();
            }
        };
        if(j.contains("position"))  read_vec3(j["position"],position.x,position.y,position.z);
        if(j.contains("direction")) read_vec3(j["direction"],direction.x,direction.y,direction.z);

        mode=to_gamemode(j.value("mode",int(mode)));
        player.free_camera=j.value("free_camera",player.free_camera);
        stage.world.auto_walk_speed=j.value("auto_walk_speed",1.0f);
        if(j.contains("world_time")&&j["world_time"].is_object()){
            const json& wt=j["world_time"];
            if(wt.contains("daylight_time")&&(wt["daylight_time"].is_number_integer()||wt["daylight_time"].is_number_unsigned()))
                stage.world.daylight_time=wt["daylight_time"].get<long long>();
            if(wt.contains("game_time")&&(wt["game_time"].is_number_integer()||wt["game_time"].is_number_unsigned()))
                stage.world.game_time=wt["game_time"].get<long long>();
            if(wt.contains("override")&&wt["override"].is_boolean())stage.world.time_override=wt["override"].get<bool>();
        }
        if(j.contains("camera")) read_vec3(j["camera"],player.camera.x,player.camera.y,player.camera.z);
        first_run=j.value("first_run",first_run);
        // 老存档无此键时保持空串 —— 空串必然不等于 GameVersion，正好触发一次全量同步
        data_version=j.value("data_version",data_version);

        // 效果表：老版本存档没有 effects 键时整段跳过，保持构造时的默认 0；
        // 键名不可识别或值类型不符时静默忽略，避免手工改坏的存档导致启动失败
        if(j.contains("effects")&&j["effects"].is_object()) {
            for(const auto& item: j["effects"].items()) {
                Effect effect;
                if(!effect_from_key(item.key(),effect)) continue;
                if(!(item.value().is_number_integer()||item.value().is_number_unsigned())) continue;
                // 等级来自存档属外部输入，必须钳制到 uint8_t 能表示的范围，否则会截断成错误等级
                effects[effect]=static_cast<uint8_t>(std::clamp<long long>(item.value().get<long long>(),0,255));
            }
        }

        // 设置项：老版本存档没有 settings 键时整段跳过，保持当前（即默认）值，保证向下兼容
        if(j.contains("settings")&&j["settings"].is_object()) {
            const json& s=j["settings"];
            // 布尔项类型不符时同样保留原值，避免存档被手工改坏导致设置被意外重置
            auto read_bool=[&s](const char* key,bool& target) {
                if(s.contains(key)&&s[key].is_boolean()) target=s[key].get<bool>();
            };
            read_bool("Chinese_numerical_mapping",Chinese_numerical_mapping);
            read_bool("allow_diagonal_movement",allow_diagonal_movement);
            read_bool("sneak_to_floor",sneak_to_floor);
            read_bool("double_jump_flight",double_jump_flight);
            read_bool("enhanced",stage.settings.enhanced);
            read_bool("smooth_edges",stage.settings.smooth_edges);
            read_bool("sky_follow_time",sky_follow_time);
            read_bool("minimap",minimap);
            read_bool("is_tester",is_tester);

            // 下标/权重类字段来自存档文件，属于外部输入，必须钳制到界面提供的合法区间，
            // 否则选项下标或 switch 分支可能越界
            auto read_index=[&s](const char* key,size_t& target,size_t max_value) {
                if(!s.contains(key)||!(s[key].is_number_unsigned()||s[key].is_number_integer())) return;
                long long v=s[key].get<long long>();
                target=size_t(std::clamp<long long>(v,0,static_cast<long long>(max_value)));
            };
            read_index("navigation_mode",navigation_mode,1);           // 界面选项：默认/避雨（遮阳暂以避雨代替）
            read_index("huge_open_air_weight",huge_open_air_weight,2);  // 界面选项：关闭/开启/自动
            read_index("render_distance_mode",render_distance_mode,2);  // 界面选项：曼哈顿/切比雪夫/欧几里得

            // 渲染距离同样来自存档属于外部输入，必须钳制：下限 0 与 /renderdistance 命令的校验一致；
            // 上限 64 只是防止手工改坏的存档把渲染距离设成极大值，导致区块面计算量与显存暴涨
            if(s.contains("view_distance")&&(s["view_distance"].is_number_integer()||s["view_distance"].is_number_unsigned())) {
                view_distance=int(std::clamp<long long>(s["view_distance"].get<long long>(),0,64));
            }
        }
        return true;
    }
};
inline User_Data user_data;

inline void player_data::init() {
    user_data.load();   // 文件不存在或损坏时保持默认值
    visitor_flight=false;
    visitor_jump_valid=false;
    visitor_on_ground=false;
    if(mode==gamemode::visitor) sight_height=1.62;
    else sight_height=0.14;
}

/// <summary>
/// 处理一次跳跃键按下（仅在按下边沿调用）。
/// 访客模式开启“双击跳跃时飞行”后：0.25 秒内连续两次按下跳跃切换飞行状态；
/// 未飞行时仍执行普通跳跃，飞行中再次双击则结束飞行；按住跳跃用于飞行上升。
/// </summary>
inline void player_jump_press(){
    if(player.mode==gamemode::visitor && !player.free_camera){
        if(stage.settings.double_jump_flight){
            const auto now=chrono::steady_clock::now();
            if(player.visitor_jump_valid &&
               now-player.visitor_last_jump_press<=chrono::milliseconds(250)){
                player.visitor_jump_valid=false;
                if(player.visitor_flight){
                    // 飞行中再次双击跳跃：结束飞行，恢复正常重力
                    player.visitor_flight=false;
                    player.vy=0;
                }else{
                    // 未飞行时双击跳跃：进入飞行，关闭重力
                    player.visitor_flight=true;
                    player.vy=0;
                    if(!stage.settings.sneak_to_floor){
                        player.shift_pressing=0;
                        sight_height=1.62f;
                    }
                }
                return;
            }
            player.visitor_last_jump_press=now;
            player.visitor_jump_valid=true;
            if(player.visitor_flight) return; // 飞行中按住跳跃用于上升，不叠加跳跃冲量
        }else{
            player.visitor_flight=false;
            player.visitor_jump_valid=false;
        }
        player.vy=8.4+player[Effect::jump_boost]*2;
    }
    else{
        player.vy=8.4+player[Effect::jump_boost]*2;
    }
}

inline optional<Location> preview_location;//“预览”正在展示的点位（结束预览时清空）


// 从输入流中逐行读取点位。
// 每行格式：x y z [id] [name]
// 前三个参数必须是整数坐标，否则跳过该行；id 和 name 可省略，省略时保留 Location 的默认值。
// 该函数不进行编码转换，调用方应保证流内容为 UTF-8。
inline vector<Location> read_locations_from_stream(istream& in) {
    vector<Location> result;
    string line;
    bool first_line=true;
    auto is_int=[](const string& s)->bool{
        if(s.empty())return false;
        size_t i=(s[0]=='-'||s[0]=='+')?1:0;
        if(i>=s.size())return false;
        for(;i<s.size();i++) if(s[i]<'0'||s[i]>'9') return false;
        return true;
    };
    while(getline(in,line)) {
        if(!line.empty()&&line.back()=='\r') line.pop_back();
        if(first_line) {
            first_line=false;
            if(line.size()>=3&&static_cast<uint8_t>(line[0])==0xEF&&
                static_cast<uint8_t>(line[1])==0xBB&&static_cast<uint8_t>(line[2])==0xBF)
                line.erase(0,3);
        }
        istringstream ls(line);
        vector<string> tok; string w;
        while(ls>>w) tok.push_back(w);
        if(tok.size()<3) continue;
        if(!is_int(tok[0])||!is_int(tok[1])||!is_int(tok[2])) continue;
        Location loc;
        loc.min_pos=ivec3{stoi(tok[0]),stoi(tok[1]),stoi(tok[2])};
        loc.max_pos=loc.min_pos;
        size_t name_i=4;
        if(tok.size()>=6&&is_int(tok[3])&&is_int(tok[4])&&is_int(tok[5])){
            loc.is_area=true;
            loc.max_pos=ivec3{stoi(tok[3]),stoi(tok[4]),stoi(tok[5])};
            name_i=7;
        }
        if(tok.size()>name_i-1) loc.id=tok[name_i-1];
        if(tok.size()>name_i) loc.name=tok[name_i];
        result.push_back(std::move(loc));
    }
    return result;
}

class locations_struct{//点位管理
private:
    vector<Location>src;//原始点位数据
    vector<size_t>sorted_locations;//排序后的点位索引映射

    // 计算两个u32string的Levenshtein距离
    static int levenshteinDistance(const u32string& s1,const u32string& s2){
        size_t m=s1.size(),n=s2.size();
        vector<int> dp(n+1);
        iota(dp.begin(),dp.end(),0);

        for(size_t i=1; i<=m; ++i){
            int prev=dp[0];
            dp[0]=i;
            for(size_t j=1; j<=n; ++j){
                int temp=dp[j];
                if(s1[i-1]==s2[j-1])dp[j]=prev;
                else dp[j]=1+min(min(prev,dp[j-1]),dp[j]);
                prev=temp;
            }
        }
        return dp[n];
    }

    // 计算相似度分数（0-1之间）
    static double similarityScore(const u32string& s1,const u32string& s2){
        int distance=levenshteinDistance(s1,s2);
        int maxLen=max(s1.length(),s2.length());
        if(maxLen==0) return 1.0;
        return 1.0-static_cast<double>(distance)/maxLen;
    }

    // 将u32string转换为小写（针对Unicode字符），并将汉字“零”~“九”转为阿拉伯数字
    static u32string toLower(const u32string& str,bool transform_Chinese){
        // 汉字“零”~“九”映射表，下标即对应的阿拉伯数字
        static const u32string kCnDigits=convert_encoding<u32string,string>("零一二三四五六七八九",default_font,UTF_32);

        u32string result;
        result.reserve(str.size());

        for(char32_t ch:str)// 处理ASCII大写字母
            if(ch>=U'A'&&ch<=U'Z')result.push_back(ch+32);
            else if(stage.settings.Chinese_numerical_mapping&&transform_Chinese){
                if(auto pos=kCnDigits.find(ch); pos!=u32string::npos)
                    result.push_back(U'0'+static_cast<char32_t>(pos));
                else result.push_back(ch);
            }
            else result.push_back(ch);
        return result;
    }

    // 改进的相似度计算
    static double advancedSimilarity(const u32string& query,const u32string& target,bool transform_Chinese){
        // 转换为小写进行比较
        u32string qLower=toLower(query,transform_Chinese);
        u32string tLower=toLower(target,transform_Chinese);

        double score=0.0;

        // 前缀匹配加分
        if(tLower.size()>=qLower.size()&&tLower.compare(0,qLower.size(),qLower)==0)
            score+=0.3;

        // 包含匹配加分
        if(tLower.find(qLower)!=u32string::npos)
            score+=0.2;

        // 编辑距离相似度
        double levenshteinScore=similarityScore(qLower,tLower);
        score+=levenshteinScore*0.5;

        return min(1.0,score);
    }
public:
    bool is_origin;//当前点位是否为原始点位
    sms::semaphore<1> ready{0};//是否已完成初始化，供文字渲染器使用
    void save()const{
        ofstream fout(ePath("location.txt"));
        if(!fout)throw runtime_error("地图点位数据保存失败");
        for(const auto& loc:src){
            fout<<loc.min_pos.x<<" "<<loc.min_pos.y<<" "<<loc.min_pos.z<<" ";
            if(loc.is_area)
                fout<<loc.max_pos.x<<" "<<loc.max_pos.y<<" "<<loc.max_pos.z<<" ";
            fout<<loc.id<<" "<<loc.name<<"\n";
        }
    }
    void clear_search(){//清空搜索结果，恢复原始顺序
        sorted_locations.clear();
        sorted_locations.resize(src.size());
        iota(sorted_locations.begin(),sorted_locations.end(),0);
        is_origin=true;
    }
    void init(bool force=false){
        static bool inited=false;
        if(force)inited=false;
        if(inited)return;
        src.clear();
        ifstream fin(ePath("location.txt"));
        if(!fin){
            if(fs::exists(ePath("location.txt")))
                throw runtime_error("地图点位数据打开失败");
            else ofstream(ePath("location.txt")).close();//创立空文件
        }
        else{
            src=read_locations_from_stream(fin);
            clear_search();//save();
        }
        inited=true;
        ready.release();
    }
    unordered_set<Location>get_src_set()const{
        unordered_set<Location>result;
        for(const auto& i:src)result.insert(i);
        return result;
    }
    void search(const u32string& query){
        if(query.empty()){ clear_search();return; }
        vector<pair<int,double>> scored_locations;
        scored_locations.reserve(src.size());
        for(size_t i=0;i<src.size();i++){
            double score=advancedSimilarity(query,convert_encoding<u32string>(src[i].id,UTF_8,UTF_32),false)
                +advancedSimilarity(query,convert_encoding<u32string>(src[i].name,UTF_8,UTF_32),true);
            if(score>0){
                scored_locations.emplace_back(i,score);
            }
        }
        sort(scored_locations.begin(),scored_locations.end(),[this](const auto& a,const auto& b){
            if(a.second==b.second)return Distance(vec3(src[a.first].center())-player.position)<Distance(vec3(src[b.first].center())-player.position);
            else return a.second>b.second;
        });
        sorted_locations.clear();
        for(const auto& p:scored_locations){
            sorted_locations.push_back(p.first);
        }
        is_origin=false;
    }
    size_t size()const{ return sorted_locations.size(); }
    Location& operator[](size_t index){
        if(index>=sorted_locations.size())throw out_of_range("locations_struct索引越界");
        return src[sorted_locations[index]];
    }
    void add_to_head(const Location& loc={}){
        src.insert(src.begin(),loc);
        if(is_origin){ sorted_locations.push_back(src.size()-1); }
        else{
            for(auto& idx:sorted_locations)idx++;
            sorted_locations.insert(sorted_locations.begin(),0);
        }
    }
    /// <summary>
    /// 批量把点位插入到列表最前面（顶部）
    /// </summary>
    /// <param name="locs">待插入的点位，保持其原有相对顺序</param>
    void add_to_head(const vector<Location>&locs){
        src.insert(src.begin(),locs.begin(),locs.end());
        if(is_origin){
            //未搜索时显示顺序与 src 一致，插入后重建为 0..n-1 即保持原有相对顺序
            sorted_locations.resize(src.size());
            for(size_t i=0;i<src.size();i++)sorted_locations[i]=i;
        }else{
            for(auto& idx:sorted_locations)idx+=locs.size();
            sorted_locations.insert(sorted_locations.begin(),locs.size(),0);
            for(size_t i=0;i<locs.size();i++)sorted_locations[i]=i;
        }
    }
    void push_back(const Location& loc={}){
        src.push_back(loc);
        sorted_locations.push_back(src.size()-1);
    }
    /// <summary>
    /// 批量把点位追加到列表最后（底部）
    /// </summary>
    /// <param name="locs">待追加的点位，按传入顺序依次追加</param>
    void push_back(const vector<Location>&locs){
        for(const auto&loc:locs)push_back(loc);
    }
    void erase(size_t index){//删除指定索引的点位
        if(index>=sorted_locations.size())throw out_of_range("locations_struct索引越界");
        int src_index=sorted_locations[index];
        src.erase(src.begin()+src_index);
        sorted_locations.erase(sorted_locations.begin()+index);
        for(auto& idx:sorted_locations){
            if(idx>src_index)idx--;
        }
    }
}locations;
#ifdef __ANDROID__
extern "C" JNIEXPORT void JNICALL
Java_com_example_sms3dmap_MainActivity_updateKeyboardHeight(JNIEnv* env,jobject thiz,jint height){
    stage.keyboardHeight=height;
}
#endif
#if defined(__OHOS__)
void Error(string message){
    message="HarmonyOS 运行错误："+message;
#else
void Error(string message,const source_location& location=source_location::current()){
    message="文件\""+string(location.file_name())+"\"在第"+to_string(location.line())+"行发生错误："+message;
#endif
    stage.error.set(message,"错误",{Config::confirm,Config::error});
    cout<<"debug_sign "<<message<<endl;
#if defined(__OHOS__)
    SMS3D_LOGE("%{public}s",message.c_str());
#endif
    Log(message);
}
string i_s(int value) {//将int转换为string
    array<char,32>buffer;// 缓冲区大小：考虑最大整数位数(包括负号)
    auto [p,ec]=to_chars(buffer.data(),buffer.data()+buffer.size(),value);
    //检查转换是否成功
    if(ec==errc{}) {
        // 成功：返回转换后的字符串
        return string(buffer.data(),p);
    }
    else throw runtime_error("错误: i_s()的输入过大");
}
/// <summary>将float转换为string</summary>
/// <param name="precision">保留至小数点后几位。默认为自动选择，即能还原该浮点数的最小位数</param>
string f_s(float value,int precision=-1) {
    array<char,64> buffer;
#if defined(SMS_IOS) || defined(SMS_MACOS)
    // iOS 13 没有浮点版 std::to_chars。距离显示沿用指定的小数位数。
    int n=precision<0?std::snprintf(buffer.data(),buffer.size(),"%.9g",value)
                     :std::snprintf(buffer.data(),buffer.size(),"%.*f",precision,value);
    if(n>=0&&static_cast<size_t>(n)<buffer.size())return string(buffer.data(),n);
#else
    auto [p,ec]=precision==-1?to_chars(buffer.data(),buffer.data()+buffer.size(),value,chars_format::general)
        :to_chars(buffer.data(),buffer.data()+buffer.size(),value,chars_format::fixed,precision);
    if(ec==errc{}) {
        // 成功：返回转换后的字符串
        return string(buffer.data(),p);
    }
#endif
    throw runtime_error("错误: f_s() 转换失败，缓冲区可能不足或值无效");
}
optional<float>s_f(string value){
    float result;
#if defined(__ANDROID__) || defined(__OHOS__) || defined(SMS_IOS) || defined(SMS_MACOS)
    // 在移动端上，使用 C 标准库函数作为替代（libc++ 的浮点 from_chars 支持不一致）
    char* endPtr;
    result=std::strtof(value.data(),&endPtr);
    if(endPtr==value.data()||*endPtr!='\0')return nullopt; // 转换失败
    return result;
#else
    auto [p,ec]=from_chars(value.data(),value.data()+value.size(),result);
    if(ec==errc{})return result;
    else return nullopt;
#endif
}

class clip_board{

};

bool copyTextToClipboard(const string& text,Encoding encoding=default_font) {
#ifdef _WIN32
    static const int maxRetries=5;
    wstring wideText=convert_encoding<wstring>(text,encoding,UTF_16);
    for(int i=0; i<maxRetries; ++i) {
        if(!OpenClipboard(nullptr)) {
            Sleep(20);
            continue;
        }

        bool success=false;
        if(EmptyClipboard()) {
            // +1 用于存放结尾的 L'\0'
            size_t bytes=(wideText.size()+1)*sizeof(wchar_t);
            HGLOBAL hGlobal=GlobalAlloc(GMEM_MOVEABLE,bytes);//分配全局内存
            if(hGlobal) {
                wchar_t* pData=static_cast<wchar_t*>(GlobalLock(hGlobal));
                if(pData) {//锁定内存并拷贝文本
                    memcpy(pData,wideText.c_str(),bytes);
                    GlobalUnlock(hGlobal);
                    if(SetClipboardData(CF_UNICODETEXT,hGlobal)) {
                        success=true; // 系统接管内存，不要 GlobalFree
                    }
                    else {
                        GlobalFree(hGlobal);
                    }
                }
                else {
                    GlobalFree(hGlobal);
                }
            }
        }
        CloseClipboard();
        if(success) return true;
        Sleep(20);
    }
    return false;
#elif defined(__ANDROID__)
    string Text=convert_encoding(text,encoding,UTF_8);
    return callAndroid<void>("copyTextToClipboard",Text);
#elif defined(SMS_IOS) || defined(SMS_MACOS)
    const string utf8=convert_encoding(text,encoding,UTF_8);
    return SMS3DCopyTextToClipboard(utf8.c_str());
#elif defined(__OHOS__)
    // 鸿蒙原生剪贴板：OH_Pasteboard + UDMF 纯文本
    return sms3d::ClipboardSetText(convert_encoding(text,encoding,UTF_8));
#elif defined(__EMSCRIPTEN__)
    string Text=convert_encoding(text,encoding,UTF_8);
#if defined(SMS_WEB)
    return EM_ASM_INT({
        if(typeof Module.webCopyText==='function')
            return Module.webCopyText(UTF8ToString($0))?1:0;
        return 0;
    },Text.c_str());
#elif defined(SMS_WECHAT_GAME)
    // 微信小游戏：走 wx.setClipboardData
    EM_ASM({
        try{
            if(typeof wx!=='undefined'&&typeof wx.setClipboardData==='function'){
                wx.setClipboardData({data:UTF8ToString($0)});
            }
        }catch(e){}
    },Text.c_str());
    return true;
#endif
#endif
}
#ifdef _WIN32
// 从剪贴板读取文件路径列表，失败或无文件时返回空 vector
vector<fs::path> getFilesFromClipboard() {
    vector<fs::path> files;
    for(int i=0; i<5; ++i) {
        if(!OpenClipboard(nullptr)) {
            Sleep(20);
            continue;
        }

        HANDLE hData=GetClipboardData(CF_HDROP);
        if(hData) {
            HDROP hDrop=static_cast<HDROP>(hData);
            UINT count=DragQueryFileW(hDrop,0xFFFFFFFF,nullptr,0);
            for(UINT idx=0; idx<count; ++idx) {
                UINT len=DragQueryFileW(hDrop,idx,nullptr,0);
                // 分配 len + 1 个字符（包含结尾 L'\0'）
                std::wstring path(len+1,L'\0');
                DragQueryFileW(hDrop,idx,&path[0],len+1);
                path.resize(len);  // 去掉末尾的 L'\0'
                files.push_back(fs::path(path));
            }
        }

        CloseClipboard();
        break;
    }
    return files;
}

bool copyFileToClipboard(fs::path path) {
    if(!OpenClipboard(nullptr)) return false;
    EmptyClipboard();

    wstring filePath=fs::absolute(path).wstring();
    // 计算所需内存：DROPFILES 结构体 + 文件路径 + 双 \0
    size_t pathLen=(filePath.size()+1)*sizeof(wchar_t);
    size_t totalSize=sizeof(DROPFILES)+pathLen+sizeof(wchar_t);
    HGLOBAL hGlobal=GlobalAlloc(GMEM_MOVEABLE|GMEM_ZEROINIT,totalSize);
    if(!hGlobal) { CloseClipboard(); return false; }

    DROPFILES* pDrop=(DROPFILES*)GlobalLock(hGlobal);
    pDrop->pFiles=sizeof(DROPFILES);
    pDrop->fWide=TRUE; // 使用宽字符
    memcpy((char*)pDrop+sizeof(DROPFILES),filePath.c_str(),pathLen);
    // 双 \0 已由 GMEM_ZEROINIT 保证
    GlobalUnlock(hGlobal);

    SetClipboardData(CF_HDROP,hGlobal);
    CloseClipboard();
    return true;
}
void openFileInExplorer(fs::path path){
    wstring filePath=fs::absolute(path).wstring();
    std::wstring args=L"/select,\""+filePath+L"\"";// 构造参数：/select,"完整路径"
    ShellExecuteW(nullptr,L"open",L"explorer.exe",args.c_str(),nullptr,SW_SHOWNORMAL);
}
#endif
vector<fs::path> load_from_local() {//从本地打开文件
#ifdef _WIN32
    vector<fs::path> results;

    // 1. 初始化 COM（如果尚未初始化）
    HRESULT hr=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED|COINIT_DISABLE_OLE1DDE);
    if(FAILED(hr)) return results;

    IFileOpenDialog* pFileOpen=nullptr;

    // 2. 创建 FileOpenDialog 对象
    hr=CoCreateInstance(CLSID_FileOpenDialog,nullptr,CLSCTX_ALL,
        IID_IFileOpenDialog,
        reinterpret_cast<void**>(&pFileOpen));
    if(SUCCEEDED(hr)) {
        // 3. 设置过滤器：只显示 .txt 文件
        COMDLG_FILTERSPEC fileTypes[]={
            {L"文本文件 (*.txt)",L"*.txt"},
            {L"所有文件 (*.*)",L"*.*"}
        };
        pFileOpen->SetFileTypes(2,fileTypes);
        pFileOpen->SetFileTypeIndex(1); // 默认选中第一个过滤器

        // 4. 允许多选（可选）
        DWORD dwOptions;
        pFileOpen->GetOptions(&dwOptions);
        pFileOpen->SetOptions(dwOptions|FOS_ALLOWMULTISELECT);

        // 5. 显示对话框
        hr=pFileOpen->Show(nullptr);

        if(SUCCEEDED(hr)) {
            // 6. 获取用户选择的结果
            IShellItemArray* pItems=nullptr;
            hr=pFileOpen->GetResults(&pItems);

            if(SUCCEEDED(hr)) {
                DWORD count=0;
                pItems->GetCount(&count);

                for(DWORD i=0; i<count; ++i) {
                    IShellItem* pItem=nullptr;
                    if(SUCCEEDED(pItems->GetItemAt(i,&pItem))) {
                        PWSTR pszFilePath=nullptr;
                        // 获取文件系统路径（如 C:\Users\...\file.txt）
                        if(SUCCEEDED(pItem->GetDisplayName(SIGDN_FILESYSPATH,&pszFilePath))) {
                            results.emplace_back(pszFilePath);
                            CoTaskMemFree(pszFilePath);
                        }
                        pItem->Release();
                    }
                }
                pItems->Release();
            }
        }
        pFileOpen->Release();
    }

    CoUninitialize();
    return results;
#elif defined(__ANDROID__)

#elif defined(__OHOS__)
    // 文件选择器属于下一阶段的系统能力对接（@ohos.file.picker），本阶段先返回空。
    return {};
#elif defined(SMS_IOS) || defined(SMS_MACOS)
    return {};
#elif defined(__EMSCRIPTEN__)
    return {};
#endif
}

// 从剪贴板读取文本，失败或为空时返回空字符串
string getTextFromClipboard() {
#ifdef _WIN32
    wstring result;
    for(int i=0; i<5; ++i) {
        if(!OpenClipboard(nullptr)) {
            Sleep(20);
            continue;
        }

        HANDLE hData=GetClipboardData(CF_UNICODETEXT);
        if(hData) {
            wchar_t* pData=static_cast<wchar_t*>(GlobalLock(hData));
            if(pData) {
                result=pData;          // 自动处理结尾的 L'\0'
                GlobalUnlock(hData);
            }
        }

        CloseClipboard();
        break;  // 成功打开过一次就退出重试循环
    }
    return convert_encoding(result,UTF_16,UTF_8);
#elif defined(__ANDROID__)
    return callAndroid<string>("getTextFromClipboard");
#elif defined(SMS_IOS) || defined(SMS_MACOS)
    return string(SMS3DGetTextFromClipboard());
#elif defined(__OHOS__)
    // 鸿蒙原生剪贴板：OH_Pasteboard + UDMF 纯文本
    return sms3d::ClipboardGetText();
#elif defined(__EMSCRIPTEN__)
    return {};
#endif
}

#ifdef __ANDROID__
bool shareFile(fs::path path,const string& mimiType="text/plain") {
    return callAndroid<void>("shareFile",path.string(),mimiType);
}
bool importFile(const string& mimeType="text/*") {
    return callAndroid<void>("importFile",mimeType);
}
#elif defined(SMS_IOS) || defined(SMS_MACOS)
inline bool shareFile(const fs::path& path) {
    return SMS3DShareFile(path.string().c_str());
}
inline void importFile() {
    SMS3DPickTextFiles();
}
#endif

class faces_struct;
extern faces_struct ChunksFaces;
class chunks_struct {
private:
    sms::shared_mutex protect_chunks,protect_chunk,protect_disk;

    //以下为受protect_chunks保护的变量
    unordered_map<ivec2,vector<char>>chunks;//压缩后的区块们
    unordered_set<ivec2 >unsaved;//储存从硬盘读取后经过修改的区块名（chunks中与硬盘中不一致）
    upgraded_list<ivec2 >chunks_order;//按加入内存的时间顺序储存加入chunks的区块的坐标（最新的在最后面）

    //以下为受protect_chunk保护的变量
    unordered_map<ivec2,Chunk>chunk={}; //最近被调用的一个未压缩区块的缓存（附带区块名）
    unordered_set<ivec2 >changed;//chunk是否有修改未保存至chunks或硬盘中
    upgraded_list<ivec2 >chunk_order;
    unordered_map<ivec2,array<array<optional<uint8_t>,16>,16>>open_air;//储存不露天的最高y值

    // ================ 小地图（顶面平均颜色） ================
    // 世界坐标范围：x ∈ [minimap_min_x, minimap_max_x]、z ∈ [minimap_min_z, minimap_max_z]
    // 行优先：索引 = (z - minimap_min_z) * minimap_w + (x - minimap_min_x)，z 作行
    // 懒加载：未进入过 cache_chunk 的区块保持 {0,0,0,0}
    // 卸载区块不清空；已整块采样过的区块记录在 minimap_computed 中，不重复采样
    static constexpr int minimap_min_x=4;
    static constexpr int minimap_max_x=597;
    static constexpr int minimap_min_z=-121;
    static constexpr int minimap_max_z=268;
    static constexpr int minimap_w=minimap_max_x-minimap_min_x+1;   // 594
    static constexpr int minimap_h=minimap_max_z-minimap_min_z+1;   // 390
    mutable/*以让锁能在const函数中使用*/ sms::shared_mutex protect_minimap;                                   // 保护 minimap 与 minimap_computed
    vector<u8ivec4> minimap=vector<u8ivec4>(minimap_w* minimap_h);
    unordered_set<ivec2> minimap_computed;                          // 已整块采样过的区块

    /// @brief 世界坐标 (x,z) -> 小地图线性索引（行优先，z 作行）
    size_t map_index(int x,int z) const {
        return size_t(z-minimap_min_z)*minimap_w+(x-minimap_min_x);
    }
    // =======================================================

    string to_str(ivec2& a) {
        return i_s(a.x)+"_"+i_s(a.z);
    }
    vector<char>compress_chunk(const Chunk& chunk) {// 压缩区块数据到字节流
        //LZ4 压缩需要预先分配缓冲区（最大压缩大小由LZ4_compressBound计算）
        int max_compressed_size=LZ4_compressBound(sizeof(Chunk));
        vector<char>compressed(max_compressed_size);
        int actual_size=LZ4_compress_default(//压缩原始区块数据（将chunk视为连续内存块）
            reinterpret_cast<const char*>(&chunk),
            compressed.data(),
            sizeof(Chunk),
            max_compressed_size
        );
        if(actual_size<=0)throw runtime_error("错误：lz4压缩出错");
        compressed.resize(actual_size);//裁剪到实际压缩大小
        return compressed;
    }
    // 一个区块占 128 KiB。直接解压到缓存或堆上，避免在 iOS 工作线程的栈上叠加副本。
    void decompress_chunk(const vector<char>& compressed_data,Chunk& dest) {
        int decompressed_size=LZ4_decompress_safe(
            compressed_data.data(),
            reinterpret_cast<char*>(&dest),
            compressed_data.size(),
            sizeof(Chunk)
        );
        if(decompressed_size!=sizeof(Chunk))throw runtime_error("错误：区块解压长度不正确");
    }
    void save_compressed_chunk(ivec2 name,const vector<char>& data) {
        auto decoded=make_unique<Chunk>();
        decompress_chunk(data,*decoded);
        save_chunk(name,*decoded);
    }
    fs::path make_path(const string& name) {
        using namespace fs;
        path directory=Path("region");
        create_directories(directory);//当"区块"文件夹不存在时创建"区块"路径
        return directory/path(name+chunk_extension);
    }
    static void save_block(uint8_t s,ofstream& fout,Block block) {
        if(s<=0)return;//throw runtime_error("1");
        fout.write((char*)&s,sizeof(s));//写入连续的相同方块个数
        fout.write((char*)&block.type,sizeof(block.type));
        fout.write((char*)&block.sv,sizeof(block.sv));
    }
    void save_chunk(ivec2  chunk_name,const Chunk& chunk) {//保存区块到硬盘
        string filename=to_str(chunk_name);
        tuple<int,int,int>k;
        for(int y=127; y>=0; y--)
            for(int x=15; x>=0; x--)
                for(int z=15; z>=0; z--)
                    if(chunk[x][y][z].type!=BlockType::air||(x==0&&y==0&&z==0)) {
                        k=make_tuple(x,y,z);
                        x=y=z=-1;
                    }
        if(k==tuple{0,0,0}){//不保存空区块
            fs::remove(make_path(filename));
            return;
        }
        ofstream fout(make_path(filename+"(保存中)"),ios::binary);
        Block same={BlockType::air,0};
        uint8_t s=0;
        for(int y=0; y<=127; y++)
            for(int x=0; x<=15; x++)
                for(int z=0; z<=15; z++) {
                    if(chunk[x][y][z]==same&&s<255)s++;//统计连续的相同方块个数
                    else {//当当前方块种类变化时，结束统计并写入硬盘
                        save_block(s,fout,same);
                        same=chunk[x][y][z];
                        s=1;
                    }
                    if(k==make_tuple(x,y,z)) {
                        save_block(s,fout,same);
                        s=0;
                        x=y=z=128;
                    }
                }
        if(s>0)save_block(s,fout,same);
        fout.close();
        fs::rename(make_path(filename+"(保存中)"),make_path(filename+"(保存完成)"));
        fs::remove(make_path(filename));
        fs::rename(make_path(filename+"(保存完成)"),make_path(filename));
    }
    void recal_open_air(ivec2 name){//其他成员函数在调用此函数时，必须先 lock_guard<sms::shared_mutex>write(protect_chunk);，且保证chunk中有该区块
        const Chunk& ck=chunk[name];
        auto& open=open_air[name];
        for(size_t x=0;x<16;x++)
            for(size_t z=0;z<16;z++){
                int y=127;while(y>=0&&chunk[name][x][y][z].type==BlockType::air)y--;
                auto& op=open[x][z];
                if(y<0)op=nullopt;
                else op=y;
            }
    }
    void cache_chunk(ivec2 name) { //其他成员函数在调用此函数时，必须先 lock_guard<sms::shared_mutex>write(protect_chunk);
        if(chunk.contains(name))return;
        auto save_chunk_to_chunks=[&](ivec2 name,Chunk& chunk){
            lock_guard<sms::shared_mutex>write_to_chunks(protect_chunks);
            chunks[name]=move(compress_chunk(chunk));
            unsaved.insert(name);
            chunks_order.push_back(name);//更新使用活跃顺序
            if(chunks.size()>=max_chunks_size) {//反向LRU淘汰
                ivec2 save_name=chunks_order.front();
                if(unsaved.contains(save_name)) {
                    lock_guard<sms::shared_mutex>write_to_disk(protect_disk);
                    save_compressed_chunk(save_name,chunks.at(save_name));
                    unsaved.erase(save_name);
                }
                chunks.erase(save_name);
                chunks_order.erase(save_name);
            }
        };
        bool cached=false;
        {
            shared_lock<sms::shared_mutex>read(protect_chunks);
            if(auto it=chunks.find(name);it!=chunks.end()){
                try {
                    decompress_chunk(it->second,chunk[name]);
                    cached=true;
                } catch(...) {
                    chunk.erase(name);
                    throw;
                }
            }
        }
        if(!cached) {//如果chunks没有该区块，则从硬盘读取区块文件
            {
                lock_guard<sms::shared_mutex>write(protect_disk);
                if(fs::exists(make_path(to_str(name)+"(保存完成)"))) {
                    fs::remove(make_path(to_str(name)));
                    fs::rename(make_path(to_str(name)+"(保存完成)"),make_path(to_str(name)));
                }
            }
            auto& loaded=chunk.try_emplace(name).first->second; // 在缓存内直接构造空区块
            if(fs::exists(make_path(to_str(name)))) {
                shared_lock<sms::shared_mutex>read(protect_disk);
                ifstream fin(make_path(to_str(name)),ios::binary);
                if(!fin)throw runtime_error("错误：无法打开区块文件");
                else {//读取文件到chunk
                    uint8_t s=0;
                    Block same{BlockType::air,0};
                    string str;
                    bool end=0;//是否已到达文件末尾
#ifdef need_block_check//在调试阶段检查方块id是否越界
#define block_check(name,x,y,z,block,branch) if(block.first>=BlockType::COUNT){\
    string error=format("cache_chunk在分支{}中发生错误：不存在的方块id：{}。位置：区块({},{})，相对坐标({},{},{})。将替换为空气",branch,int(block.first),name.x,name.z,x,y,z);\
    block.first=BlockType::air;\
    Error(error);\
}
#else
#define block_check(name,x,y,z,block,branch)
#endif
                    /*auto block_check=[](ivec2& name,int& x,int& y,int& z,Block& block,const string& branch){
                        if(block.first>=BlockType::COUNT){
                            string error=format("cache_chunk在分支{}中发生错误：不存在的方块id：{}。位置：区块({},{})，相对坐标({},{},{})。将替换为空气",branch,int(block.first),name.x,name.z,x,y,z);
                            block.first=BlockType::air;
                            Error(error);
                        }
                    };*/
                    for(int y=0; y<=127; y++)
                        for(int x=0; x<=15; x++)
                            for(int z=0; z<=15; z++) {
                                Block& block=loaded[x][y][z];
                                if(end) {
                                    block=Block(BlockType::air,0);
                                    block_check(name,x,y,z,block,"end");
                                    continue;
                                }
                                if(s>0) {
                                    block=same;
                                    s--;
                                    block_check(name,x,y,z,block,"s>0");
                                    continue;
                                }
                                if(!fin.read((char*)&s,sizeof(s))) {
                                    end=1;
                                    block={BlockType::air,0};
                                    continue;
                                }
                                fin.read((char*)&same.type,sizeof(same.type));
                                fin.read((char*)&same.sv,sizeof(same.sv));
                                block=same;
                                block_check(name,x,y,z,block,"Default");
                                s--;
                            }
                    fin.close();
#undef block_check
                }
            }
        }
        chunk_order.push_back(name);
        if(!open_air.contains(name))recal_open_air(name);

        // ---- 整块小地图采样（懒加载：仅首次处理该区块时执行）----
        // 只有实际写出了像素才置 minimap_updated；区块完全在图层范围外时
        // 仍插入 minimap_computed（表示"已处理"），但不标记更新。
        if(!minimap_computed.contains(name)) {
            lock_guard<sms::shared_mutex>write_to_minimap(protect_minimap);
            int x0=max(name.x*16,minimap_min_x);
            int x1=min(name.x*16+15,minimap_max_x);
            int z0=max(name.y*16,minimap_min_z);
            int z1=min(name.y*16+15,minimap_max_z);
            if(x0<=x1&&z0<=z1) {
                for(int wx=x0; wx<=x1; ++wx) {
                    for(int wz=z0; wz<=z1; ++wz) {
                        int lx=wx&15,lz=wz&15;
                        auto& op=open_air[name][lx][lz];
                        u8ivec4 color={0,0,0,0};
                        if(op.has_value())
                            color=block_top_average_color[int(chunk[name][lx][*op][lz].type)];
                        minimap[map_index(wx,wz)]=color;
                    }
                }
                minimap_updated.store(true,memory_order_relaxed);
            }
            minimap_computed.insert(name);
        }
        // -----------------------------------------------------------------

        if(chunk.size()>=max_chunk_size) {//chunk超限时删去最旧元素
            ivec2 save_name=chunk_order.front();
            if(changed.contains(save_name)||!chunks.contains(save_name))save_chunk_to_chunks(save_name,chunk[save_name]);
            chunk.erase(save_name); changed.erase(save_name); chunk_order.erase(save_name);
        }
    }
    void cache_chunk(int x,int z) {
        cache_chunk({floor(x/16.0),floor(z/16.0)});
    }
public:
    /// @brief 小地图是否有更新：只有当整块采样或 write 单列刷新实际写出了像素时才置 true。
    ///        UI 侧可通过 exchange(false) 一次性消费；数据可见性由 protect_minimap 保证。
    atomic<bool> minimap_updated{false};

    /// @brief 小地图图层像素尺寸，供 UI 侧计算屏幕缩放系数与长宽比
    static ivec2 minimap_size(){ return {minimap_w,minimap_h}; }
    /// @brief 小地图覆盖的世界 x 范围（首、末方块坐标），用于把世界坐标线性映射到地图像素
    /// @return {x 最小值, x 最大值}，均为方块坐标
    static ivec2 minimap_x_range(){ return {minimap_min_x,minimap_max_x}; }
    /// @brief 小地图覆盖的世界 z 范围（首、末方块坐标），用于把世界坐标线性映射到地图像素
    /// @return {z 最小值, z 最大值}，均为方块坐标
    static ivec2 minimap_z_range(){ return {minimap_min_z,minimap_max_z}; }

    /// <summary>
    /// 保存一个"已被修改"的区块到磁盘。
    /// 多线程版本的后台循环与单线程版本的按帧推进共用此函数。
    /// </summary>
    /// <returns>true 表示本次确实保存了一个区块；false 表示当前没有待写数据</returns>
    bool save_one_changed_chunk() {
        {
            shared_lock<sms::shared_mutex>read(protect_chunk);
            if(changed.empty())return false;
        }
        unique_lock<sms::shared_mutex>write_to_disk(protect_disk,defer_lock);
        unique_lock<sms::shared_mutex>write_to_chunk(protect_chunk,defer_lock);
        lock(write_to_disk,write_to_chunk);//同时上锁，避免死锁
        if(changed.empty())return false;//避免*changed.begin()内存越界
        ivec2 name=*changed.begin();
        changed.erase(name);//该操作视为修改了chunk体系
        auto ram=make_unique<Chunk>(chunk.at(name));
        write_to_chunk.unlock();
        save_chunk(name,*ram);
        return true;
    }
    /// <summary>
    /// 把磁盘缓存中一份已解压的区块数据写回磁盘。
    /// 多线程版本的后台循环与单线程版本的按帧推进共用此函数。
    /// </summary>
    /// <returns>true 表示本次确实保存了一个区块；false 表示当前没有待写数据</returns>
    bool save_one_cached_chunk() {
        {
            shared_lock<sms::shared_mutex>read(protect_chunks);
            if(unsaved.empty())return false;
        }
        unique_lock<sms::shared_mutex>write_to_disk(protect_disk,defer_lock);
        unique_lock<sms::shared_mutex>write_to_chunks(protect_chunks,defer_lock);
        shared_lock<sms::shared_mutex>read_chunk(protect_chunk,defer_lock);
        lock(write_to_disk,write_to_chunks,read_chunk);//同步保护 changed 与压缩缓存
        if(unsaved.empty())return false;//避免*unsaved.begin()内存越界
        ivec2  name=*unsaved.begin();
        unsaved.erase(name);
        if(changed.contains(name)){//chunk有更新，chunks部分作废
            chunks.erase(name); chunks_order.erase(name);
        }
        else{
            vector<char>ram=chunks.at(name);
            write_to_chunks.unlock();
            read_chunk.unlock();
            save_compressed_chunk(name,ram);
        }
        return true;
    }
#if SMS_MULTI_THREAD
    void auto_save_chunk_to_disk() {
        try{
            region_init.acquire();
            while(1) {
                if(!save_one_changed_chunk())
                    this_thread::sleep_for(chrono::seconds(1));
            }
        }
        catch(const exception& e){
            Error("auto_save_chunk_to_disk中发生错误："+string(e.what()));
        }
        catch(...) {
            Error("auto_save_chunk_to_disk中发生未知错误");
        }
    }
    void auto_save_chunks_to_disk() {
        try{
            region_init.acquire();
            while(1) {
                if(!save_one_cached_chunk())
                    this_thread::sleep_for(chrono::seconds(1));
            }
        }
        catch(const exception& e){
            Error("auto_save_chunks_to_disk中发生错误："+string(e.what()));
        }
        catch(...) {
            Error("auto_save_chunks_to_disk中发生未知错误");
        }
    }
#endif
    /// <summary>
    /// 单线程版本：由主线程每帧调用，每满一秒落盘一个区块。
    /// 与多线程版本共用 save_one_*，落盘顺序一致，只是把节奏交给主循环。
    /// </summary>
    void frame_tick() {
#if !SMS_MULTI_THREAD
        static steady_clock::time_point last=steady_clock::now();
        const auto now=steady_clock::now();
        if(now-last<chrono::seconds(1))return;
        last=now;
        try{
            if(!save_one_changed_chunk())save_one_cached_chunk();
        }
        catch(const exception& e){
            Error("自动存档中发生错误："+string(e.what()));
        }
#endif
    }
    chunks_struct() {
#if !defined(NO_RENDER) && SMS_MULTI_THREAD
        thread(&chunks_struct::auto_save_chunk_to_disk,this).detach();
        thread(&chunks_struct::auto_save_chunks_to_disk,this).detach();
#endif
    }
    void save() {//保存所有区块到硬盘
        unique_lock<sms::shared_mutex>write_disk(protect_disk,defer_lock);
        unique_lock<sms::shared_mutex>write_chunk(protect_chunk,defer_lock);
        unique_lock<sms::shared_mutex>write_chunks(protect_chunks,defer_lock);
        lock(write_disk,write_chunk,write_chunks);
        while(!unsaved.empty()) {
            ivec2 name=*unsaved.begin();
            if(changed.contains(name)){//chunk有更新，chunks部分作废
                chunks.erase(name); chunks_order.erase(name);
            }
            else save_compressed_chunk(name,chunks.at(name));
            unsaved.erase(name);
        }
        while(!changed.empty()) {
            ivec2  name=*changed.begin();
            save_chunk(name,chunk[name]);
            changed.erase(name);
        }
    }
    const Block operator()(int x,int y,int z) {//只用于读取，不用于写入（因为不会触发changed）
        //LOGI("debug_sign operator() call");
        if(y<-Ydelta||y>max_Y)return {BlockType::air,0};
        ivec2 name={floor(x/16.0),floor(z/16.0)};
        shared_lock<sms::shared_mutex>read(protect_chunk);//保护判断chunk.contains(name)
        if(!chunk.contains(name)) {
            read.unlock();
            lock_guard<sms::shared_mutex>write(protect_chunk);
            cache_chunk(x,z);
            return chunk[name][x&15][y+Ydelta][z&15];
        }
        return chunk[name][x&15][y+Ydelta][z&15];
    }
    const Block operator()(float x,float y,float z) {
        return this->operator()(int(floor(x)),int(floor(y)),int(floor(z)));
    }
    const Block operator()(vec3 pos) {
        return this->operator()(int(floor(pos.x)),int(floor(pos.y)),int(floor(pos.z)));
    }
    // 在锁内复制到独立的堆内存。解锁后即使原区块被淘汰，渲染和导航仍能安全读取。
    unique_ptr<const Chunk> snapshot_chunk(ivec2 name) {
        {
            shared_lock<sms::shared_mutex>read(protect_chunk);
            if(auto it=chunk.find(name);it!=chunk.end())
                return make_unique<Chunk>(it->second);
        }
        lock_guard<sms::shared_mutex>write(protect_chunk);
        cache_chunk(name);
        return make_unique<Chunk>(chunk.at(name));
    }
    bool is_open_air(int x,int y,int z){//返回该方块及以上是否全为空（露天）
        ivec2 name={floor(x/16.0),floor(z/16.0)};
        optional<uint8_t>* op=nullptr;
        shared_lock<sms::shared_mutex>read(protect_chunk);//保护判断open_air.contains(name)
        if(!open_air.contains(name)) {
            read.unlock();
            lock_guard<sms::shared_mutex>write(protect_chunk);
            cache_chunk(name);
            op=&open_air[name][x&15][z&15];
        }
        else op=&open_air[name][x&15][z&15];
        if(!op->has_value())return true;
        else return y+Ydelta>op->value();
    }
    int get_open_air_weight(ivec3 pos){
        int basic_weight;
        switch(stage.settings.huge_open_air_weight){
        case 0:basic_weight=1;break;//关闭
        case 1:basic_weight=20;break;//开启
        case 2:{//自动权衡
            if(!stage.world.navigating){ basic_weight=1;break; }

            // 方式一：靠近终点时提高权值基准
           // 距离终点 100 以内权值为 20，200 以外为 1，中间线性插值
            basic_weight=clamp<int>(linear_map(
                Distance(stage.world.destination.center()-ivec3(player.position)),
                100,200,20,1),//映射参数
                1,20);//钳制参数

            // 方式二：靠近玩家时提高权值基准
             // 距离玩家 30 以内权值为 20，60 以外为 1，中间线性插值
            int weight_near_player=clamp<int>(linear_map(
                Distance(vec3(pos)-player.position),
                30,60,20,1),
                1,20);

            // 最终权值基准取两路的最大值，兼顾"近处避雨"与"临近终点收尾"
            basic_weight=max(basic_weight,weight_near_player);
            break;
        }
        }
        if(is_open_air(pos.x,pos.y,pos.z))return basic_weight*20;//露天方块
        ivec2 name(pos.x/16.0,pos.z/16.0);
        cache_chunk(name);
        int h=pos.y;while(chunk[name][pos.x&15][h+Ydelta][pos.z&15].type==BlockType::air&&h>=-Ydelta)h++;//找到该方块上方第一个非空气方块
        array<array<optional<uint8_t>,3>,3>open;//储存周围3*3格的露天方块最高y值
        if(contains(pos.x&15,1,14)&&contains(pos.z&15,1,14)){//pos在区块内部
            for(int dx=-1;dx<=1;dx++)
                for(int dz=-1;dz<=1;dz++)
                    if(dx!=0||dz!=0)
                        open[dx+1][dz+1]=open_air[name][(pos.x&15)+dx][(pos.z&15)+dz];
        }
        else{
            unordered_map<ivec2,vector<ivec2>>order;//按所属区块划分访问顺序以加速
            for(int dx=-1;dx<=1;dx++)
                for(int dz=-1;dz<=1;dz++)
                    if(dx!=0||dz!=0)
                        order[ivec2((pos.x+dx)/16.0,(pos.z+dz)/16.0)].emplace_back(dx,dz);
            for(auto& [chunk_name,dpositions]:order){
                shared_lock<sms::shared_mutex>read(protect_chunk);
                if(!open_air.contains(chunk_name)) {
                    read.unlock();
                    lock_guard<sms::shared_mutex>write(protect_chunk);
                    cache_chunk(chunk_name);
                    for(auto& d:dpositions)
                        open[d.x+1][d.z+1]=open_air[chunk_name][(pos.x+d.x)&15][(pos.z+d.z)&15];
                }
                else for(auto& d:dpositions)
                    open[d.x+1][d.z+1]=open_air[chunk_name][(pos.x+d.x)&15][(pos.z+d.z)&15];
            }
        }

        int weight=0;
        for(int dx=-1;dx<=1;dx++)
            for(int dz=-1;dz<=1;dz++)
                if(dx!=0||dz!=0){
                    auto& op=open[dx+1][dz+1];
                    if(!op.has_value()||op.value()+1<h)
                        weight+=(dx*dz?1:2)*basic_weight;//角落为basic_weight，接壤边为basic_weight*2
                }
        return weight;//weight最高为basic_weight*12
    }

    // ================= 小地图读取接口 =================
    /// @brief 单像素查询；越界返回 {0,0,0,0}。
    u8ivec4 get_minimap_color(int x,int z) const {
        if(x<minimap_min_x||x>minimap_max_x||z<minimap_min_z||z>minimap_max_z)
            return u8ivec4{0,0,0,0};
        shared_lock<sms::shared_mutex>read(protect_minimap);
        return minimap[map_index(x,z)];
    }
    /// @brief 区域拷贝；返回值尺寸固定为 w*h（行优先，out[(dz)*w+dx] 对应世界坐标 (x0+dx, z0+dz)）。
    ///        请求区域中落在图层范围外的像素填 {0,0,0,0}。
    vector<u8ivec4> copy_minimap_region(int x0,int z0,int w,int h) const {
        vector<u8ivec4>out(size_t(max(w,0))*size_t(max(h,0)),u8ivec4{0,0,0,0});
        if(w<=0||h<=0)return out;
        shared_lock<sms::shared_mutex>read(protect_minimap);
        for(int dz=0; dz<h; ++dz) {
            int wz=z0+dz;
            if(wz<minimap_min_z||wz>minimap_max_z)continue;
            for(int dx=0; dx<w; ++dx) {
                int wx=x0+dx;
                if(wx<minimap_min_x||wx>minimap_max_x)continue;
                out[size_t(dz)*w+dx]=minimap[map_index(wx,wz)];
            }
        }
        return out;
    }
    /// @brief 整体快照拷贝，供 UI 每帧整体重绘时避免多次加锁。
    vector<u8ivec4> snapshot_minimap() const {
        shared_lock<sms::shared_mutex>read(protect_minimap);
        return minimap;
    }
    // =================================================

    void (*on_chunk_write)(ivec2)=nullptr;//方块写入时的可选通知回调（用于导航区块缓存失效）
    // 只读提取区块内每列的非空气方块位掩码
    void read_solid_columns(ivec2 name,uint64_t (&solid_lo)[256],uint64_t (&solid_hi)[256]){
        memset(solid_lo,0,sizeof(solid_lo));
        memset(solid_hi,0,sizeof(solid_hi));
        const auto snapshot=snapshot_chunk(name);
        const Chunk& ck=*snapshot;
        for(int x=0;x<16;++x){
            for(int z=0;z<16;++z){
                const int idx=(x<<4)|z;
                uint64_t slo=0,shi=0;
                for(int y=0;y<64;++y)
                    if(ck[x][y][z].type!=BlockType::air)slo|=(1ULL<<y);
                for(int y=64;y<128;++y)
                    if(ck[x][y][z].type!=BlockType::air)shi|=(1ULL<<(y-64));
                solid_lo[idx]=slo;
                solid_hi[idx]=shi;
            }
        }
    }
    void write(int x,int y,int z,Block block,bool cal);//用于程序内部写入方块
}; inline chunks_struct chunks;


struct GPUFace {
    int32_t position[3];//绝对坐标 (1/16精度)
    uint16_t delta[2];//面的宽和高 (1/16精度)
    BlockType id;//方块类型
    uint8_t sv;//方块状态值
    Facing face;//朝向
    //uint8_t padding[2];//显式填充，补齐到16字节以保证4字节对齐
};
//为了能够直接将GPUFace数组上传到GPU，GPUFace必须满足以下条件：
static_assert(is_standard_layout_v<GPUFace>,"必须是标准布局");
static_assert(is_trivially_copyable_v<GPUFace>,"必须是平凡可复制");
static_assert(sizeof(GPUFace)%4==0,"大小必须是4的倍数");
/// <summary>
/// 读取二进制位，判断第 n 位是否为 1。
/// </summary>
/// <param name="a">要读取的整数</param>
/// <param name="n">位索引，从0开始</param>
/// <returns>如果第 n 位为1则返回true，否则返回false</returns>
bool read_bin(auto a,int n){
    return a&(1<<n);
}
int read_bin(auto a,int start,int l){//取得二进制的从第start开始的l位
    return (a>>start)&((1<<l)-1);
}
// ================= 方块碰撞箱（Box）基础设施 =================
// 由 faces_struct 独立封装而来，面合并（merge_faces）与物理引擎（control / point_block）共用。
// 方块内部坐标范围 0~16，单位为 1/16 m，与渲染精度一致。

/// <summary>
/// 方块局部的长方体（方块内部坐标范围 0~16，单位为 1/16）。
/// </summary>
struct Box {
    ivec3 min;///< 最小角坐标（含）
    ivec3 max;///< 最大角坐标（不含）
};
// 最大支持的 Box 数量
static constexpr int MAX_BOXES_PER_BLOCK=10;

// 固定大小的 Box 列表，避免 vector 动态分配
struct BoxList {
    Box boxes[MAX_BOXES_PER_BLOCK];
    uint8_t count=0;
};


// 核心生成逻辑（仅当缓存未命中时调用一次）
inline BoxList generate_boxes(BlockType type,uint8_t sv) {// 辅助函数：绕方块中轴 (Y轴) 逆时针旋转 90 度
    auto rotate_box_90=[](Box b) {
        return Box{
            {16-b.max.z,b.min.y,b.min.x},
            {16-b.min.z,b.max.y,b.max.x}
        };
    };
    auto rotate_box=[&](Box b,int times) {
        for(int i=0; i<times; i++)b=rotate_box_90(b);
        return b;
    };
    // dir: 0(北), 1(南), 2(西), 3(东)
    static const int rotations[]={0,2,3,1};
    BoxList list;
    switch(type) {
    /**/case BlockType::smooth_stone_slab:
    case BlockType::polished_andesite_slab:
    case BlockType::polished_diorite_slab:
    case BlockType::polished_deepslate_slab:
        list.count=1;
        switch(sv){
        case 0:list.boxes[0]={{0,0,0},{16,8,16}}; break;//bottom
        case 1:list.boxes[0]={{0,8,0},{16,16,16}}; break;//top
        case 2:list.boxes[0]={{0,0,0},{16,16,16}}; break;//double
        }
        break;
    case BlockType::stairs:
    case BlockType::polished_andesite_stairs:
    case BlockType::granite_stairs: {
        // 解码 sv
        int dir=sv&0x03;           // 0=北, 1=南, 2=西, 3=东
        int half=(sv>>2)&0x01;   // 0=bottom, 1=top
        int shape=(sv>>3)&0x07;  // 形状



        Box base_boxes[MAX_BOXES_PER_BLOCK];
        int num_boxes=0;

        // 1. 统一的完整底座 (所有形状共用)
        base_boxes[num_boxes++]={{0,0,0},{16,8,16}};

        // 2. 上半部分的特殊台阶（以 facing=north 为基准）
        // 此时正面朝北(z=0)，阶梯朝南(z=16)
        if(shape==0) { // straight (直梯)
            // 占据整个前半部分
            base_boxes[num_boxes++]={{0,8,0},{16,16,8}};
        }
        else if(shape==1) { // inner_left (内左转角)
            // 包含前半部分 + 左后部分
            base_boxes[num_boxes++]={{0,8,0},{16,16,8}};
            base_boxes[num_boxes++]={{0,8,8},{8,16,16}};
        }
        else if(shape==2) { // inner_right (内右转角)
            // 包含前半部分 + 右后部分
            base_boxes[num_boxes++]={{0,8,0},{16,16,8}};
            base_boxes[num_boxes++]={{8,8,8},{16,16,16}};
        }
        else if(shape==3) { // outer_left (外左转角)
            // 只有左前部分有上层方块
            base_boxes[num_boxes++]={{0,8,0},{8,16,8}};
        }
        else if(shape==4) { // outer_right (外右转角)
            // 只有右前部分有上层方块
            base_boxes[num_boxes++]={{8,8,0},{16,16,8}};
        }

        // 3. 根据 dir 决定逆时针旋转次数
        int rot_count=rotations[dir];

        // 4. 旋转并处理 half 翻转
        for(int i=0; i<num_boxes; ++i) {
            Box b=base_boxes[i];
            for(int r=0; r<rot_count; ++r) {
                b=rotate_box_90(b);
            }
            if(half==1) { // 倒置 (top)
                int temp=b.min.y;
                b.min.y=16-b.max.y;
                b.max.y=16-b.min.y;
                b.max.y=16-temp; // 修正上面的写法
            }
            list.boxes[list.count++]=b;
        }
        break;
    }
    case BlockType::red_carpet:
    case BlockType::lime_carpet:
    case BlockType::light_gray_carpet:
    case BlockType::brown_carpet:
    case BlockType::cyan_carpet:
    case BlockType::white_carpet:
        list.count=1;
        list.boxes[0]={{0,0,0},{16,1,16}};
        break;
    case BlockType::oak_fence:
    case BlockType::spruce_fence:
    case BlockType::acacia_fence:{
        list.count=1;
        list.boxes[0]={{6,0,6},{10,16,10}};
        int num_boxes=0;
        if(read_bin(sv,0))list.boxes[num_boxes+1]={{7,6,0},{9,9,6}},list.boxes[num_boxes+2]={{7,12,0},{9,15,6}},num_boxes+=2;
        if(read_bin(sv,1))list.boxes[num_boxes+1]={{7,6,10},{9,9,16}},list.boxes[num_boxes+2]={{7,12,10},{9,15,16}},num_boxes+=2;
        if(read_bin(sv,2))list.boxes[num_boxes+1]={{0,6,7},{6,9,9}},list.boxes[num_boxes+2]={{0,12,7},{6,15,9}},num_boxes+=2;
        if(read_bin(sv,3))list.boxes[num_boxes+1]={{10,6,7},{16,9,9}},list.boxes[num_boxes+2]={{10,12,7},{16,15,9}},num_boxes+=2;
        list.count+=num_boxes;
        break;
    }
    case BlockType::black_glass_pane:{
        list.count=1;
        list.boxes[0]={{7,0,7},{9,16,9}};
        int num_boxes=0;
        if(read_bin(sv,0))list.boxes[num_boxes+1]={{7,0,0},{9,16,7}},num_boxes+=1;
        if(read_bin(sv,1))list.boxes[num_boxes+1]={{7,0,9},{9,16,16}},num_boxes+=1;
        if(read_bin(sv,2))list.boxes[num_boxes+1]={{0,0,7},{7,16,9}},num_boxes+=1;
        if(read_bin(sv,3))list.boxes[num_boxes+1]={{9,0,7},{16,16,9}},num_boxes+=1;
        list.count+=num_boxes;
        break;
    }
    case::BlockType::brick_wall:{
        list.count=0;

        // 1. 中心立柱：无条件存在
        list.boxes[list.count++]={{4,0,4},{12,16,12}};

        // 2. 四向连接臂
        // 北向基准臂：low 高 8，tall 高 16
        Box arm_low={{5,0,0},{11,8,4}};
        Box arm_tall={{5,0,0},{11,16,4}};

        // 按旋转链 N → E → S → W 的顺序访问；
        // 各方向在 sv 中的起始位（对应 Python：north bit0, south bit2, west bit4, east bit6）
        static const int shift[4]={0,6,2,4}; // N, E, S, W

        for(int d=0; d<4; ++d) {
            const int conn=(sv>>shift[d])&0x03; // 0=none, 1=low, 2=tall
            if(conn==1) {
                list.boxes[list.count++]=arm_low;
            }
            else if(conn==2) {
                list.boxes[list.count++]=arm_tall;
            }
            // 0 或其他值：视为 none，不生成臂
            arm_low=rotate_box_90(arm_low);
            arm_tall=rotate_box_90(arm_tall);
        }
        break;
    }
    default:
        // 其余方块按完整方块处理
        list.count=1;
        list.boxes[0]={{0,0,0},{16,16,16}};
        break;
    }
    return list;
}



/// <summary>
/// 获取一个方块的所有碰撞箱（方块内部坐标 0~16，1/16 精度），带线程安全缓存。
/// </summary>
/// <param name="type">方块类型</param>
/// <param name="sv">方块特殊值，楼梯用低 2 位表示朝向</param>
/// <returns>覆盖该方块实体的 Box 列表。</returns>
inline const BoxList& get_block_boxes(BlockType type,uint8_t sv) {
    static unordered_map<uint32_t,BoxList> boxes_cache;//Key 为 BlockType << 8 | sv
    static sms::shared_mutex boxes_cache_mutex;//面合并后台线程与物理引擎主线程会并发访问，需要保护
    uint32_t key=(uint32_t(type)<<8)|sv;
    {
        shared_lock<sms::shared_mutex> read(boxes_cache_mutex);
        auto it=boxes_cache.find(key);
        if(it!=boxes_cache.end())return it->second;
    }
    unique_lock<sms::shared_mutex> write(boxes_cache_mutex);
    //unordered_map 插入不会使既有元素的引用失效，返回引用安全
    return boxes_cache.emplace(key,generate_boxes(type,sv)).first->second;
}

/// <summary>
/// 判断方块是否为完整方块（碰撞箱恰为一个充满整个方块的 Box）。完整方块可走快速路径。
/// </summary>
inline bool is_full_cube(BlockType type,uint8_t sv) {
    const BoxList& list=get_block_boxes(type,sv);
    return list.count==1&&list.boxes[0].min==ivec3(0,0,0)&&list.boxes[0].max==ivec3(16,16,16);
}

class faces_struct {
private:
    array<vector<GPUFace>, 3> m_result;
    vector<GPUFace> m_buckets[6];
    sms::mutex m_merge_mutex;

    // ================= 面合并辅助结构体与函数 =================


    /// <summary>
    /// 16x16 微元的位掩码，用 4 个 uint64_t 表示一个面上每个 1/16 微元是否可见。
    /// 位索引按行优先计算：idx = v * 16 + u，其中 u 为横向、v 为纵向。
    /// </summary>
    struct FaceMask {
        uint64_t bits[4];///< 可见位，1 表示该微元仍然可见

        /// <summary>构造时把所有微元都置为可见。</summary>
        FaceMask() { bits[0] = bits[1] = bits[2] = bits[3] = 0xFFFFFFFFFFFFFFFFULL; }

        /// <summary>判断掩码中是否已经没有任何可见微元。</summary>
        /// <returns>全部微元都被剔除时返回 true。</returns>
        bool is_empty() const { return (bits[0] | bits[1] | bits[2] | bits[3]) == 0; }

        /// <summary>
        /// 剔除一个矩形区域（支持跨越 uint64_t 边界），用于把被遮挡的微元置为不可见。
        /// </summary>
        /// <param name="u">矩形起始横向坐标（会被裁剪到 0~16）</param>
        /// <param name="v">矩形起始纵向坐标（会被裁剪到 0~16）</param>
        /// <param name="w">矩形宽度，必须为正</param>
        /// <param name="h">矩形高度，必须为正</param>
        void cull_rect(int u, int v, int w, int h) {
            // 先裁剪到 16x16 边界内，避免越界写位
            if (u < 0) { w += u; u = 0; }
            if (v < 0) { h += v; v = 0; }
            if (u + w > 16) w = 16 - u;
            if (v + h > 16) h = 16 - v;
            if (w <= 0 || h <= 0) return;

            for (int y = v; y < v + h; ++y) {
                int idx_start = y * 16 + u;
                int word_start = idx_start / 64;
                int bit_start = idx_start % 64;
                int word_end = (idx_start + w - 1) / 64;
                int bit_end = (idx_start + w - 1) % 64;

                if (word_start == word_end) {
                    // 整段落在同一个 uint64_t 内，一次掩码即可
                    uint64_t m = ((1ULL << w) - 1) << bit_start;
                    bits[word_start] &= ~m;
                } else {
                    // 跨越字边界：分别处理首段、中间整字、尾段
                    uint64_t m1 = ((1ULL << (64 - bit_start)) - 1) << bit_start;
                    bits[word_start] &= ~m1;
                    for (int i = word_start + 1; i < word_end; ++i) bits[i] = 0;
                    uint64_t m2 = (1ULL << (bit_end + 1)) - 1;
                    bits[word_end] &= ~m2;
                }
            }
        }
    };
    /// <summary>
    /// 用一个遮挡 Box 去剔除当前面的掩码，只在该 Box 与当前面共面时生效。
    /// </summary>
    /// <param name="mask">当前面的可见性掩码，会被原地修改</param>
    /// <param name="face">当前面朝向</param>
    /// <param name="current_box">当前面所属的 Box</param>
    /// <param name="ob">可能造成遮挡的 Box</param>
    void cull_face_with_box(FaceMask& mask,Facing face,const Box& current_box,const Box& ob) {
        switch(face) {
        case Facing::Up: // 看上面，邻居底面(min.y)贴当前顶面(max.y)
            if(ob.min.y==current_box.max.y) mask.cull_rect(ob.min.x,ob.min.z,ob.max.x-ob.min.x,ob.max.z-ob.min.z);
            break;
        case Facing::Down: // 看下面，邻居顶面(max.y)贴当前底面(min.y)
            if(ob.max.y==current_box.min.y) mask.cull_rect(ob.min.x,ob.min.z,ob.max.x-ob.min.x,ob.max.z-ob.min.z);
            break;
        case Facing::East: // 看东面，邻居西面(min.x)贴当前东面(max.x)
            if(ob.min.x==current_box.max.x) mask.cull_rect(ob.min.z,ob.min.y,ob.max.z-ob.min.z,ob.max.y-ob.min.y);
            break;
        case Facing::West: // 看西面，邻居东面(max.x)贴当前西面(min.x)
            if(ob.max.x==current_box.min.x) mask.cull_rect(ob.min.z,ob.min.y,ob.max.z-ob.min.z,ob.max.y-ob.min.y);
            break;
        case Facing::South: // 看南面，邻居北面(min.z)贴当前南面(max.z)
            if(ob.min.z==current_box.max.z) mask.cull_rect(ob.min.x,ob.min.y,ob.max.x-ob.min.x,ob.max.y-ob.min.y);
            break;
        case Facing::North: // 看北面，邻居南面(max.z)贴当前北面(min.z)
            if(ob.max.z==current_box.min.z) mask.cull_rect(ob.min.x,ob.min.y,ob.max.x-ob.min.x,ob.max.y-ob.min.y);
            break;
        }
    }

    /// <summary>
    /// 从掩码中提取连续可见的微元，生成 GPUFace 并放入指定桶中。
    /// </summary>
    /// <param name="mask">该面的可见性掩码</param>
    /// <param name="box">当前面所属的 Box（用于取面所在的平面坐标）</param>
    /// <param name="x">方块在区块内的 x 坐标（0~15）</param>
    /// <param name="y">方块在区块内的 y 坐标（0~127，含 Ydelta 偏移）</param>
    /// <param name="z">方块在区块内的 z 坐标（0~15）</param>
    /// <param name="block">方块及其特殊值</param>
    /// <param name="face">面朝向</param>
    /// <param name="bucket">输出桶，新生成的 GPUFace 会追加到末尾</param>
    /// <param name="chunk_coord">区块坐标</param>
    void extract_spans_to_bucket(FaceMask mask,const Box& box,int x,int y,int z,Block block,Facing face,vector<GPUFace>& bucket,ivec2 chunk_coord) {
        // 【全量特判】如果掩码全为 1（完全未被遮挡），直接生成一个完整的大面
        const uint64_t full_mask=0xFFFFFFFFFFFFFFFFULL;
        if(mask.bits[0]==full_mask&&mask.bits[1]==full_mask&&
            mask.bits[2]==full_mask&&mask.bits[3]==full_mask) {

            GPUFace f;
            f.id=block.type;
            f.sv=block.sv;
            f.face=face;

            // 根据 Box 的尺寸计算宽度和高度，而不是写死 16
            if(face==Facing::Up||face==Facing::Down) {
                f.delta[0]=box.max.x-box.min.x;
                f.delta[1]=box.max.z-box.min.z;
            }
            else if(face==Facing::North||face==Facing::South) {
                f.delta[0]=box.max.x-box.min.x;
                f.delta[1]=box.max.y-box.min.y;
            }
            else if(face==Facing::West||face==Facing::East) {
                f.delta[0]=box.max.z-box.min.z;
                f.delta[1]=box.max.y-box.min.y;
            }

            int32_t base_x=(chunk_coord.x*16+x)*16;
            int32_t base_y=(y-Ydelta)*16;
            int32_t base_z=(chunk_coord.y*16+z)*16;

            switch(face) {
            case Facing::Up: f.position[0]=base_x+box.min.x; f.position[1]=base_y+box.max.y; f.position[2]=base_z+box.min.z; break;
            case Facing::Down: f.position[0]=base_x+box.min.x; f.position[1]=base_y+box.min.y; f.position[2]=base_z+box.min.z; break;
            case Facing::East: f.position[0]=base_x+box.max.x; f.position[1]=base_y+box.min.y; f.position[2]=base_z+box.min.z; break;
            case Facing::West: f.position[0]=base_x+box.min.x; f.position[1]=base_y+box.min.y; f.position[2]=base_z+box.min.z; break;
            case Facing::South: f.position[0]=base_x+box.min.x; f.position[1]=base_y+box.min.y; f.position[2]=base_z+box.max.z; break;
            case Facing::North: f.position[0]=base_x+box.min.x; f.position[1]=base_y+box.min.y; f.position[2]=base_z+box.min.z; break;
            }
            bucket.push_back(f);
            return;
        }

        // 【二维贪心提取】处理不规则遮挡，直接提取最大矩形
        while(!mask.is_empty()) {
            int start_u=0,start_v=0;
            bool found=false;

            // 寻找第一个可见的微元
            for(int v=0; v<16; ++v) {
                for(int u=0; u<16; ++u) {
                    int idx=v*16+u;
                    if(mask.bits[idx/64]&(1ULL<<(idx%64))) {
                        start_u=u; start_v=v; found=true; break;
                    }
                }
                if(found) break;
            }
            if(!found) break;

            // 向右找最大宽度 w
            int w=0;
            while(start_u+w<16) {
                int idx=start_v*16+(start_u+w);
                if(!(mask.bits[idx/64]&(1ULL<<(idx%64)))) break;
                w++;
            }

            // 向下找最大高度 h（必须保证这一整行都是可见的）
            int h=0;
            while(start_v+h<16) {
                bool row_ok=true;
                for(int i=0; i<w; ++i) {
                    int idx=(start_v+h)*16+(start_u+i);
                    if(!(mask.bits[idx/64]&(1ULL<<(idx%64)))) {
                        row_ok=false; break;
                    }
                }
                if(!row_ok) break;
                h++;
            }

            // 将这个矩形区域从掩码中剔除
            mask.cull_rect(start_u,start_v,w,h);

            // 生成 GPUFace
            GPUFace f;
            f.id=block.type;
            f.sv=block.sv;
            f.face=face;
            f.delta[0]=w;
            f.delta[1]=h;

            int32_t base_x=(chunk_coord.x*16+x)*16;
            int32_t base_y=(y-Ydelta)*16;
            int32_t base_z=(chunk_coord.y*16+z)*16;

            switch(face) {
            case Facing::Up:
                f.position[0]=base_x+start_u; f.position[1]=base_y+box.max.y; f.position[2]=base_z+start_v;
                break;
            case Facing::Down:
                f.position[0]=base_x+start_u; f.position[1]=base_y+box.min.y; f.position[2]=base_z+start_v;
                break;
            case Facing::East:
                f.position[0]=base_x+box.max.x; f.position[1]=base_y+start_v; f.position[2]=base_z+start_u;
                break;
            case Facing::West:
                f.position[0]=base_x+box.min.x; f.position[1]=base_y+start_v; f.position[2]=base_z+start_u;
                break;
            case Facing::South:
                f.position[0]=base_x+start_u; f.position[1]=base_y+start_v; f.position[2]=base_z+box.max.z;
                break;
            case Facing::North:
                f.position[0]=base_x+start_u; f.position[1]=base_y+start_v; f.position[2]=base_z+box.min.z;
                break;
            }
            bucket.push_back(f);
        }
    }

    // 用于完美无截断地表示面的位置
    struct FaceKey {
        int32_t p,v,u;
        uint8_t sv;
        bool operator==(const FaceKey& o) const {
            return p==o.p&&v==o.v&&u==o.u&&sv==o.sv;
        }
    };

    // 自定义高效的哈希函数，复用全局 hash_combine
    struct FaceKeyHash {
        size_t operator()(const FaceKey& k) const {
            size_t h=0;
            hash_combine(h,k.p);
            hash_combine(h,k.v);
            hash_combine(h,k.u);
            hash_combine(h,k.sv);
            return h;
        }
    };

    /// <summary>
    /// 对同一朝向的面做 2D 贪心合并，合并结果直接留在传入的 GPUFace 列表中。
    /// </summary>
    /// <param name="faces">待合并的面列表，合并时会原地把被吞并的面 delta[0] 置 0</param>
    /// <param name="face_dir">这批面的朝向</param>
    /// <param name="result">渲染桶数组：0=不透明，1=透明，2=实例方块</param>
    void greedy_merge(vector<GPUFace>& faces,Facing face_dir,array<vector<GPUFace>,3>& result) {
        if(faces.empty()) return;

        int u_idx=0,v_idx=2;
        if(face_dir==Facing::North||face_dir==Facing::South) { u_idx=0; v_idx=1; }
        else if(face_dir==Facing::West||face_dir==Facing::East) { u_idx=2; v_idx=1; }
        int p_idx=3-u_idx-v_idx;

        auto make_key=[&](const GPUFace& f) {
            return FaceKey{f.position[p_idx],f.position[v_idx],f.position[u_idx],f.sv};
        };

        //构建哈希映射
        unordered_map<FaceKey,GPUFace,FaceKeyHash> map;
        map.reserve(faces.size()*2);
        for(const auto& f:faces) {
            FaceKey key=make_key(f);
            auto it=map.find(key);
            if(it==map.end()||(f.delta[0]*f.delta[1]>it->second.delta[0]*it->second.delta[1])) {
                map[key]=f;
            }
        }

        // 1. 优先纵向合并 (V轴)
        for(auto& [k,f1]:map) {
            if(f1.delta[0]==0) continue;
            while(true) {
                FaceKey target_key=k;
                target_key.v+=f1.delta[1]; // 向下寻找邻居
                auto it=map.find(target_key);
                if(it!=map.end()&&it->second.delta[0]>0) {
                    auto& f2=it->second;
                    if(f1.id==f2.id&&f1.position[p_idx]==f2.position[p_idx]&&f1.delta[0]==f2.delta[0]) {
                        f1.delta[1]+=f2.delta[1];
                        f2.delta[0]=0; // 标记为已吞并
                    }
                    else {
                        break;
                    }
                }
                else {
                    break;
                }
            }
        }

        // 2. 再进行横向合并 (U轴)
        for(auto& [k,f1]:map) {
            if(f1.delta[0]==0) continue;
            while(true) {
                FaceKey target_key=k;
                target_key.u+=f1.delta[0]; // 向右寻找邻居
                auto it=map.find(target_key);
                if(it!=map.end()&&it->second.delta[0]>0) {
                    auto& f2=it->second;
                    // 注意：这里必须保证高度(delta[1])完全一致才能合并
                    if(f1.id==f2.id&&f1.position[p_idx]==f2.position[p_idx]&&f1.delta[1]==f2.delta[1]) {
                        f1.delta[0]+=f2.delta[0];
                        f2.delta[0]=0;
                    }
                    else {
                        break;
                    }
                }
                else {                                     
                    break;
                }
            }
        }

        //推入最终结果：按方块类型分三个渲染层级
        for(const auto& [k,f]:map) {
            if(f.delta[0]==0) continue;
            if(translucent_block.contains(f.id))      result[2].push_back(f);// 半透明：关深度写入
            else if(cutout_block.contains(f.id))      result[1].push_back(f);// 镂空：禁面剔除
            else                                      result[0].push_back(f);// 不透明
        }
    }

    bool calculating=0;
    ivec2 last_player_chunk,player_chunk,calculating_chunk;
    int last_dis;
    size_t last_mode;
    sms::mutex need_change;
    sms::condition_variable cv;
    /// <summary>
    /// 重新计算指定区块的面合并结果。
    /// 流程：Box 拆解 → 位掩码剔除（方块内部 + 跨方块邻居）→ 按朝向分桶的 2D 贪心合并。
    /// </summary>
    /// <param name="chunk_coord">要重算的区块坐标</param>
    void merge_faces(ivec2 chunk_coord) {
        lock_guard<sms::mutex> merge_lock(m_merge_mutex);
        for (int i = 0; i < 6; ++i) m_buckets[i].clear();
        for (int i = 0; i < 3; ++i) m_result[i].clear();

        const auto snapshot=chunks.snapshot_chunk(chunk_coord);
        const Chunk& ck=*snapshot;

        for(int y=0; y<128; ++y) {
            for(int z=0; z<16; ++z) {
                for(int x=0; x<16; ++x) {
                    Block block=ck[x][y][z];
                    if(block.type==BlockType::air)continue;

                    const BoxList& self_boxes=get_block_boxes(block.type,block.sv);

                    for(int b=0; b<self_boxes.count; ++b) {
                        Box self_box=self_boxes.boxes[b];
                        for(int f=0; f<6; ++f) {
                            Facing face=Facing(f);
                            FaceMask mask;

                            // 【新增：根据 Box 裁剪掩码初始范围】确保只处理当前 Box 存在的微元
                            int u_min,u_max,v_min,v_max;
                            if(face==Facing::Up||face==Facing::Down) {
                                u_min=self_box.min.x; u_max=self_box.max.x;
                                v_min=self_box.min.z; v_max=self_box.max.z;
                            }
                            else if(face==Facing::North||face==Facing::South) {
                                u_min=self_box.min.x; u_max=self_box.max.x;
                                v_min=self_box.min.y; v_max=self_box.max.y;
                            }
                            else { // West / East
                                u_min=self_box.min.z; u_max=self_box.max.z;
                                v_min=self_box.min.y; v_max=self_box.max.y;
                            }
                            if(u_min>0) mask.cull_rect(0,0,u_min,16);
                            if(u_max<16) mask.cull_rect(u_max,0,16-u_max,16);
                            if(v_min>0) mask.cull_rect(0,0,16,v_min);
                            if(v_max<16) mask.cull_rect(0,v_max,16,16-v_max);

                            // 1. 内部剔除：同一方块内其它 Box 与当前面共面时，遮挡掉对应微元
                            for(int ob=0; ob<self_boxes.count; ++ob) {
                                if(ob==b)continue;
                                cull_face_with_box(mask,face,self_box,self_boxes.boxes[ob]);
                            }
                            if(mask.is_empty())continue;

                            // 2. 外部剔除：仅当当前面贴到方块边界时才可能被邻居遮挡
                            ivec3 n_pos={x,y,z};
                            if(face==Facing::Down)n_pos.y--;
                            else if(face==Facing::Up)n_pos.y++;
                            else if(face==Facing::North)n_pos.z--;
                            else if(face==Facing::South)n_pos.z++;
                            else if(face==Facing::West)n_pos.x--;
                            else if(face==Facing::East)n_pos.x++;

                            bool touches_boundary=false;
                            if(face==Facing::Down&&self_box.min.y==0)touches_boundary=true;
                            else if(face==Facing::Up&&self_box.max.y==16)touches_boundary=true;
                            else if(face==Facing::North&&self_box.min.z==0)touches_boundary=true;
                            else if(face==Facing::South&&self_box.max.z==16)touches_boundary=true;
                            else if(face==Facing::West&&self_box.min.x==0)touches_boundary=true;
                            else if(face==Facing::East&&self_box.max.x==16)touches_boundary=true;

                            if(touches_boundary) {
                                Block neighbor;
                                if(n_pos.x>=0&&n_pos.x<16&&n_pos.z>=0&&n_pos.z<16&&n_pos.y>=0&&n_pos.y<128) {
                                    neighbor=ck[n_pos.x][n_pos.y][n_pos.z];// 邻居在本区块内
                                }else{
                                    /*// 【测试代码】暂时跳过跨区块查询，直接视为空气，以排查 chunks() 带来的锁开销和性能问题
                                    neighbor={BlockType::air,0};*/
                                    int wx=chunk_coord.x*16+n_pos.x;
                                    int wz=chunk_coord.y*16+n_pos.z;
                                    int wy=n_pos.y-Ydelta;
                                    neighbor=chunks(wx,wy,wz);// 邻居在相邻区块
                                }

                                if((is_clear_block(block.type)&&(is_clear_block(neighbor.type)&&neighbor.type!=BlockType::air)&&(face==Facing::West||face==Facing::North))
                                    ||(!is_clear_block(neighbor.type)||neighbor.type==block.type)) {
                                    const BoxList& n_boxes=get_block_boxes(neighbor.type,neighbor.sv);
                                    // 邻居 Box 平移到当前方块坐标系后再做遮挡剔除
                                    ivec3 shift=ivec3(n_pos.x-x,n_pos.y-y,n_pos.z-z)*16;
                                    for(int nb=0; nb<n_boxes.count; ++nb) {
                                        Box offset_n_box=n_boxes.boxes[nb];
                                        offset_n_box.min+=shift;
                                        offset_n_box.max+=shift;
                                        cull_face_with_box(mask,face,self_box,offset_n_box);
                                    }
                                }
                            }

                            // 3. 提取：把仍可见的微元按行拆成横向连续段，压入对应朝向的桶
                            if(!mask.is_empty()) {
                                extract_spans_to_bucket(mask,self_box,x,y,z,block,face,m_buckets[f],chunk_coord);
                            }
                        }
                    }
                }
            }
        }

        // 分朝向做 2D 贪心合并，并按透明与否归入结果桶
        for(int f=0; f<6; ++f) {
            greedy_merge(m_buckets[f], Facing(f), m_result);
        }

        lock_guard<sms::mutex> lock(changing);
        faces[chunk_coord].swap(m_result);
        face_version[chunk_coord]=++mesh_epoch;//面数据已更新,渲染侧据此做增量重写
        calculated.insert(chunk_coord);
    }
    bool unchanged(bool set=false){
        player_chunk={player.camera_position.x()/16.0,player.camera_position.z()/16.0};
        bool y=true;
        if(last_player_chunk!=player_chunk){
            if(set)last_player_chunk=player_chunk;
            y=false;
        }
        if(last_dis!=view_distance){
            if(set)last_dis=view_distance;
            y=false;
        }
        if(last_mode!=stage.settings.render_distance_mode){
            if(set)last_mode=stage.settings.render_distance_mode;
            y=false;
        }
        return y;
    }
    /// <summary>
    /// 按当前渲染距离模式，从玩家所在区块由近到远枚举周围区块。
    /// 多线程扫描与单线程按帧推进共用本函数，保证两者计算顺序完全一致。
    /// </summary>
    /// <param name="fn">回调 (dx,dz)->bool；返回 false 表示提前结束枚举</param>
    /// <param name="center">枚举中心（玩家所在区块坐标）</param>
        /// <summary>
    /// 按当前渲染距离模式，从玩家所在区块由近到远枚举周围区块。
    /// 多线程扫描与单线程按帧推进共用本函数，保证两者计算顺序完全一致。
    /// 注意：各分支必须用花括号包住——分支末尾是 if(...)return; 形式，
    /// 不加花括号时后面的 else 会被这个内层 if 抢走（悬垂 else），整条分派链会失效。
    /// </summary>
    /// <param name="fn">回调 (dx,dz)->bool；返回 false 表示提前结束枚举</param>
    /// <param name="center">枚举中心（玩家所在区块坐标）</param>
    template<class Fn>
    void for_each_near_chunk(Fn&& fn,ivec2 center) {
        auto visit=[&](int dx,int dz){ return fn(dx,dz); };
        if(stage.settings.render_distance_mode==0){//曼哈顿距离模式
            for(int i=0; i<=view_distance; i++) //以玩家所在区块为中心，按照曼哈顿距离从近到远的顺序计算需要的区块的面
                for(int j=0; j<2*i+1; j++)
                    for(int k=-1; k<=1; k+=2)
                        if(!visit(k*(i-abs(i-j)),i-j))return;
        }else if(stage.settings.render_distance_mode==1){//切比雪夫距离模式
            for(int d=0; d<=view_distance; d++) {
                if(d==0){ if(!visit(0,0))return; continue; }//中心点单独处理
                for(int dz:{-d,d})//上下边：dz=±d，dx从-d到d
                    for(int dx=-d; dx<=d; dx++)
                        if(!visit(dx,dz))return;
                for(int dx:{-d,d})//左右边：dx=±d，dz从-d+1到d-1（避免重复处理角点）
                    for(int dz=-d+1; dz<=d-1; dz++)
                        if(!visit(dx,dz))return;
            }
        }else{//欧几里得距离
            for(size_t r2=0;r2<=size_t(view_distance)*view_distance;r2++){
                if(r2==0){ if(!visit(0,0))return; continue; }
                ivec2 d(0,int(r2));
                vector<ivec2>cks;
                while(d.z>=d.x){//1/8圆环-寻点
                    int dr=d.x*d.x+d.z*d.z-int(r2);
                    if(dr==0){ cks.push_back(d);d.x++; }
                    if(dr<0)d.x++;
                    else if(dr>0)d.z--;
                }
                for(ivec2& i:cks){//8向对称-计算
                    if(i.x==0||i.x==i.z)
                        for(int s=0;s<4;s++){
                            auto [dx,dz]=i;
                            if(s&1)swap(dx,dz);
                            if(s==1||s==2)dz=-dz;
                            if(s>=2)dx=-dx;
                            if(!visit(dx,dz))return;
                        }
                    else for(int s=0;s<8;s++){
                        auto [dx,dz]=i;
                        if(s&1)swap(dx,dz);
                        if(2<=s&&s<=5)dz=-dz;
                        if(s>=4)dx=-dx;
                        if(!visit(dx,dz))return;
                    }
                }
            }
        }
    }
/// <summary>
    /// 计算玩家附近全部缺失区块（多线程版本的后台循环使用）。
    /// 玩家跨区块或渲染距离变化时提前结束本轮，由外层重新扫描。
    /// </summary>
    void cache_all_near_chunks() {
        const ivec2 center={floor(player.camera_position.x()/16),floor(player.camera_position.z()/16)};
        for_each_near_chunk([&](int dx,int dz)->bool{
            ivec2 ck{center.x+dx,center.y+dz};
            if(calculated.contains(ck))return true;
            calculating_chunk=ck;
            calculating=1;
            merge_faces(ck);
            {
                lock_guard<sms::mutex>lock2(changing);
                if(calculating)calculated.insert(ck);
            }
            return unchanged();//玩家移动/距离变化时中止本轮
        },center);
    }
    /// <summary>
    /// 计算最近的缺失区块，只算一个（单线程版本按帧推进使用）。
    /// </summary>
    /// <returns>true 表示本次算出了一个区块；false 表示附近区块都已缓存</returns>
    bool cache_next_chunk() {
        const ivec2 center={floor(player.camera_position.x()/16),floor(player.camera_position.z()/16)};
        bool computed=false;
        for_each_near_chunk([&](int dx,int dz)->bool{
            ivec2 ck{center.x+dx,center.y+dz};
            if(calculated.contains(ck))return true;
            calculating_chunk=ck;
            calculating=1;
            merge_faces(ck);
            {
                lock_guard<sms::mutex>lock2(changing);
                if(calculating)calculated.insert(ck);
            }
            computed=true;
            // 单线程下不存在"正在计算"的并发窗口，立即清空取消标记：
            // 否则之后对同一区块的 recal_chunk 会误判为"计算中"而跳过重算，
            // 导致该区块的方块改动不刷新（多线程版本靠下一轮扫描自愈，单线程没有下一轮）。
            calculating=0;
            calculating_chunk=ivec2(INT_MIN,INT_MIN);
            return false;//每帧只算一个，把剩余时间片留给主循环
        },center);
        return computed;
    }
    /// <summary>
    /// 删除已经不在当前渲染距离内的区块缓存。
    /// </summary>
    void drop_stale_chunks() {
        const ivec2 center={floor(player.camera_position.x()/16),floor(player.camera_position.z()/16)};
        unordered_set<ivec2> keep;
        for_each_near_chunk([&](int dx,int dz)->bool{
            keep.insert(ivec2(center.x+dx,center.y+dz));
            return true;
        },center);
        vector<ivec2> stale;
        {
            lock_guard<sms::mutex>lock(changing);
            for(const auto&ck:calculated)
                if(!keep.contains(ck))stale.push_back(ck);
            for(const auto&ck:stale)calculated.erase(ck);
        }
        for(const auto&ck:stale)faces.erase(ck);
    }
#if SMS_MULTI_THREAD
    void auto_cache_faces() {
        try{
            region_init.acquire();
            textures_ready.acquire();   // 等待方块纹理分类完成，避免分桶读到空集合
            textures_ready.release();   // 归还令牌，保证其它消费者也能通过（一次性门闩语义）
            while(1) {
                unchanged(1);
                do{
                    cache_all_near_chunks();
                } while(!unchanged(1));
                drop_stale_chunks();//删除不再需要的区块
                unique_lock<sms::mutex>lock(need_change);
                cv.wait(lock,[&] { return !unchanged(); });
            }
        }
        catch(const exception& e){
            Error("auto_cache_faces中发生错误："+string(e.what()));
        }
        catch(...) {
            Error("auto_cache_faces中发生未知错误");
        }
    }
#else
public:
    /// <summary>
    /// 单线程版本：由主线程每帧调用，按时间预算推进区块面合并。
    /// 时间片用完即返回，下一帧接着从最近的缺失区块继续。
    /// </summary>
    /// <param name="budget_ms">本帧允许占用的毫秒数</param>
    void tick(double budget_ms=3.0) {
        // 等价于多线程版本的两道门闩：区域数据与方块纹理分类就绪后才开始分桶
        if(!region_inited||!textures_classified.load())return;
        const auto begin=steady_clock::now();
        while(duration<double,milli>(steady_clock::now()-begin).count()<budget_ms){
            if(!cache_next_chunk())break;
        }
        if(!unchanged()){//玩家跨区块 / 渲染距离变化：清理旧缓存并记录新状态
            drop_stale_chunks();
            unchanged(1);
        }
    }
#endif
public:
    sms::mutex changing;
    unordered_set<ivec2 >calculated;//储存已计算过面的区块坐标
    uint64_t mesh_epoch=0;//全局网格版本计数
    unordered_map<ivec2,uint64_t> face_version;//各区块面数据版本号,供渲染侧增量更新做脏检测
    unordered_map<ivec2,array<vector<GPUFace>,3>>faces;//储存区块坐标与面列表的映射
    /// <summary>
    /// 重新计算整个区块的面合并，以在屏幕上显示新方块。
    /// </summary>
    /// <param name="chunk">区块坐标</param>
    void recal_chunk(ivec2 chunk) {
        if(chunk==calculating_chunk) {
            calculating=0;    //将auto_cache_faces的计算标记为无效，使其重新计算
            return;
        }
        merge_faces(chunk);
    }
    /// <summary>
    /// 重新计算整个区块的面合并，以在屏幕上显示新方块。
    /// </summary>
    /// <param name="x">该区块中某一个方块的x坐标</param>
    /// <param name="z">该区块中某一个方块的z坐标</param>
    void recal_chunk(int x,int z) {
        recal_chunk({floor(x/16.0),floor(z/16.0)});
    }
    void CacheFaces() {
        if(!unchanged())cv.notify_one();
    }
    faces_struct():last_player_chunk{floor(player.camera_position.x()/16),floor(player.camera_position.z()/16)} {
#if !defined(NO_RENDER) && SMS_MULTI_THREAD
        thread(&faces_struct::auto_cache_faces,this).detach();
#endif
    }
}; inline faces_struct ChunksFaces;
/// <summary>
/// 在指定的绝对坐标位置写入一个方块
/// </summary>
/// <param name="x">目标位置的 x 坐标</param>
/// <param name="y">目标位置的 y 坐标。范围[-Ydelta, 127-Ydelta]</param>
/// <param name="z">目标位置的 z 坐标</param>
/// <param name="block">要写入的位置的方块数据</param>
/// <param name="cal">默认为true。表示写入后是否将该方块添加至面合并结果中，以在屏幕上显示新方块（有一定性能损耗）。
/// 如果选择false，则需要手动调用ChunksFaces.recal_chunk(x,z)来重新计算整个区块的面合并，才能在屏幕上显示新方块。
/// 选择false可以在需要写入大量方块时提高性能，但可能会导致屏幕上显示的方块与实际数据不一致，直到调用recal_chunk为止。
/// </param>
inline void chunks_struct::write(int x,int y,int z,Block block,bool cal=1) {
    if(y<-Ydelta||y>max_Y)return;
    ivec2 name={floor(x/16.0),floor(z/16.0)};
    {
        lock_guard<sms::shared_mutex>write_to_chunk(protect_chunk);
        cache_chunk(x,z);
        chunk[name][x&15][y+Ydelta][z&15]=block;
        changed.insert(name);
#ifndef NO_RENDER//更新方块露天数据
        auto& op=open_air[name][x&15][z&15];
        if(!op.has_value()||op.value()<=y+Ydelta){
            if(block.type==BlockType::air){
                int lowest=y-1+Ydelta;
                while(lowest>=0&&chunk[name][x&15][lowest][z&15].type==BlockType::air)
                    lowest--;
                if(lowest<0)op=nullopt;
                else op=lowest;
            }
            else op=max<uint8_t>(op.value_or(0),y+Ydelta);
        }

        if(contains(x,minimap_min_x,minimap_max_x)&&contains(z,minimap_min_z,minimap_max_z)){//单列小地图刷新
            lock_guard<sms::shared_mutex>write_to_minimap(protect_minimap);
            u8ivec4 color={0,0,0,0};
            if(op.has_value())
                color=block_top_average_color[int(chunk[name][x&15][*op][z&15].type)];
            minimap[map_index(x,z)]=color;
            minimap_updated.store(true,memory_order_relaxed);
        }
#endif
        lock_guard<sms::shared_mutex>write_to_chunks(protect_chunks);
        if(chunks.contains(name)){
            chunks.erase(name); unsaved.erase(name); chunks_order.erase(name);
        }
    }
    if(on_chunk_write)on_chunk_write(name);//通知导航缓存该区块已变化
#ifndef NO_RENDER
    if(cal){
        ChunksFaces.recal_chunk(name);//当前区块
        //方块位于区块边缘时，相邻区块与该方块相接的面也会变化，必须一并重算
        const int lx=x&15,lz=z&15;
        if(lx==0)ChunksFaces.recal_chunk(ivec2{name.x-1,name.y});
        else if(lx==15)ChunksFaces.recal_chunk(ivec2{name.x+1,name.y});
        if(lz==0)ChunksFaces.recal_chunk(ivec2{name.x,name.y-1});
        else if(lz==15)ChunksFaces.recal_chunk(ivec2{name.x,name.y+1});
    }
#endif
}
bool is_int(float a) {
    return abs(int(a)-a)==0;    //是整数
}
/// <summary>
/// 获取鼠标指向的方块坐标。如果指向空方块且未开启安全放置模式，则返回空值。
/// 射线按 1/16 m 精度与不完整方块内部的碰撞箱求交，可以穿过其无碰撞箱的区域（如栅栏柱之间、半砖上方）。
/// </summary>
/// <param name="pos">玩家位置</param>
/// <param name="direct">视线方向</param>
/// <param name="set">是否为放置模式（放置模式下会往回一格到最后一个空方块）</param>
/// <param name="safe_set">是否为安全放置模式。安全放置模式下，当指向空方块时，返回沿视线较近空方块的坐标</param>
/// <returns></returns>
optional<ivec3>point_block(vec3 pos,vec3 direct,bool set=0,bool safe_set=1) {
    if(direct==vec3(0,0,0)){//视线方向为0
        if(set&&safe_set)return ivec3(pos);
        else return nullopt;
    }
    //Amanatides-Woo 体素遍历：逐格前进，触控距离为跨越30个格子
    ivec3 cell(int(floor(pos.x)),int(floor(pos.y)),int(floor(pos.z)));//当前所在格子（起点格不检测，与旧版一致）
    ivec3 prev=cell;//进入当前格子之前所在的格子（放置模式命中时返回此格）
    ivec3 safe=cell;//第5步所在格子，安全放置模式的兜底返回值
    float tMax[3],tDelta[3];
    int step[3];
    for(int i=0;i<3;i++){
        if(direct[i]>0){ step[i]=1; tDelta[i]=1.0f/direct[i]; tMax[i]=(cell[i]+1-pos[i])*tDelta[i]; }
        else if(direct[i]<0){ step[i]=-1; tDelta[i]=-1.0f/direct[i]; tMax[i]=(pos[i]-cell[i])*tDelta[i]; }
        else{ step[i]=0; tDelta[i]=0; tMax[i]=FLT_MAX; }
    }
    float t_enter=0;//进入当前格子的射线参数
    for(int k=1;k<=30;k++){
        int axis=tMax[0]<tMax[1]?(tMax[0]<tMax[2]?0:2):(tMax[1]<tMax[2]?1:2);//最近的格子边界
        if(tMax[axis]==FLT_MAX)break;//三个方向都不会再跨越格子（防御，正常不会发生）
        prev=cell;
        cell[axis]+=step[axis];
        t_enter=tMax[axis];
        tMax[axis]+=tDelta[axis];
        const float t_leave=min(tMax[0],min(tMax[1],tMax[2]));//离开当前格子的射线参数
        if(k==5)safe=cell;
        Block block=chunks(cell.x,cell.y,cell.z);
        if(block.type==BlockType::air)continue;
        if(!is_full_cube(block.type,block.sv)){//不完整方块：射线须与内部某个碰撞箱相交才算命中
            bool hit=false;
            const BoxList& list=get_block_boxes(block.type,block.sv);
            for(int b=0;b<list.count&&!hit;b++){//slab 法求交，交区间与 [t_enter,t_leave] 有重叠即命中
                float tn=t_enter,tf=t_leave;
                for(int i=0;i<3;i++){
                    float lo=cell[i]+list.boxes[b].min[i]/16.0f,hi=cell[i]+list.boxes[b].max[i]/16.0f;
                    if(direct[i]==0){
                        if(pos[i]<lo||pos[i]>hi){ tn=1; tf=0; }//原点在该轴的范围外，迫使 tn>tf 判定为不相交
                        continue;
                    }
                    float t1=(lo-pos[i])/direct[i],t2=(hi-pos[i])/direct[i];
                    if(t1>t2)swap(t1,t2);
                    tn=max(tn,t1); tf=min(tf,t2);
                }
                if(tn<=tf+1e-6f)hit=true;
            }
            if(!hit)continue;//穿过无碰撞箱的区域
        }
        if(set)return prev;//放置模式：退回进入该方块前的最后一个空方块
        return cell;
    }
    if(set&&safe_set)return safe;
    return nullopt;
}
// ================= 物理引擎：基于碰撞箱的扫掠碰撞（1/16 m 精度） =================
// 每个移动子步开始时，一次性把扫掠范围内所有方块的碰撞箱展开成世界坐标数组，
// 之后该子步的所有判定都只做数组扫描。完整方块天然只有一个碰撞箱，
// 因此范围内皆为完整方块时的开销与旧版的整数格检测相当。

static constexpr float PHYS_EPS=1e-4f;//数值容差（远小于 1/16 m）
static constexpr float PLAYER_HALF_WIDTH=0.3f;//玩家水平半宽
static constexpr float PLAYER_STEP_HEIGHT=0.5f;//玩家能自动跨上的最大障碍高度

/// 世界坐标下的碰撞箱
struct WorldBox{ vec3 min,max; };

/// <summary>
/// 收集与范围 [mn,mx] 相交的所有非空方块的碰撞箱，展开为世界坐标写入 out，返回数量（达到 cap 则截断）。
/// </summary>
static int collect_boxes(vec3 mn,vec3 mx,WorldBox* out,int cap){
    int n=0;
    const int x0=int(floor(mn.x)),x1=int(floor(mx.x));
    const int y0=int(floor(mn.y)),y1=int(floor(mx.y));
    const int z0=int(floor(mn.z)),z1=int(floor(mx.z));
    for(int x=x0;x<=x1;x++)for(int y=y0;y<=y1;y++)for(int z=z0;z<=z1;z++){
        Block block=chunks(x,y,z);
        if(block.type==BlockType::air)continue;
        const BoxList& list=get_block_boxes(block.type,block.sv);
        for(int b=0;b<list.count;b++){
            if(n>=cap)return n;
            out[n].min=vec3(x,y,z)+vec3(list.boxes[b].min)/16.0f;
            out[n].max=vec3(x,y,z)+vec3(list.boxes[b].max)/16.0f;
            n++;
        }
    }
    return n;
}

/// 世界碰撞箱数组与 AABB [mn,mx] 是否严格相交（贴面不算相交，边缘安全）
static bool aabb_collide(const WorldBox* boxes,int n,vec3 mn,vec3 mx){
    for(int i=0;i<n;i++)
        if(mn.x<boxes[i].max.x&&mx.x>boxes[i].min.x&&
           mn.y<boxes[i].max.y&&mx.y>boxes[i].min.y&&
           mn.z<boxes[i].max.z&&mx.z>boxes[i].min.z)return true;
    return false;
}

/// 玩家（脚底位于 pos）的 AABB 是否与碰撞箱数组相交
static bool player_collide(const WorldBox* boxes,int n,vec3 pos){
    return aabb_collide(boxes,n,
        {pos.x-PLAYER_HALF_WIDTH,pos.y,pos.z-PLAYER_HALF_WIDTH},
        {pos.x+PLAYER_HALF_WIDTH,pos.y+player_height,pos.z+PLAYER_HALF_WIDTH});
}

/// 玩家是否站在某个碰撞箱顶面上（脚底向下 PHYS_EPS 探测）
static bool player_on_ground(const WorldBox* boxes,int n,vec3 pos){
    return aabb_collide(boxes,n,
        {pos.x-PLAYER_HALF_WIDTH,pos.y-PHYS_EPS,pos.z-PLAYER_HALF_WIDTH},
        {pos.x+PLAYER_HALF_WIDTH,pos.y,pos.z+PLAYER_HALF_WIDTH});
}

/// 用当前玩家位置探测是否接地（供访客飞行状态更新使用）
static bool player_standing_on_ground(){
    WorldBox boxes[256];
    const int n=collect_boxes(
        {player.x-PLAYER_HALF_WIDTH,player.y-PHYS_EPS,player.z-PLAYER_HALF_WIDTH},
        {player.x+PLAYER_HALF_WIDTH,player.y,player.z+PLAYER_HALF_WIDTH},boxes,256);
    return player_on_ground(boxes,n,player.position);
}

/// <summary>
/// 判断玩家位于 pos 时身体是否与方块碰撞（供“上/下一层楼”等功能使用；sneaking 参数仅为兼容保留，不再使用）。
/// </summary>
static bool contact(vec3 pos,bool sneaking=0) {
    WorldBox boxes[256];
    int n=collect_boxes(
        {pos.x-PLAYER_HALF_WIDTH,pos.y,pos.z-PLAYER_HALF_WIDTH},
        {pos.x+PLAYER_HALF_WIDTH,pos.y+player_height,pos.z+PLAYER_HALF_WIDTH},boxes,256);
    return player_collide(boxes,n,pos);
}
int sign(float x){
    if(x==0)return 0;
    return signbit(x)?-1:1;
}
static void control(vec3 delta){
    if(player.free_camera){player.camera_position+=delta;return;}//自由相机：无碰撞、无重力
    if(player.mode!=gamemode::visitor){player.position+=delta;return;}//非访客模式：无碰撞

    //一次性收集本子步扫掠范围内的所有碰撞箱：向上多取 PLAYER_STEP_HEIGHT 供跨步判定，向下多取 PHYS_EPS 供落地探测
    WorldBox boxes[1024];
    const int box_count=collect_boxes(
        {player.x-PLAYER_HALF_WIDTH+min(delta.x,0.f),player.y+min(delta.y,0.f)-PHYS_EPS,player.z-PLAYER_HALF_WIDTH+min(delta.z,0.f)},
        {player.x+PLAYER_HALF_WIDTH+max(delta.x,0.f),player.y+max(delta.y,0.f)+player_height+PLAYER_STEP_HEIGHT,player.z+PLAYER_HALF_WIDTH+max(delta.z,0.f)},
        boxes,1024);

    //---- 竖直方向 ----
    if(delta.y!=0){
        const float target_y=player.y+delta.y;
        if(delta.y<0){//下落：被扫掠范围内顶面最高的碰撞箱托住
            float land=target_y;
            for(int i=0;i<box_count;i++){
                const WorldBox& b=boxes[i];
                if(b.max.y>player.y+PHYS_EPS||b.max.y<=land)continue;//高于脚底（原已相交）或不高于当前落点的不影响
                if(player.x-PLAYER_HALF_WIDTH<b.max.x&&player.x+PLAYER_HALF_WIDTH>b.min.x&&
                   player.z-PLAYER_HALF_WIDTH<b.max.z&&player.z+PLAYER_HALF_WIDTH>b.min.z)
                    land=b.max.y;
            }
            player.y=land;
            if(land>target_y&&player.vy<0)player.vy=0;
        }
        else{//上升：被扫掠范围内底面最低的碰撞箱挡住
            float cap=target_y;
            for(int i=0;i<box_count;i++){
                const WorldBox& b=boxes[i];
                if(b.min.y<player.y+player_height-PHYS_EPS||b.min.y>=cap+player_height)continue;//低于头顶（原已相交）或高于当前限制的 不影响
                if(player.x-PLAYER_HALF_WIDTH<b.max.x&&player.x+PLAYER_HALF_WIDTH>b.min.x&&
                   player.z-PLAYER_HALF_WIDTH<b.max.z&&player.z+PLAYER_HALF_WIDTH>b.min.z)
                    cap=b.min.y-player_height;
            }
            player.y=cap;
            if(cap<target_y&&!player.space_pressing)player.vy=0;
        }
    }

    //---- 水平方向（先 x 后 z）----
    for(int a=0;a<3;a+=2){//a=0 为 x，a=2 为 z
        const float d=delta[a];
        if(d==0)continue;
        const float orig=player.position[a];
        const float target=orig+d;
        const int o=a==0?2:0;//另一个水平轴
        const float o_min=player.position[o]-PLAYER_HALF_WIDTH,o_max=player.position[o]+PLAYER_HALF_WIDTH;
        const bool was_ground=player.shift_pressing&&player_on_ground(boxes,box_count,player.position);//潜行保边用：移动前是否接地
        //找出真正阻挡本次移动的碰撞箱：y 与身体相交、另一水平轴相交、在移动轴上位于身体前方且会被目标位置越过
        float limit=target,top=-FLT_MAX;
        bool blocked=false;
        for(int i=0;i<box_count;i++){
            const WorldBox& b=boxes[i];
            if(!(player.y<b.max.y&&player.y+player_height>b.min.y))continue;
            if(!(o_min<b.max[o]&&o_max>b.min[o]))continue;
            if(orig-PLAYER_HALF_WIDTH<b.max[a]&&orig+PLAYER_HALF_WIDTH>b.min[a])continue;//原已相交（已卡入）的箱不挡，便于脱出
            if(d>0){
                if(orig+PLAYER_HALF_WIDTH<=b.min[a]&&target+PLAYER_HALF_WIDTH>b.min[a]){
                    blocked=true;
                    limit=min(limit,b.min[a]-PLAYER_HALF_WIDTH);
                    top=max(top,b.max.y);
                }
            }
            else{
                if(orig-PLAYER_HALF_WIDTH>=b.max[a]&&target-PLAYER_HALF_WIDTH<b.max[a]){
                    blocked=true;
                    limit=max(limit,b.max[a]+PLAYER_HALF_WIDTH);
                    top=max(top,b.max.y);
                }
            }
        }
        if(!blocked){
            player.position[a]=target;
            if(was_ground&&!player_on_ground(boxes,box_count,player.position)){//潜行保边：移动后悬空则二分回拉到最远接地点
                float lo=orig,hi=target;//orig 处接地，target 处悬空
                for(int i=0;i<12;i++){
                    float mid=(lo+hi)/2;
                    player.position[a]=mid;
                    if(player_on_ground(boxes,box_count,player.position))lo=mid;else hi=mid;
                }
                player.position[a]=lo;
            }
        }
        else{
            const float lift=top-player.y;
            //自动跨步：在地面、障碍顶面不高于 0.5m，且抬升后原列与扫掠路径均无碰撞时，跨上障碍
            if(player_on_ground(boxes,box_count,player.position)&&lift>PHYS_EPS&&lift<=PLAYER_STEP_HEIGHT+PHYS_EPS){
                vec3 lifted=player.position; lifted.y=top;
                vec3 dest=lifted; dest[a]=target;
                if(!player_collide(boxes,box_count,lifted)&&
                   !aabb_collide(boxes,box_count,
                       {min(lifted.x,dest.x)-PLAYER_HALF_WIDTH,top,min(lifted.z,dest.z)-PLAYER_HALF_WIDTH},
                       {max(lifted.x,dest.x)+PLAYER_HALF_WIDTH,top+player_height,max(lifted.z,dest.z)+PLAYER_HALF_WIDTH})){
                    player.position=dest;
                    continue;
                }
            }
            player.position[a]=limit;//被挡：贴到碰撞箱表面
        }
    }
}
/// 自动行走一步：把人物沿路线平滑推向下一个节点
void auto_walk_step(){
    if(!stage.world.navigating){ auto_walking=false; return; }
    ivec3 target{};
    size_t size=0;
    {
        shared_lock<sms::shared_mutex> read(stage.world.protect_route);
        size=stage.world.route.size();
        // 路线被重算过（进度被重置到很前面）时同步一次，避免追着旧下标跑
        if(stage.world.route_index+8<auto_walk_index)auto_walk_index=stage.world.route_index;
        if(size<2||auto_walk_index+1>=size){ auto_walking=false; return; }//已到终点
        target=stage.world.route[auto_walk_index+1];
    }
    const vec3 tgt=vec3(target)+vec3(0.5f,0,0.5f);
    const vec3 d=tgt-player.position;
    const float dist=Distance(d);
    if(dist<=0.12f){//到达节点：推进自动行走下标（只增不减）
        ++auto_walk_index;
        lock_guard<sms::shared_mutex> write(stage.world.protect_route);
        if(!stage.world.route.empty())
            stage.world.route_index=min(auto_walk_index,stage.world.route.size()-1);
        return;
    }
    const float step=min(SPEED*stage.world.auto_walk_speed,dist);
    player.vy=0;//自动行走期间不累积下落速度
    // 直接沿“当前点→下一节点中心”的连线插值：路线本身保证可站立，
    // 用碰撞推进会在上台阶时被台阶侧面挡住而卡死
    player.position+=d*(step/dist);
}

#ifdef SMS_IOS
#include "IOSControls.h"
#endif
void control() {
    bool up=player.space_pressing,down=player.shift_pressing;
    int forward=player.w_pressing-player.s_pressing;
    int strafe=player.d_pressing-player.a_pressing;
#ifdef SMS_IOS
    if(stage.input.on||stage.page!=Page::world)iosControls.reset();
    const bool jump=iosControls.takeJump();
    if(jump){
        auto_walking=false;
        if(!player.free_camera&&player.mode==gamemode::visitor)player_jump_press();
    }
    up=up||jump||(iosControls.held&IOSControls::Space);
    down=down||(iosControls.held&(IOSControls::LShift|IOSControls::RShift));
    forward+=iosControls.advance();
    strafe+=iosControls.strafe();
#endif
    // 自动行走：优先接管移动；用户一旦手动操作立即切回手动模式
    if(stage.world.navigating&&auto_walking){
        const bool manual_input=forward||strafe||up||down
            ||fabs(player.advance)>0.001f||fabs(player.lateral)>0.001f;
        if(manual_input)auto_walking=false;
        else{ auto_walk_step(); return; }
    }
    vec3 direct=player.direction;
    direct.y=0;//只考虑水平面上的方向

    //direct归一化
    float len=Distance(direct[0],direct[2]);
    if(len>0) {
        direct[0]/=len;
        direct[2]/=len;
    }
    const bool can_fly=player.mode!=gamemode::visitor||player.free_camera;
    if(up)
        if(can_fly)player.camera_position+=vec3(0,1,0)*SPEED;//向上移动
    if(down) {
        if(can_fly)player.camera_position+=vec3(0,-1,0)*SPEED;//向下移动
        else if(stage.settings.sneak_to_floor){ //向下回到地面（1/16 精度：落到脚下最高的碰撞箱顶面）
            player.vy=0;
            for(int y=int(floor(player.y));y>=-Ydelta;y--){
                WorldBox boxes[64];
                int n=collect_boxes({player.x-PLAYER_HALF_WIDTH,(float)y,player.z-PLAYER_HALF_WIDTH},
                    {player.x+PLAYER_HALF_WIDTH,y+0.999f,player.z+PLAYER_HALF_WIDTH},boxes,64);
                float top=-FLT_MAX;
                for(int i=0;i<n;i++){
                    const WorldBox& b=boxes[i];
                    if(b.max.y>player.y+PHYS_EPS)continue;//不落到高于当前脚底的面上
                    if(player.x-PLAYER_HALF_WIDTH<b.max.x&&player.x+PLAYER_HALF_WIDTH>b.min.x&&
                       player.z-PLAYER_HALF_WIDTH<b.max.z&&player.z+PLAYER_HALF_WIDTH>b.min.z)
                        top=max(top,b.max.y);
                }
                if(top>-FLT_MAX){ player.y=top; break; }
            }
        }
    }
    vec3 delta;

#if defined(_WIN32)&&!defined(mobile_debug)
    player.advance=player.lateral=0;
#endif
    // Only combine input sources for this frame. Do not add held keys back to the joystick.
    delta+=vec3(-direct[2],0,direct[0])*clamp<float>(player.lateral+strafe,-1,1)*SPEED;
    delta+=vec3(direct[0],0,direct[2])*clamp<float>(player.advance+forward,-1,1)*SPEED;

    if(player.free_camera){
        player.camera_position+=delta;//自由相机：直接位移，无子步碰撞与重力
    }
    else if(player.mode==gamemode::visitor){//子步移动，每步0.99个方块，防止穿墙
        if(player.visitor_flight){
            // 双击跳跃后的飞行：重力不生效，按住跳跃上升，按住下降键下降（潜行时回到地面开启时保留潜行逻辑）
            player.vy=0;
            delta.y=0;
            if(up)delta.y+=SPEED;
            if(down&&!stage.settings.sneak_to_floor)delta.y-=SPEED;
        }else{
            delta.y=player.vy/FPS.get();
            player.vy-=32.0/FPS.get();
            player.vy*=0.99;
        }

        size_t lo=3;//longest
        for(size_t i=0;i<3;i++)//寻找最长分量
            if(delta[i]!=0&&(lo==3||abs(delta[i])>abs(delta[lo])))lo=i;

        if(lo!=3){//delta不全为0，即delta[lo]有效且不为0
            vec3 step;
            for(size_t i=0;i<3;i++)
                step[i]=delta[i]/abs(delta[lo])*0.99;
            size_t k=abs(delta[lo])/0.99;
            for(size_t i=1;i<=k;i++)control(step);
            control(delta-k*step);
        }
    }
    else player.position+=delta;

    if(stage.world.navigating){
        bool route_empty=0,reached=0;
        {
            shared_lock<sms::shared_mutex> read(stage.world.protect_route);
            route_empty=stage.world.route.empty();
            reached=!route_empty&&ivec3(player.position)==ivec3(stage.world.route.back());
        }
        if(route_empty)stage.world.navigating=0;
        else if(reached){
            stage.world.navigating=0; stage.world.message.set("导航结束","提示",{Config::confirm});
        }
    }

    // 访客双击跳跃飞行：每帧更新接地状态；触地、关闭设置或离开访客模式时取消飞行
    if(player.mode==gamemode::visitor && !player.free_camera &&
       (stage.settings.double_jump_flight || player.visitor_flight)){
        player.visitor_on_ground=player_standing_on_ground();
        if(player.visitor_on_ground || !stage.settings.double_jump_flight){
            // 下降键在飞行中承担“按住下降”，落地后清除它，避免沿用为潜行状态
            if(player.visitor_flight && !stage.settings.sneak_to_floor){
                player.shift_pressing=false;
                sight_height=1.62f;
            }
            player.visitor_flight=false;
            if(!stage.settings.double_jump_flight) player.visitor_jump_valid=false;
        }
    }
    else if(player.mode!=gamemode::visitor || player.free_camera){
        player.visitor_flight=false;
        player.visitor_jump_valid=false;
        player.visitor_on_ground=false;
    }
}
float format_digit(int axis,const string& num){
    if(num[0]=='~'){
        if(num.size()>1){
            if(auto val=s_f(num.substr(1)); val)return player.position[axis]+val.value();
            else throw runtime_error("坐标参数错误");
        }
        else return player.position[axis];
    }
    else if(auto val=s_f(num); val)return val.value();
    else throw runtime_error("坐标参数错误");
}
int command_compliter(const string& content){
    static auto vec3_reader=[](istringstream& stream){
        vec3 result;
        for(int i=0; i<3; i++){
            string pos; if(!(stream>>pos))throw runtime_error("缺少第"+i_s(i+1)+"个坐标参数");
            result[i]=format_digit(i,pos);
        }
        return result;
    };
	static auto to_BlockType=[](const string& name){
        if(name.empty())return BlockType::air;
        else if(name=="air")return BlockType::air;
        else if(name=="cube")return BlockType::cube;
        else{
            static unordered_map<string,BlockType>blocktypes;
            static once_flag flag; static auto init=[](){
                for(BlockType i=BlockType(0); i<BlockType::COUNT; i++)
                    blocktypes[to_str(i)]=i;
            }; call_once(flag,init);
            if(blocktypes.contains(convert_encoding(name,UTF_8,default_font)))return blocktypes[convert_encoding(name,UTF_8,default_font)];
            else throw runtime_error("不存在的方块类型");
        }
	};
	static auto read_block=[](istringstream& stream){
        Block block; string name; int sv;
        stream>>name;block.type=to_BlockType(name);
        if(!(stream>>sv))sv=0;
        block.sv=sv;
		return block;
	};
    istringstream stream(content);
    string command; if(!(stream>>command))return false;
    if(command[0]=='/'){
        if(command=="/help"){
			string cmd;stream>>cmd;
			if(cmd.empty()){
                stage.world.message.set("目前支持的指令有：/gamemode、/tp、/kill、/fill、/setblock、/rd、/effect、/freecam、/time。各个指令的语法与MC基本相同。例如，输入/help gamemode可查看该指令的帮助。其中[]表示该参数可省略","帮助",{Config::confirm});
                return true;
            }
            if(cmd[0]=='/')cmd.erase(0,1);//去掉开头的斜杠
            if(cmd=="gamemode"||cmd=="mode") stage.world.message.set("切换游戏模式。/gamemode与/mode等价。参数：\nvisitor(0)/creative(1)/spectator(3)","帮助",{Config::confirm});
			else if(cmd=="tp") stage.world.message.set("传送到指定坐标。参数：\nx y z","帮助",{Config::confirm});
			else if(cmd=="kill") stage.world.message.set("返回出生点。参数：\n@s、@a、@e、@p或不填","帮助",{Config::confirm});
			else if(cmd=="fill") stage.world.message.set("填充指定区域的方块。参数：\nx1 y1 z1 x2 y2 z2 [方块类型(中文名/air)] [方块特殊值] [force]","帮助",{Config::confirm});
			else if(cmd=="setblock") stage.world.message.set("在指定位置放置一个方块。参数：\nx y z [方块类型(中文名/air)] [方块特殊值]","帮助",{Config::confirm});
			else if(cmd=="renderdistance"||cmd=="rd") stage.world.message.set("设置渲染距离。/renderdistance与/rd等价。参数：\n[距离(整数)，默认12]","帮助",{Config::confirm});
			else if(cmd=="effect") stage.world.message.set("给予或清除效果。参数：\n(give/clear) 效果类型 等级（仅give）","帮助",{Config::confirm});
			else if(cmd=="freecam") stage.world.message.set("设置自由相机模式。参数：\ntrue(默认)/false。开启后可用同样的移动方式自由移动相机，人物位置不变","帮助",{Config::confirm});
            else if(cmd=="time") stage.world.message.set("设置或查询世界时间（Minecraft 风格）。\n/time set <day|noon|night|midnight|sunrise|sunset|数值>\n/time add <数值>\n/time query <daytime|gametime|day>\n数值默认单位 tick，也可加后缀 t/s/d；sunrise、sunset 为基岩版预设。\n/time 设定的时间仅在设置中关闭“天空颜色跟随时间”后影响天色","帮助",{Config::confirm});
			else stage.world.message.set("未知指令："+cmd,"错误",{Config::confirm});
        }else if(command=="/gamemode"||command=="/mode"){
            string mode; if(!(stream>>mode))throw runtime_error("缺少模式参数");
            size_t Mode;
            if(mode=="visitor"||mode=="0"||mode=="adventure")Mode=0;
            else if(mode=="creative"||mode=="1")Mode=1;
            else if(mode=="spectator"||mode=="3")Mode=3;
            else throw runtime_error("请输入正确的模式，可为visitor(0)、creative(1)或spectator(3)");
            if(Mode==0){
                sight_height=player.shift_pressing?1.27:1.62;
                player.mode=gamemode::visitor;
                return true;
            }
            sight_height=0.14;
            if(Mode==1){ player.mode=gamemode::creative; }
            else if(Mode==3){ player.mode=gamemode::spectator; }
        }else if(command=="/freecam"){
            bool enable=true;//默认 true
            string arg;
            if(stream>>arg){
                if(arg=="true")enable=true;
                else if(arg=="false")enable=false;
                else throw runtime_error("参数只能是 true 或 false");
            }
            preview_free_camera=false;//用户手动开关自由相机时，不再把它视为“预览”开启
            preview_location.reset();
            if(enable){
                if(!player.free_camera)player.camera=player.position;//仅在开启的瞬间把相机放到人物位置
                player.free_camera=true;
                stage.world.message.set("已开启自由相机","提示",{Config::confirm,Config::consistent});
            }else{
                player.free_camera=false;
                stage.world.message.set("已关闭自由相机","提示",{Config::confirm,Config::consistent});
            }
            stage.world.message.set_consistent_time(1.2);
        }else if(command=="/tp"){
            player.position=vec3_reader(stream);
        }else if(command=="/kill"){
            string target; if(!(stream>>target))player.position=world_spawn;
            else if(unordered_set<string>{"@s","@a","@e","@p"}.contains(target))player.position=world_spawn;
            else throw runtime_error("目标类型不存在");
            stage.world.message.set("已返回出生点","提示",{Config::confirm});
        }else if(command=="/fill"){
            static auto fill=[](ivec3 start,ivec3 end,Block block,bool force=false){
                ivec2 last_={floor(start.x/16.0),floor(start.z/16.0)},this_;
                unordered_set<ivec2>wait_recal;
                for(int x=start.x; x<=end.x; x++)
                    for(int z=start.z; z<=end.z; z++){
                        this_={floor(x/16.0),floor(z/16.0)};
                        if(this_!=last_){
                            if(force){
                                if(this_.x!=last_.x){
                                    for(const ivec2& i:wait_recal)ChunksFaces.recal_chunk(i);
                                    wait_recal.clear();
                                }
                                wait_recal.insert(last_);
                            }
                            else ChunksFaces.recal_chunk(last_);
                            last_=this_;
                        }
                        for(int y=start.y; y<=end.y; y++)chunks.write(x,y,z,block,0);
                    }
                if(!wait_recal.empty())for(const ivec2& i:wait_recal)ChunksFaces.recal_chunk(i);
                ChunksFaces.recal_chunk(this_);
                chunks.save();
                stage.world.message.set("填充完成","提示",{Config::confirm});
            };
            ivec3 start=vec3_reader(stream);
            ivec3 end=vec3_reader(stream);
            for(int i=0; i<3; i++)if(end[i]<start[i])swap(end[i],start[i]);
            start.y=max(start.y,-Ydelta); end.y=min(end.y,max_Y);
			Block block=read_block(stream);
            //接下来读入force参数
            bool force=0; string force_str;
            if(stream>>force_str){
                if(force_str=="force")force=1;
                else throw runtime_error("未知参数："+force_str);
            }
            if(force){
                fill(start,end,block,force);
                stage.world.message.set("已强制填充","提示",{Config::confirm});
            }
            // 多线程版本交给后台线程；单线程版本由 run_background 就地执行（见 concurrency.h）
            else run_background(fill,start,end,block,force);
        }else if(command=="/setblock"){
			ivec3 pos=vec3_reader(stream);
            Block block=read_block(stream);
			chunks.write(pos.x,pos.y,pos.z,block);
        }
        else if(command=="/renderdistance"||command=="/rd"){
            int d=12;if((stream>>d)&&d<0)throw runtime_error("距离过小，至少为0");
            view_distance=d;
            ChunksFaces.CacheFaces();
        }else if(command=="/effect"){
            string cmd;if(!(stream>>cmd))throw runtime_error("缺少参数：give或clear");
            string effect_;Effect effect;
            if(cmd=="give"){
                if(!(stream>>effect_))throw runtime_error("缺少效果参数");
                if(effect_=="speed")effect=Effect::speed;
                else if(effect_=="jump_boost")effect=Effect::jump_boost;
                else throw out_of_range("暂不支持的效果");
                //int duration; if(!(stream>>duration))throw runtime_error("缺少持续时间参数");
                int amplifier; if(!(stream>>amplifier))amplifier=1;
                if(amplifier>255)throw runtime_error("等级过高，最大为255");
                player[effect]=amplifier;
            }
            else if(cmd=="clear"){
                if(stream>>effect_){
                    if(effect_=="speed")effect=Effect::speed;
                    else if(effect_=="jump_boost")effect=Effect::jump_boost;
                    else throw out_of_range("暂不支持的效果");
                    player[effect]=0;
                }
                else{
                    for(Effect effect=Effect(0);effect<Effect::COUNT;effect++)
                        player[effect]=0;
                }
            }
            else throw runtime_error("第二参数错误。只能为give或clear");
        }
        else if(command=="/time"){
            auto parse_mc_time=[](string token)->long long{
                if(token.empty())throw runtime_error("缺少时间参数");
                double mul=1.0;
                const char last=token.back();
                if(last=='d'||last=='s'||last=='t'){
                    if(last=='d')mul=24000.0; else if(last=='s')mul=20.0;
                    token.pop_back();
                }
                if(token.empty())throw runtime_error("时间格式错误");
                size_t used=0; double v=0.0;
                try{v=std::stod(token,&used);}catch(...){throw runtime_error("时间格式错误");}
                if(used!=token.size()||!(v>=0.0))throw runtime_error("时间格式错误：必须是大于等于0的数值");
                const double ticks=v*mul;
                if(ticks>9.0e15)throw runtime_error("时间过大");
                return (long long)llround(ticks);
            };
            auto normalized_daytime=[]()->long long{
                long long d=stage.world.daylight_time%24000;
                if(d<0)d+=24000;
                return d;
            };
            string sub;if(!(stream>>sub))throw runtime_error("缺少子命令：set、add或query");
            if(sub=="set"){
                string arg;if(!(stream>>arg))throw runtime_error("缺少时间参数");
                long long t=0;
                if(arg=="day")t=1000;
                else if(arg=="noon")t=6000;
                else if(arg=="night")t=13000;
                else if(arg=="midnight")t=18000;
                else if(arg=="sunrise")t=23000;
                else if(arg=="sunset")t=12000;
                else t=parse_mc_time(arg);
                stage.world.daylight_time=t;
                stage.world.time_override=true;
                stage.world.time_dirty=true;
                stage.world.message.set("时间已设为 "+to_string(t)+" tick（daytime "+to_string(normalized_daytime())+"）"+(stage.settings.sky_follow_time?"；当前跟随现实时间，关闭后才影响天色":""),"提示",{Config::confirm,Config::consistent});
                stage.world.message.set_consistent_time(1.2);
            }else if(sub=="add"){
                string arg;if(!(stream>>arg))throw runtime_error("缺少时间参数");
                long long delta=parse_mc_time(arg);
                if(delta>LLONG_MAX-stage.world.daylight_time)throw runtime_error("时间过大");
                stage.world.daylight_time+=delta;
                stage.world.time_override=true;
                stage.world.time_dirty=true;
                stage.world.message.set("已增加 "+to_string(delta)+" tick，当前 daytime "+to_string(normalized_daytime())+(stage.settings.sky_follow_time?"；当前跟随现实时间，关闭后才影响天色":""),"提示",{Config::confirm,Config::consistent});
                stage.world.message.set_consistent_time(1.2);
            }else if(sub=="query"){
                string what;if(!(stream>>what))throw runtime_error("缺少查询参数：daytime、gametime或day");
                long long value=0;
                if(what=="daytime")value=normalized_daytime();
                else if(what=="gametime")value=stage.world.game_time;
                else if(what=="day")value=stage.world.daylight_time/24000;
                else throw runtime_error("查询参数必须是 daytime、gametime 或 day");
                stage.world.message.set(what+" = "+to_string(value),"提示",{Config::confirm});
            }else throw runtime_error("未知的 /time 子命令："+sub);
        }
        else throw runtime_error("不存在的指令");
        return true;//是指令
    }
    else return false;//不是指令
}
