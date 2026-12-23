#include <algorithm>
#include <android/input.h>
namespace ImGui {
    int glHeight, glWidth;
    bool setup;
    uintptr_t address;
    
    #define HOOKAF(ret, func, ...) \
        ret (*orig##func)(__VA_ARGS__); \
        ret my##func(__VA_ARGS__)

    int screenW = 0, screenH = 0; // реальный размер экрана (в нём приходят касания)

    void ReadScreenSize() {
        JNIEnv *env = nullptr;
        if (!VERSIONS::vm || VERSIONS::vm->AttachCurrentThread(&env, nullptr) != JNI_OK) return;
        if (env->PushLocalFrame(16) != 0) return;
        jclass at = env->FindClass("android/app/ActivityThread");
        jobject app = env->CallStaticObjectMethod(at, env->GetStaticMethodID(at, "currentApplication", "()Landroid/app/Application;"));
        if (app) {
            jclass ctx = env->FindClass("android/content/Context");
            jobject wm = env->CallObjectMethod(app, env->GetMethodID(ctx, "getSystemService", "(Ljava/lang/String;)Ljava/lang/Object;"), env->NewStringUTF("window"));
            jclass wmc = env->FindClass("android/view/WindowManager");
            jobject display = env->CallObjectMethod(wm, env->GetMethodID(wmc, "getDefaultDisplay", "()Landroid/view/Display;"));
            jclass pc = env->FindClass("android/graphics/Point");
            jobject p = env->NewObject(pc, env->GetMethodID(pc, "<init>", "()V"));
            jclass dc = env->FindClass("android/view/Display");
            env->CallVoidMethod(display, env->GetMethodID(dc, "getRealSize", "(Landroid/graphics/Point;)V"), p);
            screenW = env->GetIntField(p, env->GetFieldID(pc, "x", "I"));
            screenH = env->GetIntField(p, env->GetFieldID(pc, "y", "I"));
        }
        if (env->ExceptionCheck()) env->ExceptionClear();
        env->PopLocalFrame(nullptr);
    }

    HOOKAF(void, Input, void *thiz, void *ex_ab, void *ex_ac) {
        origInput(thiz, ex_ab, ex_ac);
        std::lock_guard<std::recursive_mutex> guard(MAIN::lock);
        if (!setup) return;
        AInputEvent *e = (AInputEvent *)thiz;
        if (AInputEvent_getType(e) != AINPUT_EVENT_TYPE_MOTION) return;
        int action = AMotionEvent_getAction(e) & AMOTION_EVENT_ACTION_MASK;

        // игра может рендерить в меньшем разрешении, чем экран
        float kx = 1.0f, ky = 1.0f;
        if (screenW > 0 && screenH > 0) {
            bool land = glWidth > glHeight;
            float w = land ? std::max(screenW, screenH) : std::min(screenW, screenH);
            float h = land ? std::min(screenW, screenH) : std::max(screenW, screenH);
            kx = glWidth / w;
            ky = glHeight / h;
        }

        ImGuiIO &io = GetIO();
        if (action == AMOTION_EVENT_ACTION_DOWN || action == AMOTION_EVENT_ACTION_MOVE || action == AMOTION_EVENT_ACTION_UP)
            io.AddMousePosEvent(AMotionEvent_getX(e, 0) * kx, AMotionEvent_getY(e, 0) * ky);
        if (action == AMOTION_EVENT_ACTION_DOWN) io.AddMouseButtonEvent(0, true);
        if (action == AMOTION_EVENT_ACTION_UP || action == AMOTION_EVENT_ACTION_CANCEL) io.AddMouseButtonEvent(0, false);
    }
    
    void SetupImgui() {
        IMGUI_CHECKVERSION();
        CreateContext();
        ImGuiIO& io = GetIO();
        io.DisplaySize = ImVec2((float)glWidth, (float)glHeight);
        ImGui_ImplOpenGL3_Init("#version 100");
        ImFontConfig font_cfg;
        float k = std::min(glWidth, glHeight) / 720.0f; // масштаб под экран
        io.IniFilename = nullptr;
        ReadScreenSize();
        font_cfg.SizePixels = 18.0f * k;
        io.Fonts->AddFontDefault(&font_cfg);
        GetStyle().ScaleAllSizes(1.6f * k);
    }


    EGLBoolean (*old_eglSwapBuffers)(EGLDisplay dpy, EGLSurface surface);
    EGLBoolean hook_eglSwapBuffers(EGLDisplay dpy, EGLSurface surface) {
        // размер берём у EGL: Unity из этого потока не трогаем
        eglQuerySurface(dpy, surface, EGL_WIDTH, &glWidth);
        eglQuerySurface(dpy, surface, EGL_HEIGHT, &glHeight);
        
        
        if (!setup) {
            SetupImgui();
            setup = true;
        }
    
        ImGuiIO &io = GetIO();
        io.DisplaySize = ImVec2((float)glWidth, (float)glHeight);
        std::unique_lock<std::recursive_mutex> guard(MAIN::lock);
        
        ImGuiStyle& menu = GetStyle();
        menu.WindowMinSize = ImVec2(glWidth * 0.3f, glHeight * 0.3f);
            //PollUnicodeChars();
        OBJECT_SCANNER::glWidth = glWidth;
        OBJECT_SCANNER::glHeight = glHeight;
        
        static bool WantTextInputLast = false;
        
        // Start the Dear ImGui frame
        ImGui_ImplOpenGL3_NewFrame();
        NewFrame();

        SetNextWindowSize(ImVec2(glWidth * 0.55f, glHeight * 0.7f), ImGuiCond_FirstUseEver);
        SetNextWindowPos(ImVec2(glWidth * 0.05f, glHeight * 0.1f), ImGuiCond_FirstUseEver);
        ESP_TESTER::DrawESP(ImGui::GetBackgroundDrawList(), glWidth, glHeight);
        UI::RenderUI();
      //  DEBUG::window();
        EndFrame();
        Render();
        glViewport(0, 0, (int)io.DisplaySize.x, (int)io.DisplaySize.y);
        ImGui_ImplOpenGL3_RenderDrawData(GetDrawData());
        guard.unlock();
    
    
        return old_eglSwapBuffers(dpy, surface);
    }
    
}
