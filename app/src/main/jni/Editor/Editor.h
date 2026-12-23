#include <set>
#include <unordered_map>
#include "../UI/MainThread.h"

namespace Editor {
    struct TransformState {
        std::string name = "...";
        Vector3 euler;
    };
    static std::unordered_map<Structs::Transform *, TransformState> states;
    static std::set<Structs::Transform *> wanted;
    static std::unordered_map<Structs::Transform *, Vector3> frozen;

    // главный поток
    static void update() {
        for (auto *t : wanted) {
            if (!t->alive()) {
                states.erase(t);
                continue;
            }
            TransformState &s = states[t];
            s.name = t->get_name()->getString();
            s.euler = Quaternion::ToEuler(t->get_rotation());
        }
        wanted.clear();
        for (auto it = frozen.begin(); it != frozen.end();) {
            if (!it->first->alive()) {
                it = frozen.erase(it);
                continue;
            }
            it->first->set_position(it->second);
            ++it;
        }
    }

    static void onTransform(Structs::Transform *t, std::function<void(Structs::Transform *)> action) {
        MAIN::post([t, action]() {
            if (t->alive()) action(t);
        });
    }

    class Transform {
        Structs::Transform *obj;

        // axis: 0 вправо, 1 вверх, 2 вперёд
        void move(int axis, float sign) {
            onTransform(obj, [axis, sign](Structs::Transform *t) {
                Vector3 dir = axis == 0 ? t->get_right() : axis == 1 ? t->get_up() : t->get_forward();
                Vector3 pos = sign > 0 ? t->get_position() + dir : t->get_position() - dir;
                t->set_position(pos);
                auto f = frozen.find(t);
                if (f != frozen.end()) f->second = pos;
            });
        }

        void scale(float sign) {
            onTransform(obj, [sign](Structs::Transform *t) {
                t->set_scale(t->get_scale() + Vector3(sign, sign, sign));
            });
        }

    public:
        Transform(Structs::Transform *t) : obj(t) {}

        void UI(int i) {
            if (!obj) return;
            wanted.insert(obj);
            TransformState &s = states[obj];
            ImGui::PushID(i);
            ImGui::Text("%s", s.name.c_str());

            ImGui::Text("Move");
            if (ImGui::Button("Left")) move(0, -1);
            ImGui::SameLine();
            if (ImGui::Button("Right")) move(0, 1);
            ImGui::SameLine();
            if (ImGui::Button("Back")) move(2, -1);
            ImGui::SameLine();
            if (ImGui::Button("Forward")) move(2, 1);
            ImGui::SameLine();
            if (ImGui::Button("Up")) move(1, 1);
            ImGui::SameLine();
            if (ImGui::Button("Down")) move(1, -1);

            float rot[3] = {s.euler.X, s.euler.Y, s.euler.Z};
            if (ImGui::DragFloat3("Rotation", rot, 0.1f)) {
                Vector3 euler(rot[0], rot[1], rot[2]);
                s.euler = euler;
                onTransform(obj, [euler](Structs::Transform *t) {
                    t->set_rotation(Quaternion::FromEuler(euler));
                });
            }

            ImGui::Text("Scale");
            if (ImGui::Button("+")) scale(1);
            ImGui::SameLine();
            if (ImGui::Button("-")) scale(-1);

            bool isFrozen = frozen.count(obj) > 0;
            if (ImGui::Checkbox("Freeze", &isFrozen)) {
                if (isFrozen) {
                    onTransform(obj, [](Structs::Transform *t) { frozen[t] = t->get_position(); });
                } else {
                    frozen.erase(obj);
                }
            }
            ImGui::PopID();
        }
    };
}
