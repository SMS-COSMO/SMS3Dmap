#version 300 es
precision mediump float;            // 设置中等精度浮点数
precision mediump int;
precision mediump sampler2DArray;
uniform int mode;
flat in int v_face;                     // 接收面方向
flat in int v_layer;                    // 接收纹理数组层
in vec2 f_delta;                         // 接收纹理坐标偏移
flat in int visible;

out vec4 fragColor;                    // 声明颜色输出变量
uniform sampler2DArray textureSampler;      // 纹理采样器
void main()
{
    if(visible==0)discard;
    vec2 local=fract(f_delta);  // 面内局部UV，范围为[0,1)
    vec3 uv = vec3((float(v_face)+local.x)/6.0, local.y, float(v_layer));  // 计算最终纹理坐标
    //vec4 color = texture(textureSampler, uv);  // 从纹理采样颜色
    // 用连续的 f_delta 计算屏幕空间导数，避开 fract 在整数边界处的跳变
    // UV.x 相对世界距离缩放 1/6（每 1 个方块宽 = 1/6 层宽），UV.y 相对世界距离缩放 1
     vec2 dx = dFdx(f_delta);
    vec2 dy = dFdy(f_delta);
    vec2 grad_x = vec2(dx.x / 6.0, dx.y);
    vec2 grad_y = vec2(dy.x / 6.0, dy.y);

    vec4 color = textureGrad(textureSampler, uv, grad_x, grad_y);  // 从纹理采样颜色
    if(mode==0){//不透明模式
        if(color.a<0.99)discard;
    }else if(color.a>=0.99)discard;//透明模式舍弃不透明像素
    fragColor=color;
}