#version 300 es
precision mediump float;

uniform sampler2D atlas;
in vec2 texture_Pos;
out vec4 fragColor;

void main(){
    fragColor = texture(atlas, texture_Pos);
}