#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <functional>
#include <iostream>
#include <memory>
#include <string>
#include <vector>
#include "test_gl.h"
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

using namespace std;
struct vec3 {float x,y,z;};
using mat4=array<float,16>;
enum class Config {confirm};
int view_distance=15;
struct Settings {bool enhanced=true;};
struct Message {void set(string,string,initializer_list<Config>){}};
struct Stage {Settings settings; struct World{Message message;}world;} stage;
string missing;
void Log(const string& text){cerr<<text<<endl;}
vector<uint8_t> loadAsset(const char* file){
    if(missing==file)return {};
    ifstream f(file,ios::binary);
    if(!f)throw runtime_error(file);
    return vector<uint8_t>(istreambuf_iterator<char>(f),istreambuf_iterator<char>());
}
string readShaderFile(const string& name){
    auto text=loadAsset(("shaders/"+name).c_str());
    return string(text.begin(),text.end());
}
#include "test_program.h"
#define SMS_IOS 1
#include "CampusLight.h"

extern "C" __declspec(dllexport) int validate(){
    try {
        CampusLight light;
        for(int level:{0,1,2,3,2,0}){
            frameBudget.level=level;
            sceneTarget.begin(160,90,true,false);
            if(sceneTarget.drawing!=(level!=0))return 11;
            glClearColor(.69f,.22f,.16f,1.f);
            glClear(GL_COLOR_BUFFER_BIT);
            sceneTarget.resolve();
            unsigned char pixel[4]={};
            glReadPixels(154,86,1,1,GL_RGBA,GL_UNSIGNED_BYTE,pixel);
            if(pixel[0]<166 || pixel[1]>80 || glGetError()!=GL_NO_ERROR)return 12;
        }
        cout<<"3D adaptive framebuffer: native / three scales / native passed"<<endl;
        // Look only at the upper west tower. Neither foliage nor badge can pass this clip box.
        mat4 matrix={.25f,0,0,0,0,.125f,0,0,0,0,-.1f,0,-65.875f,3.75f,20.7f,1};
        GLuint query=0;
        glGenQueries(1,&query);
        for(int i=0;i<3;i++){
            stage.settings.enhanced=true;
            for(int frame=0;frame<3;frame++){
                glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
                light.begin(matrix,{263.5f,-30,214},float(frame)/2);
                if(!light.active)return 1;
                glBeginQuery(GL_ANY_SAMPLES_PASSED,query);
                light.drawGrove(0);
                glEndQuery(GL_ANY_SAMPLES_PASSED);
                GLuint written=0;
                glGetQueryObjectuiv(query,GL_QUERY_RESULT,&written);
                if(!written)return 9;
                if(glGetError()!=GL_NO_ERROR)return 2;
            }
            stage.settings.enhanced=false;
            light.begin(matrix,{289,-49,214},1.f);
            if(light.active||glGetError()!=GL_NO_ERROR)return 3;
        }
        // Bind a nonzero terrain buffer, then render at the furnished classroom and lawn.
        stage.settings.enhanced=true;
        GLuint terrain=0;
        glGenBuffers(1,&terrain);
        glBindBuffer(GL_ARRAY_BUFFER,terrain);
        for(vec3 camera: {vec3{362,-29,91},vec3{290,-51,142},vec3{445,-31,0}}){
            mat4 clip={.12f,0,0,0,0,.18f,0,0,0,0,-.11f,0,-.12f*camera.x,-.18f*camera.y,.11f*camera.z,1};
            glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
            light.begin(clip,camera,1.f);
            glBindBuffer(GL_ARRAY_BUFFER,terrain);
            glBeginQuery(GL_ANY_SAMPLES_PASSED,query);
            light.drawGrove(0,terrain);
            glEndQuery(GL_ANY_SAMPLES_PASSED);
            GLuint written=0;
            glGetQueryObjectuiv(query,GL_QUERY_RESULT,&written);
            GLint current=0;
            glGetIntegerv(GL_ARRAY_BUFFER_BINDING,&current);
            GLenum err=glGetError();
            cout<<"camera "<<camera.x<<" written="<<written<<" active="<<light.active<<" error="<<err<<" buffer="<<current<<" expected="<<terrain<<endl;
            if(!written||!light.active||err!=GL_NO_ERROR||current!=int(terrain))return 13;
        }
        cout<<"Classroom, lawn and dorm visibility with terrain buffer restored passed"<<endl;
        glDeleteBuffers(1,&terrain);
        stage.settings.enhanced=false;
        light.begin(matrix,{289,-49,214},1.f);
        glDeleteQueries(1,&query);
        for(auto file:{"textures/campus/night.z","textures/campus/facades.bin","textures/campus/facades.rg",
                       "textures/campus/contact.z","textures/campus/meadow.bin",
                       "textures/campus/joinery.bin","textures/campus/crowns.bin"}){
            missing=file;
            stage.settings.enhanced=true;
            light.begin(matrix,{289,-49,214},1.f);
            if(light.active || stage.settings.enhanced || glGetError()!=GL_NO_ERROR)return 4;
        }
        missing.clear();
        stage.settings.enhanced=true;
        light.begin(matrix,{289,-49,214},1.f);
        if(!light.active)return 5;
        for(int distance:{0,1,15,64}){
            view_distance=distance;
            light.begin(matrix,{289,-49,214},1.f);
            light.drawGrove(0);
            glFinish();
            if(!light.active || glGetError()!=GL_NO_ERROR)return 8;
        }
        light.release();
        glUseProgram(0);
        return glGetError()==GL_NO_ERROR?0:6;
    }catch(const exception& e){
        cerr<<e.what()<<endl;
        return 7;
    }
}
