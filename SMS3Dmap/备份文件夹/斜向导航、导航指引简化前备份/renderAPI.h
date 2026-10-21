#pragma once
//#include"esUtil.h"
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl32.h>
#include <vector>
#include <string>
#include<system_error>
#include<filesystem>
#include<unordered_set>
#include<fstream>
#include <functional>
#include"world_data.h"

#define STB_IMAGE_IMPLEMENTATION

#include "stb_image.h"
#include"NAVIGATION.h"
#include "smol-atlas.h"
//#include"test.h"

#include<iostream>
//#define GBK UTF_8
using namespace std;
namespace fs=filesystem;
void set_text_input(string text,Encoding encoding=default_font);//手动设置输入文本，会自动同步更新系统输入流与stage.input.content
void start_text_input(string* content=nullptr);//将输入结果绑定至content指针，开始输入模式
void clear_text_input();//清空绑定的文本与系统输入流
void end_text_input(bool clear=false);//解绑content指针，结束输入。clear表示是否在解绑前清空文本
extern EGLNativeWindowType nativeWindow;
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
#ifdef __ANDROID__
    // 从 assets 加载
    return loadTextAsset(("shader/"+filename).c_str());
#else
    ifstream file(fs::path("shader")/fs::path(filename));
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
        MVP=MVP_matrix(fovy/180*M_PI,aspect,0.05,View_distance,vec3(0,0,0),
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

class Face_3D_renderer{
private:
    int texture_width;
    const int pad=0;//纹理间距
    GLuint program;// OpenGL程序对象句柄，用于管理着色器程序
    GLuint textureId;// 纹理对象ID
    GLint MVP_loc;//MVP矩阵uniform位置
    GLint number_loc;//每个面的小格数量uniform位置
    GLint texture_width_loc;//纹理宽度uniform位置
    GLint mode_loc;//渲染模式
    GLint pad_loc;
    GLuint VAO;
    GLuint VBO=0;
    vector<GPUFace> m_batchOpaque,m_batchTransparent,m_batchInstance;

    vector<uint8_t> merge_textures(){
        using namespace fs;
        texture_width=(96+pad*12)*(int(BlockType::COUNT)-1);
        vector<uint8_t> result(texture_width*(16+pad*2)*4);//返回时会自动优化为move
        for(BlockType i=BlockType(1); i<BlockType::COUNT; i++){
            int width,height,channels;
            string Path=(path("textures")/path(to_str(i)+".png")).string();
#ifdef __ANDROID__
            uint8_t* data;
            try{
                vector<uint8_t>pngData=loadAsset(Path.c_str());
                data=stbi_load_from_memory(pngData.data(),pngData.size(),&width,&height,&channels,4);
            }
            catch(exception& e){
                data=nullptr;
            }
#else
            uint8_t* data=stbi_load(Path.c_str(),&width,&height,&channels,4);
#endif
            int start=(texture_width*pad+(96+pad*12)*(int(i)-1)+pad)*4;
            auto Pos=[&](int row/*范围1~16*/,int col/*范围1~96*/){
                return start+(texture_width*(row-1)+col-1+(col-1)/16*pad*2)*4;
            };
            if(!data){ //纹理缺失时用黑紫色（Minecraft缺失纹理的经典配色）填充
                for(int j=0; j<6; j++)
                    for(int r=1; r<=16; r++)
                        for(int c=1; c<=16; c++){
                            int pos=Pos(r,c+16*j);
                            bool y=(r<=8)^(c<=8);
                            result[pos]=y?0:255;
                            result[pos+1]=y?0:0;
                            result[pos+2]=y?0:255;
                            result[pos+3]=y?255:255;
                        }
            }
            else{
                if(width!=96||height!=16)throw runtime_error("错误：纹理尺寸不正确，必须为96x16");
                for(int row=1; row<=16; row++)
                    for(int col=1; col<=96; col+=16)
                        memcpy(&result[Pos(row,col)],data+((row-1)*96+col-1)*4,16*4);
                stbi_image_free(data);
            }
        }
        //LOGI("debug_sign %d",result[9412]);
        return result;
    }

    GLuint LoadTexture(const char* filename){ //加载纹理
        GLuint textureId;
        auto data=merge_textures();
        //TextureIndex=GenTexture(userData.program,userData.textureId,TextureLoc,"textureSampler");
        // 生成纹理对象
        glGenTextures(1,&textureId);
        glBindTexture(GL_TEXTURE_2D,textureId);

        // 设置纹理参数
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR); // 缩小使用三线性过滤
        //glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST); // 使用最近邻滤波，保持像素风格
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST); // 放大时也使用最近邻，保持清晰
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);//水平边界处理：边缘像素扩展
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);//垂直边界处理：边缘像素扩展
        //glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_LOD_BIAS, -0.5f); // 负值倾向于使用更高分辨率的Mipmap

        // 上传纹理数据
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,texture_width,16+pad*2,0,GL_RGBA,GL_UNSIGNED_BYTE,
            data.data());
        glGenerateMipmap(GL_TEXTURE_2D);//生成mipmap链

        return textureId;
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

public:
    int init()// 初始化函数：创建着色器程序并设置渲染状态
    {
        CreateProgram(program,"3DFace.vert","3DFace.frag");
        // 获取uniform位置
        MVP_loc=GetUniformLocation(program,"MVP");
        number_loc=GetUniformLocation(program,"number");
        texture_width_loc=GetUniformLocation(program,"texture_width");
        mode_loc=GetUniformLocation(program,"mode");
        pad_loc=GetUniformLocation(program,"pad");

        // 加载纹理
        textureId=LoadTexture("textures.png");
        if(textureId==0)throw runtime_error("纹理加载失败");

        /// 创建VAO和VBO
        glGenVertexArrays(1,&VAO);
        glGenBuffers(1,&VBO);

        // 绑定VAO并设置顶点属性（这些设置将被VAO记住）
        glBindVertexArray(VAO);
        glBindBuffer(GL_ARRAY_BUFFER,VBO);

        VertexAttribIPointer(0,3,GL_SHORT,sizeof(GPUFace),offsetof(GPUFace,position));
        VertexAttribIPointer(1,2,GL_UNSIGNED_BYTE,sizeof(GPUFace),offsetof(GPUFace,delta));
        VertexAttribIPointer(2,1,GL_UNSIGNED_SHORT,sizeof(GPUFace),offsetof(GPUFace,id));
        VertexAttribIPointer(3,1,GL_UNSIGNED_BYTE,sizeof(GPUFace),offsetof(GPUFace,sv));
        VertexAttribIPointer(4,1,GL_UNSIGNED_BYTE,sizeof(GPUFace),offsetof(GPUFace,face));

        glBindBuffer(GL_ARRAY_BUFFER,0);

        // 解绑VAO（可选，但推荐）
        glBindVertexArray(0);


        return GL_TRUE;
    }

    void draw()// 绘制函数：每帧执行
    {
        glEnable(GL_CULL_FACE);

        glUseProgram(program);  // 激活已链接的着色器程序

        // 绑定VAO（包含了VBO/EBO设置和顶点属性配置）
        glBindVertexArray(VAO);

        mat4 mvp=MVP_matrix();//获取MVP矩阵
        glUniformMatrix4fv(MVP_loc,1,GL_FALSE,mvp.data());//传递MVP矩阵到着色器
        auto frustumPlanes=ExtractFrustumPlanes(mvp);//获取视锥体六个面的解析式

        // 绑定纹理
        glActiveTexture(GL_TEXTURE0);//指定激活纹理单元0
        glBindTexture(GL_TEXTURE_2D,textureId);
        glUniform1i(texture_width_loc,texture_width); // 传递纹理宽度到着色器
        // 设置纹理采样器uniform
        GLint textureLoc=GetUniformLocation(program,"textureSampler");
        glUniform1i(textureLoc,0);  // 使用纹理单元0

        ChunksFaces.CacheFaces();  // 更新面缓存（如果需要）

        unordered_map<ivec2,bool> visible;
        size_t totalOpaque=0,totalTransparent=0,totalInstance=0;
        {
            lock_guard<mutex> lock(ChunksFaces.changing);
            for(const auto& chunk_coord:ChunksFaces.calculated){
                if(!(visible[chunk_coord]=IsChunkVisible(chunk_coord,frustumPlanes)))continue;
                auto it=ChunksFaces.faces.find(chunk_coord);
                if(it==ChunksFaces.faces.end()) continue;

                const auto& faces=it->second;
                totalOpaque+=faces[0].size();
                totalTransparent+=faces[1].size();
                totalInstance+=faces[2].size();
            }
        }
        m_batchOpaque.clear();
        m_batchTransparent.clear();
        m_batchInstance.clear();

        m_batchOpaque.reserve(totalOpaque+totalTransparent);
        m_batchTransparent.reserve(totalTransparent);
        m_batchInstance.reserve(totalInstance);

        {//合并全部方块面
            lock_guard<mutex> lock(ChunksFaces.changing);

            for(const auto& chunk_coord:ChunksFaces.calculated){
                if(!(contains(visible,chunk_coord)?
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
                // 拷贝透明面 (faces[1])
                if(!faces[1].empty()){
                    //使用双Pass策略渲染透明面的不透明部分
                    size_t oldSize=m_batchOpaque.size();
                    m_batchOpaque.resize(oldSize+faces[1].size());
                    memcpy(m_batchOpaque.data()+oldSize,faces[1].data(),
                        faces[1].size()*sizeof(GPUFace));

                    //第二个Pass渲染透明面的半透明部分
                    oldSize=m_batchTransparent.size();
                    m_batchTransparent.resize(oldSize+faces[1].size());
                    memcpy(m_batchTransparent.data()+oldSize,faces[1].data(),
                        faces[1].size()*sizeof(GPUFace));
                }
                // 拷贝实例面 (faces[2])
                if(!faces[2].empty()){
                    size_t oldSize=m_batchInstance.size();
                    m_batchInstance.resize(oldSize+faces[2].size());
                    memcpy(m_batchInstance.data()+oldSize,faces[2].data(),
                        faces[2].size()*sizeof(GPUFace));
                }
            }
        }

        glBindBuffer(GL_ARRAY_BUFFER,VBO);
        glUniform1i(pad_loc,pad);
        if(!m_batchOpaque.empty()){//绘制普通方块
            glBufferData(GL_ARRAY_BUFFER,m_batchOpaque.size()*sizeof(GPUFace),
                m_batchOpaque.data(),GL_DYNAMIC_DRAW);
            glUniform1i(number_loc,1);
            glUniform1i(mode_loc,0);//不透明渲染模式
            glDrawArraysInstanced(GL_TRIANGLE_FAN,0,4,m_batchOpaque.size());
        }

        if(!m_batchInstance.empty()){//绘制实例方块
            glBufferData(GL_ARRAY_BUFFER,m_batchInstance.size()*sizeof(GPUFace),
                m_batchInstance.data(),GL_DYNAMIC_DRAW);
            glUniform1i(number_loc,4);
            glUniform1i(mode_loc,0);
            glDrawArraysInstanced(GL_TRIANGLES,0,144,m_batchInstance.size());
        }

        glDepthMask(GL_FALSE);
        glDisable(GL_CULL_FACE);
        if(!m_batchTransparent.empty()){
            glBufferData(GL_ARRAY_BUFFER,m_batchTransparent.size()*sizeof(GPUFace),
                m_batchTransparent.data(),GL_DYNAMIC_DRAW);
            glUniform1i(number_loc,1);
            glUniform1i(mode_loc,1);//透明渲染模式
            glDrawArraysInstanced(GL_TRIANGLE_FAN,0,4,m_batchTransparent.size());
        }

        glDepthMask(GL_TRUE);

        // 解绑VAO（可选）
        glBindVertexArray(0);
    }

    ~Face_3D_renderer()// 清理函数：释放资源
    {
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
    rounded_rectangle_2D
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
    smol_atlas_t* rect_atlas;
    vector<uint8_t>fontData;//原始字体矢量图数据，供FreeType随时读取

    GLuint program=0;//文字渲染着色器程序
    GLuint textureID=0;//文字图集纹理对象
    GLuint VAO=0,VBO=0;
    GLint window_loc;
    GLint atlas_dim_loc;
    GLint text_color_loc;//文字颜色uniform位置
    GLint scale_loc;

    struct CPUChar{
        union{//字符原点在图集中的位置
            struct{int x,y;};
            ivec2 pos;
        };
        union{//字符像素宽高
            struct{int dx,dy;};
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

    void load_character(char32_t c){
        if(loaded_characters.find(c)!=loaded_characters.end())return;//如果字符已加载，直接返回
        if(FT_Load_Char(face,c,FT_LOAD_DEFAULT))
            throw runtime_error(string("无法加载字形 '")+to_string(c)+"'");
        if(FT_Render_Glyph(face->glyph,FT_RENDER_MODE_SDF))
            throw runtime_error(string("无法渲染 SDF 字形 '")+to_string(c)+"'");
        //接下来添加字形到图集

        //获取字形位图信息
        CPUChar cinfo;
        FT_Bitmap* bitmap=&face->glyph->bitmap;
        cinfo.dim={bitmap->width,bitmap->rows};//获取字形实际像素宽高
        cinfo.bitmap_left=face->glyph->bitmap_left;
        cinfo.bitmap_top=face->glyph->bitmap_top;
        cinfo.advance=face->glyph->advance.x>>6;
        //cout<<"debug_sign 字符："<<utf32_to_utf8(u32string(1,c))<<format(",dim=({},{}),bitmap_left={},advance={}",bitmap->width,cinfo.dy,cinfo.bitmap_top,face->glyph->advance.x>>6)<<endl;
        max_bitmap_top=max(max_bitmap_top,cinfo.bitmap_top);
        min_bitmap_button=min(min_bitmap_button,cinfo.dy-cinfo.bitmap_top);

        smol_atlas_item_t* item=sma_item_add(rect_atlas,cinfo.dim.x+pad*2,cinfo.dim.y+pad*2);
        if(item){//添加成功
            cinfo.x=sma_item_x(item);
            cinfo.y=sma_item_y(item);//矩形左下角坐标
            if(cinfo.y+cinfo.dy+pad*2>atlas_height){
                atlas_height=cinfo.y+cinfo.dy+pad*2;
                texture_atlas.resize(atlas_width*atlas_height);//resize会自动将新元素赋为0
            }
            int pitch=bitmap->pitch;//每行字节数（可能为负，也可能因内存对齐而大于width）
            int stride=abs(pitch);
            uint8_t* buffer=bitmap->buffer;//像素数据指针
            uint8_t* start=(pitch>0)?buffer:buffer-(cinfo.dy-1)*pitch;//指向第一行
            uint8_t* end=start+(cinfo.dy-1)*pitch;//指向最后一行
            cinfo.pos+={pad,pad};//移动至复制目标地址
            //复制字形数据
            for(int dy=0; dy<cinfo.dy; dy++){
                uint8_t* src=end-dy*pitch;//源行数据指针，字形上下反转
                int dest_offset=(cinfo.y+dy)*atlas_width+cinfo.x;//目标行起始地址
                memcpy(&texture_atlas[dest_offset],src,cinfo.dx);//复制整行
            }
            //移动至字形原点
            cinfo.x-=cinfo.bitmap_left;
            cinfo.y+=cinfo.dy-cinfo.bitmap_top;//向上为正
        }
        else{//添加失败
            throw runtime_error(
                "字符数量超过硬件上限\n最大字符数量："+i_s(loaded_characters.size()));
        }
        CPUchars[c]=cinfo;//记录字符的CPU信息
        loaded_characters.insert(c);
        atlas_dirty=1;//标记图集已修改

        if(false){//调试用
            auto f=[&](bool u,bool v){
                ivec2 texture_dpos;
                texture_dpos.x=cinfo.bitmap_left+int(u)*cinfo.dim.x;
                texture_dpos.y=-cinfo.bitmap_top+int(v)*cinfo.dim.y;
                ivec2 Texture_pos=cinfo.pos+texture_dpos;
                return Texture_pos;
            };
            ivec2 start=f(0,0),end=f(1,1);
            //cout<<"debug_sign 字符："<<convert_encoding<string>(u32string(1,c),UTF_32,default_font)<<format(",start=({},{}),end=({},{}),advance={}",start.x,start.y,end.x,end.y,cinfo.advance)<<endl;
            /*for(int i=start.y;i<=end.y;i+=2){
                for(int j=start.x;j<=end.x;j+=2)
                    if(texture_atlas[i*atlas_width+j]>99)cout<<"#  ";
                    else cout<<".  ";
                cout<<'\n';
            }
            cout<<endl;*/
        }

    }

    void update_texture(){
        if(!inited)return;
        //debug();
        glPixelStorei(GL_UNPACK_ALIGNMENT,1);
        glBindTexture(GL_TEXTURE_2D,textureID);
        glTexImage2D(GL_TEXTURE_2D,0,GL_R8,atlas_width,atlas_height,0,
            GL_RED,GL_UNSIGNED_BYTE,texture_atlas.data());
        glBindTexture(GL_TEXTURE_2D,0);
        atlas_dirty=0;
    }

public:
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
        if(!inited){//灭屏重启会重新调用init
            //设置字体
            if(FT_Init_FreeType(&ft))throw runtime_error("无法初始化FreeType库");
#ifdef __ANDROID__
            fontData=loadAsset("freetype/simhei.ttf");
            if(FT_New_Memory_Face(ft,fontData.data(),fontData.size(),0,&face))
                throw runtime_error("无法加载字体");
#else
            if(FT_New_Face(ft,(fs::path("freetype")/fs::path("simhei.ttf")).string().c_str(),0,&face))throw runtime_error("无法加载字体文件");
#endif
            if(FT_Set_Pixel_Sizes(face,0,char_height))throw runtime_error("无法设置像素大小");
            GLint max_texture_size;//硬件支持的最大纹理尺寸
            glGetIntegerv(GL_MAX_TEXTURE_SIZE,&max_texture_size);
            printf("Max texture size: %d\n",max_texture_size);
            atlas_width=max_texture_size;
            //max_glyph_height=atlas_height=face->size->metrics.height>>6;
            atlas_height=face->size->metrics.height>>6;//face->size->metrics.height>>6
            texture_atlas.resize(atlas_width*atlas_height);
            rect_atlas=sma_atlas_create(atlas_width,max_texture_size);
            inited=true;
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

        if(!texture_atlas.empty())update_texture();//灭屏后重建
        else atlas_dirty=true;
    }

    pair<int,u32string> text_prepare(const string& text,int height,Encoding encoding=default_font){
        if(!inited)return {};
        u32string codepoints=convert_encoding<u32string>(text,encoding,UTF_32);
        int sum=0;
        for(char32_t& cp:codepoints){
            load_character(cp);
            sum+=CPUchars[cp].advance;
        }
        float scale=float(height)/(max_bitmap_top-min_bitmap_button);
        sum*=scale;
        return {sum,codepoints};
    }

    int get_text_width(const string& text,int height,Encoding encoding=default_font){
        return text_prepare(text,height,encoding).first;
    }

    float get_char_width(char32_t cp,int height){
        if(!inited)return 0;//未初始化
        load_character(cp);
        float scale=float(height)/(max_bitmap_top-min_bitmap_button);
        return CPUchars[cp].advance*scale;
    }

    int render_text(ivec2 pos,string text,int height,vec4 color,Encoding encoding,int cursor){
        if(!text.size()||!inited)return 0;
        auto [width,codepoints]=text_prepare(text,height,encoding);
        //return width;
        if(atlas_dirty)update_texture();
        float scale=float(height)/(max_bitmap_top-min_bitmap_button);
        vec2 now_pos=vec2(pos)+vec2(-width,height)/2+vec2(0,-scale*max_bitmap_top);//字符原点位置
        vector<GPUChar> instances;
        size_t i=0;int cursor_x=pos.x+width/2;
        for(char32_t cp:codepoints){
            if(i==cursor)cursor_x=now_pos.x;
            GPUChar info;
            auto& Char=CPUchars[cp];
            info.screen_pos=ivec2(now_pos);
            info.texture_pos=Char.pos;
            info.dim=Char.dim;
            info.bitmap_left=Char.bitmap_left;
            info.bitmap_top=Char.bitmap_top;
            instances.push_back(info);
            now_pos.x+=scale*Char.advance;
            i++;
        }if(i==cursor)cursor_x==now_pos.x;//n个字符共有n+1个可能的光标位置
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
        glBlendFunc(GL_ONE_MINUS_DST_COLOR,GL_ZERO);
        l3r.render_3Dlines(pos,{1,1,1,1});
        glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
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
        glBlendFunc(GL_ONE_MINUS_DST_COLOR,GL_ZERO);
        func(pos,{1,1,1,1});
        glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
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
        glBlendFunc(GL_ONE_MINUS_DST_COLOR,GL_ZERO);
        pr.render_3Dpolygon(pos,{1,1,1,1},origin,normal,up);
        glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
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
        glBlendFunc(GL_ONE_MINUS_DST_COLOR,GL_ZERO);
        r2r.render_2D_rectangle(center,dim,{1,1,1,1},{1,1,1,1},thickness);
        glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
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
        glBlendFunc(GL_ONE_MINUS_DST_COLOR,GL_ZERO);
        rr2r.render_2Drounded_rectangle(pos,dim,r,{1,1,1,1},border_color,thickness);
        glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    }
    else rr2r.render_2Drounded_rectangle(pos,dim,r,inside_color,border_color,thickness);
}

void Init(){
    player.init();
    F3r.init();
    tr.init();
    l2r.init();
    l3r.init();
    pr.init();
    rr2r.init();
    r2r.init();

    glEnable(GL_DEPTH_TEST); //启用深度测试，确保正确的遮挡关系
    glEnable(GL_CULL_FACE);//启用面剔除，提升性能（不渲染背面）
    // 启用混合以正确呈现带透明通道的文字纹理
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
#ifdef __ANDROID__
    if(first_run==0){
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
        auto Locations=loadAsset("location.txt");
        ofstream fout(ePath("location.txt"),ios::binary);
        if(!fout)
            throw runtime_error(
                "打开应用专属外部存储路径：\""+ePath("location.txt").string()+"\"失败");
        fout.write((const char*)Locations.data(),Locations.size());

        stage.world.message.close();
        first_run=1;
    }
    region_init.release(3);
    region_inited=true;
#endif
    locations.init();
    stage.world.message.close();
}

void draw_path_polygon(const vector<vec3>& points,const vec4& color,
    const vec3& center,const vec3& axis_x,const vec3& axis_y){
    vec3 x=axis_x;
    vec3 y=axis_y;
    x.normalize();
    y.normalize();
    vec3 normal=cross(x,y);
    normal.normalize();
    vector<vec2> projected;
    projected.reserve(points.size());
    for(const auto& point:points){
        vec3 offset=point-center;
        projected.emplace_back(dot(offset,x),dot(offset,y));
    }
    draw(Primitive::polygon_3D,projected,color,center,normal,y);
}

void draw_path_arrow(const ivec3& pos,const ivec3& next,const vec4& color){
    const vec3 center=vec3(pos)+vec3(0.5,0.5,0.5);
    const vec3 move=vec3(next-pos);
    const vec3 axis_y=-move;
    const vec3 axis_x=abs(move.z)>0?vec3(1,0,0):vec3(0,0,1);

    auto point=[&](const vec2& p){
        return center+axis_x*(p.x-0.5)+axis_y*(p.y-0.5);
    };
    const vector<vector<vec2>> yellow_parts={
        {{0.25,0.75},{0.25,0.5},{0.5,0.5}},
        {{0.5,0.5},{0.75,0.5},{0.75,0.75}},
        {{0.25,0.5},{0.5,0.5},{0.75,0.5},{0.5,0.25}}
    };
    for(const auto& part:yellow_parts){
        vector<vec3> polygon;
        polygon.reserve(part.size());
        for(const auto& p:part)polygon.emplace_back(point(p));
        draw_path_polygon(polygon,color,center,axis_x,axis_y);
    }
}

void draw_path_endpoint(const ivec3& pos,const vec4& color){
    const vec3 center=vec3(pos)+vec3(0.5,0.5,0.5);
    const vector<vec3> polygon={
        vec3(pos)+vec3(0.25,0.5,0.25),
        vec3(pos)+vec3(0.25,0.5,0.75),
        vec3(pos)+vec3(0.75,0.5,0.75),
        vec3(pos)+vec3(0.75,0.5,0.25)
    };
    draw_path_polygon(polygon,color,center,vec3(1,0,0),vec3(0,0,1));
}
/*void draw_core(ivec3 pos,int count=60){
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
void draw_core(const ivec3& pos,const ivec3* previous,const ivec3* next,int count=60){
    if(Distance(player.position-vec3(pos))>64)return;
    count%=120;
    vec4 color=vec4(0.259,0.522,0.957,0.75-abs(count/60.0-1)*0.5);
    //draw(Primitive::polygon_3D,{{0,0},{1,0},{1,1},{1,0},{0,0}},color,{0,0,0},{0,1,0});return;
    if(!next){
        draw_path_endpoint(pos,color);
        return;
    }
    int dx=next->x-pos.x;
    int dy=next->y-pos.y;
    int dz=next->z-pos.z;
    bool horizontal_step=abs(dx)+abs(dz)==1;
    if(!horizontal_step)return;

    if(abs(dy)==1){
        draw_path_arrow(pos,*next,color);
        return;
    }
    if(dy==0){
        draw_path_arrow(pos,*next,color);
    }
}


class ReNavigate{
private:
    mutex mtx;

    void navigate(){
        while(1){
            unique_lock<mutex> lock(mtx);
            cv.wait(lock,[]{return stage.world.navigating; });
            ivec3 pos=player.position;
            while(stage.world.navigating){
                this_thread::sleep_for(chrono::milliseconds(1));
				if(pos!=ivec3(player.position)){//玩家位置发生变化，重新计算路径
                    pos=player.position;
                    auto route=Navigation::NavigateTo(stage.world.destination,100000);
                    if(route.size()){
                        lock_guard<shared_mutex> write(stage.world.protect_route);
                        stage.world.route=move(route);
                    }
                }
            }
        }
    }

public:
    condition_variable cv;

    ReNavigate(){
        thread(&ReNavigate::navigate,this).detach();
    }
}reNavigate;

class Click_UI{
private:
    class UI_struct {
public:
    virtual void Draw() {}
    virtual bool in(ivec2) { return false; }
    virtual void interact() {}
    virtual void out() {}
    virtual bool has_out() const { return false; }
    virtual ~UI_struct() = default;
};

    struct Empty{};
    template<class State=Empty>
    class Lambda_UI : public UI_struct {
    protected:
        State state;                                    // ← State 就是普通数据成员

        function<void(State&)>        m_draw;
        function<bool(State&, ivec2)> m_in;
        function<void(State&)>        m_interact;
        function<void(State&)>        m_out;

    public:
        Lambda_UI(State state,
            function<void(State&)>        draw,
            function<bool(State&, ivec2)> in=[](State&,ivec2){return false;},
            function<void(State&)>        interact={},
            function<void(State&)>        out={})
            :state(move(state))
            ,m_draw(move(draw)),m_in(move(in))
            ,m_interact(move(interact)),m_out(move(out)){}

        void Draw() override          { m_draw(state); }
        bool in(ivec2 p) override     { return m_in(state,p); }
        void interact() override      { m_interact(state); }
        void out() override           { m_out(state); }
        bool has_out() const override { return (bool)m_out; }
    };

    unordered_map<Page,vector<unique_ptr<UI_struct>>> UI;

    template<class UIType=Lambda_UI<Empty>, class... Args>
    UIType& add_ui(Page page, Args&&... args){
        auto p = make_unique<UIType>(forward<Args>(args)...);
        UIType& ref = *p;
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
				shared_lock<shared_mutex> lock(stage.input.protect);//外部写入可能不在同一线程（如Android端）
                return *content;
			}else return *content;
        }
    };*/
    class basic_setting_UI:public UI_struct{//基础设置UI
    private:
        string name;
        void draw_basic(){
            if(draw_border.first)draw(Primitive::lines_2D,{{-window_width/2+pad*2,y+total_height()/2},{window_width/2-pad*2,y+total_height()/2}});
            if(draw_border.second)draw(Primitive::lines_2D,{{-window_width/2+pad*2,y-total_height()/2},{window_width/2-pad*2,y-total_height()/2}});
            draw(Primitive::text_2D,{-window_width/2+pad*2,y},name,height,{0,0,0,1},1,default_font);
        }
        virtual void draw_selection()=0;
    protected:
        int y,x;
        pair<bool,bool>draw_border={true,true};
        function<int()>adjust;
        function<void(size_t&)>when_change;
        size_t selection=0;
        Cubic_Bezier cubic_bezier;//缓动函数
        int start_x;
    public:
        static int total_height(){return height*1.5+pad*2;}
        basic_setting_UI(string name,size_t default_v,function<int()>adjust,function<void(size_t&)>when_change,pair<bool,bool>draw_border={true,true}):
        	name(move(name)),selection(default_v),adjust(move(adjust)),when_change(move(when_change)),draw_border(draw_border){}
        void Draw()override{
            y=adjust();
            draw_basic();
            draw_selection();
        }
    };
        
    class choose_setting_UI:public basic_setting_UI{//开启/关闭型设置UI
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
    	bool in(ivec2 pos)override{return in_rounded_rectangle(pos,{x,y},dx,total_height(),height*0.75);}
        void interact()override{
            //开始缓动
            start_x=x+(selection?1:-1)*height*0.75;
            cubic_bezier.set(Cubic_Bezier::ease_out);
            
            selection=!selection;
            when_change(selection);
        }
		using basic_setting_UI::basic_setting_UI;
    };
    class select_setting_UI:public basic_setting_UI{//带选项的设置UI
    private:
        vector<string>select_str;
        vector<size_t>dx;
        vector<int>individual_x;
        size_t total_dx=0;
        void draw_selection()override{
            for(size_t i=0;i<select_str.size();i++)dx[i]=get_2Dtext_width(select_str[i],height*0.75,default_font)+pad*1.5;
            total_dx=0;for(size_t i:dx)total_dx+=i;
            x=window_width/2-pad*2-total_dx/2;
            draw(Primitive::rounded_rectangle_2D,{x,y},{total_dx,height*1.5},pad,{0.5,0.5,0.5,1},{0.5,0.5,0.5,1});//绘制底框
            ivec2 pos={x-total_dx/2,y}; 
            for(size_t i=0;i<select_str.size();i++){
                individual_x[i]=pos.x+dx[i]/2.0;
                if(i==selection){
                    int box_x=individual_x[i];
                    if(cubic_bezier.easing()){
                        double rate=cubic_bezier.get();
                        box_x=linear_map(rate,0,1,start_x,box_x);
                    }
                    draw(Primitive::rounded_rectangle_2D,ivec2{box_x,y},{dx[i],height*1.5},pad,{0.8,0.8,0.8,1},{0.8,0.8,0.8,1});//绘制选择框
                }
				if(i!=0&&(i<selection||i>selection+1))draw(Primitive::lines_2D,{{pos.x,y+height*0.375},{pos.x,y-height*0.375}},{0.8,0.8,0.8,1});//绘制分割线
                draw(Primitive::text_2D,{individual_x[i],y},select_str[i],height*0.75,{0,0,0,1},0,default_font);
                pos.x+=dx[i];
            }
        }
    public:
        select_setting_UI(string name,size_t default_v,function<int()>adjust,vector<string>s,function<void(size_t&)>when_change,pair<bool,bool>draw_border={true,true}):
            basic_setting_UI(move(name),default_v,adjust,when_change,draw_border),select_str(move(s))
		{dx.resize(select_str.size());individual_x.resize(select_str.size());}
        bool in(ivec2 Pos)override{return in_rounded_rectangle(Pos,{x,y},total_dx,total_height(),pad);}
        void interact()override{
            for(size_t i=0;i<select_str.size();i++)
            	if(contains(pos.x,individual_x[i]-dx[i]/2,individual_x[i]+dx[i]/2)){
                    start_x=individual_x[selection];selection=i;
                    cubic_bezier.set(Cubic_Bezier::ease_out);
                    when_change(selection);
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
#elif defined(__ANDROID__)||defined(mobile_debug)
        pad*=160.0/96;
#endif
        height=pad*3;
        for(auto& i:UI[stage.page])i->Draw();
    }

    bool interact(){//返回是否产生有效交互
        pos=player.ms[0].this_pos;
        auto&Ui=UI[stage.page];
        bool y=false;
        for(int i=Ui.size()-1;i>=0;--i)
            if(Ui[i]->in(pos)){
                Ui[i]->interact();
                return true;
            }else if(Ui[i]->has_out()){Ui[i]->out();y=true;}
        return y;
    }

    Click_UI(){
        
        add_ui(Page::world,Empty{},[&](auto&){
            //帧率显示
            int first_y=window_height/2-pad*2-height/2;
            string FPS_data="FPS："+i_s(FPS.get());
            int FPS_width=get_2Dtext_width(FPS_data,height);
            draw(Primitive::rounded_rectangle_2D,{-window_width/2+pad*2+FPS_width/2,first_y},{FPS_width+pad*2,height+pad*2},pad,{1,1,1,0.5},{0,0,0,1},2);
            draw(Primitive::text_2D,{-window_width/2+pad*2,first_y},FPS_data,height,vec4{0.0,0.0,0.0,1.0},1); //显示FPS

            //坐标显示
            int second_y=window_height/2-pad*5-height*1.5;
            string pos_data="坐标："+i_s(floor(player.x))+","+i_s(floor(player.y))+","+i_s(floor(player.z));
            int pos_width=get_2Dtext_width(pos_data,height);
            draw(Primitive::rounded_rectangle_2D,ivec2{-window_width/2+pad*2+pos_width/2,second_y},{pos_width+pad*2,height+pad*2},pad,{1,1,1,0.5},{0,0,0,1},2);
            draw(Primitive::text_2D,{-window_width/2+pad*2,second_y},
                pos_data,height,vec4{0.0,0.0,0.0,1.0},1); //显示坐标

            if(region_inited){//高亮信息显示
                string information;
                if(stage.world.navigating){
                    information="剩余距离："+i_s(stage.world.route.size())+"m";
                }else{
             	    auto block=point_block(player.position+vec3{0,sight_height,0},player.direction);
              	    if(block)information=to_str(chunks(block->x,block->y,block->z).first);
                }
                if(!information.empty()){
               	    int width=get_2Dtext_width(information,height);
             	    draw(Primitive::rounded_rectangle_2D,{0,stage.input.on?first_y:second_y},{width+pad*2,height+pad*2},pad,{1,1,1,0.5},stage.world.navigating?vec4{0.6,0.6,1,1}/*钴蓝色*/:vec4{0,0,0,1},2);
           		    draw(Primitive::text_2D,ivec2{0,stage.input.on?first_y:second_y},information,height);
                }
            }

            if(player.mode==gamemode::creative){//绘制准心
                draw(Primitive::lines_2D,{pair{-10,0},pair{10,0}},{1,1,1,-1});
                draw(Primitive::lines_2D,{pair{0,-10},pair{0,10}},{1,1,1,-1});
            }
        });
        
        add_ui<Lambda_UI<Position>>(Page::world,Position{},[&](Position& data){//聊天框按钮
            if(!stage.input.on){
                ivec2 &center=data.center={0,window_height/2-(pad*2+height/2)};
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
        },[&](Position&data,ivec2 pos){
            return in_rounded_rectangle(pos,data.center,data.dim.x,data.dim.y,pad);
        },[&](Position&){
            start_text_input(stage.world.chat_text.get());
        });

        add_ui<Lambda_UI<Position>>(Page::world,Position{},[&](Position&data){//搜索框绘制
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
                lock_guard<shared_mutex> write(stage.world.protect_route);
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
            static ivec2 &center=data.center,&dim=data.dim;
            int upstairs_width=get_2Dtext_width("上一层楼",height);
            center={window_width/2-pad*2-upstairs_width/2,window_height/2-pad*9-height*3.5};
            dim={upstairs_width+pad*2,height+pad*2};
            draw(Primitive::rounded_rectangle_2D,center,dim,pad,{1,1,1,0.5},{0,0,0,1},2);
            draw(Primitive::text_2D,center,"上一层楼",height);
        },[&](Position& data,ivec2 pos){
            static ivec2 &center=data.center,&dim=data.dim;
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
            static ivec2 &center=data.center,&dim=data.dim;
            int upstairs_width=get_2Dtext_width("下一层楼",height);
            center={window_width/2-pad*2-upstairs_width/2,window_height/2-pad*12-height*4.5};
            dim={upstairs_width+pad*2,height+pad*2};
            draw(Primitive::rounded_rectangle_2D,center,dim,pad,{1,1,1,0.5},{0,0,0,1},2);
            draw(Primitive::text_2D,center,"下一层楼",height);
        },[&](Position& data,ivec2 pos){
            static ivec2 &center=data.center,&dim=data.dim;
            return contains(pos,center-dim/2,center+dim/2);
        },[&](Position&){
            vec3 pos=player.position; pos.y=floor(pos.y);bool y=false;
            while(pos.y>=-Ydelta&&!contact(pos))pos.y--;
            if(pos.y+1>-Ydelta){y=true;player.position=pos+vec3(0,1,0);}//回到地面
            while(pos.y>=-Ydelta&&contact(pos))pos.y--;
            while(pos.y>=-Ydelta&&!contact(pos))pos.y--;
            pos.y++;
            if(pos.y>-Ydelta){
                player.position=pos;
         	    stage.world.message.set("已下一层楼","提示",{Config::consistent});
          	    stage.world.message.set_consistent_time(0.4);
            }else{
                stage.world.message.set("没有更下的楼层"+(y?string("，已回到当前楼层的地面"):""),y?"提示":"错误",{Config::confirm,Config::consistent});
                stage.world.message.set_consistent_time(3);
            }
        });

        struct TBox:Position{int max_height; };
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
                catch(const runtime_error& e){ stage.world.message.set(e.what(),"指令错误",{Config::confirm,Config::error}); }
                if(!cmd)stage.world.message.set("目前不支持聊天，只支持部分指令，同MC，但省略target参数","提示",{Config::confirm});
                stage.world.chat_text.write("");
            }else{
                start_text_input();//重新唤起输入法
            }
        },[&](TBox&){
            end_text_input(false);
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
            int &max_height=data.max_height=window_height/2-pad*4-height;
            int &indual_height=data.indual_height=pad*3+height*2;
            int &slength=data.slength=window_height/2;
            ivec3& pos_x=data.pos_x,& pos_d=data.pos_d;
            static Input&change_text=data.change_text;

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
						data.id_dx=id_dx;data.name_dx=name_dx;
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
            
        },[&,search_text](Ldata&data,ivec2 pos){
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
                    case 1:locations[last_k].id=text;break;
                    case 2:locations[last_k].name=text;break;
                    case 3:case 4:case 5:{
                        size_t axis=data.change_state-3;
                        locations[last_k].pos[axis]=format_digit(axis,text);
                        break;
                    }
                }
                locations.save();
            };
            if(k!=last_k){
                if(data.change_state&&contains(last_k,0,locations.size()-1)){
                    end_text_input(false);
                    apply();
                }
            }
            if(k<0){//此时k==-1，表示“添加点位”框
                locations.add_to_head();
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
                    lock_guard<shared_mutex> write(stage.world.protect_route);
                    stage.world.route=Navigation::NavigateTo(stage.world.destination);
                    stage.search.message.close();
                    if(stage.world.route.size()){
                        search_text->write("");
                        stage.page=Page::world;
                        stage.world.navigating=1;
                        reNavigate.cv.notify_one();
                    }
                    else{
                        stage.search.message.set("没有找到合适的路径","提示",{Config::confirm});
                    }
                }
                else if(contains(pos.x,data.tp_rx-data.tp_dx,data.tp_rx)){//传送
                    player.position=locations[k].pos;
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
                }else if(data.change_state&&contains(pos.x,-window_width/2+pad*2,-window_width/2+pad*2+data.delete_dx)){//删除点位
                    string id=convert_encoding(locations[k].id,UTF_8);
                    string name=convert_encoding(locations[k].name,UTF_8);
                    stage.search.message.set("是否确认要删除点位："+id+","+name+"？\n该操作不可撤销","警告",{Config::ask,Config::error});
                    data.wait_for_delete=true;data.wait_for_delete_k=k;
                }
            }else if(data.change_state){//编辑状态下切换编辑内容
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

        add_ui<Lambda_UI<Position>>(Page::search,Position{},[&,rdata,search_text](Position&data){//绘制搜索框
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
            }
        });
        
        struct Sdata{//settings_data
            size_t R;
            ivec2 pos;
        };
        add_ui<Lambda_UI<Sdata>>(Page::search,Sdata{},[&](Sdata&data){
            static size_t &R=data.R;
            static ivec2&pos=data.pos;
            R=pad*4;size_t a=pad*2/*边心距*/,r=pad;
            pos={-window_width/2+pad*2+R,-window_height/2+pad*2+R};
            draw(Primitive::rounded_rectangle_2D,pos,{R*2,R*2},R,{1,1,1,0.9},{0,0,0,0.9},2);
            static float bs3=1/sqrt(3.0);//backward for sqrt 3
            static vector<vec2>Vertex={{-1,bs3},{-1,-bs3},{0,-2*bs3},{1,-bs3},{1,bs3},{0,2*bs3}};
            vector<ivec2>vertex(6);for(size_t i=0;i<6;i++)vertex[i]=pos+ivec2(Vertex[i]*a);
            draw(Primitive::polygon_2D,vertex,{0.5,0.5,0.5,1});
            draw(Primitive::rounded_rectangle_2D,pos,{r*2,r*2},r,{1,1,1,1},{1,1,1,1});
        },[&](Sdata& data,ivec2 pos){
            static size_t&R=data.R;
            return in_rounded_rectangle(pos,data.pos,R*2,R*2,R);
        },[](Sdata&){
            stage.page=Page::settings;
        });
		
        
        
        
        
        
        
        
        
        //设置页面
        
        add_ui<Lambda_UI<Rdata>>(Page::settings,Rdata{},[&](Rdata&dara){//绘制"返回"键
            dara.left={-window_width/2+pad*2,window_height/2-pad-height/2+stage.settings.roll_y};
            dara.width=draw(Primitive::text_2D,dara.left,"返回",height,{0,0,0,1},1);
        },[&](Rdata& data,ivec2 pos){
            return contains(pos,data.left-ivec2{0,height/2},data.left+ivec2(data.width,height/2));
        },[&](Rdata&){
            stage.page=Page::search;
            stage.settings.message.close();
        });
        
        struct pos_with_select:Position{int selecting=0;};
        add_ui<Lambda_UI<pos_with_select>>(Page::settings,pos_with_select{},[&](pos_with_select&data){//绘制分享点位键
            static ivec2 &center=data.center,&dim=data.dim;
            static int&selecting=data.selecting;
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
                                text+=format("{} {} {} {} {}",
                                	locations[i].id,locations[i].name,
                                    locations[i].x,locations[i].y,locations[i].z);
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
                            }else stage.settings.message.set("复制location.txt至剪切板失败","错误",{Config::confirm,Config::error});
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
        
        struct lloc_struct:pos_with_select{vector<fs::path>paths;vector<Location>new_locations;};//load_locations_struct
        add_ui<Lambda_UI<lloc_struct>>(Page::settings,lloc_struct{},[&](lloc_struct& data){//绘制导入点位键
            static ivec2 &center=data.center,&dim=data.dim;
            static int&selecting=data.selecting;
            static auto&paths=data.paths;
            static auto&new_locations=data.new_locations;
            center={window_width/4,window_height/2-pad*3-height*1.5+stage.settings.roll_y};
            int width=get_2Dtext_width("导入点位",height);
            dim={width+pad*2,height+pad*2};
            draw(Primitive::rounded_rectangle_2D,center,dim,pad,{1,1,1,1},{0,0,0,1},2);
            draw(Primitive::text_2D,center,"导入点位",height,{0,0,0,1});
            static auto read_files=[](stringstream&stream,const vector<fs::path>&paths,Encoding encoding=UTF_8){
                for(size_t i=0;i<paths.size();++i){
                    ifstream in(paths[i],ios::binary);
                    if(!in)throw runtime_error("无法打开输入文件: "+paths[i].string());
                    ostringstream oss;oss<<in.rdbuf();   // 一次性读入
                    if(in.bad())throw runtime_error("读取文件时发生错误: "+paths[i].string());// 检查读取过程中是否发生错误（rdbuf 复制不会设置 failbit，需手动检查）
                    stream<<convert_encoding(oss.str(),encoding,UTF_8);// 将整个文件内容转换编码后复制到输出流
                }
            };
            static auto stream_to_locations=[](stringstream& stream){
                //将点位从纯文本转换到Location
                new_locations.clear();Location location;
                while(stream>>location.x>>location.y>>location.z
                            >>location.id>>location.name)
                    new_locations.push_back(location);

                //添加点位，去重
                auto src_set=locations.get_src_set();
                for(const auto&loc:new_locations)
                    if(src_set.insert(loc).second)   // insert 返回 {iterator, bool}，true 表示原本不存在
                        locations.push_back(loc);

                locations.save();
                //locations.clear_search();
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
                                for(const auto&path:paths)
									if(path.extension().string()==".txt")
                                    	avail.push_back(move(path));
                                if(avail.empty()){
                                    stage.settings.message.set("识别到剪切板中为文件，但其中没有.txt格式的文件。请重新复制文件或纯文本","错误",{Config::error,Config::confirm});
                                	selecting=0;break;
                                }
                                read_files(locations_stream,avail);
                            }
#endif
                            if(locations_stream.rdbuf()->view().empty())locations_stream<<getTextFromClipboard();//尝试从剪切板读取文本
                            if(locations_stream.rdbuf()->view().empty()){
                                stage.settings.message.set("剪切板为空","！",{Config::error,Config::confirm});
                                selecting=0;break;
                            }
                            size_t old_size=locations.size();
                            stream_to_locations(locations_stream);
                            stage.settings.message.set("已成功从剪切板新导入"+i_s(locations.size()-old_size)+"个点位！","提示",{Config::confirm});
                            selecting=0;break;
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
                            size_t old_size=locations.size();
                            stream_to_locations(locations_stream);
                            stage.settings.message.set("已成功新导入"+i_s(locations.size()-old_size)+"个点位！","提示",{Config::confirm});
                            selecting=0;break;
#elif defined(__ANDROID__)
                            importFile();
                            selecting=2;break;
#endif
                        }
                    }
                }
            }else if(selecting==2){//已打开Android端文件选择
#ifdef __ANDROID__
				int state=callAndroid<int>("getImportState");
                switch(state){
                    case 1:break;//正在选择中
                    case 2:{//选择完成
                        string path;paths.clear();
                        while(!(path=callAndroid<string>("getLastImportedPath")).empty()){
                            paths.push_back(path);
                        }
                        stringstream locations_stream;read_files(locations_stream,paths);
                        size_t old_size=locations.size();stream_to_locations(locations_stream);

                        stage.settings.message.set("已成功读取"+i_s(paths.size())+"个文件，新导入"+i_s(locations.size()-old_size)+"个点位！","提示",{Config::confirm,Config::consistent});
                        stage.settings.message.set_consistent_time(2);
                        selecting=0;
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
        },[&](lloc_struct& data,ivec2 pos){
            return in_rounded_rectangle(pos,data.center,data.dx,data.dy,pad);
        },[&](lloc_struct& data){
#ifdef _WIN32
			stage.settings.selection.set({"从剪切板导入","在资源管理器中打开文件"});
#else
			stage.settings.selection.set({"从剪切板导入","从本地文件导入"});
#endif
			data.selecting=1;
        });

		add_ui<choose_setting_UI>(Page::settings,choose_setting_UI{"潜行时回到地面",false,[](){return window_height/2-pad*5-height*2+stage.settings.roll_y-basic_setting_UI::total_height()/2;},
            [](size_t& selection){stage.settings.sneak_to_floor=selection;}});
        add_ui<select_setting_UI>(Page::settings,select_setting_UI{"导航模式",0,[](){return window_height/2-pad*5-height*2+stage.settings.roll_y-basic_setting_UI::total_height()*1.5;},{"默认","避雨","遮阳"},
            [](size_t& selection){
            if(selection>0)stage.settings.message.set("由于避雨与遮阳功能尚未实现，当前仅支持默认导航模式，其他模式暂无效果。预告：\n避雨模式：雨竖直落下，裸露区与靠近裸露区会赋予极高权重\n遮阳模式：按当前太阳位置与角度计算裸露区并赋予高权重","提示",{Config::confirm});
        },{false,true}});
        add_ui<choose_setting_UI>(Page::settings,choose_setting_UI{"允许斜向导航",false,[](){return window_height/2-pad*5-height*2+stage.settings.roll_y-basic_setting_UI::total_height()*2.5; },
            [](size_t& selection){stage.settings.allow_diagonal_movement=selection; },{false,true}});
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
		if(elapsed>500){force=false;}//0.5秒后强制显示取消，加上初始的0.5秒共1秒
    }
    else if((elapsed/500)%2)return;//非强制显示时每隔半秒切换亮灭，初始为亮
    int width=max(click_UI.pad/10,1);
    draw(Primitive::rectangle_2D,pos,{width,height},{1,1,1,-1});
}

class Slip_UI{
private:
    struct UI_struct{
        function<void()>draw;
        function<bool(ivec2)>in;
        function<void(ivec2)>interact;
        function<void()>out;

        UI_struct(function<void()> draw,function<bool(ivec2)> in=[](ivec2 pos={}){return false; },
            function<void(ivec2)> interact=[](ivec2 this_pos=player.ms[0].this_pos){return false; },
            function<void()>out=nullptr)
            :draw(draw),in(in),interact(interact),out(out){}
    };

    unordered_map<Page,vector<UI_struct>> UI;
public:
    int& pad=click_UI.pad,height=click_UI.height;
    bool in(ivec2 pos){
        for(auto& ui:UI[stage.page])
            if(ui.in(pos))return true;
        return false;
    }
    void interact(){
        for(auto& ui:UI[stage.page]){
            bool contact=false;
            for(auto& Pos:player.ms)
                if(Pos.second.pressing)
                    if(ui.in(Pos.second.last_pos)){
                        contact=true;
                        ui.interact(Pos.second.this_pos);
                        break;
                    }
            if(ui.out&&!contact)ui.out();
        }
    }

    void Draw(){
        for(auto& i:UI[stage.page])i.draw();
    }

    Slip_UI(){
        vector<UI_struct> world;
#if !defined(_WIN32)||defined(mobile_debug)
        struct Joystick{
            int X,Y,x,y,R,r;
        };
        auto js=make_shared<Joystick>();
        world.emplace_back([&,js](){//虚拟摇杆
            static int& X=js->X,& Y=js->Y,& x=js->x,& y=js->y,& R=js->R,& r=js->r;
            R=pad*8; r=pad*4;
            X=-window_width/2+pad*3+R+r,Y=-window_height/2+pad*3+R+r;
            static bool init=[&,js](){
                x=X; y=Y;
                return true;
            }();
            draw(Primitive::lines_2D,{pair{X-R,Y+R},{X-R,Y-R},{X+R,Y-R},{X+R,Y+R},{X-R,Y+R}},{1,1,1,-1});
            draw(Primitive::rectangle_2D,{x,y},{r*2,r*2},{1,1,1,1},{1,1,1,0.7});
        },[&,js](ivec2 pos){
            int& X=js->X,& Y=js->Y,& R=js->R;
            return contains(pos.x,X-R,X+R)
                &&contains(pos.y,Y-R,Y+R);
        },[&,js](ivec2 pos){
            static int& X=js->X,& Y=js->Y,& x=js->x,& y=js->y,& R=js->R;
            x=clamp(pos.x,X-R,X+R);
            y=clamp(pos.y,Y-R,Y+R);
            player.lateral=float(x-X)/R;
            player.advance=float(y-Y)/R;
        },[&,js](){
            js->x=js->X; js->y=js->Y;
            player.lateral=player.advance=0;
        });

        struct Jump_Key{
            int x,y,r;
            bool pressing=false;
        };
        auto jk=make_shared<Jump_Key>();
        world.emplace_back([&,jk](){//跳跃键
            static int& r=jk->r,& x=jk->x,& y=jk->y;
            static bool& pressing=jk->pressing;
            r=pad*4;
            x=window_width/2-pad*4-r;
            y=-window_height/2+pad*7+r*5;
            vector<ivec2> border={{x-r,y+r},{x-r,y-r},{x+r,y-r},{x+r,y+r},{x-r,y+r}};
            draw(Primitive::polygon_2D,border,vec4{1,1,1,pressing?0.7f:0.3f});//绘制边框
            draw(Primitive::lines_2D,border,pressing?vec4{1,1,1,1}:vec4{1,1,1,-1});
            draw(Primitive::polygon_2D,{ivec2{x,y+r/2},{x-r/2,y},{x-r/4,y},{x-r/4,y-r/2},
                {x+r/4,y-r/2},{x+r/4,y},{x+r/2,y},{x,y+r/2}},
                pressing?vec4{1,1,1,0.7}:vec4{0,0,0,0.5});//绘制箭头
        },[&,jk](ivec2 pos){
            static int& r=jk->r,& x=jk->x,& y=jk->y;
            return contains(pos.x,x-r,x+r)
                &&contains(pos.y,y-r,y+r);
        },[&,jk](ivec2 pos){
            static bool& pressing=jk->pressing;
            if(!pressing){
                if(player.mode==gamemode::visitor)player.vy=8.4+player[Effect::jump_boost]*2;
                else player.space_pressing=true;
                pressing=true;
            }
        },[&,jk](){
            if(jk->pressing){
                if(player.mode!=gamemode::visitor)player.space_pressing=false;
                jk->pressing=false;
            }
        });

        struct Sneak_Key:Jump_Key{};
        auto sk=make_shared<Sneak_Key>();
        world.emplace_back([&,sk](){//潜行键
            static int& r=sk->r,& x=sk->x,& y=sk->y;
            r=pad*4;
            x=window_width/2-pad*4-r;
            y=-window_height/2+pad*5+r*3;
            vector<ivec2> border={{x-r,y+r},{x-r,y-r},{x+r,y-r},{x+r,y+r},{x-r,y+r}};
            draw(Primitive::polygon_2D,border,vec4{1,1,1,player.shift_pressing?0.7f:0.3f});//绘制边框
            draw(Primitive::lines_2D,border,player.shift_pressing?vec4{1,1,1,1}:vec4{1,1,1,-1});
            draw(Primitive::polygon_2D,{ivec2{x,y-r/2},{x-r/2,y},{x-r/4,y},{x-r/4,y+r/2},
                {x+r/4,y+r/2},{x+r/4,y},{x+r/2,y},{x,y-r/2}},
                player.shift_pressing?vec4{1,1,1,0.7}:vec4{0,0,0,0.5});//绘制箭头
        },[&,sk](ivec2 pos){
            static int& r=sk->r,& x=sk->x,& y=sk->y;
            return contains(pos.x,x-r,x+r)
                &&contains(pos.y,y-r,y+r);
        },[&,sk](ivec2 pos){
            static bool& pressing=sk->pressing;
            if(player.mode==gamemode::visitor){
                if(!pressing)player.shift_pressing=!player.shift_pressing;
            }
            else player.shift_pressing=1;
            if(player.mode==gamemode::visitor)sight_height=player.shift_pressing?1.27f:1.62f;
            pressing=true;
        },[&,sk](){
            sk->pressing=false;
            if(player.mode!=gamemode::visitor){ player.shift_pressing=0; }
        });
#endif
        UI[Page::world]=world;
        UI[Page::search]={};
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
    if(contains(config,Config::consistent)){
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
    bool error=contains(config,Config::error);
    ::draw(Primitive::text_2D,{-width/2+pad,height/2-pad-th/2},title,th,{error,0,0,1},1,title_CE);
    int this_height=height/2-pad*3-th*1.5;
    for(auto i:messages){//分行绘制消息内容
        ::draw(Primitive::text_2D,{0,this_height},i,th,{0,0,0,1},0,UTF_8);
        this_height-=pad*0.5+th;
    }
    if(contains(config,Config::confirm)||contains(config,Config::ask)){
        ivec2 pos={width/4,-height/2+pad*2+th/2};
        ::draw(Primitive::rounded_rectangle_2D,pos,{width/2-pad*2,th+pad*2},pad,{1,1,1,0.8},{0,0,0,1},2);
        ::draw(Primitive::text_2D,pos,"确认",th,{0,0,0,1},0,message_CE);
    }
    if(contains(config,Config::ask)){
        ivec2 pos={-width/4,-height/2+pad*2+th/2};
        ::draw(Primitive::rounded_rectangle_2D,pos,{width/2-pad*2,th+pad*2},pad,{1,1,1,0.8},{0,0,0,1},2);
        ::draw(Primitive::text_2D,pos,"取消",th,{0,0,0,1},0,message_CE);
    }
    
}

inline void Selection_Box::Draw(){
    if(!state)return;
    if(state==1){
        up+=max_up/(FPS.get()/5);
        if(up>=max_up){up=max_up;state=2;}
    }else if(state==-1){
        up-=max_up/(FPS.get()/5);
        if(up<=0){up=0;state=0;return;}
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
}

#endif

void mouse_control(){
    static unordered_map<int,ivec2> moving;
    auto unmentioned=moving;
    bool pressing=false;
    ivec2 delta;
    for(auto& i:player.ms){
        if(i.second.pressing){
#if defined(mobile_debug)||defined(__ANDROID__)
            if(slip_UI.in(i.second.last_pos))continue;
#endif
            if(!contains(moving,i.first)){//按下的第一帧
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
        if(delta.y==0&&stage.search.roll_vy==0)return;
        if(stage.input.on)end_text_input(false);
        if(pressing)stage.search.roll_vy=delta.y;
        stage.search.roll_y+=stage.search.roll_vy;
        stage.search.roll_vy*=0.95;
        static int &pad=click_UI.pad;
        static int &height=click_UI.height;
        int max_height=window_height/2-pad*4-height;
        int indual_height=pad*3+height*2;
        int min_y=-locations.is_origin*indual_height;
        int max_y=max<int>(-window_height/2+locations.size()*indual_height-max_height,min_y);
        stage.search.roll_y=clamp(stage.search.roll_y,min_y,max_y);
    }else{
        if(pressing)stage.settings.roll_vy=delta.y;
        stage.settings.roll_y+=stage.settings.roll_vy;
        stage.settings.roll_vy*=0.95;
        static int &pad=click_UI.pad;
        static int &height=click_UI.height;
        int max_y=max(stage.settings.roll_maxy,0);
        stage.settings.roll_y=clamp(stage.settings.roll_y,0,max_y);
    }
}

/// <summary>
/// 绘制一帧
/// </summary>
void Draw(bool interact=true){
    try{
        if(stage.page==Page::world)
            glClearColor(0.941,1,1,1);  // 设置清屏颜色为极浅天蓝色|城市常见：(0.839f,0.882f,0.914f,1.0f)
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
                shared_lock<shared_mutex> read(stage.world.protect_route);
                for(size_t i=0;i<stage.world.route.size();++i){
                    //draw_core(i,Count+count);
                    const ivec3* previous=i?&stage.world.route[i-1]:nullptr;
                    const ivec3* next=i+1<stage.world.route.size()?&stage.world.route[i+1]:nullptr;
                    draw_core(stage.world.route[i],previous,next,Count+count);

                    count-=10;
                    if(count/-10>30+Distance(vec3(stage.world.route[0])-player.position))break;
                }
                Count++;
                glDepthMask(GL_TRUE);
				if(stage.world.route.size())//绘制指向终点的红线
                    draw(Primitive::lines_3D,{player.position+(player.mode==gamemode::visitor)*vec3{0,0.5,0},vec3(stage.world.route.back())+vec3{0.5,0.5,0.5}},{1,0,0,1});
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
        }else{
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