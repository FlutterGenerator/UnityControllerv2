#ifdef BUILD_PREVIEW
// Превью меню для своего APK (без игры). Хуки здесь не запускаются.
#define PREVIEW_BUILD
#include "Main.cpp"
#include <android_native_app_glue.h>

namespace preview {

static EGLDisplay dpy = EGL_NO_DISPLAY;
static EGLSurface surf = EGL_NO_SURFACE;
static EGLContext ctx = EGL_NO_CONTEXT;

static void start(ANativeWindow *win) {
    const EGLint attr[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
                           EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_NONE};
    const EGLint ver[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE};
    EGLConfig cfg;
    EGLint n, format;
    dpy = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    eglInitialize(dpy, nullptr, nullptr);
    eglChooseConfig(dpy, attr, &cfg, 1, &n);
    eglGetConfigAttrib(dpy, cfg, EGL_NATIVE_VISUAL_ID, &format);
    ANativeWindow_setBuffersGeometry(win, 0, 0, format);
    surf = eglCreateWindowSurface(dpy, cfg, win, nullptr);
    ctx = eglCreateContext(dpy, cfg, EGL_NO_CONTEXT, ver);
    eglMakeCurrent(dpy, surf, surf, ctx);

    ImGui::CreateContext();
    ImGui_ImplAndroid_Init(win);
    ImGui_ImplOpenGL3_Init("#version 100");
    ImFontConfig font;
    font.SizePixels = 18.0f;
    ImGui::GetIO().Fonts->AddFontDefault(&font);
    ImGui::GetStyle() = ImGuiStyle();
    ImGui::GetStyle().ScaleAllSizes(1.6f);
}

static void stop() {
    if (dpy == EGL_NO_DISPLAY) return;
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplAndroid_Shutdown();
    ImGui::DestroyContext();
    eglMakeCurrent(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    eglDestroyContext(dpy, ctx);
    eglDestroySurface(dpy, surf);
    eglTerminate(dpy);
    dpy = EGL_NO_DISPLAY;
}

static void draw() {
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplAndroid_NewFrame();
    ImGui::NewFrame();

    ImVec2 size = ImGui::GetIO().DisplaySize;

    ImGui::SetNextWindowSize(
            ImVec2(size.x * (size.x > size.y ? 0.55f : 0.9f), size.y * (size.x > size.y ? 0.7f : 0.5f)),
            ImGuiCond_FirstUseEver
    );

    ImGui::SetNextWindowPos(
            ImVec2(size.x * 0.05f, size.y * 0.15f),
            ImGuiCond_FirstUseEver
    );

    UI::RenderUI();

    ImGui::Render();

    glViewport(0, 0, (int)size.x, (int)size.y);
    glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

    eglSwapBuffers(dpy, surf);
}

static void onCmd(android_app *app, int32_t cmd) {
    if (cmd == APP_CMD_INIT_WINDOW && app->window) start(app->window);
    if (cmd == APP_CMD_TERM_WINDOW) stop();
}

static int32_t onInput(android_app *, AInputEvent *event) {
    if (dpy == EGL_NO_DISPLAY) return 0;
    ImGui_ImplAndroid_HandleInputEvent(event);
    return AInputEvent_getType(event) == AINPUT_EVENT_TYPE_MOTION;
}

} // namespace preview

void android_main(android_app *app) {
    app->onAppCmd = preview::onCmd;
    app->onInputEvent = preview::onInput;
    while (true) {
        int events;
        android_poll_source *source;
        while (ALooper_pollAll(preview::dpy == EGL_NO_DISPLAY ? -1 : 0, nullptr, &events, (void **) &source) >= 0) {
            if (source) source->process(app, source);
            if (app->destroyRequested) { preview::stop(); return; }
        }
        if (preview::dpy != EGL_NO_DISPLAY) preview::draw();
    }
}
#endif // BUILD_PREVIEW
