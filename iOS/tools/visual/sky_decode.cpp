#include <cstdio>
#include <fstream>
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_HDR
#include "stb_image.h"

// Feed the Windows graphics test the same floating-point texels as the iOS loader.
int main(){
    int w=0,h=0,n=0;
    auto p=stbi_loadf("Resources/textures/campus/sky.hdr",&w,&h,&n,3);
    if(!p || w!=2048 || h!=1024)return 1;
    std::ofstream output("build/visual/sky.f32",std::ios::binary);
    output.write((const char*)p,w*h*3*sizeof(float));
    stbi_image_free(p);
    return output?0:2;
}
