#version 300 es
precision highp float;
precision highp int;
precision highp sampler2DArray;
uniform sampler2DArray materials;
uniform vec3 eye;
uniform float day;
in vec3 world;
in vec3 normal;
in vec3 local;
flat in vec3 extent;
flat in vec3 center;
flat in float tone;
flat in int mat;
out vec4 fragColor;
float grain(vec2 p){
    vec3 v=fract(vec3(p.xyx)*vec3(.1031,.11369,.13787));
    v+=dot(v,v.yzx+19.19);
    return fract((v.x+v.y)*v.z);
}
void main(){
    vec3 n=normalize(normal);
    vec3 v=normalize(eye-world);
    if(dot(n,v)<0.)n=-n;
    float seed=grain(floor(center.xz*12.9)+floor(center.y*7.));
    vec3 p=local*extent;
    bool vertical=extent.y>max(extent.x,extent.z);
    bool across=extent.z>extent.x;
    vec2 st=vertical?vec2(p.y,p.x+p.z):(across?vec2(p.z,p.x+p.y):vec2(p.x,p.z+p.y));
    st+=vec2(.1,.7)+seed*vec2(11.11,17.64);
    int m=mat;
    bool wood=m==19||m==20||m==24;
    bool cloth=m==21||m==35||m==36;
    vec3 base=vec3(.19,.218,.238);
    float rough=.42;
    vec2 uv=st*vec2(.38,.74);
    vec2 dx=dFdx(uv),dy=dFdy(uv);
    if(wood){
        vec3 sampleWood=textureGrad(materials,vec3(uv,7.),dx,dy).rgb;
        float fibre=dot(sampleWood,vec3(.41,.52,.07));
        vec3 oak=m==24?vec3(.85,.685,.49):vec3(.746,.534,.331);
        if(m==20)oak=vec3(.478,.27,.145);
        base=oak*(.55+1.173*fibre)*(.944+.097*seed);
        float endGrain=vertical?abs(n.y):(across?abs(n.z):abs(n.x));
        base*=1.-.108*endGrain;
        base*=.89+.11*smoothstep(-1.,-.67,n.y);
        rough=.66;
    }else if(cloth){
        vec3 fabric=textureGrad(materials,vec3(uv*2.,2.),dx*2.,dy*2.).rgb;
        base=m==21?mix(vec3(.205,.357,.418),vec3(.292,.491,.569),seed):m==35?vec3(.759,.792,.81):vec3(.957,.923,.846);
        float seam=max(abs(local.x),abs(local.z));
        float crease=sin(st.y*23.+sin(st.x*8.5))*.034+sin(st.x*42.+sin(st.y*19.)*1.1)*.012;
        base*=.937+.17*fabric.r+crease-.16*exp(-abs(seam-.927)*90.);
        rough=.94;
    }else{
        if(m==3)base=vec3(.133,.163,.174);
        if(m==29)base=vec3(.753,.789,.792);
        if(m==32)base=vec3(.672,.157,.091);
        if(m==33)base=vec3(.089,.243,.418);
        if(m==34)base=vec3(.057,.067,.078);
    }
    float h=world.y+53.;
    bool school=center.x>190.&&center.x<402.&&h>15.5;
    bool residence=center.x>420.&&h>13.;
    float floorHeight=school?mod(h+2.01,6.):residence?mod(h-(center.z>30.?15.:14.)+.01,6.):(center.x>419.?h:h-8.);
    float ao=(.56+.44*smoothstep(0.,.29,floorHeight))*(.89+.11*local.y);
    if(wood||cloth)ao=mix(ao,1.,.36);
    float bounce=.22+.14*n.y;
    float lamp=max(0.,dot(n,normalize(vec3(.23,1.,-.32))));
    vec3 light=(vec3(.84,.76,.662)+vec3(.16,.185,.218)*day)*(.31+bounce+.307*lamp);
    float windowLight=smoothstep(86.,96.,world.z)*(1.-smoothstep(96.,99.,world.z));
    float slat=smoothstep(.036,.126,abs(fract((world.x+.65*h-world.z*.14)*.59)-.5));
    float sun=school?windowLight*(.18+.82*slat):.295;
    vec3 dir=normalize(vec3(-.56,.85,1.));
    float nl=max(0.,dot(n,dir));
    light+=day*(vec3(.079,.114,.145)+vec3(.63,.495,.32)*nl*sun);
    vec3 reflectDir=reflect(-v,n);
    float shine=pow(max(dot(reflectDir,dir),0.),mix(63.,9.,rough));
    float fresnel=pow(1.-clamp(dot(n,v),0.,1.),3.);
    vec3 spec=vec3(1.,.86,.692)*(.172*shine+.239*fresnel+max(0.,reflectDir.y)*.064)*(1.-rough*.84);
    vec3 color=base*light*ao*tone+spec;
    fragColor=vec4(color,1.);
}
