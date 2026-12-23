#include "../Structs/include.h"
namespace UI {
    Structs::Camera *SelectedCam = NULL;

    // только из главного потока
    Structs::Camera * getCam() {
        if(SelectedCam && !SelectedCam->alive()) SelectedCam = NULL;
        return SelectedCam ? SelectedCam : Structs::Camera::get_main();
    }

    class Camera {
        static inline std::vector<Structs::Camera *> cams;
        static inline Structs::Camera *current = nullptr;
        static inline Structs::Transform *transform = nullptr;
        static inline float nearPlane = 0, farPlane = 0, fov = 0;
        static inline bool wanted = false;
        static inline std::vector<std::string> names;
        static inline bool ortho = false;
        static inline float orthoSize = 0;

        // internal call из libunity: есть, даже если C#-свойство вырезано
        template<typename T> static T icall(const char *name) {
            static void *(*resolve)(const char *) = nullptr;
            if (!resolve) {
                void *lib = dlopen("libil2cpp.so", RTLD_NOLOAD | RTLD_LAZY);
                if (lib) resolve = (void *(*)(const char *)) dlsym(lib, "il2cpp_resolve_icall");
            }
            return resolve ? (T) resolve(name) : nullptr;
        }

        static void findCameras() {
            static void *(*arrayNew)(void *, size_t) = nullptr;
            if (!arrayNew) {
                void *lib = dlopen("libil2cpp.so", RTLD_NOLOAD | RTLD_LAZY);
                if (lib) arrayNew = (void *(*)(void *, size_t)) dlsym(lib, "il2cpp_array_new");
            }
            auto getCount = icall<int (*)()>("UnityEngine.Camera::GetAllCamerasCount");
            auto fill = icall<int (*)(void *)>("UnityEngine.Camera::GetAllCamerasImpl");
            void *klass = IL2Cpp::Il2CppGetClassType("UnityEngine.CoreModule.dll", "UnityEngine", "Camera");
            cams.clear();
            names.clear();
            int count = getCount ? getCount() : 0;
            if (count <= 0 || !fill || !arrayNew || !klass) return;
            auto *all = (Array<Structs::Camera *> *) arrayNew(klass, count);
            int got = fill(all);
            for (int i = 0; i < got && i < count; i++) {
                Structs::Camera *c = (*all)[i];
                OBJECT_SCANNER::pin(c);
                cams.push_back(c);
                std::string name = c->get_name()->getString();
                names.push_back(name.empty() ? "Camera " + std::to_string(i) : name);
            }
        }

        static void onCamera(std::function<void(Structs::Camera *)> action) {
            Structs::Camera *cam = current;
            MAIN::post([cam, action]() {
                if (cam && cam->alive()) action(cam);
            });
        }

    public:
        // главный поток
        static void update() {
            if (!wanted) return;
            wanted = false;
            findCameras();
            current = getCam();
            if (!current) {
                transform = nullptr;
                return;
            }
            OBJECT_SCANNER::pin(current);
            transform = current->get_transform();
            OBJECT_SCANNER::pin(transform);
            nearPlane = read("UnityEngine.Camera::get_nearClipPlane");
            farPlane = read("UnityEngine.Camera::get_farClipPlane");
            fov = read("UnityEngine.Camera::get_fieldOfView");
            auto isOrtho = icall<bool (*)(void *)>("UnityEngine.Camera::get_orthographic");
            ortho = isOrtho && isOrtho(current);
            orthoSize = ortho ? read("UnityEngine.Camera::get_orthographicSize") : 0;
        }

        static float read(const char *name) {
            auto get = icall<float (*)(void *)>(name);
            return get ? get(current) : 0;
        }

        static void write(const char *name, float value) {
            onCamera([name, value](Structs::Camera *c) {
                auto set = icall<void (*)(void *, float)>(name);
                if (set) set(c, value);
            });
        }

        static void UI() {
            wanted = true;
            ImGui::Text("Total Camera: %d", (int) cams.size());
            std::string selected = "-- Select Camera --";
            for (int i = 0; i < (int) cams.size(); i++) {
                if (cams[i] == current) selected = names[i];
            }
            if (ImGui::BeginCombo("Camera List", selected.c_str())) {
                for (int i = 0; i < (int) cams.size(); i++) {
                    ImGui::PushID(i);
                    if (ImGui::Selectable(names[i].c_str(), cams[i] == current)) {
                        SelectedCam = cams[i];
                    }
                    ImGui::PopID();
                }
                ImGui::EndCombo();
            }
            if (!current) {
                ImGui::Text("No Camera");
                return;
            }
            Editor::Transform(transform).UI(0);

            if (ImGui::DragFloat("Near Clip Plane", &nearPlane, 0.1f)) write("UnityEngine.Camera::set_nearClipPlane", nearPlane);
            if (ImGui::DragFloat("Far Clip Plane", &farPlane, 1)) write("UnityEngine.Camera::set_farClipPlane", farPlane);
            if (ortho) {
                // 2D-камера: приближение задаётся размером, FOV не действует
                if (ImGui::DragFloat("Zoom (Ortho Size)", &orthoSize, 0.1f, 0.1f, 100.0f)) write("UnityEngine.Camera::set_orthographicSize", orthoSize);
            } else {
                if (ImGui::DragFloat("FOV", &fov, 1, 1, 179)) write("UnityEngine.Camera::set_fieldOfView", fov);
            }
        }
    };
}
