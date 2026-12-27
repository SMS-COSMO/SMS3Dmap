//#define mobile_debug
//#define NO_RENDER
// 单线程移植开关（如微信小游戏）：定义后互斥锁退化为空实现，
// 面合并 / 字形加载 / 寻路 / 存档改由主线程按帧推进，/fill 等后台任务就地执行。
// 详见 concurrency.h。
//#define SMS_NO_THREADS
#include<cstdlib>
#ifdef SMS_IOS
#include <sys/utsname.h>
#endif
#include<stdexcept>
#include"renderAPI.h"
#if defined(__OHOS__)
#include"ohos_legacy.h"
#endif
#include<iostream>
//#include"test.h"
using namespace std;
#if !defined(__EMSCRIPTEN__) && !defined(SMS_IOS)
// EGL 相关全局状态（wasm 不使用：上下文由 JS 画布创建）
EGLDisplay display=EGL_NO_DISPLAY;
EGLSurface surface=EGL_NO_SURFACE;
EGLContext context=EGL_NO_CONTEXT;
EGLNativeWindowType nativeWindow;

/// <summary>
/// 创建窗口表面的候选配置：可渲染 OpenGL ES 3.x、RGBA8888、深度 24、模板 8
/// </summary>
static const EGLint surface_attribs[]={
    EGL_SURFACE_TYPE,EGL_WINDOW_BIT,//声明该配置可用于创建：窗口表面
    EGL_RENDERABLE_TYPE,EGL_OPENGL_ES3_BIT_KHR, // 请求OpenGL ES 3.x
    EGL_RED_SIZE,8,
    EGL_GREEN_SIZE,8,
    EGL_BLUE_SIZE,8,
    EGL_ALPHA_SIZE,8,
    EGL_DEPTH_SIZE,24,
    EGL_STENCIL_SIZE,8,//指定模板缓冲区的位深度
    EGL_NONE
};
#if defined(_WIN32)
// ANGLE 平台扩展常量：部分 EGL 头文件不提供 eglext_angle.h，这里按需补齐
#ifndef EGL_PLATFORM_ANGLE_ANGLE
#define EGL_PLATFORM_ANGLE_ANGLE 0x3202
#endif
#ifndef EGL_PLATFORM_ANGLE_TYPE_ANGLE
#define EGL_PLATFORM_ANGLE_TYPE_ANGLE 0x3203
#endif
#ifndef EGL_PLATFORM_ANGLE_TYPE_VULKAN_ANGLE
#define EGL_PLATFORM_ANGLE_TYPE_VULKAN_ANGLE 0x3450
#endif
/// <summary>eglGetPlatformDisplayEXT 的函数指针类型（EGL_EXT_platform_base），调用约定与 EGL 保持一致</summary>
typedef EGLDisplay (EGLAPIENTRY *PFN_getPlatformDisplayEXT)(EGLenum,void*,const EGLint*);
#endif
#endif

struct General_Processor{
    void first_click(ivec2 pos=player.ms[0].this_pos){//鼠标左键/第一根手指按下
        if(stage.error.wait()){
            if(stage.error.interact(pos))return;
        }
        if(stage.page==Page::world){
            if(stage.world.message.wait()){
                stage.world.message.interact(pos);
                return;
            }
            if(click_UI.interact(pos))return;
            if(player.mode!=gamemode::creative)return;
            
#if defined(_WIN32)||defined(SMS_WEB)//挖掘鼠标指向的方块
            auto block_pos=point_block(vec3(player.camera_position)+vec3{0,sight_height,0},player.direction,0,0);
            if(block_pos)chunks.write(block_pos->x,block_pos->y,block_pos->z,{BlockType::air,0});
#elif defined(__ANDROID__)||defined(__OHOS__)||defined(SMS_IOS)//将鼠标指向的方块设置为方块
            auto block_pos=point_block(vec3(player.camera_position)+vec3{0,sight_height,0},player.direction,1,0);
            if(block_pos)chunks.write(block_pos->x,block_pos->y,block_pos->z,{BlockType::unknown,0});//BlockType(rand()%(int(BlockType::COUNT)-1)+1)
#endif
        }
        else if(stage.page==Page::search){
            if(stage.search.message.wait()){
                stage.search.message.interact(pos);
                return;
            }
            click_UI.interact(pos);
        }else{
            if(stage.settings.message.wait()){
                stage.settings.message.interact(pos);
                return;
            }
            if(stage.settings.selection.on()){
                stage.settings.selection.interact(pos);
                return;
            }
            click_UI.interact(pos);
        }
    }
    void second_click(){//鼠标右键/第二根手指按下
        if(stage.page!=Page::world||player.mode!=gamemode::creative)return;
#if defined(_WIN32)||defined(SMS_WEB)//将鼠标指向的方块设置为方块
        auto block_pos=point_block(vec3(player.camera_position)+vec3{0,sight_height,0},player.direction,1,0);
        if(block_pos)chunks.write(block_pos->x,block_pos->y,block_pos->z,{BlockType::unknown,0});//BlockType(rand()%(int(BlockType::COUNT)-1)+1)
#elif defined(__ANDROID__)||defined(__OHOS__)||defined(SMS_IOS)// 挖掘鼠标指向的方块
        auto block_pos=point_block(vec3(player.camera_position)+vec3{0,sight_height,0},player.direction,0,0);
        if(block_pos)chunks.write(block_pos->x,block_pos->y,block_pos->z,{BlockType::air,0});
#endif
    }
}gp;
#if !defined(__EMSCRIPTEN__) && !defined(SMS_IOS)
// EGL 初始化工具（桌面/Android/OHOS 使用；wasm 由 JS 侧直接建 WebGL2 上下文）
/// <summary>
/// 取得并初始化一个可用的 EGLDisplay
/// </summary>
/// <param name="nativeDisplay">原生 display 句柄</param>
/// <param name="angleVulkan">为 true 时优先通过 ANGLE 平台接口申请 Vulkan 后端，失败自动退回默认后端</param>
/// <returns>初始化成功的 EGLDisplay；全部尝试失败时返回 EGL_NO_DISPLAY</returns>
static EGLDisplay open_display(EGLNativeDisplayType nativeDisplay,bool angleVulkan){
#if defined(_WIN32)
    if(angleVulkan){
        // 动态取扩展入口，避免对 EGL_EXT_platform_base 产生链接期依赖
        auto getPlatformDisplay=reinterpret_cast<PFN_getPlatformDisplayEXT>(eglGetProcAddress("eglGetPlatformDisplayEXT"));
        if(getPlatformDisplay){
            const EGLint attribs[]={
                EGL_PLATFORM_ANGLE_TYPE_ANGLE,EGL_PLATFORM_ANGLE_TYPE_VULKAN_ANGLE,
                EGL_NONE
            };
            EGLDisplay angle_display=getPlatformDisplay(EGL_PLATFORM_ANGLE_ANGLE,nativeDisplay,attribs);
            if(angle_display!=EGL_NO_DISPLAY){
                if(eglInitialize(angle_display,nullptr,nullptr))return angle_display;
                // 失败点2：ANGLE 编入了 Vulkan 后端但系统缺 Vulkan 运行库（如 vulkan-1.dll），
                // display 虽已取出却不可用，必须先终止它再整体回退到默认后端
                eglTerminate(angle_display);
            }
            // 失败点1：该 ANGLE 版本未编译 Vulkan 后端，platform 不被识别（返回 EGL_BAD_PARAMETER）
            (void)eglGetError();
        }
    }
#else
    (void)angleVulkan;
#endif
    EGLDisplay default_display=eglGetDisplay(nativeDisplay);
    if(default_display==EGL_NO_DISPLAY){
        (void)eglGetError();
        return EGL_NO_DISPLAY;
    }
    if(!eglInitialize(default_display,nullptr,nullptr)){
        eglTerminate(default_display);
        (void)eglGetError();
        return EGL_NO_DISPLAY;
    }
    return default_display;
}

/// <summary>
/// 把 EGL 错误码格式化为带 "0x" 前缀的十六进制字符串，供失败日志输出使用。
/// </summary>
/// <param name="code">eglGetError() 返回的错误码</param>
/// <returns>形如 "0x3001" 的字符串</returns>
static string egl_error_hex(EGLint code){
    ostringstream oss;
    oss<<"0x"<<hex<<code<<dec;
    return oss.str();
}

/// <summary>
/// 在已初始化的 display 上创建 config、窗口表面与上下文，并绑定为当前上下文。
/// 失败时会销毁本函数内已创建的资源，保证调用方可以整体回退到下一档而不残留资源。
/// </summary>
/// <param name="d">已完成 eglInitialize 的 display</param>
/// <param name="win">原生窗口句柄</param>
/// <param name="versions">依次尝试的 (主版本,次版本) 列表</param>
/// <param name="count">版本列表长度</param>
/// <returns>成功时全局 display/surface/context 均已就绪并已绑定为当前上下文</returns>
static bool init_on_display(EGLDisplay d,EGLNativeWindowType win,const EGLint (*versions)[2],int count){
    EGLint config_count=0;
    EGLConfig config=nullptr;
    if(!eglChooseConfig(d,surface_attribs,&config,1,&config_count)||config_count==0){
        //仅首次运行时记录：失败信息对排查设备兼容问题有价值，但常规启动无需反复写日志
        if(first_run==0)Log("eglChooseConfig failed, eglGetError="+egl_error_hex(eglGetError()));
        return false;
    }
    EGLSurface new_surface=eglCreateWindowSurface(d,config,win,nullptr);
    if(new_surface==EGL_NO_SURFACE){
        if(first_run==0)Log("eglCreateWindowSurface failed, eglGetError="+egl_error_hex(eglGetError()));
        (void)eglGetError();
        return false;
    }
    for(int i=0;i<count;++i){
        const EGLint attribs[]={
            EGL_CONTEXT_MAJOR_VERSION,versions[i][0],
            EGL_CONTEXT_MINOR_VERSION,versions[i][1],
            EGL_NONE
        };
        EGLContext new_context=eglCreateContext(d,config,EGL_NO_CONTEXT,attribs);
        if(new_context!=EGL_NO_CONTEXT){
            if(eglMakeCurrent(d,new_surface,new_surface,new_context)){
                display=d; surface=new_surface; context=new_context;
                // 记录实际拿到的次版本号：驱动可能给出低于请求值的上下文，
                // 后续性能优化必须以此为准，不能用请求值代替
                GLint minor=0;
                glGetIntegerv(GL_MINOR_VERSION,&minor);
                if(minor<=0){
                    // 驱动未实现 GL_MINOR_VERSION 时，退化为解析 "OpenGL ES 3.x" 中的小版本数字
                    const GLubyte* raw=glGetString(GL_VERSION);
                    string ver=raw?reinterpret_cast<const char*>(raw):"";
                    size_t dot=ver.find('.');
                    if(dot!=string::npos&&dot+1<ver.size()&&ver[dot+1]>='0'&&ver[dot+1]<='9')
                        minor=ver[dot+1]-'0';
                }
                GLES_minor_version=minor>0?minor:0;
                return true;
            }
            eglDestroyContext(d,new_context);
        }
        // 读掉 sticky 错误，避免上一档的失败状态污染下一档的判断
        (void)eglGetError();
    }
    eglDestroySurface(d,new_surface);
    (void)eglGetError();
    return false;
}

/// <summary>
/// 初始化 EGL 上下文。按候选档位依次尝试，任一档失败则丢弃该档全部资源后整体回退。
/// Windows：ANGLE Vulkan 后端 + ES 3.2，失败回退默认后端 + ES 3.1；
/// Android：默认后端下依次尝试 ES 3.2 → ES 3.1（最低 3.1，不回退到 3.0）。
/// </summary>
/// <param name="nativeWindow">原生窗口句柄</param>
/// <param name="nativeDisplay">原生 display 句柄</param>
/// <returns>成功返回 true；失败返回 false，调用方不得再调用任何 GL 函数</returns>
bool EGL_init(EGLNativeWindowType nativeWindow,EGLNativeDisplayType nativeDisplay){
    static const EGLint versions_32[][2]={{3,2}};
    static const EGLint versions_31[][2]={{3,1}};
    static const EGLint versions_32_31[][2]={{3,2},{3,1}};

    /// 一个候选项：如何取得 display，以及该档要尝试的客户端版本
    struct Candidate{
        bool angleVulkan;            ///< 是否优先申请 ANGLE Vulkan 后端
        const EGLint (*versions)[2]; ///< 该档依次尝试的客户端版本列表
        int count;                   ///< 版本数量
    };
#if defined(_WIN32)
    const Candidate candidates[]={
        {true, versions_32,1},//第 1 档：显式申请 Vulkan 后端，只要 ES 3.2
        {false,versions_31,1},//第 2 档：默认后端 + ES 3.1（已验证可行）
    };
#elif defined(__ANDROID__)
    const Candidate candidates[]={
        {false,versions_32_31,2},//不指定引擎，直接尝试 3.2 → 3.1
    };
#elif defined(__OHOS__)
    const Candidate candidates[]={
        {false,versions_32_31,2},//OHOS：XComponent 提供窗口，直接尝试 3.2 → 3.1
    };
#else
    const Candidate candidates[]={
        {false,versions_31,1},
    };
#endif

    for(const Candidate& candidate:candidates){
        EGLDisplay new_display=open_display(nativeDisplay,candidate.angleVulkan);
        if(new_display==EGL_NO_DISPLAY)continue;
        if(eglBindAPI(EGL_OPENGL_ES_API)==EGL_FALSE){
            if(first_run==0)Log("eglBindAPI failed, eglGetError="+egl_error_hex(eglGetError()));
            eglTerminate(new_display);
            (void)eglGetError();
            continue;
        }
        if(init_on_display(new_display,nativeWindow,candidate.versions,candidate.count)){
            //仅在首次运行时输出 GL 信息：first_run 由 player.init() 从 player_data.json 读入，
            //两端共用此逻辑，避免每次启动都写日志
            if(first_run==0){
                const GLubyte* version=glGetString(GL_VERSION);
                const GLubyte* renderer=glGetString(GL_RENDERER);
                //glGetString 返回 const GLubyte*，需显式转换为字符串再拼接
                Log("OpenGL ES Version: "+(version?string(reinterpret_cast<const char*>(version)):string("null")));
                Log("Renderer: "+(renderer?string(reinterpret_cast<const char*>(renderer)):string("null")));
            }
            return true;
        }
        // 本档失败：surface 已由 init_on_display 销毁，这里只需丢弃 display（整体回退）
        eglTerminate(new_display);
        (void)eglGetError();
    }
    return false;
}

/// <summary>
/// 释放 EGL 资源。对回退路径上可能残留的 NO_* 状态安全跳过，结束后重置全局句柄。
/// </summary>
void EGL_destroy() {
    if(display!=EGL_NO_DISPLAY){
        if(context!=EGL_NO_CONTEXT){
            // 先解绑当前上下文，否则部分实现会拒绝销毁仍为 current 的对象
            eglMakeCurrent(display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);
            eglDestroyContext(display,context);
        }
        if(surface!=EGL_NO_SURFACE)eglDestroySurface(display,surface);
        eglTerminate(display);
    }
    display=EGL_NO_DISPLAY;
    surface=EGL_NO_SURFACE;
    context=EGL_NO_CONTEXT;
}
#endif // !__EMSCRIPTEN__ && !SMS_IOS

#ifdef _WIN32
#include <Windows.h>
#include "IME_inputer.h"
// 这是 Windows 消息处理的核心函数，所有窗口事件（鼠标、键盘、关闭等）都会发送到这里

void set_text_input(string text,Encoding encoding){
    IME.setText(convert_encoding<wstring>(text,encoding,UTF_16));
    *stage.input.content=convert_encoding(text,encoding,UTF_8);
    stage.input.cursor=IME.cursor;
}
void start_text_input(string*content){
    if(content){
        stage.input.content=content;
        set_text_input(*content,UTF_8);
    }
    else if(!stage.input.content)throw runtime_error("错误：在未绑定输入文本时尝试开始输入");
    stage.input.on=true;
    IME.startInput();
}
void clear_text_input(){
    IME.clear();
    if(stage.input.content)stage.input.content->clear();
    stage.input.cursor=0;
}
void end_text_input(bool clear){
    IME.endInput();
    if(clear)clear_text_input();
    stage.input.on=false;
    stage.input.content=nullptr;
}
LRESULT CALLBACK WndProc(HWND hwnd,UINT msg,WPARAM wParam,LPARAM lParam) {
    static POINT left_press_mpos,right_press_mpos,pt;
    static auto mouse_pos_set=[](POINT pt,bool last=0){
        POINT pos=pt;
        ScreenToClient(nativeWindow,&pos);
        ivec2& mpos=last?player.ms[0].last_pos:player.ms[0].this_pos;
        mpos={pos.x-window_width/2,window_height/2-pos.y};
    };
    IME.processMessage(msg,wParam,lParam);
    if(IME.isActive()) {
        string* content=stage.input.content;
		lock_guard<sms::shared_mutex> lock(stage.input.protect);
        *content=IME.getFinalText();stage.input.cursor=IME.cursor;
        switch(msg) {
        case WM_KEYDOWN:
            if(wParam==VK_RETURN) {// 提交输入：获取文本，退出输入模式
                if(stage.page==Page::world){
                    bool cmd=true;
                    try{ cmd=command_compliter(*content); }
                    catch(const exception& e){ stage.world.message.set(e.what(),"指令错误",{Config::confirm,Config::error}); }
                    if(!cmd)stage.world.message.set("目前不支持聊天，只支持部分指令，同MC，但省略target参数。可输入/help获取帮助","提示",{Config::confirm});
                }
                end_text_input(stage.page==Page::world);
                return 0;
            }
            else if(wParam==VK_ESCAPE) {// 取消输入：放弃文本，直接退出
                end_text_input(true);
                return 0;
            }
            else if(wParam==VK_LEFT) {
        	    if(IME.cursor>0)IME.cursor--;
       	        stage.input.cursor=IME.cursor;
       	        return 0;
        	}else if(wParam==VK_RIGHT) {
                if(IME.cursor<IME.getFinalWstr().size())IME.cursor++;
      	        stage.input.cursor=IME.cursor;
     	        return 0;
   	        }
            break;
        }
        // 其他消息（如鼠标点击）可以让它们继续传递，但通常要禁止移动控制
    }
    // 根据不同的消息类型进行处理
    switch(msg) {
        // 用户点击了窗口右上角的关闭按钮（X 按钮）
    case WM_CLOSE:
        // 向消息队列发送退出消息，这会导致 GetMessage/PeekMessage 返回 0
        PostQuitMessage(0);
        return 0;  // 返回 0 表示消息已处理

        // 窗口正在被销毁（在 WM_CLOSE 之后触发）
    case WM_DESTROY:
        return 0;  // 返回 0 表示消息已处理
    case WM_SIZE:
        window_width=LOWORD(lParam);
        window_height=HIWORD(lParam);
        aspect=float(window_width)/window_height;
        //窗口尺寸改变后立即重绘（Init() 之前收到的 WM_SIZE 由 Draw 内部的就绪标志跳过）
        if(g_draw_ready){
            Draw();
            eglSwapBuffers(display,surface);
        }
        return 0;
    case WM_ERASEBKGND:
        return TRUE;  // 不擦除背景，由 OpenGL 完全覆盖
    case WM_LBUTTONDOWN:{//鼠标左键按下
        GetCursorPos(&left_press_mpos);
        mouse_pos_set(left_press_mpos,1);
        int pad=10,height=30;
        if(stage.page==Page::search
            &&player.ms[0].last_pos.y>=window_height/2-pad*4-height)return 0;
        player.ms[0].pressing=1;
        slip_UI.press_handled=false;//新的一次按下：重置“已被逐帧处理”标记
        return 0;
    }
    case WM_LBUTTONUP://鼠标左键释放
        GetCursorPos(&pt);
        player.ms[0].pressing=0;
        mouse_pos_set(pt);
        if(left_press_mpos.x!=pt.x||left_press_mpos.y!=pt.y)return 0;
        // 按下与松开之间没有跑到任何一帧时（远程控制/触屏轻点很常见），逐帧交互看不到这次按下，
        // 这里按“按下→松开”补发给 Slip_UI，让它和 Click_UI 一样可靠地响应点击
        if(!slip_UI.press_handled)slip_UI.click(player.ms[0].this_pos);
        gp.first_click();
        return 0;
    case WM_RBUTTONDOWN://鼠标右键按下
        GetCursorPos(&pt); mouse_pos_set(pt,true);
        return 0;
    case WM_RBUTTONUP://鼠标右键释放
        GetCursorPos(&pt); mouse_pos_set(pt);
        if(player.ms[0].this_pos==player.ms[0].last_pos)
            gp.second_click();
        return 0;
    case WM_MOUSEWHEEL:{
        // lParam 是屏幕坐标，本方案按整页列表滚动、不做光标命中判断，故不使用；
        // 累加原始 delta 而非格数，是为了兼容触摸板/高精度滚轮的小于 120 的增量
        player.wheel+=GET_WHEEL_DELTA_WPARAM(wParam);
        return 0;//吞掉，避免 DefWindowProc 再做默认滚动处理
    }
    case WM_KEYDOWN:
        // 只在主页面、且未打开文本输入时驱动角色（与 KEYUP 对称，避免状态泄漏）
        if(stage.page!=Page::world||stage.input.on)return 0;
        // wParam 包含按下的虚拟键码
        switch(wParam) {
        case 'W':case 'w':player.w_pressing=true; break;
        case 'A':case 'a':player.a_pressing=true; break;
        case 'S':case 's':player.s_pressing=true; break;
        case 'D':case 'd':player.d_pressing=true; break;
        case VK_SPACE:
            if(!player.space_pressing)player_jump_press();
            player.space_pressing=1;
            break;
        case VK_SHIFT:
            player.shift_pressing=1;
            if(player.mode==gamemode::visitor && !(player.visitor_flight && !stage.settings.sneak_to_floor))sight_height=1.27;
            break;
        }
        return 0;

    case WM_KEYUP:
        // 与 KEYDOWN 使用同一个门槛：否则在搜索/设置页按下的键，其 KEYUP 会被吞掉，
        // 按键状态永久滞留（典型现象：在搜索页点一下 Shift，回到主页面后人物持续下坠）
        if(stage.page==Page::world&&stage.input.on)return 0;
        // wParam 包含释放的虚拟键码
        switch(wParam) {
        case 'W':case 'w':player.w_pressing=false; break;
        case 'A':case 'a':player.a_pressing=false; break;
        case 'S':case 's':player.s_pressing=false; break;
        case 'D':case 'd':player.d_pressing=false; break;
        case VK_OEM_2/*主键盘'/'*/:case VK_DIVIDE/*小键盘'/'*/:
        case 'T':case 't':{
            if(stage.page!=Page::world)return 0;//只在主页面打开聊天框
            if(wParam==VK_OEM_2||wParam==VK_DIVIDE)stage.world.chat_text.write("/");
			start_text_input(stage.world.chat_text.get());
            break;
        }
        case VK_SPACE:player.space_pressing=0; break;
        case VK_SHIFT:
            player.shift_pressing=0;
            if(player.mode==gamemode::visitor)sight_height=1.62;
            break;
        }
        return 0;
	case WM_KILLFOCUS://当窗口失焦时，自动释放所有按键状态，避免失焦后仍然持续移动
		player.w_pressing=false;
		player.a_pressing=false;
		player.s_pressing=false;
		player.d_pressing=false;
		player.space_pressing=0;
		player.shift_pressing=0;
		return 0;
    default:// 对于其他所有未处理的消息，交给 Windows 默认的消息处理函数
        return DefWindowProc(hwnd,msg,wParam,lParam);
    }
}
HWND CreateWin32Window(HINSTANCE hInstance,int width,int height) {
    WNDCLASSEX wc={};
    wc.cbSize=sizeof(WNDCLASSEX);//结构体大小
    wc.style=CS_HREDRAW|CS_VREDRAW;//窗口样式：水平/垂直尺寸改变时重绘
    wc.lpfnWndProc=WndProc;//指向消息处理函数的指针
    wc.hInstance=hInstance;//应用程序实例句柄
    wc.hCursor=LoadCursor(nullptr,IDC_ARROW);//鼠标光标样式（标准箭头）
    wc.hbrBackground=(HBRUSH)COLOR_WINDOW;//窗口背景刷子（系统默认窗口颜色）
    wc.lpszClassName=TEXT("SMS3Dmap");//窗口类名称（用于后续创建窗口时引用）

#include "resource.h"
    //设置窗口类图标
    wc.hIcon=LoadIcon(hInstance, MAKEINTRESOURCE(IDI_ICON1)); // 大图标：Alt+Tab、任务栏
    wc.hIconSm=LoadIcon(hInstance, MAKEINTRESOURCE(IDI_ICON1)); // 小图标：标题栏左上角

    //向Windows系统注册这个窗口类
    if(!RegisterClassEx(&wc)) {//注册失败（例如类名已被占用）
        return nullptr;
    }
    //我们想要的客户区大小是 width × height
    //但 CreateWindowEx 需要的是包含标题栏和边框的完整窗口大小
    RECT rect={0,0,width,height};
    AdjustWindowRect(&rect,WS_OVERLAPPEDWINDOW,FALSE);
    // AdjustWindowRect 会根据窗口样式计算出所需的完整窗口尺寸
    // WS_OVERLAPPEDWINDOW 表示标准窗口（有标题栏、边框、系统菜单）
    // 计算后的 rect.right 和 rect.bottom 就是完整窗口的宽高

    HWND hwnd=CreateWindowEx(
        0,// 扩展样式（0 表示无扩展）
        TEXT("SMS3Dmap"),// 窗口类名（必须与注册时的名称一致）
        TEXT("深中3D导航地图"),// 窗口标题（显示在标题栏）
        WS_OVERLAPPEDWINDOW,// 窗口样式：标准可重叠窗口
        CW_USEDEFAULT,// 窗口初始 X 坐标（让系统决定）
        CW_USEDEFAULT,// 窗口初始 Y 坐标（让系统决定）
        rect.right-rect.left,// 窗口宽度
        rect.bottom-rect.top,// 窗口高度
        nullptr,// 父窗口句柄（无父窗口）
        nullptr,// 菜单句柄（无菜单）
        hInstance,// 应用程序实例句柄
        nullptr// 额外的创建参数（无）
    );
    // 如果窗口创建失败，返回空指针
    if(!hwnd) {
        return nullptr;
    }
    ShowWindow(hwnd,SW_SHOW);// 显示窗口
    //UpdateWindow(hwnd);// 强制窗口立即重绘客户区
    return hwnd;
}
// ========== 销毁 Windows 窗口 ==========
// hwnd: 要销毁的窗口句柄
// hInstance: 应用程序实例句柄（用于注销窗口类）
void DestroyWin32Window(HWND hwnd,HINSTANCE hInstance) {
    // 销毁窗口
    // 这会触发 WM_DESTROY 消息，并释放所有相关资源
    DestroyWindow(hwnd);

    // 注销窗口类
    // 释放之前通过 RegisterClassEx 注册的窗口类资源
    UnregisterClass(TEXT("SMS3Dmap"),hInstance);
}
//#endif
void renderFrame(bool interact){
    Draw(interact);
    eglSwapBuffers(display,surface);
}
int main(){
    try{
        //eglSwapInterval(display,0);
        //SetConsoleOutputCP(CP_UTF8);
        //#ifdef _WIN32
        // 获取当前应用程序的实例句柄
        // GetModuleHandle(nullptr) 返回当前 .exe 文件的基地址
        HINSTANCE hInstance=GetModuleHandle(nullptr);
        // 调用我们定义的函数创建窗口
        HWND hwnd=CreateWin32Window(hInstance,window_width,window_height);
        if(!hwnd) {
            throw runtime_error("Failed to create Win32 window");
            return -1;
        }
#ifdef NDEBUG//Release模式下隐藏控制台
        ShowWindow(GetConsoleWindow(),SW_HIDE);
#else
        ShowWindow(GetConsoleWindow(),SW_SHOW);
#endif
        //ShowWindow(GetConsoleWindow(),SW_SHOW);
        // 将 Win32 窗口句柄转换为 EGL 可以理解的类型
        // EGLNativeWindowType 在 Windows 上实际就是 HWND
        nativeWindow=reinterpret_cast<EGLNativeWindowType>(hwnd);

        // Windows 上使用默认显示设备
        EGLNativeDisplayType nativeDisplay=EGL_DEFAULT_DISPLAY;
        //#endif


        //先加载玩家存档（player.init 内部读取 player_data.json 中的 first_run），
        //这样 EGL_init 内的首次运行日志判断才拿得到真实值
        player.init();
        // 上下文创建失败时必须停止后续 GL 调用，否则会在无当前上下文时触发访问冲突
        if(!EGL_init(nativeWindow,nativeDisplay))
            throw runtime_error("EGL 初始化失败：无法创建可用的 OpenGL ES 上下文");
        IME.init(nativeWindow);
        Init();
        //Windows 端同样把首次运行标记置 1（与 Android 端一致），
        //否则 EGL_init 内 first_run==0 的日志每次启动都会输出；
        //必须放在 EGL_init 之后，否则首次日志条件不成立；落盘由 Draw() 内每秒一次的 user_data.save() 完成
        if(first_run==0)first_run=1;
        player.vy=0;
        //#ifdef _WIN32
        MSG msg={};
        bool running=true;
        while(running) {
            while(PeekMessage(&msg,nullptr,0,0,PM_REMOVE)){//检查消息队列中是否有消息，如果有则处理
                if(msg.message==WM_QUIT) {//如果收到退出消息，设置标志以退出主循环
                    running=false;
                    break;
                }
                TranslateMessage(&msg);//将虚拟键消息转换为字符消息（例如 WM_KEYDOWN 转换为 WM_CHAR）
                DispatchMessage(&msg);//将消息传递给窗口过程函数 WndProc 进行处理
            }

            if(!running) break;
            renderFrame();
        }
        //#endif
        DestroyWin32Window(hwnd,hInstance);

        EGL_destroy();
    }
    catch(const exception& e) {
        Error("发生异常: "+string(e.what()));
#ifdef _DEBUG
        while(1){}
#endif
    }
}
#elif defined(SMS_IOS)

// iOS 由 GLKViewController 在主线程驱动；EAGLContext 与 drawable 由原生层持有。
namespace {
std::atomic<bool> g_ios_active{true};
std::atomic<bool> g_ios_ready{false};
std::atomic<int> g_ios_width{0};
std::atomic<int> g_ios_height{0};
std::string g_ios_error;
sms::mutex g_ios_touch_mutex;

struct IOSPendingTouch {
    int action=0;
    int changed=0;
    vector<SMS3DTouchPoint> points;
};
vector<IOSPendingTouch> g_ios_touches;
bool g_ios_short_press[64]={};

std::atomic<bool> g_ios_text_active{false};
std::atomic<uint32_t> g_ios_text_revision{0};
std::atomic<uint32_t> g_ios_keyboard_request{0};
sms::mutex g_ios_text_mutex;
std::string g_ios_text_mirror;

enum class IOSTextOpType { SetText,Submit,Cancel };
struct IOSTextOp {
    IOSTextOpType type;
    std::string text;
    int cursor=0;
};
sms::mutex g_ios_text_op_mutex;
vector<IOSTextOp> g_ios_text_ops;

ivec2 IOSToInternal(float x,float y) {
    return ivec2(int(x-window_width/2.0f),int(window_height/2.0f-y));
}

void IOSApplyTouch(const IOSPendingTouch& touch) {
    if(touch.points.empty())return;
    int changed=touch.changed;
    if(changed<0||changed>=int(touch.points.size()))changed=0;
    const auto& point=touch.points[changed];
    switch(touch.action) {
    case SMS3DTouchDown: {
        const ivec2 pos=IOSToInternal(point.x,point.y);
        if(unsigned(point.id)<64)g_ios_short_press[point.id]=true;
        player.ms[point.id]={true,chrono::steady_clock::now(),pos,pos};
        break;
    }
    case SMS3DTouchMove:
        for(const auto& p:touch.points) {
            auto it=player.ms.find(p.id);
            if(it!=player.ms.end())it->second.this_pos=IOSToInternal(p.x,p.y);
        }
        break;
    case SMS3DTouchUp: {
        auto it=player.ms.find(point.id);
        if(it==player.ms.end())return;
        const auto duration=chrono::duration<double>(chrono::steady_clock::now()-it->second.downTime).count();
        const auto start=it->second.last_pos;
        const auto end=IOSToInternal(point.x,point.y);
        const bool tap=abs(end.x-start.x)<=max(5,window_height/74)&&abs(end.y-start.y)<=max(5,window_height/74);
        it->second.pressing=false;
        if(stage.page==Page::world&&!stage.input.on&&!stage.world.message.wait()&&
           !stage.error.wait()&&slip_UI.in(start)){
            if(unsigned(point.id)<64 && g_ios_short_press[point.id] && tap)slip_UI.click(start);
        }else if(tap){
            if(duration<0.3)gp.first_click(start);
            else gp.second_click();
        }
        if(unsigned(point.id)<64)g_ios_short_press[point.id]=false;
        break;
    }
    case SMS3DTouchCancel:
        player.ms.clear();
        player.ms[0]={};
        player.ms[1]={};
        player.lateral=player.advance=0;
        break;
    default:break;
    }
}

void IOSApplyTouches() {
    vector<IOSPendingTouch> batch;
    {
        lock_guard<sms::mutex> lock(g_ios_touch_mutex);
        batch.swap(g_ios_touches);
    }
    for(const auto& touch:batch)IOSApplyTouch(touch);
    for(auto& shortPress:g_ios_short_press)shortPress=false;
}

size_t IOSUtf8CodepointCount(const string& text) {
    try { return convert_encoding<u32string>(text,UTF_8,UTF_32).size(); }
    catch(...) { return text.size(); }
}

void IOSRefreshTextMirror() {
    lock_guard<sms::mutex> lock(g_ios_text_mutex);
    g_ios_text_mirror=stage.input.read();
}

void IOSApplyText() {
    vector<IOSTextOp> ops;
    {
        lock_guard<sms::mutex> lock(g_ios_text_op_mutex);
        ops.swap(g_ios_text_ops);
    }
    for(const auto& op:ops) {
        if(!stage.input.on.load())continue;
        switch(op.type) {
        case IOSTextOpType::SetText:
            if(stage.input.content==nullptr)break;
            stage.input.write(op.text);
            stage.input.cursor=IOSUtf8CodepointCount(op.text.substr(0,clamp<int>(op.cursor,0,op.text.size())));
            break;
        case IOSTextOpType::Submit: {
            string text=stage.input.read();
            while(!text.empty()&&(text.back()=='\n'||text.back()=='\r'))text.pop_back();
            if(stage.page==Page::world) {
                try { command_compliter(text); }
                catch(const exception& e) {
                    stage.world.message.set(e.what(),"指令错误",{Config::confirm,Config::error});
                }
            }
            end_text_input(stage.page==Page::world);
            break;
        }
        case IOSTextOpType::Cancel:
            end_text_input(true);
            break;
        }
        if(stage.input.on.load())IOSRefreshTextMirror();
    }
}
} // namespace

void set_text_input(string text,Encoding encoding) {
    if(stage.input.content==nullptr)return;
    text=convert_encoding(text,encoding,UTF_8);
    stage.input.write(text);
    stage.input.cursor=IOSUtf8CodepointCount(text);
    IOSRefreshTextMirror();
    g_ios_text_revision.fetch_add(1);
}

void start_text_input(string* content) {
    iosControls.reset();
    if(stage.page==Page::search)stage.search.roll_vy=0;
    const bool was_active=stage.input.on.load();
    const bool rebind=content!=nullptr;
    if(rebind) {
        stage.input.content=content;
        set_text_input(*content,UTF_8);
    }
    else if(stage.input.content==nullptr)throw runtime_error("错误：在未绑定输入文本时尝试开始输入");
    stage.input.on=true;
    g_ios_text_active.store(true);
    if(!was_active||rebind) {
        IOSRefreshTextMirror();
        g_ios_text_revision.fetch_add(1);
    }
    g_ios_keyboard_request.fetch_add(1);
}

void clear_text_input() {
    stage.input.write("");
    stage.input.cursor=0;
    IOSRefreshTextMirror();
    g_ios_text_revision.fetch_add(1);
}

void end_text_input(bool clear) {
    if(clear)clear_text_input();
    stage.input.on=false;
    stage.input.content=nullptr;
    stage.input.cursor=0;
    g_ios_text_active.store(false);
    IOSRefreshTextMirror();
    g_ios_text_revision.fetch_add(1);
}

void renderFrame(bool interact) {
    const int width=g_ios_width.load();
    const int height=g_ios_height.load();
    if(width<=0||height<=0)return;
    window_width=width;
    window_height=height;
    aspect=float(width)/height;
    Draw(interact);
}

extern "C" {

void SMS3DSetPaths(const char* resourcePath,const char* documentsPath) {
    g_bundle_path=resourcePath?resourcePath:"";
    g_path=documentsPath?documentsPath:"";
    g_epath=documentsPath?documentsPath:"";
    std::error_code ec;
    fs::create_directories(g_path,ec);
}

bool SMS3DStart(int width,int height) {
    if(g_ios_ready.load()) {
        SMS3DResize(width,height);
        return true;
    }
    g_ios_error.clear();
    g_ios_width.store(width);
    g_ios_height.store(height);
    try {
        player.init();
        window_width=width;
        window_height=height;
        aspect=float(width)/height;
        glViewport(0,0,width,height);
        // Apple 的 OpenGL ES 实现最高为 3.0，强制走 TriVBO 回退路径。
        GLES_minor_version=0;
        player.vy=0;
        if(!fs::exists(ePath("player_data.json")))player.position=world_spawn;
        Init();
        struct utsname hardware{};
        frameBudget.configure(uname(&hardware)==0 && string(hardware.machine)=="iPhone13,4",
                              stage.settings.smooth_edges);
        g_ios_active.store(true);
        g_ios_ready.store(true);
        const GLubyte* version=glGetString(GL_VERSION);
        LOGI("SMS3Dmap iOS initialized: %s",version?reinterpret_cast<const char*>(version):"unknown");
        return true;
    }
    catch(const exception& e) {
        g_ios_error=e.what();
        LOGE("SMS3Dmap iOS initialization failed: %s",g_ios_error.c_str());
    }
    catch(...) {
        g_ios_error="未知初始化错误";
        LOGE("SMS3Dmap iOS initialization failed with an unknown error");
    }
    g_ios_ready.store(false);
    return false;
}

void SMS3DStop(void) {
    SMS3DSetActive(false);
    g_ios_ready.store(false);
}

void SMS3DSetActive(bool active) {
    g_ios_active.store(active);
    frameBudget.resetWindow();
    if(!active) {
        iosControls.reset();
        {
            lock_guard<sms::mutex> lock(g_ios_touch_mutex);
            g_ios_touches.clear();
        }
        IOSPendingTouch cancel;
        cancel.action=SMS3DTouchCancel;
        cancel.points.push_back({0,0,0});
        IOSApplyTouch(cancel);
        if(g_ios_ready.load()) {
            user_data.save();
            chunks.save();
        }
    }
}

void SMS3DResize(int width,int height) {
    g_ios_width.store(width);
    g_ios_height.store(height);
}

static bool IOSCanPlay(){
    return g_ios_active.load()&&g_ios_ready.load()&&stage.page==Page::world&&
        !stage.input.on&&!stage.error.wait()&&!stage.world.message.wait();
}
bool SMS3DPhysicalKey(int usage,bool down){
    return iosControls.key(usage,down,IOSCanPlay());
}
void SMS3DReleaseKeys(void){iosControls.reset();}
// Time completed GLKit draw callbacks on the phone. Do not log typed text or player position.
static void IOSMeasureFrame(){
    using Clock=chrono::steady_clock;
    static auto last=Clock::now();
    static double elapsed=0,slowest=0;
    static int frames=0,late=0,samples=0;
    if(samples>=20)return;
    const auto now=Clock::now();
    double seconds=chrono::duration<double>(now-last).count();
    last=now;
    if(stage.page!=Page::world || seconds>1.0 || seconds<=0){
        elapsed=slowest=0;frames=late=0;
        return;
    }
    ++frames;
    if(seconds>.025)++late;
    elapsed+=seconds;
    slowest=max(slowest,seconds);
    if(elapsed>=3.){
        char info[176];
        snprintf(info,sizeof(info),"B10 frames sample=%d fps=%.2f over25ms=%d/%d maxMs=%.1f level=%d enhanced=%d tuned=1",
                 ++samples,frames/elapsed,late,frames,1000.*slowest,frameBudget.level,int(stage.settings.enhanced));
        Log(info);
        elapsed=slowest=0;frames=late=0;
    }
}
// Opt-in USB developer test. Never submit text, touch the map or change any setting.
// Ordinary launches do not set this environment variable. Real input aborts the test.
static void IOSVerifyInput(){
    static int frame=getenv("SMS_VERIFY_B10_INPUT")?0:-1;
    if(frame<0)return;
    if(!g_ios_active.load()||stage.error.wait()||stage.world.message.wait()||
       stage.world.navigating||iosControls.held||stage.page==Page::settings||
       (frame<120 && !IOSCanPlay())){frame=-1;return;}
    for(const auto& item:player.ms)if(item.second.pressing){frame=-1;return;}
    static float start=0,peak=0;
    static bool canJump=false;
    if(++frame==45){
        canJump=player.mode==gamemode::visitor&&!player.free_camera&&!player.visitor_flight&&player_standing_on_ground();
        if(canJump){
            start=peak=player.y;
            SMS3DPhysicalKey(0x2c,true);SMS3DPhysicalKey(0x2c,false);
        }
    }
    if(frame>45 && frame<=120 && canJump)peak=max(peak,player.y);
    if(frame==120){
        char status[120];
        snprintf(status,sizeof(status),"B10 input jump=%d rise=%.3f landed=%d",int(canJump),
                 peak-start,int(canJump&&fabs(player.y-start)<.02f));
        Log(status);
        // Hit only the existing search widget, even in creative mode.
        click_UI.interact({window_width*3/8,window_height/2-2*click_UI.pad-click_UI.height/2});
    }else if(frame>120){
        if(stage.page!=Page::search||!stage.input.on||!stage.input.read().empty()){
            Log("B10 input interrupted");frame=-1;return;
        }
        if(frame==245){
            bool blocked=!SMS3DPhysicalKey(0x2c,true);
            SMS3DPhysicalKey(0x2c,false);
            char status[110];
            snprintf(status,sizeof(status),"B10 input search=1 keyboardHeight=%d blocked=%d",
                     int(stage.keyboardHeight.load()),int(blocked));
            Log(status);
            end_text_input(false);
            stage.page=Page::world;
            frame=-1;
        }
    }
}
void SMS3DRender(void) {
    if(!g_ios_ready.load()||!g_ios_active.load())return;
    IOSApplyText();
    IOSApplyTouches();
    if(!IOSCanPlay())iosControls.reset();
    renderFrame(true);
    IOSMeasureFrame();
    IOSVerifyInput();
}

bool SMS3DIsReady(void) {
    return g_ios_ready.load();
}

void SMS3DFrameTick(double seconds,int thermalFloor){
    if(g_ios_active.load() && stage.page==Page::world && stage.settings.enhanced)
        frameBudget.tick(seconds,clamp(thermalFloor,0,3),stage.settings.smooth_edges);
}
bool SMS3DSmoothEdges(void) {
    return g_ios_ready.load() && stage.settings.enhanced && stage.settings.smooth_edges && frameBudget.level==0;
}

void SMS3DDisableSmoothEdges(void) {
    stage.settings.smooth_edges=false;
}

const char* SMS3DLastError(void) {
    return g_ios_error.c_str();
}

void SMS3DTouch(int action,int changedIndex,const SMS3DTouchPoint* points,int count) {
    if(points==nullptr||count<=0||!g_ios_ready.load())return;
    IOSPendingTouch touch;
    touch.action=action;
    touch.changed=changedIndex;
    touch.points.assign(points,points+count);
    lock_guard<sms::mutex> lock(g_ios_touch_mutex);
    if(g_ios_touches.size()>64)g_ios_touches.erase(g_ios_touches.begin());
    g_ios_touches.push_back(std::move(touch));
}

bool SMS3DTextInputActive(void) {
    return g_ios_text_active.load();
}

uint32_t SMS3DTextInputRevision(void) {
    return g_ios_text_revision.load();
}

uint32_t SMS3DTextInputKeyboardRequest(void) {
    return g_ios_keyboard_request.load();
}

const char* SMS3DTextInputText(void) {
    static thread_local string text;
    {
        lock_guard<sms::mutex> lock(g_ios_text_mutex);
        text=g_ios_text_mirror;
    }
    return text.c_str();
}

void SMS3DTextInputUpdate(const char* utf8Text,int cursorByteOffset) {
    if(!g_ios_text_active.load())return;
    IOSTextOp op{IOSTextOpType::SetText,utf8Text?utf8Text:"",cursorByteOffset};
    lock_guard<sms::mutex> lock(g_ios_text_op_mutex);
    if(g_ios_text_ops.size()>32)g_ios_text_ops.erase(g_ios_text_ops.begin());
    g_ios_text_ops.push_back(std::move(op));
}

void SMS3DTextInputSubmit(void) {
    if(!g_ios_text_active.load())return;
    lock_guard<sms::mutex> lock(g_ios_text_op_mutex);
    g_ios_text_ops.push_back({IOSTextOpType::Submit,{},{}});
}

void SMS3DTextInputCancel(void) {
    if(!g_ios_text_active.load())return;
    lock_guard<sms::mutex> lock(g_ios_text_op_mutex);
    g_ios_text_ops.push_back({IOSTextOpType::Cancel,{},{}});
}

void SMS3DSetKeyboardHeight(int height) {
    stage.keyboardHeight.store(height);
}

} // extern "C"

#elif defined(__OHOS__)

// ===================== HarmonyOS 入口 =====================
// XComponent 的 surface 生命周期由 cpp/ohos/xcomponent_bridge.cpp 驱动：
//   Start() -> 本文件渲染线程（EGL_init + player.init + Init + 主循环）
//   OnTouch() -> 触摸队列 -> 每帧在渲染线程上消费（避免与渲染并发访问 player.ms）
//   Stop() -> 退出主循环并销毁 EGL
namespace {

std::atomic<bool> g_ohos_stop{false};
std::atomic<bool> g_ohos_active{true};
std::atomic<bool> g_ohos_ready{false};
std::atomic<int> g_ohos_width{0};
std::atomic<int> g_ohos_height{0};
std::thread g_ohos_thread;
sms::mutex g_ohos_touch_mutex;

struct PendingTouch {
    int32_t action=0;
    int32_t changed=0;
    vector<sms3d::legacy::TouchPoint> points;
};
vector<PendingTouch> g_ohos_touches;

// ---- 文字输入状态 ----
// ArkTS 侧的隐身 TextInput 与 native 之间通过「轮询状态 + 队列回写」协作：
// 所有对 stage.input 的修改都回到渲染线程执行，避免与绘制并发读写。
std::atomic<bool> g_text_active{false};
// native 侧主动改动输入文本（开始/清空/结束）时递增，ArkTS 据此重置隐身输入框，
// 避免输入框里残留上一次输入的内容再次被回传。
std::atomic<uint32_t> g_text_revision{0};
// 用户点击输入框要求重新拉起软键盘时递增（软键盘被手动收起后仍可再次点开）。
std::atomic<uint32_t> g_keyboard_request{0};
sms::mutex g_text_mutex;
std::string g_text_mirror;
std::atomic<int32_t> g_text_cursor{0};

enum class TextOpType {
    SetText,
    Submit,
    Cancel,
};
struct PendingTextOp {
    TextOpType type;
    std::string text;
};
sms::mutex g_text_op_mutex;
vector<PendingTextOp> g_text_ops;

bool g_initialized=false;
bool g_animating=false;

ivec2 ToInternal(float screenX,float screenY) {
    return ivec2((int)(screenX-window_width/2.0f),
        (int)(window_height/2.0f-screenY));
}

void ApplyTouch(const PendingTouch& touch) {
    if(touch.points.empty())return;
    int changed=touch.changed;
    if(changed<0||changed>=int(touch.points.size()))changed=0;
    const auto& point=touch.points[changed];
    switch(touch.action) {
    case sms3d::legacy::kTouchDown: {
        const ivec2 pos=ToInternal(point.x,point.y);
        player.ms[point.id]={true,chrono::steady_clock::now(),pos,pos};
        break;
    }
    case sms3d::legacy::kTouchMove:
        for(const auto& p:touch.points) {
            auto it=player.ms.find(p.id);
            if(it!=player.ms.end())it->second.this_pos=ToInternal(p.x,p.y);
        }
        break;
    case sms3d::legacy::kTouchUp: {
        auto it=player.ms.find(point.id);
        if(it==player.ms.end())return;
        const auto end=chrono::steady_clock::now();
        const auto duration=chrono::duration<double>(end-it->second.downTime).count();
        // 与 Android 端一致：短按触发 left click，长按触发 right click
        if(it->second.this_pos==it->second.last_pos) {
            if(duration<0.3)gp.first_click(it->second.this_pos);
            else gp.second_click();
        }
        it->second.pressing=false;
        break;
    }
    case sms3d::legacy::kTouchCancel:
        player.ms.clear();
        player.ms[0]={};
        player.ms[1]={};
        break;
    default:
        break;
    }
}

void ApplyPendingTouches() {
    vector<PendingTouch> batch;
    {
        lock_guard<sms::mutex> lock(g_ohos_touch_mutex);
        batch.swap(g_ohos_touches);
    }
    for(const auto& touch:batch)ApplyTouch(touch);
}

size_t Utf8ToCodepointCount(const string& text) {
    try {
        return convert_encoding<u32string>(text,UTF_8,UTF_32).size();
    }
    catch(...) {
        return text.size();
    }
}

void RefreshTextMirror() {
    lock_guard<sms::mutex> lock(g_text_mutex);
    g_text_mirror=stage.input.read();
    g_text_cursor.store(static_cast<int32_t>(stage.input.cursor.load()));
}

void ApplyPendingText() {
    vector<PendingTextOp> ops;
    {
        lock_guard<sms::mutex> lock(g_text_op_mutex);
        ops.swap(g_text_ops);
    }
    for(const auto& op:ops) {
        if(!stage.input.on.load())continue;
        switch(op.type) {
        case TextOpType::SetText:
            if(stage.input.content==nullptr)break;
            stage.input.write(op.text);
            stage.input.cursor=Utf8ToCodepointCount(op.text);
            break;
        case TextOpType::Submit: {
            string text=stage.input.read();
            // 去掉输入法可能附带的换行，保持与 Android onTextInputCallback 的提交语义一致
            while(!text.empty()&&(text.back()=='\n'||text.back()=='\r'))text.pop_back();
            if(stage.page==Page::world) {
                try{ command_compliter(text); }
                catch(const exception& e) {
                    stage.world.message.set(e.what(),"指令错误",{Config::confirm,Config::error});
                }
            }
            end_text_input(stage.page==Page::world);
            break;
        }
        case TextOpType::Cancel:
            end_text_input(true);
            break;
        }
        if(stage.input.on.load())RefreshTextMirror();
    }
}

void RenderLoop(void* window,int width,int height) {
    g_ohos_width.store(width);
    g_ohos_height.store(height);
    try {
        Log("HarmonyOS: 渲染线程启动");
        // 先读存档（player.init 内部会读取 first_run），再初始化 EGL
        player.init();

        if(!EGL_init(reinterpret_cast<EGLNativeWindowType>(window),EGL_DEFAULT_DISPLAY)) {
            Error("HarmonyOS: EGL 初始化失败");
            EGL_destroy();
            return;
        }
        g_initialized=true;

        window_width=width;
        window_height=height;
        aspect=float(window_width)/window_height;
        glViewport(0,0,window_width,window_height);

        player.vy=0;
        if(!fs::exists(ePath("player_data.json")))
            player.position=world_spawn;

        Init();
        g_animating=true;
        g_ohos_ready.store(true);
        Log("HarmonyOS: 初始化完成，进入主循环");

        while(!g_ohos_stop.load()) {
            ApplyPendingText();
            ApplyPendingTouches();
            if(!g_ohos_active.load()) {
                this_thread::sleep_for(chrono::milliseconds(30));
                continue;
            }
            renderFrame(true);
            // 请求 vsync 的 swap 可能已经限速；保留少量休眠避免空转占满 CPU
            this_thread::sleep_for(chrono::milliseconds(8));
        }
    }
    catch(const exception& e) {
        Error("HarmonyOS 渲染线程异常: "+string(e.what()));
    }
    catch(...) {
        Error("HarmonyOS 渲染线程发生未知异常");
    }

    if(g_initialized) {
        EGL_destroy();
        g_initialized=false;
    }
    g_animating=false;
    g_ohos_ready.store(false);
    Log("HarmonyOS: 渲染线程结束");
}

} // namespace

// ---- 文本输入：native 负责绘制，ArkTS 隐身 TextInput 负责系统输入法 ----
void set_text_input(string text,Encoding encoding) {
    if(stage.input.content==nullptr)return;
    text=convert_encoding(text,encoding,UTF_8);
    stage.input.write(text);
    stage.input.cursor=Utf8ToCodepointCount(text);
    RefreshTextMirror();
    g_text_revision.fetch_add(1);
}
void start_text_input(string*content) {
    const bool wasActive=stage.input.on.load();
    const bool rebind=content!=nullptr;
    if(rebind) {
        stage.input.content=content;
        set_text_input(*content,UTF_8);
    }
    else if(stage.input.content==nullptr)throw runtime_error("错误：在未绑定输入文本时尝试开始输入");
    stage.input.on=true;
    g_text_active.store(true);
    // 输入过程中重复点击输入框（content==nullptr）只重开键盘，不重设文本，
    // 否则可能把刚键入、尚未同步到 mirror 的内容回退掉。
    if(!wasActive||rebind) {
        RefreshTextMirror();
        g_text_revision.fetch_add(1);
    }
    // 无论首次进入还是键盘被收起后再次点击输入框，都请求 ArkTS 重新聚焦并拉起输入法
    g_keyboard_request.fetch_add(1);
    SMS3D_LOGI("text input started");
}
void clear_text_input() {
    stage.input.write("");
    stage.input.cursor=0;
    RefreshTextMirror();
    // 通知 ArkTS 清空系统输入框/输入法组合区，否则下次输入会把旧文本带回来
    g_text_revision.fetch_add(1);
}
void end_text_input(bool clear) {
    if(clear)clear_text_input();
    stage.input.on=false;
    stage.input.content=nullptr;
    stage.input.cursor=0;
    g_text_active.store(false);
    RefreshTextMirror();
    // 无论是否 clear，结束输入时都让 ArkTS 复位输入框
    g_text_revision.fetch_add(1);
    SMS3D_LOGI("text input ended");
}

// ---- 渲染一帧 ----
void renderFrame(bool interact) {
    const int width=g_ohos_width.load();
    const int height=g_ohos_height.load();
    if(width<=0||height<=0)return;
    window_width=width;
    window_height=height;
    aspect=float(width)/height;
    Draw(interact);
    eglSwapBuffers(display,surface);
}

namespace sms3d::legacy {

void SetPaths(const char* filesDir,const char* cacheDir) {
    g_path=filesDir?filesDir:"";
    // 存档 / 点位 / 日志均放在 filesDir，保证应用重启后仍然存在
    g_epath=filesDir?filesDir:"";
    (void)cacheDir;
    SMS3D_LOGI("legacy paths: files=%{public}s",g_path.c_str());
}

void Start(void* window,int width,int height) {
    Stop();
    g_ohos_stop.store(false);
    g_ohos_active.store(true);
    g_ohos_ready.store(false);
    g_ohos_width.store(width);
    g_ohos_height.store(height);
    g_ohos_thread=std::thread(RenderLoop,window,width,height);
}

void Stop() {
    g_ohos_stop.store(true);
    if(g_ohos_thread.joinable())g_ohos_thread.join();
}

void SetActive(bool active) {
    g_ohos_active.store(active);
}

void SetSize(int width,int height) {
    g_ohos_width.store(width);
    g_ohos_height.store(height);
}

void OnTouch(int32_t action,int32_t changedIndex,const TouchPoint* points,int32_t count) {
    if(points==nullptr||count<=0)return;
    // 初始化完成之前的触摸没有意义（此时 UI 尚未建立），直接丢弃，避免主循环启动后误触。
    if(!g_ohos_ready.load())return;
    PendingTouch touch;
    touch.action=action;
    touch.changed=changedIndex;
    touch.points.assign(points,points+count);
    lock_guard<sms::mutex> lock(g_ohos_touch_mutex);
    // 渲染线程初始化期间可能积压事件，限制队列长度防止无限增长
    if(g_ohos_touches.size()>64)g_ohos_touches.erase(g_ohos_touches.begin());
    g_ohos_touches.push_back(std::move(touch));
}

bool IsRunning() {
    return g_ohos_thread.joinable()&&!g_ohos_stop.load();
}

void SetKeyboardHeight(int32_t height) {
    stage.keyboardHeight.store(height);
}

int32_t KeyboardHeight() {
    return stage.keyboardHeight.load();
}

bool TextInputActive() {
    return g_text_active.load();
}

uint32_t TextInputRevision() {
    return g_text_revision.load();
}

uint32_t TextInputKeyboardRequest() {
    return g_keyboard_request.load();
}

std::string TextInputGetText() {
    lock_guard<sms::mutex> lock(g_text_mutex);
    return g_text_mirror;
}

int32_t TextInputGetCursor() {
    return g_text_cursor.load();
}

void TextInputUpdate(const char* utf8Text) {
    if(!g_text_active.load())return;
    PendingTextOp op{TextOpType::SetText,utf8Text?utf8Text:""};
    lock_guard<sms::mutex> lock(g_text_op_mutex);
    if(g_text_ops.size()>32)g_text_ops.erase(g_text_ops.begin());
    g_text_ops.push_back(std::move(op));
}

void TextInputSubmit() {
    if(!g_text_active.load())return;
    PendingTextOp op{TextOpType::Submit,{}};
    lock_guard<sms::mutex> lock(g_text_op_mutex);
    g_text_ops.push_back(std::move(op));
}

void TextInputCancel() {
    if(!g_text_active.load())return;
    PendingTextOp op{TextOpType::Cancel,{}};
    lock_guard<sms::mutex> lock(g_text_op_mutex);
    g_text_ops.push_back(std::move(op));
}

} // namespace sms3d::legacy

#elif defined(__ANDROID__)

AAssetManager* g_assetManager=nullptr;
bool g_initialized=false;
bool g_animating=false;

void set_text_input(string text,Encoding encoding){
    GameTextInputState state;
    memset(&state,0,sizeof(state));
    text=convert_encoding(text,encoding,UTF_8);
    state.text_UTF8=text.c_str();
    state.text_length=state.selection.start=state.selection.end=text.length();
    GameActivity_setTextInputState(g_app->activity,&state);
	*stage.input.content=text;
    stage.input.cursor=convert_encoding<u32string>(text,UTF_8,UTF_32).size();
}
void start_text_input(string*content){
    if(content){
        stage.input.content=content;
        set_text_input(*content,UTF_8);
    }
    else if(!stage.input.content)throw runtime_error("错误：在未绑定输入文本时尝试开始输入");
    stage.input.on=true;
    GameActivity_showSoftInput(g_app->activity,0);//显示软键盘
    GameActivity_restartInput(g_app->activity);//强制重启，否则在第二次输入时中文会不可用
}
void clear_text_input(){
    if(g_app==nullptr)return;
    g_app->textInputState=0;//重置事件标志，防止重复处理
    //创建一个空的 GameTextInputState
    GameTextInputState emptyState;
    memset(&emptyState,0,sizeof(emptyState));
    //调用API将内部状态设置为空
    GameActivity_setTextInputState(g_app->activity,&emptyState);
    if(stage.input.content)stage.input.content->clear();
    stage.input.cursor=0;
}
void end_text_input(bool clear){
    GameActivity_hideSoftInput(g_app->activity,0);//隐藏软键盘
    if(clear)clear_text_input();
    stage.input.on=false;
    stage.input.content=nullptr;
}

// 将屏幕坐标（左上角原点，Y向下）转换为内部坐标系（中心原点，Y向上）
static ivec2 screenToInternal(float screenX,float screenY) {
    return ivec2((int)(screenX-window_width/2.0f),
        (int)(window_height/2.0f-screenY));
}

// ---------- 输入事件处理函数 ----------
static void handleGameMotion(android_app* app,GameActivityMotionEvent* motion) {
    auto get_pos=[&motion](int index){
        GameActivityPointerAxes* pointer=&motion->pointers[index];
        int id=pointer->id;
        float x=GameActivityPointerAxes_getX(pointer);
        float y=GameActivityPointerAxes_getY(pointer);
        return pair{id,screenToInternal(x,y)};
    };
    int action=motion->action;//获取动作类型与指针索引
    int actionMasked=action&AMOTION_EVENT_ACTION_MASK;//提取动作类型
    int pointerIndex=(action&AMOTION_EVENT_ACTION_POINTER_INDEX_MASK)>>AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT;//提取指针索引
    switch(actionMasked) {
    case AMOTION_EVENT_ACTION_DOWN://首次触摸按下
    case AMOTION_EVENT_ACTION_POINTER_DOWN: {
        auto [id,pos]=get_pos(pointerIndex);
        player.ms[id]={true,chrono::steady_clock::now(),pos,pos};
        return;
    }
    case AMOTION_EVENT_ACTION_MOVE: {//手指滑动
        for(int i=0; i<motion->pointerCount; ++i) {
            auto [id,pos]=get_pos(i);
            if(player.ms.contains(id))player.ms[id].this_pos=pos;
        }
        return;
    }
    case AMOTION_EVENT_ACTION_UP:
    case AMOTION_EVENT_ACTION_POINTER_UP:{//手指抬起
        GameActivityPointerAxes* pointer=&motion->pointers[pointerIndex];
        int id=pointer->id;
        if(!player.ms.contains(id))return;
        // ----- 交互逻辑（与 Windows 端保持一致）-----
        auto end=chrono::steady_clock::now();
        auto duration=(chrono::duration<double>(end-player.ms[id].downTime)).count();
        if(player.ms[id].this_pos==player.ms[id].last_pos){
            if(duration<0.3)gp.first_click(player.ms[id].this_pos);//短按
            else gp.second_click();//长按
        }
        player.ms[id].pressing=false;
        return;
    }
    case AMOTION_EVENT_ACTION_CANCEL:
        player.ms.clear();  // 取消所有触摸
        player.ms[0]={}; player.ms[1]={};
        return;
    }
    return;
}
// 处理物理键盘按键：键位映射与 Windows 端 WndProc 的 WM_KEYDOWN/WM_KEYUP（SMS3Dmap.cpp:405-443）保持一致
static void handleGameKey(android_app* app,GameActivityKeyEvent* key) {
    // 只有按下/抬起有意义；AKEY_EVENT_ACTION_MULTIPLE 是长按重复，忽略
    if(key->action!=AKEY_EVENT_ACTION_DOWN&&key->action!=AKEY_EVENT_ACTION_UP)return;
    const bool down=key->action==AKEY_EVENT_ACTION_DOWN;

    // 关闭文本输入的逻辑不受输入模式影响，必须最先前处理（原逻辑保留）
    if(down){
        switch(key->keyCode){
        case AKEYCODE_BACK:
        case AKEYCODE_ENTER:
            end_text_input(false);
            return;
        }
    }

    // 文本输入激活时按键应交给输入法处理，不驱动角色移动（对应 Windows 端 stage.input.on 的提前返回）
    if(stage.page==Page::world&&stage.input.on)return;

    if(down){
        switch(key->keyCode){
        case AKEYCODE_W: player.w_pressing=true; break;
        case AKEYCODE_A: player.a_pressing=true; break;
        case AKEYCODE_S: player.s_pressing=true; break;
        case AKEYCODE_D: player.d_pressing=true; break;
        case AKEYCODE_SPACE:
            if(!player.space_pressing)player_jump_press();
            player.space_pressing=true;
            break;
        case AKEYCODE_SHIFT_LEFT:
        case AKEYCODE_SHIFT_RIGHT:
            player.shift_pressing=true;
            if(player.mode==gamemode::visitor && !(player.visitor_flight && !stage.settings.sneak_to_floor))sight_height=1.27;
            break;
        case AKEYCODE_T:
        case AKEYCODE_SLASH:
            // Windows 端在 KEYUP 里开聊天；Android 必须在 DOWN 打开，否则随后的 UP 会被输入法吞掉
            if(stage.page==Page::world){
                if(key->keyCode==AKEYCODE_SLASH)stage.world.chat_text.write("/");
                start_text_input(stage.world.chat_text.get());
            }
            break;
        }
    }else{
        switch(key->keyCode){
        case AKEYCODE_W: player.w_pressing=false; break;
        case AKEYCODE_A: player.a_pressing=false; break;
        case AKEYCODE_S: player.s_pressing=false; break;
        case AKEYCODE_D: player.d_pressing=false; break;
        case AKEYCODE_SPACE: player.space_pressing=false; break;
        case AKEYCODE_SHIFT_LEFT:
        case AKEYCODE_SHIFT_RIGHT:
            player.shift_pressing=false;
            if(player.mode==gamemode::visitor)sight_height=1.62;
            break;
        }
    }
}

// ---------- 生命周期回调 ----------
static void onAppCmd(struct android_app* app,int32_t cmd) {
    try{
        switch(cmd) {
        case APP_CMD_INIT_WINDOW:
            if(app->window!=nullptr) {
                //先加载玩家存档（player.init 内部读取 player_data.json 中的 first_run），
                //这样 EGL_init 内的首次运行日志判断才拿得到真实值
                player.init();
                // 初始化失败时不能置 g_initialized 或调用 GL，否则渲染阶段会访问空上下文
                if(!EGL_init(app->window,EGL_DEFAULT_DISPLAY)){
                    EGL_destroy();
                    break;
                }
                g_initialized=true;

                window_width=ANativeWindow_getWidth(app->window);
                window_height=ANativeWindow_getHeight(app->window);
                aspect=(float)window_width/window_height;
                glViewport(0,0,window_width,window_height);

                player.vy=0;
                // player.init() 内部已调用 user_data.load() 从 player_data.json 恢复上次位置；
                // 这里不能再无条件覆盖，否则灭屏、切后台导致 Surface 重建（TERM_WINDOW -> INIT_WINDOW）时
                // 会把玩家坐标重置回出生点。仅在没有任何存档时回落到世界出生点。
                if(!fs::exists(ePath("player_data.json")))
                    player.position=world_spawn;
                Init();
                        g_animating=true;
            }
            break;

        case APP_CMD_TERM_WINDOW:
            EGL_destroy();
            g_initialized=false;
            g_animating=false;
            break;

        case APP_CMD_GAINED_FOCUS:
            g_animating=true;
            break;

        case APP_CMD_LOST_FOCUS:
            g_animating=false;
            // 失焦时释放所有按键状态，避免恢复后角色自行移动（对应 Windows 端 WM_KILLFOCUS）
            player.w_pressing=player.a_pressing=player.s_pressing=player.d_pressing=false;
            player.space_pressing=false;
            player.shift_pressing=false;
            break;

        case APP_CMD_CONFIG_CHANGED:
            if(app->window) {
                window_width=ANativeWindow_getWidth(app->window);
                window_height=ANativeWindow_getHeight(app->window);
                aspect=(float)window_width/window_height;
                glViewport(0,0,window_width,window_height);
            }
            break;
		case APP_CMD_WINDOW_INSETS_CHANGED:{
            // 查询导航栏 Insets
            ARect navInsets;
 		    GameActivity_getWindowInsets(app->activity,GAMECOMMON_INSETS_TYPE_NAVIGATION_BARS,&navInsets);
            stage.world.navigation_bar_right=navInsets.right;
        }
        default:
            break;
        }
    }
    catch(const exception& e){
        Error("onAppCmd中发生错误："+string(e.what()));
    }
    catch(...) {
        Error("onAppCmd中发生未知错误：");
    }
}

// ---------- 渲染一帧 ----------
void renderFrame(bool interact){
    window_width=ANativeWindow_getWidth(g_app->window);
    window_height=ANativeWindow_getHeight(g_app->window);
    aspect=(float)window_width/window_height;
    Draw(interact);   // Android 端不需要 nativeWindow 参数
    eglSwapBuffers(display,surface);
}

// ---------- 输入事件过滤器（仅处理触摸和摇杆） ----------
static bool motion_event_filter(const GameActivityMotionEvent* motionEvent) {
    auto sourceClass=motionEvent->source&AINPUT_SOURCE_CLASS_MASK;
    return (sourceClass==AINPUT_SOURCE_CLASS_POINTER||
        sourceClass==AINPUT_SOURCE_CLASS_JOYSTICK);
}
size_t utf8_to_codepoint_index(const string& s, size_t byte_pos) {
    size_t cp = 0;
    for (size_t i = 0; i < byte_pos && i < s.size(); ) {
        unsigned char c = s[i];
        if (c < 0x80) i += 1;
        else if ((c >> 5) == 0x6) i += 2;
        else if ((c >> 4) == 0xE) i += 3;
        else if ((c >> 3) == 0x1E) i += 4;
        else i += 1;
        ++cp;
    }
    return cp;
}

size_t utf16_to_codepoint_index(const wstring& s, size_t wpos) {
    size_t cp = 0;
    for (size_t i = 0; i < wpos && i < s.size(); ) {
        wchar_t c = s[i];
        if (c >= 0xD800 && c <= 0xDBFF && i + 1 < s.size()) i += 2;
        else i += 1;
        ++cp;
    }
    return cp;
}
static void onTextInputCallback(void* Context,const GameTextInputState* state){
    if(!stage.input.on)return;//在end_text_input后还会发送一次state->text_UTF8=""，此时stage.input.content==nullptr，无意义
    if(state->text_UTF8){
        string text=state->text_UTF8;
        if(!text.empty()&&text.back()=='\n'){
            text.pop_back();
            if(stage.page==Page::world){
                try{ command_compliter(text); }
                catch(const runtime_error& e){ stage.world.message.set(e.what(),"指令错误",{Config::confirm,Config::error}); }
            }
            end_text_input(stage.page==Page::world);
        }
        stage.input.write(text);
    }
    //软键盘底部滑动也会改变光标位置
    stage.input.cursor=state->selection.end;
}
// ---------- Android 主入口 ----------
void android_main(struct android_app* app) {
    try{
        g_path=string(app->activity->internalDataPath);
        g_epath=string(app->activity->externalDataPath);
        g_app=app;
        g_assetManager=app->activity->assetManager;
        g_javaVM=app->activity->vm;
        g_activity=app->activity->javaGameActivity;
        app->onAppCmd=onAppCmd;   // 设置生命周期回调

        callAndroid<void>("keepScreenOn",true);//开启屏幕常亮

        // 设置输入事件过滤器（只处理触摸/摇杆，其他事件交给系统）
        android_app_set_motion_event_filter(app,motion_event_filter);

        // 主循环：非阻塞事件处理 + 输入缓冲轮询 + 渲染
        while(true){
            // ----- 1. 处理系统事件（生命周期等）非阻塞 -----
            bool done=false;
            while(!done){
                android_poll_source* source;
                int events;
                // 超时时间 0 表示立即返回，不阻塞
                int result=ALooper_pollOnce(0,nullptr,&events,(void**)&source);
                switch(result){
                case ALOOPER_POLL_TIMEOUT:
                case ALOOPER_POLL_WAKE:
                    // 没有事件或主动唤醒，跳出内层循环，进入输入处理和渲染
                    done=true;
                    break;
                case ALOOPER_POLL_CALLBACK:
                    // 回调已处理，继续循环
                    break;
                default:
                    if(source){
                        source->process(app,source);
                    }
                    break;
                }
            }

            // 检查是否请求退出
            if(app->destroyRequested){
                EGL_destroy();
                return;
            }

            //获取当前的输入缓冲区
            android_input_buffer* inputBuffer=android_app_swap_input_buffers(app);
            if(inputBuffer) {
                for(size_t i=0; i<inputBuffer->motionEventsCount; ++i){//处理触摸事件
                    GameActivityMotionEvent* motionEvent=&inputBuffer->motionEvents[i];
                    handleGameMotion(app,motionEvent);
                }
                for(size_t i=0; i<inputBuffer->keyEventsCount; ++i){//处理按键事件
                    GameActivityKeyEvent* keyEvent=&inputBuffer->keyEvents[i];
                    handleGameKey(app,keyEvent);
                }

                //处理完所有事件后，必须清空事件队列，否则会在下一帧重复处理
                android_app_clear_motion_events(inputBuffer);
                android_app_clear_key_events(inputBuffer);
            }

            if(app->textInputState){
                GameTextInput* textInput=GameActivity_getTextInput(app->activity);
                if(textInput)GameTextInput_getState(textInput,onTextInputCallback,nullptr);
                app->textInputState=0;
            }

            // ----- 3. 渲染（只有窗口存在且焦点可用时） -----
            if(g_initialized&&g_animating){
                renderFrame();
            }
        }
    }
    catch(const exception& e){
        Error("android_main中发生错误："+string(e.what()));
    }
    catch(...) {
        Error("android_main中发生未知错误");
    }
}

#elif defined(__EMSCRIPTEN__)

// ===================== Emscripten 入口（浏览器 / 微信小游戏） =====================
// SMS_WEB（浏览器）：画布、事件与 IndexedDB 文件系统由 index.html / pre.js 准备，
//                   指针事件通过 web_pointer() 送入，文本通过网页输入框回灌。
// SMS_WECHAT_GAME（微信小游戏）：画布、事件与文件系统由 game.js / js/*.js 准备，
//                   触摸事件通过 web_touch() 送入，软键盘文本通过 web_text_input/submit/cancel 送入。
#include <emscripten.h>
#include <emscripten/html5.h>

namespace {

EMSCRIPTEN_WEBGL_CONTEXT_HANDLE g_ctx=0;
bool g_initialized=false;
bool g_web_enhanced_ready=false; // 本地已校验并解压增强资源包
int g_webThermalFloor=0; // JS 热/压力信号给出的最低分辨率档（0..3）

ivec2 WebToInternal(float screenX,float screenY){
    return ivec2((int)(screenX-window_width/2.0f),
        (int)(window_height/2.0f-screenY));
}

void WebApplyTouch(int action,int id,float x,float y){
    const ivec2 pos=WebToInternal(x,y);
    switch(action){
    case 0://按下
        player.ms[id]={true,chrono::steady_clock::now(),pos,pos};
        break;
    case 1://移动
    {
        auto it=player.ms.find(id);
        if(it!=player.ms.end())it->second.this_pos=pos;
        break;
    }
    case 2://抬起：短按=左键，长按=右键（与 Android 端一致）
    {
        auto it=player.ms.find(id);
        if(it==player.ms.end())break;
        const auto end=chrono::steady_clock::now();
        const double duration=chrono::duration<double>(end-it->second.downTime).count();
        if(it->second.this_pos==it->second.last_pos){
            if(duration<0.3)gp.first_click(it->second.this_pos);
            else gp.second_click();
        }
        it->second.pressing=false;
        break;
    }
    default://取消
        player.ms.clear();
        player.ms[0]={};
        player.ms[1]={};
        break;
    }
}

#if defined(SMS_WEB)
bool WebUnpackArchive(const fs::path& archive,bool removeArchive){
    if(!fs::exists(archive))throw runtime_error("找不到网页资源包 "+archive.string());
    vector<uint8_t> src;
    {
        ifstream fin(archive,ios::binary);
        if(!fin)throw runtime_error("无法打开网页资源包 "+archive.string());
        src.assign(istreambuf_iterator<char>(fin),istreambuf_iterator<char>());
    }
    vector<uint8_t> raw;
    if(!lzma::decompress_alone(src.data(),src.size(),raw))
        throw runtime_error("网页资源包 LZMA 解压失败: "+archive.string());
    src.clear();src.shrink_to_fit();

    auto need=[&](size_t n,size_t pos,const char* what){
        if(pos+n>raw.size())throw runtime_error(string("网页资源包损坏：")+what);
    };
    auto read_u32=[&](size_t pos)->uint32_t{
        return uint32_t(raw[pos])|(uint32_t(raw[pos+1])<<8)
            |(uint32_t(raw[pos+2])<<16)|(uint32_t(raw[pos+3])<<24);
    };
    need(16,0,"文件头");
    if(memcmp(raw.data(),"SMS3DARC",8)!=0)throw runtime_error("网页资源包标识不正确");
    const uint32_t version=read_u32(8);
    const uint32_t count=read_u32(12);
    if(version!=1)throw runtime_error("网页资源包版本不支持");
    size_t pos=16;
    for(uint32_t i=0;i<count;++i){
        need(6,pos,"条目头");
        const uint16_t pathLen=uint16_t(raw[pos])|(uint16_t(raw[pos+1])<<8);
        const uint32_t dataLen=read_u32(pos+2);
        pos+=6;
        need(size_t(pathLen)+dataLen,pos,"条目内容");
        const string path(reinterpret_cast<const char*>(raw.data()+pos),pathLen);
        pos+=pathLen;
        if(path.empty()||path[0]!='/'||path.find("..")!=string::npos)
            throw runtime_error("网页资源包路径非法："+path);
        const fs::path dst(path);
        if(dst.has_parent_path())fs::create_directories(dst.parent_path());
        ofstream fout(dst,ios::binary);
        if(!fout)throw runtime_error("写入网页资源失败："+path);
        fout.write(reinterpret_cast<const char*>(raw.data()+pos),dataLen);
        pos+=dataLen;
    }
    if(pos!=raw.size())throw runtime_error("网页资源包尾部有多余数据");
    if(removeArchive)fs::remove(archive);
    printf("[web] unpacked %u files (%zu bytes) from %s\n",unsigned(count),raw.size(),archive.string().c_str());
    return true;
}

void WebUnpackAssets(){
    WebUnpackArchive("/bundle/web-assets.lzma",true);
}

string WebReadTinyFile(const fs::path& path){
    ifstream fin(path,ios::binary);
    if(!fin)return {};
    return string((istreambuf_iterator<char>(fin)),istreambuf_iterator<char>());
}

bool WebEnhancedFilesPresent(){
    static const char* required[]={
        "/shaders/CampusSky.vert","/shaders/CampusSky.frag",
        "/shaders/Joinery.vert","/shaders/Joinery.frag",
        "/textures/campus/sky.hdr","/textures/campus/facades.bin",
        "/textures/campus/grove.bin","/textures/campus/crowns.bin"
    };
    for(const char* file:required)if(!fs::exists(file))return false;
    return true;
}

bool WebRestoreEnhancedAssets(){
    const fs::path archive="/sms3d-data/web-enhanced.lzma";
    const fs::path marker="/sms3d-data/web-enhanced.version";
    if(!fs::exists(archive))return false;
    try{
        const string expected=WebReadTinyFile("/bundle/web-enhanced.version");
        if(expected.empty()||WebReadTinyFile(marker)!=expected){
            fs::remove(archive);fs::remove(marker);
            return false;
        }
        WebUnpackArchive(archive,false);
        if(!WebEnhancedFilesPresent())throw runtime_error("增强资源文件不完整");
        g_web_enhanced_ready=true;
        printf("[web] restored enhanced assets from local IndexedDB\n");
        return true;
    }catch(const exception& e){
        printf("[web] local enhanced archive ignored: %s\n",e.what());
        try{fs::remove(archive);fs::remove(marker);}catch(...){}
        return false;
    }
}


void WebFrameBudgetTick(){
    using Clock=chrono::steady_clock;
    static auto last=Clock::now();
    const auto now=Clock::now();
    const double seconds=chrono::duration<double>(now-last).count();
    last=now;
    if(stage.page!=Page::world||!stage.settings.enhanced)return;
    g_webThermalFloor=EM_ASM_INT({ return (window.__sms3dThermalFloor|0); });
    g_webThermalFloor=clamp(g_webThermalFloor,0,3);
    frameBudget.tick(seconds,g_webThermalFloor,false);
}

void WebPrepareData(){
    // 区域/点位/锚点的版本同步和首次复制统一交给 Init()（与 Android 共用同一段逻辑），
    // 这里只保证 player.init() 之前存在可读的点位文件。玩家存档 player_data.json
    // 不再是内置资源，完全由网页端首次运行/用户操作自行创建。
    fs::create_directories("/sms3d-data/region");
    const fs::path target="/sms3d-data/location.txt";
    if(!fs::exists(target))fs::copy_file("/bundle/location.txt",target);
}
#endif

} // namespace

#if defined(SMS_WEB)
bool web_enhanced_assets_ready(){ return g_web_enhanced_ready; }
void web_request_enhanced_download(){
    EM_ASM({ if(Module.webRequestEnhancedDownload)Module.webRequestEnhancedDownload(); });
}
extern "C" EMSCRIPTEN_KEEPALIVE int web_enhanced_install(){
    try{
        WebUnpackArchive("/sms3d-data/web-enhanced.lzma",false);
        if(!WebEnhancedFilesPresent())throw runtime_error("增强资源文件不完整");
        const string expected=WebReadTinyFile("/bundle/web-enhanced.version");
        if(expected.empty())throw runtime_error("缺少增强资源版本标记");
        ofstream marker("/sms3d-data/web-enhanced.version",ios::binary);
        if(!marker)throw runtime_error("无法写入增强资源版本标记");
        marker.write(expected.data(),expected.size());
        marker.close();
        g_web_enhanced_ready=true;
        stage.settings.enhanced=true;
        user_data.save();
        Log("web: enhanced assets installed");
        return 1;
    }catch(const exception& e){
        Log(string("web: enhanced install failed: ")+e.what());
        g_web_enhanced_ready=false;
        stage.settings.enhanced=false;
        try{fs::remove("/sms3d-data/web-enhanced.lzma");fs::remove("/sms3d-data/web-enhanced.version");}catch(...){}
        return 0;
    }
}
#endif

// ---- 文本输入
void set_text_input(string text,Encoding encoding){
    if(stage.input.content==nullptr)return;
    text=convert_encoding(text,encoding,UTF_8);
    stage.input.write(text);
    stage.input.cursor=convert_encoding<u32string>(text,UTF_8,UTF_32).size();
}
void start_text_input(string*content){
    if(content){
        stage.input.content=content;
        set_text_input(*content,UTF_8);
    }
    else if(stage.input.content==nullptr)throw runtime_error("错误：在未绑定输入文本时尝试开始输入");
    stage.input.on=true;
    EM_ASM({ if(Module.wxShowKeyboard)Module.wxShowKeyboard(); });
}
void clear_text_input(){
    stage.input.write("");
    stage.input.cursor=0;
}
void end_text_input(bool clear){
    if(clear)clear_text_input();
    stage.input.on=false;
    stage.input.content=nullptr;
    EM_ASM({ if(Module.wxHideKeyboard)Module.wxHideKeyboard(); });
}

// ---- 供 JS 调用的导出接口 ----
extern "C" EMSCRIPTEN_KEEPALIVE void web_touch(int action,int id,float x,float y){
    static int dbg_calls=0;
    if(dbg_calls<8){
        ++dbg_calls;
        printf("[web] touch action=%d id=%d x=%.0f y=%.0f (size %dx%d)\n",action,id,x,y,window_width,window_height);
    }
    try{ WebApplyTouch(action,id,x,y); }
    catch(const exception& e){ Error("web_touch: "+string(e.what())); }
}
#if defined(SMS_WEB)
extern "C" void web_text_submit();
extern "C" void web_text_cancel();
extern "C" EMSCRIPTEN_KEEPALIVE void web_pointer(int action,int id,float x,float y){
    const ivec2 pos=WebToInternal(x,y);
    try{
        auto& mouse=player.ms[id];
        switch(action){
        case 0:
            mouse={true,chrono::steady_clock::now(),pos,pos};
            slip_UI.press_handled=false;
            break;
        case 1:
            mouse.this_pos=pos;
            break;
        case 2:
        {
            mouse.this_pos=pos;
            mouse.pressing=false;
            const double duration=chrono::duration<double>(chrono::steady_clock::now()-mouse.downTime).count();
            if(mouse.this_pos==mouse.last_pos){
                if(id!=0&&duration>=0.5)gp.second_click();
                else{
                    if(!slip_UI.press_handled)slip_UI.click(pos);
                    gp.first_click(pos);
                }
            }
            break;
        }
        case 3:
            mouse.this_pos=pos;
            if(mouse.this_pos==mouse.last_pos)gp.second_click();
            break;
        case 4:
            mouse.last_pos=mouse.this_pos=pos;
            mouse.pressing=false;
            break;
        default:
            mouse.pressing=false;
            break;
        }
    }catch(const exception& e){ Error("web_pointer: "+string(e.what())); }
}
extern "C" EMSCRIPTEN_KEEPALIVE void web_wheel(float delta){
    player.wheel+=static_cast<int>(delta);
}
extern "C" EMSCRIPTEN_KEEPALIVE void web_key(int action,const char* code){
    const string key=code?code:"";
    const bool down=action==0;
    if(!down||(stage.page==Page::world&&!stage.input.on)){
        if(key=="KeyW")player.w_pressing=down;
        else if(key=="KeyA")player.a_pressing=down;
        else if(key=="KeyS")player.s_pressing=down;
        else if(key=="KeyD")player.d_pressing=down;
        else if(key=="Space"){
            if(down&&!player.space_pressing)player_jump_press();
            player.space_pressing=down;
        }else if(key=="ShiftLeft"||key=="ShiftRight"){
            player.shift_pressing=down;
            if(player.mode==gamemode::visitor && !(player.visitor_flight && !stage.settings.sneak_to_floor))sight_height=down?1.27:1.62;
        }
    }
    if(!down)return;
    if(stage.input.on){
        if(key=="Enter")web_text_submit();
        else if(key=="Escape")web_text_cancel();
        return;
    }
    if(key=="Escape"){
        if(stage.page!=Page::world)stage.page=Page::world;
        return;
    }
    if(stage.page!=Page::world)return;
    if(key=="KeyT"||key=="Slash"){
        if(key=="Slash")stage.world.chat_text.write("/");
        start_text_input(stage.world.chat_text.get());
    }
}
extern "C" EMSCRIPTEN_KEEPALIVE void web_release_keys(){
    player.w_pressing=player.a_pressing=player.s_pressing=player.d_pressing=false;
    player.space_pressing=player.shift_pressing=false;
    player.advance=player.lateral=0;
    for(auto& [id,mouse]:player.ms)mouse.pressing=false;
    if(player.mode==gamemode::visitor)sight_height=1.62;
}
extern "C" EMSCRIPTEN_KEEPALIVE void web_open_page(int page){
    if(page<0||page>2)return;
    if(stage.input.on)end_text_input(false);
    web_release_keys();
    stage.page=static_cast<Page>(page);
}
extern "C" EMSCRIPTEN_KEEPALIVE int web_page(){
    return static_cast<int>(stage.page);
}
#endif
extern "C" EMSCRIPTEN_KEEPALIVE void web_text_input(const char* utf8){
    if(!stage.input.on)return;
    try{ set_text_input(utf8?utf8:"",UTF_8); }
    catch(const exception& e){ Error("web_text_input: "+string(e.what())); }
}
extern "C" EMSCRIPTEN_KEEPALIVE const char* web_get_text(){
    static string buffer;
    buffer=stage.input.read();
    return buffer.c_str();
}
extern "C" EMSCRIPTEN_KEEPALIVE void web_text_submit(){
    if(!stage.input.on)return;
    string text=stage.input.read();
    while(!text.empty()&&(text.back()=='\n'||text.back()=='\r'))text.pop_back();
    try{
        if(stage.page==Page::world)command_compliter(text);
    }
    catch(const exception& e){
        stage.world.message.set(e.what(),"指令错误",{Config::confirm,Config::error});
    }
    end_text_input(stage.page==Page::world);
}
extern "C" EMSCRIPTEN_KEEPALIVE void web_text_cancel(){
    end_text_input(true);
}
#if defined(SMS_WEB)
// 网页端异步导入结果（剪贴板/文件选择）回传入口：ok=1 表示读取成功。
extern "C" EMSCRIPTEN_KEEPALIVE void web_import_result(const char* utf8,int ok){
    webImportText=utf8?utf8:"";
    webImportOk=ok!=0;
    webImportReady=true;
}
#endif
extern "C" EMSCRIPTEN_KEEPALIVE const char* web_debug_state(){
    static string buffer;
    size_t total=0;
    for(const auto& [k,v]:ChunksFaces.faces)
        total+=v[0].size()+v[1].size()+v[2].size();
#if defined(SMS_WEB)
    buffer="page="+i_s(static_cast<int>(stage.page))
        +" locations="+i_s((int)locations.size())
        +" navigating="+i_s(stage.world.navigating?1:0)
        +" route="+i_s((int)stage.world.route.size())
        +" chunks="+i_s((int)ChunksFaces.calculated.size())
        +" faces="+i_s((int)total)
        +" player=("+f_s(player.position.x,1)+","+f_s(player.position.y,1)+","+f_s(player.position.z,1)+")"
        +" dir=("+f_s(player.direction.x,2)+","+f_s(player.direction.y,2)+","+f_s(player.direction.z,2)+")"
        +" view="+i_s(view_distance)
        +" size="+i_s(window_width)+"x"+i_s(window_height)
        +" enhanced="+i_s(stage.settings.enhanced?1:0)
        +" enhanced_ready="+i_s(g_web_enhanced_ready?1:0)
        +" level="+i_s(frameBudget.level)
        +" thermal="+i_s(g_webThermalFloor)
        +" time_day="+to_string(stage.world.daylight_time%24000)
        +" time_game="+to_string(stage.world.game_time)
        +" time_custom="+i_s(stage.world.time_override?1:0)
        +" flight="+i_s(player.visitor_flight?1:0)
        +" jump_valid="+i_s(player.visitor_jump_valid?1:0)
        +" on_ground="+i_s(player.visitor_on_ground?1:0)
        +" vy="+f_s(player.vy,3)
        +" double_jump="+i_s(stage.settings.double_jump_flight?1:0);
#else
    buffer="chunks="+i_s((int)ChunksFaces.calculated.size())
        +" faces="+i_s((int)total)
        +" player=("+f_s(player.position.x,1)+","+f_s(player.position.y,1)+","+f_s(player.position.z,1)+")"
        +" dir=("+f_s(player.direction.x,2)+","+f_s(player.direction.y,2)+","+f_s(player.direction.z,2)+")"
        +" view="+i_s(view_distance)
        +" size="+i_s(window_width)+"x"+i_s(window_height);
#endif
    return buffer.c_str();
}

extern "C" EMSCRIPTEN_KEEPALIVE void web_resize(int w,int h){
    if(w<=0||h<=0)return;
    window_width=w; window_height=h; aspect=float(w)/h;
    if(g_initialized)glViewport(0,0,w,h);
}

// ---- 渲染一帧 ----
void renderFrame(bool interact){
    Draw(interact);
    // WebGL 的呈现由浏览器在帧末完成，无需 swap
}

#if defined(SMS_WEB)
extern "C" EMSCRIPTEN_KEEPALIVE void web_frame(){
    if(g_initialized){
        WebFrameBudgetTick();
        renderFrame(true);
    }
}

int main(){
    try{
        g_path=g_epath="/sms3d-data";
        EM_ASM({ if(Module.webLoadStatus) Module.webLoadStatus(UTF8ToString($0), $1); }, "正在解压地图资源", 92);
        WebUnpackAssets();
        const bool web_enhanced_restored=WebRestoreEnhancedAssets();
        EM_ASM({ if(Module.webLoadStatus) Module.webLoadStatus(UTF8ToString($0), $1); }, "正在载入地图数据", 96);
        WebPrepareData();
        // 网页端默认不开启增强画质；只有本地已保存 enhanced=true 且扩展包可恢复时才保留。
        stage.settings.enhanced=false;
        printf("[web] step1 player.init\n");
        player.init();
        if(!web_enhanced_restored && stage.settings.enhanced){
            stage.settings.enhanced=false;
            user_data.save();
            printf("[web] enhanced disabled: local enhanced assets are not downloaded\n");
        }
        printf("[web] step2 webgl context\n");

        EmscriptenWebGLContextAttributes attrs;
        emscripten_webgl_init_context_attributes(&attrs);
        attrs.majorVersion=2;
        attrs.minorVersion=0;
        attrs.alpha=false;
        attrs.depth=true;
        attrs.stencil=true;
        attrs.antialias=true;
        attrs.premultipliedAlpha=false;
        g_ctx=emscripten_webgl_create_context("#canvas",&attrs);
        if(g_ctx<=0)throw runtime_error("WebGL2 上下文创建失败");
        emscripten_webgl_make_context_current(g_ctx);

        window_width=EM_ASM_INT({ return Module.canvas?Module.canvas.width|0:800; });
        window_height=EM_ASM_INT({ return Module.canvas?Module.canvas.height|0:600; });
        aspect=float(window_width)/window_height;
        glViewport(0,0,window_width,window_height);

        player.vy=0;
        printf("[web] step3 size=%dx%d\n",window_width,window_height);
        if(!fs::exists(ePath("player_data.json")))player.position=world_spawn;
        printf("[web] step4 Init\n");

        Init();
        frameBudget.configure(false,false);
        printf("[web] step5 Init done\n");
        g_initialized=true;
        Log("wasm: 初始化完成");
        renderFrame(false);
        EM_ASM({ if(Module.wxReady)Module.wxReady(); });
        emscripten_exit_with_live_runtime();
    }
    catch(const exception& e){
        Error("wasm 入口异常："+string(e.what()));
        EM_ASM({
            document.getElementById('fatal').style.display='grid';
            document.getElementById('fatalText').textContent='初始化失败：'+UTF8ToString($0);
        },e.what());
    }
    return 0;
}
#elif defined(SMS_WECHAT_GAME)

// ---- 微信小游戏入口 ----
// 画布、事件、文件系统由 game.js / js/*.js 准备；触摸与键盘通过 web_touch/web_text_* 送入。
static void web_main_loop(){
    if(!g_initialized)return;
    static int frame_index=0;
    ++frame_index;
    if(frame_index==3){// 等运行时的输入系统就绪后再注册一次触摸
        EM_ASM({ if(Module.wxBindInput)Module.wxBindInput(); });
    }
    renderFrame(true);
}

int main(){
    try{
        printf("[web] step1 player.init\n");
        player.init();
        printf("[web] step2 webgl context\n");

        EmscriptenWebGLContextAttributes attrs;
        emscripten_webgl_init_context_attributes(&attrs);
        attrs.majorVersion=2;
        attrs.minorVersion=0;
        attrs.alpha=false;
        attrs.depth=true;
        attrs.stencil=true;
        attrs.antialias=true;
        attrs.premultipliedAlpha=false;
        g_ctx=emscripten_webgl_create_context("#canvas",&attrs);
        if(g_ctx<=0)throw runtime_error("WebGL2 上下文创建失败");
        emscripten_webgl_make_context_current(g_ctx);

        window_width=EM_ASM_INT({ return Module.canvas?Module.canvas.width|0:800; });
        window_height=EM_ASM_INT({ return Module.canvas?Module.canvas.height|0:600; });
        aspect=float(window_width)/window_height;
        glViewport(0,0,window_width,window_height);

        player.vy=0;
        printf("[web] step3 size=%dx%d\n",window_width,window_height);
        if(!fs::exists(ePath("player_data.json")))player.position=world_spawn;
        printf("[web] step4 Init\n");

        Init();
        printf("[web] step5 Init done\n");
        g_initialized=true;
        Log("wasm: 初始化完成");
        EM_ASM({ if(Module.wxReady)Module.wxReady(); });
        emscripten_set_main_loop(web_main_loop,0,1);
    }
    catch(const exception& e){
        Error("wasm 入口异常："+string(e.what()));
    }
    return 0;
}
#endif

#endif
