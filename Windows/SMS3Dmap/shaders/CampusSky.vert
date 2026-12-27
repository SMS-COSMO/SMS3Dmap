#version 300 es
precision highp float;
uniform mat4 MVP;
uniform vec3 eye;
out vec3 ray;

void main() {
    vec2 q = vec2((gl_VertexID == 1) ? 3.0 : -1.0,
                  (gl_VertexID == 2) ? 3.0 : -1.0);
    vec4 farPoint = inverse(MVP) * vec4(q,1.,1.);
    ray = farPoint.xyz - eye * farPoint.w;
    gl_Position = vec4(q, 1., 1.);
}