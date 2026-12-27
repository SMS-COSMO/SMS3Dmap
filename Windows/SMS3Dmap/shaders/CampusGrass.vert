#version 300 es
precision highp float;
precision highp int;
uniform mat4 MVP;
uniform vec3 eye;
uniform float breeze;
uniform highp sampler2D meadow;
out vec3 world;
out vec3 pigment;
out float height;
float noise(vec2 p){
    vec3 q=fract(vec3(p.xyx)*vec3(.1031,.1030,.0973));
    q+=dot(q,q.yzx+33.33);
    return fract((q.x+q.y)*q.z);
}
void main(){
    ivec2 tile=ivec2(floor(eye.xz))+ivec2(gl_InstanceID%32,gl_InstanceID/32)-ivec2(16);
    ivec2 cell=tile+ivec2(0,128);
    if(any(lessThan(cell,ivec2(0)))||any(greaterThanEqual(cell,ivec2(608,400)))){
        gl_Position=vec4(2.,2.,2.,1.);return;
    }
    vec2 cover=floor(texelFetch(meadow,cell,0).rg*255.+.5);
    float y=cover.x-63.;
    vec3 anchor=vec3(float(tile.x)+.5,y,float(tile.y)+.5);
    float d=length(anchor-eye);
    int blade=gl_VertexID/9;
    if(cover.x<.5||d>=15.5||abs(y-eye.y)>9.||float(blade)>max(3.,30.-d*1.86)){
        gl_Position=vec4(2.,2.,2.,1.);return;
    }
    vec2 seed=vec2(tile)+vec2(float(blade)*2.719,float(blade)*.731);
    vec2 offset=vec2(noise(seed),noise(seed.yx+19.13))-.5;
    float r=noise(seed+17.2);
    vec2 p=anchor.xz+offset*.962;
    vec2 dir=vec2(cos(6.283*r),sin(6.283*r));
    const int corners[9]=int[9](0,1,2,2,1,3,2,3,4);
    int corner=corners[gl_VertexID%9];
    float t=corner==4?1.:(corner>=2?.54:0.);
    float variation=sin(dot(p,vec2(.42,.7)))+sin(p.x*.86-p.y*.53);
    float size=(.085+.111*noise(seed+7.13)+.031*variation)*(1.-smoothstep(9.,15.5,d))*mix(1.,.42,cover.y);
    vec2 bend=vec2(.42,.18)*sin(1.89*breeze+dot(p,vec2(.68,.461)))+.56*vec2(dir.y,-dir.x);
    float w=(.012+.009*noise(seed+6.15))*(1.-t*t);
    vec2 tip=t*t*size*bend+dir*((corner%2)==0?-w:w);
    world=vec3(p.x+tip.x,y-.006+t*size,p.y+tip.y);
    pigment=mix(vec3(.264,.419,.119),vec3(.524,.666,.236),.21+.51*r+.112*variation);
    height=t;
    gl_Position=MVP*vec4(world,1.);
}
