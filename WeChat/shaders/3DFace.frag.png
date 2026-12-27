#version 300 es
precision highp float;
precision highp int;
precision highp sampler2DArray;
precision highp sampler2DShadow;
uniform sampler2DArray textureSampler;
uniform sampler2DArray materials;
uniform sampler2DShadow sunMap;
uniform sampler2DArray ambientMap;
uniform sampler2DArray nightMap;
uniform highp sampler2D skyLight;
uniform highp usampler2D replaced;
uniform float treeLimit;
uniform vec3 eye;
uniform float day;
uniform int mode;
flat in int side;
flat in int blockId;
centroid in vec3 world;
in vec2 uv;
out vec4 fragColor;

const vec3 sun=vec3(-.86,1.,.64);
const vec3 normals[6]=vec3[6](vec3(0,-1,0),vec3(0,1,0),vec3(0,0,-1),vec3(0,0,1),vec3(-1,0,0),vec3(1,0,0));

float directVisibility(vec3 normal) {
    // The light is orthographic. A receiver normal offset keeps walls from shadowing themselves.
    vec3 p=world+normal*.24;
    vec2 coord=(p.xz+vec2(16.,212.)-(p.y+53.)*sun.xz)/vec2(720.,512.);
    float d=(65.-p.y-.075)/128.;
    vec2 dp=.59/vec2(3600.,2560.);
    return .25*(texture(sunMap,vec3(coord+dp,d))+texture(sunMap,vec3(coord-dp,d))+
                texture(sunMap,vec3(coord+vec2(dp.x,-dp.y),d))+texture(sunMap,vec3(coord+vec2(-dp.x,dp.y),d)));
}
float ambientVisibility(vec3 normal) {
    vec3 p=world+.56*normal;
    vec2 st=(p.xz+vec2(0.,128.))/vec2(608.,400.);
    float l=clamp(p.y+62.5,0.,79.);
    return mix(texture(ambientMap,vec3(st,floor(l))).r,texture(ambientMap,vec3(st,ceil(l))).r,fract(l));
}
float localLighting(vec3 p) {
    vec2 st=(p.xz+vec2(0.,128.))/vec2(608.,400.);
    float y=clamp((p.y+62.)*.5,0.,39.);
    return mix(texture(nightMap,vec3(st,floor(y))).r,texture(nightMap,vec3(st,ceil(y))).r,fract(y));
}
float hash(vec2 p){
    vec3 q=fract(vec3(p.xyx)*vec3(.1031,.1030,.0973));
    q+=dot(q,q.yzx+33.33);
    return fract((q.x+q.y)*q.z);
}
float lum(vec3 c){return dot(c,vec3(.25,.60,.15));}
float seam(vec2 p,float width,vec2 dd){
    vec2 a=abs(fract(p+.5)-.5);
    vec2 v=1.-smoothstep(vec2(width)-.55*dd,vec2(width)+.55*dd,a);
    v*=1.-smoothstep(vec2(.14),vec2(.55),dd);
    return max(v.x,v.y);
}
void main(){
    int b=blockId;
    if(treeLimit>0.&&((b>=21&&b<=23)||b==44))discard;
    vec3 n=normals[side];
    // Select the block owning this fragment, even on a merged face crossing the cut.
    ivec3 cell=ivec3(floor(world-n*.02))+ivec3(0,63,128);
    uvec4 removed=texelFetch(replaced,clamp(cell.xz,ivec2(0),ivec2(607,399)),0);
    int level=clamp(cell.y,0,127);
    if(treeLimit>0. && (removed[level>>5] & (1u<<uint(level&31)))!=0u)discard;
    vec3 toEye=eye-world;
    float dist=max(.001,length(toEye));
    vec3 v=toEye/dist;
    if(mode!=0 && dot(n,v)<0.)n=-n;
    float ndl=dot(normalize(sun),n);
    float vis=directVisibility(n);
    float ao=ambientVisibility(n);
    vec2 dx=dFdx(uv),dy=dFdy(uv);
    vec2 dd=max(abs(dx)+abs(dy),vec2(.0001));
    vec3 origCoord=vec3((vec2(float(side),0.)+fract(uv))/vec2(6.,1.),float(b-1));
    vec4 original=textureGrad(textureSampler,origCoord,dx/vec2(6.,1.),dy/vec2(6.,1.));
    bool leaf=(b>=21 && b<=23)||b==44;
    bool window=b==4||b==7||b==46;
    bool brick=b==3||b==8||b==36||b==37||b==39;
    bool turf=(b==6||b==30||b==48||b==56);
    bool road=(side<2 && (b==1||b==5||b==10||b==11||b==12||b==33||b==34||b==35||b==38||b==41||b==42));
    bool trim=b==1 && world.y> -52.99;
    float alpha=1.;
    bool bark=b==24||b==43;
    float scale=brick?.34:road?.28:turf?.31:bark?.56:.25;
    float layer=brick?0.:road?1.:turf?3.:bark?6.:2.;
    vec3 detail=textureGrad(materials,vec3(uv*scale,layer),dx*scale,dy*scale).rgb;
    float grain=lum(detail);
    vec3 base=original.rgb;
    if(brick || road){
        vec3 normalSample=textureGrad(materials,vec3(uv*scale,brick?4.:5.),dx*scale,dy*scale).xyz*2.-1.;
        vec3 t=side<4?vec3(1,0,0):vec3(0,0,1);
        vec3 bitan=side<2?vec3(0,0,-1):vec3(0,1,0);
        vec3 perturbed=normalize(n+1.27*(normalSample.x*t+normalSample.y*bitan));
        ndl=dot(normalize(sun),perturbed);
        grain*=.92+.08*normalSample.z;
    }
    if(brick) {
        base=detail*vec3(1.189,.94,.825)+vec3(.034,.012,.017);
        base*=.955+.045*sin(.83*world.y+.23*uv.x);
    } else if(turf) {
        vec2 turned=mat2(.811,.585,-.585,.811)*uv;
        vec3 earth=textureGrad(materials,vec3(turned*.094,8.),dx*.094,dy*.094).rgb;
        float patchy=textureGrad(materials,vec3(turned*.023,3.),dx*.023,dy*.023).g;
        float value=grain*.65+lum(earth)*.35;
        base=mix(vec3(.09,.244,.109),vec3(.519,.61,.22),clamp(value*1.49+patchy*.41-.33,0.,1.));
        base*=vec3(.86,.922,.97)*(.74+.61*value+.22*(patchy-.4));
        vec2 bump=textureGrad(materials,vec3(uv*.56,5.),dx*.56,dy*.56).xy-.5;
        ndl=dot(normalize(sun),normalize(n+vec3(bump.x,0.,bump.y)*.87));
        if(b==30||b==48)base*=vec3(.83,.946,1.09);
    } else if (road) {
        base=mix(vec3(grain),detail,.26)*1.30;
        if(b==1||b==5||b==12||b==38)base*=vec3(.80,.85,.90);
        if(b==10||b==41||b==42)base*=1.15;
    } else if(leaf) {
        if(dist<treeLimit*.77 || original.a<.37)discard;
        float seed=hash(floor(uv*8.));
        base=mix(vec3(.064,.161,.08),vec3(.302,.474,.131),seed*.58+ao*.35);
        base*=.83+.3*grain;
    } else if(bark){
        float edge=2.*fract(uv.x)-1.;
        base=detail*vec3(.86,.73,.66)*(.93-.22*edge*edge);
    } else if(b==45||b==9||b==57||(b>=59&&b<=61)) {
        float line=textureGrad(materials,vec3(uv*vec2(1.5,.13),2.),dx*vec2(1.5,.13),dy*vec2(1.5,.13)).r;
        base=vec3(.72,.5,.31)*(.21+line*1.42);
    } else if(b==1||b==5||b==10||b==11||b==12||b==14||b==19||b==20||b==25||b==27||b==33||b==34||b==35||b==38||b==41||b==42||b==51||b==52||b==58||b==67){
        base=vec3(.87,.836,.756)*(.64+.72*grain);
        if(b==14)base=vec3(.27,.287,.31)*(.55+.85*grain);
        if(b==5||b==11||b==33||b==34||b==35||b==38)base*=.78;
    } else {
        base=mix(base,vec3(lum(base)),.28)*(.64+.65*grain);
    }
    float light=vis*max(ndl,0.);
    if(side==1 && abs(world.y+53.)<.011 && world.x>=64. && world.x<147. && world.z> -21. && world.z<188.){
        vec2 q=abs(world.xz-vec2(105.5,80.5));
        float px=max(.001,max(dd.x,dd.y));
        if(q.x<29.5 && q.y<62.5 && (b==25 || turf)){
            float stripe=.5+.5*sin(world.z*1.0472);
            float t=textureGrad(materials,vec3(uv*.466,3.),dx*.466,dy*.466).g;
            base=mix(vec3(.169,.375,.131),vec3(.279,.483,.155),stripe)*(.68+.86*t);
            float sideLine=max(q.x-29.,q.y-62.);
            float boxLine=max(q.x-17.,46.-q.y);
            float smallBox=max(q.x-8.,57.-q.y);
            float field=min(abs(sideLine),min(q.y,abs(length(q)-9.15)));
            field=min(field,min(abs(boxLine),abs(smallBox)));
            field=min(field,max(abs(length(q-vec2(0.,51.))-9.15),q.y-46.));
            field=min(field,min(length(q-vec2(0.,51.)),length(q))-.165);
            base=mix(base,vec3(.89,.92,.763),1.-smoothstep(.079-.44*px,.079+.44*px,field));
        }else if(b==25||b==28){
            float track=length(vec2(q.x,max(0.,q.y-62.)));
            float marks=abs(fract((track-29.5)/2.+.5)-.5)*2.;
            float lanes=1.-smoothstep(.063-.43*px,.063+.43*px,marks);
            base=mix(vec3(.634,.232,.146)*(.78+.44*grain),vec3(.957,.898,.794),lanes);
        }
    }
    if(leaf)light=vis*(.25+.63*abs(ndl));
    vec3 bounce=mix(vec3(.283,.317,.379),vec3(.67,.746,.843),ao*ao)*(.92+.08*n.y);
    vec3 shade=bounce+vec3(.84,.66,.425)*light;
    float warm=day<.999?localLighting(world+n*.48):0.;
    vec3 dusk=vec3(.279,.38,.563)*(.68+.43*ao)+vec3(.96,.65,.355)*warm;
    vec3 color=base*mix(dusk,shade,day);
    if(leaf)color*=.67+.33*day;
    if(trim){
        float lines=seam(uv*vec2(.5,1.),.008,dd*vec2(.5,1.));
        base=vec3(.825,.782,.696)*(.72+.53*grain)*(1.-.17*lines);
        if(world.z>246. && world.z<251.5 && world.y< -50.8 && abs(world.x-289.)<22.){
            // Powder-coated metal along the south entrance.
            float rib=seam(uv*vec2(5.,1.),.16,dd*vec2(5.,1.));
            base=mix(vec3(.17,.22,.245),vec3(.40,.424,.415),rib);
        }
        color=base*mix(dusk,shade,day);
    }
    if(window||b==13){
        vec3 refl=reflect(-v,n);
        float fresnel=pow(clamp(1.-abs(dot(v,n)),0.,1.),3.);
        float shine=pow(max(0.,dot(normalize(sun),refl)),90.);
        vec3 env=mix(vec3(.17,.286,.30),vec3(.59,.768,.845),smoothstep(-.34,.23,refl.y));
        vec2 skyUV=vec2(atan(refl.z,refl.x+.000001)*.15915494+.1965,
            acos(clamp(refl.y,0.,1.))*.31830989-.028*smoothstep(0.,.68,refl.y));
        vec3 skyColor=1.-exp(-textureLod(skyLight,skyUV,0.).rgb*vec3(2.46,2.86,3.08));
        env=mix(env,skyColor,smoothstep(.045,.33,refl.y)*.88);
        env+=vec3(1.,.842,.684)*shine;
        if(window){
            float mullion=seam(uv,.029,dd);
            float room=hash(floor(vec2(uv.x*.175,(world.y+53.)/6.))+vec2(float(side)*3.7,1.76));
            vec3 pane=mix(vec3(.095,.196,.216),env,.51+.4*fresnel)*(.48+.31*ao+.20*room+.17*vis);
            pane+=vec3(.15,.136,.118)*smoothstep(.20,.33,refl.y+.06*sin(uv.x*1.5));
            float blind=.79+.125*cos(uv.x*8.+room*4.)+.079*smoothstep(.13,.34,fract(uv.x*.17));
            vec3 night=mix(vec3(.074,.142,.204),vec3(.99,.704,.401)*blind,smoothstep(.44,.77,room));
            color=mix(mix(night,pane,day),vec3(.16,.179,.184)*(.56+.68*day),mullion);
            alpha=(b==4)?1.:mix(.76+.19*fresnel,1.,mullion);
        } else {
            float ripple=textureGrad(materials,vec3(uv*vec2(.12,.71),2.),dx*vec2(.12,.71),dy*vec2(.12,.71)).r;
            color=mix(vec3(.047,.442,.478),env,.15+.56*fresnel)*(.58+.38*vis+.32*(ripple-.5));
            color*=.38+.62*day;
            alpha=.8;
        }
    }
    // Atmospheric perspective coloured by the sun, without a screen-space overlay on labels.
    float fog=1.-exp(-.00152*dist-.000011*dist*dist);
    vec3 haze=mix(vec3(.22,.307,.421),vec3(.787,.828,.867),day);
    color=mix(color,haze,fog);
    color=clamp((color-.43)*1.07+.436,0.,1.);
    fragColor=vec4(color,alpha);
}
