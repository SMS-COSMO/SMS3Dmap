#version 300 es
precision highp float;
precision highp int;
uniform highp sampler2D emblem;
uniform vec3 eye;
uniform float day;
in vec2 local;
in vec3 normal;
in vec3 world;
flat in int ring;
out vec4 fragColor;
void main(){
    vec3 n=normalize(normal);
    vec3 L=normalize(vec3(-.86,1.,.64));
    vec3 halfV=normalize(L+normalize(eye-world));
    float d=max(dot(n,L),0.);
    float radiance=pow(max(dot(n,halfV),0.),38.);
    vec4 crest=texture(emblem,.5+local*vec2(.251,-.251));
    vec3 enamel=mix(vec3(.985,.949,.84),crest.rgb,crest.a);
    vec3 brass=vec3(.79,.553,.24)*(.52+.57*d)+radiance*vec3(.78,.65,.44);
    vec3 surface=ring==0?enamel:brass;
    if(ring>4)surface*=.63;
    vec3 color=surface*mix(vec3(.97,.873,.65),vec3(1.,.99,.947),day);
    float dist=length(eye-world);
    float fog=1.-exp(-.0015*dist-.000007*dist*dist);
    fragColor=vec4(mix(color,mix(vec3(.2,.276,.393),vec3(.88,.882,.86),day),fog),1.);
}
