#version 300 es
precision mediump float;
out vec2 Pos;
void main(){
	int id=gl_VertexID%4;
	vec2 vertex=vec2(id==2||id==3?1:-1,id==0||id==3?1:-1);
	Pos=vertex;
	gl_Position=vec4(vertex,-1,1);
}