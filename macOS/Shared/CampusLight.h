#pragma once
#include <zlib.h>
#include <cstring>
#include <chrono>

// All extra GPU resources are optional. The underlying world, collision grid and pathfinder
// are shared with Classic, which stays usable if the driver rejects an allocation or shader.
class CampusLight {
    struct Pass {
        GLuint name=0;
        GLint matrix=-1,eye=-1,day=-1;
        void locations(){
            matrix=GetUniformLocation(name,"MVP");
            eye=GetUniformLocation(name,"eye");
            day=GetUniformLocation(name,"day");
        }
        void bind(const mat4& m,vec3 position,float brightness) const {
            glUseProgram(name);
            glUniformMatrix4fv(matrix,1,GL_FALSE,m.data());
            glUniform3f(eye,position.x,position.y,position.z);
            glUniform1f(day,brightness);
        }
        void sampler(const char* key,GLint unit) const {
            glUseProgram(name);
            glUniform1i(GetUniformLocation(name,key),unit);
        }
    };
    Pass lit,sky,grove,seal,model,grass,joinery;
    GLuint textures[10]={};
    GLint groveTime=-1,grassTime=-1,modelTime=-1,horizon=-1;
    GLuint modelVAO=0,modelBuffer=0;
    struct Sector {
        uint32_t count;
        float lo[3],hi[3];
        bool visible(const float* m,vec3 eye,float radius) const{
            float dx=max(max(lo[0]-eye.x,eye.x-hi[0]),0.f);
            float dz=max(max(lo[2]-eye.z,eye.z-hi[2]),0.f);
            float dy=max(max(lo[1]-eye.y,eye.y-hi[1]),0.f);
            if((count&0x80000000u) && (dy>6.f || dx*dx+dz*dz>28.f*28.f))return false;
            if(!(count&0x40000000u)&&dx*dx+dz*dz>radius*radius)return false;
            // Maximum signed distance of the sector box from each clip plane.
            for(int row=0;row<3;row++)for(int sign:{-1,1}){
                float d=m[15]+sign*m[12+row];
                for(int axis=0;axis<3;axis++){
                    float c=m[4*axis+3]+sign*m[4*axis+row];
                    d+=c*(c>0?hi[axis]:lo[axis]);
                }
                if(d<-.05f)return false;
            }
            return true;
        }
    };
    vector<Sector> sectors;
    struct Draw { GLint first; GLsizei count; };
    vector<Draw> visible;
    GLuint partsVAO=0,partsBuffer=0;
    vector<Sector> partCells;
    vector<Draw> visibleParts;
    static constexpr int templateBytes=132*6;
    size_t recordBase=0;
    void loadJoinery(){
        auto data=bytes("textures/campus/joinery.bin");
        if(data.size()<8)throw runtime_error("joinery.bin");
        uint32_t size,n;
        memcpy(&size,data.data(),4);memcpy(&n,data.data()+4,4);
        size_t offset=8+size_t(n)*sizeof(Sector);
        recordBase=offset+templateBytes;
        if(!size||size%16||size>4000000||n>2048||!n||recordBase+size!=data.size())
            throw runtime_error("joinery header");
        partCells.resize(n);visibleParts.reserve(n);
        memcpy(partCells.data(),data.data()+8,offset-8);
        size_t count=0;
        for(const auto &q:partCells)count+=q.count;
        if(count!=size/16)throw runtime_error("joinery bounds");
        glGenVertexArrays(1,&partsVAO);
        glBindVertexArray(partsVAO);
        glGenBuffers(1,&partsBuffer);
        glBindBuffer(GL_ARRAY_BUFFER,partsBuffer);
        glBufferData(GL_ARRAY_BUFFER,data.size(),data.data(),GL_STATIC_DRAW);
        for(int i=0;i<2;++i){
            glVertexAttribPointer(i,3,GL_BYTE,GL_FALSE,6,(void*)(offset+i*3));
            glEnableVertexAttribArray(i);
            glEnableVertexAttribArray(i+2);
            glVertexAttribDivisor(i+2,1);
        }
        glBindVertexArray(0);glBindBuffer(GL_ARRAY_BUFFER,0);
        check();
    }
    GLuint treeVAO=0,treeBuffer=0;
    GLint treeRange=-1,treeLimit=-1,switchRange=-1;
    bool showSeal=false;
    bool showGrass=false;
    vector<uint8_t> lawn;
    bool nearLawn(vec3 eye) const {
        int x=int(floor(eye.x)), z=int(floor(eye.z))+128;
        for(int row=max(0,z-16);row<min(400,z+16);++row)
            for(int col=max(0,x-16);col<min(608,x+16);++col){
                int h=lawn[row*608+col];
                if(h && fabsf(float(h-63)-eye.y)<=9.f)return true;
            }
        return false;
    }
    GLsizei treeCount=0;
    static constexpr GLenum targets[10]={GL_TEXTURE_2D_ARRAY,GL_TEXTURE_2D,GL_TEXTURE_2D_ARRAY,GL_TEXTURE_2D,GL_TEXTURE_2D,GL_TEXTURE_2D,GL_TEXTURE_2D_ARRAY,GL_TEXTURE_2D,GL_TEXTURE_2D,GL_TEXTURE_2D};

    static void check(){
        GLenum error=glGetError();
        if(error!=GL_NO_ERROR)throw runtime_error("CampusLight GL "+to_string(int(error)));
    }
    static vector<uint8_t> bytes(const char* path){
#if defined(SMS_IOS) || defined(SMS_MACOS) || defined(__ANDROID__) || defined(__OHOS__) || defined(__EMSCRIPTEN__)
        return loadAsset(path);
#else
        ifstream file(path,ios::binary);
        if(!file)throw runtime_error(path);
        return vector<uint8_t>(istreambuf_iterator<char>(file),istreambuf_iterator<char>());
#endif
    }
    static vector<uint8_t> expand(const char* path,size_t expected){
        auto packed=bytes(path);
        vector<uint8_t> data(expected);
        uLongf length=expected;
        if(uncompress(data.data(),&length,packed.data(),packed.size())!=Z_OK||length!=expected)
            throw runtime_error(path);
        return data;
    }
    static void uploadImage(const char* path,int size,int layer){
        const auto file=bytes(path);
        int w=0,h=0,channels=0;
        using ImageData=unique_ptr<stbi_uc,decltype(&stbi_image_free)>;
        ImageData rgba(stbi_load_from_memory(file.data(),int(file.size()),&w,&h,&channels,4),stbi_image_free);
        if(!rgba || w!=size || h!=size)throw runtime_error(path);
        if(layer>=0)
            glTexSubImage3D(GL_TEXTURE_2D_ARRAY,0,0,0,layer,size,size,1,GL_RGBA,GL_UNSIGNED_BYTE,rgba.get());
        else
            glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,size,size,0,GL_RGBA,GL_UNSIGNED_BYTE,rgba.get());
        check();
    }
    void texture(int i,bool mipmaps){
        const auto target=targets[i];
        glActiveTexture(GL_TEXTURE1+i);
        glBindTexture(target,textures[i]);
        glTexParameteri(target,GL_TEXTURE_MIN_FILTER,mipmaps?GL_LINEAR_MIPMAP_LINEAR:GL_LINEAR);
        glTexParameteri(target,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(target,GL_TEXTURE_WRAP_S,i==0?GL_REPEAT:GL_CLAMP_TO_EDGE);
        glTexParameteri(target,GL_TEXTURE_WRAP_T,i==0?GL_REPEAT:GL_CLAMP_TO_EDGE);
    }

    void loadArchitecture(){
        texture(9,false);
        {
            auto data=bytes("textures/campus/meadow.bin");
            if(data.size()!=608*400*2)throw runtime_error("meadow.bin");
            lawn.resize(608*400);
            for(size_t i=0;i<lawn.size();++i)lawn[i]=data[i*2];
            glTexImage2D(GL_TEXTURE_2D,0,GL_RG8,608,400,0,GL_RG,GL_UNSIGNED_BYTE,data.data());
        }
        texture(8,false);
        {
            auto contact=expand("textures/campus/contact.z",2048*2048);
            glTexImage2D(GL_TEXTURE_2D,0,GL_R8,2048,2048,0,GL_RED,GL_UNSIGNED_BYTE,contact.data());
        }
        check();
        static_assert(sizeof(Sector)==28);
        texture(7,false);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        {
            auto mask=bytes("textures/campus/facades.rg");
            if(mask.size()!=608*400*16)throw runtime_error("facades.rg");
            glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA32UI,608,400,0,GL_RGBA_INTEGER,GL_UNSIGNED_INT,mask.data());
        }
        check();
        auto src=bytes("textures/campus/facades.bin");
        if(src.size()<8)throw runtime_error("missing facades");
        uint32_t size=0,n=0;
        memcpy(&size,src.data(),4);
        memcpy(&n,src.data()+4,4);
        size_t header=8+size_t(n)*sizeof(Sector);
        if(n==0||n>2048||header>=src.size()||!size||size>32000000||size%48)
            throw runtime_error("facades header");
        sectors.resize(n);
        visible.reserve(n);
        memcpy(sectors.data(),src.data()+8,header-8);
        size_t total=0;
        for(const auto& part:sectors){
            auto vertices=part.count&0x3fffffffu;
            if(!vertices||vertices%3)throw runtime_error("facades sector");
            total+=vertices;
        }
        if(total!=size/16)throw runtime_error("facades vertices");
        glGenVertexArrays(1,&modelVAO);
        glBindVertexArray(modelVAO);
        glGenBuffers(1,&modelBuffer);
        glBindBuffer(GL_ARRAY_BUFFER,modelBuffer);
        // Inflate into the new buffer to avoid retaining a second 29 MB CPU mesh at launch.
        glBufferData(GL_ARRAY_BUFFER,size,nullptr,GL_STATIC_DRAW);
        check();
        uLongf length=size;
        auto decode=[&](uint8_t *out){
            return uncompress(out,&length,src.data()+header,src.size()-header)==Z_OK && length==size;
        };
        auto dst=static_cast<uint8_t *>(glMapBufferRange(GL_ARRAY_BUFFER,0,size,GL_MAP_WRITE_BIT));
        if(dst){
            bool ok=decode(dst);
            if(glUnmapBuffer(GL_ARRAY_BUFFER)!=GL_TRUE || !ok)throw runtime_error("facades decode");
        }else{
            // Keep the conventional upload path for drivers with no usable mapped buffer.
            check();
            vector<uint8_t> mesh(size);
            if(!decode(mesh.data()))throw runtime_error("facades decode");
            glBufferSubData(GL_ARRAY_BUFFER,0,size,mesh.data());
        }
        glVertexAttribPointer(0,3,GL_UNSIGNED_SHORT,GL_FALSE,16,nullptr);
        glVertexAttribPointer(1,2,GL_UNSIGNED_BYTE,GL_FALSE,16,(void*)6);
        glVertexAttribPointer(2,4,GL_BYTE,GL_TRUE,16,(void*)8);
        glVertexAttribPointer(3,2,GL_HALF_FLOAT,GL_FALSE,16,(void*)12);
        for(GLuint i=0;i<4;i++)glEnableVertexAttribArray(i);
        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER,0);
        check();
    }
    void setup(){
        while(glGetError()!=GL_NO_ERROR){}
        GLint maxSize=0,maxLayers=0;
        glGetIntegerv(GL_MAX_TEXTURE_SIZE,&maxSize);
        glGetIntegerv(GL_MAX_ARRAY_TEXTURE_LAYERS,&maxLayers);
        if(maxSize<3600 || maxLayers<80)throw runtime_error("CampusLight texture limits");
        CreateProgram(lit.name,"3DFace.vert","3DFace.frag");
        CreateProgram(sky.name,"CampusSky.vert","CampusSky.frag");
        CreateProgram(grove.name,"CampusGrove.vert","CampusGrove.frag");
        CreateProgram(seal.name,"CampusSeal.vert","CampusSeal.frag");
        CreateProgram(model.name,"CampusArchitecture.vert","CampusArchitecture.frag");
        CreateProgram(grass.name,"CampusGrass.vert","CampusGrass.frag");
        CreateProgram(joinery.name,"Joinery.vert","Joinery.frag");
        joinery.locations();
        joinery.sampler("materials",1);
        grass.locations();
        grass.sampler("sunMap",2);
        grass.sampler("meadow",10);
        grassTime=GetUniformLocation(grass.name,"breeze");
        groveTime=GetUniformLocation(grove.name,"breeze");
        modelTime=GetUniformLocation(model.name,"breeze");
        horizon=GetUniformLocation(model.name,"horizon");
        model.locations();
        model.sampler("materials",1);
        model.sampler("sunMap",2);
        model.sampler("ambientMap",3);
        model.sampler("skyLight",6);
        model.sampler("nightMap",7);
        model.sampler("contacts",9);
        model.sampler("emblem",4);
        lit.sampler("replaced",8);
        lit.locations();
        sky.locations();
        grove.locations();
        seal.locations();
        drawMode=GetUniformLocation(lit.name,"mode");
        treeRange=GetUniformLocation(grove.name,"range");
        switchRange=GetUniformLocation(grove.name,"switchRange");
        treeLimit=GetUniformLocation(lit.name,"treeLimit");
        lit.sampler("textureSampler",0);
        lit.sampler("materials",1);
        lit.sampler("sunMap",2);
        lit.sampler("ambientMap",3);
        seal.sampler("emblem",4);
        lit.sampler("skyLight",6);
        lit.sampler("nightMap",7);
        sky.sampler("skyLight",6);
        grove.sampler("sunMap",2);
        grove.sampler("foliage",5);
        grove.sampler("nightMap",7);
        glPixelStorei(GL_UNPACK_ALIGNMENT,1);
        glGenTextures(10,textures);

        // Decode the panorama before allocating the geometry and lighting maps to limit peak memory.
        texture(5,false);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);
        {
            auto file=bytes("textures/campus/sky.hdr");
            int w=0,h=0,ch=0;
            unique_ptr<float,decltype(&stbi_image_free)> skyPixels(
                stbi_loadf_from_memory(file.data(),int(file.size()),&w,&h,&ch,3),stbi_image_free);
            if(!skyPixels || w!=2048 || h!=1024)throw runtime_error("sky.hdr");
            glTexImage2D(GL_TEXTURE_2D,0,GL_RGB9_E5,w,h,0,GL_RGB,GL_FLOAT,skyPixels.get());
        }
        check();

        texture(0,true);
        if(FaceBufPolicy::has_extension("GL_EXT_texture_filter_anisotropic")){
            GLfloat limit=1.f;
            glGetFloatv(0x84FF,&limit); // GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT
            glTexParameterf(GL_TEXTURE_2D_ARRAY,0x84FE,min(limit,4.f));
        }
        glTexImage3D(GL_TEXTURE_2D_ARRAY,0,GL_RGBA8,1024,1024,9,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
        check();
        uploadImage("textures/campus/red_brick.jpg",1024,0);
        uploadImage("textures/campus/pavement_02.jpg",1024,1);
        uploadImage("textures/campus/concrete_wall_007.jpg",1024,2);
        uploadImage("textures/campus/leafy_grass.jpg",1024,3);
        uploadImage("textures/campus/brick_normal.jpg",1024,4);
        uploadImage("textures/campus/paving_normal.jpg",1024,5);
        uploadImage("textures/campus/tree_bark_03.jpg",1024,6);
        uploadImage("textures/campus/wood_table.jpg",1024,7);
        uploadImage("textures/campus/grass_path_3.jpg",1024,8);
        glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
        check();

        texture(1,false);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_COMPARE_MODE,GL_COMPARE_REF_TO_TEXTURE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_COMPARE_FUNC,GL_LEQUAL);
        {
            auto data=expand("textures/campus/sun.z",3600*2560*2);
            glTexImage2D(GL_TEXTURE_2D,0,GL_DEPTH_COMPONENT16,3600,2560,0,GL_DEPTH_COMPONENT,GL_UNSIGNED_SHORT,data.data());
        }
        check();
        texture(2,false);
        {
            auto data=expand("textures/campus/ambient.z",608*400*80);
            glTexImage3D(GL_TEXTURE_2D_ARRAY,0,GL_R8,608,400,80,0,GL_RED,GL_UNSIGNED_BYTE,data.data());
        }
        check();
        texture(3,true);
        uploadImage("textures/campus/emblem.png",500,-1);
        glGenerateMipmap(GL_TEXTURE_2D);
        check();
        texture(4,true);
        {
            auto data=bytes("textures/campus/foliage.bin");
            if(data.size()!=512*512*4)throw runtime_error("foliage.bin");
            glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,512,512,0,GL_RGBA,GL_UNSIGNED_BYTE,data.data());
        }
        glGenerateMipmap(GL_TEXTURE_2D);
        check();
        texture(6,false);
        {
            auto data=expand("textures/campus/night.z",304*200*40);
            glTexImage3D(GL_TEXTURE_2D_ARRAY,0,GL_R8,304,200,40,0,GL_RED,GL_UNSIGNED_BYTE,data.data());
        }
        check();
        loadArchitecture();
        loadJoinery();
        auto trees=bytes("textures/campus/grove.bin");
        if(trees.empty() || trees.size()%16 || trees.size()>16000000)throw runtime_error("grove.bin");
        auto crowns=bytes("textures/campus/crowns.bin");
        if(crowns.empty()||crowns.size()%16||crowns.size()>2000000)throw runtime_error("crowns.bin");
        trees.insert(trees.end(),crowns.begin(),crowns.end());
        treeCount=GLsizei(trees.size()/16);
        glGenVertexArrays(1,&treeVAO);
        glBindVertexArray(treeVAO);
        glGenBuffers(1,&treeBuffer);
        glBindBuffer(GL_ARRAY_BUFFER,treeBuffer);
        glBufferData(GL_ARRAY_BUFFER,GLsizeiptr(trees.size()),trees.data(),GL_STATIC_DRAW);
        glVertexAttribPointer(0,4,GL_FLOAT,GL_FALSE,16,nullptr);
        glEnableVertexAttribArray(0);
        glVertexAttribDivisor(0,1);
        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER,0);
        glActiveTexture(GL_TEXTURE0);
        check();
    }
public:
    GLint drawMode=-1;
    bool active=false;

    void release(){
        glDeleteTextures(10,textures);
        if(modelVAO)glDeleteVertexArrays(1,&modelVAO);
        if(modelBuffer)glDeleteBuffers(1,&modelBuffer);
        if(treeVAO)glDeleteVertexArrays(1,&treeVAO);
        if(treeBuffer)glDeleteBuffers(1,&treeBuffer);
        if(partsVAO)glDeleteVertexArrays(1,&partsVAO);
        if(partsBuffer)glDeleteBuffers(1,&partsBuffer);
        for(GLuint p:{lit.name,sky.name,grove.name,seal.name,model.name,grass.name,joinery.name})if(p)glDeleteProgram(p);
        *this=CampusLight{};
    }
    void begin(const mat4& m,vec3 eye,float day){
        if(!stage.settings.enhanced){
            if(active)release();
            return;
        }
        if(!active){
            try{
                setup();
                active=true;
            } catch(const exception& e) {
                release();
                glActiveTexture(GL_TEXTURE0);
                stage.settings.enhanced=false;
                Log(string("CampusLight fallback: ")+e.what());
                stage.world.message.set("增强画质加载失败，已切换为原画质","提示",{Config::confirm});
                return;
            }
        }
        for(int i=0;i<10;i++){
            glActiveTexture(GL_TEXTURE1+i);
            glBindTexture(targets[i],textures[i]);
        }
        glActiveTexture(GL_TEXTURE0);
        glBindVertexArray(0);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glDisable(GL_BLEND);
        glDepthMask(GL_FALSE);
        sky.bind(m,eye,day);
        glDrawArrays(GL_TRIANGLES,0,3);
        glDepthMask(GL_TRUE);
        glEnable(GL_DEPTH_TEST);
        glEnable(GL_BLEND);
        float dx=eye.x-289.5f,dz=eye.z-197.f;
        float rangeLimit=16.f*view_distance;
        visible.clear();
        GLint start=0;
        for(const auto& sector:sectors){
            GLsizei vertices=GLsizei(sector.count&0x3fffffffu);
            if(sector.visible(m.data(),eye,rangeLimit+24.f)){
                if(!visible.empty()&&visible.back().first+visible.back().count==start)
                    visible.back().count+=vertices;
                else visible.push_back({start,vertices});
            }
            start+=vertices;
        }
        visibleParts.clear();
        start=0;
        for(const auto& sector:partCells){
            float gap=max(sector.lo[1]-eye.y,eye.y-sector.hi[1]);
            const bool common=sector.lo[1]<-39.f;
            const float cutoff=common?61.f:22.f-2.f*frameBudget.level;
            if(gap<(common?7.f:3.25f) && sector.visible(m.data(),eye,min(cutoff,rangeLimit+8.f))){
                if(!visibleParts.empty()&&visibleParts.back().first+visibleParts.back().count==start)
                    visibleParts.back().count+=sector.count;
                else visibleParts.push_back({start,GLsizei(sector.count)});
            }
            start+=sector.count;
        }
        if(!visibleParts.empty())joinery.bind(m,eye,day);
        static const auto epoch=chrono::steady_clock::now();
        const float seconds=chrono::duration<float>(chrono::steady_clock::now()-epoch).count();
        if(!visible.empty()){
            model.bind(m,eye,day);
            glUniform1f(modelTime,seconds);
            glUniform1f(horizon,rangeLimit);
        }
        showGrass=nearLawn(eye);
        if(showGrass){
            grass.bind(m,eye,day);
            glUniform1f(grassTime,seconds);
        }
        showSeal=(dx*dx+dz*dz)<rangeLimit*rangeLimit;
        if(showSeal)seal.bind(m,eye,day);
        const float extent=min(440.f,max(1.f,view_distance*16.f));
        grove.bind(m,eye,day);
        glUniform1f(switchRange,112.f-frameBudget.level*14.f);
        glUniform1f(groveTime,seconds);
        glUniform1f(treeRange,extent);
        lit.bind(m,eye,day);
        glUniform1f(treeLimit,view_distance>0?extent:0.f);
    }
    void drawGrove(GLuint worldVAO,GLuint worldBuffer=0) const{
        if(!active || view_distance<1)return;
        if(!visible.empty()){
            glBindVertexArray(modelVAO);
            glUseProgram(model.name);
            for(const auto& group:visible)glDrawArrays(GL_TRIANGLES,group.first,group.count);
        }
        if(!visibleParts.empty()){
            glBindVertexArray(partsVAO);
            glBindBuffer(GL_ARRAY_BUFFER,partsBuffer);
            glUseProgram(joinery.name);
            for(const auto& group:visibleParts){
                for(int i=0;i<2;++i)
                    glVertexAttribPointer(i+2,4,GL_UNSIGNED_SHORT,GL_FALSE,16,(void*)(recordBase+group.first*16+i*8));
                glDrawArraysInstanced(GL_TRIANGLES,0,132,group.count);
            }
            // The original terrain batch still needs to bind its translucent slice.
            glBindBuffer(GL_ARRAY_BUFFER,worldBuffer);
        }
        if(showSeal){
            glBindVertexArray(0);
            glUseProgram(seal.name);
            glDrawArraysInstanced(GL_TRIANGLES,0,96*6,7);
        }
        if(showGrass){
            glBindVertexArray(0);
            glUseProgram(grass.name);
            glDrawArraysInstanced(GL_TRIANGLES,0,9*(26-5*frameBudget.level),32*32);
        }
        glBindVertexArray(treeVAO);
        glUseProgram(grove.name);
        glDrawArraysInstanced(GL_TRIANGLE_STRIP,0,4,treeCount);
        glUseProgram(lit.name);
        glBindVertexArray(worldVAO);
    }
};
