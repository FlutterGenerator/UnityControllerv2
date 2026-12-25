#include "../Structs/include.h"

// Просмотр смещений: DLL -> класс -> методы и поля (только чтение)
namespace UI {
    class Offset {
    public:
        static void UI() {
            static DUMPER::Dumper *d = nullptr;
            static int dll = -1;
            static DUMPER::Class *cls = nullptr;

            if (d == nullptr) {
                // дамп большой, поэтому по кнопке
                if (!ImGui::Button("Load classes")) return;
                d = new DUMPER::Dumper(dlopen("libil2cpp.so", 4), true);
                for (int i = 0; i < (int) d->modules.size(); i++) {
                    if (d->modules[i]->name == "Assembly-CSharp.dll") dll = i;
                }
            }

            ImGui::Text("Images: %d", (int) d->modules.size());
            if (ImGui::BeginCombo("DLL", dll != -1 ? d->modules[dll]->name.c_str() : "-- Select --")) {
                for (int i = 0; i < (int) d->modules.size(); i++) {
                    ImGui::PushID(i);
                    if (ImGui::Selectable(d->modules[i]->name.c_str(), i == dll)) {
                        dll = i;
                        cls = nullptr;
                    }
                    ImGui::PopID();
                }
                ImGui::EndCombo();
            }
            if (dll == -1) return;

            if (ImGui::BeginCombo("Class", cls ? cls->name.c_str() : "-- Select --")) {
                for (auto *ns : d->modules[dll]->ns) {
                    for (auto *c : ns->Classes) {
                        ImGui::PushID(c);
                        std::string full = ns->name.empty() ? c->name : ns->name + "." + c->name;
                        if (ImGui::Selectable(full.c_str(), c == cls)) cls = c;
                        ImGui::PopID();
                    }
                }
                ImGui::EndCombo();
            }
            if (!cls) return;

            ImGui::BeginChild("Members", ImVec2(0, 500), true, ImGuiWindowFlags_HorizontalScrollbar);
            ImGui::Text("Methods (%d)", (int) cls->methods.size());
            for (auto *m : cls->methods) {
                ImGui::Text("%s  %s %s(%d)", m->offset.c_str(), m->type.c_str(), m->name.c_str(), (int) m->params.size());
            }
            ImGui::Separator();
            ImGui::Text("Fields (%d)", (int) cls->fields.size());
            for (auto *f : cls->fields) {
                ImGui::Text("%s  %s %s", f->offset.c_str(), f->type.c_str(), f->name.c_str());
            }
            ImGui::EndChild();
        }
    };
}
