#version 300 es
precision mediump float;
uniform ivec2 window;
uniform ivec2 atlas_dim;
uniform float scale;//缩放比

layout(location=0) in ivec2 screen_pos;//字符原点在屏幕中的位置
layout(location=1) in ivec2 texture_pos;//字符原点在图集中的位置
layout(location=2) in ivec2 dim;
layout(location=3) in int bitmap_left;//从光标位置到位图左侧边缘的水平偏移
layout(location=4) in int bitmap_top;//从基线到位图顶部的垂直偏移

out vec2 texture_Pos;
void main() {
    int vertexId = gl_VertexID % 4;
    bool u=vertexId==2||vertexId==3;//右
    bool v=vertexId==1||vertexId==2;//下
    
    vec2 texture_dpos;
    texture_dpos.x=float(bitmap_left+int(u)*dim.x);
    texture_dpos.y=float(bitmap_top-int(v)*dim.y);
    
    vec2 position=vec2(screen_pos)+scale*texture_dpos;
    position.x/=float(window.x)/2.0;
    position.y/=float(window.y)/2.0;
    gl_Position=vec4(position,-1,1);
    
    vec2 Texture_pos=vec2(texture_pos)+texture_dpos;
    Texture_pos.x/=float(atlas_dim.x);
    Texture_pos.y/=float(atlas_dim.y);//Texture_pos.y=1.0-Texture_pos.y;
    texture_Pos=Texture_pos;
}