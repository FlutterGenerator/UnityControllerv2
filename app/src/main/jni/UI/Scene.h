#ifndef Scene_H
#define Scene_H

#include "../Structs/include.h"
namespace UI {
    class Scene {
        struct Item { std::string name; bool active; };
        static inline std::vector<Item> scenes;
        static inline bool wanted = false;

    public:
        // главный поток
        static void update() {
            if (!wanted) return;
            wanted = false;
            scenes.clear();
            void *lib = dlopen("libil2cpp.so", RTLD_NOLOAD | RTLD_LAZY);
            auto resolve = lib ? (void *(*)(const char *)) dlsym(lib, "il2cpp_resolve_icall") : nullptr;
            auto getName = resolve ? (VERSIONS::MonoStr *(*)(int)) resolve("UnityEngine.SceneManagement.Scene::GetNameInternal") : nullptr;
            // Scene - структура из одного int, возвращается в регистре
            int active = (int) (uintptr_t) Structs::SceneManager::getActiveScene();
            int count = Structs::SceneManager::get_sceneCount();
            for (int i = 0; i < count; i++) {
                int handle = (int) (uintptr_t) Structs::SceneManager::get_sceneAt(i);
                VERSIONS::MonoStr *s = getName ? getName(handle) : nullptr;
                std::string name;
                for (int c = 0; s && c < s->length; c++) name += s->chars[c] < 128 ? (char) s->chars[c] : '?';
                if (name.empty()) name = "Scene " + std::to_string(handle);
                scenes.push_back({name, handle == active});
            }
        }

        static void UI() {
            wanted = true;
            ImGui::Text("Scenes: %d", (int) scenes.size());
            for (auto &s : scenes) {
                ImGui::BulletText("%s%s", s.name.c_str(), s.active ? "  (active)" : "");
            }
        }
    };
}
#endif
