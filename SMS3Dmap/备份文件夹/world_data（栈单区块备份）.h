#pragma once
#include"lz4.h"
#include"MVP.h"
#include"upgraded_list.h"
#include<array>
#include<cfloat>
#include<charconv>
#include<chrono>
#include<cmath>
#include<filesystem>
#include<fstream>
#include<mutex>
#include<shared_mutex>
#include<optional>
#include<stdexcept>
#include<string>
#include<system_error>
#include<thread>
#include<unordered_map>
#include<unordered_set>
#include<iostream>
#ifdef _WIN32
#include"Windows.h"
#endif

using namespace std;
namespace fs=filesystem;

template<>
struct hash<pair<int,int>> {
    size_t operator()(const pair<int,int>& p) const noexcept {
        return hash<int> {}(p.first)^(hash<int> {}(p.second)<<1);
    }
};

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
    COUNT//方块总数（必须放在最后）
};
string block_name(BlockType type) {
    switch(type) {
        case BlockType::air:
            return "空气";
        case BlockType::cube:
            return "立方体";
        case BlockType::brick:
            return "红砖块";
        case BlockType::glass:
            return "玻璃";
        case BlockType::gray_brick:
            return "灰色砖块";
        case BlockType::grass_block:
            return "草方块";
        case BlockType::black_glass_pane:
            return "黑框玻璃板";
        case BlockType::red_and_yellow_brick:
            return "红黄砖块";
        case BlockType::stairs:
            return "楼梯";
        case BlockType::marble:
            return "大理石";
        case BlockType::polished_andesite:
            return "磨制安山岩";
        case BlockType::smooth_stone_slab:
            return "平滑石头台阶";
        case BlockType::unknown:
            return "未知方块";
        case BlockType::water:
            return "水";
        default:
            throw out_of_range("不存在的方块种类");
    }
}
BlockType& operator++(BlockType& a,int) {
    if(a==BlockType::COUNT)throw out_of_range("错误：BlockType溢出");
    a=BlockType(uint16_t(a)+1);
    return a;
}
enum class Page{
    world,
    search
};
struct Stage{
    Page page;
    struct World{
        bool nevigating;
        vector<ivec3>route;
    }world;
    struct Search{
        int roll_y,roll_vy=0;
        string input_content;
        bool inputing;
    }search;
    Stage(Page page):page(page){}
};inline Stage stage(Page::world);
unordered_set<BlockType>clear_block={BlockType::air,BlockType::glass,BlockType::black_glass_pane,BlockType::stairs}; //透明方块
unordered_set<BlockType>instance_block={BlockType::stairs}; //不规则方块（如楼梯）
enum class gamemode {
    creative,
    visitor
};

using Block=pair<BlockType,uint8_t>;//<方块ID，方块特殊值>
using Chunk=array<array<array<Block,16>,128>,16>;

inline const int max_chunks_size=500;//内存中最大区块数
inline const string chunk_extension=".cck";//区块文件扩展名
inline const float fovy=80;//视野角度
inline const int Ydelta=20;
inline float window_width=800;
inline float window_height=600;
inline float aspect=window_width/window_height;//宽高比
inline float render_distance=25;//渲染距离
inline float speed=6.0;
#define SPEED min(speed/FPS.get(),1.0)
class FPS_struct {
private:
    int Count=0,fps=60;
    chrono::high_resolution_clock::time_point lastTime=chrono::high_resolution_clock::now();
public:
    void count() {
        Count++;
        auto currentTime=chrono::high_resolution_clock::now();
        float deltaTime=chrono::duration<float>(currentTime-lastTime).count();
        if(deltaTime>=0.2f) {
            fps=deltaTime==0?60:max(Count/deltaTime,1);
            Count=0;
            lastTime=currentTime;
        }
    }
    int get()const {
        return fps;
    }
};inline FPS_struct FPS;
struct player_data {
    union {
        vec3 position;//位置向量
        struct {
            float x,y,z;
        };
    };

    vec3 direction;//方向向量（长度为1）
    gamemode mode;
    float vy=0;
    bool w_pressing=0,a_pressing=0,s_pressing=0,d_pressing=0,space_pressing=0,control_pressing=0;
    bool mouse_pressing=0;pair<int,int>last_mpos,this_mpos;
    player_data(float x=0,float y=0,float z=0,gamemode mode=gamemode::visitor):
        position(x,y,z),direction(0,0,-1),mode(mode) {}
};inline player_data player(0,0,0,gamemode::visitor);
struct Location{
    union{
        ivec3 pos;
        struct{ int x,y,z; };
    };
    string name;//位点名称
    string attach;//位点注释
    Location(){}
};
inline vector<Location>locations;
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
    auto [p,ec]=precision==-1?to_chars(buffer.data(),buffer.data()+buffer.size(),value,chars_format::general)
        :to_chars(buffer.data(),buffer.data()+buffer.size(),value,chars_format::fixed,precision);
    if(ec==errc{}) {
        // 成功：返回转换后的字符串
        return string(buffer.data(),p);
    }
    else {
        throw runtime_error("错误: f_s() 转换失败，缓冲区可能不足或值无效");
    }
}
template <typename C,typename T>//定义一个 concept：容器 C 是否有针对类型 T 的 find 成员函数
concept HasMemberFind=requires(const C&c,const T&v) {
    {
        c.find(v)
    }
    ->same_as<typename C::const_iterator>;
};

template <typename Container,typename T>//容器c中是否包含值val
bool contains(const Container& c,const T& val) {
    if constexpr(HasMemberFind<Container,T>) {
        return c.find(val)!=c.end();    // 分支1：使用成员 find (set, map, unordered_set 等)
    }
    else {
        return find(begin(c),end(c),val)!=end(c);    // 分支2：使用 std::find (vector, list, array 等)
    }
}
class faces_struct;
extern faces_struct ChunksFaces;
class chunks_struct {
private:
    shared_mutex protect_chunks,protect_chunk,protect_disk;

    //以下为受protect_chunks保护的变量
    unordered_map<pair<int,int>,vector<char>>chunks;//压缩后的区块们
    unordered_set<pair<int,int>>unsaved;//储存从硬盘读取后经过修改的区块名（chunks中与硬盘中不一致）

    //以下为受protect_chunk保护的变量
    pair<pair<int,int>,Chunk>chunk={}; //最近被调用的一个未压缩区块的缓存（附带区块名）
    bool changed=0;//chunk自[从chunks解压]以来是否经过修改（chunk与chunks中不一致）

    string to_str(pair<int,int>& a) {
        return i_s(a.first)+"_"+i_s(a.second);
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
        if(actual_size<0)throw runtime_error("错误：lz4压缩出错");
        compressed.resize(actual_size);//裁剪到实际压缩大小
        return compressed;
    }
    Chunk decompress_chunk(const vector<char>& compressed_data) {//解压字节流到区块结构
        Chunk chunk;
        //解压到原始区块大小的缓冲区
        int decompressed_size=LZ4_decompress_safe(
            compressed_data.data(),
            reinterpret_cast<char*>(&chunk),
            compressed_data.size(),
            sizeof(Chunk)
        );
        if(decompressed_size<0)throw runtime_error("错误：lz4解压出错");//return Chunk{};//+i_s(-decompressed_size-compressed_data.size())+"!"
        return chunk;
    }
    fs::path make_path(string name) {
        using namespace fs;
        path directory("region");
        create_directories(directory);//当"区块"文件夹不存在时创建"区块"路径
        return directory/path(name+chunk_extension);
    }
    void save_block(uint8_t s,ofstream& fout,Block block) {
        if(s<=0)return;//throw runtime_error("1");
        fout.write((char*)&s,sizeof(s));//写入连续的相同方块个数
        fout.write((char*)&block.first,sizeof(block.first));
        fout.write((char*)&block.second,sizeof(block.second));
    }
    void save_chunk(pair<int,int> chunk_name,const Chunk& chunk) {//保存区块到硬盘
        string filename=to_str(chunk_name);
        tuple<int,int,int>k;
        for(int y=127; y>=0; y--)
            for(int x=15; x>=0; x--)
                for(int z=15; z>=0; z--)
                    if(chunk[x][y][z].first!=BlockType::air||(x==0&&y==0&&z==0)) {
                        k=make_tuple(x,y,z);
                        x=y=z=-1;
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
    void cache_chunk(pair<int,int>name) { //其他成员函数在调用此函数时，必须先 lock_guard<shared_mutex>write(protect_chunk);
        static bool first_cathe=1;
        static upgraded_list<pair<int,int>>chunks_order;//按加入内存的时间顺序储存加入内存的区块的坐标（最新的在最后面）
        if(name==chunk.first&&!first_cathe)return;
        first_cathe=0;
        //cout<<"change";
        if(changed) {
            lock_guard<shared_mutex>write(protect_chunks);
            changed=0;
            chunks[chunk.first]=move(compress_chunk(chunk.second));
            unsaved.insert(chunk.first);
        }
        chunk.first=name;
        if(contains(chunks,name)) {
            shared_lock<shared_mutex>read(protect_chunks);
            chunk.second=move(decompress_chunk(chunks[name]));//解压区块并访问数据
        }
        else {//如果内存没有该区块，则从硬盘读取区块文件
            if(fs::exists(make_path(to_str(name)+"(保存完成)"))) {
                fs::remove(make_path(to_str(name)));
                fs::rename(make_path(to_str(name)+"(保存完成)"),make_path(to_str(name)));
            }
            if(!fs::exists(make_path(to_str(name))))chunk.second={}; //如果硬盘无该区块的文件，则chunk为空区块
            else {
                shared_lock<shared_mutex>read(protect_disk);
                ifstream fin(make_path(to_str(name)),ios::binary);
                if(!fin)throw runtime_error("错误：无法打开区块文件");
                else {//读取文件到chunk
                    uint8_t s=0;
                    Block same{BlockType::air,0};
                    string str;
                    bool end=0;//是否已到达文件末尾
                    for(int y=0; y<=127; y++)
                        for(int x=0; x<=15; x++)
                            for(int z=0; z<=15; z++) {
                                if(end) {
                                    chunk.second[x][y][z]=Block(BlockType::air,0);
                                    continue;
                                }
                                if(s>0) {
                                    chunk.second[x][y][z]=same;
                                    s--;
                                    continue;
                                }
                                if(!fin.read((char*)&s,sizeof(s))) {
                                    end=1;
                                    chunk.second[x][y][z]={BlockType::air,0};
                                    continue;
                                }
                                fin.read((char*)&same.first,sizeof(same.first));
                                fin.read((char*)&same.second,sizeof(same.second));
                                chunk.second[x][y][z]=same;
                                s--;
                            }
                    fin.close();
                }
            }
            if(chunks_order.size()>=max_chunks_size) {//反向LRU淘汰
                lock_guard<shared_mutex>write_to_disk(protect_disk);
                {
                    shared_lock<shared_mutex>read(protect_chunks);
                    if(contains(unsaved,chunks_order.front())) {
                        save_chunk(chunks_order.front(),move(decompress_chunk(chunks[chunks_order.front()])));//将最久未使用的区块保存到硬盘
                        unsaved.erase(chunks_order.front());
                    }
                }
                lock_guard<shared_mutex>write_to_chunks(protect_chunks);
                chunks.erase(chunks_order.front());
                chunks_order.erase(chunks_order.front());
            }
            lock_guard<shared_mutex>write(protect_chunks);
            chunks[name]=move(compress_chunk(chunk.second));//压缩区块并存入内存
            chunks_order.push_back(name);
        }
    }
    void cache_chunk(int x,int z) {
        cache_chunk({floor(x/16.0),floor(z/16.0)});
    }
public:
    void auto_save_chunk_to_chunks() {
        while(1) {
            this_thread::sleep_for(chrono::seconds(1));
            Chunk ram_chunk;
            unique_lock<shared_mutex>write(protect_chunk);
            if(changed) {
                changed=0;
                ram_chunk=chunk.second;
                write.unlock();
                auto ram_vector=move(compress_chunk(ram_chunk));
                lock_guard<shared_mutex>write(protect_chunks);
                chunks[chunk.first]=move(ram_vector);
                unsaved.insert(chunk.first);
            }
        }
    }
    void auto_save_chunks_to_disk() {
        while(1) {
            {
                shared_lock<shared_mutex>read(protect_chunks);
                if(unsaved.empty()) {
                    read.unlock();
                    this_thread::sleep_for(chrono::seconds(1));
                    continue;
                }
            }
            unique_lock<shared_mutex>write(protect_disk,defer_lock);
            shared_lock<shared_mutex>read(protect_chunks,defer_lock);
            lock(write,read);//同时上锁，避免死锁
            if(unsaved.empty())continue;//避免*unsaved.begin()内存越界
            pair<int,int> name=*unsaved.begin();
            unsaved.erase(name);
            vector<char>ram=chunks[name];
            save_chunk(name,move(decompress_chunk(ram)));
        }
    }
    chunks_struct() {
#ifndef NO_RENDER
        thread(&chunks_struct::auto_save_chunk_to_chunks,this).detach();
        thread(&chunks_struct::auto_save_chunks_to_disk,this).detach();
#endif
    }
    void save() {//保存所有区块到硬盘
        {
            lock_guard<shared_mutex>write_to_chunk(protect_chunk);
            if(changed) {
                changed=0;
                lock_guard<shared_mutex>write_to_chunks(protect_chunks);
                chunks[chunk.first]=move(compress_chunk(chunk.second));
                unsaved.insert(chunk.first);
            }
        }
        unique_lock<shared_mutex>write(protect_disk,defer_lock);
        shared_lock<shared_mutex>read(protect_chunks,defer_lock);
        lock(write,read);
        while(!unsaved.empty()) {
            pair<int,int> name=*unsaved.begin();
            unsaved.erase(name);
            save_chunk(name,move(decompress_chunk(chunks[name])));
        }
    }
    const Block operator()(int x,int y,int z) {//只用于读取，不用于写入（因为不会触发changed）
        if(y<-Ydelta||y>=128-Ydelta)return make_pair(BlockType::air,0);
        pair<int,int>name={floor(x/16.0),floor(z/16.0)};
        shared_lock<shared_mutex>read(protect_chunk);//保护判断chunk.first!=name时chunk.first不会改变
        if(chunk.first!=name) {
            read.unlock();
            lock_guard<shared_mutex>write(protect_chunk);
            cache_chunk(x,z);
            return chunk.second[x&15][y+Ydelta][z&15];
        }
        return chunk.second[x&15][y+Ydelta][z&15];
    }
    const Block operator()(float x,float y,float z) {
        return this->operator()(int(floor(x)),int(floor(y)),int(floor(z)));
    }
    const Block operator()(vec3 pos) {
        return this->operator()(int(floor(pos.x)),int(floor(pos.y)),int(floor(pos.z)));
    }
    Chunk operator[](pair<int,int>name) { //只用于读取，建议使用move()语义
        shared_lock<shared_mutex>read(protect_chunk);//保护判断chunk.first!=name时chunk.first不会改变
        if(chunk.first!=name) {
            read.unlock();
            lock_guard<shared_mutex>write(protect_chunk);
            cache_chunk(name);
            return chunk.second;
        }
        return chunk.second;
    }
    void write(int x,int y,int z,Block block,bool cal);//用于程序内部写入方块
};inline chunks_struct chunks;

struct GPUFace {
    int16_t position[3];//绝对坐标
    uint8_t delta[2];//面在两个轴向上的长度
    BlockType id;
    uint8_t sv;
    Facing face;
};
//为了能够直接将GPUFace数组上传到GPU，GPUFace必须满足以下条件：
static_assert(is_standard_layout_v<GPUFace>,"必须是标准布局");
static_assert(is_trivially_copyable_v<GPUFace>,"必须是平凡可复制");
static_assert(sizeof(GPUFace)%4==0,"大小必须是4的倍数");

class faces_struct {
private:
    bool calculating=0;
    pair<int,int>last_player_chunk,player_chunk,calculating_chunk;
    mutex need_change;
    condition_variable cv;
    void merge(pair<int,int>chunk,vector<vector<Block>>& resource,Facing facing,int k,array<vector<GPUFace>,3>& result) {
        switch(facing) {
            case Facing::Down:
            case Facing::Up:
                for(int lz=0; lz<16; lz++)
                    for(int lx=0; lx<16;) {
                        if(resource[lx][lz].first==BlockType::air) {
                            lx++;    //跳过空方快
                            continue;
                        }
                        int rx=lx;
                        for(; rx+1<16; rx++) //寻找在x轴上连续的相同面
                            if(resource[lx][lz]!=resource[rx+1][lz])break;
                        int rz=lz;
                        for(; rz+1<16; rz++) //寻找在z轴上连续的相同面
                            if([lx,rx,lz,rz,&resource]() { //判断在z轴上连续的面是否完全相同
                                for(int i=lx; i<=rx; i++)
                                    if(resource[i][rz+1]!=resource[i][lz])return 1;
                                    return 0;
                                }
                        ())break;
                        //记录合并后的面
                        GPUFace face={{int16_t(chunk.first*16+lx),int16_t(k),int16_t(chunk.second*16+lz)},{uint8_t(rx-lx),uint8_t(rz-lz)},resource[lx][lz].first,resource[lx][lz].second,facing};
                        if(clear_block.find(resource[lx][lz].first)!=clear_block.end())result[1].push_back(face);
                        else result[0].push_back(face);
                        for(int i=lx; i<=rx; i++) //将已合并的面标记为空，避免重复合并
                            for(int k=lz; k<=rz; k++)
                                resource[i][k].first=BlockType::air;
                        lx=rx+1;//继续寻找下一个连续面
                    }
                break;
            case Facing::North:
            case Facing::South:
                for(int ly=0; ly<128; ly++)
                    for(int lx=0; lx<16;) {
                        if(resource[lx][ly].first==BlockType::air) {
                            lx++;    //跳过空方快
                            continue;
                        }
                        int rx=lx;
                        for(; rx+1<16; rx++) //寻找在x轴上连续的相同面
                            if(resource[lx][ly]!=resource[rx+1][ly])break;
                        int ry=ly;
                        for(; ry+1<128; ry++) //寻找在y轴上连续的相同面
                            if([lx,rx,ly,ry,&resource]() { //判断在y轴上连续的面是否完全相同
                                for(int i=lx; i<=rx; i++)
                                    if(resource[i][ry+1]!=resource[i][ly])return 1;
                                    return 0;
                                }
                        ())break;
                        GPUFace face={{int16_t(chunk.first*16+lx),int16_t(ly-Ydelta),int16_t(k)},{uint8_t(rx-lx),uint8_t(ry-ly)},resource[lx][ly].first,resource[lx][ly].second,facing};
                        if(clear_block.find(resource[lx][ly].first)!=clear_block.end())result[1].push_back(face);
                        else result[0].push_back(face);//记录合并后的面
                        for(int i=lx; i<=rx; i++) //将已合并的面标记为空，避免重复合并
                            for(int k=ly; k<=ry; k++)
                                resource[i][k].first=BlockType::air;
                        lx=rx+1;//继续寻找下一个连续面
                    }
                break;
            case Facing::West:
            case Facing::East:
                for(int ly=0; ly<128; ly++)
                    for(int lz=0; lz<16;) {
                        if(resource[ly][lz].first==BlockType::air) {
                            lz++;    //跳过空方快
                            continue;
                        }
                        int rz=lz;
                        for(; rz+1<16; rz++) //寻找在z轴上连续的相同面
                            if(resource[ly][lz]!=resource[ly][rz+1])break;
                        int ry=ly;
                        for(; ry+1<128; ry++) //寻找在y轴上连续的相同面
                            if([ly,lz,rz,ry,&resource]() { //判断在y轴上连续的面是否完全相同
                                for(int k=lz; k<=rz; k++)
                                    if(resource[ry+1][k]!=resource[ly][k])return 1;
                                    return 0;
                                }
                        ())break;
                        GPUFace face={{int16_t(k),int16_t(ly-Ydelta),int16_t(chunk.second*16+lz)},{uint8_t(rz-lz),uint8_t(ry-ly)},resource[ly][lz].first,resource[ly][lz].second,facing};
                        if(clear_block.find(resource[ly][lz].first)!=clear_block.end())result[1].push_back(face);
                        else result[0].push_back(face);//记录合并后的面
                        for(int k=ly; k<=ry; k++) //将已合并的面标记为空，避免重复合并
                            for(int i=lz; i<=rz; i++)
                                resource[k][i].first=BlockType::air;
                        lz=rz+1;//继续寻找下一个连续面
                    }
        }
    }
    void Merge(pair<int,int>chunk,vector<vector<vector<Block>>>& resource,Facing facing,array<vector<GPUFace>,3>& result) {
        switch(facing) {
            case Facing::Down:
            case Facing::Up:
                for(int y=0; y<128; y++)
                    for(int lz=0; lz<16; lz++)
                        for(int lx=0; lx<16;) {
                            if(resource[lx][y][lz].first==BlockType::air) {
                                lx++;    //跳过空方快
                                continue;
                            }
                            int rx=lx;
                            for(; rx+1<16; rx++) //寻找在x轴上连续的相同面
                                if(resource[lx][y][lz]!=resource[rx+1][y][lz])break;
                            int rz=lz;
                            for(; rz+1<16; rz++) //寻找在z轴上连续的相同面
                                if([lx,rx,y,lz,rz,&resource]() { //判断在z轴上连续的面是否完全相同
                                    for(int i=lx; i<=rx; i++)
                                        if(resource[i][y][rz+1]!=resource[i][y][lz])return 1;
                                        return 0;
                                    }
                            ())break;
                            //记录合并后的面
                            GPUFace face={{int16_t(chunk.first*16+lx),int16_t(y-Ydelta),int16_t(chunk.second*16+lz)},{uint8_t(rx-lx),uint8_t(rz-lz)},resource[lx][y][lz].first,resource[lx][y][lz].second,facing};
                            if(clear_block.find(resource[lx][y][lz].first)!=clear_block.end())result[1].push_back(face);
                            else result[0].push_back(face);
                            for(int i=lx; i<=rx; i++) //将已合并的面标记为空，避免重复合并
                                for(int k=lz; k<=rz; k++)
                                    resource[i][y][k].first=BlockType::air;
                            lx=rx+1;//继续寻找下一个连续面
                        }
                break;
            case Facing::North:
            case Facing::South:
                for(int z=0; z<16; z++)
                    for(int ly=0; ly<128; ly++)
                        for(int lx=0; lx<16;) {
                            if(resource[lx][ly][z].first==BlockType::air) {
                                lx++;    //跳过空方快
                                continue;
                            }
                            int rx=lx;
                            for(; rx+1<16; rx++) //寻找在x轴上连续的相同面
                                if(resource[lx][ly][z]!=resource[rx+1][ly][z])break;
                            int ry=ly;
                            for(; ry+1<128; ry++) //寻找在y轴上连续的相同面
                                if([lx,rx,ly,z,ry,&resource]() { //判断在y轴上连续的面是否完全相同
                                    for(int i=lx; i<=rx; i++)
                                        if(resource[i][ry+1][z]!=resource[i][ly][z])return 1;
                                        return 0;
                                    }
                            ())break;
                            GPUFace face={{int16_t(chunk.first*16+lx),int16_t(ly-Ydelta),int16_t(chunk.second*16+z)},{uint8_t(rx-lx),uint8_t(ry-ly)},resource[lx][ly][z].first,resource[lx][ly][z].second,facing};
                            if(clear_block.find(resource[lx][ly][z].first)!=clear_block.end())result[1].push_back(face);
                            else result[0].push_back(face);//记录合并后的面
                            for(int i=lx; i<=rx; i++) //将已合并的面标记为空，避免重复合并
                                for(int k=ly; k<=ry; k++)
                                    resource[i][k][z].first=BlockType::air;
                            lx=rx+1;//继续寻找下一个连续面
                        }
                break;
            case Facing::East:
            case Facing::West:
                for(int x=0; x<16; x++)
                    for(int ly=0; ly<128; ly++)
                        for(int lz=0; lz<16;) {
                            if(resource[x][ly][lz].first==BlockType::air) {
                                lz++;    //跳过空方快
                                continue;
                            }
                            int rz=lz;
                            for(; rz+1<16; rz++) //寻找在z轴上连续的相同面
                                if(resource[x][ly][lz]!=resource[x][ly][rz+1])break;
                            int ry=ly;
                            for(; ry+1<128; ry++) //寻找在y轴上连续的相同面
                                if([x,ly,lz,rz,ry,&resource]() { //判断在y轴上连续的面是否完全相同
                                    for(int k=lz; k<=rz; k++)
                                        if(resource[x][ry+1][k]!=resource[x][ly][k])return 1;
                                        return 0;
                                    }
                            ())break;
                            GPUFace face={{int16_t(chunk.first*16+x),int16_t(ly-Ydelta),int16_t(chunk.second*16+lz)},{uint8_t(rz-lz),uint8_t(ry-ly)},resource[x][ly][lz].first,resource[x][ly][lz].second,facing};
                            if(clear_block.find(resource[x][ly][lz].first)!=clear_block.end())result[1].push_back(face);
                            else result[0].push_back(face);//记录合并后的面
                            for(int k=ly; k<=ry; k++) //将已合并的面标记为空，避免重复合并
                                for(int i=lz; i<=rz; i++)
                                    resource[x][k][i].first=BlockType::air;
                            lz=rz+1;//继续寻找下一个连续面
                        }
        }
    }
    void merge_faces(pair<int,int>chunk) { //面合并算法
        array<vector<GPUFace>,3>result;
        auto ck=move(chunks[chunk]);
        for(Facing facing:{
            Facing::Down,Facing::Up,Facing::North,Facing::South,Facing::West,Facing::East
        }) {
            vector<vector<vector<Block>>>faces(16,vector<vector<Block>>(128,vector<Block>(16,{BlockType::air,0})));
            for(int x=0; x<16; x++) //寻找未被遮挡的面并记录方块ID到faces中
                for(int y=0; y<128; y++)
                    for(int z=0; z<16; z++)
                        for(Facing facing:{
                            Facing::Down,Facing::Up,Facing::North,Facing::South,Facing::West,Facing::East
                        })
                            if([&]()->bool{//判断面是否未被遮挡
                                if(ck[x][y][z].first==BlockType::air)return 0;
                                if(contains(instance_block,ck[x][y][z].first)) {
                                    if(facing==Facing::Down)
                                        result[2].push_back({int16_t(chunk.first*16+x),int16_t(y-Ydelta),int16_t(chunk.second*16+z),0,0,ck[x][y][z].first,ck[x][y][z].second,facing});
                                        return 0;
                                }
                                switch(facing) {
                                    case Facing::Down:
                                        if(y>0)if(clear_block.find(ck[x][y-1][z].first)==clear_block.end())return 0;
                                            break;
                                    case Facing::Up:
                                        if(y<127)if(clear_block.find(ck[x][y+1][z].first)==clear_block.end())return 0;
                                        break;
                                    case Facing::North:
                                        if(z>0)if(clear_block.find(ck[x][y][z-1].first)==clear_block.end())return 0;
                                        break;
                                    case Facing::South:
                                        if(z<15)if(clear_block.find(ck[x][y][z+1].first)==clear_block.end())return 0;
                                        break;
                                    case Facing::West:
                                        if(x>0)if(clear_block.find(ck[x-1][y][z].first)==clear_block.end())return 0;
                                        break;
                                    case Facing::East:
                                        if(x<15)if(clear_block.find(ck[x+1][y][z].first)==clear_block.end())return 0;
                                        break;

                                }
                                return 1;//未被遮挡
                                }())faces[x][y][z]=chunks[chunk][x][y][z];
            Merge(chunk,faces,facing,result);
        }
        lock_guard<mutex>lock(changing);
        faces[chunk].swap(result);
        calculated.insert(chunk);
    }
    void auto_cache_faces() {
        while(1) {
            unordered_set<pair<int,int>>unnamed;
            bool cached=0;
            while(!cached) {
                cached=1;
                unnamed=calculated;//未被提及，即需要删除的区块坐标集合
                last_player_chunk={floor(player.x/16),floor(player.z/16)};
                for(int i=0; i<=render_distance&&cached; i++) //以玩家所在区块为中心，按照曼哈顿距离从近到远的顺序计算需要的区块的面
                    for(int j=0; j<2*i+1&&cached; j++)
                        for(int k=-1; k<=1&&cached; k+=2) {
                            calculating_chunk=make_pair(last_player_chunk.first+k*(i-abs(i-j)),last_player_chunk.second+i-j);
                            unnamed.erase(calculating_chunk);
                            if(!contains(calculated,calculating_chunk)) {
                                calculating=1;
                                merge_faces(calculating_chunk);
                                cached=0;
                                lock_guard<mutex>lock2(changing);
                                if(calculating)calculated.insert(calculating_chunk);
                            }
                        }
            }
            for(auto& ck:unnamed) { //删除不再需要的区块
                {
                    lock_guard<mutex>lock2(changing);
                    calculated.erase(ck);
                }
                faces.erase(ck);
            }
            unique_lock<mutex>lock(need_change);
            cv.wait(lock,[this] { return last_player_chunk!=player_chunk;});
        }
    }
public:
    mutex changing;
    unordered_set<pair<int,int>>calculated;//储存已计算过面的区块坐标
    unordered_map<pair<int,int>,array<vector<GPUFace>,3>>faces;//储存区块坐标与面列表的映射
    /// <summary>
    /// 重新计算整个区块的面合并，以在屏幕上显示新方块。
    /// </summary>
    /// <param name="chunk">区块坐标</param>
    void calculate_faces(pair<int,int>chunk) {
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
    void calculate_faces(int x,int z) {
        calculate_faces({floor(x/16.0),floor(z/16.0)});
    }
    void CacheFaces() {
        player_chunk={floor(player.x/16),floor(player.z/16)};
        if(player_chunk!=last_player_chunk) {
            cv.notify_one();
        }
    }
    /// <summary>
    /// 将单个方块添加至面合并结果中，以在屏幕上显示新方块。
    /// </summary>
    void add_calculate_faces(int x,int y,int z) {
        //约定：小接触面=(x,y,z)的面与其接触的大小为1*1的面；
        //大接触面=小接触面所在平面与区块的交集
        //近接触面=(x,y,z)的面所在平面与区块的交集
        if(y<-Ydelta||y>=128-Ydelta)return;
        pair<int,int>chunk={floor(x/16.0),floor(z/16.0)};
        if(calculated.find(chunk)==calculated.end()) {
            calculate_faces(chunk);
            return;
        }
        if(chunk==calculating_chunk) {
            calculating=0;    //将auto_cache_faces的计算标记为无效，使其重新计算
            return;
        }
        vector<vector<Block>>resource[6][2];//储存小接触面，其中resource[face][0]为近小接触面，resource[face][1]为远小接触面
        //初始化resource
        for(int i=0; i<2; i++)
            for(Facing facing=Facing(0); facing<Facing(6); facing++)
                switch(facing) {
                    case Facing::Down:
                    case Facing::Up:
                        resource[int(facing)][i].resize(16,vector<Block>(16,{BlockType::air,0}));
                        break;
                    case Facing::North:
                    case Facing::South:
                        resource[int(facing)][i].resize(16,vector<Block>(128,{BlockType::air,0}));
                        break;
                    case Facing::West:
                    case Facing::East:
                        resource[int(facing)][i].resize(128,vector<Block>(16,{BlockType::air,0}));
                        break;
                }
        array<vector<GPUFace>,3>result;
        for(int i=0; i<3; i++)result[i].reserve(faces[chunk][i].size());
        for(int i=0; i<2; i++)
            for(auto& j:faces[chunk][i]) { //寻找大接触面，并记录到resource中
                switch(j.face) {
                    case Facing::Down:
                    case Facing::Up: {
                        int k=j.position[1]==y?0:j.position[1]+(j.face==Facing::Up?1:-1)==y?1:-1;
                        if(k==-1) {
                            result[i].push_back(j);//如果接触面不在被修改方块的上下，则该面不受影响，直接加入结果
                            break;
                        }
                        int x=j.position[0]&15,z=j.position[2]&15;//计算相对坐标
                        for(int dx=0; dx<=j.delta[0]; dx++)
                            for(int dz=0; dz<=j.delta[1]; dz++)
                                resource[int(j.face)][k][x+dx][z+dz]={j.id,j.sv};
                        break;
                    }
                    case Facing::North:
                    case Facing::South: {
                        int k=j.position[2]==z?0:j.position[2]+(j.face==Facing::South?1:-1)==z?1:-1;
                        if(k==-1) {
                            result[i].push_back(j);//如果接触面不在被修改方块的南北，则该面不受影响，直接加入结果
                            break;
                        }
                        int x=j.position[0]&15,y=j.position[1]+Ydelta;//计算相对坐标
                        for(int dx=0; dx<=j.delta[0]; dx++)
                            for(int dy=0; dy<=j.delta[1]; dy++)
                                resource[int(j.face)][k][x+dx][y+dy]={j.id,j.sv};
                        break;
                    }
                    case Facing::West:
                    case Facing::East: {
                        int k=j.position[0]==x?0:j.position[0]+(j.face==Facing::East?1:-1)==x?1:-1;
                        if(k==-1) {
                            result[i].push_back(j);//如果接触面不在被修改方块的东西，则该面不受影响，直接加入结果
                            break;
                        }
                        int y=j.position[1]+Ydelta,z=j.position[2]&15;//计算相对坐标
                        for(int dz=0; dz<=j.delta[0]; dz++)
                            for(int dy=0; dy<=j.delta[1]; dy++)
                                resource[int(j.face)][k][y+dy][z+dz]={j.id,j.sv};
                        break;
                    }
                }

            }
        for(auto& i:faces[chunk][2])
            if(i.position[0]!=x||i.position[1]!=y||i.position[2]!=z)result[2].push_back(i);

        auto ck=move(chunks[chunk]);
        for(Facing facing=Facing(0); facing<Facing(6); facing++) { //更新小接触面
            switch(facing) {
                case Facing::Down:
                case Facing::Up: {
                    Block this_block=ck[x&15][y+Ydelta][z&15];
                    if(contains(instance_block,this_block.first)) {
                        if(facing==Facing::Down)//添加该实例方块
                            result[2].push_back({int16_t(x),int16_t(y),int16_t(z),0,0,this_block.first,this_block.second,facing});
                        resource[int(facing)][0][x&15][z&15]={BlockType::air,0};
                    }
                    else resource[int(facing)][0][x&15][z&15]=this_block;
                    int k=facing==Facing::Up?-1:1;
                    bool this_is_clear=contains(clear_block,this_block.first);//近小接触面是否为透明方块
                    if(0<=y+Ydelta-k&&y+Ydelta-k<128)
                        if(!contains(clear_block,ck[x&15][y+Ydelta-k][z&15].first))
                            resource[int(facing)][0][x&15][z&15]={BlockType::air,0}; //删去被遮挡的近小接触面
                    if(!this_is_clear)
                        resource[int(facing)][1][x&15][z&15]={BlockType::air,0}; //删去被遮挡的远小接触面
                    else if(0<=y+Ydelta+k&&y+Ydelta+k<128)
                        if(!contains(instance_block,ck[x&15][y+Ydelta+k][z&15].first))
                            resource[int(facing)][1][x&15][z&15]=ck[x&15][y+Ydelta+k][z&15];//添加未被遮挡的远小接触面
                    merge(chunk,resource[int(facing)][0],facing,y,result);
                    merge(chunk,resource[int(facing)][1],facing,y+k,result);
                    break;
                }
                case Facing::North:
                case Facing::South: {
                    Block this_block=ck[x&15][y+Ydelta][z&15];
                    if(contains(instance_block,this_block.first))resource[int(facing)][0][x&15][y+Ydelta]={BlockType::air,0};
                    else resource[int(facing)][0][x&15][y+Ydelta]=this_block;
                    int k=facing==Facing::South?-1:1;
                    bool this_is_clear=contains(clear_block,this_block.first);//近小接触面是否为透明方块
                    if(floor((z-k)/16.0)==chunk.second)
                        if(!contains(clear_block,ck[x&15][y+Ydelta][(z-k)&15].first))
                            resource[int(facing)][0][x&15][y+Ydelta]={BlockType::air,0}; //删去被遮挡的近小接触面
                    if(!this_is_clear)
                        resource[int(facing)][1][x&15][y+Ydelta]={BlockType::air,0}; //删去被遮挡的远小接触面
                    else if(floor((z+k)/16.0)==chunk.second)
                        if(!contains(instance_block,ck[x&15][y+Ydelta][(z+k)&15].first))
                            resource[int(facing)][1][x&15][y+Ydelta]=ck[x&15][y+Ydelta][(z+k)&15];//添加未被遮挡的远小接触面
                    merge(chunk,resource[int(facing)][0],facing,z,result);
                    merge(chunk,resource[int(facing)][1],facing,z+k,result);
                    break;
                }
                case Facing::West:
                case Facing::East: {
                    Block this_block=ck[x&15][y+Ydelta][z&15];
                    if(contains(instance_block,this_block.first))resource[int(facing)][0][y+Ydelta][z&15]={BlockType::air,0};
                    else resource[int(facing)][0][y+Ydelta][z&15]=this_block;
                    int k=facing==Facing::East?-1:1;
                    bool this_is_clear=contains(clear_block,this_block.first);//近小接触面是否为透明方块
                    if(floor((x-k)/16.0)==chunk.first)
                        if(!contains(clear_block,ck[(x-k)&15][y+Ydelta][z&15].first))
                            resource[int(facing)][0][y+Ydelta][z&15]={BlockType::air,0}; //删去被遮挡的近小接触面
                    if(!this_is_clear)
                        resource[int(facing)][1][y+Ydelta][z&15]={BlockType::air,0}; //删去被遮挡的远小接触面
                    else if(floor((x+k)/16.0)==chunk.first)
                        if(!contains(instance_block,ck[(x+k)&15][y+Ydelta][z&15].first))
                            resource[int(facing)][1][y+Ydelta][z&15]=ck[(x+k)&15][y+Ydelta][z&15];//添加未被遮挡的远小接触面
                    merge(chunk,resource[int(facing)][0],facing,x,result);
                    merge(chunk,resource[int(facing)][1],facing,x+k,result);
                    break;
                }
            }
        }
        lock_guard<mutex>lock(changing);
        faces[chunk].swap(result);
    }
    faces_struct():last_player_chunk{floor(player.x/16),floor(player.z/16)} {
#ifndef NO_RENDER
        thread cache_thread(&faces_struct::auto_cache_faces,this);
        cache_thread.detach();
#endif
    }
};inline faces_struct ChunksFaces;
/// <summary>
/// 在指定的绝对坐标位置写入一个方块
/// </summary>
/// <param name="x">目标位置的 x 坐标</param>
/// <param name="y">目标位置的 y 坐标。范围[-20, 107]</param>
/// <param name="z">目标位置的 z 坐标</param>
/// <param name="block">要写入的位置的方块数据</param>
/// <param name="cal">默认为true。表示写入后是否将该方块添加至面合并结果中，以在屏幕上显示新方块（有一定性能损耗）。
/// 如果选择false，则需要手动调用ChunksFaces.add_calculate_faces(x,y,z)来将单个方块添加至面合并结果中，或使用ChunksFaces.calculate_faces来重新计算整个区块的面合并，才能在屏幕上显示新方块。
/// 选择false可以在需要写入大量方块时提高性能，但可能会导致屏幕上显示的方块与实际数据不一致，直到调用add_calculate_faces或calculate_faces为止。
/// </param>
inline void chunks_struct::write(int x,int y,int z,Block block,bool cal=1) {
    if(y<-Ydelta||y>=128-Ydelta)return;
    {
        lock_guard<shared_mutex>write(protect_chunk);
        cache_chunk(x,z);
        chunk.second[x&15][y+Ydelta][z&15]=block;
        changed=1;
    }
    if(cal)ChunksFaces.add_calculate_faces(x,y,z);//calculate_faces(x,z)
}
bool is_int(float a) {
    return abs(int(a)-a)==0;    //是整数
}
/// <summary>
/// 获取鼠标指向的方块坐标。如果指向空方块且未开启安全放置模式，则返回空值
/// </summary>
/// <param name="pos">玩家位置</param>
/// <param name="direct">视线方向</param>
/// <param name="set">是否为放置模式（放置模式下会往回一格到最后一个空方块）</param>
/// <param name="safe_set">是否为安全放置模式。安全放置模式下，当指向空方块时，返回沿视线较近空方块的坐标</param>
/// <returns></returns>
optional<ivec3>point_block(vec3 pos,vec3 direct,bool set=0,bool safe_set=1) {
    vec3 xyz={pos.x,pos.y,pos.z};
    float safe[3];//用于储存放置模式下指向空方块时返回的坐标
    int axis;
    for(int k=1; k<=30; k++) {//触控距离为30个方块
        float dis=FLT_MAX;
        for(int i=0; i<=2; i++) {//寻找离下一个整数点（xyz至少有一个是整数）最近的距离，存在dis中
            if(direct[i]==0)continue;
            float derta=((direct[i]>0?ceil(xyz[i])+is_int(xyz[i]):(floor(xyz[i])-is_int(xyz[i])))-xyz[i])/direct[i];
            if(abs(derta)<abs(dis)) {
                dis=derta;
                axis=i;
            }
        }
        float XYZ[3];
        for(int i=0; i<=2; i++) {
            if(axis==i)xyz[i]=direct[i]>0?ceil(xyz[i])+is_int(xyz[i]):(floor(xyz[i])-is_int(xyz[i]));//将xyz中沿视线方向的坐标移至下一个整数点
            else xyz[i]+=dis*direct[i];//移至下一个整数点
            XYZ[i]=xyz[i];
            if(is_int(XYZ[i])&&direct[i]<0)XYZ[i]--;
            if(k==5)safe[i]=XYZ[i];
        }
        if(chunks(floor(XYZ[0]),floor(XYZ[1]),floor(XYZ[2])).first!=BlockType::air) {//不是空方块
            if(set)//如果是放置模式，就要往回一格到最后一个空方块
                for(int i=0; i<=2; i++) {
                    xyz[i]-=dis*direct[i];
                    XYZ[i]=xyz[i];
                    if(is_int(xyz[i])&&direct[i]<0)XYZ[i]--;
                }
            return ivec3{int(floor(XYZ[0])),int(floor(XYZ[1])),int(floor(XYZ[2]))};
        }
    }//以下为指向空气的情况
    if(set&&safe_set)//如果是安全放置模式，则返回沿视线较近的不受身体阻挡的空方块的坐标
        return ivec3{int(floor(safe[0])),int(floor(safe[1])),int(floor(safe[2]))};
    else return nullopt;//否则返回空值
}
/*vec3 pos_delta(vec3 pos,int facing) {
    switch(facing) {
    case 0:
        return vec3(pos.x+0.3,pos.y,pos.z-0.3);//东北
    case 1:
        return vec3(pos.x-0.3,pos.y,pos.z-0.3);//西北
    case 2:
        return vec3(pos.x-0.3,pos.y,pos.z+0.3);//西南
    case 3:
        return vec3(pos.x+0.3,pos.y,pos.z+0.3);//东南
    }
}*/
bool contact(vec3 pos,Facing facing) {
    switch(facing) {
        case Facing::North:
        case Facing::South:
            for(int i=0;i<4;i++){
                if(i%2&&is_int(pos.x+0.3))continue;//贴墙不算接触进墙
                if(i/2&&is_int(pos.y+1.8))continue;
                if(chunks(vec3(pos.x+((i%2)?0.3:-0.3),pos.y+(i/2)*1.8,pos.z+(facing==Facing::South?0.3:-0.3))).first!=BlockType::air)
                    return 1;
            }
            return 0;
        case Facing::West:
        case Facing::East:
            for(int i=0;i<4;i++){
                if(i%2&&is_int(pos.z+0.3))continue;
                if(i/2&&is_int(pos.y+1.8))continue;
                if(chunks(vec3(pos.x+(facing==Facing::East?0.3:-0.3),pos.y+(i/2)*1.8,pos.z+((i%2)?0.3:-0.3))).first!=BlockType::air)
                    return 1;
            }
            return 0;
    }
}
bool contact(vec3 pos,bool sneaking=0) {
    unordered_set<ivec3>blocks;
    for(int i=0;i<4;i++){
        vec3 position=vec3(pos.x+((i/2)?0.3:-0.3),pos.y,pos.z+((i%2)?0.3:-0.3));
        if(sneaking){
            blocks.insert(position);
            if(is_int(position.x)&&!(i/2))blocks.insert(position+vec3{-1,0,0});//贴边也算接触
            if(is_int(position.z)&&!(i%2))blocks.insert(position+vec3{0,0,-1});
        }
        else{
            if((i/2)&&is_int(position.x))continue;
            if((i%2)&&is_int(position.z))continue;
            blocks.insert(position);
        }
    }
    for(const auto& i:blocks)if(chunks(i).first!=BlockType::air)return 1;
    return 0;
}
int sign(float x){
    if(x==0)return 0;
    return signbit(x)?-1:1;
}
void control() {
    vec3 direct=player.direction;
    direct.y=0;//只考虑水平面上的方向

    //direct归一化
    float len=distance(direct[0],direct[2]);
    if(len>0) {
        direct[0]/=len;
        direct[2]/=len;
    }
    bool hover=1;//是否滞空
    if(player.space_pressing)
        if(player.mode==gamemode::creative)player.position+=vec3(0,1,0)*SPEED;//向上移动
    if(player.control_pressing) {
        if(player.mode==gamemode::creative)player.position+=vec3(0,-1,0)*SPEED;//向下移动
        else { //向下回到地面
            float y=floor(player.y);
            while(1) {
                if(y<-Ydelta)break;
                if(contact({player.x,y,player.z})) {
                    y++;
                    player.y=y;
                    break;
                }
                y--;
            }
            hover=0;//
        }
    }
    if(player.mode==gamemode::visitor) {
        if(vec3 pos=player.position+vec3{0,1.8,0};is_int(pos.y)?0:contact(pos)){ hover=0;player.y=floor(player.y+1.8)-1.8; }
        if(contact(player.position+vec3(0,-is_int(player.y),0))){ hover=0;player.y=ceil(player.y); }

        if(!hover&&player.vy<0)player.vy=0;
        else {
            float dy=player.vy/FPS.get();
            if(abs(dy)>1)dy=sign(dy);//防止穿透
            player.y+=dy;
            player.vy-=32.0/FPS.get();
            player.vy*=0.99;
            //player.vy=-0.1;
        }

        if(vec3 pos=player.position+vec3{0,1.8,0};is_int(pos.y)?0:contact(pos)){ hover=0;player.y=floor(player.y+1.8)-1.8; }
        if(contact(player.position+vec3(0,-is_int(player.y),0))){ hover=0;player.y=ceil(player.y); }
    }
    vec3 delta;
    if(player.a_pressing)delta+=vec3(direct[2],0,-direct[0])*SPEED;//向左移动
    if(player.d_pressing)delta+=vec3(-direct[2],0,direct[0])*SPEED;//向右移动
    if(player.w_pressing)delta+=vec3(direct[0],0,direct[2])*SPEED;//向前移动
    if(player.s_pressing)delta+=vec3(-direct[0],0,-direct[2])*SPEED;//向后移动
    if(player.mode==gamemode::creative)player.position+=delta;
    else {
        bool landed;
        if(delta.x!=0){
            if(player.control_pressing)landed=contact(player.position+vec3(0,-is_int(player.y),0),1);
            player.x+=delta.x;
            if(contact(player.position,delta.x>0?Facing::East:Facing::West)) {//触墙反弹
                if(delta.x>0)player.x=floor(player.x+0.3)-0.3;
                else player.x=ceil(player.x-0.3)+0.3;
            }
            else if(player.control_pressing&&landed)//潜行
                if(contact(player.position+vec3(0,-is_int(player.y),0),1)){
                    if(delta.x>0)player.x=floor(player.x-0.3)+0.3;
                    else player.x=ceil(player.x+0.3)-0.3;
                }
        }
        if(delta.z!=0){
            if(player.control_pressing)landed=contact(player.position+vec3(0,-is_int(player.y),0),1);
            player.z+=delta.z;
            if(contact(player.position,delta.z>0?Facing::South:Facing::North)) {
                if(delta.z>0)player.z=floor(player.z+0.3)-0.3;
                else player.z=ceil(player.z-0.3)+0.3;
            }
            else if(player.control_pressing&&landed)
                if(contact(player.position+vec3(0,-is_int(player.y),0),1)){
                    if(delta.z>0)player.z=floor(player.z-0.3)+0.3;
                    else player.z=ceil(player.z+0.3)-0.3;
                }
        }
    }
    if(stage.world.nevigating)
        if(player.position==ivec3(stage.world.route[stage.world.route.size()-1]))
            stage.world.nevigating=0;
}