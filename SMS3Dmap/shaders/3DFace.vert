#version 300 es
precision mediump float;
precision mediump int;
uniform mat4 MVP;
layout(location=0) in ivec3 position;
layout(location=1) in ivec2 delta;
layout(location=2) in int id;
layout(location=3) in int sv;
layout(location=4) in int face;
flat out int v_face;
flat out int v_layer;
out vec2 uv_pos;//当前顶点的连续、不折返的 UV 坐标。
//#define debug
#ifdef debug
out vec2 offset_pos;
flat out ivec2 offset_sum;
#endif

void main(){//使用整数以加速
	int ID=gl_VertexID%4;
	int v=int(ID==0||ID==3);
    int u=int(ID==2||ID==3);
	ivec3 Position=position;//顶点坐标
	
    switch(face){
    	case 0:Position+=ivec3(u*delta.x,0,v*delta.y);break;
    	case 1:Position+=ivec3(u*delta.x,0,(1-v)*delta.y);break;
    	case 2:Position+=ivec3((1-u)*delta.x,v*delta.y,0);break;
    	case 3:Position+=ivec3(u*delta.x,v*delta.y,0);break;
    	case 4:Position+=ivec3(0,v*delta.y,u*delta.x);break;
    	case 5:Position+=ivec3(0,v*delta.y,(1-u)*delta.x);break;
    }
    
    if((position.x&15)==0&&(position.y&15)==0&&(position.z&15)==0 && (delta.x&15)==0&&(delta.y&15)==0)uv_pos=vec2(ivec2(u,1-v)*delta)/16.0;//完整方块分治加速
    else{
	    vec3 pf=vec3(Position)/16.0;
	    switch(face){
	        case 0: uv_pos=vec2(pf.x,-pf.z);break;//下，其下面朝北
	        case 1: uv_pos=vec2(pf.x,pf.z);break;//上，其下面朝南
	        case 2: uv_pos=vec2(-pf.x,-pf.y);break;//北
	        case 3: uv_pos=vec2(pf.x,-pf.y);break;//南
	        case 4: uv_pos=vec2(pf.z,-pf.y);break;//西
	        case 5: uv_pos=vec2(-pf.z,-pf.y);break;//东
	    }
    }
    
    gl_Position=MVP*vec4(vec3(Position)/16.0,1.0);
    v_face=face;
    v_layer=id-1;
#ifdef debug
    offset_pos=vec2(u,v)*vec2(delta);
    offset_sum=delta;
#endif
}