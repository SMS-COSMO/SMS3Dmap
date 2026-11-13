#version 300 es
precision mediump float;
precision mediump int;
uniform mat4 MVP;
layout(location=0) in ivec3 position;
layout(location=1) in ivec2 delta;
layout(location=2) in int id;
layout(location=3) in int sv;
layout(location=4) in int face;
flat out int v_face;
flat out int v_layer;
out vec2 uv_pos;//当前顶点的连续、不折返的 UV 坐标。
//#define debug
#ifdef debug
out vec2 offset_pos;
flat out ivec2 offset_sum;
#endif

void main(){
    vec3 world_pos=vec3(position)/16.0;
    vec2 size=vec2(delta)/16.0;
    vec3 p = vec3(position & 15) / 16.0;//当前大面在单个方块内部的归一化起始坐标
    
    int ID=gl_VertexID%4;
    float u=(ID==2||ID==3)?1.0:0.0;
    float v=(ID==0||ID==3)?1.0:0.0;
    
    vec2 uv_start;//当前大面在贴图纹理上的起始 UV 坐标
    vec3 offset;//当前顶点在三维世界空间的偏移向量。
    vec2 offset2;//当前顶点相对于面起点的二维偏移比例。
    
    switch(face){
        case 0: // Down
            offset2=vec2((1.0-u)*size.x,(1.0-v)*size.y);
            offset=vec3(offset2.x,0.0,offset2.y);
            uv_start=vec2(p.x,p.z);
            break;
        case 1: // Up
            offset2=vec2(u*size.x,(1.0-v)*size.y);
            offset=vec3(offset2.x,0.0,offset2.y);
            uv_start=vec2(p.x,1.0-p.z-size.y);
            break;
        case 2: // North
            offset2=vec2((1.0-u)*size.x,v*size.y);
            offset=vec3(offset2.x,offset2.y,0.0);
            uv_start=vec2(1.0-p.x-size.x,p.y);
            break;
        case 3: // South
            offset2=vec2(u*size.x,v*size.y);
            offset=vec3(offset2.x,offset2.y,0.0);
            uv_start=vec2(p.x,p.y);
            break;
        case 4: // West
            offset2=vec2(u*size.x,v*size.y);
            offset=vec3(0.0,offset2.y,offset2.x);
            uv_start=vec2(p.z,p.y);
            break;
        case 5: // East
            offset2=vec2((1.0-u)*size.x,v*size.y);
            offset=vec3(0.0,offset2.y,offset2.x);
            uv_start=vec2(1.0-p.z-size.x,p.y);
            break;
    }
    
    uv_pos=uv_start+offset2;
    v_face=face;
    v_layer=id-1;
    gl_Position=MVP*vec4(world_pos+offset,1.0);
#ifdef debug
    offset_pos=vec2(u,v)*vec2(delta);
    offset_sum=delta;
#endif
}