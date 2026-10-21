#pragma once
#include <windows.h>
#include <imm.h>
#include <string>

#pragma comment(lib, "imm32.lib")

class IMEInput {
private:
    HWND hwnd=nullptr;
    bool active=false;

    static std::string wstring_to_utf8(const std::wstring& wstr) {
        if(wstr.empty()) return {};
        int len=WideCharToMultiByte(CP_UTF8,0,wstr.c_str(),(int)wstr.size(),nullptr,0,nullptr,nullptr);
        std::string result(len,'\0');
        WideCharToMultiByte(CP_UTF8,0,wstr.c_str(),(int)wstr.size(),result.data(),len,nullptr,nullptr);
        return result;
    }

    std::wstring input_content; // 存储已确认的 UTF-16 文本
public:
    size_t cursor=0; // 逻辑光标位置（在 input_content 中的索引）

    // 初始化（传入主窗口句柄）
    void init(HWND hwnd) {
        this->hwnd=hwnd;
    }

    // 外部传入 wstring 设置现有文本，光标自动移至末尾
    void setText(const std::wstring& text) {
        input_content=text;
        cursor=input_content.size(); // 光标置于末尾
    }

    // 开启文本输入模式（保留已有文本，打开 IME）
    void startInput() {
        if(active) return;
        active=true;
        // 注意：不清空 input_content，保留预设文本
        HIMC himc=ImmGetContext(hwnd);
        if(himc) {
            ImmSetOpenStatus(himc,TRUE);
            ImmReleaseContext(hwnd,himc);
        }
    }

    // 退出文本输入模式（不自动清空文本，由外部决定是否保留）
    void endInput() {
        if(!active) return;
        active=false;
        HIMC himc=ImmGetContext(hwnd);
        if(himc) {
            ImmSetOpenStatus(himc,FALSE);
            ImmReleaseContext(hwnd,himc);
        }
    }

    // 是否处于文本输入模式
    bool isActive() const { return active; }

    // 清空已确认的文本
    void clear() {
        input_content.clear();
        cursor=0;
    }

    // 获取当前已确认的文本（UTF-8 格式）
    std::string getFinalText() const {
        return wstring_to_utf8(input_content);
    }

    // 获取当前已确认的文本（UTF-16 格式）
    const std::wstring& getFinalWstr() const {
        return input_content;
    }

    // 处理 IME 消息和字符消息（在窗口过程中调用）
    void processMessage(UINT msg,WPARAM wParam,LPARAM lParam) {
        if(!active) return;

        switch(msg) {
            case WM_IME_COMPOSITION:
                // 只处理最终确认的字符（不处理组合中的临时字符串）
                if(lParam&GCS_RESULTSTR) {
                    HIMC himc=ImmGetContext(hwnd);
                    if(himc) {
                        DWORD size=ImmGetCompositionStringW(himc,GCS_RESULTSTR,nullptr,0);
                        if(size>0) {
                            std::wstring result(size/sizeof(wchar_t),L'\0');
                            ImmGetCompositionStringW(himc,GCS_RESULTSTR,(void*)result.data(),size);
                            // 插入到当前光标位置
                            if(cursor>input_content.size()) cursor=input_content.size();
                            input_content.insert(cursor,result);
                            cursor+=result.size();
                        }
                        ImmReleaseContext(hwnd,himc);
                    }
                }
                break;

            case WM_CHAR:
                // 退格键 (ASCII 8) 删除光标前一个字符
                if(wParam==8) {
                    if(cursor>0) {
                        input_content.erase(cursor-1,1);
                        cursor--;
                    }
                }
                // 普通可打印字符（包括英文、数字、符号等）
                else if(wParam>=32&&wParam<=126) {
                    if(cursor>input_content.size()) cursor=input_content.size();
                    input_content.insert(cursor,1,(wchar_t)wParam);
                    cursor++;
                }
                break;
        }
    }
} IME;