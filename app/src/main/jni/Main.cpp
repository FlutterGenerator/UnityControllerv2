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
int newWidth(...) {
    return 1600;
}
int (*_OldHeight)(...);
int newHeight(...) {
    return 720;
}

void mainTick() {
    static std::chrono::steady_clock::time_point last;
    auto now = std::chrono::steady_clock::now();
    if (now - last < std::chrono::milliseconds(10)) return;
    last = now;
    static bool busy = false; // защита от повторного входа
    if (busy) return;
    busy = true;
    {
        std::lock_guard<std::recursive_mutex> guard(MAIN::lock);
        VERSIONS::fetch();
        MAIN::run();
        ESP_TESTER::update();
        AIMBOT_TESTER::DoAimBot();
        Editor::update();
        UI::Camera::update();
        UI::Scene::update();
        UI::UnityInfo::update();
    }
    busy = false;
}

void *imgui_go(void *) {
    sleep(10);
    IL2Cpp::Il2CppAttach();
    ImGui::address = findLibrary("libil2cpp.so");
    
    auto addr = (uintptr_t)dlsym(RTLD_NEXT, "eglSwapBuffers");
    DobbyHook((void *)addr, (void *)ImGui::hook_eglSwapBuffers, (void **)&ImGui::old_eglSwapBuffers);
    void *sym_input = DobbySymbolResolver((sizeof(void *) == 8 ? "/system/lib64/libinput.so" : "/system/lib/libinput.so"), ("_ZN7android13InputConsumer21initializeMotionEventEPNS_11MotionEventEPKNS_12InputMessageE"));
    if (NULL != sym_input) {
        DobbyHook((void *)sym_input, (void *)ImGui::myInput, (void **)&ImGui::origInput);
    }
    
    OBJECT_SCANNER::MainTick = mainTick;
    OBJECT_SCANNER::install();
    
    pthread_exit(nullptr);
    return nullptr;
}
#ifndef PREVIEW_BUILD
// вызывается при System.loadLibrary: запоминаем JavaVM
extern "C" JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM *vm, void *) {
    VERSIONS::vm = vm;
    return JNI_VERSION_1_6;
}

__attribute__((constructor))
void lib_main() {
    // Create a new thread so it does not block the main thread, means the game would not freeze
    pthread_t ptid;
    pthread_create(&ptid, NULL, imgui_go, NULL);
}
#endif
