# SMS3Dmap R8 keep rules
#
# C++ 侧通过 AndroidJNIHelper.h 的 callAndroid<T>() 使用 GetObjectClass + GetMethodID，
# 按方法名和签名调用 MainActivity 的下列方法。R8 不能重命名/裁剪这个类及其成员，
# 否则 JNI 查找会返回 NoSuchMethodError（定位、剪贴板、文件导入、键盘高度等失效）。
-keep class com.example.sms3dmap.MainActivity { *; }

# 所有 native 方法及其所属类名必须保留（GameActivity 的 JNI 回调 / 本应用的 updateKeyboardHeight）。
-keepclasseswithmembernames,includedescriptorclasses class * {
    native <methods>;
}
