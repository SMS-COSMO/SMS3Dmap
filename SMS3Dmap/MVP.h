#pragma once

#include <array>
#define _USE_MATH_DEFINES
#include <cmath>
#include <stdexcept>
#include<type_traits>
#include<numbers>
#include<algorithm>
#include<tuple>
#include<utility>

using namespace std;

template<typename T,int N>
struct Vec;//仅声明，具体特化在后面
using ivec2=Vec<int,2>;
using vec2=Vec<float,2>;
using ivec3=Vec<int,3>;
using vec3=Vec<float,3>;
using vec4=Vec<float,4>;

template<typename T,typename U>
static T convert_impl(U val){
    if constexpr(is_floating_point_v<U>&&is_integral_v<T>)
        return static_cast<T>(floor(val));
    else return static_cast<T>(val);
}
template<typename T,int N,typename U,int M>
void copy_from_vec(Vec<T,N>& dest,const Vec<U,M>& src){
    constexpr int common=min(M,N);  // 要复制的分量个数
    for(int i=0; i<common; ++i)dest.data[i]=convert_impl<T>(src[i]);
    for(int i=common; i<N; ++i)dest.data[i]=0;
}
template<typename T,typename U>
inline constexpr bool forbid_vec_implicit=is_integral_v<T>&&is_floating_point_v<U>;
template<typename T>
struct Vec<T,2>{
    union{
        struct{ T x; union{ T y,z; }; };
        struct{ T first,second; };
        array<T,2> data;
    };

    // 构造函数
    Vec():x(0),y(0){}
    template<typename U>
    explicit Vec(const Vec<U,2>& other){ copy_from_vec(*this,other); }

    Vec(const pair<T,T>& p):first(p.first),second(p.second){}

    Vec(auto x_,auto y_):x(convert_impl<T>(x_)),y(convert_impl<T>(y_)) {}

    T& operator[](int i){ return data[i]; }
    const T& operator[](int i) const{ return data[i]; }
};

template<typename T>
struct Vec<T,3>{
    union{
        struct{ T x,y,z; };
        array<T,3> data;
    };

    Vec():x(0),y(0),z(0){}

    Vec(auto x_,auto y_,auto z_):x(convert_impl<T>(x_)),y(convert_impl<T>(y_)),z(convert_impl<T>(z_)){}

    template<typename U,int M>
        requires(M==3||M==4)
    Vec(const Vec<U,M>& other){ copy_from_vec(*this,other); }

    T& operator[](int i){ return data[i]; }
    const T& operator[](int i) const{ return data[i]; }
    void normalize(){
        T len=length(*this);
        if(len<T(1e-8)) *this=Vec<T,3>{};
        *this/=len;
    }
};

template<typename T>
struct Vec<T,4>{
    union{
        struct{ T x,y,z,w; };
        struct{ T r,g,b,a; };
        array<T,4> data;
    };

    Vec():x(0),y(0),z(0),w(0){}

    Vec(auto x_,auto y_,auto z_,auto w_):x(convert_impl<T>(x_)),y(convert_impl<T>(y_)),
        z(convert_impl<T>(z_)),w(convert_impl<T>(w_)){}
    template<typename U1,typename U2>
    explicit Vec(const Vec<U1,3>& v,U2 w_=1):w(convert_impl<T>(w_)){ for(int i=0; i<3; ++i)data[i]=convert_impl<T>(v[i]); }

    template<typename U,int M>
    explicit Vec(const Vec<U,M>& other){ copy_from_vec(*this,other); }

    T& operator[](int i){ return data[i]; }
    const T& operator[](int i) const{ return data[i]; }

    void normalize(){
        T len=length(Vec<T,3>(*this));
        if(len<T(1e-8)) *this=Vec<T,4>{};
        *this/=len;
    }
};

// 加法
template<typename T,int N>
Vec<T,N> operator+(const Vec<T,N>& a,const Vec<T,N>& b){
    Vec<T,N> res;
    for(int i=0; i<N; ++i) res.data[i]=a.data[i]+b.data[i];
    return res;
}

// 复合加法
template<typename T,int N>
Vec<T,N>& operator+=(Vec<T,N>& a,const Vec<T,N>& b){
    for(int i=0; i<N; ++i) a.data[i]+=b.data[i];
    return a;
}

// 一元负
template<typename T,int N>
Vec<T,N> operator-(const Vec<T,N>& v){
    Vec<T,N> res;
    for(int i=0; i<N; ++i) res.data[i]=-v.data[i];
    return res;
}

// 减法
template<typename T,int N>
Vec<T,N> operator-(const Vec<T,N>& a,const Vec<T,N>& b){
    return a+(-b);
}

// 标量乘法（两种顺序）
template<typename T,int N,typename U>
Vec<T,N> operator*(const Vec<T,N>& v,U s){
    Vec<T,N> res=v;
    for(auto& e:res.data) e*=s;
    return res;
}

template<typename T,int N,typename U>
Vec<T,N> operator*(U s,const Vec<T,N>& v){ return v*s; }


//除数允许为任意整数或浮点数类型
template <typename T>
concept Arithmetic=std::is_arithmetic_v<T>;
// 标量除法
template<typename T,int N,Arithmetic U>
Vec<T,N> operator/(const Vec<T,N>& v,U s){
    Vec<T,N> res=v;
    for(auto& e:res.data) e/=s;
    return res;
}

// 复合除法
template<typename T,int N,Arithmetic U>
Vec<T,N> operator/=(Vec<T,N>& v,U s){
    for(auto& e:v.data) e/=s;
    return v;
}

// 比较
template<typename T,int N>
bool operator==(const Vec<T,N>& a,const Vec<T,N>& b){
    for(int i=0; i<N; ++i) if(a.data[i]!=b.data[i]) return false;
    return true;
}

template<typename T,int N>
bool operator!=(const Vec<T,N>& a,const Vec<T,N>& b){ return !(a==b); }

// 按元素比较
template<typename T,int N>
bool operator<=(const Vec<T,N>& a,const Vec<T,N>& b){
    for(int i=0; i<N; ++i)if(a.data[i]>b.data[i])return false;
    return true;
}
template<typename T,int N>
bool operator>=(const Vec<T,N>& a,const Vec<T,N>& b){
    for(int i=0; i<N; ++i)if(a.data[i]<b.data[i])return false;
    return true;
}

template<typename T,int N>
bool operator<(const Vec<T,N>& a,const Vec<T,N>& b){ return !(a>=b); }

template<typename T,int N>
bool operator>(const Vec<T,N>& a,const Vec<T,N>& b){ return !(a<=b); }

template<typename T,int N>
T dot(const Vec<T,N>& a,const Vec<T,N>& b){
    T sum{};
    for(int i=0; i<N; ++i) sum+=a.data[i]*b.data[i];
    return sum;
}

template<typename T>
Vec<T,3> cross(const Vec<T,3>& a,const Vec<T,3>& b){
    return Vec<T,3>(
        a.y*b.z-a.z*b.y,
        a.z*b.x-a.x*b.z,
        a.x*b.y-a.y*b.x
    );
}

template<typename T,int N>
T length(const Vec<T,N>& v){
    return sqrt(dot(v,v));
}

template<typename T>
Vec<T,4> normalize(const Vec<T,4>& v){
    T len=length(Vec<T,3>(v));
    if(len<T(1e-8)) return Vec<T,4>{};
    return v/len;
}

template<typename T,int N>
Vec<T,N> normalize(const Vec<T,N>& v){
    T len=length(v);
    if(len<T(1e-8)) return Vec<T,N>{};
    return v/len;
}

template<typename T,int N>
Vec<T,N> abs(const Vec<T,N>& v){
    Vec<T,N>result;
    for(int i=0; i<N; i++)result[i]=std::abs(v[i]);
    return result;
}

// 通用哈希组合工具(boost::hash_combine 思路)
inline void hash_combine(std::size_t& seed,std::size_t v) {
    seed^=v+0x9e3779b97f4a7c15ULL+(seed<<6)+(seed>>2);
}
namespace std {
    template<typename T,int N>
    struct hash<Vec<T,N>> {
        size_t operator()(const Vec<T,N>& v) const noexcept {
            size_t h=0;
            for(int i=0;i<N;++i)hash_combine(h,hash<T>{}(v.data[i]));
            return h;
        }
    };
}


// ============ 为 Vec<T,N> 统一支持结构化绑定 ============

// 1. 在全局命名空间提供 get（与 Vec 同命名空间，ADL 才能找到）
template<size_t I, typename T, int N>
T& get(Vec<T, N>& v) noexcept {
    return v[static_cast<int>(I)];
}

template<size_t I, typename T, int N>
const T& get(const Vec<T, N>& v) noexcept {
    return v[static_cast<int>(I)];
}

template<size_t I, typename T, int N>
T&& get(Vec<T, N>&& v) noexcept {
    return std::move(v[static_cast<int>(I)]);
}

// 2. 在 std 命名空间特化 tuple_size 和 tuple_element
namespace std {

template<typename T, int N>
struct tuple_size<Vec<T, N>>
    : integral_constant<size_t, static_cast<size_t>(N)> {};

template<size_t I, typename T, int N>
struct tuple_element<I, Vec<T, N>> {
    using type = T;
};

} // namespace std



auto square(auto val){
    return val*val;
}

/*// 定义一个概念：要求类型 T 是浮点类型 (float, double, long double)
template<typename T>
concept FloatingPoint=floating_point<T>;

template<FloatingPoint... Args>*/
template<typename T,int N>
auto Distance(Vec<T,N>v){ return length(v); }
auto Distance(auto... args){ return sqrt((square(args)+...)); }

struct mat4{
    // 列主序存储：m[col][row]
    array<vec4,4> m;  // m[列][行]

    // 默认构造函数，初始化为单位阵
    mat4(){
        for(int i=0; i<4; i++)
            for(int j=0; j<4; j++)
                m[i][j]=(i==j)?1.0f:0.0f;
    }

    // 对角线元素初始化为diagonal，其他元素为0
    explicit mat4(float diagonal){
        for(int i=0; i<4; i++)
            for(int j=0; j<4; j++)
                m[i][j]=(i==j)?diagonal:0.0f;
    }

    // 访问运算符：返回第col列
    vec4& operator[](int col){ return m[col]; }

    const vec4& operator[](int col) const{ return m[col]; }

    // 矩阵乘法：列主序
    mat4 operator*(const mat4& other) const{
        mat4 result(0.0f);
        for(int col=0; col<4; col++){           // 结果矩阵的列
            for(int row=0; row<4; row++){       // 结果矩阵的行
                float sum=0.0f;
                for(int k=0; k<4; k++){         // 求和下标
                    sum+=m[k][row]*other.m[col][k];
                }
                result.m[col][row]=sum;
            }
        }
        return result;
    }

    // 矩阵乘以向量：列主序
    vec4 operator*(const vec4& v) const{
        vec4 result;
        for(int row=0; row<4; row++){
            float sum=0.0f;
            for(int col=0; col<4; col++){
                sum+=m[col][row]*v[col];  // m[列][行] * v[列]
            }
            result[row]=sum;
        }
        return result;
    }

    // 获取OpenGL兼容的连续数据指针
    const float* data() const{
        return &m[0][0];  // 列主序连续内存
    }
};

// 平移矩阵 - 列主序版本
mat4 translation_matrix(vec3 t){
    mat4 result;  // 初始化为单位阵
    // 在列主序中，平移向量放在最后一列的前三行
    result[3][0]=t[0];  // 第3列第0行 = x平移
    result[3][1]=t[1];  // 第3列第1行 = y平移
    result[3][2]=t[2];  // 第3列第2行 = z平移
    // 注意：result.m[3][3]保持为1（单位矩阵已设置）
    return result;
}

// 旋转矩阵 - 列主序版本
mat4 rotation_matrix(float angle,char axis){
    mat4 result;  // 初始化为单位阵
    float c=cos(angle);
    float s=sin(angle);

    switch(axis){
    case 'x':  // 绕X轴旋转
        // 列主序：第1列(列索引1)和第2列(列索引2)受影响
        result[1][1]=c;   // [1,1] = cos
        result[1][2]=s;   // [1,2] = sin
        result[2][1]=-s;  // [2,1] = -sin
        result[2][2]=c;   // [2,2] = cos
        break;

    case 'y':  // 绕Y轴旋转
        // 列主序：第0列(列索引0)和第2列(列索引2)受影响
        result[0][0]=c;   // [0,0] = cos
        result[0][2]=-s;  // [0,2] = -sin
        result[2][0]=s;   // [2,0] = sin
        result[2][2]=c;   // [2,2] = cos
        break;

    case 'z':  // 绕Z轴旋转
        // 列主序：第0列(列索引0)和第1列(列索引1)受影响
        result[0][0]=c;   // [0,0] = cos
        result[0][1]=s;   // [0,1] = sin
        result[1][0]=-s;  // [1,0] = -sin
        result[1][1]=c;   // [1,1] = cos
        break;

    default:
        throw runtime_error("Invalid axis for rotation matrix");
    }
    return result;
}

mat4 MVP_matrix(float fovy,float aspect,float nearZ,float farZ,vec3 delta,vec4 eye,vec4 direction){
    mat4 model=translation_matrix(delta);

    mat4 tr=translation_matrix(-vec3(eye));// 平移矩阵：将视点平移到原点
    float theta_y=atan2(direction[0],-direction[2]);  // 绕Y轴旋转角度
    float theta_x=atan2(direction[1],Distance(direction[0],direction[2]));  // 绕X轴旋转角度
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
    const float MAX_PITCH=numbers::pi/2-0.01f;  // 略小于90度
    if(pitch>MAX_PITCH) pitch=MAX_PITCH;
    if(pitch<-MAX_PITCH) pitch=-MAX_PITCH;

    // 5. 用新的角度重新计算方向向量
    float cos_pitch=cos(pitch);
    float new_x=cos_pitch*sin(yaw);
    float new_y=sin(pitch);
    float new_z=-cos_pitch*cos(yaw);  // z负方向为前方

    return vec4(new_x,new_y,new_z,0.0f);  // w=0表示方向向量
}