#include "render.hpp"
#include "input.hpp"
#include "hud.hpp"
#include <glad/gl.h>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
#include <iostream>
#include <fstream>
#include <stdexcept>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <imm.h>
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3native.h>
extern "C" __declspec(dllexport) DWORD NvOptimusEnablement = 1;
#endif

namespace fs=std::filesystem;
namespace cc {

static fs::path appDir(const char* argv0) {
#ifdef _WIN32
    wchar_t path[32768]{};
    GetModuleFileNameW(nullptr,path,32768);
    return fs::path(path).parent_path();
#else
    return fs::absolute(argv0).parent_path();
#endif
}

static void play(GLFWwindow* w,Renderer& renderer) {
    Game g;
    Input input;
    if(glfwRawMouseMotionSupported()) glfwSetInputMode(w,GLFW_RAW_MOUSE_MOTION,GLFW_TRUE);
    glfwSetWindowUserPointer(w,&input);
    glfwSetMouseButtonCallback(w,[](GLFWwindow* w,int button,int action,int mods) {
        ImGui_ImplGlfw_MouseButtonCallback(w,button,action,mods);
        if(button!=GLFW_MOUSE_BUTTON_LEFT) return;
        auto& input=*static_cast<Input*>(glfwGetWindowUserPointer(w));
        auto& event=action==GLFW_PRESS ? input.press : input.release;
        event.valid=true;
        glfwGetCursorPos(w,&event.x,&event.y);
#ifdef _WIN32
        if(glfwGetInputMode(w,GLFW_CURSOR)==GLFW_CURSOR_NORMAL) {
            DWORD pos=GetMessagePos();
            POINT pt{short(LOWORD(pos)),short(HIWORD(pos))};
            ScreenToClient(glfwGetWin32Window(w),&pt);
            event.x=pt.x; event.y=pt.y;
        }
#endif
    });

    glfwSetScrollCallback(w,[](GLFWwindow* w,double x,double y) {
        ImGui_ImplGlfw_ScrollCallback(w,x,y);
        auto& keys=*static_cast<Input*>(glfwGetWindowUserPointer(w));
        keys.wheelDelta+=y;
    });
    double last=glfwGetTime(),smooth=1./60;
    while(!glfwWindowShouldClose(w)){
        glfwPollEvents();
        int width,height,pw,ph;
        glfwGetWindowSize(w,&width,&height);
        glfwGetFramebufferSize(w,&pw,&ph);
        if (!pw || !ph || !width || !height || glfwGetWindowAttrib(w,GLFW_ICONIFIED)) {
            glfwWaitEventsTimeout(.2); last=glfwGetTime(); continue;
        }
        double now=glfwGetTime(), dt=now-last;
        last=now;
        smooth+=.08*(dt-smooth);
        ImGui_ImplOpenGL3_NewFrame(); ImGui_ImplGlfw_NewFrame(); ImGui::NewFrame();
        g.update(dt);
        input.poll(w,g,dt,overPanel(g));
        if(input.wheelDelta && !g.paused && !g.won && !overPanel(g))
            input.scroll(g,input.wheelDelta);
        input.wheelDelta=0;
        renderer.draw(Camera(g,float(pw),float(ph)),g);
        if(hud(g,Camera(g,float(width),float(height)),smooth)) glfwSetWindowShouldClose(w,true);
        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        glfwSwapBuffers(w);
    }
}

static int launch(int argc,char** argv) {
    (void)argc;
#ifdef _WIN32
    SetProcessDPIAware();
#endif
    glfwSetErrorCallback([](int,const char* message){std::cerr<<message<<"\n";});
    if(!glfwInit()) throw std::runtime_error("GLFW initialization failed");
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR,3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR,3);
    glfwWindowHint(GLFW_OPENGL_PROFILE,GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_VISIBLE,GLFW_FALSE);
    int width=1920,height=1080;
    {
        int x,y,sw,sh;
        glfwGetMonitorWorkarea(glfwGetPrimaryMonitor(),&x,&y,&sw,&sh);
        float ratio=std::min({1.f,sw*.94f/width,sh*.9f/height});
        width=int(width*ratio);height=int(height*ratio);
    }
    auto window=glfwCreateWindow(width,height,"CHROMATIC CIPHER · 色谱密钥",nullptr,nullptr);
    if(!window) throw std::runtime_error("OpenGL 3.3 Core window creation failed");
#ifdef _WIN32
    ImmAssociateContext(glfwGetWin32Window(window),nullptr);
#endif
    glfwMakeContextCurrent(window);
    if(!gladLoadGL((GLADloadfunc)glfwGetProcAddress)) throw std::runtime_error("GLAD load failed");
    glfwSwapInterval(1);
    glfwSetWindowSizeLimits(window,960,600,GLFW_DONT_CARE,GLFW_DONT_CARE);
    glfwShowWindow(window);
    ImGui::CreateContext();
    loadFonts();
    if(!ImGui_ImplGlfw_InitForOpenGL(window,true) || !ImGui_ImplOpenGL3_Init("#version 330"))
        throw std::runtime_error("UI initialization failed");
    {
        auto dir=appDir(argv[0]);
        auto shaders=dir/"shaders";
        if(!fs::exists(shaders)) shaders=dir.parent_path()/"shaders";
        Renderer renderer(shaders);
        play(window,renderer);
    }
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
} // namespace cc

int main(int argc,char** argv) {
    try {
        return cc::launch(argc,argv);
    } catch(const std::exception& e) {
        std::cerr<<e.what()<<"\n";
        std::ofstream("ChromaticCipher-error.log")<<e.what()<<"\n";
#ifdef _WIN32
        if(argc==1) {
            wchar_t details[2048]{};
            if(!MultiByteToWideChar(CP_UTF8,0,e.what(),-1,details,2048))
                lstrcpyW(details,L"See ChromaticCipher-error.log");
            MessageBoxW(nullptr,details,L"CHROMATIC CIPHER · 色谱密钥",MB_OK|MB_ICONERROR);
        }
#endif
        glfwTerminate();
        return 1;
    }
}