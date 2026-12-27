#version 300 es
precision highp float;
precision highp int;
uniform mat4 MVP;
// WebGL2 strictly matches integer attribute types with the shader input signedness,
// so delta/id/sv/face are declared unsigned here (they are bound as UNSIGNED_SHORT/BYTE).
layout(location=0) in ivec3 position;
layout(location=1) in uvec2 delta;
layout(location=2) in uint id;
layout(location=3) in uint sv;
layout(location=4) in uint face;
flat out int v_face;
flat out int v_layer;
out vec2 uv_pos;
//#define debug
#ifdef debug
out vec2 offset_pos;
flat out ivec2 offset_sum;
#endif

void main(){
    int ID = gl_VertexID % 4;
    int v = int(ID == 0 || ID == 3);
    int u = int(ID == 2 || ID == 3);
    ivec3 Position = position;
    int ddx = int(delta.x);
    int ddy = int(delta.y);
    int face_i = int(face);

    switch(face_i){
    case 0: Position += ivec3(u * ddx, 0, v * ddy); break;
    case 1: Position += ivec3(u * ddx, 0, (1 - v) * ddy); break;
    case 2: Position += ivec3((1 - u) * ddx, v * ddy, 0); break;
    case 3: Position += ivec3(u * ddx, v * ddy, 0); break;
    case 4: Position += ivec3(0, v * ddy, u * ddx); break;
    case 5: Position += ivec3(0, v * ddy, (1 - u) * ddx); break;
    }

    if((position.x & 15) == 0 && (position.y & 15) == 0 && (position.z & 15) == 0
        && (ddx & 15) == 0 && (ddy & 15) == 0)
        uv_pos = vec2(ivec2(u, 1 - v) * ivec2(ddx, ddy)) / 16.0;
    else{
        vec3 pf = vec3(Position) / 16.0;
        switch(face_i){
        case 0: uv_pos = vec2(pf.x, -pf.z); break;
        case 1: uv_pos = vec2(pf.x, pf.z); break;
        case 2: uv_pos = vec2(-pf.x, -pf.y); break;
        case 3: uv_pos = vec2(pf.x, -pf.y); break;
        case 4: uv_pos = vec2(pf.z, -pf.y); break;
        case 5: uv_pos = vec2(-pf.z, -pf.y); break;
        }
    }

    gl_Position = MVP * vec4(vec3(Position) / 16.0, 1.0);
    v_face = face_i;
    v_layer = int(id) - 1;
#ifdef debug
    offset_pos = vec2(u, v) * vec2(ivec2(ddx, ddy));
    offset_sum = ivec2(ddx, ddy);
#endif
}
