#version 300 es
precision mediump float;
uniform sampler2D u_Texture;
uniform vec4 text_color;
in vec2 texture_pos;

out vec4 fragColor;
void main() {
    float alpha=texture(u_Texture,texture_pos).r;
    fragColor = vec4(text_color.rgb, alpha * text_color.a);
    //fragColor = vec4(1.0, 1.0, 1.0, 1.0);
}