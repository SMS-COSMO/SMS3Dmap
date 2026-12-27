#version 300 es
precision mediump float;
in vec2 Pos;
flat in float Width;
flat in float Height;
flat in float R;
flat in vec4 inside_Color;
flat in vec4 border_Color;
flat in float Thickness;
out vec4 fragColor;
float square(float n){return n*n;}
bool in_circle(float r){
	float dx=Width/2.0-R;
	float dy=Height/2.0-R;
	if(square(Pos[0]-dx)+square(Pos[1]-dy)<=square(r))return true;
	else if(square(Pos[0]+dx)+square(Pos[1]-dy)<=square(r))return true;
	else if(square(Pos[0]-dx)+square(Pos[1]+dy)<=square(r))return true;
	else if(square(Pos[0]+dx)+square(Pos[1]+dy)<=square(r))return true;
	else return false;
}
void main(){
	if(abs(Pos[0])<=Width/2.0-R)
		if(abs(Pos[1])<=Height/2.0-Thickness)fragColor=inside_Color;
		else fragColor=border_Color;
	else if(abs(Pos[1])<=Height/2.0-R)
		if(abs(Pos[0])<=Width/2.0-Thickness)fragColor=inside_Color;
		else fragColor=border_Color;
	else if(!in_circle(R))fragColor=vec4(0,0,0,0);
	else if(in_circle(R-Thickness))fragColor=inside_Color;
	else fragColor=border_Color;
}