#version 300 es
precision mediump float;
layout(location=0) in vec2 pos;
void main(){
	gl_Position=vec4(pos,-1,1);
}