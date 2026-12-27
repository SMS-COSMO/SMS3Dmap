#version 300 es
precision highp float;
in vec3 ray;
uniform float day;
uniform highp sampler2D skyLight;
out vec4 fragColor;

void main(){
    vec3 v=normalize(ray);
    vec3 sun=normalize(vec3(-.86,1.,.64));
    float h=clamp(v.y,0.,1.);
    float towards=max(0.,dot(v,sun));
    // Orient the photographed sky so the sun agrees with the offline directional shadow.
    vec2 uv=vec2(atan(v.z,v.x+.000001)*.15915494+.1965,
                 acos(h)*.31830989-.028*smoothstep(0.,.68,h));
    vec3 hdr=texture(skyLight,uv).rgb;
    vec3 sky=1.-exp(-hdr*vec3(2.46,2.86,3.08));
    sky+=vec3(.048,.066,.084)+vec3(.45,.30,.145)*pow(towards,9.);
    sky=mix(vec3(.838,.867,.886),sky,smoothstep(.03,.279,h));
    vec3 night=mix(vec3(.365,.446,.574),vec3(.038,.092,.20),1.-exp(-4.25*h));
    night+=min(hdr,vec3(1.))*.07;
    sky=mix(night,sky,day);
    // Low atmospheric relief behind the mapped boundary. No landmarks are inferred.
    float az=atan(v.x,v.z+.00001);
    for(int j=0;j<3;++j){
        float k=float(j);
        float x=az+2.4*k;
        float shape=.042+.016*sin(x*8.)+.009*sin(x*17.+.3)+.004*cos(x*35.)+
                    .002*sin(x*91.)+.0014*sin(x*164.)-.021*k;
        vec3 mist=mix(vec3(.245,.316,.443),vec3(.664,.752,.793),day)-vec3(.047,.034,.032)*k;
        sky=mix(sky,mist,(1.-smoothstep(shape-.003,shape+.004,v.y))*.49);
    }
    sky=mix(sky,mix(vec3(.152,.207,.273),vec3(.537,.612,.625),day),smoothstep(.011,.34,-v.y));
    sky+=vec3(.31,.096,.005)*(4.*day*(1.-day))*exp(-h*5.);
    fragColor=vec4(sky,1.);
}
