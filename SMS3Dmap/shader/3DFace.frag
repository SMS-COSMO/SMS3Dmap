#version 300 es
precision mediump float;
precision mediump int;
precision mediump sampler2DArray;
uniform int mode;
flat in int v_face;
flat in int v_layer;
in vec2 f_delta;
out vec4 fragColor;
uniform sampler2DArray textureSampler;

void main() {
    // f_delta 为面内连续平面坐标，fract 取出局部 UV（0~1），避免整块面被拉伸
    vec2 local = fract(f_delta);
    vec3 uv = vec3((float(v_face) + local.x) / 6.0, local.y, float(v_layer));
    // 用连续的 f_delta 求屏幕空间导数，规避 fract 在整数边界处的跳变
    // UV.x 相对世界距离缩放 1/6（每个方块宽 = 1/6 图集宽），UV.y 相对世界距离缩放 1
    vec2 dx = dFdx(f_delta);
    vec2 dy = dFdy(f_delta);
    vec2 grad_x = vec2(dx.x / 6.0, dx.y);
    vec2 grad_y = vec2(dy.x / 6.0, dy.y);
    vec4 color = textureGrad(textureSampler, uv, grad_x, grad_y);
    if (mode == 0) { // 不透明模式：丢弃透明像素
        if (color.a < 0.99) discard;
    } else if (color.a >= 0.99) discard; // 透明模式：丢弃完全不透明像素
    fragColor = color;
}
