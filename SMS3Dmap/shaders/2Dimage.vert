#version 300 es
precision mediump float;

uniform ivec2 window;       // 窗口尺寸（像素）
uniform ivec2 atlas_dim;    // 图集尺寸（像素）

layout(location=0) in ivec2 pos;         // 图像屏幕中心（像素，屏幕中心为(0,0)，y 向上）
layout(location=1) in ivec2 texture_pos; // 图块左上角（atlas 行 0 = 图块视觉底部）
layout(location=2) in ivec2 texture_dim; // 图块尺寸（像素）
layout(location=3) in float scale;       // 缩放

out vec2 texture_Pos;

void main(){
    // 四角顺序：0=左下，1=右下，2=右上，3=左上（TRIANGLE_FAN 顶点顺序）
    vec2 QUAD[4];
    QUAD[0] = vec2(-1.0, -1.0);
    QUAD[1] = vec2( 1.0, -1.0);
    QUAD[2] = vec2( 1.0,  1.0);
    QUAD[3] = vec2(-1.0,  1.0);
    vec2 quad = QUAD[gl_VertexID % 4];

    // 屏幕：pos 为中心，quad * (dim * scale / 2) 为偏移
    vec2 half_dim = vec2(texture_dim) * scale * 0.5;
    vec2 screen_xy = vec2(pos) + quad * half_dim;

    // 像素 -> NDC（与 2Dtext.vert 的变换同构）
    vec2 ndc = screen_xy / (vec2(window) * 0.5);
    gl_Position = vec4(ndc, -1.0, 1.0);

    // 图集 UV：不翻转。atlas 行 0 已对应该图块视觉底部（见 set_image 实现），
    // 恰好等于 GL 纹理 v=0 在底部的约定。
    vec2 min_uv = vec2(texture_pos) / vec2(atlas_dim);
    vec2 max_uv = vec2(texture_pos + texture_dim) / vec2(atlas_dim);
    texture_Pos = mix(min_uv, max_uv, quad * 0.5 + 0.5);
}