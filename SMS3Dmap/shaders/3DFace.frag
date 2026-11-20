#version 300 es
precision mediump float;
precision mediump int;
precision mediump sampler2DArray;
uniform int mode;
flat in int v_face;
flat in int v_layer;
in vec2 uv_pos;
out vec4 fragColor;
uniform sampler2DArray textureSampler;
//#define debug
#ifdef debug
in vec2 offset_pos;
flat in ivec2 offset_sum;
#endif

void main(){
#ifdef debug
    if(min(min(offset_pos.x,float(offset_sum.x)-offset_pos.x),min(offset_pos.y,float(offset_sum.y)-offset_pos.y))<=1.0){
        fragColor=vec4(1.0,1.0,1.0,1.0);
        return;
    }
#endif
    vec2 local=fract(uv_pos);
    
    // 纹理采样
    vec3 uv=vec3((float(v_face)+local.x)/6.0,local.y,float(v_layer));
    vec2 dx=dFdx(uv_pos);
    vec2 dy=dFdy(uv_pos);
    vec2 grad_x=vec2(dx.x/6.0,dx.y);
    vec2 grad_y=vec2(dy.x/6.0,dy.y);
    vec4 color=textureGrad(textureSampler,uv,grad_x,grad_y);
    
    if(mode==0){
        //if(color.a<0.99) discard;
    }else if(mode==1){
        if(color.a<0.004) discard;
    }else{
        //if(color.a<0.004) discard;
    }
    fragColor=color;
}