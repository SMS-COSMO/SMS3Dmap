#version 300 es
precision mediump float;
precision mediump int;
//int a[4]={1,2,3,4};
uniform mat4 MVP;
uniform int number;//每个面的小格数量（例：普通面为1，楼梯为4）
uniform int pad;//纹理间距
// 实例数据（对应 GPUFace 结构）
layout(location = 0) in ivec3 position;    // 起始坐标（整数）
layout(location = 1) in ivec2 delta;       // 宽度和高度
layout(location = 2) in int id;             // 方块ID
layout(location = 3) in int sv;             // 特殊值（暂不使用）
layout(location = 4) in int face;           // 面方向

flat out ivec2 TexCoord;//方块纹理坐标
out vec2 f_delta;
flat out ivec2 sdelta;
flat out int visible;

int Face;
int sv_op(int start,int l){//取得sv的从第start开始的l位
    return sv>>(start-1) & (1<<l)-1;
}int sv_op(int n){return sv_op(n,1);}//取得sv的第n位
int turn(int a){//逆时针转
    switch(a%4){
        case 0:return 2;
        case 2:return 1;
        case 1:return 3;
        case 3:return 0;
    }
}
int turn(int a,int n){
    int result=a;
    while(bool(n--))result=turn(result);
    return result;
}
vec3 offset(int facing,vec3 delta){//相对于方块中心的偏移
    switch(Face){
        case 0:return vec3(-delta.x,-delta.z,-delta.y);//下面
        case 1:return vec3(delta.x,delta.z,-delta.y);//上面
        case 2:return vec3(-delta.x,delta.y,-delta.z);//北面
        case 3:return vec3(delta.x,delta.y,delta.z);//南面
        case 4:return vec3(-delta.z,delta.y,delta.x);//西面
        case 5:return vec3(delta.z,delta.y,-delta.x);//东面
    }
}
void main()
{
    Face=number==1?face:gl_VertexID/24;
    vec3 Position=vec3(position);
    ivec2 Delta=delta+ivec2(1,1);
    int ID = number==1?gl_VertexID%4:gl_VertexID%24/6;
    // 计算相对坐标
    int v = int(ID==0||ID==3);
    int u = int(ID==2||ID==3);

    // 根据面方向计算顶点位置
    switch(Face){
        case 0://下面
            Position.x+=float((1-u)*Delta.x);
            Position.z+=float((1-v)*Delta.y);
            break;
        case 1://上面
            Position.x+=float(u*Delta.x);
            Position.y+=1.0;
            Position.z+=float((1-v)*Delta.y);
            break;
        case 2://北面
            Position.x+=float((1-u)*Delta.x);
            Position.y+=float(v*Delta.y);
            break;
        case 3://南面
            Position.x+=float(u*Delta.x);
            Position.y+=float(v*Delta.y);
            Position.z+=1.0;
            break;
        case 4://西面
            Position.z+=float(u*Delta.x);
            Position.y+=float(v*Delta.y);
            break;
        case 5://东面
            Position.x+=1.0;
            Position.y+=float(v*Delta.y);
            Position.z+=float((1-u)*Delta.x);
            break;
    }
    visible=1;
    if(number==1){
        f_delta=vec2(u*Delta.x,(1-v)*Delta.y);//传递纹理坐标偏移
    }else{
        int Id=gl_VertexID%6;
        bool U=Id==2||Id==4||Id==5;
        bool V=Id==0||Id==3||Id==5;
        int del=0;//是否需要下沉半格
        if(bool(u)^^U)Position+=offset(Face,vec3(U?0.5:-0.5,0,0));
        if(bool(v)^^V)Position+=offset(Face,vec3(0,V?0.5:-0.5,0));
        if(id==9){//楼梯
            if(Face>=2){//侧面
                if(Face-2==sv_op(1,2))del=0;
                else if(Face-2==turn(sv_op(1,2),2)){//对面
                    if((ID==1||ID==2)^^bool(sv_op(3)))del=0;
                    else if(ID==1&&bool(sv_op(4)))del=0;
                    else del=1;
                }
                else if(Face-2==turn(sv_op(1,2))){//左面
                    if((ID==3-sv_op(3))&&!bool(sv_op(4)))del=-1;//该小格为空
                    else del=0;
                }
                else//右面
                    if(ID==0+sv_op(3))del=-1;
                    else del=0;
            }else{//上下面
                if(Face==sv_op(3))del=0;
                else{
                    int Id=Face==0?ID:(3-ID);//统一归为“上面”进行处理
                    if(Id==(turn(sv_op(1,2)+1)-1)%4)del=1;//无论是否为转角模式都要下沉的顶点
                    //注：公式g(x)=f(x+1)-1 (mod 4)由deepseek穷举法给出，保证结果正确，但暂时未发现公式形式的意义；
                    //下g(x)=f(2-x) (mod 4)与g(x)=(f^(f(k-1)))(x) (mod 4)同。
                    else if(Id==(turn(2-sv_op(1,2)))%4&&!bool(sv_op(4)))del=1;//非转角模式才要下沉的顶点
                    else del=0;
                }
            }
        }else{//半砖（台阶）
            if(Face==1)Position+=offset(Face,vec3(0,0,-0.5));//上面下沉半格
            if(sv==1)Position+=offset(Face,vec3(0,0,0.5));//如果是上半砖则再上升半格
            del=0;
            if(Face>=2){//侧面
                if(bool(v))del=-1;//舍弃上半部分
            }
        }
        if(del==-1)visible=0;
        else if(del==1)Position+=offset(Face,vec3(0,0,-0.5));
        f_delta=vec2(float(u+int(U))*0.5,float(1-v+1-int(V))*0.5);//传递纹理坐标偏移
        //测试阶段
        //f_delta=vec2(u*Delta.x,(1-v)*Delta.y);
        
    }
    TexCoord=ivec2(((id-1)*6+Face)*(16+pad*2)+pad,pad);
    gl_Position=MVP*vec4(Position,1.0);
    sdelta=Delta;
}