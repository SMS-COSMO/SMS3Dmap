#version 300 es
precision mediump float;
uniform float aspect;//屏幕宽高比
uniform int atlas_height;//文字纹理图集高度
uniform int atlas_width;
uniform float text_height;//文字高度（已归一化）

layout(location=0) in vec2 pos;//文字中心坐标（已归一化）
layout(location=1) in int texture_x;//文字纹理x坐标
layout(location=2) in int texture_width;//纹理宽度

out vec2 texture_pos;
void main() {
    int vertexId = gl_VertexID % 4;
    float text_width=text_height*float(texture_width)/(float(atlas_height)*aspect);//文字宽度（已归一化）
    bool u=vertexId==2||vertexId==3;//右
    bool v=vertexId==1||vertexId==2;//下

    gl_Position=vec4(pos[0]+(u?1.0:-1.0)*text_width,
	pos[1]+(v?1.0:-1.0)*text_height,
	-1,1);

    texture_pos=vec2(float(texture_x+int(u)*texture_width)/float(atlas_width),float(int(v)));
}