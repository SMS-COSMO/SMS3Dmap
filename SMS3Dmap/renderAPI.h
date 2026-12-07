#pragma once
//#include"esUtil.h"
#if defined(__EMSCRIPTEN__)
// 微信小游戏：没有 EGL，WebGL2 上下文由 JS 侧画布创建
#include <GLES3/gl32.h>
#else
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl32.h>
#endif
#include <vector>
#include <string>
#include<system_error>
#include<filesystem>
#include<unordered_set>
#include<fstream>
#include <functional>
#include"world_data.h"
#include"solar_track.hpp"
//#include"test.h"

#define STB_IMAGE_IMPLEMENTATION

#include "stb_image.h"
#include"NAVIGATION.h"
#include "smol-atlas.h"

#include<iostream>
//#define GBK UTF_8
using namespace std;
namespace fs=filesystem;

/// 临时切到反色混合（alpha=-1 的绘制语义），析构时恢复标准 alpha 混合。
/// 用 RAII 保证即使绘制过程抛异常，也不会把 GL 混合状态泄漏到后续的 3D 通道。
struct InverseBlendGuard{
    InverseBlendGuard(){glBlendFunc(GL_ONE_MINUS_DST_COLOR,GL_ZERO);}
    ~InverseBlendGuard(){glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);}
    InverseBlendGuard(const InverseBlendGuard&)=delete;
    InverseBlendGuard& operator=(const InverseBlendGuard&)=delete;
};
void set_text_input(string text,Encoding encoding=default_font);//手动设置输入文本，会自动同步更新系统输入流与stage.input.content
void start_text_input(string* content=nullptr);//将输入结果绑定至content指针，开始输入模式
void clear_text_input();//清空绑定的文本与系统输入流
void end_text_input(bool clear=false);//解绑content指针，结束输入。clear表示是否在解绑前清空文本
#if !defined(__EMSCRIPTEN__)
extern EGLNativeWindowType nativeWindow;
#else
// wasm 没有 EGL 扩展查询入口：返回空指针让 CompatBufferStorage 走 glBufferData 回退
inline void* web_gl_get_proc_address(const char*){ return nullptr; }
#define eglGetProcAddress web_gl_get_proc_address
// WebGL2 只到 ES 3.0：没有 glBindVertexBuffer（ES3.1）。该路径在 wasm 上不会被执行，
// 这里给出空实现避免链接失败。
inline void web_glBindVertexBuffer(GLuint,GLuint,GLintptr,GLsizei){}
#define glBindVertexBuffer web_glBindVertexBuffer
#endif
#ifdef __ANDROID__

#include <android/asset_manager.h>

extern AAssetManager* g_assetManager;   // 在 cpp 中定义

// 加载二进制文件到 vector<uint8_t>
std::vector<uint8_t> loadAsset(const char* filename){
    if(!g_assetManager)throw std::runtime_error("AssetManager not initialized!");
    AAsset* asset=AAssetManager_open(g_assetManager,filename,AASSET_MODE_BUFFER);
    if(!asset)throw std::runtime_error(std::string("Failed to open asset: ")+filename);
    size_t size=AAsset_getLength(asset);
    std::vector<uint8_t> data(size);
    int read=AAsset_read(asset,data.data(),size);
    AAsset_close(asset);
    if(read!=static_cast<int>(size))
        throw std::runtime_error(std::string("Failed to read asset: ")+filename);
    return data;
}

// 加载文本文件到 string（自动转为 UTF-8）
std::string loadTextAsset(const char* filename){
    auto data=loadAsset(filename);
    return std::string(data.begin(),data.end());
}

vector<string> listAssets(string dirName){
    AAssetDir* dir=AAssetManager_openDir(g_assetManager,dirName.c_str());
    if(!dir)throw runtime_error("Failed to open assets/"+dirName);
    vector<string> result;
    const char* filename;
    while((filename=AAssetDir_getNextFileName(dir))!=nullptr)
        result.emplace_back(filename);
    AAssetDir_close(dir);
    return result;
}

#elif defined(__OHOS__)

// HarmonyOS：assets/ 已整体搬运到 resources/rawfile/，通过 NativeResourceManager 读取。
// 接口语义与 Android 侧 loadAsset / listAssets 保持一致，业务代码无需感知差异。
#include "ohos/rawfile_asset.h"

std::vector<uint8_t> loadAsset(const char* filename){
    auto data=sms3d::RawFileAsset::Read(filename);
    if(data.empty())
        throw std::runtime_error(std::string("Failed to open rawfile: ")+filename);
    return data;
}

std::string loadTextAsset(const char* filename){
    return sms3d::RawFileAsset::ReadText(filename);
}

vector<string> listAssets(string dirName){
    auto result=sms3d::RawFileAsset::List(dirName);
    if(result.empty())throw runtime_error("Failed to open rawfile dir: "+dirName);
    return result;
}

#endif
/// <summary>
/// 检查OpenGL ES资源的状态并在检测到失败时抛出异常。
/// </summary>
/// <param name="Getiv">用于查询资源状态及日志长度的函数</param>
/// <param name="InfoLog">用于获取信息日志的回调函数</param>
/// <param name="resource">要查询的OpenGL ES资源ID。</param>
/// <param name="pname">要查询的状态</param>
/// <param name="prompt">错误消息前缀（可选）</param>

void ErrorCheck(function<void(GLint,GLenum,GLint*)> Getiv,
    function<void(GLuint,GLsizei,GLsizei*,GLchar*)> InfoLog,GLuint resource,
    GLenum pname,string prompt=""){
    GLint state;
    Getiv(resource,pname,&state);
    if(!state){
        GLint infoLen=0;
        Getiv(resource,GL_INFO_LOG_LENGTH,&infoLen);
        string info;
        if(infoLen>0){
            vector<char> buf(infoLen);
            GLsizei actualLen=0;
            InfoLog(resource,infoLen,&actualLen,buf.data());
            if(actualLen>0)
                info.assign(buf.data(),static_cast<size_t>(actualLen));
        }
        if(!prompt.empty()) prompt+="：";
        throw runtime_error(prompt+info);
    }
}

string readShaderFile(const string& filename){
#if defined(__ANDROID__) || defined(__OHOS__)
    // 从 assets / rawfile 加载
    return loadTextAsset(("shaders/"+filename).c_str());
#else
    ifstream file(fs::path("shaders")/fs::path(filename));
    if(!file.is_open())throw runtime_error("无法打开着色器文件");
    return string((istreambuf_iterator<char>(file)),istreambuf_iterator<char>());// 使用迭代器构造字符串
#endif
}

GLuint LoadShader(GLenum type,const string& filename)//加载并编译着色器
{
    GLuint shader;//着色器对象句柄
    GLint compiled;//编译状态标志
    string shaderSrc=readShaderFile(filename);//读取着色器源代码文件

    shader=glCreateShader(type);//创建指定类型（顶点/片段）的着色器对象
    if(shader==0)
        throw runtime_error(
            string(type==GL_VERTEX_SHADER?"顶点":type==GL_FRAGMENT_SHADER?"片段":"")+
            "着色器创建失败");

    auto shaderCStr=shaderSrc.c_str();//获取着色器源代码的C字符串指针
    glShaderSource(shader,1,&shaderCStr,NULL);  // 将源代码字符串绑定到着色器对象
    glCompileShader(shader);                    // 编译着色器代码

    ErrorCheck(glGetShaderiv,glGetShaderInfoLog,shader,GL_COMPILE_STATUS,"着色器\""+filename+"\"编译失败");
    return shader;  // 返回编译成功的着色器句柄
}

void CreateProgram(GLuint& program,const string& vertexShaderFile,const string& fragmentShaderFile){
    GLuint vertexShader=LoadShader(GL_VERTEX_SHADER,vertexShaderFile);
    GLuint fragmentShader=LoadShader(GL_FRAGMENT_SHADER,fragmentShaderFile);
    program=glCreateProgram();
    if(program==0) throw runtime_error("程序对象创建失败");
    glAttachShader(program,vertexShader);//将编译好的着色器附加到程序对象
    glAttachShader(program,fragmentShader);
    glLinkProgram(program);//链接生成可执行程序

    ErrorCheck(glGetProgramiv,glGetProgramInfoLog,program,GL_LINK_STATUS,"程序链接失败");
    glDeleteShader(vertexShader);//链接完成后可以删除着色器对象
    glDeleteShader(fragmentShader);
}

mat4 MVP_matrix(){
    static bool first=1;
    static float last_aspect=aspect;
    static vec3 last_pos,last_direct;
    static gamemode last_mode;
    static float last_sight_height=sight_height;
    static mat4 MVP;
    if(last_aspect!=aspect||last_pos!=player.position||last_direct!=player.direction||
        last_mode!=player.mode||last_sight_height!=sight_height||first){
        float View_distance=Distance(16*Distance(view_distance+1,1),
            max(abs(player.y-(-Ydelta)),abs(player.y-(128-Ydelta))));
        MVP=MVP_matrix(fovy/180*M_PI,aspect,0.1,View_distance,vec3(0,0,0),
            vec4(player.x,player.y+sight_height,player.z,1),
            vec4(player.direction,0));
        last_aspect=aspect;
        last_pos=player.position;
        last_direct=player.direction;
        last_mode=player.mode;
        last_sight_height=sight_height;
        first=0;
    }
    return MVP;
}

GLint GetUniformLocation(GLuint program,const GLchar* name){
    if(!program)return -1;//创建窗口时会在init前调用一次Draw()，此时program==0，跳过
    GLint result=glGetUniformLocation(program,name);
    if(result==-1)throw runtime_error("无法获取uniform位置："+string(name));
    return result;
}

void VertexAttribIPointer(GLuint index,GLint size,GLenum type,GLsizei stride,size_t pointer){
    glVertexAttribIPointer(index,size,type,stride,(void*)pointer);
    glEnableVertexAttribArray(index);
    glVertexAttribDivisor(index,1);
}

void VertexAttribPointer(GLuint index,GLint size,GLenum type,GLboolean normalized,GLsizei stride,
    size_t pointer,int divisor=1){
    glVertexAttribPointer(index,size,type,normalized,stride,(void*)pointer);
    glEnableVertexAttribArray(index);
    glVertexAttribDivisor(index,divisor);
}

/*unsigned int GenTexture(GLuint program,GLuint& textureID,GLint&samplerLoc,string sampler){
static int index=0;
glUseProgram(program);
glGenTextures(1,&textureID);
samplerLoc=GetUniformLocation(program,sampler.c_str());
glUniform1i(samplerLoc,index);
index++;
return index-1;
}*/

// ---- GL_EXT_buffer_storage 兼容层 ----
// 本项目使用的 GLES3/gl32.h 未导出 buffer_storage 的常量与入口声明，
// 这里按 Khronos 规范补齐；入口用 eglGetProcAddress 解析，兼容桌面 ANGLE 与 Android。
#ifndef GL_MAP_PERSISTENT_BIT
#define GL_MAP_PERSISTENT_BIT 0x0040
#endif
#ifndef GL_MAP_COHERENT_BIT
#define GL_MAP_COHERENT_BIT 0x0080
#endif

/// @brief glBufferStorage / glBufferStorageEXT 的函数指针类型
/// @note 用 GL_APIENTRYP 保持与平台调用约定一致，避免直接写裸函数指针导致栈损坏
typedef void (GL_APIENTRYP PFN_CompatBufferStorage)(GLenum,GLsizeiptr,const void*,GLbitfield);

/// @brief 解析 buffer_storage 入口：优先核心名，其次 EXT 后缀名
/// @return 解析到的函数指针；当前驱动都不支持时返回 nullptr
inline PFN_CompatBufferStorage ResolveCompatBufferStorage(){
    static PFN_CompatBufferStorage fn=nullptr;
    if(!fn)fn=(PFN_CompatBufferStorage)eglGetProcAddress("glBufferStorage");
    if(!fn)fn=(PFN_CompatBufferStorage)eglGetProcAddress("glBufferStorageEXT");
    return fn;
}

/// @brief 分配不可重分配的固定存储，是 persistent mapped 轮转方案的前提
/// @param target 缓冲目标，本项目固定为 GL_ARRAY_BUFFER
/// @param size 需要分配的总字节数
/// @param data 初始数据指针，传 nullptr 表示不初始化
/// @param flags 存储标志，决定后续允许的映射方式
/// @note 驱动不支持该入口时静默返回，调用方需靠 glMapBufferRange 返回 nullptr 判定失败
inline void CompatBufferStorage(GLenum target,GLsizeiptr size,const void* data,GLbitfield flags){
    PFN_CompatBufferStorage fn=ResolveCompatBufferStorage();
    if(fn)fn(target,size,data,flags);
}

namespace FaceBufPolicy{
    /// @brief Buffer 轮转策略按 OpenGL ES 版本分层的模式
    enum class BufferMode{
        PersistentCore,///< ES 3.2 核心：glBufferStorage + 分离式顶点属性
        PersistentExt, ///< ES 3.0/3.1 + GL_EXT_buffer_storage：glVertexAttribIPointer 每帧重设偏移
        TriVBO         ///< 无 buffer_storage：三个 VBO 轮转
    };

    /// @brief 设备可用的 fence 同步能力
    enum class FenceCapability{
        Core,      ///< ES 3.2 核心 glFenceSync
        AppleSync, ///< ES 3.0/3.1 的 GL_APPLE_sync
        None       ///< 无任何 fence，同步退化为纯轮转
    };

    constexpr size_t kSlotMinBytes=12ull*1024*1024;///< 单个 slot 的下界（12 MB），也是初始值
    constexpr size_t kSlotMaxBytes=15ull*1024*1024;///< 单个 slot 的上界（15 MB），扩容不得越过
    constexpr float kGrowthFactor=1.2f;            ///< 每次扩容的倍增系数
    constexpr int kSlotCount=3;                    ///< slot 数量，即同一片存储被复用前的帧间隔
    constexpr int kOverflowTrigger=5;              ///< 连续溢出多少帧后触发重建
    constexpr int kAdaptiveCheck=600;              ///< 每多少帧做一次主动扩容检查
    constexpr float kAdaptiveWatermark=0.75f;      ///< 峰值超过 slot 容量的该比例即主动扩容

    /// @brief 查询当前上下文是否暴露了指定 GL 扩展
    /// @param name 扩展名字符串，例如 "GL_EXT_buffer_storage"
    /// @return 存在返回 true；否则返回 false
    /// @note 依赖 GL_NUM_EXTENSIONS / glGetStringi，要求 ES 3.0 及以上（本项目最低为 3.0）。
    inline bool has_extension(const char* name){
        GLint n=0;
        glGetIntegerv(GL_NUM_EXTENSIONS,&n);
        for(GLint i=0;i<n;i++){
            const char* e=(const char*)glGetStringi(GL_EXTENSIONS,i);
            if(e&&strcmp(e,name)==0)return true;
        }
        return false;
    }
}

class Face_3D_renderer{
private:
    GLuint program;// OpenGL程序对象句柄，用于管理着色器程序
    GLuint textureId;// 纹理对象ID
    GLint MVP_loc;//MVP矩阵uniform位置
    GLint mode_loc;//渲染模式
    GLuint VAO;
    GLuint VAO_core=0;// 分离式属性 VAO（仅 PersistentCore 路径使用，非 Core 模式保持为 0）
    GLuint VAO_int=0;// 传统属性 VAO（仅 PersistentExt 路径使用，属性用 IPointer 烧到 persistent_vbo）
    GLuint VBO=0;
    vector<GPUFace> m_batchOpaque,m_batchCutout,m_batchTranslucent;

    // ---- Buffer 轮转状态（当前阶段仅真正启用 PersistentCore 路径）----
    FaceBufPolicy::BufferMode mode=FaceBufPolicy::BufferMode::TriVBO;// 当前生效的缓冲策略
    FaceBufPolicy::FenceCapability fence_cap=FaceBufPolicy::FenceCapability::None;// 当前可用的 fence 同步能力
    GLuint persistent_vbo=0;// persistent mapped 的多 slot VBO（PersistentCore 路径使用）
    void* mapped=nullptr;// persistent_vbo 的常驻映射指针，随对象存活直到析构
    size_t slot_bytes=FaceBufPolicy::kSlotMinBytes;// 单个 slot 的字节数，按实测峰值动态调整
    bool use_coherent=true;// 映射是否带 GL_MAP_COHERENT_BIT；false 时每帧写完需显式 flush
    GLsync fences[FaceBufPolicy::kSlotCount]={};// 各 slot 最近一次使用后插入的 fence，用于判断 GPU 是否已读完
    uint64_t frame_counter=0;// 帧序号，用于 slot 轮转与周期性扩容检查
    int overflow_streak=0;// 连续 total 超出 slot_bytes 的帧数
    bool use_fallback_permanently=false;// 重建失败后永久退化到 fallback 路径
    bool slot_bytes_exhausted=false;// slot 已达 kSlotMaxBytes 上限，不再尝试扩容
    std::array<size_t,FaceBufPolicy::kAdaptiveCheck> m_peakRing{};// 最近若干帧 total 的环形缓冲，用于估算峰值
    size_t m_peakIdx=0;// m_peakRing 的写入位置
    size_t fallback_alloc=0;// fallback 复用的 VBO 当前已预分配的字节数
    GLuint tri_vbo[FaceBufPolicy::kSlotCount]={};// TriVBO 路径的三个轮转 VBO，懒创建（首次真正需要时才生成）
    size_t tri_alloc[FaceBufPolicy::kSlotCount]={};// 各 TriVBO slot 当前已预分配的字节数，用于判断是否需要扩容
    GLint textureSampler_loc=-1;// textureSampler 的 uniform 位置，init 时缓存以避免每帧查询

    /// @brief 扫描一层纹理的 alpha 通道，判定该方块的渲染分类
    /// @param rgba 指向 RGBA8 像素数据，长度至少 pixels*4
    /// @param pixels 像素总数（本项目固定为 96*16=1536）
    /// @return 0=全不透明（普通方块）；1=cutout（alpha 仅含 0 与 255 且存在透明像素）；
    ///         2=translucent（alpha 含 0~255 之间的任意中间值）
    /// @note 只读内存且无异常路径；一旦遇到中间值立即返回，多数方块无需扫完整层。
    static int ClassifyAlpha(const uint8_t* rgba,int pixels){
        bool hasZero=false;
        for(int p=0;p<pixels;p++){
            const uint8_t a=rgba[p*4+3];// A 固定位于每像素第 4 字节
            if(a!=0&&a!=255)return 2;// 出现半透明像素即可定论，提前剪枝退出
            if(a==0)hasZero=true;
        }
        return hasZero?1:0;// 仅 0/255 且出现过透明 → cutout；否则全不透明
    }

    /// <summary>
    /// 清空所有 GPU 侧句柄与容量缓存，供 EGL 上下文重建后调用。
    /// </summary>
    /// <remarks>
    /// 旧 EGL context 销毁后这些名字全部失效，且新上下文里的同名对象可能已被
    /// program/texture/VAO 占用，因此绝不能对旧名字调用 glDelete*，
    /// 只能就地置零，让后续的懒创建路径重新生成。
    /// </remarks>
    void reset_gpu_state(){
        for(int i=0;i<FaceBufPolicy::kSlotCount;i++){
            tri_vbo[i]=0;       // 旧 buffer 名可能已被其它 GL 对象复用
            tri_alloc[i]=0;     // 必须归零，否则 draw_fallback_frame 不会重新 glBufferData
            fences[i]=nullptr;  // 旧 GLsync 在新上下文中无意义
        }
        persistent_vbo=0;
        mapped=nullptr;
        fallback_alloc=0;
        frame_counter=0;
        overflow_streak=0;
        use_fallback_permanently=false;
        slot_bytes_exhausted=false;
        m_peakRing.fill(0);
        m_peakIdx=0;
        mode=FaceBufPolicy::BufferMode::TriVBO;
        fence_cap=FaceBufPolicy::FenceCapability::None;
    }

    void LoadTextureArray(){
        const int layer_w=96;                 // 6 面 × 16px
        const int layer_h=16;
        const int layer_count=int(BlockType::COUNT)-1;

        glGenTextures(1,&textureId);
        glBindTexture(GL_TEXTURE_2D_ARRAY,textureId);
        glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        glPixelStorei(GL_UNPACK_ALIGNMENT,1);

        // 先一次性分配所有层的存储
        glTexImage3D(GL_TEXTURE_2D_ARRAY,0,GL_RGBA8,
            layer_w,layer_h,layer_count,
            0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);

        for(BlockType i=BlockType(1); i<BlockType::COUNT; i++){
            int width,height,channels;
            string Path=(fs::path("textures")/fs::path("block")/fs::path(to_str(i)+".png")).string();

            uint8_t* data;
#if defined(__ANDROID__) || defined(__OHOS__)
            try{
                vector<uint8_t> pngData=loadAsset(Path.c_str());
                data=stbi_load_from_memory(pngData.data(),pngData.size(),
                    &width,&height,&channels,4);
            }
            catch(exception&){ data=nullptr; }
#else
            data=stbi_load(Path.c_str(),&width,&height,&channels,4);
#endif
            int layer=int(i)-1;

            if(!data){ // 缺失纹理 → 紫黑棋盘
                vector<uint8_t> fallback(layer_w*layer_h*4);
                for(int f=0; f<6; f++)
                    for(int r=0; r<16; r++)
                        for(int c=0; c<16; c++){
                            int o=((r*96)+(f*16+c))*4;
                            bool y=(r<8)^(c<8);
                            fallback[o+0]=y?0:255;
                            fallback[o+1]=0;
                            fallback[o+2]=y?0:255;
                            fallback[o+3]=255;
                        }
                glTexSubImage3D(GL_TEXTURE_2D_ARRAY,0,0,0,layer,
                    layer_w,layer_h,1,
                    GL_RGBA,GL_UNSIGNED_BYTE,fallback.data());

				block_top_average_color[static_cast<size_t>(i)]=Vec<uint8_t,4>(127,0,127,255);
            }
            else{
                if(width!=96||height!=16)
                    throw runtime_error("错误：纹理尺寸不正确，必须为96x16");
                // 依据 alpha 分布自动归类：仅含 0/255 且有透明像素 → cutout；含中间值 → translucent
                const int alphaClass=ClassifyAlpha(data,layer_w*layer_h);
                if(alphaClass==1)cutout_block.insert(i);
                else if(alphaClass==2)translucent_block.insert(i);
                // PNG 里本身就已经是 6 个面横向排列的 96×16，直接整层上传
                glTexSubImage3D(GL_TEXTURE_2D_ARRAY,0,0,0,layer,
                    layer_w,layer_h,1,
                    GL_RGBA,GL_UNSIGNED_BYTE,data);

                
                // ---- 计算顶面平均颜色 ----
                constexpr int face_width=16;     // 单个面宽度
                constexpr int face_count=6;      // 横向面数
                constexpr int row_count=16;      // 每个面的行数
                constexpr uint64_t pixel_count=uint64_t(face_width)*row_count; // 256

                const int x0=1*face_width;       // 顶面起始列（第 2 个面）
                uint64_t sum[4]={0,0,0,0};
                for(int r=0; r<row_count; ++r){
                    const uint8_t* row=data+uint64_t(r)*face_count*face_width*4;
                    for(int c=0; c<face_width; ++c){
                        const uint8_t* px=row+uint64_t(x0+c)*4;
                        sum[0]+=px[0];
                        sum[1]+=px[1];
                        sum[2]+=px[2];
                        sum[3]+=px[3];
                    }
                }
                // 四舍五入取整，避免整数截断整体偏暗
                block_top_average_color[static_cast<size_t>(i)]=Vec<uint8_t,4>(
                    (sum[0]+pixel_count/2)/pixel_count,
                    (sum[1]+pixel_count/2)/pixel_count,
                    (sum[2]+pixel_count/2)/pixel_count,
                    (sum[3]+pixel_count/2)/pixel_count);


                stbi_image_free(data);
            }
        }
		//cout<<cutout_block.contains(BlockType::acacia_log)<<endl<<translucent_block.contains(BlockType::acacia_log)<<endl;

        // 逐层独立生成 mipmap
        glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
        glBindTexture(GL_TEXTURE_2D_ARRAY,0);

        // 纹理 alpha 分类已完成，放行等待中的区块计算线程
        if(!textures_classified.exchange(true))textures_ready.release();
    }

    // 定义平面结构
    struct FrustumPlane{
        vec3 normal; // 指向视锥内部，已归一化
        float d;     // 满足 Ax + By + Cz + d = 0
    };

    // 从 MVP 矩阵提取 6 个平面
    array<FrustumPlane,6> ExtractFrustumPlanes(const mat4& mvp){
        array<FrustumPlane,6> planes;

        // 从列主序矩阵中提取行向量（mvp[列][行]）
        vec4 row0={mvp[0][0],mvp[1][0],mvp[2][0],mvp[3][0]};
        vec4 row1={mvp[0][1],mvp[1][1],mvp[2][1],mvp[3][1]};
        vec4 row2={mvp[0][2],mvp[1][2],mvp[2][2],mvp[3][2]};
        vec4 row3={mvp[0][3],mvp[1][3],mvp[2][3],mvp[3][3]};

        // 计算平面系数 (row3 ± row_i)
        vec4 left=row3+row0;   // 左平面 (x = -w)
        vec4 right=row3-row0;   // 右平面 (x =  w)
        vec4 bottom=row3+row1;   // 下平面 (y = -w)
        vec4 top=row3-row1;   // 上平面 (y =  w)
        vec4 near_z=row3+row2;   // 近平面 (z = -w)
        vec4 far_z=row3-row2;   // 远平面 (z =  w)

        // 归一化辅助函数
        auto normalize_plane=[](vec4 p)->FrustumPlane{
            p.normalize();
            return {vec3(p),p.w};// 法向量指向内部，保持 p.xyz 方向不变
        };

        planes[0]=normalize_plane(left);
        planes[1]=normalize_plane(right);
        planes[2]=normalize_plane(bottom);
        planes[3]=normalize_plane(top);
        planes[4]=normalize_plane(near_z);
        planes[5]=normalize_plane(far_z);

        return planes;
    }

    bool IsChunkVisible(ivec2 chunk,const std::array<FrustumPlane,6>& planes){
        float minX=chunk.x*16.0f;
        float maxX=minX+16.0f;

        float minZ=chunk.z*16.0f;
        float maxZ=minZ+16.0f;

        // Y 轴是垂直方向，固定范围 [ -Ydelta, 128 - Ydelta ]
        float minY=-float(Ydelta);
        float maxY=128.0f-float(Ydelta);

        // 包围盒中心与半边长
        vec3 center={(minX+maxX)*0.5f,(minY+maxY)*0.5f,(minZ+maxZ)*0.5f};
        vec3 half={(maxX-minX)*0.5f,(maxY-minY)*0.5f,(maxZ-minZ)*0.5f};

        for(const auto& plane:planes){
            float dist=dot(plane.normal,center)+plane.d;
            float radius=dot(half,abs(plane.normal));//包围盒在法向量方向上的投影半径

            // 如果 dist + radius < 0，则整个包围盒在平面外侧（不可见）
            // 加 -0.1f 容差防止边界抖动
            if(dist+radius<-0.1f){
                return false;
            }
        }
        return true;
    }
    // 计时诊断已停用：draw() 中不再使用，保留代码供将来排查
    /*
    // 轻量环形计时器：每帧记录一次，每 60 帧输出一行统计到 stderr
    struct BufTimer {
        static constexpr int N=300;
        std::array<double,N> ms{};   // 单位：毫秒
        int idx=0,cnt=0;
        const char* name;

        explicit BufTimer(const char* n): name(n) {}

        void push(double v) {
            ms[idx]=v;
            idx=(idx+1)%N;
            if(++cnt%60==0) report();
        }

        void report() {
            int m=(cnt<N)?cnt:N;
            double sum=0,mx=0;
            for(int i=0; i<m; ++i) { sum+=ms[i]; if(ms[i]>mx) mx=ms[i]; }
            std::fprintf(stderr,"[%s] avg=%.2fms max=%.2fms (n=%d)\n",
                name,sum/m,mx,m);
        }
    };

    // 一次计时的 RAII 包装
    struct ScopedTime {
        std::chrono::steady_clock::time_point t0;
        BufTimer& sink;
        ScopedTime(BufTimer& s): t0(std::chrono::steady_clock::now()),sink(s) {}
        ~ScopedTime() {
            auto dt=std::chrono::steady_clock::now()-t0;
            sink.push(std::chrono::duration<double,std::milli>(dt).count());
        }
    };
    BufTimer t_opaque{"opaque"},t_inst{"inst"},t_trans{"trans"};
    */

    /// @brief 为 PersistentCore 路径创建 persistent mapped 的多 slot VBO 与分离式属性 VAO
    /// @return 创建成功返回 true；存储或映射分配失败返回 false（调用方应退回 TriVBO 路径）
    /// @note 先尝试带 GL_MAP_COHERENT_BIT 的映射，不支持时重做 glBufferStorage 去掉该位，
    ///       改为每帧写完显式 glFlushMappedBufferRange。失败分支会就地回收半成品资源。
    bool init_persistent_core(){
#if defined(__EMSCRIPTEN__)
        // WebGL2 只到 ES 3.0：没有 glBindVertexBuffer / glVertexAttribIFormat 等 3.1 入口，
        // 该路径在 wasm 上不可用，直接返回失败让调用方回落 TriVBO。
        return false;
#else
        slot_bytes=FaceBufPolicy::kSlotMinBytes;// 初始 12MB，运行中按实测峰值扩容
        use_coherent=true;
        const GLsizeiptr alloc_bytes=GLsizeiptr(slot_bytes*FaceBufPolicy::kSlotCount);

        // 先清空错误队列，否则之前累积的 GL 错误会让下面两次探测的结果失去意义
        while(glGetError()!=GL_NO_ERROR){}

        for(int attempt=0;attempt<2;attempt++){
            glGenBuffers(1,&persistent_vbo);
            glBindBuffer(GL_ARRAY_BUFFER,persistent_vbo);
            const GLbitfield flags=GL_MAP_WRITE_BIT|GL_MAP_PERSISTENT_BIT
                |(use_coherent?GL_MAP_COHERENT_BIT:0);
            CompatBufferStorage(GL_ARRAY_BUFFER,alloc_bytes,nullptr,flags);
            // COHERENT 不被支持时 glBufferStorage 会直接失败，此时存储根本没分配，
            // 只重试 glMapBufferRange 必然拿到 NULL，必须连 glBufferStorage 一起重做
            if(glGetError()==GL_NO_ERROR){
                mapped=glMapBufferRange(GL_ARRAY_BUFFER,0,alloc_bytes,flags);
                if(mapped)break;
            }
            if(persistent_vbo){ glDeleteBuffers(1,&persistent_vbo); persistent_vbo=0; }
            mapped=nullptr;
            if(attempt==0){ use_coherent=false; continue; }
            return false;// 两种 flags 组合都失败，放弃 persistent 路径
        }

        glGenVertexArrays(1,&VAO_core);
        glBindVertexArray(VAO_core);
        // GPUFace 全为整数字段，必须用整数版 glVertexAttribIFormat（4 参数），不能用浮点版
        glVertexAttribIFormat(0,3,GL_INT,offsetof(GPUFace,position));
        glVertexAttribIFormat(1,2,GL_UNSIGNED_SHORT,offsetof(GPUFace,delta));
        glVertexAttribIFormat(2,1,GL_UNSIGNED_SHORT,offsetof(GPUFace,id));
        glVertexAttribIFormat(3,1,GL_UNSIGNED_BYTE,offsetof(GPUFace,sv));
        glVertexAttribIFormat(4,1,GL_UNSIGNED_BYTE,offsetof(GPUFace,face));
        for(GLuint i=0;i<5;i++){
            glVertexAttribBinding(i,0);
            glEnableVertexAttribArray(i);
        }
        glVertexBindingDivisor(0,1);// 实例化渲染的前提：漏设会让每个实例都读同一份顶点 0
        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER,0);
        return true;
#endif
    }

    /// @brief 为 PersistentExt 路径创建 persistent mapped VBO 与 IPointer 版 VAO
    /// @return 创建成功返回 true；存储或映射分配失败返回 false（调用方应回落 TriVBO）
    /// @note 与 init_persistent_core 的差异只在顶点属性绑定方式：ES 3.0/3.1 没有
    ///       glVertexAttribIFormat / glBindVertexBuffer，只能用 glVertexAttribIPointer。
    bool init_persistent_ext(){
        slot_bytes=FaceBufPolicy::kSlotMinBytes;
        use_coherent=true;
        const GLsizeiptr alloc_bytes=GLsizeiptr(slot_bytes*FaceBufPolicy::kSlotCount);

        while(glGetError()!=GL_NO_ERROR){}

        for(int attempt=0;attempt<2;attempt++){
            glGenBuffers(1,&persistent_vbo);
            glBindBuffer(GL_ARRAY_BUFFER,persistent_vbo);
            const GLbitfield flags=GL_MAP_WRITE_BIT|GL_MAP_PERSISTENT_BIT
                |(use_coherent?GL_MAP_COHERENT_BIT:0);
            CompatBufferStorage(GL_ARRAY_BUFFER,alloc_bytes,nullptr,flags);
            if(glGetError()==GL_NO_ERROR){
                mapped=glMapBufferRange(GL_ARRAY_BUFFER,0,alloc_bytes,flags);
                if(mapped)break;
            }
            if(persistent_vbo){ glDeleteBuffers(1,&persistent_vbo); persistent_vbo=0; }
            mapped=nullptr;
            if(attempt==0){ use_coherent=false; continue; }
            return false;
        }

        // 传统属性 VAO：用现有辅助函数一次性建状态（enable 与 divisor 都是 VAO 状态，设一次即可）
        glGenVertexArrays(1,&VAO_int);
        glBindVertexArray(VAO_int);
        glBindBuffer(GL_ARRAY_BUFFER,persistent_vbo);// 必须绑定：辅助函数内部的 IPointer 会记录当前 GL_ARRAY_BUFFER
        VertexAttribIPointer(0,3,GL_INT,            sizeof(GPUFace),offsetof(GPUFace,position));
        VertexAttribIPointer(1,2,GL_UNSIGNED_SHORT, sizeof(GPUFace),offsetof(GPUFace,delta));
        VertexAttribIPointer(2,1,GL_UNSIGNED_SHORT, sizeof(GPUFace),offsetof(GPUFace,id));
        VertexAttribIPointer(3,1,GL_UNSIGNED_BYTE,  sizeof(GPUFace),offsetof(GPUFace,sv));
        VertexAttribIPointer(4,1,GL_UNSIGNED_BYTE,  sizeof(GPUFace),offsetof(GPUFace,face));
        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER,0);
        return true;
    }

    /// @brief 创建一个 fence 对象，按 fence_cap 选择核心入口或 APPLE 扩展入口
    /// @return 成功返回 fence 句柄；无 fence 能力时返回 nullptr
    /// @note glFenceSync 是 ES 3.2 才进入核心的，3.0/3.1 上必须走 glFenceSyncAPPLE，
    ///       两者混用会出现函数指针为空导致的崩溃。
    GLsync fence_create(){
        if(fence_cap==FaceBufPolicy::FenceCapability::Core)
            return glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE,0);
#ifdef GL_APPLE_sync
        if(fence_cap==FaceBufPolicy::FenceCapability::AppleSync)
            return glFenceSyncAPPLE(GL_SYNC_GPU_COMMANDS_COMPLETE_APPLE,0);
#endif
        return nullptr;
    }

    /// @brief 删除 fence 对象，按 fence_cap 选择核心入口或 APPLE 扩展入口
    /// @param s 待删除的 fence，允许传入 nullptr
    void fence_delete(GLsync s){
        if(!s)return;
        if(fence_cap==FaceBufPolicy::FenceCapability::Core){
            glDeleteSync(s);
            return;
        }
#ifdef GL_APPLE_sync
        glDeleteSyncAPPLE(s);
#endif
    }

    /// @brief 等待或轮询 fence 状态，按 fence_cap 选择核心入口或 APPLE 扩展入口
    /// @param s 待查询的 fence
    /// @param flags 核心语义的等待标志，例如 GL_SYNC_FLUSH_COMMANDS_BIT；传 0 表示非阻塞轮询
    /// @param timeout 纳秒级超时；纯轮询时传 0
    /// @return GL_ALREADY_SIGNALED / GL_CONDITION_SATISFIED / GL_TIMEOUT_EXPIRED 等；
    ///         s 为空时直接返回 GL_ALREADY_SIGNALED（视作无需等待）
    GLenum fence_wait(GLsync s,GLbitfield flags,GLuint64 timeout){
        if(!s)return GL_ALREADY_SIGNALED;
        if(fence_cap==FaceBufPolicy::FenceCapability::Core)
            return glClientWaitSync(s,flags,timeout);
#ifdef GL_APPLE_sync
        // APPLE 扩展的 flush 位是 GL_SYNC_FLUSH_COMMANDS_BIT_APPLE，与核心常量不同名，
        // 必须显式转译后再传，不能把核心 flags 直接透传
        GLbitfield apple_flags=0;
        if(flags&GL_SYNC_FLUSH_COMMANDS_BIT)apple_flags|=GL_SYNC_FLUSH_COMMANDS_BIT_APPLE;
        return glClientWaitSyncAPPLE(s,apple_flags,timeout);
#else
        return GL_ALREADY_SIGNALED;
#endif
    }

    /// @brief 在 kSlotCount 个 slot 中挑一个 GPU 已经读完的
    /// @param preferred 首选起始 slot，通常是 frame_counter % kSlotCount
    /// @return 可用 slot 下标；全部仍被 GPU 读取时返回 -1
    /// @note 无 fence 能力时退化为直接返回 preferred，靠「3 帧前用过」降低冲突概率，不保证无冲突。
    int pick_free_slot(int preferred){
        if(fence_cap==FaceBufPolicy::FenceCapability::None)
            return preferred;
        for(int k=0;k<FaceBufPolicy::kSlotCount;k++){
            int s=(preferred+k)%FaceBufPolicy::kSlotCount;
            if(!fences[s])return s;
            GLenum r=fence_wait(fences[s],0,0);// 非阻塞查询，超时与标志均为 0
            if(r==GL_ALREADY_SIGNALED||r==GL_CONDITION_SATISFIED){
                fence_delete(fences[s]);
                fences[s]=nullptr;
                return s;
            }
        }
        return -1;
    }

    /// @brief 把 persistent VBO 重建到新的单 slot 容量（扩容）
    /// @param new_slot_bytes 新的单 slot 字节数，调用方已 clamp 到 [kSlotMinBytes,kSlotMaxBytes]
    /// @return 成功返回 true；等待超时或分配失败返回 false（调用方应退化到 fallback 路径）
    /// @note 删除旧存储前必须确认 GPU 已读完：有 fence 时逐个等待，无 fence 能力时只能用 glFinish 兜底。
    bool rebuild_persistent(size_t new_slot_bytes){
        // 1. 等 GPU 读完旧存储，否则 glDeleteBuffers 可能命中正在被读取的显存
        if(fence_cap==FaceBufPolicy::FenceCapability::None){
            glFinish();
        }
        else{
            for(int i=0;i<FaceBufPolicy::kSlotCount;i++){
                if(!fences[i])continue;
                GLenum r=fence_wait(fences[i],GL_SYNC_FLUSH_COMMANDS_BIT,1000000000ull);
                if(r!=GL_ALREADY_SIGNALED&&r!=GL_CONDITION_SATISFIED)
                    return false;// 1 秒内仍未完成，放弃本次重建，旧存储继续用
                fence_delete(fences[i]);
                fences[i]=nullptr;
            }
        }

        // 2. 按新容量创建存储并建立常驻映射
        const GLsizeiptr alloc_bytes=GLsizeiptr(new_slot_bytes*FaceBufPolicy::kSlotCount);
        GLuint new_vbo=0;
        glGenBuffers(1,&new_vbo);
        glBindBuffer(GL_ARRAY_BUFFER,new_vbo);
        const GLbitfield flags=GL_MAP_WRITE_BIT|GL_MAP_PERSISTENT_BIT
            |(use_coherent?GL_MAP_COHERENT_BIT:0);
        while(glGetError()!=GL_NO_ERROR){}
        CompatBufferStorage(GL_ARRAY_BUFFER,alloc_bytes,nullptr,flags);
        void* new_mapped=nullptr;
        if(glGetError()==GL_NO_ERROR)
            new_mapped=glMapBufferRange(GL_ARRAY_BUFFER,0,alloc_bytes,flags);
        if(!new_mapped){
            glDeleteBuffers(1,&new_vbo);
            return false;
        }

        // 3. 替换资源：VAO_core 用的是分离式属性，不绑定具体 VBO，因此无需重建 VAO
        if(persistent_vbo){
            glBindBuffer(GL_ARRAY_BUFFER,persistent_vbo);
            if(mapped)glUnmapBuffer(GL_ARRAY_BUFFER);
            glDeleteBuffers(1,&persistent_vbo);
        }
        persistent_vbo=new_vbo;
        mapped=new_mapped;
        slot_bytes=new_slot_bytes;

        // 4. 旧峰值已失去意义，清空避免下一轮检查拿残留大峰值再次触发扩容
        m_peakRing.fill(0);
        m_peakIdx=0;
        return true;
    }

    /// @brief 在「不走 persistent 映射路径」时完成一帧内三个 Pass 的上传与绘制
    /// @param bytes1 不透明批次的字节数，等于 m_batchOpaque.size()*sizeof(GPUFace)
    /// @param bytes2 cutout 批次的字节数
    /// @param bytes3 半透明批次的字节数
    /// @note 稳态（容量已够）下不调用 glBufferData，只在某 slot 首次扩容那一帧分配；
    ///       三段数据在缓冲内按 0 / bytes1 / bytes1+bytes2 连续排布。
    ///       无异常路径，不会抛出异常；极端（单 slot 装不下）时退回原始 orphan 写法保证仍能画出。
    void draw_fallback_frame(size_t bytes1,size_t bytes2,size_t bytes3){
        const size_t total=bytes1+bytes2+bytes3;
        int slot=-1;
        GLuint target_vbo=VBO;// 默认落在共用 VBO 上，TriVBO 命中时改成该 slot 的 VBO
        size_t off1=0,off2=bytes1,off3=bytes1+bytes2;// 三段数据在缓冲内的起始偏移
        bool rotated=false;// 本帧是否成功走了 TriVBO 三 slot 轮转
        bool orphan=false;// 是否命中「单 slot 都装不下」的极端兜底

        if(mode==FaceBufPolicy::BufferMode::TriVBO&&total>0
            &&total<=FaceBufPolicy::kSlotMaxBytes){
            // 三 slot 轮转：优先挑 GPU 已读完的 slot，三个都在用时 slot 返回 -1 → 转单 VBO 兜底
            slot=pick_free_slot(int(frame_counter%FaceBufPolicy::kSlotCount));
            if(slot>=0){
                rotated=true;
                if(!tri_vbo[slot])glGenBuffers(1,&tri_vbo[slot]);// 懒创建，不进 init()
                target_vbo=tri_vbo[slot];
                if(tri_alloc[slot]<total){
                    // 仅在扩容这一帧分配；向上对齐到 1MB 以减少扩容次数，且不得越过 kSlotMaxBytes
                    const size_t align=1024ull*1024ull;
                    const size_t want=(total+(align-1))&~(align-1);
                    tri_alloc[slot]=min(FaceBufPolicy::kSlotMaxBytes,
                        max(FaceBufPolicy::kSlotMinBytes,want));
                    glBindBuffer(GL_ARRAY_BUFFER,target_vbo);
                    glBufferData(GL_ARRAY_BUFFER,GLsizeiptr(tri_alloc[slot]),nullptr,GL_DYNAMIC_DRAW);
                }
                glBindBuffer(GL_ARRAY_BUFFER,target_vbo);
                if(bytes1)glBufferSubData(GL_ARRAY_BUFFER,GLintptr(0),GLsizeiptr(bytes1),m_batchOpaque.data());
                if(bytes2)glBufferSubData(GL_ARRAY_BUFFER,GLintptr(bytes1),GLsizeiptr(bytes2),m_batchCutout.data());
                if(bytes3)glBufferSubData(GL_ARRAY_BUFFER,GLintptr(bytes1+bytes2),GLsizeiptr(bytes3),m_batchTranslucent.data());
            }
        }

        if(!rotated){
            target_vbo=VBO;
            if(total<=FaceBufPolicy::kSlotMaxBytes){
                // 单 VBO 兜底：容量只增不减，稳态下零分配
                if(fallback_alloc<total){
                    const size_t align=1024ull*1024ull;
                    const size_t want=(total+(align-1))&~(align-1);
                    fallback_alloc=min(FaceBufPolicy::kSlotMaxBytes,
                        max(FaceBufPolicy::kSlotMinBytes,want));
                    glBindBuffer(GL_ARRAY_BUFFER,target_vbo);
                    glBufferData(GL_ARRAY_BUFFER,GLsizeiptr(fallback_alloc),nullptr,GL_DYNAMIC_DRAW);
                }
                glBindBuffer(GL_ARRAY_BUFFER,target_vbo);
                if(bytes1)glBufferSubData(GL_ARRAY_BUFFER,GLintptr(0),GLsizeiptr(bytes1),m_batchOpaque.data());
                if(bytes2)glBufferSubData(GL_ARRAY_BUFFER,GLintptr(bytes1),GLsizeiptr(bytes2),m_batchCutout.data());
                if(bytes3)glBufferSubData(GL_ARRAY_BUFFER,GLintptr(bytes1+bytes2),GLsizeiptr(bytes3),m_batchTranslucent.data());
            }
            else{
                orphan=true;// total 超过 kSlotMaxBytes：任何 slot 都装不下，退回原始 orphan 写法
            }
        }

        // ---- 三个 Pass 的公共绘制段（TriVBO 与单 VBO 兜底共用）----
        // 顺序不能颠倒：辅助函数把「当前绑定的 buffer + 属性偏移」一起烧进当前 VAO
        glBindVertexArray(VAO);// TriVBO 不为每个 slot 单独建 VAO，复用 init() 里建好的这个
        glBindBuffer(GL_ARRAY_BUFFER,target_vbo);

        // 极端兜底：每个 Pass 各自 alloc + 上传到 0 偏移，保证任何情况下都画得出来、不崩
        auto upload_single=[&](const void* data,size_t bytes){
            glBufferData(GL_ARRAY_BUFFER,GLsizeiptr(bytes),nullptr,GL_DYNAMIC_DRAW);
            glBufferSubData(GL_ARRAY_BUFFER,GLintptr(0),GLsizeiptr(bytes),data);
        };
        // 重设 5 个整型属性的起始偏移：offN 每帧都在变，而 IPointer 的偏移是 VAO 里的静态状态，
        // 因此每个 Pass 都必须整体重设一遍，否则三个 Pass 会全从同一偏移读数据，画面严重错位
        auto set_offsets=[&](size_t off){
            VertexAttribIPointer(0,3,GL_INT,            sizeof(GPUFace),off+offsetof(GPUFace,position));
            VertexAttribIPointer(1,2,GL_UNSIGNED_SHORT, sizeof(GPUFace),off+offsetof(GPUFace,delta));
            VertexAttribIPointer(2,1,GL_UNSIGNED_SHORT, sizeof(GPUFace),off+offsetof(GPUFace,id));
            VertexAttribIPointer(3,1,GL_UNSIGNED_BYTE,  sizeof(GPUFace),off+offsetof(GPUFace,sv));
            VertexAttribIPointer(4,1,GL_UNSIGNED_BYTE,  sizeof(GPUFace),off+offsetof(GPUFace,face));
        };

        // Pass 1：不透明方块——开面剔除并写深度
        glEnable(GL_DEPTH_TEST);
        glDepthMask(GL_TRUE);
        glEnable(GL_CULL_FACE);
        if(bytes1){
            if(orphan)upload_single(m_batchOpaque.data(),bytes1);
            set_offsets(orphan?0:off1);
            glUniform1i(mode_loc,0);//不透明渲染模式
            glDrawArraysInstanced(GL_TRIANGLE_FAN,0,4,GLsizei(m_batchOpaque.size()));
        }
        // Pass 2：cutout——关面剔除，保留深度写入与深度测试
        glDisable(GL_CULL_FACE);//在 if 之外，勿移入
        if(bytes2){
            if(orphan)upload_single(m_batchCutout.data(),bytes2);
            set_offsets(orphan?0:off2);
            glUniform1i(mode_loc,1);//丢弃全透明像素
            glDrawArraysInstanced(GL_TRIANGLE_FAN,0,4,GLsizei(m_batchCutout.size()));
        }
        // Pass 3：translucent——关面剔除与深度写入，保留深度测试
        glDepthMask(GL_FALSE);//在 if 之外，勿移入
        if(bytes3){
            if(orphan)upload_single(m_batchTranslucent.data(),bytes3);
            set_offsets(orphan?0:off3);
            glUniform1i(mode_loc,2);//完整绘制
            glDrawArraysInstanced(GL_TRIANGLE_FAN,0,4,GLsizei(m_batchTranslucent.size()));
        }
        glDepthMask(GL_TRUE);
        glBindVertexArray(0);

        // TriVBO 与 persistent 路径共用同一组 fences[] 是安全的：mode 在 init() 后运行期不再改变，
        // 两者不可能同时活跃，因此不会互相覆盖对方的 fence 记录。
        if(rotated){
            if(fences[slot]){ fence_delete(fences[slot]); fences[slot]=nullptr; }
            fences[slot]=fence_create();
        }
        frame_counter++;// 三个分支各自递增一次，draw() 里不再重复递增

        // 临时诊断：确认真的走到了 TriVBO 路径（只打一次），用于区分「走了 TriVBO 但帧率没变」
        // static bool tri_path_logged=false;
        // if(rotated&&!tri_path_logged){
        //     tri_path_logged=true;
        //     std::fprintf(stderr,"[F3r] using TriVBO path\n");
        //     Log(format("[F3r] using TriVBO path"));// 额外写一份到日志文件，Android 端靠它取证
        // }
    }

public:
    int init()// 初始化函数：创建着色器程序并设置渲染状态
    {
        reset_gpu_state();// 灭屏恢复会重建 EGL 上下文，必须先丢弃上一代失效的句柄与容量缓存
        CreateProgram(program,"3DFace.vert","3DFace.frag");
        // 获取uniform位置
        MVP_loc=GetUniformLocation(program,"MVP");
        mode_loc=GetUniformLocation(program,"mode");

        // 加载纹理
        LoadTextureArray();
        if(textureId==0)throw runtime_error("纹理加载失败");

        /// 创建VAO和VBO
        glGenVertexArrays(1,&VAO);
        glGenBuffers(1,&VBO);

        // 绑定VAO并设置顶点属性（这些设置将被VAO记住）
        glBindVertexArray(VAO);
        glBindBuffer(GL_ARRAY_BUFFER,VBO);

        VertexAttribIPointer(0,3,GL_INT,sizeof(GPUFace),offsetof(GPUFace,position));
        VertexAttribIPointer(1,2,GL_UNSIGNED_SHORT,sizeof(GPUFace),offsetof(GPUFace,delta));
        VertexAttribIPointer(2,1,GL_UNSIGNED_SHORT,sizeof(GPUFace),offsetof(GPUFace,id));
        VertexAttribIPointer(3,1,GL_UNSIGNED_BYTE,sizeof(GPUFace),offsetof(GPUFace,sv));
        VertexAttribIPointer(4,1,GL_UNSIGNED_BYTE,sizeof(GPUFace),offsetof(GPUFace,face));

        glBindBuffer(GL_ARRAY_BUFFER,0);

        // 解绑VAO（可选，但推荐）
        glBindVertexArray(0);

        // ---- 探测 Buffer 轮转策略与 fence 能力 ----
        // 每次判断直接读 GLES_minor_version，不缓存副本，用 >= 兼容将来出现的更高 minor
#ifdef GL_APPLE_sync
        // 只有当前 GL 头真的声明了 APPLE_sync 入口时，才允许走该分支，
        // 否则运行时虽然能探测到扩展字符串，却没有可调用的函数
        const bool can_apple_sync=FaceBufPolicy::has_extension("GL_APPLE_sync");
#else
        const bool can_apple_sync=false;
#endif
        if(GLES_minor_version>=2){
            mode=FaceBufPolicy::BufferMode::PersistentCore;
            fence_cap=FaceBufPolicy::FenceCapability::Core;
        }
        else if(FaceBufPolicy::has_extension("GL_EXT_buffer_storage")
                &&ResolveCompatBufferStorage()!=nullptr){
            // 扩展字符串存在但入口不可解析时直接回落，不浪费一次注定失败的初始化
            mode=FaceBufPolicy::BufferMode::PersistentExt;
            fence_cap=can_apple_sync
                ?FaceBufPolicy::FenceCapability::AppleSync
                :FaceBufPolicy::FenceCapability::None;
            if(!init_persistent_ext())mode=FaceBufPolicy::BufferMode::TriVBO;
        }
        else{
            mode=FaceBufPolicy::BufferMode::TriVBO;
            fence_cap=can_apple_sync
                ?FaceBufPolicy::FenceCapability::AppleSync
                :FaceBufPolicy::FenceCapability::None;
        }

        // 三条路径均已实装：PersistentCore/PersistentExt 走 persistent mapped 多 slot 轮转，
        // TriVBO 由 draw_fallback_frame 承载
        if(mode==FaceBufPolicy::BufferMode::PersistentCore&&!init_persistent_core()){
            mode=FaceBufPolicy::BufferMode::TriVBO;// 分配失败退回 TriVBO 路径，保证不崩溃
        }

        textureSampler_loc=GetUniformLocation(program,"textureSampler");// 缓存 uniform 位置，避免每帧查询
        // 以下 stderr/LOGI 输出已停用：与下方 Log 信息完全重复，且 Android 端无法取到 stderr；
        // 原输出为 "[Face_3D_renderer] mode=%d fence=%d slot_bytes=%zu coherent=%d"，保留以便回溯
// #ifdef _WIN32
//         std::fprintf(stderr,"[Face_3D_renderer] mode=%d fence=%d slot_bytes=%zu coherent=%d\n",
//             (int)mode,(int)fence_cap,slot_bytes,(int)use_coherent);
// #elif defined(__ANDROID__)
// 		LOGI("[Face_3D_renderer] mode=%d fence=%d slot_bytes=%zu coherent=%d",
// 			(int)mode,(int)fence_cap,slot_bytes,(int)use_coherent);
// #endif
        //调试阶段也写一份log到Log()中。注意Log是传入单个字符串
		//Log(format("[Face_3D_renderer] mode={} fence={} slot_bytes={} coherent={}",
		//	(int)mode,(int)fence_cap,slot_bytes,(int)use_coherent));
        return GL_TRUE;
    }

    void draw()// 绘制函数：每帧执行
    {
        // glEnable(GL_CULL_FACE);// 冗余：三个分支各自会设置完整的面剔除状态，保留以便回溯
        glUseProgram(program);  // 激活已链接的着色器程序

        // 3D 通道不能继承 UI 绘制留下的全局 GL 状态：
        // 输入光标等元素会临时使用 GL_ONE_MINUS_DST_COLOR 反色混合，
        // 一旦某个 UI 路径异常/提前返回没恢复，下一帧方块在白色天空上会被混合成纯黑。
        {
#if defined(__OHOS__)
            GLint blend_src=0,blend_dst=0;
            glGetIntegerv(GL_BLEND_SRC_ALPHA,&blend_src);
            glGetIntegerv(GL_BLEND_DST_ALPHA,&blend_dst);
            if((blend_src!=GL_SRC_ALPHA||blend_dst!=GL_ONE_MINUS_SRC_ALPHA)){
                static int blend_warned=0;
                if(blend_warned<5){
                    ++blend_warned;
                    SMS3D_LOGI("repair leaked blend state src=%{public}d dst=%{public}d",
                        blend_src,blend_dst);
                }
            }
#endif
            glEnable(GL_DEPTH_TEST);
            glDepthMask(GL_TRUE);
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        }
        // VAO 绑定已移入各绘制分支：Core 用 VAO_core，fallback 用 VAO

        mat4 mvp=MVP_matrix();//获取MVP矩阵
        glUniformMatrix4fv(MVP_loc,1,GL_FALSE,mvp.data());//传递MVP矩阵到着色器
        auto frustumPlanes=ExtractFrustumPlanes(mvp);//获取视锥体六个面的解析式

        // 绑定纹理
        glActiveTexture(GL_TEXTURE0);//指定激活纹理单元0
        glBindTexture(GL_TEXTURE_2D_ARRAY,textureId);
        // 设置纹理采样器uniform（位置已在 init 中缓存）
        glUniform1i(textureSampler_loc,0);  // 使用纹理单元0

        //接下来进行测试：总渲染区块数为625，程序开始30秒后，CPU端停止计算区块或GPU停止渲染
        //接下来进行新的测试：程序开始15秒后，CPU端停止计算与上传区块，GPU端继续渲染：
		//static auto start=chrono::steady_clock::now();
		//bool time_over=duration_cast<chrono::seconds>(chrono::steady_clock::now()-start).count()>30;
        //if(time_over)stage.world.message.set("time_over");
        //if(true){
        ChunksFaces.CacheFaces();  // 更新面缓存（如果需要）

        unordered_map<ivec2,bool> visible;
        size_t totalOpaque=0,totalCutout=0,totalTranslucent=0;
        {
            lock_guard<sms::mutex> lock(ChunksFaces.changing);
            for(const auto& chunk_coord:ChunksFaces.calculated){
                if(!(visible[chunk_coord]=IsChunkVisible(chunk_coord,frustumPlanes)))continue;
                auto it=ChunksFaces.faces.find(chunk_coord);
                if(it==ChunksFaces.faces.end()) continue;

                const auto& faces=it->second;
                totalOpaque+=faces[0].size();
                totalCutout+=faces[1].size();
                totalTranslucent+=faces[2].size();
            }
        }
        m_batchOpaque.clear();
        m_batchCutout.clear();
        m_batchTranslucent.clear();

        m_batchOpaque.reserve(totalOpaque);
        m_batchCutout.reserve(totalCutout);
        m_batchTranslucent.reserve(totalTranslucent);

        {//合并全部方块面
            lock_guard<sms::mutex> lock(ChunksFaces.changing);

            for(const auto& chunk_coord:ChunksFaces.calculated){
                if(!(visible.contains(chunk_coord)?
                    visible[chunk_coord]:IsChunkVisible(chunk_coord,frustumPlanes)
                    ))
                    continue;//区块完全在视锥体外
                auto it=ChunksFaces.faces.find(chunk_coord);
                if(it==ChunksFaces.faces.end()) continue;

                const auto& faces=it->second;

                // 拷贝不透明面 (faces[0])
                if(!faces[0].empty()){
                    size_t oldSize=m_batchOpaque.size();
                    m_batchOpaque.resize(oldSize+faces[0].size());
                    memcpy(m_batchOpaque.data()+oldSize,faces[0].data(),
                        faces[0].size()*sizeof(GPUFace));
                }
                // 拷贝 cutout 面 (faces[1])
                if(!faces[1].empty()){
                    size_t oldSize=m_batchCutout.size();
                    m_batchCutout.resize(oldSize+faces[1].size());
                    memcpy(m_batchCutout.data()+oldSize,faces[1].data(),
                        faces[1].size()*sizeof(GPUFace));
                }
                // 拷贝 translucent 面 (faces[2])
                if(!faces[2].empty()){
                    size_t oldSize=m_batchTranslucent.size();
                    m_batchTranslucent.resize(oldSize+faces[2].size());
                    memcpy(m_batchTranslucent.data()+oldSize,faces[2].data(),
                        faces[2].size()*sizeof(GPUFace));
                }
            }
        }
        //}
        // ---- 上传与绘制：PersistentCore 走多 slot 轮转，其余情况保持原始 orphan 路径 ----
        const size_t bytes1=m_batchOpaque.size()*sizeof(GPUFace);
        const size_t bytes2=m_batchCutout.size()*sizeof(GPUFace);
        const size_t bytes3=m_batchTranslucent.size()*sizeof(GPUFace);
        const size_t total=bytes1+bytes2+bytes3;

        int slot=-1;
        size_t off1=0,off2=0,off3=0;
        bool use_core=false;
        bool use_ext=false;

        if(total>0&&(mode==FaceBufPolicy::BufferMode::PersistentCore
                   ||mode==FaceBufPolicy::BufferMode::PersistentExt)
            &&mapped&&!use_fallback_permanently){
            if(total>slot_bytes){
                // L1：单帧溢出先走 fallback；连续多帧溢出才尝试扩容（L2）
                if(++overflow_streak>=FaceBufPolicy::kOverflowTrigger){
                    overflow_streak=0;
                    const size_t new_bytes=min(FaceBufPolicy::kSlotMaxBytes,
                        max(FaceBufPolicy::kSlotMinBytes,
                            size_t(slot_bytes*FaceBufPolicy::kGrowthFactor)));
                    if(new_bytes==slot_bytes){
                        slot_bytes_exhausted=true;// 已达上限，重建无意义，之后固定走 fallback
                    }
                    else if(!rebuild_persistent(new_bytes)){
                        use_fallback_permanently=true;// L3：分配失败，本进程永久退化
                    }
                }
            }
            else{
                overflow_streak=0;
                m_peakRing[m_peakIdx++]=total;
                m_peakIdx%=FaceBufPolicy::kAdaptiveCheck;
                if(!slot_bytes_exhausted&&frame_counter!=0
                    &&frame_counter%FaceBufPolicy::kAdaptiveCheck==0){
                    size_t peak=0;
                    for(size_t v:m_peakRing)if(v>peak)peak=v;
                    if(peak>size_t(slot_bytes*FaceBufPolicy::kAdaptiveWatermark)){
                        const size_t new_bytes=min(FaceBufPolicy::kSlotMaxBytes,
                            max(FaceBufPolicy::kSlotMinBytes,
                                size_t(slot_bytes*FaceBufPolicy::kGrowthFactor)));
                        if(new_bytes==slot_bytes)slot_bytes_exhausted=true;
                        else rebuild_persistent(new_bytes);
                    }
                }
                slot=pick_free_slot(int(frame_counter%FaceBufPolicy::kSlotCount));
                if(slot>=0){
                    if(mode==FaceBufPolicy::BufferMode::PersistentCore)use_core=true;
                    else use_ext=true;
                }
            }
        }

        if(use_core){
            off1=size_t(slot)*slot_bytes;
            off2=off1+bytes1;
            off3=off2+bytes2;
            if(bytes1)memcpy((char*)mapped+off1,m_batchOpaque.data(),bytes1);
            if(bytes2)memcpy((char*)mapped+off2,m_batchCutout.data(),bytes2);
            if(bytes3)memcpy((char*)mapped+off3,m_batchTranslucent.data(),bytes3);
            // 非 COHERENT 映射必须显式 flush，否则 GPU 可能读到旧数据
            if(!use_coherent)glFlushMappedBufferRange(GL_ARRAY_BUFFER,GLintptr(off1),GLsizeiptr(total));

            // 分离式属性下 glBindVertexBuffer 改的是「当前绑定 VAO」的 binding 槽，
            // 必须先绑 VAO_core，否则写不到它，三个 Pass 会全从 slot 起点读
            glBindVertexArray(VAO_core);

            // Pass 1：不透明方块——开面剔除并写深度
            glEnable(GL_DEPTH_TEST);
            glDepthMask(GL_TRUE);
            glEnable(GL_CULL_FACE);
            if(bytes1){
                glBindVertexBuffer(0,persistent_vbo,GLintptr(off1),sizeof(GPUFace));
                glUniform1i(mode_loc,0);//不透明渲染模式
                glDrawArraysInstanced(GL_TRIANGLE_FAN,0,4,GLsizei(m_batchOpaque.size()));
            }
            // Pass 2：cutout——关面剔除，保留深度写入与深度测试
            glDisable(GL_CULL_FACE);
            if(bytes2){
                glBindVertexBuffer(0,persistent_vbo,GLintptr(off2),sizeof(GPUFace));
                glUniform1i(mode_loc,1);//丢弃全透明像素
                glDrawArraysInstanced(GL_TRIANGLE_FAN,0,4,GLsizei(m_batchCutout.size()));
            }
            // Pass 3：translucent——关面剔除与深度写入，保留深度测试
            glDepthMask(GL_FALSE);
            if(bytes3){
                glBindVertexBuffer(0,persistent_vbo,GLintptr(off3),sizeof(GPUFace));
                glUniform1i(mode_loc,2);//完整绘制
                glDrawArraysInstanced(GL_TRIANGLE_FAN,0,4,GLsizei(m_batchTranslucent.size()));
            }
            glDepthMask(GL_TRUE);
            glBindVertexArray(0);

            // 绘制提交后立即插入 fence，下次复用到该 slot 前先查它是否已 signal
            fence_delete(fences[slot]);
            fences[slot]=fence_create();
            frame_counter++;

            // 临时诊断：确认真的走到了 Core 分支（只打一次）
            // static bool core_path_logged=false;
            // if(!core_path_logged){
            //     core_path_logged=true;
            //     std::fprintf(stderr,"[F3r] using Core path\n");
            //     Log(format("[F3r] using Core path"));// 额外写一份到日志文件，Android 端靠它取证
            // }
        }
        else if(use_ext){
            // 必须重新 bind：rebuild_persistent 会删除旧 persistent_vbo，
            // VAO_int 里记录的 buffer 名随之失效；glVertexAttribIPointer
            // 记录的是调用瞬间 GL_ARRAY_BUFFER 上的 buffer，靠这两步自愈。
            glBindVertexArray(VAO_int);
            glBindBuffer(GL_ARRAY_BUFFER,persistent_vbo);

            // Pass 1：不透明方块——开面剔除并写深度
            glEnable(GL_DEPTH_TEST);
            glDepthMask(GL_TRUE);
            glEnable(GL_CULL_FACE);
            if(bytes1){
                glVertexAttribIPointer(0,3,GL_INT,            sizeof(GPUFace),(const void*)(off1+offsetof(GPUFace,position)));
                glVertexAttribIPointer(1,2,GL_UNSIGNED_SHORT, sizeof(GPUFace),(const void*)(off1+offsetof(GPUFace,delta)));
                glVertexAttribIPointer(2,1,GL_UNSIGNED_SHORT, sizeof(GPUFace),(const void*)(off1+offsetof(GPUFace,id)));
                glVertexAttribIPointer(3,1,GL_UNSIGNED_BYTE,  sizeof(GPUFace),(const void*)(off1+offsetof(GPUFace,sv)));
                glVertexAttribIPointer(4,1,GL_UNSIGNED_BYTE,  sizeof(GPUFace),(const void*)(off1+offsetof(GPUFace,face)));
                glUniform1i(mode_loc,0);//不透明渲染模式
                glDrawArraysInstanced(GL_TRIANGLE_FAN,0,4,GLsizei(m_batchOpaque.size()));
            }
            // Pass 2：cutout——关面剔除，保留深度写入与深度测试
            glDisable(GL_CULL_FACE);//在 if 之外，勿移入
            if(bytes2){
                glVertexAttribIPointer(0,3,GL_INT,            sizeof(GPUFace),(const void*)(off2+offsetof(GPUFace,position)));
                glVertexAttribIPointer(1,2,GL_UNSIGNED_SHORT, sizeof(GPUFace),(const void*)(off2+offsetof(GPUFace,delta)));
                glVertexAttribIPointer(2,1,GL_UNSIGNED_SHORT, sizeof(GPUFace),(const void*)(off2+offsetof(GPUFace,id)));
                glVertexAttribIPointer(3,1,GL_UNSIGNED_BYTE,  sizeof(GPUFace),(const void*)(off2+offsetof(GPUFace,sv)));
                glVertexAttribIPointer(4,1,GL_UNSIGNED_BYTE,  sizeof(GPUFace),(const void*)(off2+offsetof(GPUFace,face)));
                glUniform1i(mode_loc,1);//丢弃全透明像素
                glDrawArraysInstanced(GL_TRIANGLE_FAN,0,4,GLsizei(m_batchCutout.size()));
            }
            // Pass 3：translucent——关面剔除与深度写入，保留深度测试
            glDepthMask(GL_FALSE);
            if(bytes3){
                glVertexAttribIPointer(0,3,GL_INT,            sizeof(GPUFace),(const void*)(off3+offsetof(GPUFace,position)));
                glVertexAttribIPointer(1,2,GL_UNSIGNED_SHORT, sizeof(GPUFace),(const void*)(off3+offsetof(GPUFace,delta)));
                glVertexAttribIPointer(2,1,GL_UNSIGNED_SHORT, sizeof(GPUFace),(const void*)(off3+offsetof(GPUFace,id)));
                glVertexAttribIPointer(3,1,GL_UNSIGNED_BYTE,  sizeof(GPUFace),(const void*)(off3+offsetof(GPUFace,sv)));
                glVertexAttribIPointer(4,1,GL_UNSIGNED_BYTE,  sizeof(GPUFace),(const void*)(off3+offsetof(GPUFace,face)));
                glUniform1i(mode_loc,2);//完整绘制
                glDrawArraysInstanced(GL_TRIANGLE_FAN,0,4,GLsizei(m_batchTranslucent.size()));
            }
            glDepthMask(GL_TRUE);
            glBindVertexArray(0);

            if(fences[slot]){ fence_delete(fences[slot]); fences[slot]=nullptr; }
            fences[slot]=fence_create();
            frame_counter++;
        }
        else{
            // 非 persistent 路径：TriVBO 三 slot 轮转 / 单 VBO 兜底统一交给 draw_fallback_frame，
            // frame_counter 由该函数内部递增一次，此处不要重复递增
            draw_fallback_frame(bytes1,bytes2,bytes3);
        }
    }

    ~Face_3D_renderer()// 清理函数：释放资源
    {
        // persistent 资源：先删 fence，再解映射并释放 VBO，最后删分离式 VAO
        for(int i=0;i<FaceBufPolicy::kSlotCount;i++){
            if(fences[i]){ fence_delete(fences[i]); fences[i]=nullptr; }
        }
        if(persistent_vbo){
            glBindBuffer(GL_ARRAY_BUFFER,persistent_vbo);
            if(mapped){ glUnmapBuffer(GL_ARRAY_BUFFER); mapped=nullptr; }
            glDeleteBuffers(1,&persistent_vbo);
            persistent_vbo=0;
        }
        if(VAO_core){ glDeleteVertexArrays(1,&VAO_core); VAO_core=0; }
        if(VAO_int){ glDeleteVertexArrays(1,&VAO_int); VAO_int=0; }
        // TriVBO 的三个轮转 VBO：存在才删（可能从未创建）；VAO 仍被 fallback 路径使用，不在此删除
        for(int i=0;i<FaceBufPolicy::kSlotCount;i++){
            if(tri_vbo[i]){ glDeleteBuffers(1,&tri_vbo[i]); tri_vbo[i]=0; }
        }
        // 原有 VAO/VBO/program/textureId 照常删除（VAO 是 fallback 用，不在 mode 条件里）
        glDeleteVertexArrays(1,&VAO);
        glDeleteBuffers(1,&VBO);  // 新增
        glDeleteProgram(program);  // 删除着色器程序对象
        glDeleteTextures(1,&textureId); // 删除纹理
        //free(userData);//实测启用此代码会报错，故不启用
    }
}F3r;

enum class Primitive:uint8_t{
    text_2D,
    lines_2D,lines_3D,
    polygon_2D,polygon_3D,
    rectangle_2D,
    rounded_rectangle_2D,
    image_2D
};

void draw_cursor(ivec2 pos,int height);

class text_renderer{
private:
    FT_Library ft;//FreeType库对象
    FT_Face face;//字体面对象
    vector<uint8_t> texture_atlas;//文字纹理图集数据
    unordered_set<char32_t> loaded_characters;//已加载的字符集合
    int atlas_width;//图集宽度
    int atlas_height=0;//图集高度
    bool atlas_dirty=0;
    const int char_height=32;//字符高度
    const int pad=char_height/10;
    bool inited=false;
    int max_bitmap_top=0;//目前已记录的最大的从基线到位图顶部的距离
    int min_bitmap_button=0;//用于以后的包络框计算
    ivec2 dirty_min{INT_MAX,INT_MAX};  // 脏矩形左上角（含）
    ivec2 dirty_max{0,0};              // 脏矩形右下角（不含）
    smol_atlas_t* rect_atlas;
    vector<uint8_t>fontData;//原始字体矢量图数据，供FreeType随时读取
    size_t basic_Chinese_height;

    GLuint program=0;//文字渲染着色器程序
    GLuint textureID=0;//文字图集纹理对象
    GLuint VAO=0,VBO=0;
    GLint window_loc;
    GLint atlas_dim_loc;
    GLint text_color_loc;//文字颜色uniform位置
    GLint scale_loc;
    GLint allocated_height=0;          // 纹理已分配的高度（用于判断是否需要重新分配）
    GLint max_texture_size=0;         // 硬件最大纹理尺寸，用于限制扩容上限

    struct CPUChar{
        union{//字符原点在图集中的位置
            struct{ int x,y; };
            ivec2 pos;
        };
        union{//字符像素宽高
            struct{ int dx,dy; };
            ivec2 dim;
        };
        int bitmap_left;//从光标位置到位图左侧边缘的水平偏移
        int bitmap_top;//从基线到位图顶部的垂直偏移
        int advance;//字符间距
        CPUChar(){}
    };

    struct GPUChar{
        ivec2 screen_pos;//字符原点在屏幕中的位置
        ivec2 texture_pos;//字符原点在图集中的位置
        ivec2 dim;
        int bitmap_left;
        int bitmap_top;
    };

    unordered_map<char32_t,CPUChar> CPUchars;

    // ============ 字形数据（跨线程传递） ============
    struct GlyphBitmap {
        int width=0,rows=0;
        int bitmap_left=0,bitmap_top=0,advance=0;
        vector<uint8_t> data;   // 行翻转后：data[0] 对应图集最下方一行
        bool success=false;
    };
    // ============ 异步字形加载 ============
    struct GlyphRequest{//为以后可能的优先加载留接口
        char32_t cp;
    };
    struct GlyphResult{
        char32_t cp;
        GlyphBitmap bitmap;
    };
    deque<GlyphRequest> pending_requests;
    deque<GlyphResult> completed_glyphs;
    unordered_set<char32_t> in_flight;//已入队但尚未完成
    sms::mutex glyph_mutex;
    mutable sms::mutex known_mutex;   // 保护 loaded_characters / in_flight
    sms::condition_variable glyph_cv;
    atomic<bool> worker_stop{false};
#if SMS_MULTI_THREAD
    vector<thread> workers;//多线程版本的常驻字形线程
#endif
    // ============ 预加载字符表（多线程由 preload_loop 消费，单线程由 pump_preload 消费）============
    u32string preload_chars;
    size_t preload_index=0;
    bool preload_loaded=false;//字符表是否已读取（只读一次）

    // 渲染单字形到 CPU 位图。
    // 纯函数：不修改类状态，可被任意线程调用（每个线程需独立 FT_Face）。
    // 渲染单字形到 CPU 位图。
    static GlyphBitmap render_glyph(FT_Face ft_face,char32_t cp){
        GlyphBitmap g;
        if(FT_Load_Char(ft_face,cp,FT_LOAD_DEFAULT))return g;
        if(FT_Render_Glyph(ft_face->glyph,FT_RENDER_MODE_SDF))return g;

        FT_Bitmap* bitmap=&ft_face->glyph->bitmap;
        g.width=bitmap->width;
        g.rows=bitmap->rows;
        g.bitmap_left=ft_face->glyph->bitmap_left;
        g.bitmap_top=ft_face->glyph->bitmap_top;
        g.advance=ft_face->glyph->advance.x>>6;

        if(g.width==0||g.rows==0){   // 空格等空白字符
            g.success=true;
            return g;
        }

        int pitch=bitmap->pitch;
        const uint8_t* buffer=bitmap->buffer;
        // 与原 load_character 对齐：end 指向「dy=0 时读取的那一行」
        const uint8_t* end=(pitch>0)
            ?buffer+(g.rows-1)*pitch      // pitch>0：最后一行（最低地址结束处）
            :buffer;                      // pitch<0：buffer 即最后一行
        g.data.resize(g.width*g.rows);
        for(int dy=0; dy<g.rows; dy++){
            const uint8_t* src=end-dy*pitch;   // 带符号自动反向
            memcpy(&g.data[dy*g.width],src,g.width);
        }
        g.success=true;
        return g;
    }

    // 把已渲染的字形集成到图集与 CPUchars。
    // 必须在主线程调用（依赖 sma_atlas / texture_atlas / CPUchars 的独占访问）。
    // 返回 false 表示图集已满，无法集成。
    bool integrate_glyph(char32_t cp,const GlyphBitmap& g){
        if(loaded_characters.count(cp))return true;
        if(!g.success)return false;

        CPUChar cinfo;
        cinfo.dim={g.width,g.rows};
        cinfo.bitmap_left=g.bitmap_left;
        cinfo.bitmap_top=g.bitmap_top;
        cinfo.advance=g.advance;

        max_bitmap_top=max(max_bitmap_top,cinfo.bitmap_top);
        min_bitmap_button=min(min_bitmap_button,cinfo.dy-cinfo.bitmap_top);

        smol_atlas_item_t* item=sma_item_add(rect_atlas,
            cinfo.dim.x+pad*2,cinfo.dim.y+pad*2);
        if(!item)return false;

        cinfo.x=sma_item_x(item);
        cinfo.y=sma_item_y(item);
        if(cinfo.y+cinfo.dy+pad*2>atlas_height){
            atlas_height=cinfo.y+cinfo.dy+pad*2;
            texture_atlas.resize(atlas_width*atlas_height);
        }
        cinfo.pos+={pad,pad};

        // 累积脏矩形（必须在 cinfo.x/y 被 bitmap_left/top 改写之前）
        dirty_min.x=min(dirty_min.x,cinfo.x);
        dirty_min.y=min(dirty_min.y,cinfo.y);
        dirty_max.x=max(dirty_max.x,cinfo.x+cinfo.dx);
        dirty_max.y=max(dirty_max.y,cinfo.y+cinfo.dy);

        // 复制位图（源已行翻转，直接逐行拷贝）
        for(int dy=0;dy<cinfo.dy;dy++)
            memcpy(&texture_atlas[(cinfo.y+dy)*atlas_width+cinfo.x],
                &g.data[dy*g.width],cinfo.dx);

        // 移动至字形原点（与原来一致）
        cinfo.x-=cinfo.bitmap_left;
        cinfo.y+=cinfo.dy-cinfo.bitmap_top;

        CPUchars[cp]=cinfo;
        loaded_characters.insert(cp);
        atlas_dirty=true;
        return true;
    }

#if SMS_MULTI_THREAD
    // worker 线程主循环
    void worker_loop(){
        FT_Face local_face=nullptr;
        if(FT_New_Memory_Face(ft,fontData.data(),fontData.size(),0,&local_face))
            return;
        FT_Set_Pixel_Sizes(local_face,0,char_height);

        while(!worker_stop.load()){
            char32_t cp;
            {
                unique_lock<sms::mutex> lock(glyph_mutex);
                glyph_cv.wait(lock,[&]{
                    return worker_stop.load()||!pending_requests.empty();
                });
                if(worker_stop.load()&&pending_requests.empty())break;
                if(pending_requests.empty())continue;
                cp=pending_requests.front().cp;
                pending_requests.pop_front();
            }

            GlyphResult result;
            result.cp=cp;
            result.bitmap=render_glyph(local_face,cp);

            {
                lock_guard<sms::mutex> lock(glyph_mutex);
                completed_glyphs.push_back(std::move(result));
            }
        }
        FT_Done_Face(local_face);
    }

    void preload_loop(){
        if(!load_preload_chars(true))return;
        // 遍历预加载字符
        while(preload_index<preload_chars.size()){
            if(worker_stop.load())break;

            // 队列非空时让路给实时请求
            {
                unique_lock<sms::mutex> lock(glyph_mutex);
                if(!pending_requests.empty()){
                    lock.unlock();
                    this_thread::sleep_for(chrono::milliseconds(20));
                    continue;// 本次循环不推进，重试当前字符
                }
            }

            request_character(preload_chars[preload_index++]);
            this_thread::sleep_for(chrono::milliseconds(10));
        }
    }

    void start_workers(){
        if(!workers.empty())return;
        // 真实场景下每帧新字形数少，单 worker 足够。
        // 若未来做"离线预生成字体图集"等批量任务，可改为多 worker。
        workers.emplace_back([this]{worker_loop();});
        workers.emplace_back([this]{preload_loop();});
    }

    void stop_workers(){
        worker_stop.store(true);
        glyph_cv.notify_all();
        for(auto& t:workers)if(t.joinable())t.join();
        workers.clear();
    }
#else
    void start_workers(){}// 单线程版本没有常驻线程
    void stop_workers(){}

    /// <summary>
    /// 单线程版本：由主线程每帧调用，渲染并集成队列中最多 max_glyphs 个字形。
    /// 与 worker_loop 共用 render_glyph / harvest，只是把线程换成每帧时间片。
    /// </summary>
    void pump_glyphs(int max_glyphs){
        if(!inited)return;
        for(int n=0;n<max_glyphs;n++){
            char32_t cp;
            {
                lock_guard<sms::mutex> lock(glyph_mutex);
                if(pending_requests.empty())break;
                cp=pending_requests.front().cp;
                pending_requests.pop_front();
            }
            GlyphResult result;
            result.cp=cp;
            result.bitmap=render_glyph(face,cp);
            completed_glyphs.push_back(std::move(result));
        }
        harvest();//集成到图集并标记脏矩形
    }

    /// <summary>
    /// 单线程版本：由主线程每帧调用，把预加载表中的字符逐步放入队列。
    /// </summary>
    void pump_preload(int max_chars){
        if(!preload_loaded)load_preload_chars(false);
        for(int n=0;n<max_chars&&preload_index<preload_chars.size();n++)
            request_character(preload_chars[preload_index++]);
    }
#endif

    /// <summary>
    /// 待预加载字符表：preload_chars.txt + 全部点位编号与名称。
    /// 多线程版本在 preload_loop 中读取（允许等待点位表初始化），
    /// 单线程版本在 pump_preload 中读取（绝不阻塞主线程）。
    /// </summary>
    /// <param name="wait_locations">点位表未就绪时是否等待（只有后台线程可以等待）</param>
    /// <returns>字符表是否非空</returns>
    bool load_preload_chars(bool wait_locations){
        if(preload_loaded)return !preload_chars.empty();
        preload_loaded=true;
        try{
#if defined(__ANDROID__) || defined(__OHOS__)
            auto data=loadAsset("preload_chars.txt");
            string text(data.begin(),data.end());
#else
            ifstream fin(fs::path("preload_chars.txt"),ios::binary);
            if(!fin)throw runtime_error("no file");
            string text((istreambuf_iterator<char>(fin)),
                istreambuf_iterator<char>());
#endif
            // 去除 UTF-8 BOM
            if(text.size()>=3&&
                static_cast<uint8_t>(text[0])==0xEF&&
                static_cast<uint8_t>(text[1])==0xBB&&
                static_cast<uint8_t>(text[2])==0xBF)
                text.erase(0,3);
            preload_chars=convert_encoding<u32string>(text,UTF_8,UTF_32);
        }
        catch(...){
            return false;// 文件缺失 / 解析失败：静默退出
        }

        // ===== 追加所有点位编号与名称 =====
        // 多线程版本等待 locations.init() 完成；单线程版本只做非阻塞探测，
        // 点位表尚未就绪时本轮先不加点位字符，不影响后续预加载。
        const bool locations_ready=wait_locations
            ?locations.ready.try_acquire_for(chrono::seconds(2))
            :locations.ready.try_acquire();
        if(locations_ready){
            try{
                for(const auto& loc:locations.get_src_set()){
                    preload_chars+=convert_encoding<u32string>(loc.id,UTF_8,UTF_32);
                    preload_chars+=convert_encoding<u32string>(loc.name,UTF_8,UTF_32);
                }
            }
            catch(...){
                // 读取失败时忽略，不影响后续预加载字符
            }
        }
        return !preload_chars.empty();
    }
    bool request_character(char32_t cp){// 入队请求（幂等）
        {
            lock_guard<sms::mutex> lock(known_mutex);
            if(loaded_characters.count(cp)||in_flight.count(cp))return false;
            in_flight.insert(cp);
        }
        {
            lock_guard<sms::mutex> lock(glyph_mutex);
            pending_requests.push_back({cp});
        }
        glyph_cv.notify_one();
        return true;
    }

    void harvest(){// 主线程：把已完成字形集成到图集
        if(!inited)return;
        deque<GlyphResult> local;
        {
            lock_guard<sms::mutex> lock(glyph_mutex);
            local.swap(completed_glyphs);
        }
        for(auto& r:local){
            {
                lock_guard<sms::mutex> lock(known_mutex);
                in_flight.erase(r.cp);
            }
            if(!r.bitmap.success){
                lock_guard<sms::mutex> lock(known_mutex);
                loaded_characters.insert(r.cp);
                CPUChar empty{};
                CPUchars[r.cp]=empty;
                continue;
            }
            if(!integrate_glyph(r.cp,r.bitmap)){
                lock_guard<sms::mutex> lock(known_mutex);
                loaded_characters.insert(r.cp);
            }
        }
    }
    // ============ 异步字形加载结束 ============

    void load_character(char32_t c){
        if(loaded_characters.find(c)!=loaded_characters.end())return;
        GlyphBitmap g=render_glyph(face,c);
        if(!g.success)
            throw runtime_error(string("无法加载字形 '")+to_string(c)+"'");
        if(!integrate_glyph(c,g))
            throw runtime_error("字符数量超过硬件上限\n最大字符数量："+i_s(loaded_characters.size()));
    }

    /// 获取空格宽度（屏幕像素）。
    /// 空格未加载时会尝试同步加载；仍不可用时返回 height/2 作为回退。
    float get_space_width(int height){
        if(!inited)return height/2.0f;
        auto it=CPUchars.find(U' ');
        if(it==CPUchars.end()){
            try{ load_character(U' '); }
            catch(...){}
            it=CPUchars.find(U' ');
            if(it==CPUchars.end())return height/2.0f;
        }
        float scale=float(height)/basic_Chinese_height;
        return it->second.advance*scale;
    }

    /// 预估单个字符的渲染宽度（屏幕像素）：
    ///   ASCII 字符  → 空格宽度
    ///   非 ASCII 字符 → 空格宽度 × 2
    float estimate_char_width(char32_t cp,int height){
        float space_width=get_space_width(height);
        return cp<128?space_width:space_width*2.0f;
    }

    /// 预估文本序列的渲染宽度（屏幕像素）
    float estimate_text_width(const u32string& codepoints,int height){
        if(!inited||codepoints.empty())return 0;
        float space_width=get_space_width(height);;
        float sum=0;
        for(char32_t cp:codepoints)
            sum+=(cp<128?space_width:space_width*2.0f);
        return sum;
    }

    void update_texture(){
        if(!inited||!atlas_dirty)return;

        glPixelStorei(GL_UNPACK_ALIGNMENT,1);
        glBindTexture(GL_TEXTURE_2D,textureID);

        if(atlas_height>allocated_height){
            // 图集高度增长：重新分配纹理并全量上传（仅在扩容时发生，次数为 O(log N)）
            glTexImage2D(GL_TEXTURE_2D,0,GL_R8,atlas_width,atlas_height,0,GL_RED,GL_UNSIGNED_BYTE,texture_atlas.data());
            allocated_height=atlas_height;
        }
        else if(dirty_min.x<dirty_max.x&&dirty_min.y<dirty_max.y){
            // 稳态：只上传脏矩形
            int w=dirty_max.x-dirty_min.x;
            int h=dirty_max.y-dirty_min.y;
            vector<uint8_t> dirty_data(w*h);
            for(int y=0;y<h;y++)
                memcpy(&dirty_data[y*w],
                    &texture_atlas[(dirty_min.y+y)*atlas_width+dirty_min.x],w);
            glTexSubImage2D(GL_TEXTURE_2D,0,dirty_min.x,dirty_min.y,w,h,
                GL_RED,GL_UNSIGNED_BYTE,dirty_data.data());
        }

        glBindTexture(GL_TEXTURE_2D,0);
        atlas_dirty=0;
        dirty_min={INT_MAX,INT_MAX};
        dirty_max={0,0};
    }
public:
    void frame_begin(){// 供 Draw() 每帧调用
        harvest();
#if !SMS_MULTI_THREAD
        // 单线程版本：把常驻 worker 线程的工作分摊到每帧
        pump_glyphs(2);
        pump_preload(1);
#endif
    }
    /// <summary>
    /// 是否走"先按估算宽度排版、随后异步补字形"的路径。
    /// 多线程版本要求 worker 已启动；单线程版本由 frame_begin() 每帧补字形。
    /// </summary>
    bool async_glyphs() const {
#if SMS_MULTI_THREAD
        return !workers.empty();
#else
        return inited;
#endif
    }
    void debug(){
        printf("debug_sign 图集尺寸：%dx%d，已加载字符数：%zu\n",atlas_width,atlas_height,
            loaded_characters.size());
        //接下来输出texture_atlas：
        cout<<"debug_sign\n";
        for(int y=atlas_height-1; y>=0; y-=10){
            for(int x=0; x<min(atlas_width,atlas_height); x+=10){
                uint8_t pixel=texture_atlas[y*atlas_width+x];
                cout<<((pixel>0.99)?'#':'.');
            }
            cout<<'\n';
        }
        cout<<endl;
    }

    void init(){
        if(!inited){
            if(FT_Init_FreeType(&ft))throw runtime_error("无法初始化FreeType库");
#if defined(__ANDROID__) || defined(__OHOS__)
            fontData=loadAsset("freetype/simhei.ttf");
#else
            {
                ifstream fin(fs::path("freetype")/fs::path("simhei.ttf"),ios::binary);
                if(!fin)throw runtime_error("无法加载字体文件");
                fontData.assign(istreambuf_iterator<char>(fin),istreambuf_iterator<char>());
            }
#endif
            if(FT_New_Memory_Face(ft,fontData.data(),fontData.size(),0,&face))throw runtime_error("无法加载字体");
            if(FT_Set_Pixel_Sizes(face,0,char_height))throw runtime_error("无法设置像素大小");

            glGetIntegerv(GL_MAX_TEXTURE_SIZE,&max_texture_size);
            //printf("Max texture size: %d\n",max_texture_size);
            atlas_width=max_texture_size;
            //max_glyph_height=atlas_height=face->size->metrics.height>>6;
            atlas_height=face->size->metrics.height>>6;//face->size->metrics.height>>6
            texture_atlas.resize(atlas_width*atlas_height);
            rect_atlas=sma_atlas_create(atlas_width,max_texture_size);

            //预加载'国'字作为缩放基准
            load_character(U'国');
			basic_Chinese_height=CPUchars[U'国'].dy*0.8;

            // ================= 调试：输出'国'字的像素图（* 不透明 / . 透明） =================
            if(false){
                const CPUChar& ch=CPUchars[U'国'];
                // 位图在图集中的左下角像素（即 g.data[0] 落地的位置）
                const int base_x=ch.x+ch.bitmap_left;             // 位图左边缘
                const int base_y=ch.y-(ch.dy-ch.bitmap_top);      // 位图底边缘

                cout<<"==== '国' 字形位图：dx="<<ch.dx<<", dy="<<ch.dy
                    <<", bitmap_left="<<ch.bitmap_left
                    <<", bitmap_top="<<ch.bitmap_top
                    <<", advance="<<ch.advance<<" ====\n";

                for(int row=ch.dy-1; row>=0; --row){                // 从位图顶行向下
                    for(int col=0; col<ch.dx; ++col){
                        uint8_t v=texture_atlas[(base_y+row)*atlas_width+base_x+col];
                        cout<<(v>=128?'*':'.');                   // SDF 二值化阈值 128
                    }
                    cout<<'\n';
                }
                cout<<"==== end ====\n";
            }



            inited=true;
            start_workers();
        }

        CreateProgram(program,"2Dtext.vert","2Dtext.frag");
        // 创建纹理对象
        glGenTextures(1,&textureID);
        glBindTexture(GL_TEXTURE_2D,textureID);
        // SDF 建议开启 LINEAR 过滤
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);

        //获取uniform位置
        window_loc=GetUniformLocation(program,"window");
        atlas_dim_loc=GetUniformLocation(program,"atlas_dim");
        text_color_loc=GetUniformLocation(program,"text_color");
        scale_loc=GetUniformLocation(program,"scale");
        glUseProgram(0);

        // 创建 VAO 和 VBO
        glGenVertexArrays(1,&VAO);
        glGenBuffers(1,&VBO);
        glBindVertexArray(VAO);
        glBindBuffer(GL_ARRAY_BUFFER,VBO);

        VertexAttribIPointer(0,2,GL_INT,sizeof(GPUChar),offsetof(GPUChar,screen_pos));
        VertexAttribIPointer(1,2,GL_INT,sizeof(GPUChar),offsetof(GPUChar,texture_pos));
        VertexAttribIPointer(2,2,GL_INT,sizeof(GPUChar),offsetof(GPUChar,dim));
        VertexAttribIPointer(3,1,GL_INT,sizeof(GPUChar),offsetof(GPUChar,bitmap_left));
        VertexAttribIPointer(4,1,GL_INT,sizeof(GPUChar),offsetof(GPUChar,bitmap_top));

        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER,0);

        allocated_height=0;   //纹理尺寸已丢失，必须重置
        atlas_dirty=true;update_texture();//灭屏后重建
    }

    pair<int,u32string> text_prepare(const string& text,int height,Encoding encoding=default_font,bool immediate=false){
        if(!inited)return {};
        u32string codepoints=convert_encoding<u32string>(text,encoding,UTF_32);
        get_space_width(height);// 预加载空格，使估算函数得到稳定的空格宽度
        int sum_raw=0;   // 已加载字符的原始 advance 总和（最后统一乘 scale）
        int sum_px=0;    // 未加载字符的像素级估算（已含 scale）
        for(char32_t& cp:codepoints){
            if(CPUchars.count(cp)){
                sum_raw+=CPUchars[cp].advance;
            }
            else if(immediate||!async_glyphs()){
                load_character(cp);
                sum_raw+=CPUchars[cp].advance;
            }
            else{
                request_character(cp);
                sum_px+=(int)estimate_char_width(cp,height);
            }
        }
        float scale=float(height)/basic_Chinese_height;
        return {sum_raw*scale+sum_px,codepoints};
    }

    int get_text_width(const string& text,int height,Encoding encoding=default_font){
        return text_prepare(text,height,encoding).first;
    }

    float get_char_width(char32_t cp,int height){
        if(!inited)return 0;//未初始化
        load_character(cp);
        float scale=float(height)/basic_Chinese_height;
        return CPUchars[cp].advance*scale;
    }

    int render_text(ivec2 pos,string text,int height,vec4 color,Encoding encoding,int cursor){
        if(!text.size()||!inited)return 0;
        auto [width,codepoints]=text_prepare(text,height,encoding);
        //return width;
        if(atlas_dirty)update_texture();
        float scale=float(height)/basic_Chinese_height;
        vec2 now_pos=vec2(pos)+vec2(-width,height)/2+vec2(0,-scale*max_bitmap_top);//字符原点位置
        vector<GPUChar>instances;instances.reserve(codepoints.size());
        size_t i=0;int cursor_x=pos.x+width/2;
        for(char32_t cp:codepoints){
            if(i==cursor)cursor_x=now_pos.x;
            auto it=CPUchars.find(cp);
            if(it==CPUchars.end()){// 本帧未就绪：跳过绘制但推进布局
                now_pos.x+=estimate_char_width(cp,height);
                i++;continue;
            }
            auto& Char=it->second;
            GPUChar info;
            info.screen_pos=ivec2(now_pos);
            info.texture_pos=Char.pos;
            info.dim=Char.dim;
            info.bitmap_left=Char.bitmap_left;
            info.bitmap_top=Char.bitmap_top;
            instances.push_back(info);
            now_pos.x+=scale*Char.advance;
            i++;
        }if(i==cursor)cursor_x=now_pos.x;//n个字符共有n+1个可能的光标位置
        if(instances.empty())return width;
        //更新实例VBO
        glBindBuffer(GL_ARRAY_BUFFER,VBO);
        glBufferData(GL_ARRAY_BUFFER,instances.size()*sizeof(GPUChar),instances.data(),
            GL_DYNAMIC_DRAW);

        // 设置 uniform
        glUseProgram(program);
        ErrorCheck(glGetProgramiv,glGetProgramInfoLog,program,GL_LINK_STATUS,
            "文字着色器程序链接失败");

        glUniform2i(window_loc,window_width,window_height);
        glUniform2i(atlas_dim_loc,atlas_width,atlas_height);
        glUniform4f(text_color_loc,color.r,color.g,color.b,color.a);
        glUniform1f(scale_loc,scale);


        // 绑定纹理
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D,textureID);
        GLint texLoc=GetUniformLocation(program,"sampler");
        glUniform1i(texLoc,1);

        // 绘制
        glBindVertexArray(VAO);
        glDrawArraysInstanced(GL_TRIANGLE_FAN,0,4,instances.size());

        // 恢复状态（可选）
        glBindVertexArray(0);
        glUseProgram(0);

        if(cursor>=0)draw_cursor({cursor_x,pos.y},height);
        return width;
    }

    ~text_renderer(){
        stop_workers();

        if(VAO)glDeleteVertexArrays(1,&VAO);
        if(VBO)glDeleteBuffers(1,&VBO);
        if(program)glDeleteProgram(program);
        if(textureID)glDeleteTextures(1,&textureID);

        FT_Done_Face(face);
        FT_Done_FreeType(ft);
        sma_atlas_destroy(rect_atlas);
    }
}tr;

/// <summary>
/// 返回文本宽度
/// </summary>
/// <param name="text">文本内容</param>
/// <param name="height">文本高度</param>
/// <returns></returns>
int get_2Dtext_width(const string& text,int height,Encoding encoding=default_font){
    return tr.get_text_width(text,height,encoding);
}

float get_2Dchar_width(char32_t cp,int height){
    return tr.get_char_width(cp,height);
}

/// <summary>
/// 在指定位置以给定高度绘制二维文本。
/// </summary>
/// <param name="type">要绘制的图元类型。必须为Primitive::text_2D</param>
/// <param name="pos">文本绘制的位置，以整数坐标对 (x,y) 表示</param>
/// <param name="text">要绘制的文本内容</param>
/// <param name="height">文本高度（单位：像素），用于指定渲染尺寸</param>
/// <param name="color">文本颜色（RGBA），其中每个分量的值范围为[0.0, 1.0]。默认为黑色</param>
/// <param name="mode">0表示居中绘制，1表示靠左绘制，2表示靠右绘制</param>
/// <param name="encoding">字符编码，默认为GBK。需注意，写在VS中的代码与控制台输出的字符编码为GBK，而Windows常用UTF_8，Android Studio默认为UTF_8</param>
/// <param name="cursor">光标位置，默认为-1表示不绘制光标。若指定为非负整数，则在文本中对应位置绘制光标</param>
/// <returns>文本宽度</returns>
int draw(Primitive type,ivec2 pos,const string& text,int height,vec4 color={0,0,0,1},int mode=0,Encoding encoding=default_font,int cursor=-1){
    if(type!=Primitive::text_2D)throw invalid_argument("图元种类与参数列表不符");
    if(mode){
        int width=get_2Dtext_width(text,height,encoding);
        if(mode==1)pos.x+=width/2;
        else pos.x-=width/2;
    }
    return tr.render_text(pos,text,height,color,encoding,cursor);
}

class lines_3D_renderer{
private:
    GLuint program=0;
    GLuint VAO=0,VBO=0;
    GLint color_loc=0;
    GLint MVP_loc=0;
    struct lines_3D_struct{
        float pos[3];
    };
public:
    void init(){
        CreateProgram(program,"3Dline.vert","3Dline.frag");
        //创建VAO和VBO
        glGenVertexArrays(1,&VAO);
        glGenBuffers(1,&VBO);
        glBindVertexArray(VAO);
        glBindBuffer(GL_ARRAY_BUFFER,VBO);

        VertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(lines_3D_struct),
            offsetof(lines_3D_struct,pos),0);

        color_loc=GetUniformLocation(program,"color");
        MVP_loc=GetUniformLocation(program,"MVP");

        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER,0);
    }

    void render_3Dlines(const vector<vec3>& pos,const vec4& color){
        if(!pos.size())return;
        glUseProgram(program);
        ErrorCheck(glGetProgramiv,glGetProgramInfoLog,program,GL_LINK_STATUS,
            "3D线段着色器程序链接失败");
        glUniform4f(color_loc,color.r,color.g,color.b,color.a);
        mat4 mvp=MVP_matrix();//获取MVP矩阵
        glUniformMatrix4fv(MVP_loc,1,GL_FALSE,mvp.data());//传递MVP矩阵到着色器

        vector<lines_3D_struct> lines_pos;
        for(auto i:pos){
            lines_3D_struct line_pos;
            line_pos.pos[0]=i.x;
            line_pos.pos[1]=i.y;
            line_pos.pos[2]=i.z;
            lines_pos.push_back(line_pos);
        }

        //更新实例VBO
        glBindBuffer(GL_ARRAY_BUFFER,VBO);
        glBufferData(GL_ARRAY_BUFFER,lines_pos.size()*sizeof(lines_3D_struct),lines_pos.data(),
            GL_DYNAMIC_DRAW);

        //绘制
        glBindVertexArray(VAO);
        glDrawArrays(GL_LINE_STRIP,0,lines_pos.size());
        glBindVertexArray(0);
        glUseProgram(0);
    }

    ~lines_3D_renderer(){
        if(VBO)glDeleteBuffers(1,&VBO);
        if(program)glDeleteProgram(program);
        if(VAO)glDeleteVertexArrays(1,&VAO);
    }
}l3r;

/// <summary>
/// 绘制3D线段
/// </summary>
/// <param name="type">图元类型，只能为Primitive::lines_3D</param>
/// <param name="pos">线段顶点坐标</param>
/// <param name="color">线段颜色</param>
void draw(Primitive type,const vector<vec3>& pos,const vec4& color={0,0,0,1}){
    if(type!=Primitive::lines_3D)throw invalid_argument("图元种类与参数列表不符");
    if(color.a==-1){ //如果alpha分量为-1，表示启用反色混合模式
        InverseBlendGuard blend_guard;
        l3r.render_3Dlines(pos,{1,1,1,1});
    }
    else l3r.render_3Dlines(pos,color);
}


class lines_2D_renderer{
private:
    GLuint program=0;
    GLuint VAO=0,VBO=0;
    GLint color_loc;
    struct lines_2D_struct{
        float pos[2];
    };
public:
    void init(){
        CreateProgram(program,"2Dline.vert","2Dline.frag");
        //创建VAO和VBO
        glGenVertexArrays(1,&VAO);
        glGenBuffers(1,&VBO);
        glBindVertexArray(VAO);
        glBindBuffer(GL_ARRAY_BUFFER,VBO);

        VertexAttribPointer(0,2,GL_FLOAT,GL_FALSE,sizeof(lines_2D_struct),
            offsetof(lines_2D_struct,pos),0);

        color_loc=GetUniformLocation(program,"color");
        if(color_loc==-1)throw runtime_error("无法获取uniform位置：color");

        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER,0);
    }

    void render_2Dlines(const vector<ivec2>& pos,const vec4& color){
        if(!pos.size())return;
        glUseProgram(program);
        ErrorCheck(glGetProgramiv,glGetProgramInfoLog,program,GL_LINK_STATUS,
            "2D线段着色器程序链接失败");
        glUniform4f(color_loc,color.r,color.g,color.b,color.a);

        vector<lines_2D_struct> lines_pos;
        for(auto i:pos){
            lines_2D_struct line_pos;
            line_pos.pos[0]=i.x/(window_width/2.0);
            line_pos.pos[1]=i.y/(window_height/2.0);
            lines_pos.push_back(line_pos);
        }

        //更新实例VBO
        glBindBuffer(GL_ARRAY_BUFFER,VBO);
        glBufferData(GL_ARRAY_BUFFER,lines_pos.size()*sizeof(lines_2D_struct),lines_pos.data(),
            GL_DYNAMIC_DRAW);

        //绘制
        glBindVertexArray(VAO);
        glDrawArrays(GL_LINE_STRIP,0,lines_pos.size());
        glBindVertexArray(0);
        glUseProgram(0);
    }

    ~lines_2D_renderer(){
        if(VBO)glDeleteBuffers(1,&VBO);
        if(program)glDeleteProgram(program);
        if(VAO)glDeleteVertexArrays(1,&VAO);
    }
}l2r;

class polygon_renderer{
private:
    GLuint program_2D=0,program_3D=0;
    GLuint TBOID;//将顶点数据数组存储为纹理
    GLuint VAO_2D=0,VAO_3D=0,VBO_2D=0,VBO_3D=0;
    GLint MVP_loc;
    GLint TBO_loc_2D,TBO_loc_3D;
    GLint color_loc_2D,color_loc_3D;
    GLint count_loc_2D,count_loc_3D;//顶点数量uniform位置
    GLint origin_loc;
    GLint axis_x_loc,axis_y_loc;
    struct polygon_2D_struct{
        vec2 pos;
    };
    struct polygon_3D_struct{
        vec2 pos;
    };
public:
    void init(){
        //创建纹理缓冲区对象
        glGenTextures(1,&TBOID);
        glBindTexture(GL_TEXTURE_2D,TBOID);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_REPEAT);

        //2D
        CreateProgram(program_2D,"2Dpolygon.vert","polygon.frag");
        glUseProgram(program_2D);
        TBO_loc_2D=GetUniformLocation(program_2D,"TBO");
        color_loc_2D=GetUniformLocation(program_2D,"color");
        count_loc_2D=GetUniformLocation(program_2D,"vertex_count");
        //创建VAO与VBO
        glGenVertexArrays(1,&VAO_2D);
        glGenBuffers(1,&VBO_2D);
        glBindVertexArray(VAO_2D);
        glBindBuffer(GL_ARRAY_BUFFER,VBO_2D);
        VertexAttribPointer(0,2,GL_FLOAT,GL_FALSE,sizeof(polygon_2D_struct),
            offsetof(polygon_2D_struct,pos),0);

        //3D
        CreateProgram(program_3D,"3Dpolygon.vert","polygon.frag");
        glUseProgram(program_3D);
        TBO_loc_3D=GetUniformLocation(program_3D,"TBO");
        color_loc_3D=GetUniformLocation(program_3D,"color");
        count_loc_3D=GetUniformLocation(program_3D,"vertex_count");
        MVP_loc=GetUniformLocation(program_3D,"MVP");
        origin_loc=GetUniformLocation(program_3D,"origin");
        axis_x_loc=GetUniformLocation(program_3D,"axis_x");
        axis_y_loc=GetUniformLocation(program_3D,"axis_y");
        //创建VAO与VBO
        glGenVertexArrays(1,&VAO_3D);
        glGenBuffers(1,&VBO_3D);
        glBindVertexArray(VAO_3D);
        glBindBuffer(GL_ARRAY_BUFFER,VBO_3D);
        VertexAttribPointer(0,2,GL_FLOAT,GL_FALSE,sizeof(polygon_3D_struct),
            offsetof(polygon_3D_struct,pos),0);

        glBindVertexArray(0);
        glUseProgram(0);
    }

    void render_2Dpolygon(const vector<ivec2>& pos,const vec4& color){
        vector<vec2> Pos;
        Pos.reserve(pos.size());
        for(auto& i:pos)Pos.emplace_back(i.x,i.y);
        float min_x=FLT_MAX,min_y=FLT_MAX,max_x=-FLT_MAX,max_y=-FLT_MAX;//包络框
        for(auto& i:Pos){
            i.first/=window_width/2.0;
            i.second/=window_height/2.0;
            if(i.first<min_x)min_x=i.first;
            if(i.second<min_y)min_y=i.second;
            if(i.first>max_x)max_x=i.first;
            if(i.second>max_y)max_y=i.second;
        }

        glUseProgram(program_2D);
        ErrorCheck(glGetProgramiv,glGetProgramInfoLog,program_2D,GL_LINK_STATUS,
            "2D多边形着色器程序链接失败");

        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D,TBOID);
        glUniform1i(TBO_loc_2D,2);
        // 将顶点数据上传到纹理缓冲区对象
        glBindTexture(GL_TEXTURE_2D,TBOID);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RG32F,Pos.size(),
            1, // 高度为1
            0,GL_RG,GL_FLOAT,Pos.data());

        glUniform4f(color_loc_2D,color.r,color.g,color.b,color.a);
        glUniform1i(count_loc_2D,Pos.size());

        //更新实例VBO
        vector<vec2> vertex={{min_x,max_y},
            {min_x,min_y},
            {max_x,min_y},
            {max_x,max_y}};
        glBindBuffer(GL_ARRAY_BUFFER,VBO_2D);
        glBufferData(GL_ARRAY_BUFFER,vertex.size()*sizeof(polygon_2D_struct),vertex.data(),
            GL_DYNAMIC_DRAW);

        // 绘制
        glBindVertexArray(VAO_2D);
        glDrawArrays(GL_TRIANGLE_FAN,0,4);
        glBindVertexArray(0);
        glUseProgram(0);
    }

    void render_3Dpolygon(const vector<vec2>& pos,const vec4& color,const vec3& origin,const vec3& normal,const vec3& up){
        vec3 axis_x=cross(up,normal);
        axis_x.normalize();
        vec3 axis_y=cross(normal,axis_x);
        axis_y.normalize();
        float min_x=FLT_MAX,min_y=FLT_MAX,max_x=-FLT_MAX,max_y=-FLT_MAX;//包络框
        for(auto& i:pos){
            if(i.first<min_x)min_x=i.first;
            if(i.second<min_y)min_y=i.second;
            if(i.first>max_x)max_x=i.first;
            if(i.second>max_y)max_y=i.second;
        }

        glUseProgram(program_3D);
        ErrorCheck(glGetProgramiv,glGetProgramInfoLog,program_3D,GL_LINK_STATUS,"3D多边形着色器程序链接失败");

        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D,TBOID);
        glUniform1i(TBO_loc_3D,2);
        // 将顶点数据上传到纹理缓冲区对象
        glBindTexture(GL_TEXTURE_2D,TBOID);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RG32F,pos.size(),
            1, // 高度为1
            0,GL_RG,GL_FLOAT,pos.data());

        mat4 mvp=MVP_matrix();
        glUniformMatrix4fv(MVP_loc,1,GL_FALSE,mvp.data());
        glUniform4f(color_loc_3D,color.r,color.g,color.b,color.a);
        glUniform1i(count_loc_3D,pos.size());
        glUniform3f(origin_loc,origin.x,origin.y,origin.z);
        glUniform3f(axis_x_loc,axis_x.x,axis_x.y,axis_x.z);
        glUniform3f(axis_y_loc,axis_y.x,axis_y.y,axis_y.z);

        //更新实例VBO
        vector<vec2> vertex={{min_x,max_y},
            {min_x,min_y},
            {max_x,min_y},
            {max_x,max_y}};
        glBindBuffer(GL_ARRAY_BUFFER,VBO_3D);
        glBufferData(GL_ARRAY_BUFFER,vertex.size()*sizeof(polygon_3D_struct),vertex.data(),
            GL_DYNAMIC_DRAW);

        //绘制
        glBindVertexArray(VAO_3D);
        glDrawArrays(GL_TRIANGLE_FAN,0,4);
        glBindVertexArray(0);
        glUseProgram(0);
    }

    ~polygon_renderer(){
        if(program_2D)glDeleteProgram(program_2D);
        if(program_3D)glDeleteProgram(program_3D);
        if(VAO_2D)glDeleteVertexArrays(1,&VAO_2D);
        if(VAO_3D)glDeleteVertexArrays(1,&VAO_3D);
        if(VBO_3D)glDeleteVertexArrays(1,&VBO_3D);
        if(TBOID)glDeleteTextures(1,&TBOID);
    }
}pr;

/// <summary>
/// 绘制2D线段或2D多边形。
/// </summary>
/// <param name="type">要绘制的图元类型（Primitive::lines_2D或Primitive::polygon_2D）</param>
/// <param name="pos">顶点列表，单位为像素</param>
/// <param name="color">绘制颜色。默认黑色。color.a==-1时表示启用反色混合模式</param>
void draw(Primitive type,const vector<ivec2>& pos,const vec4& color={0,0,0,1}){
    function<void(const vector<ivec2>&,const vec4&)> func;
    switch(type){
    case Primitive::lines_2D:
        func=bind(&lines_2D_renderer::render_2Dlines,&l2r,placeholders::_1,placeholders::_2);
        break;
    case Primitive::polygon_2D:
        func=bind(&polygon_renderer::render_2Dpolygon,&pr,placeholders::_1,placeholders::_2);
        break;
    default:
        throw invalid_argument("图元种类与参数列表不符");
    }
    if(color.a==-1){ //如果alpha分量为-1，表示启用反色混合模式
        InverseBlendGuard blend_guard;
        func(pos,{1,1,1,1});
    }
    else func(pos,color);
}

/// <summary>
/// 绘制3D多边形
/// </summary>
/// <param name="type">要绘制的图元类型。必须为Primitive::polygon_3D</param>
/// <param name="pos">顶点列表，单位为米</param>
/// <param name="color">绘制颜色</param>
/// <param name="origin">多边形所在平面的原点在三维世界中的坐标</param>
/// <param name="normal">多边形所在平面的法向量</param>
/// <param name="up">多边形所在平面的大致y轴正方向在三维世界中的单位方向向量，用于与normal叉乘得出精确x轴正方向</param>
void
draw(Primitive type,const vector<vec2>& pos,const vec4& color,const vec3& origin,const vec3& normal,
    const vec3& up={0,1,0}){
    if(type!=Primitive::polygon_3D)throw invalid_argument("图元种类与参数列表不符");
    if(color.a==-1){ //如果alpha分量为-1，表示启用反色混合模式
        InverseBlendGuard blend_guard;
        pr.render_3Dpolygon(pos,{1,1,1,1},origin,normal,up);
    }
    else pr.render_3Dpolygon(pos,color,origin,normal,up);
}

class rectangle_2D_renderer{
private:
    GLuint program=0;
    GLuint VAO=0,VBO=0;
    GLint window_loc;
    struct rectangle_2D_struct{
        ivec2 center,dim;
        vec4 border_color,inside_color;
        int thickness;
    };
public:
    void init(){
        CreateProgram(program,"2Drectangle.vert","2Drectangle.frag");

        glGenVertexArrays(1,&VAO);
        glGenBuffers(1,&VBO);
        glBindVertexArray(VAO);
        glBindBuffer(GL_ARRAY_BUFFER,VBO);

        VertexAttribIPointer(0,2,GL_INT,sizeof(rectangle_2D_struct),
            offsetof(rectangle_2D_struct,center));
        VertexAttribIPointer(1,2,GL_INT,sizeof(rectangle_2D_struct),
            offsetof(rectangle_2D_struct,dim));
        VertexAttribPointer(2,4,GL_FLOAT,GL_FALSE,sizeof(rectangle_2D_struct),
            offsetof(rectangle_2D_struct,border_color));
        VertexAttribPointer(3,4,GL_FLOAT,GL_FALSE,sizeof(rectangle_2D_struct),
            offsetof(rectangle_2D_struct,inside_color));
        VertexAttribIPointer(4,1,GL_INT,sizeof(rectangle_2D_struct),
            offsetof(rectangle_2D_struct,thickness));

        window_loc=GetUniformLocation(program,"window");
        if(window_loc==-1)throw runtime_error("无法获取uniform位置：window");

        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER,0);
    }

    void render_2D_rectangle(ivec2 center,ivec2 dim,vec4 border_color,vec4 inside_color,
        int thickness){
        rectangle_2D_struct rectangle={center,dim,border_color,inside_color,thickness};
        glUseProgram(program);
        ErrorCheck(glGetProgramiv,glGetProgramInfoLog,program,GL_LINK_STATUS,
            "2D矩形着色器程序链接失败");
        glUniform2i(window_loc,window_width,window_height);
        //更新实例VBO
        glBindBuffer(GL_ARRAY_BUFFER,VBO);
        glBufferData(GL_ARRAY_BUFFER,1*sizeof(rectangle_2D_struct),&rectangle,GL_DYNAMIC_DRAW);
        //绘制
        glBindVertexArray(VAO);
        glDrawArraysInstanced(GL_TRIANGLE_FAN,0,4,1);
        glBindVertexArray(0);
        glUseProgram(0);
    }
}r2r;

/// <summary>
/// 绘制2D矩形
/// </summary>
/// <param name="type">图元类型，只能为Primitive::rectangle_2D</param>
/// <param name="center">中心位置</param>
/// <param name="dim">尺寸</param>
/// <param name="border_color">边框颜色，默认为黑色</param>
/// <param name="inside_color">内部颜色，默认为透明</param>
/// <param name="thickness">边框厚度，默认为0</param>
//template<Primitive type> requires (type== Primitive::rectangle_2D)
void draw(Primitive type,ivec2 center,ivec2 dim,vec4 border_color={0,0,0,1},vec4 inside_color={0,0,0,0},int thickness=0){
    if(type!=Primitive::rectangle_2D)throw invalid_argument("图元种类与参数列表不符");
    if(border_color.a==-1){ //如果alpha分量为-1，表示启用反色混合模式
        InverseBlendGuard blend_guard;
        r2r.render_2D_rectangle(center,dim,{1,1,1,1},{1,1,1,1},thickness);
    }
    else if(inside_color.a==0)
        l2r.render_2Dlines({{center.x-dim.x/2,center.y+dim.y/2},
            {center.x-dim.x/2,center.y-dim.y/2},
            {center.x+dim.x/2,center.y-dim.y/2},
            {center.x+dim.x/2,center.y+dim.y/2}},border_color);
    else r2r.render_2D_rectangle(center,dim,border_color,inside_color,thickness);
}

class rounded_rectangle_2D_renderer{
private:
    GLuint program=0;
    GLuint VAO=0,VBO=0;
    GLint window_loc;
    struct rounded_rectangle_2D_struct{
        int pos[2],width,height,r;
        vec4 inside_color,border_color;
        int thickness;
    };
public:
    void init(){
        CreateProgram(program,"2Drounded_rectangle.vert","2Drounded_rectangle.frag");
        ErrorCheck(glGetProgramiv,glGetProgramInfoLog,program,GL_LINK_STATUS,"2D圆角矩形着色器程序链接失败");
        //创建VAO和VBO
        glGenVertexArrays(1,&VAO);
        glGenBuffers(1,&VBO);
        glBindVertexArray(VAO);
        glBindBuffer(GL_ARRAY_BUFFER,VBO);

        VertexAttribIPointer(0,2,GL_INT,sizeof(rounded_rectangle_2D_struct),
            offsetof(rounded_rectangle_2D_struct,pos));
        VertexAttribIPointer(1,1,GL_INT,sizeof(rounded_rectangle_2D_struct),
            offsetof(rounded_rectangle_2D_struct,width));
        VertexAttribIPointer(2,1,GL_INT,sizeof(rounded_rectangle_2D_struct),
            offsetof(rounded_rectangle_2D_struct,height));
        VertexAttribIPointer(3,1,GL_INT,sizeof(rounded_rectangle_2D_struct),
            offsetof(rounded_rectangle_2D_struct,r));
        VertexAttribPointer(4,4,GL_FLOAT,GL_FALSE,sizeof(rounded_rectangle_2D_struct),
            offsetof(rounded_rectangle_2D_struct,inside_color));
        VertexAttribPointer(5,4,GL_FLOAT,GL_FALSE,sizeof(rounded_rectangle_2D_struct),
            offsetof(rounded_rectangle_2D_struct,border_color));
        VertexAttribIPointer(6,1,GL_INT,sizeof(rounded_rectangle_2D_struct),
            offsetof(rounded_rectangle_2D_struct,thickness));

        window_loc=GetUniformLocation(program,"window");
        if(window_loc==-1)throw runtime_error("无法获取uniform位置：window");

        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER,0);
    }

    void render_2Drounded_rectangle(ivec2 pos,ivec2 dim,int r,vec4 inside_color,
        vec4 border_color,int thickness){
        glUseProgram(program);
        glUniform2i(window_loc,window_width,window_height);
        rounded_rectangle_2D_struct rounded_rectangle{pos.x,pos.y,dim.x,dim.y,r,inside_color,
            border_color,thickness};
        //更新实例VBO
        glBindBuffer(GL_ARRAY_BUFFER,VBO);
        glBufferData(GL_ARRAY_BUFFER,1*sizeof(rounded_rectangle_2D_struct),&rounded_rectangle,
            GL_DYNAMIC_DRAW);
        //绘制
        glBindVertexArray(VAO);
        glDrawArraysInstanced(GL_TRIANGLE_FAN,0,4,1);
        glBindVertexArray(0);
        glUseProgram(0);
    }

    ~rounded_rectangle_2D_renderer(){
        if(VBO)glDeleteBuffers(1,&VBO);
        if(program)glDeleteProgram(program);
        if(VAO)glDeleteVertexArrays(1,&VAO);
    }
}rr2r;

/// <summary>
/// 绘制二维圆角矩形
/// </summary>
/// <param name="type">图元种类。必须为Primitive::rounded_rectangle_2D</param>
/// <param name="pos">中心位置</param>
/// <param name="width">总宽度</param>
/// <param name="height">总高度</param>
/// <param name="r">圆角半径</param>
/// <param name="inside_color">内部填充颜色，默认为白色</param>
/// <param name="border_color">线框颜色，默认为黑色</param>
/// <param name="thickness">线框粗细，默认为1</param>
//template<Primitive type> requires (type==Primitive::rounded_rectangle_2D)
void draw(Primitive type,ivec2 pos,ivec2 dim,int r,vec4 inside_color={1,1,1,1},
    vec4 border_color={0,0,0,1},int thickness=1){
    if(type!=Primitive::rounded_rectangle_2D)throw invalid_argument("图元种类与参数列表不符");
    if(inside_color.a==-1){ //如果alpha分量为-1，表示启用反色混合模式
        InverseBlendGuard blend_guard;
        rr2r.render_2Drounded_rectangle(pos,dim,r,{1,1,1,1},border_color,thickness);
    }
    else rr2r.render_2Drounded_rectangle(pos,dim,r,inside_color,border_color,thickness);
}

// ==================== 2D 图像渲染器 ====================
// 设计要点：
// 1. 单张 RGBA8 图集（宽度 = GL_MAX_TEXTURE_SIZE，高度按需增长），用 smol-atlas 做矩形打包。
// 2. set_image 时 CPU 侧倒序写入 atlas（row 0 = 视觉顶部 -> 写入 atlas 时反向），
//    使得 atlas 行 0 对应该图块的视觉底部，与 GL 纹理 v=0 在底部的约定天然对齐。
// 3. GPU 上传通过脏矩形增量 glTexSubImage2D 懒执行，灭屏恢复时 allocated_height 归零走全量重传。
// 4. draw 以屏幕中心为 pos，y 向上为正，与 rectangle_2D 同款 NDC 变换。

class image_renderer{
private:
    GLuint program=0;
    GLuint textureID=0;
    GLuint VAO=0,VBO=0;

    GLint window_loc=-1;
    GLint atlas_dim_loc=-1;
    GLint sampler_loc=-1;

    GLint max_texture_size=0;
    GLint allocated_height=0;

    int atlas_width=0;
    int atlas_height=0;
    vector<uint8_t> texture_atlas;       // RGBA8，atlas_width * atlas_height * 4
    smol_atlas_t* rect_atlas=nullptr;

    bool inited=false;
    bool atlas_dirty=false;
    ivec2 dirty_min{INT_MAX,INT_MAX};
    ivec2 dirty_max{0,0};

    static constexpr int pad=2;          // 图块四周留 2 像素，隔离线性过滤边缘串色

    struct ImageSlot{
        ivec2 pos;                       // 图块内实图左上角在图集中的位置（不含 pad）
        ivec2 dim;                       // 图像内容尺寸
        smol_atlas_item_t* item=nullptr; // sma 分配的矩形，dim 变化时才用 remove/add
    };
    unordered_map<size_t,ImageSlot> images;
    size_t next_id=1;                    // 0 保留为 "注册新图" 哨兵

    // 与 GPU 端 attribute 一一对应
    struct image_2D_struct{
        ivec2 pos;           // 屏幕中心（像素，屏幕中心为 (0,0)，y 向上）
        ivec2 texture_pos;   // 图块在图集中的下边界（v=min 侧，视觉上=图块左下角）
        ivec2 texture_dim;   // 图块视觉尺寸（像素）
        ivec2 src_pos;       // 子矩形偏移，图块视觉左上为原点，y 向下
        ivec2 src_dim;       // 子矩形尺寸
        ivec2 dst_dim;       // 屏幕绘制尺寸（逻辑像素，最终再乘 scale）
        float scale;         // 统一缩放系数
    };

    // 把 src（RGBA8、行主序、row 0 = 视觉顶部）倒序写入 texture_atlas 的 pos 处。
    // 写入后 atlas 行 0 对应该图块视觉底部，故 GL v=0 也是图块底部，无需在着色器翻转。
    void write_pixels(const uint8_t* src,ivec2 dim,ivec2 pos){
        const size_t row_bytes=(size_t)dim.x*4;
        for(int r=0; r<dim.y; r++){
            int dst_row=pos.y+(dim.y-1-r);
            memcpy(&texture_atlas[(size_t)dst_row*atlas_width*4+(size_t)pos.x*4],
                src+(size_t)r*row_bytes,row_bytes);
        }
        dirty_min.x=min(dirty_min.x,pos.x);
        dirty_min.y=min(dirty_min.y,pos.y);
        dirty_max.x=max(dirty_max.x,pos.x+dim.x);
        dirty_max.y=max(dirty_max.y,pos.y+dim.y);
        atlas_dirty=true;
    }

    // 在 atlas 中申请槽位并写入；id 的新旧由调用方判断，此处只负责填 images[id]。
    void alloc_slot(const uint8_t* src,ivec2 dim,size_t id){
        const int alloc_w=dim.x+pad*2;
        const int alloc_h=dim.y+pad*2;
        smol_atlas_item_t* item=sma_item_add(rect_atlas,alloc_w,alloc_h);
        if(!item)throw runtime_error("图像图集已满，无法注册新图像");

        const int ix=sma_item_x(item);
        const int iy=sma_item_y(item);
        const int new_h=iy+alloc_h;
        if(new_h>atlas_height){
            atlas_height=new_h;
            texture_atlas.resize((size_t)atlas_width*atlas_height*4);
        }
        ivec2 pos{ix+pad,iy+pad};

        // 把整个 alloc 区域刷透明，防止旧图残留被 GL_LINEAR 在边缘采到
        for(int r=iy; r<iy+alloc_h; r++){
            memset(&texture_atlas[(size_t)r*atlas_width*4+(size_t)ix*4],0,
                (size_t)alloc_w*4);
        }

        write_pixels(src,dim,pos);

        // 脏矩形覆盖整个 alloc 区域（含 pad），确保清空也同步到 GPU
        dirty_min.x=min(dirty_min.x,ix);
        dirty_min.y=min(dirty_min.y,iy);
        dirty_max.x=max(dirty_max.x,ix+alloc_w);
        dirty_max.y=max(dirty_max.y,iy+alloc_h);
        atlas_dirty=true;

        images[id]=ImageSlot{pos,dim,item};
    }

    // 按脏矩形增量上传；atlas_height 增长时全量重传。
    // 调用前调用方需已 glActiveTexture(GL_TEXTURE0)。
    void update_texture(){
        if(!inited||!atlas_dirty)return;
        if(atlas_height==0){ atlas_dirty=false; return; }

        glPixelStorei(GL_UNPACK_ALIGNMENT,1);
        glBindTexture(GL_TEXTURE_2D,textureID);

        if(atlas_height>allocated_height){
            glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,atlas_width,atlas_height,0,
                GL_RGBA,GL_UNSIGNED_BYTE,texture_atlas.data());
            allocated_height=atlas_height;
        }
        else if(dirty_min.x<dirty_max.x&&dirty_min.y<dirty_max.y){
            const int w=dirty_max.x-dirty_min.x;
            const int h=dirty_max.y-dirty_min.y;
            vector<uint8_t> buf((size_t)w*h*4);
            for(int y=0; y<h; y++){
                memcpy(&buf[(size_t)y*w*4],
                    &texture_atlas[(size_t)(dirty_min.y+y)*atlas_width*4
                    +(size_t)dirty_min.x*4],
                    (size_t)w*4);
            }
            glTexSubImage2D(GL_TEXTURE_2D,0,dirty_min.x,dirty_min.y,w,h,
                GL_RGBA,GL_UNSIGNED_BYTE,buf.data());
        }

        glBindTexture(GL_TEXTURE_2D,0);
        atlas_dirty=false;
        dirty_min={INT_MAX,INT_MAX};
        dirty_max={0,0};
    }

    // 底层提交：所有 draw 变体最终汇聚到这里
    // mode: 0=中心 1=左上 2=右上 3=左下 4=右下（pos 为该参考点的屏幕坐标）
    void submit_image(ivec2 pos,size_t id,
        ivec2 src_pos,ivec2 src_dim,ivec2 dst_dim,float scale,
        int mode=0){
        auto it=images.find(id);
        if(it==images.end())return;  // 未注册 / 过渡期：静默跳过

        // ---- 根据 mode 反算图像中心的屏幕坐标 ----
        const float hw=dst_dim.x*scale*0.5f;
        const float hh=dst_dim.y*scale*0.5f;
        float cx=pos.x,cy=pos.y;
        switch(mode){
        case 1: cx+=hw; cy-=hh; break;   // pos = 左上
        case 2: cx-=hw; cy-=hh; break;   // pos = 右上
        case 3: cx+=hw; cy+=hh; break;   // pos = 左下
        case 4: cx-=hw; cy+=hh; break;   // pos = 右下
        default: break;                       // 0 或未知：pos = 中心
        }
        const ivec2 center{
            (int)std::lround(cx),
            (int)std::lround(cy)
        };

        glActiveTexture(GL_TEXTURE0);
        update_texture();
        glBindTexture(GL_TEXTURE_2D,textureID);

        image_2D_struct inst;
        inst.pos=center;       // <-- 使用反算后的中心
        inst.texture_pos=it->second.pos;
        inst.texture_dim=it->second.dim;
        inst.src_pos=src_pos;
        inst.src_dim=src_dim;
        inst.dst_dim=dst_dim;
        inst.scale=scale;

        glUseProgram(program);
        ErrorCheck(glGetProgramiv,glGetProgramInfoLog,program,GL_LINK_STATUS,
            "2D图像着色器程序链接失败");
        glUniform2i(window_loc,window_width,window_height);
        glUniform2i(atlas_dim_loc,atlas_width,atlas_height);
        glUniform1i(sampler_loc,0);

        glBindBuffer(GL_ARRAY_BUFFER,VBO);
        glBufferData(GL_ARRAY_BUFFER,sizeof(image_2D_struct),&inst,GL_DYNAMIC_DRAW);

        glBindVertexArray(VAO);
        glDrawArraysInstanced(GL_TRIANGLE_FAN,0,4,1);
        glBindVertexArray(0);
        glUseProgram(0);
    }
public:
    // 注册（id==0）或更新（id!=0）一张图像，返回可用来绘制的 id。
    size_t set_image(uint8_t* src,ivec2 dim,size_t id=0){
        if(!inited)throw runtime_error("image_renderer 未初始化");
        if(dim.x<=0||dim.y<=0)throw invalid_argument("图像尺寸必须为正");

        if(id==0){
            id=next_id++;
            alloc_slot(src,dim,id);
            return id;
        }

        auto it=images.find(id);
        if(it==images.end()){
            // 未注册的 id：视作用指定 id 注册；同步 next_id 防止后续冲突
            if(id>=next_id)next_id=id+1;
            alloc_slot(src,dim,id);
            return id;
        }

        if(it->second.dim==dim){
            // 同尺寸原地覆写：零分配、零 sma 操作、零 GPU 对象重建
            write_pixels(src,dim,it->second.pos);
        }
        else{
            // 尺寸变化：回收旧矩形，用同一 id 重新注册
            sma_item_remove(rect_atlas,it->second.item);
            images.erase(it);
            alloc_slot(src,dim,id);
        }
        return id;
    }

    // 整图：src = 全图，dst = 全图
    void render_2D_image(ivec2 pos,size_t id,float scale,int mode=0){
        auto it=images.find(id);
        if(it==images.end())return;
        submit_image(pos,id,{0,0},it->second.dim,it->second.dim,scale,mode);
    }

    // 子矩形 1:1 按像素：dst = src_dim
    void render_2D_image(ivec2 pos,size_t id,
        ivec2 src_pos,ivec2 src_dim,float scale=1.0f,int mode=0){
        submit_image(pos,id,src_pos,src_dim,src_dim,scale,mode);
    }

    // 子矩形拉伸：dst 独立
    void render_2D_image(ivec2 pos,size_t id,
        ivec2 src_pos,ivec2 src_dim,ivec2 dst_dim,
        float scale=1.0f,int mode=0){
        submit_image(pos,id,src_pos,src_dim,dst_dim,scale,mode);
    }

    void init(){
        // 段 1：CPU 侧资源只创建一次；灭屏重建时保留 images / texture_atlas / rect_atlas
        if(!inited){
            glGetIntegerv(GL_MAX_TEXTURE_SIZE,&max_texture_size);
            atlas_width=max_texture_size;
            atlas_height=0;
            texture_atlas.clear();
            rect_atlas=sma_atlas_create(atlas_width,max_texture_size);
            if(!rect_atlas)throw runtime_error("无法创建图像图集");
            inited=true;
        }

        // 段 2：GPU 侧对象每次重建
        CreateProgram(program,"2Dimage.vert","2Dimage.frag");

        glGenTextures(1,&textureID);
        glBindTexture(GL_TEXTURE_2D,textureID);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);

        window_loc=GetUniformLocation(program,"window");
        atlas_dim_loc=GetUniformLocation(program,"atlas_dim");
        sampler_loc=GetUniformLocation(program,"atlas");

        glGenVertexArrays(1,&VAO);
        glGenBuffers(1,&VBO);
        glBindVertexArray(VAO);
        glBindBuffer(GL_ARRAY_BUFFER,VBO);

        VertexAttribIPointer(0,2,GL_INT,sizeof(image_2D_struct),
            offsetof(image_2D_struct,pos));
        VertexAttribIPointer(1,2,GL_INT,sizeof(image_2D_struct),
            offsetof(image_2D_struct,texture_pos));
        VertexAttribIPointer(2,2,GL_INT,sizeof(image_2D_struct),
            offsetof(image_2D_struct,texture_dim));
        VertexAttribIPointer(3,2,GL_INT,sizeof(image_2D_struct),
            offsetof(image_2D_struct,src_pos));
        VertexAttribIPointer(4,2,GL_INT,sizeof(image_2D_struct),
            offsetof(image_2D_struct,src_dim));
        VertexAttribIPointer(5,2,GL_INT,sizeof(image_2D_struct),
            offsetof(image_2D_struct,dst_dim));
        VertexAttribPointer(6,1,GL_FLOAT,GL_FALSE,sizeof(image_2D_struct),
            offsetof(image_2D_struct,scale));

        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER,0);
        glUseProgram(0);

        // 灭屏后把 CPU 侧已有图集全量推回新上下文
        allocated_height=0;
        atlas_dirty=true;
        update_texture();
    }

    ~image_renderer(){
        if(VAO)glDeleteVertexArrays(1,&VAO);
        if(VBO)glDeleteBuffers(1,&VBO);
        if(program)glDeleteProgram(program);
        if(textureID)glDeleteTextures(1,&textureID);
        if(rect_atlas)sma_atlas_destroy(rect_atlas);
    }
}ir;

/// <summary>
/// 注册或更新一张图像（转发到 image_renderer 单例 ir）。
/// </summary>
/// <param name="src">RGBA8 像素数据，行主序，row 0 = 视觉顶部，长度至少 dim.x*dim.y*4</param>
/// <param name="dim">图像尺寸（像素）</param>
/// <param name="id">0 表示注册新图并返回新 id；非 0 表示更新对应 id（若不存在则用该 id 注册）</param>
/// <returns>可用于 draw 的图像 id</returns>
/// <remarks>调用前需已执行 image_renderer::init()；否则 ir.set_image 会抛异常。</remarks>
size_t set_image(uint8_t* src,ivec2 dim,size_t id=0){
    return ir.set_image(src,dim,id);
}

/// <summary>
/// 从 PNG 文件注册或更新一张图像（转发到 image_renderer 单例 ir）。
/// </summary>
/// <param name="p">相对于 textures/ 目录的路径，例如 "icons/heart.png"</param>
/// <param name="id">0 表示注册新图并返回新 id；非 0 表示更新对应 id（若不存在则用该 id 注册）</param>
/// <returns>可用于 draw 的图像 id</returns>
/// <remarks>文件加载失败时抛 runtime_error；调用前需已执行 image_renderer::init()。</remarks>
size_t set_image(fs::path p,size_t id=0){
    const fs::path full=fs::path("textures")/p;
    int w=0,h=0,ch=0;
    uint8_t* data=nullptr;

#if defined(__ANDROID__) || defined(__OHOS__)
    try{
        vector<uint8_t> png=loadAsset(full.string().c_str());
        data=stbi_load_from_memory(png.data(),(int)png.size(),&w,&h,&ch,4);
    }
    catch(exception&){ data=nullptr; }
#else
    data=stbi_load(full.string().c_str(),&w,&h,&ch,4);
#endif

    if(!data)
        throw runtime_error("无法加载图像："+full.string());

    // RAII guard：即使 ir.set_image 抛异常（如图集满），stbi 分配的内存也能释放
    struct StbiGuard{ uint8_t* d; ~StbiGuard(){ if(d) stbi_image_free(d); } } guard{data};

    return ir.set_image(data,{w,h},id);
}

/// <summary>以屏幕坐标 pos 绘制整图。</summary>
/// <param name="mode">pos 参考点：0=中心(默认) 1=左上 2=右上 3=左下 4=右下</param>
void draw(Primitive type,ivec2 pos,size_t id,float scale=1.0f,int mode=0){
    if(type!=Primitive::image_2D)throw invalid_argument("图元种类与参数列表不符");
    ir.render_2D_image(pos,id,scale,mode);
}

/// <summary>以屏幕坐标 pos 绘制图块内的子矩形（1:1 按像素，再乘 scale）。</summary>
/// <param name="src_pos">子矩形偏移，相对图块视觉左上角，y 向下</param>
/// <param name="src_dim">子矩形尺寸（像素）</param>
/// <param name="scale">缩放系数</param>
/// <param name="mode">pos 参考点：0=中心(默认) 1=左上 2=右上 3=左下 4=右下</param>
void draw(Primitive type,ivec2 pos,size_t id,
    ivec2 src_pos,ivec2 src_dim,float scale=1.0f,int mode=0){
    if(type!=Primitive::image_2D)throw invalid_argument("图元种类与参数列表不符");
    ir.render_2D_image(pos,id,src_pos,src_dim,scale,mode);
}

/// <summary>以屏幕坐标 pos 绘制图块内的子矩形并拉伸到 dst_dim（再乘 scale）。</summary>
/// <param name="dst_dim">屏幕绘制尺寸（像素）</param>
/// <param name="mode">pos 参考点：0=中心(默认) 1=左上 2=右上 3=左下 4=右下</param>
void draw(Primitive type,ivec2 pos,size_t id,
    ivec2 src_pos,ivec2 src_dim,ivec2 dst_dim,
    float scale=1.0f,int mode=0){
    if(type!=Primitive::image_2D)throw invalid_argument("图元种类与参数列表不符");
    ir.render_2D_image(pos,id,src_pos,src_dim,dst_dim,scale,mode);
}

/// <summary>
/// Init() 完成后置真；在此之前（如窗口创建阶段触发的 WM_SIZE）Draw 直接跳过，
/// 避免在没有 GL 上下文时绘制。
/// </summary>
inline bool g_draw_ready=false;

void Init(){
    F3r.init();
    tr.init();
    l2r.init();
    l3r.init();
    pr.init();
    rr2r.init();
    r2r.init();
	ir.init();

    glEnable(GL_DEPTH_TEST); //启用深度测试，确保正确的遮挡关系
    glEnable(GL_CULL_FACE);//启用面剔除，提升性能（不渲染背面）
    // 启用混合以正确呈现带透明通道的文字纹理
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
#if defined(__ANDROID__) || defined(__OHOS__)
    // 触发条件：从未初始化过，或本地数据版本与当前程序版本不一致。
    // 用 != 而非 >：降级安装时同样重新同步，此时 asset 内数据与安装包一致，覆盖无害。
    // 不能复用 first_run 承载这个语义：SMS3Dmap.cpp 中仍靠它判断是否首次运行以决定日志输出。
    const bool need_sync=(first_run==0)||(data_version!=GameVersion);
    if(need_sync){
        stage.world.message.set("正在加载区块数据","首次加载初始化中");
        renderFrame(false);
        create_directories(Path("region"));
        auto region=move(listAssets("region"));
        for(auto& i:region){
            string p=fs::path("region")/fs::path(i);
            auto chunk=move(loadAsset(p.c_str()));
            ofstream fout(Path(p),ios::binary);
            if(!fout)throw runtime_error("打开内部储存\""+Path(p).string()+"\"失败");
            fout.write((const char*)chunk.data(),chunk.size());
            fout.close();
        }

        stage.world.message.set("正在加载地图点位数据","首次加载初始化中");
        renderFrame(false);
        // 覆盖前先读出旧点位表：location.txt 在应用内可被用户增删（locations_struct::save），
        // 若直接全量覆盖会吞掉用户自建点位，因此覆盖后需要把差集补回去
        vector<Location> old_locations;
        {
            ifstream fin(ePath("location.txt"));
            if(fin) old_locations=read_locations_from_stream(fin);
        }

        auto Locations=loadAsset("location.txt");
        const string new_text(Locations.begin(),Locations.end());
        {
            // 显式关闭写入流，否则后面以 ios::app 追加时缓冲区可能尚未落盘
            ofstream fout(ePath("location.txt"),ios::binary);
            if(!fout)
                throw runtime_error(
                    "打开应用专属外部存储路径：\""+ePath("location.txt").string()+"\"失败");
            fout.write((const char*)Locations.data(),Locations.size());
            fout.close();
        }

        // 以 asset 版本为准，再把旧文件中不存在于新版本的点位追加回去：
        // 官方新增或修正的点位能生效，用户自建的点位也不会消失。
        // 用 (x,y,z,id,name) 全等判断差集，避免重复追加；点位数量很小，开销可忽略。
        // 注意 read_locations_from_stream 取非 const 引用，不能直接传临时流，必须先落地为具名变量
        istringstream new_in(new_text);
        const vector<Location> new_locations=read_locations_from_stream(new_in);
        const unordered_set<Location> exist(new_locations.begin(),new_locations.end());
        ofstream append(ePath("location.txt"),ios::app);
        if(append)
            for(const auto& loc:old_locations){
                if(exist.count(loc))continue;
                append<<loc.x<<' '<<loc.y<<' '<<loc.z<<' '<<loc.id<<' '<<loc.name<<'\n';
            }

        stage.world.message.close();
        // 全部成功后才落标记：中途 throw 时 data_version 保持旧值，下次启动自动重试
        data_version=GameVersion;
        first_run=1;
        user_data.save();// 立刻落盘，避免同步完成后立即被系统回收导致下次重复同步
    }
    region_init.release(3);
    region_inited=true;
#endif
#if defined(__EMSCRIPTEN__)
    // wasm：资源已由 JS 灌入内存文件系统，没有 assets 拷贝流程，这里直接放行区块计算
    region_init.release(3);
    region_inited=true;
#endif
    locations.init();
    stage.world.message.close();

    g_draw_ready=true;//初始化完成，允许绘制
}


void draw_path_arrow(const ivec3& pos,const ivec3& next,const vec4& color){
    //数据计算
    auto [dx,dy,dz]=next-pos;dx=sign(dx);dy=sign(dy);dz=sign(dz);
    const int scale_level=1+(dx&&dz)+(dy!=0);
    const float height_scale=scale_level==1?1.0:sqrt(scale_level);
    vec3 up(dx,0,dz);
    vec3 normal=-dy*up+vec3(0,1,0);

    //准备顶点
    static vector<vec2>arrow_parts={{0,1},{1,0},{1,-1},{0,0},{-1,-1},{-1,0},{0,1}};
    static auto init=[](){for(vec2& i:arrow_parts)i/=4;return true;}();
    vector<vec2>* polygon,polygon_ram;
    if(scale_level==1)polygon=&arrow_parts;
    else{
        polygon_ram=arrow_parts;for(auto& p:polygon_ram)p.y*=height_scale;
        polygon=&polygon_ram;
    }

    //绘制
    const vec3 center=vec3(pos)+vec3(0.5,0.5,0.5);
    draw(Primitive::polygon_3D,*polygon,color,center,normal,up);
}

void draw_path_endpoint(const ivec3& pos,const vec4& color){
    const vec3 center=vec3(pos)+vec3(0.5,0.5,0.5);
    static const vector<vec2> polygon={
        {-0.25f,-0.25f},
        {-0.25f,0.25f},
        {0.25f,0.25f},
        {0.25f,-0.25f}
    };
    draw(Primitive::polygon_3D,polygon,color,center,vec3(0,1,0),vec3(0,0,1));
}
/*void draw_core(const ivec3& pos,int count=60){
    if(Distance(player.position-vec3(pos))>64)return;
    float r=0.25;
    vector<vec2> Pos={{-r,r},
        {-r,-r},
        {r,-r},
        {r,r}};
    count%=120;
    vec4 color=vec4(0.259,0.522,0.957,0.75-abs(count/60.0-1)*0.5);
    for(Facing facing=Facing(0); facing<Facing::COUNT; facing++){
        vec3 origin,normal,up;
        switch(facing){
        case Facing::Down:
            origin=vec3(pos)+vec3(0.5,0.5-r,0.5);
            normal=vec3(0,-1,0);
            up=vec3(0,0,1);
            break;
        case Facing::Up:
            origin=vec3(pos)+vec3(0.5,0.5+r,0.5);
            normal=vec3(0,1,0);
            up=vec3(0,0,1);
            break;
        case Facing::North:
            origin=vec3(pos)+vec3(0.5,0.5,0.5-r);
            normal=vec3(0,0,-1);
            up=vec3(0,1,0);
            break;
        case Facing::South:
            origin=vec3(pos)+vec3(0.5,0.5,0.5+r);
            normal=vec3(0,0,1);
            up=vec3(0,1,0);
            break;
        case Facing::West:
            origin=vec3(pos)+vec3(0.5-r,0.5,0.5);
            normal=vec3(-1,0,0);
            up=vec3(0,1,0);
            break;
        case Facing::East:
            origin=vec3(pos)+vec3(0.5+r,0.5,0.5);
            normal=vec3(1,0,0);
            up=vec3(0,1,0);
            break;
        }
        draw(Primitive::polygon_3D,Pos,color,origin,normal,up);
    }
}*/
void draw_core(const ivec3& pos,const ivec3* next,int count=60){
    if(Distance(player.position-vec3(pos))>64)return;
    count%=120;
    vec4 color=vec4(0.259,0.522,0.957,0.75-abs(count/60.0-1)*0.5);
    if(!next)draw_path_endpoint(pos,color);
    else draw_path_arrow(pos,*next,color);
}


class ReNavigate{
private:
    sms::mutex mtx;
    chrono::steady_clock::time_point last_plan=chrono::steady_clock::now()-chrono::seconds(1);
    chrono::milliseconds interval=chrono::milliseconds(250);//重算最小间隔，算不出时指数退避

    // 对着既定路线检查玩家进度：
    // 0=在路线上（顺手推进 route_index）
    // 1=略微偏离（路线保持不变）
    // 2=明显偏航（需要重算）
    int check_progress(){
        const ivec3 cur=player.position;//ivec3(vec3) 自动 floor
        lock_guard<sms::shared_mutex> write(stage.world.protect_route);
        auto&route=stage.world.route;
        if(route.empty())return 2;
        size_t&index=stage.world.route_index;
        if(index>=route.size())index=route.size()-1;
        // 在当前节点附近开窗口：往前看 8 格，往后看 4 格
        const size_t forward=8,backward=4;
        const size_t begin=index>backward?index-backward:size_t(0);
        const size_t end=std::min(route.size(),index+forward+1);
        size_t best=index;
        int best_h=INT_MAX,best_v=INT_MAX;
        for(size_t i=begin;i<end;i++){
            const int h=std::max(std::abs(route[i].x-cur.x),std::abs(route[i].z-cur.z));
            const int v=std::abs(route[i].y-cur.y);
            if(h<best_h||(h==best_h&&v<best_v)){best_h=h;best_v=v;best=i;}
        }
        const int route_tolerance=1;//水平偏差在这么多格以内算"就在路线上"，推进进度
        const int replan_deviation=5;//水平偏差达到这么多格才重算路线
        if(best_h<=route_tolerance&&best_v<=1){//就在路线上：推进进度，画面不跳
            index=best;
            return 0;
        }
        if(best_h<replan_deviation&&best_v<=1)return 1;//在路线旁边，继续沿用原路线
        return 2;
    }

    /// <summary>
    /// 一次重算尝试：走原路线上或未到重算间隔时直接返回。
    /// 多线程后台循环与单线程每帧推进共用本函数，判定逻辑完全一致。
    /// </summary>
    void plan_step(){
        if(check_progress()!=2)return;//还走在既定路线上，什么都不用做
        if(chrono::steady_clock::now()-last_plan<interval)return;
        auto route=Navigation::NavigateTo(stage.world.destination);
        last_plan=chrono::steady_clock::now();
        if(route.empty()){//算不出来就保留原路线并放慢重试，避免路线忽然消失
            interval=min(interval*2,chrono::milliseconds(2000));
            return;
        }
        interval=chrono::milliseconds(250);
        {
            lock_guard<sms::shared_mutex> write(stage.world.protect_route);
            stage.world.route=move(route);
            stage.world.route_index=0;
        }
    }

#if SMS_MULTI_THREAD
    void navigate(){
        while(1){
            unique_lock<sms::mutex> lock(mtx);
            cv.wait(lock,[]{return stage.world.navigating; });
            last_plan=chrono::steady_clock::now()-chrono::seconds(1);
            interval=chrono::milliseconds(250);
            while(stage.world.navigating){
                std::this_thread::sleep_for(std::chrono::milliseconds(15));
                if(!stage.world.navigating)break;
                plan_step();
            }
        }
    }
#endif

public:
    sms::condition_variable cv;

    ReNavigate(){
#if SMS_MULTI_THREAD
        thread(&ReNavigate::navigate,this).detach();
#endif
    }
    /// <summary>
    /// 单线程版本：由主线程每帧调用，按最小重算间隔推进一次寻路。
    /// </summary>
    void tick(){
#if !SMS_MULTI_THREAD
        if(!stage.world.navigating)return;
        plan_step();
#endif
    }
}reNavigate;

class Click_UI{
private:
    class UI_struct {
    public:
        virtual void Draw(){}
        virtual bool in(ivec2){ return false; }
        virtual void interact(){}
        virtual bool out(){ return false; }
        virtual bool has_out()const{ return false; }
        virtual ~UI_struct()=default;
    };

    struct Empty{};
    template<class State=Empty>
    class Lambda_UI: public UI_struct {
    protected:
        State state;                                    // ← State 就是普通数据成员

        function<void(State&)>        m_draw;
        function<bool(State&,ivec2)> m_in;
        function<void(State&)>        m_interact;
        function<bool(State&)>        m_out;

    public:
        Lambda_UI(State state,
            function<void(State&)>        draw,
            function<bool(State&,ivec2)> in=[](State&,ivec2){return false;},
            function<void(State&)>        interact={},
            function<bool(State&)>        out={})
            :state(move(state))
            ,m_draw(move(draw)),m_in(move(in))
            ,m_interact(move(interact)),m_out(move(out)){}

        void Draw() override          { m_draw(state); }
        bool in(ivec2 p) override     { return m_in(state,p); }
        void interact() override      { m_interact(state); }
        bool out() override           { return m_out(state); }
        bool has_out() const override { return (bool)m_out; }
    };

    /// <summary>小地图 UI 的持久状态：图像 id 与已注册的像素尺寸。</summary>
    struct Minimap_State{
        size_t image_id=0;       // 0 表示尚未在图像图集中注册
        ivec2 image_dim={0,0};   // 已注册图像的像素尺寸，用于识别尺寸变化
        uint64_t frame=0;        // 渲染帧计数：驱动标记点透明度 0.5~1~0.5 的三角波循环
        float last_dx=0.0f,last_dy=-1.0f;  // 上一帧的屏幕朝向单位向量：俯仰到竖直时水平朝向退化，沿用它保持箭头不抖动
    };

    unordered_map<Page,vector<unique_ptr<UI_struct>>> UI;

    template<class UIType=Lambda_UI<Empty>,class... Args>
    UIType& add_ui(Page page,Args&&... args){
        auto p=make_unique<UIType>(forward<Args>(args)...);
        UIType& ref=*p;
        UI[page].push_back(move(p));
        return ref;
    }

    struct Position{
        union{
            struct{ int x,y; };
            ivec2 center;
        };
        union{
            struct{ int dx,dy; };
            ivec2 dim;
        };
        Position(){}
    };
    /*class Input_view{
    private:
        string* content=nullptr;
    public:
        void set(string* text){content=text;}
        bool on(){
            if(!stage.input.on){content==nullptr;return false;}//当外部关闭stage输入时跟随关闭本输入
            return stage.input.content==content;
        }
        bool on(string* text){return this->on()&&content==text;}
        string read()const{
            if(on()){
                shared_lock<sms::shared_mutex> lock(stage.input.protect);//外部写入可能不在同一线程（如Android端）
                return *content;
            }else return *content;
        }
    };*/
    template<typename selection_T=size_t>
    class basic_setting_UI:public UI_struct{//基础设置UI
    private:
        string name,attach;
        void draw_basic(){
            if(draw_border.first)draw(Primitive::lines_2D,{{-window_width/2+pad*2,y+total_height()/2},{window_width/2-pad*2,y+total_height()/2}});
            if(draw_border.second)draw(Primitive::lines_2D,{{-window_width/2+pad*2,y-total_height()/2},{window_width/2-pad*2,y-total_height()/2}});
            size_t d=draw(Primitive::text_2D,{-window_width/2+pad*2,y},name,height,{0,0,0,1},1,default_font);
            if(!attach.empty())draw(Primitive::text_2D,{-window_width/2+pad*4+d,y},attach,height*0.75,{0.7,0.7,0.7,1},1,default_font);
        }
        virtual void draw_selection()=0;
    protected:
        int y,x;
        pair<bool,bool>draw_border={true,true};
        function<int()>adjust;
        function<void()>when_change;
        selection_T&selection;
        Cubic_Bezier cubic_bezier;//缓动函数
        int start_x;
    public:
        static int total_height(){ return height*1.5+pad*2; }
        basic_setting_UI(string name,string attach,selection_T&default_v,function<int()>adjust,function<void()>when_change,pair<bool,bool>draw_border={true,true}):
            name(move(name)),attach(move(attach)),selection(default_v),adjust(move(adjust)),when_change(move(when_change)),draw_border(draw_border){}
        void Draw()override{
            y=adjust();
            draw_basic();
            draw_selection();
        }
    };

    class choose_setting_UI:public basic_setting_UI<bool>{//开启/关闭型设置UI
    private:
        int dx=height*1.5*2;
        void draw_selection()override{
            dx=height*1.5*2;
            x=window_width/2-pad*2-dx/2;
            int circle_x=x+(selection?1:-1)*height*0.75;
            vec4 color=selection?vec4{0,1,0,1}:vec4{0.2,0.2,0.2,1};
            if(cubic_bezier.easing()){
                double rate=cubic_bezier.get();
                circle_x=linear_map(rate,0,1,start_x,circle_x);
                color=linear_map(rate,0,1,(!selection)?vec4{0,1,0,1}:vec4{0.2,0.2,0.2,1},color);
            }
            draw(Primitive::rounded_rectangle_2D,{x,y},{dx,height*1.5},height*0.75,color,color);//绘制底框
            draw(Primitive::rounded_rectangle_2D,{circle_x,y},{height,height},height/2,{1,1,1,1},{1,1,1,1});//绘制圆球
        }
    public:
        bool in(ivec2 pos)override{ return in_rounded_rectangle(pos,{x,y},dx,total_height(),height*0.75); }
        void interact()override{
            //开始缓动
            start_x=x+(selection?1:-1)*height*0.75;
            cubic_bezier.set();

            selection=!selection;
            when_change();
        }
        using basic_setting_UI::basic_setting_UI;
    };
    class select_setting_UI:public basic_setting_UI<size_t>{//带选项的设置UI
    private:
        vector<string>select_str;
        vector<size_t>dx;
        vector<int>individual_x;
        size_t total_dx=0;
        size_t start_dx;
        void draw_selection()override{
            for(size_t i=0;i<select_str.size();i++)dx[i]=get_2Dtext_width(select_str[i],height*0.75,default_font)+pad*1.5;
            total_dx=0;for(size_t i:dx)total_dx+=i;
            x=window_width/2-pad*2-total_dx/2;
            draw(Primitive::rounded_rectangle_2D,{x,y},{total_dx,height*1.5},pad,{0.5,0.5,0.5,1},{0.5,0.5,0.5,1});//绘制底框
            ivec2 pos={x-total_dx/2,y};
            for(size_t i=0;i<select_str.size();i++){
                individual_x[i]=pos.x+dx[i]/2.0;
                if(i==selection){
                    int box_x=individual_x[i];size_t d=dx[i];
                    if(cubic_bezier.easing()){
                        double rate=cubic_bezier.get();
                        box_x=linear_map(rate,0,1,start_x,box_x);
                        d=linear_map(rate,0,1,start_dx,d);
                    }
                    draw(Primitive::rounded_rectangle_2D,ivec2{box_x,y},{d,height*1.5},pad,{0.8,0.8,0.8,1},{0.8,0.8,0.8,1});//绘制选择框
                }
                if(i!=0&&(i<selection||i>selection+1))draw(Primitive::lines_2D,{{pos.x,y+height*0.375},{pos.x,y-height*0.375}},{0.8,0.8,0.8,1});//绘制分割线
                draw(Primitive::text_2D,{individual_x[i],y},select_str[i],height*0.75,{0,0,0,1},0,default_font);
                pos.x+=dx[i];
            }
        }
    public:
        select_setting_UI(string name,string attach,size_t&default_v,function<int()>adjust,vector<string>s,function<void()>when_change,pair<bool,bool>draw_border={true,true}):
            basic_setting_UI(move(name),move(attach),default_v,adjust,when_change,draw_border),select_str(move(s))
        {
            dx.resize(select_str.size());individual_x.resize(select_str.size());
        }
        bool in(ivec2 Pos)override{ return in_rounded_rectangle(Pos,{x,y},total_dx,total_height(),pad); }
        void interact()override{
            for(size_t i=0;i<select_str.size();i++)
                if(contains<int>(pos.x,individual_x[i]-dx[i]/2,individual_x[i]+dx[i]/2)){
                    start_x=individual_x[selection];start_dx=dx[selection];selection=i;
                    cubic_bezier.set();
                    when_change();
                    return;
                }
        }
    };
protected:
    inline static ivec2 pos={0,0};
public:
    inline static int pad=10;
    inline static int height=30;

    void Draw(){
        pad=window_height/100;
#if defined(_WIN32)&&!defined(mobile_debug)
        pad=max(pad,6);
#elif defined(__ANDROID__)||defined(mobile_debug)||defined(__OHOS__)||defined(__EMSCRIPTEN__)
        pad*=160.0/96;// 移动端（含微信小游戏）按 160dpi 基准放大 UI 间距
#endif
        height=pad*3;
        for(auto& i:UI[stage.page])i->Draw();
    }

    bool interact(ivec2 pos=player.ms[0].this_pos){//返回是否产生有效交互
        this->pos=pos;
        auto& Ui=UI[stage.page];
        for(int i=Ui.size()-1;i>=0;--i)
            if(Ui[i]->in(pos)){
                Ui[i]->interact();
                return true;
            }
            else if(Ui[i]->has_out()&&Ui[i]->out())return true;
        return false;
    }

    Click_UI(){

        add_ui<Lambda_UI<Minimap_State>>(Page::world,Minimap_State{},[&](Minimap_State& data){
            if(!stage.settings.minimap)return;

            const ivec2 src_dim=chunks.minimap_size();
            // 首次注册：整张图层作为一张图上传；尺寸不变时仅在有更新时覆写（零重建）
            if(data.image_id==0||data.image_dim!=src_dim){
                auto snapshot=chunks.snapshot_minimap();
                data.image_id=set_image(reinterpret_cast<uint8_t*>(snapshot.data()),src_dim,data.image_id);
                data.image_dim=src_dim;
                chunks.minimap_updated.store(false,memory_order_relaxed);
            }
            else if(chunks.minimap_updated.exchange(false)){
                auto snapshot=chunks.snapshot_minimap();
                set_image(reinterpret_cast<uint8_t*>(snapshot.data()),src_dim,data.image_id);
            }

            // 屏幕宽度取 window_width/4，高度由原图长宽比决定，整图等比缩放并以左上角为参考点绘制
            const float scale=float(window_width/4)/float(src_dim.x);
            draw(Primitive::image_2D,ivec2{-window_width/2+pad,window_height/2-pad},data.image_id,scale,1);

            // ===== 玩家位置标记与导航终点连线 =====
            // 世界坐标 -> 小地图屏幕坐标：列随 x 递增、行随 z 递增，而屏幕 y 向上为正，故 y 轴取负方向
            const ivec2 x_range=chunks.minimap_x_range(),z_range=chunks.minimap_z_range();
            const float left=float(-window_width/2+pad),top=float(window_height/2-pad);
            const float max_px=float(src_dim.x-1),max_py=float(src_dim.y-1);
            auto to_screen=[&](float wx,float wz)->ivec2{
                // 钳制到图层范围内，避免玩家或终点越界时把标记画到小地图矩形之外
                float px=float(linear_map(wx,double(x_range.x),double(x_range.y),0.0,double(max_px)));
                float py=float(linear_map(wz,double(z_range.x),double(z_range.y),0.0,double(max_py)));
                px=px<0.0f?0.0f:(px>max_px?max_px:px);
                py=py<0.0f?0.0f:(py>max_py?max_py:py);
                return ivec2{int(left+px*scale),int(top-py*scale)};
            };

            // 导航中：先用红线连接玩家与终点；必须画在圆点之前，否则会遮住玩家标记
            if(stage.world.navigating){
                bool has_goal=false;
                ivec3 goal{};
                {
                    shared_lock<sms::shared_mutex> read(stage.world.protect_route);//路线可能被“取消导航”线程清空
                    if(!stage.world.route.empty()){ goal=stage.world.route.back(); has_goal=true; }
                }
                if(has_goal)
                    draw(Primitive::lines_2D,
                        {to_screen(player.position.x,player.position.z),to_screen(goal.x+0.5f,goal.z+0.5f)},
                        vec4{1.0f,0.0f,0.0f,1.0f});
            }

            // 调试用：玩家标记圆半径的放大倍率。临时改大（如 4.0f）即可放大查看圆与箭头的几何关系
            constexpr float minimap_mark_scale=1.0f;
            const int mark_r=max<int>(pad/2.0f*minimap_mark_scale,1);  // 圆半径 r，同时决定箭头尺度

            // 玩家标记：直径 2r 的实心蓝点（圆角半径取 r 即为圆），透明度 0.5~1~0.5，120 帧一个完整周期
            const float t=float(data.frame%120)/120.0f;
            const float mark_alpha=0.5f+0.5f*(t<0.5f?t*2.0f:2.0f-t*2.0f);
            data.frame++;
            draw(Primitive::rounded_rectangle_2D,to_screen(player.position.x,player.position.z),
                ivec2{mark_r*2,mark_r*2},mark_r,vec4{0.0f,0.45f,1.0f,mark_alpha},vec4{0,0,0,0},0);

            // 朝向箭头：底边为距圆心 0.9r 的一条弦，尖端长度随俯仰角在 2.5r(平视)~r(竖直) 之间线性插值
            // 世界 z 正向在屏幕上是向下，所以屏幕方向的 y 分量取 -direction.z
            float dir_x=player.direction.x,dir_y=-player.direction.z;
            const float dir_len=sqrt(dir_x*dir_x+dir_y*dir_y);
            if(dir_len>1e-4f){
                // 归一化后写回自身：底边只应随偏航角旋转，偏移量由 0.9r 与半弦长决定，不能带入 cos(pitch)
                dir_x/=dir_len;
                dir_y/=dir_len;
                data.last_dx=dir_x;
                data.last_dy=dir_y;
            }else{
                dir_x=data.last_dx;dir_y=data.last_dy;   // 已是单位向量
            }
            const float tri_r=float(mark_r);                          // 与圆点半径严格一致，避免 pad 为奇数时弦端点偏离圆
            const float pitch_y=player.direction.y>1.0f?1.0f:(player.direction.y<-1.0f?-1.0f:player.direction.y);// 防止浮点误差使 |y|>1 时 asin 返回 NaN
            const float pitch_abs=fabs(asin(pitch_y));                 // 0=平视，π/2=竖直俯视或仰视
            const float tip_len=float(linear_map(double(pitch_abs),0.0,1.5707963267948966,
                double(tri_r*2.5f),double(tri_r)));                    // 尖端到圆心的距离
            const float half_chord=tri_r*sqrt(0.19f);                  // 弦半长 = r*sqrt(1-0.9^2)
            const ivec2 mark_center=to_screen(player.position.x,player.position.z);
            // 底边两端点：中点沿朝向偏移 0.9r，再沿法向各偏移半弦长，使端点正好落在圆上
            const float base_x=mark_center.x+dir_x*(tri_r*0.9f);
            const float base_y=mark_center.y+dir_y*(tri_r*0.9f);
            const ivec2 waist_l{int(base_x-dir_y*half_chord),int(base_y+dir_x*half_chord)};
            const ivec2 waist_r{int(base_x+dir_y*half_chord),int(base_y-dir_x*half_chord)};
            const ivec2 tip{int(mark_center.x+dir_x*tip_len),int(mark_center.y+dir_y*tip_len)};
            // 三点折线只连出两条腰，不封闭底边：避免与半透明圆点叠加后显得浑浊
            draw(Primitive::lines_2D,{waist_l,tip,waist_r},vec4{0.0f,0.45f,1.0f,-1.0f});
        });

        add_ui(Page::world,Empty{},[&](auto&){
            // 小地图开启时，顶部 UI 整体下移「小地图屏幕高度 + pad」
            const ivec2 mm=chunks.minimap_size();
            const int minimap_shift=stage.settings.minimap
                ?int(mm.y*(float(window_width/4)/float(mm.x)))+pad:0;

            // 保留未下移的原值：屏幕中间的高亮信息不受小地图影响
            const int center_first_y =window_height/2-pad*2-height/2;
            const int center_second_y=window_height/2-pad*5-height*1.5;

            //帧率显示（仅左侧需要下移以避开小地图）
            int first_y =center_first_y -minimap_shift;
            string FPS_data="FPS："+i_s(FPS.get());
            int FPS_width=get_2Dtext_width(FPS_data,height);
            draw(Primitive::rounded_rectangle_2D,{-window_width/2+pad*2+FPS_width/2,first_y},{FPS_width+pad*2,height+pad*2},pad,{1,1,1,0.5},{0,0,0,1},2);
            draw(Primitive::text_2D,{-window_width/2+pad*2,first_y},FPS_data,height,vec4{0.0,0.0,0.0,1.0},1); //显示FPS

            //坐标显示
            int second_y=center_second_y-minimap_shift;
            string pos_data="坐标："+i_s(floor(player.x))+","+i_s(floor(player.y))+","+i_s(floor(player.z));
            int pos_width=get_2Dtext_width(pos_data,height);
            draw(Primitive::rounded_rectangle_2D,ivec2{-window_width/2+pad*2+pos_width/2,second_y},{pos_width+pad*2,height+pad*2},pad,{1,1,1,0.5},{0,0,0,1},2);
            draw(Primitive::text_2D,{-window_width/2+pad*2,second_y},
                pos_data,height,vec4{0.0,0.0,0.0,1.0},1); //显示坐标

            if(region_inited){//高亮信息显示
                string information;
                if(stage.world.navigating){
 				   size_t remain=0;
				    {
  				      shared_lock<sms::shared_mutex> read(stage.world.protect_route);
				        remain=stage.world.route.size()>stage.world.route_index?stage.world.route.size()-stage.world.route_index:0;
  				  }
				    information="剩余距离："+i_s(remain)+"m";
				}
                else{
                    auto block=point_block(player.position+vec3{0,sight_height,0},player.direction);
                    if(block)information=to_str(chunks(block->x,block->y,block->z).type);
                }
                if(!information.empty()){
                    int width=get_2Dtext_width(information,height);
                    draw(Primitive::rounded_rectangle_2D,{0,stage.input.on?center_first_y:center_second_y},{width+pad*2,height+pad*2},pad,{1,1,1,0.5},stage.world.navigating?vec4{0.6,0.6,1,1}/*钴蓝色*/:vec4{0,0,0,1},2);
                    draw(Primitive::text_2D,ivec2{0,stage.input.on?center_first_y:center_second_y},information,height);
                }
            }

            if(player.mode==gamemode::creative){//绘制准心
                int r=pad*2;
                draw(Primitive::lines_2D,{pair{-r,0},pair{r,0}},{1,1,1,-1});
                draw(Primitive::lines_2D,{pair{0,-r},pair{0,r}},{1,1,1,-1});
            }
        });

        add_ui<Lambda_UI<Position>>(Page::world,Position{},[&](Position& data){//聊天框按钮
            if(!stage.input.on){
                ivec2& center=data.center={0,window_height/2-(pad*2+height/2)};
                data.dim={height+pad*2,height+pad*2};
                draw(Primitive::rounded_rectangle_2D,center,data.dim,pad,{1,1,1,0.5},{0,0,0,1},2);
                ivec2 dim={data.dim.x-pad,data.dim.y-pad*2};
                draw(Primitive::rounded_rectangle_2D,center+ivec2{0,pad*0.5},dim,pad/2,{0,0,0,0},{0,0,0,1},1);
                int d=pad*0.75;
                draw(Primitive::rectangle_2D,center+ivec2{0,pad*0.5},{d,d},{0,0,0,0.5},{0,0,0,0.5},0);
                draw(Primitive::rectangle_2D,center+ivec2{-(dim.x-d*3)/4-d,pad*0.5},{d,d},{0,0,0,0.5},{0,0,0,0.5},0);
                draw(Primitive::rectangle_2D,center+ivec2{(dim.x-d*3)/4+d,pad*0.5},{d,d},{0,0,0,0.5},{0,0,0,0.5},0);
                draw(Primitive::lines_2D,{ivec2{center-ivec2{dim.x/2-pad/2,dim.y/2-pad/2}},
                    {center-ivec2{pad/4,dim.y/2-pad/2}},
                    {center-ivec2{dim.x/2,pad*2-pad/4}},{center-ivec2{dim.x/2-pad/2,dim.y/2-pad/2}}},{0,0,0,0.75});
            }
        },[&](Position& data,ivec2 pos){
            return in_rounded_rectangle(pos,data.center,data.dim.x,data.dim.y,pad);
        },[&](Position&){
            start_text_input(stage.world.chat_text.get());
        });

        add_ui<Lambda_UI<Position>>(Page::world,Position{},[&](Position& data){//搜索框绘制
            data.center={window_width/2*0.75,window_height/2-pad*2-height/2};
            data.dim={window_width/4-pad*2,height+pad*2};
            draw(Primitive::rounded_rectangle_2D,data.center,data.dim,pad,{1,1,1,0.5},{0,0,0,1},2);
            draw(Primitive::text_2D,{window_width/4+pad*2,window_height/2-pad*2-height/2},"搜索",height*0.75,vec4(0,0,0,1),1);
        },[&](Position& data,ivec2 pos){
            return in_rounded_rectangle(pos,data.center,data.dim.x,data.dim.y,pad);
        },[&](Position&){//搜索框交互
            if(stage.search.first_to_search){
                stage.world.message.set("正在初始化，请勿点击");
                renderFrame();
            }
            stage.page=Page::search;
        });

        add_ui<Lambda_UI<Position>>(Page::world,Position{},[&](Position& data){//取消导航键绘制
            if(stage.world.navigating){
                int cancel_width=get_2Dtext_width("取消导航",height);
                data.center={window_width/2-pad*2-cancel_width/2,window_height/2-pad*5-height*1.5};
                data.dim={cancel_width+pad*2,height+pad*2};
                draw(Primitive::rounded_rectangle_2D,data.center,data.dim,pad,{1,1,1,0.5},{0,0,0,1},2);
                draw(Primitive::text_2D,data.center,"取消导航",height*0.75,{1,0,0,0.5});
            }
        },[&](Position& data,ivec2 pos){
            return stage.world.navigating?in_rounded_rectangle(pos,data.center,data.dim.x,
                data.dim.y,pad):false;
        },[&](Position&){
            {
                lock_guard<sms::shared_mutex> write(stage.world.protect_route);
                stage.world.navigating=0;
                stage.world.route.clear();
            }
            stage.world.message.set("已取消导航","提示",{Config::confirm});
        });

        add_ui(Page::world,Empty{},[&](auto&){//绘制效果显示
            ivec2 pos={window_width/2-pad,window_height/2-pad*7-height*2.5};
            for(Effect effect=Effect(0);effect<Effect::COUNT;effect++)
                if(player[effect])
                    pos.x-=pad+draw(Primitive::text_2D,pos,to_str(effect)+i_s(player[effect]),height*0.75,{0,0,0,1},2);
        });

        add_ui<Lambda_UI<Position>>(Page::world,Position{},[&](Position& data){//绘制“上一层楼”键
            static ivec2& center=data.center,& dim=data.dim;
            int upstairs_width=get_2Dtext_width("上一层楼",height);
            center={window_width/2-pad*2-upstairs_width/2,window_height/2-pad*9-height*3.5};
            dim={upstairs_width+pad*2,height+pad*2};
            draw(Primitive::rounded_rectangle_2D,center,dim,pad,{1,1,1,0.5},{0,0,0,1},2);
            draw(Primitive::text_2D,center,"上一层楼",height);
        },[&](Position& data,ivec2 pos){
            static ivec2& center=data.center,& dim=data.dim;
            return contains(pos,center-dim/2,center+dim/2);
        },[&](Position&){
            vec3 pos=player.position; pos.y=floor(pos.y);
            while(pos.y<128-Ydelta&&!contact(pos))pos.y++;
            if(pos.y>=128-Ydelta){
                stage.world.message.set("没有更上的楼层","错误",{Config::confirm,Config::consistent});
                stage.world.message.set_consistent_time(3);
                return;
            }
            while(pos.y<128-Ydelta&&contact(pos))pos.y++;
            player.position=pos;
            stage.world.message.set("已上一层楼","提示",{Config::consistent});
            stage.world.message.set_consistent_time(0.4);
        });

        add_ui<Lambda_UI<Position>>(Page::world,Position{},[&](Position& data){//绘制“下一层楼”键
            static ivec2& center=data.center,& dim=data.dim;
            int upstairs_width=get_2Dtext_width("下一层楼",height);
            center={window_width/2-pad*2-upstairs_width/2,window_height/2-pad*12-height*4.5};
            dim={upstairs_width+pad*2,height+pad*2};
            draw(Primitive::rounded_rectangle_2D,center,dim,pad,{1,1,1,0.5},{0,0,0,1},2);
            draw(Primitive::text_2D,center,"下一层楼",height);
        },[&](Position& data,ivec2 pos){
            static ivec2& center=data.center,& dim=data.dim;
            return contains(pos,center-dim/2,center+dim/2);
        },[&](Position&){
            vec3 pos=player.position; pos.y=floor(pos.y);bool y=false;
            while(pos.y>=-Ydelta&&!contact(pos))pos.y--;
            if(pos.y+1>-Ydelta){ y=true;player.position=pos+vec3(0,1,0); }//回到地面
            while(pos.y>=-Ydelta&&contact(pos))pos.y--;
            while(pos.y>=-Ydelta&&!contact(pos))pos.y--;
            pos.y++;
            if(pos.y>-Ydelta){
                player.position=pos;
                stage.world.message.set("已下一层楼","提示",{Config::consistent});
                stage.world.message.set_consistent_time(0.4);
            }
            else{
                stage.world.message.set("没有更下的楼层"+(y?string("，已回到当前楼层的地面"):""),y?"提示":"错误",{Config::confirm,Config::consistent});
                stage.world.message.set_consistent_time(3);
            }
        });

        struct TBox:Position{ int max_height; };
        add_ui<Lambda_UI<TBox>>(Page::world,TBox{},[&](TBox& data){//输入框绘制
            if(stage.world.chat_text.on()){
                int pad=this->pad*0.6,height=this->height*3/2;
                ivec2 Min={-window_width/2,-window_height/2+stage.keyboardHeight};
                data.max_height=-window_height/2+pad*2+height+stage.keyboardHeight;
                ivec2 Max={window_width/2,data.max_height};
                draw(Primitive::polygon_2D,
                    {ivec2{Min.x,Max.y},{Min.x,Min.y},{Max.x,Min.y},{Max.x,Max.y}},{0,0,0,0.6});
                data.y=-window_height/2+pad+height/2+stage.keyboardHeight;
                draw(Primitive::text_2D,{-window_width/2+pad,data.y},stage.input.read(),height,{1,1,1,1},1,UTF_8,stage.input.cursor);
                data.dy=height;
                data.dx=draw(Primitive::text_2D,{window_width/2-pad-stage.world.navigation_bar_right,data.y},"确认",height,{1,1,1,1},2);
                data.x=window_width/2-pad-data.dx/2-stage.world.navigation_bar_right;
            }
        },[&](TBox& data,ivec2 pos){
            return stage.world.chat_text.on()&&pos.y<=data.max_height;
        },[&](TBox& data){
            if(contains(pos,data.center-data.dim/2,data.center+data.dim/2)){//按下确认键
                end_text_input(false);
                bool cmd=true;
                try{ cmd=command_compliter(stage.world.chat_text.read()); }
                catch(const exception& e){ stage.world.message.set(e.what(),"指令错误",{Config::confirm,Config::error}); }
                if(!cmd)stage.world.message.set("目前不支持聊天，只支持部分指令，同MC，但省略target参数。可输入/help获取帮助","提示",{Config::confirm});
                stage.world.chat_text.write("");
            }
            else{
                start_text_input();//重新唤起输入法
            }
        },[&](TBox&){
            if(stage.world.chat_text.on()){
                end_text_input(false);
                return true;
            }
            else return false;
        });





        //搜索页面
        struct Ldata {
            int max_height,indual_height,slength;
            int guide_rx,guide_dx;
            int tp_rx,tp_dx;
            int change_rx,change_dx;
            Input change_text;
            int change_state=0;//0值表示不在输入状态，{1,2,3,4,5}分别表示编辑点位{编号,名称,x,y,z}。
            size_t change_id;
            int id_dx,name_dx,delete_dx;
            ivec3 pos_x,pos_d;
            bool wait_for_delete=false;
            size_t wait_for_delete_k;
        };
        auto search_text=make_shared<Input>();
        add_ui<Lambda_UI<Ldata>>(Page::search,Ldata{},[&,search_text](Ldata& data){//点位绘制
            int& max_height=data.max_height=window_height/2-pad*4-height;
            int& indual_height=data.indual_height=pad*3+height*2;
            int& slength=data.slength=window_height/2;
            ivec3& pos_x=data.pos_x,& pos_d=data.pos_d;
            static Input& change_text=data.change_text;

            if(data.wait_for_delete){
                auto choice=stage.search.message.get_choice();
                if(choice!=nullopt){
                    if(*choice){
                        if(data.change_state)end_text_input(false);
                        size_t k=data.wait_for_delete_k;
                        string id=convert_encoding(locations[k].id,UTF_8);
                        string name=convert_encoding(locations[k].name,UTF_8);
                        locations.erase(k);locations.save();
                        stage.search.message.set("已删除点位："+id+","+name,"提示",{Config::confirm,Config::error,Config::consistent});
                        stage.search.message.set_consistent_time(1);
                    }
                    data.wait_for_delete=false;
                }
            }
            //根据输入内容更新搜索结果
            static string last_content;
            string input_content=search_text->read();
            if(input_content!=last_content){
                locations.search(convert_encoding<u32string>(input_content,UTF_8,UTF_32));
                last_content=input_content;
                stage.search.roll_y=0;
            }
            if(locations.size()){
                if(!change_text.on())data.change_state=0;
                for(int i=floor(float(stage.search.roll_y)/indual_height); i<=min<int>(locations.size()-1,ceil((window_height-pad*4-height+stage.search.roll_y)/indual_height));i++){
                    int this_max_height=max_height+stage.search.roll_y-i*indual_height;
                    draw(Primitive::lines_2D,{ivec2{-window_width/2,this_max_height-indual_height},{window_width/2,this_max_height-indual_height}},
                        data.change_state&&(data.change_id==i||data.change_id==i+1)?vec4{1,1,0,1}:vec4{0,0,0,1});//绘制点位之间的分割线
                    if(i<0){//此时i==-1，表示“添加点位”框
                        draw(Primitive::rectangle_2D,{0,this_max_height-indual_height/2},{indual_height*0.75,indual_height*0.15},{0.7,0.7,0.7,1},{0.7,0.7,0.7,1});
                        draw(Primitive::rectangle_2D,{0,this_max_height-indual_height/2},{indual_height*0.15,indual_height*0.75},{0.7,0.7,0.7,1},{0.7,0.7,0.7,1});
                        continue;
                    }

                    int line1_y=this_max_height-pad-height/2,line2_y=line1_y-pad-height;

                    bool changing=data.change_state==1&&data.change_id==i;
                    int id_dx=draw(Primitive::text_2D,{-window_width/2+pad*2,line1_y},changing?change_text.read():locations[i].id,height,{0,0,0,1},1,UTF_8,changing?stage.input.cursor.load():-1);
                    if(changing)draw(Primitive::rounded_rectangle_2D,{-window_width/2+pad*2+id_dx/2,line1_y},{id_dx+pad,height+pad},pad/2,{0,0,0,0},{1,1,0,1},1);

                    changing=data.change_state==2&&data.change_id==i;
                    int name_dx=draw(Primitive::text_2D,{0,line1_y},changing?change_text.read():locations[i].name,height,{0,0,0,1},0,UTF_8,changing?stage.input.cursor.load():-1);
                    if(changing)draw(Primitive::rounded_rectangle_2D,{0,line1_y},{name_dx+pad,height+pad},pad/2,{0,0,0,0},{1,1,0,1},1);

                    changing=data.change_state&&data.change_id==i;
                    if(changing){//绘制坐标
                        data.id_dx=max<int>(id_dx,height*1.5);data.name_dx=max<int>(name_dx,height*1.5);
                        int this_rx=window_width/2-pad*2;
                        size_t axis=data.change_state-3;
                        for(int j=2;j>=0;j--){
                            pos_d[j]=draw(Primitive::text_2D,{this_rx,line1_y},
                                j==axis?change_text.read():i_s(locations[i].pos[j]),height,{0,0,0,1},2,UTF_8,j==axis?stage.input.cursor.load():-1);
                            pos_x[j]=this_rx-pos_d[j]/2;
                            if(j==axis)draw(Primitive::rounded_rectangle_2D,{pos_x[j],line1_y},{pos_d[j]+pad,height+pad},pad/2,{0,0,0,0},{1,1,0,1},1);
                            this_rx-=pos_d[j]+pad*1.5;
                        }
                    }
                    else{//绘制距离
                        float loc_distance=Distance(player.position-vec3(locations[i].pos));
                        draw(Primitive::text_2D,ivec2{window_width/2-pad*2,line1_y},f_s(loc_distance,1)+"m",height,{0,0,0,1},2);
                    }

                    data.guide_rx=window_width/2-pad*2;
                    data.guide_dx=draw(Primitive::text_2D,{data.guide_rx,line2_y},"导航",height,{0,0,0,1},2);

                    data.tp_rx=data.guide_rx-pad*2-data.guide_dx;
                    data.tp_dx=draw(Primitive::text_2D,{data.tp_rx,line2_y},"传送",height,{0,0,0,1},2);

                    data.change_rx=data.tp_rx-pad*2-data.tp_dx;
                    data.change_dx=draw(Primitive::text_2D,{data.change_rx,line2_y},changing?"确认":"修改",height,{0,0,0,1},2);

                    if(changing)data.delete_dx=draw(Primitive::text_2D,{-window_width/2+pad*2,line2_y},"删除",height,{1,0,0,1},1);
                }
            }
            //清空分割线以上区域
            draw(Primitive::polygon_2D,{ivec2{-window_width/2,window_height/2+1},
                {-window_width/2,window_height/2-pad*4-height},
                {window_width/2,window_height/2-pad*4-height},
                {window_width/2,window_height/2+1}},{1,1,1,1});
            //绘制分割线
            draw(Primitive::lines_2D,{ivec2{-window_width/2,window_height/2-pad*4-height},
                {window_width/2,window_height/2-pad*4-height}});

        },[&,search_text](Ldata& data,ivec2 pos){
            return search_text->on()?false:pos.y<data.max_height;
        },[&,search_text](Ldata& data){//点击点位
            static Input& change_text=data.change_text;
            if(data.wait_for_delete)return;
            int k=floor(float(data.max_height+stage.search.roll_y-pos.y)/data.indual_height);
            static int last_k=k;
            auto apply=[&](size_t exclude=0){//应用编辑结果
                if(data.change_state==exclude)return;
                string text=change_text.read();
                switch(data.change_state){
                    case 1:locations[last_k].id=text.empty()?convert_encoding<string,string>("无编号",default_font,UTF_8):text;break;
                    case 2:locations[last_k].name=text.empty()?convert_encoding<string,string>("无名称",default_font,UTF_8):text;break;
                    case 3:case 4:case 5:{
                        size_t axis=data.change_state-3;
                        try{locations[last_k].pos[axis]=format_digit(axis,text);}
					    catch(exception& e){
						    stage.search.message.set(e.what(),"错误",{Config::confirm,Config::error});
					    }
                        break;
                    }
                }
                locations.save();
            };
            if(k!=last_k){
                if(data.change_state&&contains<int>(last_k,0,locations.size()-1)){
                    end_text_input(false);
                    apply();
                }
            }
            if(k<0){//此时k==-1，表示“添加点位”框
                locations.add_to_head(Location{"无编号","新建点位"});
                stage.search.roll_y+=data.indual_height;//营造视觉上新插入的点位替换原来的“添加点位”框的效果
                change_text.write(locations[0].id);//此时locations[0].id应为空，这里为了明确意思不写""
                start_text_input(change_text.get());
                data.change_state=1;
                data.change_id=0;
                last_k=0;return;
            }
            if(k>locations.size()-1)return;
            int line1_y=data.max_height+stage.search.roll_y-k*data.indual_height-pad-height/2;
            int line2_y=line1_y-pad-height;
            if(contains(pos.y,line2_y-height/2,line2_y+height/2)){
                if(contains(pos.x,data.guide_rx-data.guide_dx,data.guide_rx)){//导航
                    stage.world.destination=locations[k].pos;
                    stage.search.message.set("正在计算路径......");
                    renderFrame();
                    stage.world.navigating=true;
                    lock_guard<sms::shared_mutex> write(stage.world.protect_route);
                    stage.world.route=Navigation::NavigateTo(stage.world.destination);
                    stage.world.route_index=0;
                    stage.search.message.close();
                    if(stage.world.route.size()){
                        search_text->write("");
                        stage.page=Page::world;

                        reNavigate.cv.notify_one();
                    }
                    else{
                        stage.world.navigating=false;
                        stage.search.message.set("没有找到合适的路径","提示",{Config::confirm});
                    }
                }
                else if(contains(pos.x,data.tp_rx-data.tp_dx,data.tp_rx)){//传送
                    player.position=vec3(locations[k].pos)+vec3(0.5,0,0.5);
                    stage.page=Page::world;
                    string id=convert_encoding(locations[k].id,UTF_8);
                    string name=convert_encoding(locations[k].name,UTF_8);
                    stage.world.message.set("已传送到："+id+","+name,"提示",{Config::confirm});
                }
                else if(contains(pos.x,data.change_rx-data.change_dx,data.change_rx)){
                    if(data.change_state){//结束编辑
                        end_text_input(false);
                        apply();
                        data.change_state=0;
                    }
                    else{//开启编辑
                        change_text.write(locations[k].id);
                        start_text_input(change_text.get());
                        data.change_state=1;
                        data.change_id=k;
                    }
                }
                else if(data.change_state&&contains(pos.x,-window_width/2+pad*2,-window_width/2+pad*2+data.delete_dx)){//删除点位
                    string id=convert_encoding(locations[k].id,UTF_8);
                    string name=convert_encoding(locations[k].name,UTF_8);
                    stage.search.message.set("是否确认要删除点位："+id+","+name+"？\n该操作不可撤销","警告",{Config::ask,Config::error});
                    data.wait_for_delete=true;data.wait_for_delete_k=k;
                }
            }
            else if(data.change_state){//编辑状态下切换编辑内容
                if(contains(pos.y,line1_y-height/2,line1_y+height/2)){
                    if(contains(pos.x,-window_width/2+pad*2,-window_width/2+pad*2+data.id_dx)){//编辑点位编号
                        apply(1);
                        set_text_input(locations[k].id,UTF_8);start_text_input();
                        data.change_state=1;
                    }
                    else if(contains(pos.x,-data.name_dx/2,data.name_dx/2)){//编辑点位名称
                        apply(2);
                        set_text_input(locations[k].name,UTF_8);start_text_input();
                        data.change_state=2;
                    }
                    else for(size_t i=0;i<3;i++){//编辑点位坐标
                        if(contains(pos.x,data.pos_x[i]-data.pos_d[i]/2,data.pos_x[i]+data.pos_d[i]/2)){
                            apply(i+3);
                            set_text_input(i_s(locations[k].pos[i]),UTF_8);start_text_input();
                            data.change_state=i+3;
                            break;
                        }
                    }
                }
            }
            last_k=k;
        });

        struct Rdata {
            ivec2 left;
            int width;
        };
        auto rdata=make_shared<Rdata>();//return_data
        add_ui<Lambda_UI<Empty>>(Page::search,Empty{},[&,rdata](Empty&){//绘制"返回"键
            rdata->left={-window_width/2+pad*2,window_height/2-pad*2-height/2};
            rdata->width=draw(Primitive::text_2D,rdata->left,"返回",height,{0,0,0,1},1);
        },[&,rdata](Empty&,ivec2 pos){
            return contains(pos,rdata->left-ivec2{0,height/2},rdata->left+ivec2(rdata->width,height/2));
        },[&](Empty&){
            stage.page=Page::world;
        });

        add_ui<Lambda_UI<Position>>(Page::search,Position{},[&,rdata,search_text](Position& data){//绘制搜索框
            data.center={(rdata->width+pad*2)/2,(window_height-(pad*4+height))/2};
            data.dim={window_width-rdata->width-6*pad,height+pad*2};
            draw(Primitive::rounded_rectangle_2D,data.center,data.dim,pad,{1,1,1,0.5},search_text->on()?vec4{1,1,0,1}:vec4{0,0,0,1},2);
            try{//绘制输入的文本
                draw(Primitive::text_2D,{-window_width/2+pad*5+rdata->width,data.center.y},
                    search_text->read(),height,{0,0,0,1},1,UTF_8,search_text->on()?stage.input.cursor.load():-1);
            }
            catch(exception& e){
                clear_text_input();
                throw;
            }
        },[&](Position& ssBox,ivec2 pos){
            return in_rounded_rectangle(pos,ssBox.center,ssBox.dim.x,ssBox.dim.y,pad);
        },[&,search_text](Position&){
            start_text_input(search_text->get());
        },[&,search_text](Position&){
            if(search_text->on()){
                end_text_input(false);
                return true;
            }
            else return false;
        });

        struct Sdata{//settings_data
            size_t R;
            ivec2 pos;
        };
        add_ui<Lambda_UI<Sdata>>(Page::search,Sdata{},[&](Sdata& data){
            static size_t& R=data.R;
            static ivec2& pos=data.pos;
            R=pad*4;size_t a=pad*2/*边心距*/,r=pad;
            pos={-window_width/2+pad*2+R,-window_height/2+pad*2+R};
            draw(Primitive::rounded_rectangle_2D,pos,{R*2,R*2},R,{1,1,1,0.9},{0,0,0,0.9},2);
            static float bs3=1/sqrt(3.0);//backward for sqrt 3
            static vector<vec2>Vertex={{-1,bs3},{-1,-bs3},{0,-2*bs3},{1,-bs3},{1,bs3},{0,2*bs3}};
            vector<ivec2>vertex(6);for(size_t i=0;i<6;i++)vertex[i]=pos+ivec2(Vertex[i]*a);
            draw(Primitive::polygon_2D,vertex,{0.5,0.5,0.5,1});
            draw(Primitive::rounded_rectangle_2D,pos,{r*2,r*2},r,{1,1,1,1},{1,1,1,1});
        },[&](Sdata& data,ivec2 pos){
            static size_t& R=data.R;
            return in_rounded_rectangle(pos,data.pos,R*2,R*2,R);
        },[](Sdata&){
            stage.page=Page::settings;
        });









        //设置页面

        add_ui<Lambda_UI<Rdata>>(Page::settings,Rdata{},[&](Rdata& dara){//绘制"返回"键
            dara.left={-window_width/2+pad*2,window_height/2-pad-height/2+stage.settings.roll_y};
            dara.width=draw(Primitive::text_2D,dara.left,"返回",height,{0,0,0,1},1);
        },[&](Rdata& data,ivec2 pos){
            return contains(pos,data.left-ivec2{0,height/2},data.left+ivec2(data.width,height/2));
        },[&](Rdata&){
            stage.page=Page::search;
            stage.settings.message.close();
        });

        struct pos_with_select:Position{ int selecting=0; };
        add_ui<Lambda_UI<pos_with_select>>(Page::settings,pos_with_select{},[&](pos_with_select& data){//绘制分享点位键
            static ivec2& center=data.center,& dim=data.dim;
            static int& selecting=data.selecting;
            center={-window_width/4,window_height/2-pad*3-height*1.5+stage.settings.roll_y};
            int width=get_2Dtext_width("分享点位",height);
            dim={width+pad*2,height+pad*2};
            draw(Primitive::rounded_rectangle_2D,center,dim,pad,{1,1,1,1},{0,0,0,1},2);
            draw(Primitive::text_2D,center,"分享点位",height,{0,0,0,1});
            if(selecting){
                auto selection=stage.settings.selection.get();
                if(selection){
                    switch(*selection){
                    case 0:{//复制纯文本到剪切板
                        string text;
                        for(size_t i=0;i<locations.size();i++){
                            // OHOS libc++ 无 std::format，用显式拼接保持三端一致
                            text+=i_s(locations[i].x)+" "+i_s(locations[i].y)+" "+i_s(locations[i].z)
                                +" "+locations[i].id+" "+locations[i].name;
                            if(i<locations.size()-1)text+='\n';
                        }
                        copyTextToClipboard(text,UTF_8);
                        stage.settings.message.set("已复制所有点位文本至剪切板","提示",{Config::confirm,Config::consistent});
                        stage.settings.message.set_consistent_time(1.5);
                        break;
                    }
#ifdef _WIN32
                    case 1:{//复制location.txt文件到剪切板
                        if(copyFileToClipboard("location.txt")){
                            stage.settings.message.set("已复制location.txt至剪切板","提示",{Config::confirm,Config::consistent});
                            stage.settings.message.set_consistent_time(1.5);
                        }
                        else stage.settings.message.set("复制location.txt至剪切板失败","错误",{Config::confirm,Config::error});
                        break;
                    }
                    case 2:{//在文件资源管理器中定位location.txt
                        openFileInExplorer("location.txt");
                        stage.settings.message.set("已发送打开请求，可能有轻微延迟","提示",{Config::confirm,Config::consistent});
                        stage.settings.message.set_consistent_time(1);
                        break;
                    }
#elif defined(__ANDROID__)
                    case 1:{//分享至其他应用
                        if(shareFile(ePath("location.txt").string())){
                            stage.settings.message.set("已成功分享","提示",{Config::confirm,Config::consistent});
                            stage.settings.message.set_consistent_time(1);
                        }
                        else stage.settings.message.set("分享失败","错误",{Config::error,Config::confirm});
                        break;
                    }
#elif defined(__OHOS__)
                    case 1:{//分享：系统能力下一阶段接入
                        stage.settings.message.set("鸿蒙版本暂未接入分享功能","提示",{Config::confirm});
                        break;
                    }
#endif
                    }
                    selecting=false;
                }
            }
        },[&](pos_with_select& data,ivec2 pos){
            return in_rounded_rectangle(pos,data.center,data.dx,data.dy,pad);
        },[&](pos_with_select& data){
#ifdef _WIN32
            stage.settings.selection.set({"复制纯文本到剪切板","复制location.txt文件到剪切板","在文件资源管理器中定位location.txt"});
#else
            stage.settings.selection.set({"复制纯文本到剪切板","分享至其他应用"});
#endif
            data.selecting=1;
        });

        struct lloc_struct:pos_with_select{ vector<fs::path>paths;vector<Location>new_locations; };//load_locations_struct
        add_ui<Lambda_UI<lloc_struct>>(Page::settings,lloc_struct{},[&](lloc_struct& data){//绘制导入点位键
            static ivec2& center=data.center,& dim=data.dim;
            static int& selecting=data.selecting;
            static auto& paths=data.paths;
            static auto& new_locations=data.new_locations;
            center={window_width/4,window_height/2-pad*3-height*1.5+stage.settings.roll_y};
            int width=get_2Dtext_width("导入点位",height);
            dim={width+pad*2,height+pad*2};
            draw(Primitive::rounded_rectangle_2D,center,dim,pad,{1,1,1,1},{0,0,0,1},2);
            draw(Primitive::text_2D,center,"导入点位",height,{0,0,0,1});
            static auto read_files=[](stringstream& stream,const vector<fs::path>& paths,Encoding encoding=UTF_8){
                for(size_t i=0;i<paths.size();++i){
                    ifstream in(paths[i],ios::binary);
                    if(!in)throw runtime_error("无法打开输入文件: "+paths[i].string());
                    ostringstream oss;oss<<in.rdbuf();   // 一次性读入
                    if(in.bad())throw runtime_error("读取文件时发生错误: "+paths[i].string());// 检查读取过程中是否发生错误（rdbuf 复制不会设置 failbit，需手动检查）
                    stream<<convert_encoding(oss.str(),encoding,UTF_8);// 将整个文件内容转换编码后复制到输出流
                }
            };
            static auto stream_to_new_locations=[&](stringstream& stream){
                //将点位从纯文本转换到Location，先只做解析与去重，真正写入列表延后到用户选择插入位置后进行
                auto new_loc=read_locations_from_stream(stream);
                if(new_loc.empty()){
                    stage.settings.message.set("未识别到有效点位！","错误",{Config::error,Config::confirm});
                    selecting=0;return;
                }
                
                //添加点位，去重
                auto src_set=locations.get_src_set();
                new_locations.clear();new_locations.reserve(new_loc.size());
                for(const auto& loc:new_loc)
                	 if(src_set.insert(loc).second)   // insert 返回 {iterator, bool}，true 表示原本不存在
                    	new_locations.push_back(loc);
                if(new_locations.empty()){
                    stage.settings.message.set("新点位全部包含于现有点位中，无需添加","提示",{Config::confirm});
                    selecting=0;return;
                }
                
                string hint="已识别到"+i_s(new_loc.size());
                if(new_loc.size()==new_locations.size())hint+="个新点位。\n";
                else hint+="个点位，其中"+i_s(new_locations.size())+"个为新点位。\n";
                hint+="请选择将新点位添加到原有点位列表的位置";
                stage.settings.selection.set({"添加至顶部","添加至底部"},hint);
                selecting=3;
            };
            if(selecting==1){
                auto selection=stage.settings.selection.get();
                if(selection){
                    switch(*selection){
                    case 0:{//从剪切板导入
                        stringstream locations_stream;
#ifdef _WIN32//尝试从剪切板读取.txt文件
                        paths=getFilesFromClipboard();
                        if(!paths.empty()){
                            vector<fs::path>avail;
                            for(const auto& path:paths)
                                if(path.extension().string()==".txt")
                                    avail.push_back(move(path));
                            if(avail.empty()){
                                stage.settings.message.set("识别到剪切板中为文件，但其中没有.txt格式的文件。请重新复制文件或纯文本","错误",{Config::error,Config::confirm});
                                selecting=0;break;
                            }
                            read_files(locations_stream,avail);
                        }
#endif
                        // 不使用 stringbuf::view()（C++23，OHOS libc++ 未提供），改用 str() 判空
                        if(locations_stream.str().empty())locations_stream<<getTextFromClipboard();//尝试从剪切板读取文本
                        if(locations_stream.str().empty()){
                            stage.settings.message.set("剪切板为空","！",{Config::error,Config::confirm});
                            selecting=0;break;
                        }
                        stream_to_new_locations(locations_stream);
                        break;
                    }
                    case 1:{//从本地导入
#ifdef _WIN32
                        paths=load_from_local();
                        if(paths.empty()){
                            stage.settings.message.set("没有获取到有效的文件","提示",{Config::confirm,Config::consistent});
                            stage.settings.message.set_consistent_time(1);
                            selecting=0;break;
                        }
                        stringstream locations_stream;
                        read_files(locations_stream,paths);
                        stream_to_new_locations(locations_stream);
                        break;
#elif defined(__ANDROID__)
                        importFile();
                        selecting=2;break;
#elif defined(__OHOS__)
                        // 文件选择器下一阶段接入（@ohos.file.picker）；先给出提示并退出选择态，避免界面卡住。
                        stage.settings.message.set("鸿蒙版本暂未接入文件导入","提示",{Config::confirm});
                        selecting=0;break;
#endif
                    }
                    }
                }
            }
            else if(selecting==2){//已打开Android端文件选择
#ifdef __ANDROID__
                int state=callAndroid<int>("getImportState");
                switch(state){
                case 1:break;//正在选择中
                case 2:{//选择完成
                    string path;paths.clear();
                    while(!(path=callAndroid<string>("getLastImportedPath")).empty())paths.push_back(path);
                    stringstream locations_stream;read_files(locations_stream,paths);
                    stage.settings.message.set("已成功读取"+i_s(paths.size())+"个文件","提示",{Config::confirm,Config::consistent});
                    stage.settings.message.set_consistent_time(0.2);
                    stream_to_new_locations(locations_stream);
                    break;
                }
                case 3:{//已取消或失败
                    stage.settings.message.set("已取消导入或导入失败","提示",{Config::consistent});
                    stage.settings.message.set_consistent_time(1);
                    [[fallthrough]];
                }
                default:selecting=0;break;//空闲中
                }
#endif
            }
            else if(selecting==3){//预处理完成，等待用户选择把新点位插入到列表顶部还是底部
                auto selection=stage.settings.selection.get();
                if(selection){
                    //Selection_Box 返回的是选项下标（0 起），0 对应“添加至顶部”，1 对应“添加至底部”
                    switch(*selection){
                        case 0:locations.add_to_head(new_locations);break;
                        case 1:locations.push_back(new_locations);break;
                    }
                    locations.save();
                    stage.settings.message.set("已成功新导入"+i_s(new_locations.size())+"个点位！","提示",{Config::confirm});
                    selecting=0;
                }
            }
        },[&](lloc_struct& data,ivec2 pos){
            return in_rounded_rectangle(pos,data.center,data.dx,data.dy,pad);
        },[&](lloc_struct& data){
#ifdef _WIN32
            stage.settings.selection.set({"从剪切板导入","在文件资源管理器中打开文件"});
#else
            stage.settings.selection.set({"从剪切板导入","从本地文件导入"});
#endif
            data.selecting=1;
        });

        add_ui<choose_setting_UI>(Page::settings,choose_setting_UI{"潜行时回到地面","",stage.settings.sneak_to_floor,[](){return window_height/2-pad*5-height*2+stage.settings.roll_y-basic_setting_UI<>::total_height()/2;},
            [](){}});

        add_ui<select_setting_UI>(Page::settings,select_setting_UI{"导航模式","",stage.settings.navigation_mode,[](){return window_height/2-pad*5-height*2+stage.settings.roll_y-basic_setting_UI<>::total_height()*1.5;},{"默认","避雨","遮阳"},
            [](){
            if(stage.settings.navigation_mode==1){
                stage.settings.message.set("已开启避雨模式：雨竖直落下，裸露区与靠近裸露区会赋予极高权重","提示",{Config::confirm,Config::consistent});
                stage.settings.message.set_consistent_time(1.5);
            }
            if(stage.settings.navigation_mode==2){
                stage.settings.navigation_mode=1;
                stage.settings.message.set("由于遮阳功能尚未实现，暂时以避雨模式代替。预告：\n遮阳模式：按当前太阳位置与角度计算裸露区并赋予高权重","提示",{Config::confirm});
            }
        },{false,true}});

        add_ui<choose_setting_UI>(Page::settings,choose_setting_UI{"允许斜向导航","",stage.settings.allow_diagonal_movement,[](){return window_height/2-pad*5-height*2+stage.settings.roll_y-basic_setting_UI<>::total_height()*2.5;},
            [](){},{false,true}});

        add_ui<select_setting_UI>(Page::settings,select_setting_UI{"避雨模式高权重","高权重能保证露天路径少，但会大幅增加计算时长",stage.settings.huge_open_air_weight,[](){return window_height/2-pad*5-height*2+stage.settings.roll_y-basic_setting_UI<>::total_height()*3.5;},
            {"关闭","开启","自动(线性插值)"},
            [](){},{false,true}});

        add_ui<select_setting_UI>(Page::settings,select_setting_UI{"渲染距离模式","",stage.settings.render_distance_mode,[](){return window_height/2-pad*5-height*2+stage.settings.roll_y-basic_setting_UI<>::total_height()*4.5;},
            {"曼哈顿距离(性价比高)","切比雪夫距离(同MC)","欧几里得距离(圆)"},
            [](){ChunksFaces.CacheFaces();},{false,true}});

        // 天空颜色跟随时间：关闭后固定为晴天浅蓝色，避免夜间过暗看不清建筑细节
        add_ui<choose_setting_UI>(Page::settings,choose_setting_UI{"天空颜色跟随时间","",stage.settings.sky_follow_time,[](){return window_height/2-pad*5-height*2+stage.settings.roll_y-basic_setting_UI<>::total_height()*5.5;},
            [](){},{false,true}});

        // 小地图开关：y 值沿用最下面一项再下移一个设置行高
        add_ui<choose_setting_UI>(Page::settings,choose_setting_UI{"显示小地图","",stage.settings.minimap,
            [](){return window_height/2-pad*5-height*2+stage.settings.roll_y-basic_setting_UI<>::total_height()*6.5;},
            [](){},{false,true}});
    }
}click_UI;

void draw_cursor(ivec2 pos,int height){//绘制输入光标
    using namespace std::chrono;
    static ivec2 last_pos=pos;static bool force=false;
    static auto start=steady_clock::now();

    auto now=steady_clock::now();
    if(pos!=last_pos){ force=true;last_pos=pos;start=now; }//光标位置改变时强制显示1秒
    auto elapsed=duration_cast<milliseconds>(now-start).count();
    if(force){
        if(elapsed>500){ force=false; }//0.5秒后强制显示取消，加上初始的0.5秒共1秒
    }
    else if((elapsed/500)%2)return;//非强制显示时每隔半秒切换亮灭，初始为亮
    int width=max(click_UI.pad/10,1);
    draw(Primitive::rectangle_2D,pos,{width,height},{1,1,1,-1});
}

class Slip_UI{
private:
    class UI_struct {
    public:
        virtual void Draw(){}
        virtual bool in(ivec2){ return false; }
        virtual void interact(ivec2){}
        virtual void out(){}
        virtual bool has_out()const{ return false; }
        virtual ~UI_struct()=default;
    };

    struct Empty{};
    template<class State=Empty>
    class Lambda_UI: public UI_struct {
    protected:
        State state;                                    // ← State 就是普通数据成员

        function<void(State&)>        m_draw;
        function<bool(State&,ivec2)> m_in;
        function<void(State&,ivec2)>        m_interact;
        function<void(State&)>        m_out;

    public:
        Lambda_UI(State state,
            function<void(State&)>        draw,
            function<bool(State&,ivec2)> in=[](State&,ivec2){return false;},
            function<void(State&,ivec2)>        interact={},
            function<void(State&)>        out={})
            :state(move(state))
            ,m_draw(move(draw)),m_in(move(in))
            ,m_interact(move(interact)),m_out(move(out)){}

        void Draw() override          { m_draw(state); }
        bool in(ivec2 p) override     { return m_in(state,p); }
        void interact(ivec2 pos) override      { m_interact(state,pos); }
        void out() override           { m_out(state); }
        bool has_out() const override { return (bool)m_out; }
    };

    unordered_map<Page,vector<unique_ptr<UI_struct>>> UI;

    template<class UIType=Lambda_UI<Empty>,class... Args>
    UIType& add_ui(Page page,Args&&... args){
        auto p=make_unique<UIType>(forward<Args>(args)...);
        UIType& ref=*p;
        UI[page].push_back(move(p));
        return ref;
    }
public:
    int& pad=click_UI.pad,height=click_UI.height;
    bool in(ivec2 pos){
        for(auto& ui:UI[stage.page])
            if(ui->in(pos))return true;
        return false;
    }
    void interact(){
        for(auto& ui:UI[stage.page]){
            bool contact=false;
            for(auto& Pos:player.ms)
                if(Pos.second.pressing)
                    if(ui->in(Pos.second.last_pos)){
                        contact=true;
                        ui->interact(Pos.second.this_pos);
                        break;
                    }
            if(ui->has_out()&&!contact)ui->out();
        }
    }

    void Draw(){
        for(auto& i:UI[stage.page])i->Draw();
    }

    Slip_UI(){
#if !defined(_WIN32)||defined(mobile_debug)
        struct Joystick{
            int X,Y,x,y,R,r;
        };
        add_ui<Lambda_UI<Joystick>>(Page::world,Joystick{},[&](Joystick& js){//虚拟摇杆
            static int& X=js.X,& Y=js.Y,& x=js.x,& y=js.y,& R=js.R,& r=js.r;
            R=pad*8; r=pad*4;
            X=-window_width/2+pad*3+R+r,Y=-window_height/2+pad*3+R+r;
            static bool init=[&](){
                x=X; y=Y;
                return true;
            }();
            draw(Primitive::lines_2D,{pair{X-R,Y+R},{X-R,Y-R},{X+R,Y-R},{X+R,Y+R},{X-R,Y+R}},{1,1,1,-1});
            draw(Primitive::rectangle_2D,{x,y},{r*2,r*2},{1,1,1,1},{1,1,1,0.7});
        },[&](Joystick& js,ivec2 pos){
            int& X=js.X,& Y=js.Y,& R=js.R;
            return contains(pos.x,X-R,X+R)
                &&contains(pos.y,Y-R,Y+R);
        },[&](Joystick& js,ivec2 pos){
            static int& X=js.X,& Y=js.Y,& x=js.x,& y=js.y,& R=js.R;
            x=clamp(pos.x,X-R,X+R);
            y=clamp(pos.y,Y-R,Y+R);
            player.lateral=float(x-X)/R;
            player.advance=float(y-Y)/R;
        },[&](Joystick& js){
            js.x=js.X; js.y=js.Y;
            player.lateral=player.advance=0;
        });

        struct Jump_Key{
            int x,y,r;
            bool pressing=false;
        };
        add_ui<Lambda_UI<Jump_Key>>(Page::world,Jump_Key{},[&](Jump_Key& jk){//跳跃键
            static int& r=jk.r,& x=jk.x,& y=jk.y;
            static bool& pressing=jk.pressing;
            r=pad*4;
            x=window_width/2-pad*4-r;
            y=-window_height/2+pad*7+r*5;
            vector<ivec2> border={{x-r,y+r},{x-r,y-r},{x+r,y-r},{x+r,y+r},{x-r,y+r}};
            draw(Primitive::polygon_2D,border,vec4{1,1,1,pressing?0.7f:0.3f});//绘制边框
            draw(Primitive::lines_2D,border,pressing?vec4{1,1,1,1}:vec4{1,1,1,-1});
            draw(Primitive::polygon_2D,{ivec2{x,y+r/2},{x-r/2,y},{x-r/4,y},{x-r/4,y-r/2},
                {x+r/4,y-r/2},{x+r/4,y},{x+r/2,y},{x,y+r/2}},
                pressing?vec4{1,1,1,0.7}:vec4{0,0,0,0.5});//绘制箭头
        },[&](Jump_Key& jk,ivec2 pos){
            static int& r=jk.r,& x=jk.x,& y=jk.y;
            return contains(pos.x,x-r,x+r)
                &&contains(pos.y,y-r,y+r);
        },[&](Jump_Key& jk,ivec2 pos){
            static bool& pressing=jk.pressing;
            if(!pressing){
                if(player.mode==gamemode::visitor)player.vy=8.4+player[Effect::jump_boost]*2;
                else player.space_pressing=true;
                pressing=true;
            }
        },[&](Jump_Key& jk){
            if(jk.pressing){
                if(player.mode!=gamemode::visitor)player.space_pressing=false;
                jk.pressing=false;
            }
        });

        struct Sneak_Key:Jump_Key{};
        add_ui<Lambda_UI<Sneak_Key>>(Page::world,Sneak_Key{},[&](Sneak_Key& sk){//潜行键
            static int& r=sk.r,& x=sk.x,& y=sk.y;
            r=pad*4;
            x=window_width/2-pad*4-r;
            y=-window_height/2+pad*5+r*3;
            vector<ivec2> border={{x-r,y+r},{x-r,y-r},{x+r,y-r},{x+r,y+r},{x-r,y+r}};
            draw(Primitive::polygon_2D,border,vec4{1,1,1,player.shift_pressing?0.7f:0.3f});//绘制边框
            draw(Primitive::lines_2D,border,player.shift_pressing?vec4{1,1,1,1}:vec4{1,1,1,-1});
            draw(Primitive::polygon_2D,{ivec2{x,y-r/2},{x-r/2,y},{x-r/4,y},{x-r/4,y+r/2},
                {x+r/4,y+r/2},{x+r/4,y},{x+r/2,y},{x,y-r/2}},
                player.shift_pressing?vec4{1,1,1,0.7}:vec4{0,0,0,0.5});//绘制箭头
        },[&](Sneak_Key& sk,ivec2 pos){
            static int& r=sk.r,& x=sk.x,& y=sk.y;
            return contains(pos.x,x-r,x+r)
                &&contains(pos.y,y-r,y+r);
        },[&](Sneak_Key& sk,ivec2 pos){
            static bool& pressing=sk.pressing;
            if(player.mode==gamemode::visitor){
                if(!pressing)player.shift_pressing=!player.shift_pressing;
            }
            else player.shift_pressing=1;
            if(player.mode==gamemode::visitor)sight_height=player.shift_pressing?1.27f:1.62f;
            pressing=true;
        },[&](Sneak_Key& sk){
            sk.pressing=false;
            if(player.mode!=gamemode::visitor){ player.shift_pressing=0; }
        });
#endif
    }
}slip_UI;

#ifndef NO_RENDER
inline int& Message_Box::pad=click_UI.pad;
inline int& Message_Box::th=click_UI.height;
inline int& Selection_Box::pad=click_UI.pad;
inline int& Selection_Box::height=click_UI.height;

inline void Message_Box::set(string message,string title,const unordered_set<Config>& config,Encoding message_CE,Encoding title_CE){
    choose=nullopt;
    this->title=title;
    this->config=config;
    this->title_CE=title_CE;
    if(init&&message==this->message&&message_CE==this->message_CE)return;
    width=min(window_width/2,window_width-pad*4);
    this->message=message;
    this->message_CE=message_CE;
    u32string Message=convert_encoding<u32string>(message,message_CE,UTF_32);
    //将消息内容拆分成多行文本
    messages.clear();
    float sum=0;
    u32string add;
    auto append=[this/*为了无前缀地访问messages*/,&add,&sum](){
        messages.push_back(convert_encoding<string>(add,UTF_32,UTF_8));
        add.clear();
    };
    for(char32_t cp:Message){
        if(cp=='\n'){
            append();
            sum=0;
            continue;
        }
        float w=get_2Dchar_width(cp,th);
        sum+=w;
        if(sum>width-pad*2){
            append();
            sum=w;
        }
        add+=cp;
    }
    if(sum)append();
    static int confirm_width=get_2Dtext_width("确认",th)+pad*4;
    if(messages.size()==1)width=max<int>(sum+pad*2,confirm_width*2);

    height=th+pad*3//从消息框上界到消息内容上界的高度
        +messages.size()*(th+pad*0.5)-pad*0.5//多行消息内容的总高度
        +pad*4+th/*从消息内容下界到消息框下界的高度*/;
    init=1;
}

inline void Message_Box::draw(){
    if(!init)return;
    if(config.contains(Config::consistent)){
        if(chrono::duration_cast<chrono::milliseconds>(chrono::steady_clock::now()-last_time).count()>=consistent_time*1000){
            this->close();return;
        }
    }
    static ivec2 last_window={window_width,window_height};
    if(last_window!=ivec2{window_width,window_height}){
        init=0;//窗口大小改变时重置消息框以适应新宽度
        set(message,title,config,message_CE,title_CE);
        last_window={window_width,window_height};
    }
    ::draw(Primitive::rounded_rectangle_2D,{0,0},{width,height},pad*2,{1,1,1,0.8},{0,0,0,1},2);
    bool error=config.contains(Config::error);
    ::draw(Primitive::text_2D,{-width/2+pad,height/2-pad-th/2},title,th,{error,0,0,1},1,title_CE);
    int this_height=height/2-pad*3-th*1.5;
    for(auto i:messages){//分行绘制消息内容
        ::draw(Primitive::text_2D,{0,this_height},i,th,{0,0,0,1},0,UTF_8);
        this_height-=pad*0.5+th;
    }
    if(config.contains(Config::confirm)||config.contains(Config::ask)){
        ivec2 pos={width/4,-height/2+pad*2+th/2};
        ::draw(Primitive::rounded_rectangle_2D,pos,{width/2-pad*2,th+pad*2},pad,{1,1,1,0.8},{0,0,0,1},2);
        ::draw(Primitive::text_2D,pos,"确认",th,{0,0,0,1},0,message_CE);
    }
    if(config.contains(Config::ask)){
        ivec2 pos={-width/4,-height/2+pad*2+th/2};
        ::draw(Primitive::rounded_rectangle_2D,pos,{width/2-pad*2,th+pad*2},pad,{1,1,1,0.8},{0,0,0,1},2);
        ::draw(Primitive::text_2D,pos,"取消",th,{0,0,0,1},0,message_CE);
    }

}

inline void Selection_Box::Draw(){
    if(!state)return;
    if(state==1){
        up+=max_up/(FPS.get()/5);
        if(up>=max_up){ up=max_up;state=2; }
    }
    else if(state==-1){
        up-=max_up/(FPS.get()/5);
        if(up<=0){ up=0;state=0;return; }
    }

    int max_height=-window_height/2+up;
    vec4 color={0,0,0,float(up)/max_up*0.5};
    draw(Primitive::rectangle_2D,{0,0},{window_width,window_height},color,color);
    draw(Primitive::rounded_rectangle_2D,{0,-window_height/2-max_up/2+up},{window_width,max_up},pad*2,{1,1,1,1},{0,0,0,1});
    for(size_t i=0;i<selections.size();i++){
        max_height-=pad+height/2;
        draw(Primitive::text_2D,{0,max_height},selections[i],height,{0,0,0,1},0,UTF_8);
        max_height-=pad+height/2;
        if(i<selections.size()-1)draw(Primitive::lines_2D,{{-window_width/2,max_height},{window_width/2,max_height}});
    }
    box.draw();//绘制可选的说明提示框，让用户知道本次选择的目的
}

#endif

void mouse_control(){
    static unordered_map<int,ivec2> moving;
    auto unmentioned=moving;
    bool pressing=false;
    ivec2 delta;
    for(auto& i:player.ms){
        if(i.second.pressing){
#if defined(mobile_debug)||defined(__ANDROID__)||defined(__OHOS__)||defined(__EMSCRIPTEN__)
            // 手指在虚拟摇杆上时只驱动移动，不参与视角旋转（与 Android 行为一致）
            if(slip_UI.in(i.second.last_pos))continue;
#endif
            if(!moving.contains(i.first)){//按下的第一帧
                moving[i.first]=i.second.this_pos;
            }
            else{
                delta+=i.second.this_pos-moving[i.first];
                moving[i.first]=i.second.this_pos;
            }
            pressing=true;
            unmentioned.erase(i.first);
        }
    }
    for(auto i:unmentioned)moving.erase(i.first);//moving中没有该键也不会报错
    //滚轮为一次性脉冲，先取走并清零：非列表页（如 world 页）直接丢弃，避免跨页累积
    int wheel=player.wheel;
    player.wheel=0;
#ifdef _WIN32
    if(!(GetAsyncKeyState(VK_LBUTTON)&0x8000))player.ms[0].pressing=0;//防止窗口失焦时异常
#endif
    //处理delta
    if(stage.page==Page::world){
        player.direction=rotation_matrix(-delta.x*0.005,'y')*
            rotate_direction_up(player.direction,delta.y*0.005);//根据鼠标移动旋转视线
        player.direction.normalize();
    }
    else if(stage.page==Page::search){
        //必须把 wheel 纳入判据，否则滚轮量会被提前 return 吞掉
        if(delta.y==0&&stage.search.roll_vy==0&&wheel==0)return;
        if(stage.input.on)end_text_input(false);
        if(pressing)stage.search.roll_vy=delta.y;
        stage.search.roll_y+=stage.search.roll_vy;
        stage.search.roll_vy*=0.95;
        static int& pad=click_UI.pad;
        static int& height=click_UI.height;
        int max_height=window_height/2-pad*4-height;
        int indual_height=pad*3+height*2;
        //滚轮直接做位移，不走 roll_vy 惯性：一格 = 一个条目行高，手感与鼠标拖动区分开。
        //方向：向前滚(+120)表示看更靠前的条目，而 roll_y 增大等于内容上移(显示更靠后的条目)，故取负
        stage.search.roll_y-=wheel*indual_height/WHEEL_DELTA;
        int min_y=-locations.is_origin*indual_height;
        int max_y=max<int>(-window_height/2+locations.size()*indual_height-max_height,min_y);
        stage.search.roll_y=clamp<int>(stage.search.roll_y,min_y,max_y);
    }
    else{
        if(pressing)stage.settings.roll_vy=delta.y;
        stage.settings.roll_y+=stage.settings.roll_vy;
        stage.settings.roll_vy*=0.95;
        static int& pad=click_UI.pad;
        static int& height=click_UI.height;
        //滚轮脉冲不参与 0.95 惯性，一格 = 一个设置条目行高（height*1.5+pad*2，用整数运算避免 double 截断警告）；
        //方向同搜索页：向前滚(+120)表示看更靠前的条目，而 roll_y 增大等于内容上移，故取负
        stage.settings.roll_y-=wheel*(height*3/2+pad*2)/WHEEL_DELTA;
        int max_y=max(stage.settings.roll_maxy,0);
        stage.settings.roll_y=clamp<int>(stage.settings.roll_y,0,max_y);
    }
}
// 返回当前 UTC 时刻、指定经纬度处的太阳高度角（度，已含大气折射修正）。
// 参数：latitude 北纬为正，longitude 东经为正。
static double GetCurrentSunAltitude(double latitude=22.5688,double longitude=114.0886) {
    // system_clock::now() 是 UTC 基准的绝对时间点；
    // floor<days> 得到当天 UTC 零点的 sys_days，直接交给 year_month_day。
    auto now=std::chrono::system_clock::now();
    auto dp=std::chrono::floor<std::chrono::days>(now);
    std::chrono::year_month_day ymd{dp};
    std::chrono::hh_mm_ss hms{now-dp};

    solTrack::Time t;
    t.year=static_cast<int>(ymd.year());
    t.month=static_cast<unsigned>(ymd.month());
    t.day=static_cast<unsigned>(ymd.day());
    t.hour=static_cast<int>(hms.hours().count());
    t.minute=static_cast<int>(hms.minutes().count());
    // 整秒 + 亚秒小数部分
    t.second=static_cast<double>(hms.seconds().count())
        +std::chrono::duration<double>(hms.subseconds()).count();

    solTrack::Location loc;
    loc.latitude=latitude;
    loc.longitude=longitude;

    solTrack::Position pos;
    solTrack::ComputePosition(t,loc,&pos); // 默认度制、南=0
    return pos.altitudeRefract;
}
// 返回当前时刻、指定经纬度处的天空明暗系数：
//   1.0 = 全亮（白天），0.0 = 全暗（夜间）。
// 参数：latitude 北纬为正，longitude 东经为正。
static double GetCurrentSkyBrightness(double latitude=22.5688,double longitude=114.0886) {
    // 高度角 >= 0°：白天；<= -18°：天文晨昏蒙影结束，视为全暗；
    // 中间用 linear_map 做线性过渡。
    const double alt=GetCurrentSunAltitude(latitude,longitude);
    return linear_map(std::clamp(alt,-18.0,0.0),
        -18.0,0.0,   // 输入区间
        0.0,1.0);   // 输出区间
}

/// <summary>
/// 单线程模式下的"后台任务泵"：每帧给面合并 / 寻路 / 存档各留一点时间片。
/// 多线程模式下这些工作由各自的后台线程完成，本函数为空。
/// </summary>
inline void frame_background_tasks(){
#if !SMS_MULTI_THREAD
    ChunksFaces.tick(3.0);//面合并：每帧最多占用 3ms
    reNavigate.tick();    //寻路：按最小重算间隔推进一次
    chunks.frame_tick();  //存档：每满一秒落盘一个区块
#endif
}

/// <summary>
/// 绘制一帧
/// </summary>
void Draw(bool interact=true){
    if(!g_draw_ready)return;//尚未完成 Init()，跳过绘制
    try{
		static vec3 sky_color=vec3(0.941,1,1)*(stage.settings.sky_follow_time?GetCurrentSkyBrightness():1.0);//极浅天蓝色
        //计时，每隔1秒
        static auto last_save=chrono::steady_clock::now();
        if(chrono::duration_cast<chrono::seconds>(chrono::steady_clock::now()-last_save).count()>=1) {
            // 开关关闭时亮度恒为1，等价于固定晴天极浅天蓝色；
            // 仅在开启时才求解太阳高度角，省掉无意义的计算
            sky_color=vec3(0.941,1,1)*(stage.settings.sky_follow_time?GetCurrentSkyBrightness():1.0);
            user_data.save();
            last_save=chrono::steady_clock::now();
            //cout<<FPS.get()<<endl;
        }

        tr.frame_begin();//每帧开始集成异步完成的字形
        // 单线程版本：把后台线程的工作按帧分摊到主线程（多线程版本为空操作）
        frame_background_tasks();
        if(stage.page==Page::world)
            glClearColor(sky_color.x,sky_color.y,sky_color.z,1);  // 设置清屏颜色为极浅天蓝色|城市常见：(0.839f,0.882f,0.914f,1.0f)
        else glClearColor(1.0f,1.0f,1.0f,1.0f);
        glViewport(0,0,window_width,window_height);  // 设置渲染视口为窗口大小
        glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);  //清除颜色缓冲区与深度缓冲区
#ifdef _WIN32
        auto mouse_pos_set=[&](POINT pt){
            POINT pos=pt;
            ScreenToClient(nativeWindow,&pos);
            player.ms[0].this_pos={pos.x-window_width/2,window_height/2-pos.y};
        };
        POINT pt;
        GetCursorPos(&pt);
        mouse_pos_set(pt);
#endif //Android端手指位置由窗口循环设置，无需额外获取
        if(interact){
            mouse_control();
            slip_UI.interact();
        }
        if(stage.page==Page::world){
            {//兜底：页面切换或文本输入打开时释放移动键，避免按键状态滞留导致回到主页面后自行移动
                static Page last_page=stage.page;
                static bool last_input=false;
                if(stage.page!=last_page||stage.input.on!=last_input){
                    player.w_pressing=player.a_pressing=player.s_pressing=player.d_pressing=0;
                    player.space_pressing=0; player.shift_pressing=0;
                    last_page=stage.page; last_input=stage.input.on;
                }
            }
            if(interact)control();//处理输入控制玩家移动
            if(player.y<-100){
                command_compliter("/kill");
                stage.world.message.set("您已跌落虚空","提示",{Config::confirm});
            }

            //绘制三维图元
            glEnable(GL_DEPTH_TEST);
            F3r.draw();
            if(stage.world.navigating){
                glDepthMask(GL_FALSE);
                static int Count=0;
                int count=0;
                shared_lock<sms::shared_mutex> read(stage.world.protect_route);
				// 只绘制还没走过的那一段：路线本身不再随每一步移动而重算，画面因此稳定
				const size_t route_begin=stage.world.route.empty()?size_t(0):std::min(stage.world.route_index,stage.world.route.size()-1);
				for(size_t i=route_begin;i<stage.world.route.size();++i){
				    const ivec3* next=i+1<stage.world.route.size()?&stage.world.route[i+1]:nullptr;
				    draw_core(stage.world.route[i],next,Count+count);
                    
				    count-=10;
				    if(count/-10>30+Distance(vec3(stage.world.route[route_begin])-player.position))break;
				}
                Count++;
                glDepthMask(GL_TRUE);
                if(stage.world.route.size())//绘制指向终点的红线
                    draw(Primitive::lines_3D,{player.position+(player.mode==gamemode::visitor)*vec3{ 0,0.5,0 },vec3(stage.world.route.back())+vec3{0.5,0.5,0.5}},{1,0,0,1});
            }
            if(player.mode==gamemode::creative){//绘制指向方块描边
                auto set_pos=point_block(player.position+vec3{0,sight_height,0},player.direction,1,0);
                if(set_pos){
                    ivec3 pos=*set_pos;
                    draw(Primitive::lines_3D,
                        {pos,pos+ivec3{1,0,0},pos+ivec3{1,0,1},pos+ivec3{0,0,1},pos},{1,0,0,-1});
                    draw(Primitive::lines_3D,
                        {pos+ivec3{0,1,0},pos+ivec3{1,1,0},pos+ivec3{1,1,1},pos+ivec3{0,1,1},
                        pos+ivec3{0,1,0}},{1,0,0,-1});
                    draw(Primitive::lines_3D,
                        {pos,pos+ivec3{0,0,1},pos+ivec3{0,1,1},pos+ivec3{0,1,0},pos},{1,0,0,-1});
                    draw(Primitive::lines_3D,
                        {pos+ivec3{1,0,0},pos+ivec3{1,0,1},pos+ivec3{1,1,1},pos+ivec3{1,1,0},
                        pos+ivec3{1,0,0}},{1,0,0,-1});
                }
            }

            glDisable(GL_DEPTH_TEST);
            //绘制二维图元
            click_UI.Draw();
            slip_UI.Draw();
            stage.world.message.draw();



            /*
			Block now=chunks(ivec3(player.position));
            cout<<to_str(now.type)<<'|'<<int(now.sv)<<'|'<<endl;*/
        }
        else if(stage.page==Page::search){
            try{
                //显式设置可让渲染在灭屏重启后正常运行
                glDisable(GL_DEPTH_TEST);
                glEnable(GL_BLEND);//启用混合
                glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);//标准混合
                glDisable(GL_CULL_FACE);

                if(stage.search.first_to_search){
                    stage.world.message.close();
                    stage.search.first_to_search=false;
                }

                click_UI.Draw();
                slip_UI.Draw();
                stage.search.message.draw();
            }
            catch(exception& e){
                stage.page=Page::world;
                throw;
            }
        }
        else{
            glDisable(GL_DEPTH_TEST);
            glEnable(GL_BLEND);//启用混合
            glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);//标准混合
            glDisable(GL_CULL_FACE);

            click_UI.Draw();
            slip_UI.Draw();
            stage.settings.selection.Draw();
            stage.settings.message.draw();
        }
        FPS.count();
        //cout<<FPS.get()<<endl;
    }
    catch(exception& e){
        stage.error.set(e.what(),"错误",{Config::confirm});
    }
    stage.error.draw();
}