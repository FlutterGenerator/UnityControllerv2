#ifndef UNITY_INFO_H
#define UNITY_INFO_H

#include <atomic>
#include <dlfcn.h>
#include "../Structs/include.h"

namespace UI {
    bool isStarted = false;
    static int speed = 1;
    int savedSpeed = 1;
    DUMPER::Dumper *d = NULL;

    class UnityInfo {
        static inline float timePlayed = 0;
        static inline std::atomic<bool> wanted{false};

        public:
            static void update() {
                if (!wanted.load()) return;
                wanted.store(false);
                try {
                    timePlayed = Structs::Time::get_realtimeSinceStartup();
                } catch (...) {
                    LOGE("UnityInfo::update failed");
                }
            }

            static void initDumper(void *il2cpp_addr) {
                if (d != NULL) return;
                void *il2cpp_handle = il2cpp_addr ? (void *)il2cpp_addr
                                                  : dlopen("libil2cpp.so", RTLD_NOLOAD | RTLD_LAZY);
                if (il2cpp_handle == NULL) {
                    LOGE("UnityInfo::initDumper: handle is NULL");
                    return;
                }
                d = new DUMPER::Dumper(il2cpp_handle);
                if (d == NULL) {
                    LOGE("UnityInfo::initDumper: allocation failed");
                    return;
                }
                LOGI("UnityInfo::initDumper: %zu modules", d->modules.size());
            }

            static void UI() {
                ImGuiIO& io = ImGui::GetIO();
                if (d == NULL) {
                    ImGui::Text("Engine Info: Dumper not initialized yet");
                    return;
                }
                ImGui::Text("Engine Info: (%s)", d->GetPackageName());
                ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
                ImGui::Text("\tName: Unity");
                ImGui::Text("\tVersion: %s", VERSIONS::unity);
                ImGui::Text("\tCurrent FPS: %.1f FPS", io.Framerate);
                wanted.store(true);
                ImGui::Text("\tTime Played: %f", timePlayed);
                ImGui::Text("\tSpeed: %dx", savedSpeed);
                ImGui::SliderInt("Set Speed", &speed, 0, 100);
                if (savedSpeed != speed) {
                    float scale = (float)speed;
                    MAIN::post([scale]() { Structs::Time::set_timeScale(scale); });
                    savedSpeed = speed;
                }
                ImGui::Text("Engine Functions: (%s)", d->GetPackageName());
                ImGui::Text("Generated Dump Of %zu Images", d->modules.size());
                if (d->modules.empty()) {
                    ImGui::Text("Dumper: 0 images (fallback: manual ClassList works)");
                }
                if (ImGui::Button("Save Dump")) {
                    d->GenDump();
                }
                ImGui::PopStyleVar();
            }
    };
}
#endif
