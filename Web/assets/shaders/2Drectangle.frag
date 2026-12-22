#version 300 es
precision mediump float;
in vec2 Pos;
flat in ivec2 Dim;
flat in vec4 inside_Color;
flat in vec4 border_Color;
flat in int Thickness;
out vec4 fragColor;
void main(){
	if(abs(Pos.x)>=float(Dim.x)/2.0-float(Thickness)
    	||abs(Pos.y)>=float(Dim.y)/2.0-float(Thickness))
        fragColor=border_Color;
    else fragColor=inside_Color;//inside_Color
    //fragColor=vec4(1,0,0,1);
}
