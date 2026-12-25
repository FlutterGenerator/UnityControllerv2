#ifndef ESP_TESTER_H
#define ESP_TESTER_H
#include "../Structs/include.h"
#include <cmath>
#include <algorithm>
#include <string>

#define CREATE_COLOR(r, g, b, a) new float[4] {(float)r, (float)g, (float)b, (float)a};

namespace ESP_TESTER {
    static int itemsPerPage = 20;
    static int selectedPage = 0;
    static int checkedItem = -1;

    struct EspConfig {
        bool isEsp = false;
        bool line = false;
        bool box = false;
        bool name = false;
    } config;

    int32_t ToColor(float *col) {
        return ImGui::ColorConvertFloat4ToU32(*(ImVec4 *) (col));
    }

    float *EspAlive = CREATE_COLOR(255, 255, 255, 255);
    float espLineSize = 1.0;

    struct EspItem {
        Vector3 base, top;
        std::string name;
    };
    static std::vector<EspItem> items;
    static bool loading = false;
    static std::string espclassStorage = "null";

    void update() {
        items.clear();
        static int lastScene = 0;
        int scene = (int) (uintptr_t) Structs::SceneManager::getActiveScene();
        loading = !OBJECT_SCANNER::force && lastScene != 0 && scene != lastScene;
        lastScene = scene;
        if (loading) {
            UI::SelectedCam = NULL;
            OBJECT_SCANNER::EspObjects.clear();
            OBJECT_SCANNER::AimbotObjects.clear();
            OBJECT_SCANNER::PlayerObjects.clear();
            OBJECT_SCANNER::startScan();
            OBJECT_SCANNER::AimBotMe = NULL;
            OBJECT_SCANNER::playerlate = NULL;
            checkedItem = -1;
            selectedPage = 0;
            AIMBOT_TESTER::checkedItem = -1;
            AIMBOT_TESTER::checkedItem2 = -1;
            AIMBOT_TESTER::selectedPage = 0;
            AIMBOT_TESTER::selectedPage2 = 0;
            return;
        }
        if (!config.isEsp) return;
        Structs::Camera *camera = UI::getCam();
        if (!camera) return;
        auto &objects = OBJECT_SCANNER::EspObjects;
        for (size_t i = 0; i < objects.size();) {
            Structs::Transform *enemy = objects[i];
            if (!enemy || !enemy->alive()) {
                objects.erase(objects.begin() + i);
                continue;
            }
            i++;
            Vector3 pos = enemy->get_position();
            if (pos == Vector3::Zero()) continue;
            EspItem item;
            item.base = camera->WorldToScreenPoint(pos);
            if (item.base.Z < 1.f) continue;
            pos.Y += 1.7f;
            item.top = camera->WorldToScreenPoint(pos);
            if (config.name) item.name = enemy->get_name()->getString();
            items.push_back(item);
        }
    }

    void DrawESP(ImDrawList *draw, int glWidth, int glHeight) {
        if (loading) {
            draw->AddText(ImVec2(glWidth / 2.0f, glHeight / 1.2f), ToColor(EspAlive), "UnityGameController [Message] : Loading...");
            return;
        }
        if (!config.isEsp) return;
        for (auto &item : items) {
            float height = std::fabs(item.top.Y - item.base.Y);
            float width = height * 0.6f;
            float x = item.top.X;
            float y = glHeight - item.top.Y - 8;
            if (config.line) draw->AddLine(ImVec2(glWidth / 2.0f, 20), ImVec2(x, y), ToColor(EspAlive), espLineSize);
            if (config.box) draw->AddRect(ImVec2(x - width / 2, y), ImVec2(x + width / 2, y + height), ToColor(EspAlive), 1.4f);
            if (config.name) draw->AddText(ImVec2(x, y - 4), ToColor(EspAlive), item.name.c_str());
        }
    }
}

namespace UI {
    class EspTester {
    public:
        static void UI() {
            if (ImGui::BeginTabBar("Controls")) {
                if (ImGui::BeginTabItem("Classes")) {
                    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);

                    ImGui::Text("hook calls: %lu", OBJECT_SCANNER::hookCalls);

                    const char *preview = (OBJECT_SCANNER::espclass && strcmp(OBJECT_SCANNER::espclass, "null") != 0)
                                          ? OBJECT_SCANNER::espclass : "-- Select --";

                    if (ImGui::BeginCombo("Classes", preview)) {
                        std::lock_guard<std::mutex> lk(OBJECT_SCANNER::dataMutex);
                        for (int i = 0; i < (int)OBJECT_SCANNER::ClassList.size(); i++) {
                            bool selected = OBJECT_SCANNER::ClassList[i] == OBJECT_SCANNER::espclass;
                            if (ImGui::Selectable(OBJECT_SCANNER::ClassList[i].c_str(), selected)) {
                                OBJECT_SCANNER::EspObjects.clear();
                                OBJECT_SCANNER::playerlate = NULL;
                                ESP_TESTER::espclassStorage = OBJECT_SCANNER::ClassList[i];
                                OBJECT_SCANNER::espclass = ESP_TESTER::espclassStorage.c_str();
                            }
                            if (selected) ImGui::SetItemDefaultFocus();
                        }
                        ImGui::EndCombo();
                    }

                    ImGui::Text("Objects: %zu", OBJECT_SCANNER::EspObjects.size());
                    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
                    ImGui::Checkbox("Enable Esp", &ESP_TESTER::config.isEsp);
                    ImGui::Checkbox("Esp Line", &ESP_TESTER::config.line);
                    ImGui::Checkbox("Esp Box", &ESP_TESTER::config.box);
                    ImGui::Checkbox("Esp Name", &ESP_TESTER::config.name);
                    ImGui::PopStyleVar();
                    ImGui::PopStyleVar();
                    ImGui::EndTabItem();
                }

                if (ImGui::BeginTabItem("ESP Objects")) {
                    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
                    for (int i = 0; i < (int)OBJECT_SCANNER::EspObjects.size(); i++) {
                        if (OBJECT_SCANNER::EspObjects[i] == nullptr) continue;
                        Editor::Transform(OBJECT_SCANNER::EspObjects[i]).UI(i);
                    }
                    ImGui::PopStyleVar();
                    ImGui::EndTabItem();
                }
                ImGui::EndTabBar();
            }
        }
    };
}
#endif
