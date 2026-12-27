#version 300 es
precision highp float;
precision highp int;

uniform mat4 MVP;
out vec2 local;
out vec3 normal;
out vec3 world;
flat out int ring;

// Cross section of a glazed enamel badge, a thin gold reveal, and a bronze mounting collar.
const vec2 profile[8]=vec2[8](
    vec2(0.,198.080),vec2(2.04,198.080),vec2(2.07,198.114),vec2(2.13,198.114),
    vec2(2.19,198.073),vec2(2.22,198.045),vec2(2.22,197.82),vec2(2.22,196.63));
void main(){
    int segment=gl_VertexID/6;
    int corner=gl_VertexID-segment*6;
    float theta=float(segment+int(corner==2||corner==4||corner==5))*.06544984695;
    vec2 dir=vec2(cos(theta),sin(theta));
    ring=gl_InstanceID;
    vec2 a=profile[ring], b=profile[ring+1];
    vec2 k=(corner==1||corner==2||corner==4)?b:a;
    local=k.x*dir;
    world=vec3(vec2(289.5,-33.5)+local,196.1+(k.y-196.63)*.34);
    normal=normalize(vec3(dir*(a.y-b.y),b.x-a.x));
    gl_Position=MVP*vec4(world,1.);
}
