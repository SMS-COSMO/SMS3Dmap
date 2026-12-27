#version 300 es
precision mediump float;
uniform sampler2D sampler;
uniform vec4 text_color;
in vec2 texture_Pos;

out vec4 fragColor;
void main() {
    // 1. 采样 SDF 值 (范围 0-1)
    float distance = texture(sampler, texture_Pos).r;

    // 2. 将距离映射回 [-1, 1] 范围 (可选，如果直接使用 0-1 范围也可)
    // float sdf = distance * 2.0 - 1.0;

    // 3. 使用 smoothstep 生成抗锯齿边缘
    //    这里使用 0.5 作为边界，并设置一个小的过渡带 (0.02)
    float alpha = smoothstep(0.45, 0.55, distance);
    
    if (alpha < 0.01) discard;//fragColor = vec4(0,0,0,0.5);//如果透明度为 0，丢弃片段以优化性能
    else fragColor = vec4(text_color.rgb, alpha * text_color.a);//+vec4(0.1,0.1,0.1,0)
    
}
