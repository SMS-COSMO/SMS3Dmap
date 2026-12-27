#version 300 es
precision highp float;
precision highp int;
layout(location=0) in vec3 position;
layout(location=1) in vec2 finish;
layout(location=2) in vec4 direction;
layout(location=3) in vec2 tex;
uniform mat4 MVP;
out vec3 world;
out vec2 uv;
flat out vec3 normal;
flat out int material;
flat out float tone;
flat out float roomId;
void main(){
    world=position/vec3(96.,128.,128.)+vec3(0.,-64.,-128.);
    normal=direction.xyz;
    material=int(finish.x+.5);
    tone=finish.y/160.;
    roomId=floor(direction.w*127.+.5);
    uv=tex;
    gl_Position=MVP*vec4(world,1.);
}
