#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

#include "bimap.hpp"
#include "identifier_check.hpp"

using namespace std;
namespace fs=std::filesystem;

static const fs::path k_backup_dir="备份文件夹\\新增方块前备份";

struct NewBlock {
    string mc;
    string cn;
    string custom;
    bool clear;
    bool rewrite;
};

struct StringLit {
    string raw;
    string value;
    size_t end;
};

struct CodeInfo {
    string world_text;
    string cpp_text;

    size_t world_count_line_start=0;
    size_t world_block_map_open=0;
    size_t world_block_map_close=0;
    size_t world_clear_block_pwm_pos=0;

    size_t cpp_block_transform_map_close=0;
    bool cpp_need_leading_comma=false;

    unordered_set<string> existing_custom;
    unordered_set<string> existing_cn;
    unordered_set<string> existing_mc_keys;

    bimap<string,string> cn_to_custom;
};

static bool is_ident_start(unsigned char c) {
    return isalpha(c)||c=='_';
}

static bool is_ident_char(unsigned char c) {
    return isalnum(c)||c=='_';
}

static string trim(const string& s) {
    size_t l=0;
    while(l<s.size()&&isspace((unsigned char)s[l])) ++l;
    size_t r=s.size();
    while(r>l&&isspace((unsigned char)s[r-1])) --r;
    return s.substr(l,r-l);
}

static size_t line_start(const string& s,size_t pos) {
    size_t p=s.rfind('\n',pos);
    return p==string::npos?0:p+1;
}

static StringLit parse_string_literal(const string& s,size_t pos) {
    if(pos>=s.size()||s[pos]!='"') {
        throw runtime_error("内部错误：字符串字面量起始位置无效");
    }

    StringLit lit;
    string raw;
    string val;

    size_t i=pos+1;
    while(i<s.size()) {
        unsigned char c=(unsigned char)s[i];

        if(c>=0x81) {
            if(i+1>=s.size()) {
                throw runtime_error("GBK 字符不完整");
            }
            raw.push_back(s[i]);
            raw.push_back(s[i+1]);
            val.push_back(s[i]);
            val.push_back(s[i+1]);
            i+=2;
            continue;
        }

        if(c=='"') {
            lit.raw=raw;
            lit.value=val;
            lit.end=i+1;
            return lit;
        }

        if(c=='\\') {
            if(i+1>=s.size()) {
                throw runtime_error("字符串字面量转义不完整");
            }
            char e=s[i+1];
            raw.push_back('\\');
            raw.push_back(e);

            switch(e) {
            case 'n': val.push_back('\n'); break;
            case 'r': val.push_back('\r'); break;
            case 't': val.push_back('\t'); break;
            case '\\': val.push_back('\\'); break;
            case '"': val.push_back('"'); break;
            case '\'': val.push_back('\''); break;
            case '0': val.push_back('\0'); break;
            default: val.push_back(e); break;
            }

            i+=2;
            continue;
        }

        raw.push_back(s[i]);
        val.push_back(s[i]);
        ++i;
    }

    throw runtime_error("字符串字面量未闭合");
}

static string escape_cpp_string(const string& s) {
    string out;
    for(size_t i=0; i<s.size(); ++i) {
        unsigned char c=(unsigned char)s[i];

        if(c>=0x81) {
            if(i+1>=s.size()) {
                throw runtime_error("GBK 字符不完整，无法转义");
            }
            out.push_back(s[i]);
            out.push_back(s[i+1]);
            ++i;
            continue;
        }

        switch(c) {
        case '"': out+="\\\""; break;
        case '\\': out+="\\\\"; break;
        case '\n': out+="\\n"; break;
        case '\r': out+="\\r"; break;
        case '\t': out+="\\t"; break;
        default: out.push_back((char)c); break;
        }
    }
    return out;
}

static size_t find_matching_brace(const string& s,size_t open_pos) {
    int depth=0;
    bool line_comment=false;
    bool block_comment=false;
    bool in_string=false;
    bool in_char=false;
    bool escape=false;

    for(size_t i=open_pos; i<s.size(); ++i) {
        unsigned char c=(unsigned char)s[i];

        if(c>=0x81) {
            if(i+1<s.size()) ++i;
            continue;
        }

        if(line_comment) {
            if(c=='\n') line_comment=false;
            continue;
        }

        if(block_comment) {
            if(c=='*'&&i+1<s.size()&&s[i+1]=='/') {
                block_comment=false;
                ++i;
            }
            continue;
        }

        if(in_string) {
            if(escape) escape=false;
            else if(c=='\\') escape=true;
            else if(c=='"') in_string=false;
            continue;
        }

        if(in_char) {
            if(escape) escape=false;
            else if(c=='\\') escape=true;
            else if(c=='\'') in_char=false;
            continue;
        }

        if(c=='/'&&i+1<s.size()&&s[i+1]=='/') {
            line_comment=true;
            ++i;
            continue;
        }

        if(c=='/'&&i+1<s.size()&&s[i+1]=='*') {
            block_comment=true;
            ++i;
            continue;
        }

        if(c=='"') { in_string=true; continue; }
        if(c=='\'') { in_char=true; continue; }

        if(c=='{') {
            ++depth;
        }
        else if(c=='}') {
            --depth;
            if(depth==0) return i;
        }
    }

    throw runtime_error("未找到匹配的右花括号");
}

static vector<string> collect_identifiers(const string& s,size_t start,size_t end) {
    vector<string> result;

    bool line_comment=false;
    bool block_comment=false;
    bool in_string=false;
    bool in_char=false;
    bool escape=false;

    for(size_t i=start; i<end;) {
        unsigned char c=(unsigned char)s[i];

        if(c>=0x81) { i+=2; continue; }

        if(line_comment) {
            if(c=='\n') line_comment=false;
            ++i;
            continue;
        }

        if(block_comment) {
            if(c=='*'&&i+1<end&&s[i+1]=='/') { block_comment=false; i+=2; }
            else ++i;
            continue;
        }

        if(in_string) {
            if(escape) escape=false;
            else if(c=='\\') escape=true;
            else if(c=='"') in_string=false;
            ++i;
            continue;
        }

        if(in_char) {
            if(escape) escape=false;
            else if(c=='\\') escape=true;
            else if(c=='\'') in_char=false;
            ++i;
            continue;
        }

        if(c=='/'&&i+1<end&&s[i+1]=='/') { line_comment=true; i+=2; continue; }
        if(c=='/'&&i+1<end&&s[i+1]=='*') { block_comment=true; i+=2; continue; }
        if(c=='"') { in_string=true; ++i; continue; }
        if(c=='\'') { in_char=true; ++i; continue; }

        if(is_ident_start(c)) {
            size_t j=i;
            while(j<end&&is_ident_char((unsigned char)s[j])) ++j;
            result.push_back(s.substr(i,j-i));
            i=j;
            continue;
        }

        ++i;
    }

    return result;
}

static size_t find_identifier_pos(
    const string& s,
    size_t start,
    size_t end,
    const string& name
) {
    bool line_comment=false;
    bool block_comment=false;
    bool in_string=false;
    bool in_char=false;
    bool escape=false;

    for(size_t i=start; i<end;) {
        unsigned char c=(unsigned char)s[i];

        if(c>=0x81) { i+=2; continue; }

        if(line_comment) {
            if(c=='\n') line_comment=false;
            ++i;
            continue;
        }

        if(block_comment) {
            if(c=='*'&&i+1<end&&s[i+1]=='/') { block_comment=false; i+=2; }
            else ++i;
            continue;
        }

        if(in_string) {
            if(escape) escape=false;
            else if(c=='\\') escape=true;
            else if(c=='"') in_string=false;
            ++i;
            continue;
        }

        if(in_char) {
            if(escape) escape=false;
            else if(c=='\\') escape=true;
            else if(c=='\'') in_char=false;
            ++i;
            continue;
        }

        if(c=='/'&&i+1<end&&s[i+1]=='/') { line_comment=true; i+=2; continue; }
        if(c=='/'&&i+1<end&&s[i+1]=='*') { block_comment=true; i+=2; continue; }
        if(c=='"') { in_string=true; ++i; continue; }
        if(c=='\'') { in_char=true; ++i; continue; }

        if(is_ident_start(c)) {
            size_t j=i;
            while(j<end&&is_ident_char((unsigned char)s[j])) ++j;
            string id=s.substr(i,j-i);
            if(id==name) return i;
            i=j;
            continue;
        }

        ++i;
    }

    return string::npos;
}

static void collect_block_map_init(
    const string& s,
    size_t start,
    size_t end,
    bimap<string,string>& cn_to_custom,
    unordered_set<string>& existing_cn
) {
    string pending_custom;
    bool line_comment=false;
    bool block_comment=false;
    bool in_char=false;
    bool escape=false;

    for(size_t i=start; i<end;) {
        unsigned char c=(unsigned char)s[i];

        if(c>=0x81) { i+=2; continue; }

        if(line_comment) {
            if(c=='\n') line_comment=false;
            ++i;
            continue;
        }

        if(block_comment) {
            if(c=='*'&&i+1<end&&s[i+1]=='/') { block_comment=false; i+=2; }
            else ++i;
            continue;
        }

        if(in_char) {
            if(escape) escape=false;
            else if(c=='\\') escape=true;
            else if(c=='\'') in_char=false;
            ++i;
            continue;
        }

        if(c=='/'&&i+1<end&&s[i+1]=='/') { line_comment=true; i+=2; continue; }
        if(c=='/'&&i+1<end&&s[i+1]=='*') { block_comment=true; i+=2; continue; }

        if(c=='"') {
            StringLit lit=parse_string_literal(s,i);
            if(!pending_custom.empty()) {
                cn_to_custom.insert_or_assign(lit.value,pending_custom);
                existing_cn.insert(lit.value);
                pending_custom.clear();
            }
            i=lit.end;
            continue;
        }

        if(c=='\'') { in_char=true; ++i; continue; }

        if(is_ident_start(c)) {
            size_t j=i;
            while(j<end&&is_ident_char((unsigned char)s[j])) ++j;
            string id=s.substr(i,j-i);

            if(id=="BlockType") {
                size_t k=j;
                while(k<end&&isspace((unsigned char)s[k])) ++k;
                if(k+1<end&&s[k]==':'&&s[k+1]==':') {
                    k+=2;
                    while(k<end&&isspace((unsigned char)s[k])) ++k;
                    if(k<end&&is_ident_start((unsigned char)s[k])) {
                        size_t m=k;
                        while(m<end&&is_ident_char((unsigned char)s[m])) ++m;
                        pending_custom=s.substr(k,m-k);
                        i=m;
                        continue;
                    }
                }
            }

            i=j;
            continue;
        }

        ++i;
    }
}

static void collect_transform_map_keys(
    const string& s,
    size_t start,
    size_t end,
    unordered_set<string>& keys
) {
    bool line_comment=false;
    bool block_comment=false;

    for(size_t i=start; i<end;) {
        unsigned char c=(unsigned char)s[i];

        if(c>=0x81) { i+=2; continue; }

        if(line_comment) {
            if(c=='\n') line_comment=false;
            ++i;
            continue;
        }

        if(block_comment) {
            if(c=='*'&&i+1<end&&s[i+1]=='/') { block_comment=false; i+=2; }
            else ++i;
            continue;
        }

        if(c=='/'&&i+1<end&&s[i+1]=='/') { line_comment=true; i+=2; continue; }
        if(c=='/'&&i+1<end&&s[i+1]=='*') { block_comment=true; i+=2; continue; }

        if(c=='"') {
            StringLit lit=parse_string_literal(s,i);
            keys.insert(lit.value);
            i=lit.end;
            continue;
        }

        if(is_ident_start(c)) {
            size_t j=i;
            while(j<end&&is_ident_char((unsigned char)s[j])) ++j;
            string id=s.substr(i,j-i);

            if(id=="identity") {
                size_t k=j;
                while(k<end&&isspace((unsigned char)s[k])) ++k;
                if(k<end&&s[k]=='(') {
                    ++k;
                    while(k<end&&isspace((unsigned char)s[k])) ++k;
                    if(k<end&&is_ident_start((unsigned char)s[k])) {
                        size_t m=k;
                        while(m<end&&is_ident_char((unsigned char)s[m])) ++m;
                        keys.insert(s.substr(k,m-k));
                        i=m;
                        continue;
                    }
                }
            }

            i=j;
            continue;
        }

        ++i;
    }
}

static string read_file_lf(const string& path) {
    ifstream fin(path,ios::binary);
    if(!fin) throw runtime_error("无法打开文件："+path);

    stringstream ss;
    ss<<fin.rdbuf();
    string input=ss.str();

    string output;
    output.reserve(input.size());

    for(size_t i=0; i<input.size(); ++i) {
        if(input[i]=='\r'&&i+1<input.size()&&input[i+1]=='\n') {
            output.push_back('\n');
            ++i;
        }
        else {
            output.push_back(input[i]);
        }
    }

    return output;
}

static void write_file_crlf(const string& path,const string& lf_text) {
    ofstream fout(path,ios::binary|ios::trunc);
    if(!fout) throw runtime_error("无法写入文件："+path);

    for(char c:lf_text) {
        if(c=='\n') fout<<"\r\n";
        else fout<<c;
    }
}

static CodeInfo preprocess() {
    CodeInfo info;

    info.world_text=read_file_lf("world_data.h");
    info.cpp_text=read_file_lf("MC地图转换程序.cpp");

    const string enum_key="enum class BlockType";
    size_t enum_pos=info.world_text.find(enum_key);
    if(enum_pos==string::npos) throw runtime_error("world_data.h 中未找到 enum class BlockType");

    size_t enum_open=info.world_text.find('{',enum_pos);
    if(enum_open==string::npos) throw runtime_error("enum class BlockType 后未找到 {");

    size_t enum_close=find_matching_brace(info.world_text,enum_open);

    vector<string> enum_ids=collect_identifiers(info.world_text,enum_open+1,enum_close);
    for(const string& id:enum_ids) info.existing_custom.insert(id);

    size_t count_pos=find_identifier_pos(info.world_text,enum_open+1,enum_close,"COUNT");
    if(count_pos==string::npos) throw runtime_error("BlockType 中未找到 COUNT");

    info.world_count_line_start=line_start(info.world_text,count_pos);

    size_t block_map_pos=find_identifier_pos(info.world_text,enum_close,info.world_text.size(),"block_map");
    if(block_map_pos==string::npos) throw runtime_error("world_data.h 中未找到 block_map");

    size_t equal_pos=info.world_text.find('=',block_map_pos);
    if(equal_pos==string::npos) throw runtime_error("block_map 后未找到 =");

    size_t block_map_open=info.world_text.find('{',equal_pos);
    if(block_map_open==string::npos) throw runtime_error("block_map 后未找到 {");

    size_t block_map_close=find_matching_brace(info.world_text,block_map_open);

    collect_block_map_init(info.world_text,block_map_open+1,block_map_close,
        info.cn_to_custom,info.existing_cn);

    info.world_block_map_open=block_map_open;
    info.world_block_map_close=block_map_close;

    size_t cb_pos=find_identifier_pos(info.world_text,0,info.world_text.size(),"clear_block");
    if(cb_pos==string::npos) throw runtime_error("world_data.h 中未找到 clear_block");

    size_t cb_open=info.world_text.find('{',cb_pos);
    if(cb_open==string::npos) throw runtime_error("clear_block 后未找到 {");

    size_t cb_close=find_matching_brace(info.world_text,cb_open);

    size_t pwm_pos=find_identifier_pos(info.world_text,cb_open+1,cb_close,"performance_wait_manager");
    if(pwm_pos==string::npos) throw runtime_error("clear_block 中未找到 performance_wait_manager");

    info.world_clear_block_pwm_pos=pwm_pos;

    size_t btm_pos=info.cpp_text.find("block_transform_map");
    if(btm_pos==string::npos) throw runtime_error("MC地图转换程序.cpp 中未找到 block_transform_map");

    size_t btm_eq=info.cpp_text.find('=',btm_pos);
    if(btm_eq==string::npos) throw runtime_error("block_transform_map 后未找到 =");

    size_t btm_open=info.cpp_text.find('{',btm_eq);
    if(btm_open==string::npos) throw runtime_error("block_transform_map 后未找到 {");

    size_t btm_close=find_matching_brace(info.cpp_text,btm_open);

    collect_transform_map_keys(info.cpp_text,btm_open+1,btm_close,info.existing_mc_keys);

    info.cpp_block_transform_map_close=btm_close;

    size_t p=btm_close;
    while(p>btm_open&&isspace((unsigned char)info.cpp_text[p-1])) --p;

    char prev=p>btm_open?info.cpp_text[p-1]:'\0';
    info.cpp_need_leading_comma=(prev!=','&&prev!=')');

    return info;
}

static bool parse_bool(const string& s,bool& out) {
    if(s=="0") { out=false; return true; }
    if(s=="1") { out=true; return true; }
    if(s=="true") { out=true; return true; }
    if(s=="false") { out=false; return true; }
    return false;
}

static bool mc_included(
    const string& mc,
    const unordered_set<string>& existing_mc_keys,
    const unordered_set<string>& added_mc
) {
    if(existing_mc_keys.find(mc)!=existing_mc_keys.end()) return true;
    if(added_mc.find(mc)!=added_mc.end()) return true;
    if(mc.find("_door")!=string::npos) return true;
    if(mc.find("_trapdoor")!=string::npos) return true;
    if(mc.find("planks")!=string::npos) return true;
    return false;
}

static void write_code_files(const CodeInfo& info,const vector<NewBlock>& blocks) {
    if(blocks.empty()) return;

    string world=info.world_text;

    string enum_insert;
    string block_map_insert;
    string clear_insert;

    bool has_normal=false;

    for(const NewBlock& b:blocks) {
        if(b.rewrite) continue;
        has_normal=true;

        enum_insert+="    "+b.custom+",\n";
        block_map_insert+="    {BlockType::"+b.custom+",\""+escape_cpp_string(b.cn)+"\"},\n";

        if(b.clear) clear_insert+=",BlockType::"+b.custom;
    }

    if(!clear_insert.empty()) clear_insert+=" ";

    bool block_map_need_comma=false;
    if(has_normal&&!block_map_insert.empty()) {
        size_t p=info.world_block_map_close;
        while(p>info.world_block_map_open&&isspace((unsigned char)world[p-1])) --p;
        char prev=p>info.world_block_map_open?world[p-1]:'\0';
        block_map_need_comma=(prev!=','&&prev!='{');
    }

    vector<pair<size_t,string>> insertions;
    if(has_normal) {
        insertions.emplace_back(info.world_count_line_start,enum_insert);

        string bm=block_map_insert;
        if(block_map_need_comma) bm=",\n"+bm;
        insertions.emplace_back(info.world_block_map_close,bm);

        if(!clear_insert.empty())
            insertions.emplace_back(info.world_clear_block_pwm_pos,clear_insert);
    }

    sort(insertions.begin(),insertions.end(),
        [](const auto& a,const auto& b) { return a.first>b.first; });

    for(const auto& item:insertions) world.insert(item.first,item.second);

    if(has_normal) write_file_crlf("world_data.h",world);

    string cpp=info.cpp_text;
    string cpp_insert;
    if(info.cpp_need_leading_comma) cpp_insert+=",\n";
    else if(info.cpp_block_transform_map_close>0&&
        cpp[info.cpp_block_transform_map_close-1]!='\n')
        cpp_insert+="\n";

    for(const NewBlock& b:blocks) {
        if(b.custom==b.mc)
            cpp_insert+="    identity("+b.custom+")\n";
        else
            cpp_insert+="    {\""+escape_cpp_string(b.mc)+"\",BlockType::"+b.custom+"},\n";
    }

    cpp.insert(info.cpp_block_transform_map_close,cpp_insert);
    write_file_crlf("MC地图转换程序.cpp",cpp);
}

static void backup_files() {
    fs::create_directories(k_backup_dir);
    fs::copy_file("world_data.h",k_backup_dir/"world_data.h",fs::copy_options::overwrite_existing);
    fs::copy_file("MC地图转换程序.cpp",k_backup_dir/"MC地图转换程序.cpp",fs::copy_options::overwrite_existing);
}

static void restore_files() {
    try {
        if(fs::exists(k_backup_dir/"world_data.h")&&
            fs::exists(k_backup_dir/"MC地图转换程序.cpp")) {
            fs::copy_file(k_backup_dir/"world_data.h","world_data.h",
                fs::copy_options::overwrite_existing);
            fs::copy_file(k_backup_dir/"MC地图转换程序.cpp","MC地图转换程序.cpp",
                fs::copy_options::overwrite_existing);
            cout<<"已从备份恢复代码文件。"<<endl;
        }
    }
    catch(const exception& e) {
        cout<<"从备份恢复代码文件失败："<<e.what()<<endl;
    }
    catch(...) {
        cout<<"从备份恢复代码文件失败：未知异常"<<endl;
    }
}

static void append_new_blocks(const vector<NewBlock>& blocks) {
    if(blocks.empty()) return;

    ofstream fout("new_blocks.txt",ios::app);
    if(!fout) throw runtime_error("无法打开 new_blocks.txt 进行写入");

    for(const NewBlock& b:blocks) {
        if(b.rewrite) fout<<b.mc<<' '<<b.cn<<" 3\n";
        else fout<<b.mc<<' '<<b.cn<<' '<<b.custom<<' '<<(b.clear?1:0)<<'\n';
    }
}

static void compare_textures(const unordered_set<string>& cn_set) {
    fs::path dir("textures");
    if(!fs::exists(dir)||!fs::is_directory(dir)) {
        cout<<"未找到 textures 文件夹，跳过材质包比较。"<<endl;
        return;
    }

    unordered_set<string> tex;
    for(const auto& entry:fs::directory_iterator(dir)) {
        if(entry.is_regular_file()) tex.insert(entry.path().stem().string());
    }

    vector<string> only_tex,only_cn;
    for(const auto& t:tex) if(cn_set.find(t)==cn_set.end()) only_tex.push_back(t);
    for(const auto& c:cn_set) if(tex.find(c)==tex.end()) only_cn.push_back(c);

    sort(only_tex.begin(),only_tex.end());
    sort(only_cn.begin(),only_cn.end());

    cout<<"以下为材质包与方块中文名集合的差异："<<endl;
    for(const auto& t:only_tex)
        cout<<"  方块「"<<t<<"」只出现在材质包中，而未出现在方块中文名集合中"<<endl;
    for(const auto& c:only_cn)
        cout<<"  方块「"<<c<<"」只出现在方块中文名集合中，而未出现在材质包中"<<endl;
}

static vector<string> read_console_lines() {
    cout<<"请输入方块信息（每行：MC注册名 中文名 自定义注册名 是否透明），空行结束："
        <<endl;

    cin.ignore(numeric_limits<streamsize>::max(),'\n');

    vector<string> lines;
    string line;
    while(getline(cin,line)) {
        if(trim(line).empty()) break;
        lines.push_back(line);
    }
    return lines;
}

static vector<string> read_file_lines() {
    ifstream fin("new_blocks.txt");
    if(!fin.is_open()) {
        if(fs::exists("new_blocks.txt"))
            throw runtime_error("无法打开 new_blocks.txt 进行读取");
        return {};
    }

    vector<string> lines;
    string line;
    while(getline(fin,line)) {
        if(trim(line).empty()) break;
        lines.push_back(line);
    }
    return lines;
}

static void parse_input_lines(
    const vector<string>& lines,
    CodeInfo& info,
    vector<NewBlock>& blocks,
    vector<pair<string,string>>& skipped
) {
    unordered_set<string> added_mc;

    for(const string& line:lines) {
        istringstream iss(line);
        string mc,cn,custom;

        if(!(iss>>mc)) {
            skipped.push_back({"(无法解析)","字段不足"});
            continue;
        }

        if(!(iss>>cn>>custom)) {
            skipped.push_back({mc,"字段不足"});
            continue;
        }

        // ---- 转写模式 ----
        if(custom=="3") {
            const string* target=info.cn_to_custom.find_by_key(cn);
            if(!target) {
                skipped.push_back({mc,"转写目标中文名不存在"});
                continue;
            }
            if(mc_included(mc,info.existing_mc_keys,added_mc)) {
                skipped.push_back({mc,"MC 注册名已被包含"});
                continue;
            }

            NewBlock nb;
            nb.mc=mc;
            nb.cn=cn;
            nb.custom=*target;
            nb.clear=false;
            nb.rewrite=true;
            blocks.push_back(nb);

            added_mc.insert(mc);
            continue;
        }

        // ---- 普通模式 ----
        string bstr;
        if(!(iss>>bstr)) {
            skipped.push_back({mc,"字段不足"});
            continue;
        }

        if(!isSafeCppVariableName(custom)) {
            skipped.push_back({mc,"自定义注册名不合法"});
            continue;
        }

        bool clear=false;
        if(!parse_bool(bstr,clear)) {
            skipped.push_back({mc,"是否为透明方块输入不正确"});
            continue;
        }

        if(mc_included(mc,info.existing_mc_keys,added_mc)) {
            skipped.push_back({mc,"MC 注册名已被包含"});
            continue;
        }

        if(info.existing_cn.find(cn)!=info.existing_cn.end()) {
            skipped.push_back({mc,"中文名重复"});
            continue;
        }

        if(custom=="COUNT"||
            info.existing_custom.find(custom)!=info.existing_custom.end()) {
            skipped.push_back({mc,"自定义注册名重复或非法"});
            continue;
        }

        NewBlock nb;
        nb.mc=mc;
        nb.cn=cn;
        nb.custom=custom;
        nb.clear=clear;
        nb.rewrite=false;
        blocks.push_back(nb);

        added_mc.insert(mc);
        info.existing_cn.insert(cn);
        info.existing_custom.insert(custom);
        info.cn_to_custom.insert_or_assign(cn,custom);
    }
}

static int run() {
    CodeInfo info=preprocess();

    cout<<"请输入模式："<<endl;
    cout<<"  0：逐个添加模式"<<endl;
    cout<<"  1：批量添加模式"<<endl;
    cout<<"模式（0 或 1）：";

    int mode=-1;
    if(!(cin>>mode)) throw runtime_error("模式读取失败");
    if(mode!=0&&mode!=1) throw runtime_error("模式只能为 0 或 1");

    vector<NewBlock> blocks;

    if(mode==0) {
        backup_files();

        unordered_set<string> added_mc;

        while(true) {
            string mc;
            cout<<"请输入 MC 注册名（输入 -1 退出）：";
            if(!(cin>>mc)) throw runtime_error("MC 注册名读取失败");

            if(mc=="-1") break;

            if(mc_included(mc,info.existing_mc_keys,added_mc)) {
                cout<<"该方块已被现有规则包含，跳过。"<<endl;
                continue;
            }

            string cn;
            bool rewrite=false;
            string rewrite_custom;

            while(true) {
                cout<<"请输入中文名：";
                if(!(cin>>cn)) throw runtime_error("中文名读取失败");

                if(info.existing_cn.find(cn)==info.existing_cn.end()) break;

                bool decided=false;
                while(!decided) {
                    cout<<"该中文名已存在，是否确认将该MC方块写为该方块？"
                        "（如果是，请输入3，否则输入2）：";
                    string ans;
                    if(!(cin>>ans)) throw runtime_error("转写确认读取失败");

                    if(ans=="2") {
                        decided=true;
                    }
                    else if(ans=="3") {
                        const string* p=info.cn_to_custom.find_by_key(cn);
                        if(!p) throw runtime_error("内部错误：中文名映射缺失");
                        rewrite=true;
                        rewrite_custom=*p;
                        decided=true;
                    }
                    else {
                        cout<<"请输入2或3（2表示否，3表示是）。"<<endl;
                    }
                }

                if(rewrite) break;
            }

            if(rewrite) {
                NewBlock nb;
                nb.mc=mc;
                nb.cn=cn;
                nb.custom=rewrite_custom;
                nb.clear=false;
                nb.rewrite=true;
                blocks.push_back(nb);

                added_mc.insert(mc);
                continue;
            }

            string custom;
            bool back_to_mc=false;

            while(true) {
                cout<<"请输入自定义注册名：";
                if(!(cin>>custom)) throw runtime_error("自定义注册名读取失败");

                if(!isSafeCppVariableName(custom)) {
                    cout<<"自定义注册名不合法（需满足C++变量命名规则），请重新输入。"<<endl;
                    continue;
                }

                if(custom=="COUNT"||
                    info.existing_custom.find(custom)!=info.existing_custom.end()) {

                    const string* existing_cn_of_custom=
                        info.cn_to_custom.find_by_value(custom);
                    bool cn_matches=
                        (existing_cn_of_custom&&*existing_cn_of_custom==cn);

                    if(!cn_matches) {
                        cout<<"该自定义名已存在，但其中文名与你输入的不一致，"
                            "无法转写，请重新输入中文名。"<<endl;
                        back_to_mc=true;
                        break;
                    }

                    bool do_rewrite=false;
                    bool decided=false;
                    while(!decided) {
                        cout<<"该自定义方块已存在，是否确认将该MC方块写为该方块？"
                            "（如果是，请输入3，否则输入2）：";
                        string ans;
                        if(!(cin>>ans)) throw runtime_error("转写确认读取失败");

                        if(ans=="2") { decided=true; do_rewrite=false; }
                        else if(ans=="3") { decided=true; do_rewrite=true; }
                        else cout<<"请输入2或3（2表示否，3表示是）。"<<endl;
                    }

                    if(do_rewrite) {
                        NewBlock nb;
                        nb.mc=mc;
                        nb.cn=cn;
                        nb.custom=custom;
                        nb.clear=false;
                        nb.rewrite=true;
                        blocks.push_back(nb);

                        added_mc.insert(mc);
                        rewrite=true;
                        break;
                    }

                    continue;
                }

                break;
            }

            if(back_to_mc) {
                cout<<"已放弃本方块，请重新输入 MC 注册名。"<<endl;
                continue;
            }

            if(rewrite) continue;

            bool clear=false;
            while(true) {
                cout<<"是否为透明方块（0/1，true/false）：";
                string bstr;
                if(!(cin>>bstr)) throw runtime_error("透明标记读取失败");

                if(parse_bool(bstr,clear)) break;
                cout<<"布尔值无效，请重新输入。"<<endl;
            }

            NewBlock nb;
            nb.mc=mc;
            nb.cn=cn;
            nb.custom=custom;
            nb.clear=clear;
            nb.rewrite=false;
            blocks.push_back(nb);

            added_mc.insert(mc);
            info.existing_cn.insert(cn);
            info.existing_custom.insert(custom);
            info.cn_to_custom.insert_or_assign(cn,custom);
        }

        cout<<"以下为本次新增方块信息（MC注册名 中文名 自定义注册名 是否透明）："<<endl;
        for(const NewBlock& b:blocks) {
            if(b.rewrite) cout<<b.mc<<' '<<b.cn<<" 3\n";
            else cout<<b.mc<<' '<<b.cn<<' '<<b.custom<<' '
                <<(b.clear?1:0)<<'\n';
        }

        append_new_blocks(blocks);
        write_code_files(info,blocks);
        compare_textures(info.existing_cn);
    }
    else {
        backup_files();

        bool from_file=false;
        vector<string> input_lines;

        ifstream fin_test("new_blocks.txt");
        if(fin_test.is_open()) {
            fin_test.close();
            from_file=true;
            input_lines=read_file_lines();
        }
        else if(fs::exists("new_blocks.txt")) {
            throw runtime_error("无法打开 new_blocks.txt 进行读取");
        }
        else {
            input_lines=read_console_lines();
        }

        vector<pair<string,string>> skipped;
        parse_input_lines(input_lines,info,blocks,skipped);

        if(!skipped.empty()) {
            cout<<"以下方块被跳过："<<endl;
            for(const auto& s:skipped)
                cout<<"  "<<s.first<<"："<<s.second<<endl;
        }

        bool any_rewrite=false;
        for(const auto& b:blocks) if(b.rewrite) { any_rewrite=true; break; }
        if(any_rewrite) {
            cout<<"以下方块仅写入了 block_transform_map："<<endl;
            for(const auto& b:blocks)
                if(b.rewrite)
                    cout<<"  "<<b.mc<<" -> BlockType::"<<b.custom<<endl;
        }

        write_code_files(info,blocks);

        if(from_file) {
            error_code ec;
            fs::remove("new_blocks.txt",ec);
            if(ec) throw runtime_error("删除 new_blocks.txt 失败："+ec.message());
        }

        compare_textures(info.existing_cn);
    }

    return 0;
}

int main() {
    int ret=0;
    try {
        ret=run();
    }
    catch(const exception& e) {
        cout<<"错误："<<e.what()<<endl;
        restore_files();
        ret=1;
    }
    catch(...) {
        cout<<"错误：未知异常"<<endl;
        restore_files();
        ret=1;
    }

    system("pause");
    return ret;
}