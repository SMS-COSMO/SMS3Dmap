#ifdef __ANDROID__
#pragma once

// =============================================================================
// AndroidJNIHelper.h
// Android 端 JNI 通用调用封装
//
// 使用方式：
//   1. 在 android_main 中给 g_javaVM / g_activity 赋值
//   2. 调用 callAndroid<返回类型>("Java方法名", 参数...)
//
// 返回值语义：
//   - callAndroid<void>(...)           -> 返回 bool：成功 true / 失败 false
//   - callAndroid<std::string>(...)    -> 返回 std::string，失败时返回空串
//   - callAndroid<int>(...)            -> 返回 int，失败时返回 0
//   - callAndroid<bool>(...)           -> 返回 bool，失败时返回 false
//   - callAndroid<float/double>(...)   -> 返回 0.0f / 0.0
//   - callAndroid<long long>(...)      -> 返回 0
//
// 支持的类型（可在下方按同样格式扩展）：
//   参数：std::string, int, bool, float, double, long long
//   返回：void,    std::string, int, bool, float, double, long long
// =============================================================================

#include <jni.h>
#include <string>
#include <utility>
#include <type_traits>

// -----------------------------------------------------------------------------
// 全局状态
// 在 android_main 中赋值，用于所有 JNI 调用。
// 定义（不带 extern 的那一份）应放在 SMS3Dmap.cpp 的 Android 分支中。
// -----------------------------------------------------------------------------
extern JavaVM* g_javaVM;    // 进程级 Java 虚拟机指针，任何线程都有效
extern jobject g_activity;  // MainActivity 实例引用（全局引用，不会自动释放）


// =============================================================================
// ScopedJNIEnv —— RAII 封装 JNIEnv 的获取与释放
// =============================================================================
class ScopedJNIEnv {
public:
    ScopedJNIEnv() : env(nullptr), needDetach(false) {
        if (!g_javaVM) return;
        int status = g_javaVM->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6);
        if (status == JNI_EDETACHED) {
            if (g_javaVM->AttachCurrentThread(&env, nullptr) == JNI_OK)
                needDetach = true;
            else
                env = nullptr;
        } else if (status != JNI_OK) {
            env = nullptr;
        }
    }

    ~ScopedJNIEnv() {
        if (needDetach && g_javaVM) g_javaVM->DetachCurrentThread();
    }

    JNIEnv* get() const { return env; }
    bool valid() const { return env != nullptr; }

    ScopedJNIEnv(const ScopedJNIEnv&) = delete;
    ScopedJNIEnv& operator=(const ScopedJNIEnv&) = delete;

private:
    JNIEnv* env;
    bool needDetach;
};


// =============================================================================
// 字符串转换辅助函数
// =============================================================================
inline jstring makeJString(JNIEnv* env, const std::string& s) {
    return env->NewStringUTF(s.c_str());
}

inline std::string fromJString(JNIEnv* env, jstring jstr) {
    if (!jstr) return "";
    const char* utf8 = env->GetStringUTFChars(jstr, nullptr);
    std::string result = utf8 ? utf8 : "";
    if (utf8) env->ReleaseStringUTFChars(jstr, utf8);
    return result;
}


// =============================================================================
// 主模板声明（必须先声明，才能进行显式特化）
// =============================================================================
template<typename T> struct JNIType;      // 参数类型映射
template<typename R> struct JNIReturn;    // 返回类型映射


// =============================================================================
// 参数类型映射：JNIType<T>
//
// 每个特化需要提供：
//   - static constexpr const char* sig    JNI 签名字符串
//   - static jvalue toJValue(env, v)      将 C++ 值转换为 jvalue
//   - static void   cleanup(env, jv)      释放 jvalue 中可能持有的局部引用
// =============================================================================

// ---------- std::string ----------
template<> struct JNIType<std::string> {
    static constexpr const char* sig = "Ljava/lang/String;";
    static jvalue toJValue(JNIEnv* env, const std::string& v) {
        jvalue jv; jv.l = env->NewStringUTF(v.c_str()); return jv;
    }
    static void cleanup(JNIEnv* env, jvalue jv) {
        if (jv.l) env->DeleteLocalRef(jv.l);
    }
};

// ---------- int ----------
template<> struct JNIType<int> {
    static constexpr const char* sig = "I";
    static jvalue toJValue(JNIEnv*, int v) { jvalue jv; jv.i = v; return jv; }
    static void cleanup(JNIEnv*, jvalue) {}
};

// ---------- bool ----------
template<> struct JNIType<bool> {
    static constexpr const char* sig = "Z";
    static jvalue toJValue(JNIEnv*, bool v) {
        jvalue jv; jv.z = v ? JNI_TRUE : JNI_FALSE; return jv;
    }
    static void cleanup(JNIEnv*, jvalue) {}
};

// ---------- float ----------
template<> struct JNIType<float> {
    static constexpr const char* sig = "F";
    static jvalue toJValue(JNIEnv*, float v) { jvalue jv; jv.f = v; return jv; }
    static void cleanup(JNIEnv*, jvalue) {}
};

// ---------- double ----------
template<> struct JNIType<double> {
    static constexpr const char* sig = "D";
    static jvalue toJValue(JNIEnv*, double v) { jvalue jv; jv.d = v; return jv; }
    static void cleanup(JNIEnv*, jvalue) {}
};

// ---------- long long ----------
template<> struct JNIType<long long> {
    static constexpr const char* sig = "J";
    static jvalue toJValue(JNIEnv*, long long v) { jvalue jv; jv.j = v; return jv; }
    static void cleanup(JNIEnv*, jvalue) {}
};


// =============================================================================
// 返回类型映射：JNIReturn<R>
//
// 每个特化需要提供：
//   - static constexpr const char* sig    JNI 签名字符串
//   - static R call(env, obj, mid, args)  实际发起调用并返回转换后的值
// =============================================================================

// ---------- void ----------
template<> struct JNIReturn<void> {
    static constexpr const char* sig = "V";
    // 返回 true 表示成功，false 表示 Java 端抛出了异常
    static bool call(JNIEnv* env, jobject obj, jmethodID mid, jvalue* args) {
        env->CallVoidMethodA(obj, mid, args);
        if (env->ExceptionCheck()) {
            env->ExceptionClear();
            return false;
        }
        return true;
    }
};

// ---------- std::string ----------
template<> struct JNIReturn<std::string> {
    static constexpr const char* sig = "Ljava/lang/String;";
    static std::string call(JNIEnv* env, jobject obj, jmethodID mid, jvalue* args) {
        jstring result = static_cast<jstring>(env->CallObjectMethodA(obj, mid, args));
        std::string s;
        if (result) {
            const char* utf8 = env->GetStringUTFChars(result, nullptr);
            if (utf8) {
                s = utf8;
                env->ReleaseStringUTFChars(result, utf8);
            }
            env->DeleteLocalRef(result);
        }
        if (env->ExceptionCheck()) {
            env->ExceptionClear();
            return "";
        }
        return s;
    }
};

// ---------- int ----------
template<> struct JNIReturn<int> {
    static constexpr const char* sig = "I";
    static int call(JNIEnv* env, jobject obj, jmethodID mid, jvalue* args) {
        jint r = env->CallIntMethodA(obj, mid, args);
        if (env->ExceptionCheck()) { env->ExceptionClear(); return 0; }
        return r;
    }
};

// ---------- bool ----------
template<> struct JNIReturn<bool> {
    static constexpr const char* sig = "Z";
    static bool call(JNIEnv* env, jobject obj, jmethodID mid, jvalue* args) {
        jboolean r = env->CallBooleanMethodA(obj, mid, args);
        if (env->ExceptionCheck()) { env->ExceptionClear(); return false; }
        return r == JNI_TRUE;
    }
};

// ---------- float ----------
template<> struct JNIReturn<float> {
    static constexpr const char* sig = "F";
    static float call(JNIEnv* env, jobject obj, jmethodID mid, jvalue* args) {
        jfloat r = env->CallFloatMethodA(obj, mid, args);
        if (env->ExceptionCheck()) { env->ExceptionClear(); return 0.0f; }
        return r;
    }
};

// ---------- double ----------
template<> struct JNIReturn<double> {
    static constexpr const char* sig = "D";
    static double call(JNIEnv* env, jobject obj, jmethodID mid, jvalue* args) {
        jdouble r = env->CallDoubleMethodA(obj, mid, args);
        if (env->ExceptionCheck()) { env->ExceptionClear(); return 0.0; }
        return r;
    }
};

// ---------- long long ----------
template<> struct JNIReturn<long long> {
    static constexpr const char* sig = "J";
    static long long call(JNIEnv* env, jobject obj, jmethodID mid, jvalue* args) {
        jlong r = env->CallLongMethodA(obj, mid, args);
        if (env->ExceptionCheck()) { env->ExceptionClear(); return 0; }
        return r;
    }
};


// =============================================================================
// 返回类型转换 trait
//
// - R = void 时，对外返回 bool（成功 / 失败）
// - 其他类型原样返回
// =============================================================================
template<typename R>
struct CallReturnType {
    using type = R;
};

template<>
struct CallReturnType<void> {
    using type = bool;
};


// =============================================================================
// 内部实现：callAndroidImpl
// =============================================================================
template<typename R, typename... Args, std::size_t... I>
typename CallReturnType<R>::type
callAndroidImpl(const char* method, std::index_sequence<I...>, Args... args) {
    // 1. 获取当前线程的 JNIEnv
    ScopedJNIEnv scope;
    if (!scope.valid() || !g_activity) {
        if constexpr (std::is_void_v<R>) return false;
        else return R{};
    }
    JNIEnv* env = scope.get();

    // 2. 获取 MainActivity 的 jclass
    jclass cls = env->GetObjectClass(g_activity);

    // 3. 拼装方法签名：(参数签名...)返回签名
    std::string sig = "(";
    ((sig += JNIType<Args>::sig), ...);
    sig += ")";
    sig += JNIReturn<R>::sig;

    // 4. 查找方法 ID
    jmethodID mid = env->GetMethodID(cls, method, sig.c_str());
    if (!mid) {
        env->ExceptionClear();   // 清除 NoSuchMethodError
        env->DeleteLocalRef(cls);
        if constexpr (std::is_void_v<R>) return false;
        else return R{};
    }

    // 5. 构造 jvalue 数组（零参数时用大小 1，避免零长数组）
    jvalue jargs[sizeof...(Args) == 0 ? 1 : sizeof...(Args)] = {};
    ((jargs[I] = JNIType<Args>::toJValue(env, args)), ...);

    // 6. 根据返回类型发起调用
    if constexpr (std::is_void_v<R>) {
        bool ok = JNIReturn<void>::call(env, g_activity, mid, jargs);
        (JNIType<Args>::cleanup(env, jargs[I]), ...);
        env->DeleteLocalRef(cls);
        return ok;
    } else {
        R result = JNIReturn<R>::call(env, g_activity, mid, jargs);
        (JNIType<Args>::cleanup(env, jargs[I]), ...);
        env->DeleteLocalRef(cls);
        return result;
    }
}


// =============================================================================
// 对外接口：callAndroid
//
// 用法：
//   callAndroid<返回类型>("Java方法名", 参数...);
//
// 示例：
//   bool ok    = callAndroid<void>("copyTextToClipboard", std::string("hello"));
//   std::string s = callAndroid<std::string>("getTextFromClipboard");
//   bool b     = callAndroid<bool>("setVolume", 5, true);
//   int  w     = callAndroid<int>("getScreenWidth");
// =============================================================================
template<typename R, typename... Args>
typename CallReturnType<R>::type callAndroid(const char* method, Args... args) {
    return callAndroidImpl<R>(method, std::index_sequence_for<Args...>{}, args...);
}

#endif // __ANDROID__