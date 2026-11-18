#version 300 es
precision mediump float;
layout(location=0) in vec2 pos;
out vec2 Pos;
void main(){
	Pos=pos;
	gl_Position=vec4(pos,-1,1);
}