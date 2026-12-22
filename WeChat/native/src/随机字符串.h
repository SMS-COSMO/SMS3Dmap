#pragma once
#include<string>
#include<random>
std::string rs(){
    // 1. 定义随机数引擎（静态，避免每次调用重新初始化导致随机重复）
    static std::random_device rd;  // 硬件随机数种子（若不支持则退化为伪随机）
    static std::mt19937 gen(rd()); // 梅森旋转算法，高性能伪随机数引擎

    // 2. 定义分布：长度为1-5，字符为a-z（ASCII码97-122）
    std::uniform_int_distribution<> lenDist(1,5);    // 随机长度分布
    std::uniform_int_distribution<> charDist(97,122); // 小写字母的ASCII范围

    // 3. 生成随机长度
    int strLen=lenDist(gen);
    std::string randomStr;
    randomStr.reserve(strLen); // 预分配内存，提升效率

    // 4. 循环生成每个字符
    for(int i=0; i<strLen; ++i) {
        randomStr+=static_cast<char>(charDist(gen));
    }

    return randomStr;
}