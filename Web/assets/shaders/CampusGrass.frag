#version 300 es
precision highp float;
precision highp sampler2DShadow;
uniform sampler2DShadow sunMap;
uniform float day;
in vec3 world;
in vec3 pigment;
in float height;
out vec4 fragColor;
void main(){
    vec3 p=world+vec3(0,.18,0);
    vec2 st=(p.xz+vec2(16.,212.)-(p.y+53.)*vec2(-.86,.64))/vec2(720.,512.);
    float sky=texture(sunMap,vec3(st,(65.-p.y-.076)/128.));
    vec3 light=mix(vec3(.208,.286,.411),vec3(.48,.584,.645)+vec3(.679,.52,.345)*sky,day);
    fragColor=vec4(pigment*light*vec3(.79,.894,1.)*(.758+.421*height),1.);
}
