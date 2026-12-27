#version 300 es
precision highp float;
precision highp int;
precision highp sampler2DArray;
precision highp sampler2DShadow;
uniform sampler2DArray materials;
uniform sampler2DShadow sunMap;
uniform sampler2DArray ambientMap;
uniform sampler2DArray nightMap;
uniform highp sampler2D skyLight;
uniform highp sampler2D contacts;
uniform highp sampler2D emblem;
uniform float breeze;
uniform float horizon;
uniform vec3 eye;
uniform float day;
in vec3 world;
in vec2 uv;
flat in vec3 normal;
flat in int material;
flat in float tone;
flat in float roomId;
out vec4 fragColor;

float hash(vec2 p){
    vec3 q=fract(vec3(p.xyx)*vec3(.1031,.103,.0973));
    q+=dot(q,q.yzx+33.33);
    return fract((q.x+q.y)*q.z);
}
vec3 timber(vec2 uv,float textureValue,float blur){
    return vec3(.81,.633,.431)*(.57+1.39*textureValue);
}
vec3 bookSpines(vec2 st,vec2 dd){
    float row=floor(st.y*1.5);
    float shelf=fract(st.y*1.5);
    float position=st.x*7.5+row*3.2;
    float volume=floor(position);
    float seed=hash(vec2(volume,row));
    float u=fract(position);
    vec3 book=mix(vec3(.196,.295,.344),vec3(.875,.753,.54),smoothstep(.22,.48,seed));
    if(seed>.72)book=vec3(.522,.196,.118);
    if(seed>.87)book=vec3(.161,.385,.331);
    if(seed<.13)book=vec3(.765,.764,.705);
    book*=.7+.4*hash(vec2(volume,2.42));
    if(shelf>.69+.25*hash(vec2(.08-volume,row)))book=vec3(.16,.091,.055);
    if(u<.09)book*=.33;
    if((abs(shelf-.22)<.035||abs(shelf-.49)<.019)&&u>.14&&u<.89)book+=vec3(.39,.325,.211);
    return mix(book,vec3(.439,.362,.296),smoothstep(.056,.25,dd.x));
}
float line(float x,float w,float d){
    return (1.-smoothstep(w-.5*d,w+.5*d,abs(fract(x+.5)-.5)))*(1.-smoothstep(.24,.67,d));
}
float stripe(float u,float width,float pixel){
    return 1.-smoothstep(width-pixel*.48,width+pixel*.48,abs(u));
}
vec3 sportsFloor(vec2 p,float pixel,float grain){
    float centre=p.x<94.5?87.5:p.x<109.?101.5:116.5;
    vec2 q=abs(p-vec2(centre,222.5));
    float outer=max(q.x-6.71,q.y-9.27);
    vec3 c=outer<=0.?vec3(.105,.35,.568):vec3(.123,.22,.314);
    float paint=max(q.x-2.342,4.27-q.y);
    if(paint<0.&&outer<0.)c=vec3(.105,.235,.382);
    float arc=length(q-vec2(0.,8.116))-5.67;
    float key=length(q-vec2(0.,4.27))-1.673;
    float mark=min(abs(outer),min(abs(length(q)-1.673),q.y));
    mark=min(mark,min(abs(arc),min(abs(key),abs(paint))));
    float v=stripe(mark,.055,pixel);
    if(outer>.11)v=0.;
    if(p.x>123.55)c=vec3(.141,.354,.469);
    float hoop=distance(q,vec2(0.,9.88));
    c=mix(c,vec3(.941,.933,.853),v);
    c*=.98-.326*exp(-hoop*hoop*.62)-.12*exp(-abs(q.y-10.6)*1.32);
    return c*(.91+.226*grain);
}
vec2 poolXY(vec2 coord){
    vec2 p=coord-vec2(38.,24.5);
    return vec2(dot(p,vec2(.96917,-.2464)),dot(p,vec2(.2464,.96917)));
}
const vec3 sun=vec3(-.86,1.,.64);
float sunlight(vec3 normal) {
    vec3 p=world+normal*.18;
    vec2 coord=(p.xz+vec2(16.,212.)-(p.y+53.)*sun.xz)/vec2(720.,512.);
    float d=(65.-p.y-.068)/128.;
    vec2 dp=.53/vec2(3600.,2560.);
    return .25*(texture(sunMap,vec3(coord+dp,d))+texture(sunMap,vec3(coord-dp,d))+
                texture(sunMap,vec3(coord+vec2(dp.x,-dp.y),d))+texture(sunMap,vec3(coord+vec2(-dp.x,dp.y),d)));
}
float field(sampler2DArray tex,vec3 p,float stepSize) {
    vec2 st=(p.xz+vec2(0.,128.))/vec2(608.,400.);
    float y=clamp((p.y+63.)*stepSize-.5,0.,79.*stepSize);
    return mix(texture(tex,vec3(st,floor(y))).r,texture(tex,vec3(st,ceil(y))).r,fract(y));
}
void main(){
    int m=material;
    vec3 v=eye-world;
    float dist=max(length(v),.001);
    v/=dist;
    vec3 n=normalize(normal);
    if(dot(n,v)<0.)n=-n;
    if(m>=49){
        float d=length(eye.xz-world.xz);
        if(d<max(65.,horizon-29.)||horizon<155.)discard;
        vec2 st=vec2(uv.x*.154,(world.y+53.)/6.);
        vec2 bay=abs(fract(st)-vec2(.5,.64));
        float room=hash(floor(st));
        float window=1.-smoothstep(.218,.308,max(bay.x*.79,bay.y));
        window*=smoothstep(10.,15.,world.y+53.);
        vec3 stone=m==50?vec3(.37,.381,.386):vec3(.514,.254,.174);
        vec3 sky=mix(vec3(.221,.337,.422),vec3(.416,.49,.537),room);
        vec3 a=mix(stone,sky,window)*(.59+.52*max(0.,dot(n,normalize(sun))));
        vec3 b=vec3(.096,.13,.18)+window*smoothstep(.6,.84,room)*vec3(.66,.421,.19);
        vec3 air=mix(vec3(.303,.395,.529),vec3(.787,.828,.867),day);
        float visibility=exp(-.00152*d-.000011*d*d)*(1.-smoothstep(398.,501.,d));
        fragColor=vec4(mix(air,mix(b,a,day),visibility),1.);
        return;
    }
    float vis=sunlight(n);
    float ao=field(ambientMap,world+n*.84,1.);
    vec2 dx=dFdx(uv),dy=dFdy(uv);
    vec2 dd=max(abs(dx)+abs(dy),vec2(.0001));
    vec3 light=normalize(sun);
    bool brick=m==0||m==12;
    vec2 scale=brick?vec2(.41):m==7?vec2(.244):m==16?vec2(.89,.52):m==17?vec2(.31):vec2(.267);
    vec3 tex=textureGrad(materials,vec3(uv*scale,brick?0.:m==7?1.:m==16?6.:m==17?3.:2.),dx*scale,dy*scale).rgb;
    float g=dot(tex,vec3(.25,.6,.15));
    vec3 bump=n;
    float panel=max(line(uv.x*.55,.005,dd.x*.55),line(uv.y*1.12,.008,dd.y*1.12));
    float pixel=max(max(dd.x,dd.y),.0001);
    vec3 base=vec3(.805,.784,.75)*(.79+.47*g)*(1.-.21*panel);
    if(m==5){
        float seam=line(uv.x*1.88,.039,dd.x*1.88);
        float tile=line(uv.y*3.95,.027,dd.y*3.95);
        base=vec3(.227,.265,.294)*(.676+.63*g)*(1.-seam*.265-.21*tile);
        base+=vec3(.078,.089,.092)*line(uv.x*1.88+.12,.046,dd.x*1.88);
    }
    if(brick||m==7){
        vec3 t=abs(n.x)>.72?vec3(0,0,1):vec3(1,0,0);
        vec3 b=abs(n.y)>.72?vec3(0,0,1):vec3(0,1,0);
        vec2 relief=textureGrad(materials,vec3(uv*scale,brick?4.:5.),dx*scale,dy*scale).xy*2.-1.;
        bump=normalize(n+1.07*(relief.x*t+relief.y*b));
    }
    if(brick){
        base=tex*vec3(1.219,.876,.742)+vec3(.026,.018,.02);
        if(m==12)base=base*vec3(.94,.88,.85)+vec3(.046,.004,.004);
        base*=.97+.025*sin(.73*uv.y+uv.x*.94)+.026*sin(uv.y*1.3-uv.x*.38);
        base*=.86+.14*smoothstep(.0,2.,world.y+53.);
    } else if(m==2)base=vec3(.86,.846,.805)*(.89+.29*g);
    else if(m==3)base=vec3(.103,.139,.15)*(.72+.68*g);
    else if(m==15)base=vec3(.286,.31,.317)*(.7+.69*g);
    else if(m==6)base=vec3(.405,.415,.412)*(.5+1.18*g)*(1.-.3*panel);
    else if(m==7)base=mix(vec3(g),tex,.21)*vec3(1.08,1.11,1.135);
    else if(m==9)base=vec3(.69,.518,.30)*(.7+.66*g);
    else if(m==10)base=vec3(.24,.25,.25)*(.43+.94*line(uv.y*6.,.24,dd.y*6.));
    else if(m==13)base=vec3(.48,.268,.163)*(.64+.73*g);
    else if(m==14)base=vec3(.943,.93,.879);
    else if(m==16)base=tex*vec3(.94,.8,.67);
    else if(m==17)base=mix(vec3(g)*vec3(.7,1.03,.374),tex*vec3(.68,.97,.69),.43);
    if(m>=19){
        vec2 ws=vec2(.17,.295);
        vec3 wood=textureGrad(materials,vec3(uv*ws,7.),dx*ws,dy*ws).rgb;
        vec3 oak=timber(uv,dot(wood,vec3(.55,.37,.08)),dd.y);
        if(m==19)base=oak;
        if(m==20)base=oak*vec3(.63,.529,.491);
        if(m==21)base=vec3(.243,.428,.508)*(.89+.33*g);
        if(m==22)base=vec3(.938,.915,.86)*(.953+.123*g);
        if(m==23)base=vec3(.093,.246,.208)*(.78+.52*g);
        if(m==24)base=oak*vec3(1.08,1.13,1.29);
        if(m==25)base=oak*(.9+.13*hash(floor(uv*vec2(.37,5.))))*(1.-.19*line(uv.y*5.,.024,dd.y*5.));
        if(m==26)base=sportsFloor(world.xz,pixel,g);
        if(m==27)base=vec3(.762,.866,.887)*(.92+.21*g)*(1.-.36*max(line(uv.x*4.,.024,dd.x*4.),line(uv.y*4.,.024,dd.y*4.)));
        if(m==28)base=bookSpines(uv,dd);
        if(m==29)base=vec3(.822,.851,.858);
        if(m==31)base=vec3(.42,.65,.683);
        if(m==32)base=vec3(.796,.205,.113);
        if(m==33)base=vec3(.097,.301,.54);
        if(m==34)base=vec3(.068,.086,.097);
        if(m==35)base=vec3(.749,.8,.813)*(.76+.53*g);
        if(m==36)base=vec3(.967,.937,.85);
        if(m==37)base=oak*vec3(.74,.63,.6);
        if(m==38)base=oak*(.55+.44*line(uv.x*7.,.351,dd.x*7.));
        if(m==39)base=vec3(.301,.381,.45)*(.74+.64*g)*(1.-.08*panel);
        if(m==40)base=vec3(1.,.989,.96);
        if(m==41)base=vec3(.184,.672,.79);
        if(m==42){
            float a=world.x*5.+world.z*5.;
            if(min(abs(fract(a+world.y*9.)-.5),abs(fract(a-world.y*9.)-.5))>.104)discard;
            base=vec3(.858,.896,.9);
        }
        if(m==43)base=vec3(.603,.805,.81);
        if(m==44)base=vec3(.734,.293,.209)*(.73+.57*g);
        if(m==45)base=vec3(.803,.785,.732)*(.86+.26*g)*(1.-.122*max(line(uv.x,.009,dd.x),line(uv.y,.009,dd.y)));
        if(m==46)base=vec3(.048,.153,.196);
        if(m==47)base=vec3(.88,.937,.93);
        if(m==48){
            vec2 p=poolXY(world.xz);
            float t=mod(floor(p.y*2.4),6.);
            base=t<2.?vec3(.906,.919,.892):vec3(.872,.152,.071);
            if(abs(p.y)<23.&&abs(p.x)<8.&&t>=2.)base=vec3(.063,.371,.782);
            base*=1.-.38*line(p.y*2.4,.082,pixel*2.4);
        }
    }
    vec3 reflection=reflect(-v,n);
    float fr=pow(1.-clamp(dot(v,n),0.,1.),3.);
    float spec=pow(max(dot(light,reflection),0.),36.)*vis;
    float direct=vis*max(dot(light,bump),0.);
    vec3 bounce=mix(vec3(.253,.284,.348),vec3(.69,.758,.838),ao*ao)*(.91+.1*n.y);
    vec3 shade=bounce+vec3(.793,.647,.465)*direct;
    float warm=day<.999?field(nightMap,world+n*.66,.5):0.;
    vec3 night=vec3(.254,.36,.56)*(.62+.43*ao)+vec3(1.,.658,.345)*warm;
    float h=world.y+53.;
    if(day<.999 && h<10.)night+=vec3(.5,.275,.097)*exp(-.37*abs(h-6.8))*(1.-ao);
    vec3 color=base*tone*mix(night,shade,day);
    bool library=world.x>=259.9 && world.x<=319.1 && world.z>=86.85 && world.z<=95.01 && h>7.98 && h<14.04;
    bool classroom=world.x>=190. && world.x<402. && h>15.97 && h<39. && world.z>22. && world.z<205.;
    bool dorm=world.x>426. && h>13.9 && h<87.;
    bool dining=world.x>419.&&world.x<458. && world.z>=75. && world.z<99.2 && h<6.;
    bool gym=world.x>77.&&world.x<142. && world.z>200. && world.z<241. && h<17.2;
    if(library || ((dorm || classroom || dining || gym) && (m>=19 || m==3||m==15))){
        vec3 bulb=vec3(1.,.809,.584);
        float ceiling=.64+.175*n.y+.08*n.x;
        float radius=.0;
        float rim=1.;
        if(library){
            radius=min(abs(world.z-88.54),abs(world.z-91.25));
            ceiling+=.19*smoothstep(10.,13.8,h);
            rim=.73+.27*smoothstep(0.,.37,abs(h-8.01));
        }else if(classroom||dorm){
            bulb=vec3(.946,.919,.843);
            float level=dorm?mod(h-(world.z>32.?15.:14.)+.02,6.):mod(h+2.02,6.);
            rim=.78+.22*smoothstep(0.,.36,level);
            radius=length(mod(world.xz+1.54,3.08)-1.54);
        }else{
            radius=length(mod(world.xz+2.,4.)-2.);
        }
        float glow=.24*exp(-.59*radius*radius);
        vec3 indoor=bulb*(ceiling+glow)*mix(.92,.69,day)+vec3(.21,.255,.318)*day;
        vec3 lightLevel=max(mix(night,shade,day),indoor);
        color=base*tone*lightLevel*rim;
        if(m==45 || m==39){
            vec2 px=vec2(0.);
            if(library)px=vec2(0.,1742.)+(world.xz-vec2(260.,87.))*16.;
            else if(dining)px=vec2(0.,1880.)+(world.xz-vec2(420.,76.))*7.;
            else if(dorm){
                bool east=world.z>30.;
                px=vec2(1490.,east?1814.:1742.)+(world.xz-(east?vec2(503.,96.):vec2(442.,-2.)))*9.;
            }else if(classroom){
                float idx=floor((h-15.)/6.);
                px=vec2(mod(idx,2.)*1024.,floor(idx/2.)*860.)+(world.xz-vec2(190.,22.))*4.6;
            }
            color*=1.-.77*textureLod(contacts,px/2048.,0.).r;
        }
        if(classroom){
            float transmission=smoothstep(87.,96.,world.z)*(1.-smoothstep(96.,99.,world.z));
            float bars=smoothstep(.045,.12,abs(fract((world.x+.74*h)*.71)-.5));
            color+=base*vec3(.46,.317,.153)*transmission*bars*day*max(n.y,0.);
        }
        if(m==19||m==20||m==25||m==26||m==45)color+=vec3(1.,.879,.722)*(.12*fr+.052*glow);
    }
    if(m==30)color=vec3(1.26,1.053,.819);
    if(m==31)color=mix(color,vec3(.642,.81,.893),.28+fr*.47);
    if(m==46){
        vec2 p=(uv-.5)*vec2(1.751,1.);
        float dist=length(p);
        float gold=textureGrad(emblem,.5+1.81*p,dx*vec2(3.17,1.81),dy*vec2(3.17,1.81)).a;
        float rim=1.-smoothstep(.003,.003+pixel,abs(dist-.309));
        float rule=(1.-smoothstep(.002,.002+pixel,abs(p.y)))*smoothstep(.35,.44,abs(p.x))*(1.-smoothstep(.58,.79,abs(p.x)));
        vec3 bg=mix(vec3(.017,.126,.151),vec3(.029,.335,.294),1.-smoothstep(.0,.96,dist));
        color=mix(bg,vec3(1.,.88,.589),max(gold*step(dist,.28),.6*max(rim,rule)))+.08*fr;
    }
    if(m==26){
        vec2 rp=world.xz+reflection.xz*14./max(.02,reflection.y);
        float beam=exp(-.67*pow(length(mod(rp,vec2(3.5,7.))-vec2(1.75,3.5)),2.));
        color+=vec3(.182,.235,.299)*(.08+.38*fr+.197*beam*(1.-smoothstep(9.,42.,length(rp-world.xz))));
    }
    if(m==41){
        vec2 p=poolXY(world.xz);
        vec2 warp=textureGrad(materials,vec3(uv*.115+vec2(.009,-.013)*breeze,5.),dx*.115,dy*.115).xy-.5;
        vec2 s=p+warp*.42+.064*sin(p.yx*vec2(2.3,3.7)+breeze*.85)+vec2(.104,.042)*breeze;
        vec2 wave=vec2(sin(s.y*4.5+s.x*1.2)+.72*sin(s.x*6.8+s.y*1.97),cos(s.x*3.76-s.y*4.52)+.65*sin(s.y*7.4));
        vec3 r=reflect(-v,normalize(vec3(warp.x*.26+.033*wave.x,1.,warp.y*.18+.042*wave.y)));
        vec2 st=vec2(atan(r.z,r.x+.000001)*.15915494+.1965,acos(clamp(r.y,0.,1.))*.31830989-.021);
        vec3 env=1.-exp(-textureLod(skyLight,st,0.).rgb*vec3(2.3,2.57,2.8));
        vec2 bottom=p+warp*.21-v.xz*1.23+wave*.052;
        float u=abs(fract(bottom.x/3.365)-.5)*3.365;
        float lineMask=max(stripe(u,.108,pixel)*float(abs(bottom.y)<28.),stripe(abs(bottom.y)-27.75,.094,pixel)*float(u<.661));
        float caustic=pow(max(0.,1.-abs(wave.x+.63*wave.y)),7.);
        float shadow=exp(-17.*abs(fract(p.x/3.365+.5)-.5));
        vec3 water=mix(vec3(.027,.543,.698),vec3(.012,.204,.318),lineMask*.83);
        water+=vec3(.135,.23,.216)*caustic;
        water*=.71+.31*vis-.39*shadow;
        float shine=pow(max(dot(r,light),0.),138.);
        color=mix(water,env,.114+.545*fr)+shine*vis;
        color*=mix(vec3(.115,.332,.502),vec3(1.),day);
    }
    if(m==3||m==9||m==15)color+=day*(fr*.14+spec*.48+max(0.,reflection.y)*.071);
    if(m==4||m==11){
        vec3 r=reflection;
        vec2 st=vec2(atan(r.z,r.x+.000001)*.15915494+.1965,acos(clamp(r.y,0.,1.))*.31830989-.021);
        vec3 env=1.-exp(-textureLod(skyLight,st,0.).rgb*vec3(1.86,2.36,2.76));
        env=mix(vec3(.13,.22,.235),env,smoothstep(-.09,.26,r.y));
        float room=hash(vec2(roomId,floor((h-1.)/6.)));
        vec2 slide=uv-vec2(abs(n.x)>.5?v.z:v.x,v.y)*1.32/max(.22,dot(v,n));
        float fin=.5+.5*cos(3.14159*slide.x*2.6);
        float curtain=smoothstep(.65,.85,fract(slide.x*.204+room))*(.4+.6*fin);
        // A low, broken skyline in the reflection gives depth to panes seen at street level.
        float bearing=atan(r.z,r.x+.000001);
        float boundary=.136+.045*sin(bearing*12.)+.042*cos(40.*bearing);
        float other=1.-smoothstep(boundary-.014,boundary+.012,r.y);
        env=mix(env,vec3(.23,.307,.315)+.062*sin(74.*bearing),other*.71);
        vec3 inside=vec3(.069,.13,.151)+vec3(.152,.147,.147)*(room*.64+curtain);
        vec3 pane=mix(inside,env,.39+.46*fr)*(.71+.36*ao+.14*vis)+spec*.59;
        float sill=smoothstep(0.,.27,fract((h-1.)/6.));
        vec3 glow=mix(vec3(.047,.104,.16),vec3(1.,.699,.384),smoothstep(.33,.7,room)*(.5+.14*fin+.14*curtain+.16*sill));
        if(m==11){
            pane=mix(vec3(.465,.626,.647),env,.25)*(.76+.22*ao+.09*vis)+vec3(.08*fr);
            glow=vec3(.16,.254,.34);
        }
        color=tone*mix(glow,pane,day);
    }
    if(m==8)color=mix(vec3(1.31,.923,.565),vec3(.912,.87,.74),day);
    if(m==18)color=vec3(.835,.649,.398)*(.98+.11*day)+vec3(.22*spec);
    float d=length(eye.xz-world.xz);
    if(d>horizon+15.)discard;
    float fog=1.-exp(-.00152*dist-.000011*dist*dist);
    color=mix(color,mix(vec3(.22,.307,.421),vec3(.787,.828,.867),day),fog);
    fragColor=vec4(clamp((color-.43)*1.07+.436,0.,1.),1.);
}
