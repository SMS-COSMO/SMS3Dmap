#version 300 es
precision highp float;
precision highp sampler2DShadow;
uniform highp sampler2D foliage;
uniform sampler2DShadow sunMap;
uniform highp sampler2DArray nightMap;
uniform vec3 eye;
uniform float day;
in vec2 coord;
flat in vec3 center;
flat in vec3 facing;
flat in vec3 rightDir;
flat in vec3 upDir;
flat in float radius;
out vec4 fragColor;

void main(){
    vec4 material=texture(foliage,coord);
    if(material.a<.314)discard;
    material.rgb/=max(.455,material.a);
    vec2 xy=coord*2.-1.;
    vec3 normal=xy.x*rightDir+xy.y*upDir+(material.r*2.-.91)*facing;
    vec3 p=center+normal*radius;
    vec3 sun=vec3(-.86,1.,.64);
    vec2 st=(p.xz+vec2(16.,212.)-(p.y+53.)*sun.xz)/vec2(720.,512.);
    float visibility=texture(sunMap,vec3(st,(65.-p.y-.29)/128.));
    float facingLight=clamp(.44+.65*dot(normal,normalize(sun))+.26*normal.y,0.,1.);
    float illum=visibility*(.18+.82*facingLight);
    float tint=.5+.5*sin(dot(center,vec3(.431,2.33,.723)));
    float age=.5+.5*sin(dot(center.xz,vec2(.313,.127)));
    vec3 fresh=mix(vec3(.285,.396,.105),vec3(.134,.314,.18),age);
    vec3 green=mix(vec3(.019,.082,.063),fresh,material.g*.73+tint*.27);
    vec3 color=green*(.21+.661*material.r+.38*material.g)+vec3(.259,.302,.103)*illum*(.24+material.b*1.18);
    color+=vec3(.053,.093,.071)*smoothstep(-.68,.83,normal.y);
    float edge=pow(1.-clamp(abs(dot(normal,facing)),0.,1.),3.);
    color+=edge*vec3(.195,.194,.082)*visibility*(.21+.79*material.g);
    color*=.94+.06*cos(center.y*2.3+center.z*.67);
    color+=vec3(.122,.122,.042)*visibility*pow(max(0.,dot(-facing,normalize(sun))),3.);
    if(day<.999){
        vec2 stNight=(p.xz+vec2(0.,128.))/vec2(608.,400.);
        float y=clamp((p.y+62.)*.5,0.,39.);
        float warm=mix(texture(nightMap,vec3(stNight,floor(y))).r,texture(nightMap,vec3(stNight,ceil(y))).r,fract(y));
        color=mix(green*(vec3(.32,.385,.53)+vec3(.95,.62,.32)*warm),color,day);
    }
    float d=length(eye-p);
    vec3 haze=mix(vec3(.20,.276,.393),vec3(.755,.822,.881),day);
    fragColor=vec4(mix(color,haze,1.-exp(-.00152*d-.0000107*d*d)),1.);
}
