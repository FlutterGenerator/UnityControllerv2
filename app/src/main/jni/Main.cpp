#include <list>
#include <vector>
#include <string.h>
#include <pthread.h>
#include <thread>
#include <cstring>
#include <jni.h>
#include <unistd.h>
#include <fstream>
#include <iostream>
#include <dlfcn.h>
#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <GLES2/gl2ext.h>
#include <unordered_map>
#include "Includes/Logger.h"
#include "Includes/obfuscate.h"
#include "Includes/Utils.h"
#include "KittyMemory/MemoryPatch.h"
#include "Dobby/dobby.h"
#include "Color.h"
#include "Includes/Macros.h"
#include "ImGui/imgui.h"
#include "ImGui/imgui_internal.h"
#include "ImGui/backends/imgui_impl_opengl3.h"
#include "ImGui/backends/imgui_impl_android.h"
#include "UI/Debug.h"
#include "il2cpp/IL2Cpp.h"
#include "Dump/NepDumper.h"
#include "Dump/chams.h"
#include "Structs/include.h"
#include "Editor/Editor.h"
#include "UI/UI.h"
#include "ImGui/stuff.h"
#include "loginUtils/json.hpp"

DUMPER::Dumper *d;

#define targetLibName OBFUSCATE("libil2cpp.so")

int (*_OldWidth)(...);
int newWidth(...) { return 1600; }
int (*_OldHeight)(...);
int newHeight(...) { return 720; }

void mainTick() {
    static std::chrono::steady_clock::time_point last;
    auto now = std::chrono::steady_clock::now();
    if (now - last < std::chrono::milliseconds(10)) return;
    last = now;

    static bool busy = false;
    if (busy) return;
    busy = true;

    static int tickCount = 0;
    if (++tickCount % 100 == 0) LOGI("mainTick alive, tick=%d", tickCount);

    try {
        std::lock_guard<std::recursive_mutex> guard(MAIN::lock);

        static auto lastFetch = std::chrono::steady_clock::time_point{};
        if (now - lastFetch > std::chrono::seconds(5)) {
            lastFetch = now;
            try { VERSIONS::fetch(); }
            catch (const std::exception &e) { LOGE("VERSIONS::fetch error: %s", e.what()); }
            catch (...) { LOGE("VERSIONS::fetch unknown error"); }
        }

        MAIN::run();
        ESP_TESTER::update();
        AIMBOT_TESTER::DoAimBot();
        Editor::update();
        UI::Camera::update();
        UI::Scene::update();
        UI::UnityInfo::update();
    } catch (const std::exception &e) {
        LOGE("mainTick error: %s", e.what());
    } catch (...) {
        LOGE("mainTick unknown error");
    }

    busy = false;
}

static void *tick_thread(void *) {
    while (true) {
        mainTick();
        usleep(10000);
    }
    return nullptr;
}

static void *dumper_thread(void *) {
    // FIX: создаём Dumper в фоне, через 5 сек после старта,
    // чтобы не грузить главный поток Unity и не вызывать ANR
    usleep(5000000);
    UI::UnityInfo::initDumper(nullptr);
    return nullptr;
}

void *imgui_go(void *) {
    LOGI("imgui_go start");

    uintptr_t lib = 0;
    for (int i = 0; i < 300 && !lib; ++i) {
        lib = (uintptr_t)findLibrary("libil2cpp.so");
        if (!lib) usleep(100000);
    }
    if (!lib) { LOGE("libil2cpp.so not found"); pthread_exit(nullptr); }
    LOGI("libil2cpp.so found: 0x%lx", (unsigned long)lib);
    ImGui::address = lib;

    for (int i = 0; i < 50; ++i) {
        IL2Cpp::Il2CppAttach();
        usleep(200000);
    }
    LOGI("il2cpp attach done");

    // FIX: Dumper — в фоне, не в главном потоке
    pthread_t dumper_tid;
    pthread_create(&dumper_tid, nullptr, dumper_thread, nullptr);

    auto addr = (void *)dlsym(RTLD_NEXT, "eglSwapBuffers");
    DobbyHook(addr, (void *)ImGui::hook_eglSwapBuffers,
              (void **)&ImGui::old_eglSwapBuffers);

    void *sym_input = DobbySymbolResolver(
        (sizeof(void *) == 8 ? "/system/lib64/libinput.so" : "/system/lib/libinput.so"),
        "_ZN7android13InputConsumer21initializeMotionEventEPNS_11MotionEventEPKNS_12InputMessageE");
    if (sym_input) {
        DobbyHook(sym_input, (void *)ImGui::myInput,
                  (void **)&ImGui::origInput);
    } else {
        LOGE("sym_input not found");
    }

    OBJECT_SCANNER::MainTick = nullptr;
    OBJECT_SCANNER::install();

    pthread_t tid;
    pthread_create(&tid, nullptr, tick_thread, nullptr);

    LOGI("imgui_go end");
    pthread_exit(nullptr);
    return nullptr;
}

#ifndef PREVIEW_BUILD
extern "C" JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM *vm, void *) {
    LOGI("JNI_OnLoad called, vm=%p", vm);
    VERSIONS::vm = vm;
    return JNI_VERSION_1_6;
}

__attribute__((constructor))
void lib_main() {
    pthread_t ptid;
    pthread_create(&ptid, NULL, imgui_go, NULL);
}
#endif
