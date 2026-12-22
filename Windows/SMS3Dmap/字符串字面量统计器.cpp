// collect_chars.cpp
//
// 扫描指定源码文件，收集所有字符串字面量中出现的字符，
// 去重后以 UTF-8 写入输出文件，供后续字形预加载使用。
//
// 依赖 world_data.h 提供的：
//   - enum Encoding { UTF_8, GBK, UTF_16, UTF_32 };
//   - template<class outT=std::string, class inT>
//     outT convert_encoding(const inT&, Encoding from, Encoding to);
//   - 宏 default_font
#define NO_RENDER
#include "world_data.h"

#include <cstddef>
#include <fstream>
#include <iostream>
#include <iterator>
#include <set>
#include <stdexcept>
#include <string>

namespace {

    /// <summary>
    /// 扫描源码文件，把其中所有字符串字面量里出现的字符，
    /// 按 source_encoding 解码为 UTF-32 后插入 chars 集合。
    /// </summary>
    void collect_chars_from_file(const std::string& filename,
        std::set<char32_t>& chars,
        Encoding source_encoding=default_font) {
        std::ifstream ifs(filename,std::ios::binary);
        if(!ifs) throw std::runtime_error("无法打开文件: "+filename);

        const std::string src((std::istreambuf_iterator<char>(ifs)),
            std::istreambuf_iterator<char>());
        const std::size_t n=src.size();
        std::size_t i=0;

        // 把一个字符串内容（不含两端引号）解码为 UTF-32，逐码点插入集合
        auto add_content=[&](const std::string& content) {
            if(content.empty()) return;
            try {
                std::u32string u32=
                    convert_encoding<std::u32string,std::string>(
                        content,source_encoding,UTF_32);
                for(char32_t ch:u32) {
                    if(ch>=0x20||ch==U' ') chars.insert(ch);
                }
            }
            catch(const std::exception&) {
                // 编码错误或非法字节，跳过
            }
        };

        while(i<n) {
            const char c=src[i];

            // 单行注释
            if(c=='/'&&i+1<n&&src[i+1]=='/') {
                i+=2;
                while(i<n&&src[i]!='\n') ++i;
                continue;
            }
            // 多行注释
            if(c=='/'&&i+1<n&&src[i+1]=='*') {
                i+=2;
                while(i+1<n&&!(src[i]=='*'&&src[i+1]=='/')) ++i;
                if(i+1<n) i+=2;
                continue;
            }
            // 字符字面量
            if(c=='\'') {
                ++i;
                while(i<n) {
                    if(src[i]=='\\') i+=2;
                    else if(src[i]=='\'') { ++i; break; }
                    else ++i;
                }
                continue;
            }
            // 原始字符串 R"delim(...)delim"
            if(c=='R'&&i+1<n&&src[i+1]=='"') {
                std::size_t j=i+2;
                std::string delim;
                while(j<n&&src[j]!='('&&delim.size()<16)
                    delim+=src[j++];

                if(j<n&&src[j]=='(') {
                    ++j;
                    const std::string end_seq=")"+delim+"\"";
                    const std::size_t start=j;
                    while(j<n) {
                        if(src.compare(j,end_seq.size(),end_seq)==0) {
                            add_content(src.substr(start,j-start));
                            j+=end_seq.size();
                            break;
                        }
                        ++j;
                    }
                    i=j;
                }
                continue;
            }
            // 普通字符串
            if(c=='"') {
                const std::size_t start=++i;
                while(i<n) {
                    if(src[i]=='\\') i+=2;
                    else if(src[i]=='"') break;
                    else ++i;
                }
                add_content(src.substr(start,i-start));
                if(i<n) ++i; // 跳过收尾的 "
                continue;
            }
            ++i;
        }
    }

} // namespace

/// <summary>
/// 把字符集合以 UTF-8 写入文件，供后续字形预加载读取。
/// </summary>
void write_chars_to_file(const std::set<char32_t>& chars,
    const std::string& output_file) {
    std::ofstream out(output_file,std::ios::binary);
    if(!out) throw std::runtime_error("无法打开输出文件: "+output_file);

    for(char32_t ch:chars) {
        try {
            std::u32string one(1,ch);
            std::string utf8=
                convert_encoding<std::string,std::u32string>(
                    one,UTF_32,UTF_8);
            out.write(utf8.data(),static_cast<std::streamsize>(utf8.size()));
        }
        catch(const std::exception&) {
            // 无法编码的码点（如代理区），跳过
        }
    }
}

int main() {
    // 用法：collect_chars [源码文件] [输出文件] [源码编码]
    vector<string>sources={"world_data.h","renderAPI.h","SMS3Dmap.cpp"};
    string output="preload_chars.txt";

    Encoding src_enc=default_font;

    try {
        std::set<char32_t> chars;
        for(auto&source:sources)
            collect_chars_from_file(source,chars,src_enc);
        write_chars_to_file(chars,output);
        std::cout<<"字符集合已写入: "<<output
            <<"（共 "<<chars.size()<<" 个码点）\n";
    }
    catch(const std::exception& e) {
        std::cerr<<"错误: "<<e.what()<<"\n";
        return 1;
    }
    return 0;
}