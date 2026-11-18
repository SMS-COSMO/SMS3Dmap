#version 300 es
precision mediump float;
uniform ivec2 window;
layout(location=0) in ivec2 pos;
layout(location=1) in ivec2 dim;
layout(location=2) in vec4 border_color;
layout(location=3) in vec4 inside_color;
layout(location=4) in int thickness;
out vec2 Pos;
flat out ivec2 Dim;
flat out vec4 border_Color;
flat out vec4 inside_Color;
flat out int Thickness;
void main(){
	int vertexId = gl_VertexID % 4;
	bool u=vertexId==2||vertexId==3;//右
    bool v=vertexId==1||vertexId==2;//下
	float dx=float((u?1:-1)*dim.x)/2.0;
	float dy=float((v?1:-1)*dim.y)/2.0;
	gl_Position=vec4((float(pos[0])+dx)/(float(window[0])/2.0),
	(float(pos[1])+dy)/(float(window[1])/2.0),
	-1,1);
	Pos=vec2(dx,dy);
    Dim=dim;
	inside_Color=inside_color;
	border_Color=border_color;
	Thickness=thickness;
}
