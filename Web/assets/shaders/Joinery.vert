#version 300 es
precision highp float;
layout(location=0) in vec3 corner;
layout(location=1) in vec3 orientation;
layout(location=2) in vec4 lo;
layout(location=3) in vec4 hi;
uniform mat4 MVP;
out vec3 world;
out vec3 normal;
out vec3 local;
flat out vec3 extent;
flat out vec3 center;
flat out float tone;
flat out int mat;
void main(){
    vec3 unit=1./vec3(96.,128.,128.);
    extent=(hi.xyz-lo.xyz)*.5*unit;
    center=(hi.xyz+lo.xyz)*.5*unit+vec3(0.,-64.,-128.);
    mat=int(lo.w+.5);
    float soft=mod(hi.w,256.)*.01;
    tone=floor(hi.w/256.)/128.;
    float r=min(min(extent.x,extent.y),extent.z);
    float roundness=min(.089,r*soft);
    vec3 bevel=min(extent,vec3(roundness));
    if(mat==21||mat==35||mat==36)bevel=min(extent,vec3(.14,.12,.15));
    if(mat==19||mat==24)bevel=min(extent,vec3(.052,.022,.052));
    vec3 offset=corner*(extent-bevel)+orientation*bevel;
    normal=orientation;
    local=offset/extent;
    world=center+offset;
    gl_Position=MVP*vec4(world,1.);
}
