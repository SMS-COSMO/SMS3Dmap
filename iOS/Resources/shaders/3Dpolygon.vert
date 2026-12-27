#version 300 es
precision mediump float;
uniform mat4 MVP;
uniform vec3 axis_x;
uniform vec3 axis_y;
uniform vec3 origin;
layout(location=0) in vec2 pos;
out vec2 Pos;
void main(){
	Pos=pos;
	gl_Position=MVP*vec4(pos.x*axis_x+pos.y*axis_y+origin,1);
}