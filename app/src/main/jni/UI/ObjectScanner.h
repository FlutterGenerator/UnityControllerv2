#include <cmath>
#include <algorithm>
#include <string>
#include <thread>
#include <future>
#include <unordered_set>

#include <vector>
#include <unordered_set>
#include <mutex>
#include <thread>
#include <memory>
#include <algorithm>
#include <functional>
#include <chrono>
#include <dlfcn.h>

#include "ThreadPool.h"
#include "MainThread.h"
#include "../Structs/include.h"

namespace OBJECT_SCANNER {
    bool scanning = false;
    bool HookStarted = false;
    bool EspScanning = true;
    bool AimbotScanning = true;
    bool PlayersScanning = true;
    bool force = false;
    int interval = 200; // FIX: было 50 — снижает нагрузку CPU
    int glHeight, glWidth;
    unsigned long hookCalls = 0;

    std::unordered_set<std::string> ClassSet;
    std::vector<std::string> ClassList = {"None"};
    std::vector<void *> CLists;
    std::vector<Structs::Transform *> EspObjects;
    std::vector<Structs::Transform *> AimbotObjects;
    std::vector<Structs::Transform *> PlayerObjects;
    const char *espclass = "null";
    const char *aimbotclass = "null";
    const char *playerclass = "null";
    Structs::Transform *AimBotMe = nullptr;
    Structs::Transform *playerlate = nullptr;
    Structs::Transform *Editor = nullptr;
    bool FilterClass = false;
    pthread_t scanner;
    IL2cpp::Class *MonoBehaviour;
    std::mutex dataMutex;

    bool find(std::string inputString, std::string text) {
        size_t found = inputString.find(text);
        return (found != std::string::npos);
    }

    std::shared_ptr<std::thread> previousThread;
    int workers = 5;
    int savedWorkers = -1;
    ThreadPool *threadPool = NULL;
    Structs::Transform *(*Scanner_Get_Object)(...);

    void (*MainTick)() = nullptr;

    void pin(void *obj) {
        static uint32_t (*gchandle_new)(void *, bool) = nullptr;
        if (!gchandle_new) {
            void *lib = dlopen("libil2cpp.so", RTLD_NOLOAD | RTLD_LAZY);
            if (lib) gchandle_new = (uint32_t (*)(void *, bool)) dlsym(lib, "il2cpp_gchandle_new");
        }
        static std::unordered_set<void *> pinned;
        if (gchandle_new && obj && pinned.insert(obj).second) gchandle_new(obj, false);
    }

    void addClass(const std::string &name) {
        if (name.empty() || name == "None") return;
        std::lock_guard<std::mutex> lk(dataMutex);
        if (ClassSet.count(name) == 0) {
            ClassSet.insert(name);
            ClassList.push_back(name);
        }
    }

    void handleData(IL2cpp::Class *thiz) {
        if (!thiz) return;
        IL2cpp::Class *clz = *(IL2cpp::Class **)thiz;
        if (!clz) return;
        const char *ObjectClass = clz->get_name();
        if (!ObjectClass) return;

        if (scanning) {
            bool add = false;
            if (ClassSet.count(ObjectClass) == 0) {
                if (!FilterClass) {
                    add = true;
                } else {
                    for (int i = 0; i < (int)clz->get_extends().size(); i++) {
                        if (find(clz->get_extends()[i], "Behaviour")) {
                            add = true;
                            break;
                        }
                    }
                }
            }
            if (add) addClass(ObjectClass);
        }

        Structs::Transform *obj = nullptr;
        if (EspScanning || AimbotScanning || PlayersScanning) {
            obj = Scanner_Get_Object(thiz);
        }
        if (!obj) return;

        if (EspScanning) {
            if (strcmp(ObjectClass, espclass) == 0) {
                auto checkObj = std::find(EspObjects.begin(), EspObjects.end(), obj);
                if (checkObj == EspObjects.end()) {
                    pin(obj);
                    EspObjects.push_back(obj);
                }
            }
            if (EspObjects.size() > 0) playerlate = EspObjects[0];
        }

        if (AimbotScanning) {
            if (strcmp(ObjectClass, aimbotclass) == 0) {
                auto checkObj = std::find(AimbotObjects.begin(), AimbotObjects.end(), obj);
                if (checkObj == AimbotObjects.end()) {
                    pin(obj);
                    AimbotObjects.push_back(obj);
                }
            }
        }

        if (PlayersScanning) {
            if (strcmp(ObjectClass, playerclass) == 0) {
                auto checkObj = std::find(PlayerObjects.begin(), PlayerObjects.end(), obj);
                if (checkObj == PlayerObjects.end()) {
                    pin(obj);
                    PlayerObjects.push_back(obj);
                }
            }
        }
    }

    Structs::Transform *Scanner(IL2cpp::Class *thiz) {
        hookCalls++;
        if (!HookStarted) return Scanner_Get_Object(thiz);
        if (!Scanner_Get_Object) return nullptr;

        static std::chrono::steady_clock::time_point lastScanTime;
        int iv = interval;
        if (iv < 100) iv = 100; // FIX: не ниже 100 мс
        const std::chrono::milliseconds minScanInterval(iv);

        std::chrono::steady_clock::time_point currentTime = std::chrono::steady_clock::now();
        if (currentTime - lastScanTime < minScanInterval) {
            return Scanner_Get_Object(thiz);
        }

        if (thiz) {
            std::lock_guard<std::recursive_mutex> guard(MAIN::lock);
            handleData(thiz);
        }
        lastScanTime = currentTime;

        return Scanner_Get_Object(thiz);
    }

    void (*Remove_Object)(...);

    void Remove(Structs::GameObject *thiz) {
        if (thiz != nullptr) {
            std::lock_guard<std::recursive_mutex> guard(MAIN::lock);
            IL2cpp::Class *c = *(IL2cpp::Class **)thiz;
            if (!c) { if (Remove_Object) Remove_Object(thiz); return; }
            std::string name = c->get_name();
            if (name == "GameObject") {
                Structs::Transform *t = thiz->get_transform();
                if (EspObjects.size() > 0 && EspScanning) {
                    EspObjects.erase(std::remove(EspObjects.begin(), EspObjects.end(), t), EspObjects.end());
                }
                if (AimbotObjects.size() > 0 && AimbotScanning) {
                    AimbotObjects.erase(std::remove(AimbotObjects.begin(), AimbotObjects.end(), t), AimbotObjects.end());
                }
                if (PlayerObjects.size() > 0 && PlayersScanning) {
                    PlayerObjects.erase(std::remove(PlayerObjects.begin(), PlayerObjects.end(), t), PlayerObjects.end());
                }
            }
        }
        if (Remove_Object) Remove_Object(thiz);
    }

    void *find_get_transform_by_class_name() {
        typedef void *(*ClassFromName_t)(void *, const char *, const char *);
        typedef void *(*ClassGetMethod_t)(void *, const char *, int);

        auto class_from_name = (ClassFromName_t)dlsym(RTLD_DEFAULT, "il2cpp_class_from_name");
        auto class_get_method = (ClassGetMethod_t)dlsym(RTLD_DEFAULT, "il2cpp_class_get_method_from_name");

        if (!class_from_name || !class_get_method) {
            LOGE("find_get_transform_by_class_name: missing symbols");
            return nullptr;
        }

        void *klass = class_from_name(nullptr, "UnityEngine", "Component");
        if (!klass) {
            LOGE("Component not found via class_from_name");
            return nullptr;
        }
        void *method_info = class_get_method(klass, "get_transform", 0);
        if (!method_info) {
            LOGE("get_transform not found on Component");
            return nullptr;
        }
        return *(void **)method_info;
    }

    void *scan_thread(void *) {
        void *offset = (void *)IL2Cpp::Il2CppGetMethodOffset("UnityEngine.CoreModule.dll", "UnityEngine", "Component", "get_transform", 0);
        if (offset && !IL2Cpp::IsStub(offset)) {
            hook(offset, (void *)Scanner, (void **)&Scanner_Get_Object);
            LOGI("get_transform hooked at %p", offset);
            HookStarted = true;
        } else {
            LOGE("Il2CppGetMethodOffset failed (offset=%p), trying class_from_name fallback...", offset);
            void *fallback = find_get_transform_by_class_name();
            if (fallback && !IL2Cpp::IsStub(fallback)) {
                hook(fallback, (void *)Scanner, (void **)&Scanner_Get_Object);
                LOGI("get_transform hooked via class_from_name at %p", fallback);
                HookStarted = true;
            } else {
                LOGE("get_transform fallback also failed: %p", fallback);
            }
        }

        void *destroy = (void *)IL2Cpp::Il2CppGetMethodOffset("UnityEngine.CoreModule.dll", "UnityEngine", "Object", "Destroy", 1);
        if (destroy && !IL2Cpp::IsStub(destroy)) {
            hook(destroy, (void *)Remove, (void **)&Remove_Object);
            LOGI("Destroy hooked at %p", destroy);
        } else {
            LOGE("Destroy offset invalid: %p", destroy);
        }

        pthread_exit(nullptr);
        return nullptr;
    }

    void install() {
        pthread_create(&scanner, nullptr, scan_thread, nullptr);
    }

    // Тяжёлый перебор классов — вызывать ТОЛЬКО в фоне, НЕ из startScan
    void scan_classes_from_il2cpp() {
        typedef void *(*DomainGet_t)();
        typedef void **(*DomainGetAssemblies_t)(void *, size_t *);
        typedef void *(*AssemblyGetImage_t)(void *);
        typedef size_t (*ImageGetClassCount_t)(void *);
        typedef void *(*ImageGetClass_t)(void *, size_t);
        typedef const char *(*ClassGetName_t)(void *);

        auto domain_get = (DomainGet_t)dlsym(RTLD_DEFAULT, "il2cpp_domain_get");
        auto domain_get_assemblies = (DomainGetAssemblies_t)dlsym(RTLD_DEFAULT, "il2cpp_domain_get_assemblies");
        auto assembly_get_image = (AssemblyGetImage_t)dlsym(RTLD_DEFAULT, "il2cpp_assembly_get_image");
        auto image_get_class_count = (ImageGetClassCount_t)dlsym(RTLD_DEFAULT, "il2cpp_image_get_class_count");
        auto image_get_class = (ImageGetClass_t)dlsym(RTLD_DEFAULT, "il2cpp_image_get_class");
        auto class_get_name = (ClassGetName_t)dlsym(RTLD_DEFAULT, "il2cpp_class_get_name");

        if (!domain_get || !domain_get_assemblies || !assembly_get_image || !image_get_class_count || !image_get_class || !class_get_name) {
            LOGE("scan_classes_from_il2cpp: missing il2cpp symbols");
            return;
        }
        auto domain = domain_get();
        if (!domain) return;
        size_t size = 0;
        void **assemblies = domain_get_assemblies(domain, &size);
        if (!assemblies || size == 0) {
            LOGI("scan_classes_from_il2cpp: no assemblies");
            return;
        }
        for (size_t i = 0; i < size; i++) {
            void *image = assembly_get_image(assemblies[i]);
            if (!image) continue;
            size_t count = image_get_class_count(image);
            for (size_t j = 0; j < count; j++) {
                void *klass = image_get_class(image, j);
                if (!klass) continue;
                const char *name = class_get_name(klass);
                if (name && name[0]) addClass(name);
            }
        }
        LOGI("scan_classes_from_il2cpp: total classes=%zu", ClassList.size());
    }

    void startScan() {
        scanning = true;
        if (interval < 100) interval = 100;
        std::lock_guard<std::mutex> lk(dataMutex);
        ClassList.clear();
        ClassSet.clear();

        // Только быстрый предзаполненный список — без тяжёлого перебора
        const char* known[] = {
            "Player", "Enemy", "Avatar", "Character", "LocalPlayer",
            "PlayerController", "FPSController", "Bot", "AI",
            "Camera", "Transform", "GameObject",
            "SkinnedMeshRenderer", "MeshRenderer"
        };
        for (const char* name : known) {
            ClassSet.insert(name);
            ClassList.push_back(name);
        }
        // scan_classes_from_il2cpp(); ← НЕ вызывать здесь, иначе ANR
    }
}
