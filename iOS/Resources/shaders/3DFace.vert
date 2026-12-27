#version 300 es
precision highp float;
precision highp int;
uniform mat4 MVP;
layout(location=0) in ivec3 position;
layout(location=1) in uvec2 delta;
layout(location=2) in uint id;
layout(location=3) in uint sv;
layout(location=4) in uint face;
flat out int side;
flat out int blockId;
centroid out vec3 world;
out vec2 uv;

void main(){
    int vertex=gl_VertexID%4;
    int u=int(vertex==2||vertex==3);
    int v=int(vertex==0||vertex==3);
    int w=int(delta.x),h=int(delta.y);
    side=int(face);
    blockId=int(id);
    ivec3 p=position;
    switch(side){
        case 0:p+=ivec3(u*w,0,v*h);break;
        case 1:p+=ivec3(u*w,0,(1-v)*h);break;
        case 2:p+=ivec3((1-u)*w,v*h,0);break;
        case 3:p+=ivec3(u*w,v*h,0);break;
        case 4:p+=ivec3(0,v*h,u*w);break;
        case 5:p+=ivec3(0,v*h,(1-u)*w);break;
    }
    world=vec3(p)/16.;
    uv=side<2 ? world.xz : vec2(side<4 ? world.x:world.z,-world.y);
    gl_Position=MVP*vec4(world,1.);
}
