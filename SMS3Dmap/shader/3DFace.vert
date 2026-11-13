#version 300 es
precision mediump float;
precision mediump int;
uniform mat4 MVP;

layout(location = 0) in ivec3 position;
layout(location = 1) in ivec2 delta;
layout(location = 2) in int id;
layout(location = 3) in int sv;
layout(location = 4) in int face;

flat out int v_face;
flat out int v_layer;
out vec2 f_delta;

void main() {
    vec3 world_pos = vec3(position) / 16.0;
    
    float dw = float(delta.x);
    float dh = float(delta.y);
    vec2 size = vec2(dw, dh) / 16.0;
    
    float px = float((position.x % 16 + 16) % 16);
    float py = float((position.y % 16 + 16) % 16);
    float pz = float((position.z % 16 + 16) % 16);
    
    // 复用旧代码的 (u, v) 定义
    int ID = gl_VertexID % 4;
    float u = (ID == 2 || ID == 3) ? 1.0 : 0.0;
    float v = (ID == 0 || ID == 3) ? 1.0 : 0.0;
    
    vec2 uv_start;
    vec3 offset;
    vec2 f_dir;
    
    // 根据旧代码的偏移量逻辑（忽略+=1.0），映射到 1/16 精度
    if (face == 0) { // Down
        offset = vec3((1.0 - u) * size.x, 0.0, (1.0 - v) * size.y);
        uv_start = vec2(px / 16.0, pz / 16.0);
        f_dir = vec2((1.0 - u) * size.x, (1.0 - v) * size.y);
    } else if (face == 1) { // Up
        offset = vec3(u * size.x, 0.0, (1.0 - v) * size.y);
        uv_start = vec2(px / 16.0, (16.0 - pz - dh) / 16.0);
        f_dir = vec2(u * size.x, (1.0 - v) * size.y);
    } else if (face == 2) { // North
        offset = vec3((1.0 - u) * size.x, v * size.y, 0.0);
        uv_start = vec2((16.0 - px - dw) / 16.0, py / 16.0);
        f_dir = vec2((1.0 - u) * size.x, v * size.y);
    } else if (face == 3) { // South
        offset = vec3(u * size.x, v * size.y, 0.0);
        uv_start = vec2(px / 16.0, py / 16.0);
        f_dir = vec2(u * size.x, v * size.y);
    } else if (face == 4) { // West
        offset = vec3(0.0, v * size.y, u * size.x);
        uv_start = vec2(pz / 16.0, py / 16.0);
        f_dir = vec2(u * size.x, v * size.y);
    } else if (face == 5) { // East
        offset = vec3(0.0, v * size.y, (1.0 - u) * size.x);
        uv_start = vec2((16.0 - pz - dw) / 16.0, py / 16.0);
        f_dir = vec2((1.0 - u) * size.x, v * size.y);
    }
    
    f_delta = uv_start + f_dir;
    
    v_face = face;
    v_layer = id - 1;
    gl_Position = MVP * vec4(world_pos + offset, 1.0);
}