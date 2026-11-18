//#define mobile_debug
//#define NO_RENDER
#include<cstdlib>
#include<stdexcept>
#include"renderAPI.h"
#include<iostream>
//#include"test.h"
using namespace std;
EGLDisplay display;
EGLSurface surface;
EGLContext context;
EGLNativeWindowType nativeWindow;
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
            
#ifdef _WIN32//挖掘鼠标指向的方块
            auto block_pos=point_block(player.position+vec3{0,sight_height,0},player.direction,0,0);
            if(block_pos)chunks.write(block_pos->x,block_pos->y,block_pos->z,{BlockType::air,0});
#elif defined(__ANDROID__)//将鼠标指向的方块设置为方块
            auto block_pos=point_block(player.position+vec3{0,sight_height,0},player.direction,1,0);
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
#ifdef _WIN32//将鼠标指向的方块设置为方块
        auto block_pos=point_block(player.position+vec3{0,sight_height,0},player.direction,1,0);
        if(block_pos)chunks.write(block_pos->x,block_pos->y,block_pos->z,{BlockType::unknown,0});//BlockType(rand()%(int(BlockType::COUNT)-1)+1)
#elif defined(__ANDROID__)// 挖掘鼠标指向的方块
        auto block_pos=point_block(player.position+vec3{0,sight_height,0},player.direction,0,0);
        if(block_pos)chunks.write(block_pos->x,block_pos->y,block_pos->z,{BlockType::air,0});
#endif
    }
}gp;
void EGL_init(EGLNativeWindowType nativeWindow,EGLNativeDisplayType nativeDisplay){
    display=eglGetDisplay(nativeDisplay);
    eglInitialize(display,nullptr,nullptr);
    eglBindAPI(EGL_OPENGL_ES_API);

    EGLint surface_attribs[]={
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
    EGLint configs_size;
    EGLConfig configs;
    eglChooseConfig(display,surface_attribs,&configs,1,&configs_size);
    surface=eglCreateWindowSurface(display,configs,nativeWindow,nullptr);

    EGLint context_attribs[]={
        //EGL_CONTEXT_CLIENT_VERSION,3,//请求OpenGL ES 3.0上下文
        EGL_CONTEXT_MAJOR_VERSION,3,  // 请求主版本 3
        EGL_CONTEXT_MINOR_VERSION,1,  // 请求次版本 1 (即 ES 3.1)
        EGL_NONE
    };
    context=eglCreateContext(display,configs,EGL_NO_CONTEXT,context_attribs);
    if(context==EGL_NO_CONTEXT){
        // 创建失败：ANGLE 不支持该客户端版本，或 config 不匹配
        cout<<"eglCreateContext failed, eglGetError=0x"<<hex<<eglGetError()<<dec<<endl;
        return ;
    }
    if(!eglMakeCurrent(display,surface,surface,context)){
        cout<<"eglMakeCurrent failed, eglGetError=0x"<<hex<<eglGetError()<<dec<<endl;
        context=EGL_NO_CONTEXT;
        return ;
    }
    // 打印实际拿到的版本，而不是请求的版本
    cout<<"EGL_VERSION: "<<eglQueryString(display,EGL_VERSION)<<endl;
    cout<<"GL_VERSION:  "<<glGetString(GL_VERSION)<<endl;
    eglMakeCurrent(display,surface,surface,context);//绑定上下文

}
void EGL_destroy() {
    eglDestroySurface(display,surface);
    eglDestroyContext(display,context);
    eglTerminate(display);
}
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
		lock_guard<shared_mutex> lock(stage.input.protect);
        *content=IME.getFinalText();stage.input.cursor=IME.cursor;
        switch(msg) {
        case WM_KEYDOWN:
            if(wParam==VK_RETURN) {// 提交输入：获取文本，退出输入模式
                if(stage.page==Page::world){
                    try{ command_compliter(*content); }
                    catch(const exception& e){ stage.world.message.set(e.what(),"指令错误",{Config::confirm,Config::error}); }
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
        Draw();
        eglSwapBuffers(display,surface);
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
        return 0;
    }
    case WM_LBUTTONUP://鼠标左键释放
        GetCursorPos(&pt);
        player.ms[0].pressing=0;
        mouse_pos_set(pt);
        if(left_press_mpos.x!=pt.x||left_press_mpos.y!=pt.y)return 0;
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
    case WM_KEYDOWN:
        if(stage.page==Page::world&&stage.input.on)return 0;
        // wParam 包含按下的虚拟键码
        switch(wParam) {
        case 'W':case 'w':player.w_pressing=true; break;
        case 'A':case 'a':player.a_pressing=true; break;
        case 'S':case 's':player.s_pressing=true; break;
        case 'D':case 'd':player.d_pressing=true; break;
        case VK_SPACE:player.space_pressing=1; player.vy=8.4+player[Effect::jump_boost]*2; break;
        case VK_SHIFT:
            player.shift_pressing=1;
            if(player.mode==gamemode::visitor)sight_height=1.27;
            break;
        }
        return 0;

    case WM_KEYUP:
        if(stage.page!=Page::world||stage.input.on)return 0;
        // wParam 包含释放的虚拟键码
        switch(wParam) {
        case 'W':case 'w':player.w_pressing=false; break;
        case 'A':case 'a':player.a_pressing=false; break;
        case 'S':case 's':player.s_pressing=false; break;
        case 'D':case 'd':player.d_pressing=false; break;
        case VK_OEM_2/*主键盘'/'*/:case VK_DIVIDE/*小键盘'/'*/:{
            stage.world.chat_text.write("/");
			[[fallthrough]];
        }
        case 'T':case 't':{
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

        // 对于其他所有未处理的消息，交给 Windows 默认的消息处理函数
    default:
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


        EGL_init(nativeWindow,nativeDisplay);
        IME.init(nativeWindow);
        const GLubyte* version=glGetString(GL_VERSION);
        cout<<"OpenGL ES Version: "<<version<<endl;
        const GLubyte*  renderer=glGetString(GL_RENDERER);
        cout<<"Renderer:"<<renderer<<endl;
        Init();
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
// 处理按键事件
static void handleGameKey(android_app* app,GameActivityKeyEvent* key) {
    switch(key->keyCode){
    case AKEYCODE_BACK:
    case AKEYCODE_ENTER:{
        end_text_input(false);
    }
    }
}

// ---------- 生命周期回调 ----------
static void onAppCmd(struct android_app* app,int32_t cmd) {
    try{
        switch(cmd) {
        case APP_CMD_INIT_WINDOW:
            if(app->window!=nullptr) {
                EGL_init(app->window,EGL_DEFAULT_DISPLAY);
                g_initialized=true;
                const GLubyte* version=glGetString(GL_VERSION);

                window_width=ANativeWindow_getWidth(app->window);
                window_height=ANativeWindow_getHeight(app->window);
                aspect=(float)window_width/window_height;
                glViewport(0,0,window_width,window_height);

                player.vy=0;
                player.position=vec3(289,-10,268);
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

#endif