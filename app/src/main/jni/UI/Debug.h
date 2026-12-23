#pragma once

#include <vector>
#include <string>
#include "../ImGui/imgui.h"

namespace DEBUG {

    inline std::vector<std::string> logs;

    inline void window() {
        ImGui::Begin("Logs", nullptr);

        for (const auto & log : logs) {
            ImGui::Text("%s", log.c_str());
        }

        ImGui::End();
    }
}
