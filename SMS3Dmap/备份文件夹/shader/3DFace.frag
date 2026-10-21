#version 300 es
precision mediump float;            // 设置中等精度浮点数
precision mediump int;
uniform int mode;
uniform int pad;
flat in ivec2 TexCoord;                      // 接收纹理坐标
in vec2 f_delta;                         // 接收纹理坐标偏移
flat in ivec2 sdelta;                      // 接收宽高
flat in int visible;

out vec4 fragColor;                    // 声明颜色输出变量
uniform sampler2D textureSampler;      // 纹理采样器
uniform int texture_width;
void main()
{
    if(visible==0)discard;
    vec2 uv = vec2(TexCoord) +16.0*( f_delta-vec2(ivec2(f_delta)));  // 计算最终纹理坐标
    uv.x/=float(texture_width);
    uv.y/=float(16+pad*2);
    vec4 color;
    if(false&&(f_delta.x<=0.05||f_delta.y<=0.05||float(sdelta.x)-f_delta.x<=0.05||float(sdelta.y)-f_delta.y<=0.05))color=vec4(1,1,1,1); // 如果接近边界，输出白色
    else color = texture(textureSampler, uv);  // 从纹理采样颜色
    //if(mode==1000)discard;
    if(mode==0){//不透明模式
        if(color.a<0.99)discard;
    }else if(color.a>=0.99)discard;//透明模式舍弃不透明像素
    fragColor=color;
}
