#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <vector>
#include <string>
using namespace std;
struct Face{int32_t x,y,z; uint16_t du,dv,material;uint8_t state,side;};
static_assert(sizeof(Face)==20);
constexpr int W=3600,H=2560;
vector<uint16_t> depth(W*H,65535);
vector<uint8_t> mask(608*400*16);
struct Point {float x,z,y;};
// Orthographic projection onto the ground plane. Same basis as 3DFace.frag.
Point sunPoint(float x,float y,float z){
    return {(x+16.f+(y+53.f)*.86f)*5.f,(z+212.f-(y+53.f)*.64f)*5.f,y};
}
void triangle(Point a,Point b,Point c){
    float ux=b.x-a.x,uz=b.z-a.z,vx=c.x-a.x,vz=c.z-a.z;
    float det=ux*vz-uz*vx;
    if(abs(det)<1.e-7f)return;
    float inv=1.f/det;
    int x0=max(0,int(floor(min({a.x,b.x,c.x})))),x1=min(W,int(ceil(max({a.x,b.x,c.x}))));
    int z0=max(0,int(floor(min({a.z,b.z,c.z})))),z1=min(H,int(ceil(max({a.z,b.z,c.z}))));
    for(int j=z0;j<z1;j++)for(int i=x0;i<x1;i++){
        float dx=i+.5f-a.x,dz=j+.5f-a.z;
        float u=(dx*vz-dz*vx)*inv,v=(dz*ux-dx*uz)*inv;
        if(min(u,v)<-1.e-4f||u+v>1.0001f)continue;
        float wy=a.y+u*(b.y-a.y)+v*(c.y-a.y);
        auto& value=depth[j*W+i];
        value=min(value,uint16_t(clamp((65.f-wy)*(65535.f/128.f)+.5f,0.f,65535.f)));
    }
}
// Intersect parallel sun rays with the same leaf clouds that are used by the renderer.
// Sparse gaps at the tips let shafts of light through, even where crowns overlap.
void crown(float x,float y,float z,float radius,uint32_t seed){
    auto c=sunPoint(x,y,z);
    float r=radius*.91f;
    constexpr float a=1.f+.86f*.86f+.64f*.64f;
    float span=ceil(r*5.f*sqrt(a));
    for(int j=max(0,int(c.z-span));j<min(H,int(ceil(c.z+span)));++j)
        for(int i=max(0,int(c.x-span));i<min(W,int(ceil(c.x+span)));++i){
            float u=(i+.5f-c.x)*.2f,v=(j+.5f-c.z)*.2f;
            float mid=(.86f*u-.64f*v)/a;
            float chord=r*r-u*u-v*v+a*mid*mid;
            if(chord<=0)continue;
            uint32_t bits=(i*32583637u)^(j*412813u)^(seed*5234321u);
            bits=(bits^(bits>>16))*0x7feb352du;
            if((bits>>24)>105.f*chord/(r*r))continue;
            float h=y+mid+sqrt(chord/a);
            auto& value=depth[j*W+i];
            value=min(value,uint16_t(clamp((65.f-h)*(65535.f/128.f)+.5f,0.f,65535.f)));
        }
}
void raster(const Face& f){
    // Transparent glass and water transmit direct light.
    if(f.material==4||f.material==7||f.material==13||f.material==46)return;
    if((f.material>=21 && f.material<=23)||f.material==44)return;
    float x=f.x/16.f,y=f.y/16.f,z=f.z/16.f;
    float w=f.du/16.f,h=f.dv/16.f;
    Point a=sunPoint(x,y,z);
    Point b=f.side<4?sunPoint(x+w,y,z):sunPoint(x,y,z+w);
    Point c=f.side<2?sunPoint(x,y,z+h):sunPoint(x,y+h,z);
    float ux=b.x-a.x,uz=b.z-a.z,vx=c.x-a.x,vz=c.z-a.z;
    float inv=1.f/(ux*vz-uz*vx);
    int x0=max(0,int(floor(a.x+min(0.f,ux)+min(0.f,vx))));
    int z0=max(0,int(floor(a.z+min(0.f,uz)+min(0.f,vz))));
    int x1=min(W,int(ceil(a.x+max(0.f,ux)+max(0.f,vx))));
    int z1=min(H,int(ceil(a.z+max(0.f,uz)+max(0.f,vz))));
    for(int j=z0;j<z1;j++)for(int i=x0;i<x1;i++){
        float dx=i+.5f-a.x,dz=j+.5f-a.z;
        float u=(dx*vz-dz*vx)*inv,v=(dz*ux-dx*uz)*inv;
        if(min(u,v)<-1.e-4f||max(u,v)>1.0001f)continue;
        float wy=y+v*(c.y-y);
        int tx=int(floor(x+(f.side<4?u*w:(f.side==5?-.02f:.02f))));
        int tz=int(floor(z+(f.side<2?v*h:f.side<4?(f.side==3?-.02f:.02f):u*w)))+128;
        int ty=int(floor(wy+(f.side<2?(f.side==1?-.02f:.02f):0)))+63;
        if(unsigned(tx)<608 && unsigned(tz)<400){
            int idx=(tz*608+tx)*16;
            if(unsigned(ty)<128 && (mask[idx+ty/8]&(1<<(ty%8))))continue;
        }
        uint16_t raw=uint16_t(clamp((65.f-wy)*(65535.f/128.f)+.5f,0.f,65535.f));
        auto& value=depth[j*W+i];
        value=min(value,raw);
    }
}
int main(){
    ifstream cut("../../Resources/textures/campus/facades.rg",ios::binary);
    if(!cut.read((char*)mask.data(),mask.size()))return 4;
    ifstream grove("../../Resources/textures/campus/grove.bin",ios::binary);
    if(!grove)return 6;
    float leaf[4];
    uint32_t seed=0;
    while(grove.read((char*)leaf,sizeof(leaf)))crown(leaf[0],leaf[1],leaf[2],leaf[3],++seed);
    if(!seed||grove.gcount())return 7;
    ifstream model("archTriangles.bin",ios::binary);
    if(!model)return 5;
    float p[9];
    while(model.read((char*)p,sizeof(p)))
        triangle(sunPoint(p[0],p[1],p[2]),sunPoint(p[3],p[4],p[5]),sunPoint(p[6],p[7],p[8]));
    for(int pass=0;pass<2;pass++){
        ifstream file("pass"+to_string(pass)+".bin",ios::binary);
        if(!file)return 2;
        Face f;
        while(file.read((char*)&f,sizeof(f)))raster(f);
    }
    ofstream output("depth.bin",ios::binary);
    output.write((char*)depth.data(),depth.size()*2);
    return output?0:3;
}
