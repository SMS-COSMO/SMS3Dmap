#pragma once
#include <array>
#define _USE_MATH_DEFINES
#include <math.h>
#include <stdexcept>
#include<type_traits>

using namespace std;

float distance(float a,float b) { return sqrt(a*a+b*b); }
float distance(float a,float b,float c) { return sqrt(a*a+b*b+c*c); }
/*using ivec2=pair<int,int>;*/
struct ivec2{
    union{
        struct{int first,second;};//与pair<int,int>兼容
        struct{
            int x;
            union{int y,z;};
        };
    };
	ivec2(pair<int,int> p):x(p.first),y(p.second){}
    ivec2(pair<float,float> p):x(floor(p.first)),y(floor(p.second)){}
	ivec2(int x=0,int y=0):x(x),y(y) {}
    template<typename T1,typename T2>
    ivec2(T1 x,T2 y):x(static_cast<int>(x)),y(static_cast<int>(y)) {}
	bool operator==(const ivec2& other) const {return x==other.x&&y==other.y;}
	ivec2 operator+(const ivec2& other) const {return ivec2(x+other.x,y+other.y);}
	ivec2 operator-()const { return ivec2(-x,-y); }
    ivec2 operator-(const ivec2& other) const { return *this+(-other); }
};
namespace std{
	template <>
	struct hash<ivec2> {
		size_t operator()(const ivec2& p) const noexcept {
			// 使用简单异或组合哈希值
			// 注意：这种方式计算速度快，但分布均匀性较差
			return hash<int>{}(p.x)^(hash<int>{}(p.y)<<1);
		}
	};
}
struct vec2{
    union{
        struct{ float first,second; };//与pair<float,float>兼容
        struct{
            float x;
            union{float y,z;};
        };
    };
    vec2(pair<int,int> p):x(p.first),y(p.second){}
    vec2(pair<float,float> p):x(p.first),y(p.second){}
    vec2(float x=0,float y=0):x(x),y(y) {}
    template<typename T1,typename T2>
    vec2(T1 x,T2 y):x(static_cast<float>(x)),y(static_cast<float>(y)) {}
    bool operator==(const vec2& other) const { return x==other.x&&y==other.y; }
    vec2 operator+(const vec2& other) const { return vec2(x+other.x,y+other.y); }
    vec2 operator-()const { return vec2(-x,-y); }
    vec2 operator-(const vec2& other) const { return *this+(-other); }
};
struct vec4;struct vec3;
struct ivec3{
    union{
        array<int,3> v;
        struct{ int x,y,z; };
    };

    ivec3(int x=0,int y=0,int z=0):x(x),y(y),z(z) {}
    ivec3(const vec3& v);
    int& operator[](int i) { return v[i]; }
    ivec3 operator+(const ivec3& other) const {
        return ivec3(x+other.x,y+other.y,z+other.z);
    }
    bool operator==(const ivec3& other) const {
        return x==other.x&&y==other.y&&z==other.z;
    }
};
inline ivec3 operator*(float k,ivec3 v){ return ivec3(k*v[0],k*v[1],k*v[2]); }
inline ivec3 operator*(ivec3 v,float k){ return k*v; }
namespace std {
    template <>
    struct hash<ivec3> {
        size_t operator()(const ivec3& v) const noexcept {
            // 使用简单异或组合哈希值
            // 注意：这种方式计算速度快，但分布均匀性较差
            return hash<int>{}(v.x)^hash<int>{}(v.y)^hash<int>{}(v.z);
        }
    };
}

struct vec3{
    union{
        array<float,3> v;
        struct{ float x,y,z; };
    };

    float& operator[](int i) {
        return v[i];
    }

    vec3(ivec3 n):x(n.x),y(n.y),z(n.z){}
    vec3(float x=0,float y=0,float z=0):x(x),y(y),z(z) {}
    vec3(const vec4& v);
    vec3 operator+=(const vec3& other){ x+=other.x;y+=other.y;z+=other.z;return *this; }
    vec3 operator+(const vec3& other){ return {x+other.x,y+other.y,z+other.z}; }
    vec3 operator-()const{ return {-x,-y,-z}; }
    vec3 operator-=(const vec3& other){ *this+=(-other); return *this; }
    vec3 operator-(const vec3& other){ return *this+(-other); }
	bool operator==(const vec3& other) const {
		return x==other.x&&y==other.y&&z==other.z;
	}
    vec3 cross(const vec3& other)const{//向量叉乘
        return vec3(
            y*other.z-z*other.y,
            z*other.x-x*other.z,
            x*other.y-y*other.x
        );
    }
    void normalize(){//将当前向量单位化
        float len=distance(x,y,z);
        x/=len;y/=len;z/=len;
    }
};
inline vec3 operator*(float k,vec3 v){ return vec3(k*v[0],k*v[1],k*v[2]); }
inline vec3 operator*(vec3 v,float k){ return k*v; }
float distance(vec3 d){return distance(d.x,d.y,d.z);}
struct vec4 {
    union{
        array<float,4> v;
        struct { float x,y,z,w; };
        struct { float r,g,b,a; };
    };


    vec4(): v{0.0f,0.0f,0.0f,0.0f} {}  // 默认构造函数，初始化为零向量
    vec4(float x,float y,float z,float w=1): v{x,y,z,w} {}
    explicit vec4(vec3 a,float w=1): v{a.x,a.y,a.z,w} {}

    float& operator[](int i) { return v[i]; }
    const float& operator[](int i) const { return v[i]; }

    vec4 operator-() const { return vec4{-v[0],-v[1],-v[2],-v[3]}; }
    vec4& operator+=(const vec4& other){ x+=other.x;y+=other.y;z+=other.z;return *this; }
};
inline vec4 operator*(float k,vec4 v){ return vec4(k*v[0],k*v[1],k*v[2],k*v[3]); }
inline vec4 operator*(vec4 v,float k){ return k*v; }
inline vec3::vec3(const vec4& v): x(v.x),y(v.y),z(v.z) {}
inline ivec3::ivec3(const vec3& v):x(floor(v.x)),y(floor(v.y)),z(floor(v.z)) {}

struct mat4 {
    // 列主序存储：m[col][row]
    array<array<float,4>,4> m;  // m[列][行]

    // 默认构造函数，初始化为单位阵
    mat4() {
        for(int i=0; i<4; i++)
            for(int j=0; j<4; j++)
                m[i][j]=(i==j)?1.0f:0.0f;
    }

    // 对角线元素初始化为diagonal，其他元素为0
    explicit mat4(float diagonal) {
        for(int i=0; i<4; i++)
            for(int j=0; j<4; j++)
                m[i][j]=(i==j)?diagonal:0.0f;
    }

    // 访问运算符：返回第col列
    array<float,4>& operator[](int col) { return m[col]; }
    const array<float,4>& operator[](int col) const { return m[col]; }

    // 矩阵乘法：列主序
    mat4 operator*(const mat4& other) const {
        mat4 result(0.0f);
        for(int col=0; col<4; col++) {           // 结果矩阵的列
            for(int row=0; row<4; row++) {       // 结果矩阵的行
                float sum=0.0f;
                for(int k=0; k<4; k++) {         // 求和下标
                    sum+=m[k][row]*other.m[col][k];
                }
                result.m[col][row]=sum;
            }
        }
        return result;
    }

    // 矩阵乘以向量：列主序
    vec4 operator*(const vec4& v) const {
        vec4 result;
        for(int row=0; row<4; row++) {
            float sum=0.0f;
            for(int col=0; col<4; col++) {
                sum+=m[col][row]*v[col];  // m[列][行] * v[列]
            }
            result[row]=sum;
        }
        return result;
    }

    // 获取OpenGL兼容的连续数据指针
    const float* data() const {
        return &m[0][0];  // 列主序连续内存
    }
};

// 平移矩阵 - 列主序版本
mat4 translation_matrix(vec3 t) {
    mat4 result;  // 初始化为单位阵
    // 在列主序中，平移向量放在最后一列的前三行
    result.m[3][0]=t[0];  // 第3列第0行 = x平移
    result.m[3][1]=t[1];  // 第3列第1行 = y平移
    result.m[3][2]=t[2];  // 第3列第2行 = z平移
    // 注意：result.m[3][3]保持为1（单位矩阵已设置）
    return result;
}

// 旋转矩阵 - 列主序版本
mat4 rotation_matrix(float angle,char axis) {
    mat4 result;  // 初始化为单位阵
    float c=cos(angle);
    float s=sin(angle);

    switch(axis) {
    case 'x':  // 绕X轴旋转
        // 列主序：第1列(列索引1)和第2列(列索引2)受影响
        result.m[1][1]=c;   // [1,1] = cos
        result.m[1][2]=s;   // [1,2] = sin
        result.m[2][1]=-s;  // [2,1] = -sin
        result.m[2][2]=c;   // [2,2] = cos
        break;

    case 'y':  // 绕Y轴旋转
        // 列主序：第0列(列索引0)和第2列(列索引2)受影响
        result.m[0][0]=c;   // [0,0] = cos
        result.m[0][2]=-s;  // [0,2] = -sin
        result.m[2][0]=s;   // [2,0] = sin
        result.m[2][2]=c;   // [2,2] = cos
        break;

    case 'z':  // 绕Z轴旋转
        // 列主序：第0列(列索引0)和第1列(列索引1)受影响
        result.m[0][0]=c;   // [0,0] = cos
        result.m[0][1]=s;   // [0,1] = sin
        result.m[1][0]=-s;  // [1,0] = -sin
        result.m[1][1]=c;   // [1,1] = cos
        break;

    default:
        throw runtime_error("Invalid axis for rotation matrix");
    }
    return result;
}

mat4 MVP_matrix(float fovy,float aspect,float nearZ,float farZ,vec3 delta,vec4 eye,vec4 direction){
    mat4 model=translation_matrix(delta);

    mat4 tr=translation_matrix(-eye);// 平移矩阵：将视点平移到原点
    float theta_y=atan2(direction[0],-direction[2]);  // 绕Y轴旋转角度
    float theta_x=atan2(direction[1],distance(direction[0],direction[2]));  // 绕X轴旋转角度
    mat4 view=rotation_matrix(-theta_x,'x')*rotation_matrix(theta_y,'y')*tr;

    mat4 projection;
    float t=nearZ*tan(fovy/2);//近裁剪面上边距
    float b=-t;//近裁剪面下边距
    float r=aspect*t;//近裁剪面右边距
    float l=-r;//近裁剪面左边距
    projection[0][0]=2*nearZ/(r-l);
    projection[1][1]=2*nearZ/(t-b);
    projection[2][0]=(r+l)/(r-l);
    projection[2][1]=(t+b)/(t-b);
    projection[2][2]=-(farZ+nearZ)/(farZ-nearZ);
    projection[2][3]=-1.0f;
    projection[3][2]=-2*farZ*nearZ/(farZ-nearZ);
    projection[3][3]=0.0f;

    return projection*view*model;
}
// 将玩家方向向量向上旋转 angle 弧度
vec4 rotate_direction_up(const vec3& dir,float angle){
    // 2. 计算当前的俯仰角（pitch）和偏航角（yaw）
    // 俯仰角：向量与水平面的夹角（向上为正）
    float pitch=asin(dir.y);  // y = sin(pitch)

    // 偏航角：水平投影与z轴负方向的夹角（右手坐标系，z轴负方向为前方）
    float yaw=atan2(dir.x,-dir.z);  // 注意：z负方向是默认前方

    // 3. 修改俯仰角（向上旋转）
    pitch+=angle;

    // 4. 限制俯仰角范围（避免翻转，可选）
    const float MAX_PITCH=M_PI/2-0.01f;  // 略小于90度
    if(pitch>MAX_PITCH) pitch=MAX_PITCH;
    if(pitch<-MAX_PITCH) pitch=-MAX_PITCH;

    // 5. 用新的角度重新计算方向向量
    float cos_pitch=cos(pitch);
    float new_x=cos_pitch*sin(yaw);
    float new_y=sin(pitch);
    float new_z=-cos_pitch*cos(yaw);  // z负方向为前方

    return vec4(new_x,new_y,new_z,0.0f);  // w=0表示方向向量
}