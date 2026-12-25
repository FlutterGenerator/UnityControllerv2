#ifndef GAME_INFO_H
#define GAME_INFO_H

#include <dlfcn.h>
#include "../Structs/include.h"

namespace UI {
    class GameInfo {
        public:
            static void UI() {
                bool prevScan = OBJECT_SCANNER::scanning;
                ImGui::Checkbox("Scan", &OBJECT_SCANNER::scanning);
                if (!prevScan && OBJECT_SCANNER::scanning) {
                    OBJECT_SCANNER::startScan();
                }
                if (OBJECT_SCANNER::scanning) {
                    if (!OBJECT_SCANNER::HookStarted) {
                        ImGui::Text("Waiting for scanner install...");
                    } else {
                        ImGui::Text("Scanning (Transform)....");
                    }
                }

                ImGui::Checkbox("Force Scan", &OBJECT_SCANNER::force);
                ImGui::SameLine();
                ImGui::Checkbox("Filter Classes", &OBJECT_SCANNER::FilterClass);

                ImGui::SliderInt("Threads", &OBJECT_SCANNER::workers, 0, 10);
                ImGui::SliderInt("Interval/Ms", &OBJECT_SCANNER::interval, 50, 100);
                if (OBJECT_SCANNER::interval < 50) OBJECT_SCANNER::interval = 50;

                ImGui::Text("Increase Interval if its crashing on Loading/Lobby");
                ImGui::Text("If You Decrease Interval, it will put more load, but Scanning will be fast,\n if You Increase it, Load will be less, and Scanning will be slow.");

                ImGui::Text("Game Info: ");
                ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);

                ImGui::Text("\tVersion: %s", VERSIONS::app);
                ImGui::Text("\tUnity Version: %s", VERSIONS::unity);

                ImGui::BeginChild("ScrollableRegion",
                    ImVec2(ImGui::GetContentRegionAvail().x * 0.9f,
                           ImGui::GetContentRegionAvail().y * 0.9f),
                    false, ImGuiWindowFlags_HorizontalScrollbar);

                static DUMPER::Dumper *d = NULL;
                if (d == NULL) {
                    void *il2cpp_handle = dlopen("libil2cpp.so", RTLD_LAZY);
                    if (il2cpp_handle) {
                        d = new DUMPER::Dumper(il2cpp_handle);
                    }
                }
                if (d != nullptr) {
                    ImGui::Text("\tData Path: %s",
                        (std::string("/storage/emulated/0/Android/data/") +
                         d->GetPackageName() +
                         std::string("/files")).c_str());
                } else {
                    ImGui::Text("\tData Path: (dumper not initialized)");
                }

                ImGui::EndChild();
                ImGui::PopStyleVar();
            }
    };
}
#endif
