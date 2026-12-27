#version 300 es
precision highp float;
layout(location=0) in vec4 cluster;
uniform mat4 MVP;
uniform vec3 eye;
uniform float range;
uniform float breeze;
uniform float switchRange;
out vec2 coord;
flat out vec3 center;
flat out vec3 facing;
flat out vec3 rightDir;
flat out vec3 upDir;
flat out float radius;

void main(){
    vec3 toEye=eye-cluster.xyz;
    float distanceToEye=length(toEye);
    bool distant=cluster.w<0.;
    float cutoff=min(switchRange,range);
    if(distanceToEye>=range||(!distant&&distanceToEye>=cutoff)||(distant&&distanceToEye<cutoff*.69)){
        gl_Position=vec4(2.,2.,2.,1.);
        return;
    }
    center=cluster.xyz;
    float sway=smoothstep(-51.,-44.,center.y)*.094;
    center.x+=sway*sin(dot(center.xz,vec2(.317,.198))+breeze*1.63);
    center.z+=sway*.48*sin(center.x*.46+center.y*.72+breeze*2.12);
    float t=smoothstep(.69*cutoff,cutoff,distanceToEye);
    radius=abs(cluster.w)*(1.-smoothstep(.90*range,range,distanceToEye))*
        (distant?smoothstep(0.,.73,t)*1.084:1.-smoothstep(.27,1.,t));
    if(radius<.05 || distanceToEye<.24){
        gl_Position=vec4(2.,2.,2.,1.);
        return;
    }
    facing=toEye/distanceToEye;
    vec3 right=normalize(vec3(facing.z,0.,-facing.x)+vec3(.0001,0.,0.));
    vec3 up=cross(facing,right);
    float angle=dot(cluster.xyz,vec3(5.,7.,3.));
    rightDir=right*cos(angle)+up*sin(angle);
    upDir=up*cos(angle)-right*sin(angle);
    coord=vec2(float(gl_VertexID&1),float(gl_VertexID>>1));
    vec2 pos=coord*2.-1.;
    vec3 p=center+radius*(pos.x*rightDir+pos.y*upDir+.14*facing);
    gl_Position=MVP*vec4(p,1.);
}
