#pragma once
#include <string>
#include <unordered_set>
#include <cctype>

bool isSafeCppVariableName(const std::string& name,bool globalScope=true) {
    if(name.empty()) return false;

    // 1) 基本语法：首字符为字母或下划线，后续为字母、数字、下划线
    unsigned char first=static_cast<unsigned char>(name[0]);
    if(!(std::isalpha(first)||first=='_')) return false;

    for(unsigned char c:name) {
        if(!(std::isalnum(c)||c=='_')) return false;
    }

    // 2) 不能是 C++ 关键字
    static const std::unordered_set<std::string> keywords={
        "alignas","alignof","and","and_eq","asm","auto",
        "bitand","bitor","bool","break","case","catch",
        "char","char8_t","char16_t","char32_t","class",
        "compl","concept","const","consteval","constexpr",
        "constinit","const_cast","continue","co_await",
        "co_return","co_yield","decltype","default","delete",
        "do","double","dynamic_cast","else","enum","explicit",
        "export","extern","false","float","for","friend",
        "goto","if","inline","int","long","mutable",
        "namespace","new","noexcept","not","not_eq","nullptr",
        "operator","or","or_eq","private","protected","public",
        "register","reinterpret_cast","requires","return","short",
        "signed","sizeof","static","static_assert","static_cast",
        "struct","switch","template","this","thread_local",
        "throw","true","try","typedef","typeid","typename",
        "union","unsigned","using","virtual","void","volatile",
        "wchar_t","while","xor","xor_eq"
    };
    if(keywords.contains(name)) return false;

    // 3) 任何位置出现双下划线 -> 保留给实现
    if(name.find("__")!=std::string::npos) return false;

    // 4) 下划线后跟大写字母 -> 任何作用域都保留
    if(name.size()>=2&&name[0]=='_'&&
        std::isupper(static_cast<unsigned char>(name[1]))) {
        return false;
    }

    // 5) 全局作用域下以单下划线开头 -> 保留（默认最严格）
    if(globalScope&&name[0]=='_') return false;

    // 6) 全局作用域下，标准库已声明的全局名称也不能复用
    static const std::unordered_set<std::string> stdGlobalNames={
        "size_t","ptrdiff_t","max_align_t","nullptr_t",
        "errno","malloc","calloc","realloc","free",
        "exit","abort","atexit","printf","scanf",
        "memcpy","memmove","memset","strlen","strcmp",
        "rand","srand","time"
    };
    if(globalScope&&stdGlobalNames.contains(name)) return false;

    return true;
}