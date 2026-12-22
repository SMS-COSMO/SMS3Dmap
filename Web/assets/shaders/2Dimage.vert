#version 300 es
precision mediump float;

uniform ivec2 window;       // 窗口尺寸（像素）
uniform ivec2 atlas_dim;    // 图集尺寸（像素）

layout(location=0) in ivec2 pos;         // 图像屏幕中心（像素，屏幕中心为(0,0)，y 向上）
layout(location=1) in ivec2 texture_pos; // 图块在图集中的下边界（v=min 侧，视觉左下角）
layout(location=2) in ivec2 texture_dim; // 图块视觉尺寸（像素）
layout(location=3) in ivec2 src_pos;     // 子矩形偏移，图块视觉左上为原点，y 向下
layout(location=4) in ivec2 src_dim;     // 子矩形尺寸
layout(location=5) in ivec2 dst_dim;     // 屏幕绘制尺寸（像素，最终乘 scale）
layout(location=6) in float scale;       // 缩放
layout(location=7) in ivec2 flip;        // bit0=水平翻转 bit1=垂直翻转

out vec2 texture_Pos;

void main(){
    // 四角顺序：0=左下，1=右下，2=右上，3=左上（TRIANGLE_FAN 顶点顺序）
    vec2 QUAD[4] = vec2[4](
        vec2(-1.0, -1.0), vec2(1.0, -1.0),
        vec2( 1.0,  1.0), vec2(-1.0,  1.0)
    );
    vec2 quad = QUAD[gl_VertexID % 4];

    // ---- 屏幕位置：由 dst_dim 决定绘制尺寸 ----
    vec2 half_dst = vec2(dst_dim) * scale * 0.5;
    vec2 screen_xy = vec2(pos) + quad * half_dst;
    vec2 ndc = screen_xy / (vec2(window) * 0.5);
    gl_Position = vec4(ndc, -1.0, 1.0);

    // ---- 采样区间：由 src_pos / src_dim 决定 UV 范围 ----
    // 用户视角：src_pos 以图块视觉左上为原点，y 向下
    // atlas 约定：图块在 atlas 中的 v=min 侧对应该图块视觉底部（见 write_pixels 倒序写入）
    // 视觉 y=src_pos.y 这一行 -> atlas y = texture_pos.y + (texture_dim.y - src_pos.y - 1)
    // 子矩形占据的 atlas 区间（整数、不含右/上边界）：
    //   x: [texture_pos.x + src_pos.x,                         + src_dim.x)
    //   y: [texture_pos.y + texture_dim.y - src_pos.y - src_dim.y,
    //       texture_pos.y + texture_dim.y - src_pos.y)
    int x_left = texture_pos.x + src_pos.x;
    int y_bot  = texture_pos.y + (texture_dim.y - src_pos.y - src_dim.y);
    int y_top  = y_bot + src_dim.y;

    vec2 uv_min = vec2(x_left,           y_bot) / vec2(atlas_dim);
    vec2 uv_max = vec2(x_left + src_dim.x, y_top) / vec2(atlas_dim);
    vec2 tcoord = quad * 0.5 + 0.5;
    if(flip.x == 1) tcoord.x = 1.0 - tcoord.x;
    if(flip.y == 1) tcoord.y = 1.0 - tcoord.y;
    texture_Pos = mix(uv_min, uv_max, tcoord);
}