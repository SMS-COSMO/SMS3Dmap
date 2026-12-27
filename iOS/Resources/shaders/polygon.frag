#version 300 es
precision mediump float;
uniform sampler2D TBO;
uniform vec4 color;
uniform int vertex_count;
in vec2 Pos;
out vec4 fragColor;
bool intersecting(vec2 v1,vec2 v2){//判断线段是否经过射线
	if(!(v1.y<=Pos.y&&v2.y>Pos.y||v1.y>=Pos.y&&v2.y<=Pos.y))return false;
	if(v1.x==v2.x)return v1.x>Pos.x;
	float k=(v2.y-v1.y)/(v2.x-v1.x);
	float b=v1.y-k*v1.x;
	return k*Pos.x+b<Pos.y&&k>0.0||k*Pos.x+b>Pos.y&&k<0.0;
}
void main(){//非零环绕算法
	int winding=0;
	for(int i=0;i<vertex_count;i++){
		vec2 v1=texelFetch(TBO,ivec2(i,0),0).xy;
		vec2 v2=texelFetch(TBO,ivec2((i+1)%vertex_count,0),0).xy;
		if(!intersecting(v1, v2))continue;
		winding+=int(sign(v2.y-Pos.y));
	}
	if(winding!=0)fragColor=color;
	else fragColor=vec4(0,0,0,0);
	//fragColor=vec4(1,0,0,1);
}