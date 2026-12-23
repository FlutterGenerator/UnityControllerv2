#ifndef VERSIONS_H
#define VERSIONS_H
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <dlfcn.h>
#include <jni.h>

// Версии игры и Unity. Берутся через internal call из libunity:
// он есть, даже если C#-метод вырезан из игры (stripping)
namespace VERSIONS {
    static char app[64] = "waiting...";
    static char unity[64] = "waiting...";
    static std::atomic<bool> done{false};
    static JavaVM *vm = nullptr; // заполняется в JNI_OnLoad

    struct MonoStr { void *klass; void *monitor; int32_t length; uint16_t chars[1]; };

    static void read(void *(*resolve)(const char *), const char *name, char *out) {
        strcpy(out, "unknown");
        auto fn = resolve ? (MonoStr *(*)()) resolve(name) : nullptr;
        MonoStr *s = fn ? fn() : nullptr;
        if (!s) return;
        int n = s->length < 63 ? s->length : 63;
        for (int i = 0; i < n; i++) out[i] = s->chars[i] < 128 ? (char) s->chars[i] : '?';
        out[n] = 0;
    }

    // versionName из APK (то же, что Application.version)
    static void readFromAndroid() {
        JNIEnv *env = nullptr;
        if (!vm || vm->GetEnv((void **) &env, JNI_VERSION_1_6) != JNI_OK) return;
        if (env->PushLocalFrame(16) != 0) return;
        auto failed = [env]() {
            if (!env->ExceptionCheck()) return false;
            env->ExceptionClear();
            return true;
        };
        do {
            jclass thread = env->FindClass("android/app/ActivityThread");
            if (failed() || !thread) break;
            jmethodID current = env->GetStaticMethodID(thread, "currentApplication", "()Landroid/app/Application;");
            if (failed() || !current) break;
            jobject context = env->CallStaticObjectMethod(thread, current);
            if (failed() || !context) break;
            jclass ctx = env->GetObjectClass(context);
            jobject manager = env->CallObjectMethod(context, env->GetMethodID(ctx, "getPackageManager", "()Landroid/content/pm/PackageManager;"));
            if (failed() || !manager) break;
            jobject package = env->CallObjectMethod(context, env->GetMethodID(ctx, "getPackageName", "()Ljava/lang/String;"));
            if (failed() || !package) break;
            jmethodID getInfo = env->GetMethodID(env->GetObjectClass(manager), "getPackageInfo", "(Ljava/lang/String;I)Landroid/content/pm/PackageInfo;");
            if (failed() || !getInfo) break;
            jobject info = env->CallObjectMethod(manager, getInfo, package, 0);
            if (failed() || !info) break;
            jfieldID field = env->GetFieldID(env->GetObjectClass(info), "versionName", "Ljava/lang/String;");
            if (failed() || !field) break;
            auto name = (jstring) env->GetObjectField(info, field);
            if (!name) break;
            const char *chars = env->GetStringUTFChars(name, nullptr);
            if (!chars) break;
            snprintf(app, sizeof(app), "%s", chars);
            env->ReleaseStringUTFChars(name, chars);
        } while (false);
        env->PopLocalFrame(nullptr);
    }

    // ищет строку вида 2022.3.62f2 или 6000.0.23f1
    static bool findVersion(const char *d, int len, char *out) {
        auto digits = [&](int &i) { int s = i; while (i < len && d[i] >= '0' && d[i] <= '9') i++; return i > s; };
        for (int start = 0; start < len; start++) {
            if (start > 0 && ((d[start - 1] >= '0' && d[start - 1] <= '9') || d[start - 1] == '.')) continue;
            int i = start;
            if (!digits(i) || i >= len || d[i++] != '.') continue;
            if (!digits(i) || i >= len || d[i++] != '.') continue;
            if (!digits(i) || i >= len || !d[i] || !strchr("abfpcx", d[i])) continue;
            i++;
            if (!digits(i) || i - start > 63) continue;
            memcpy(out, d + start, i - start);
            out[i - start] = 0;
            return true;
        }
        return false;
    }

    // запасной способ: версия записана в заголовке файлов данных внутри APK,
    // не зависит от internal call (в Unity 6 их имена и сигнатуры изменились)
    static void readUnityFromAssets() {
        JNIEnv *env = nullptr;
        if (!vm || vm->GetEnv((void **) &env, JNI_VERSION_1_6) != JNI_OK) return;
        if (env->PushLocalFrame(16) != 0) return;
        auto failed = [env]() {
            if (!env->ExceptionCheck()) return false;
            env->ExceptionClear();
            return true;
        };
        do {
            jclass thread = env->FindClass("android/app/ActivityThread");
            if (failed() || !thread) break;
            jobject context = env->CallStaticObjectMethod(thread, env->GetStaticMethodID(thread, "currentApplication", "()Landroid/app/Application;"));
            if (failed() || !context) break;
            jobject assets = env->CallObjectMethod(context, env->GetMethodID(env->GetObjectClass(context), "getAssets", "()Landroid/content/res/AssetManager;"));
            if (failed() || !assets) break;
            jmethodID open = env->GetMethodID(env->GetObjectClass(assets), "open", "(Ljava/lang/String;)Ljava/io/InputStream;");
            jbyteArray buffer = env->NewByteArray(4096);
            const char *files[] = {"bin/Data/globalgamemanagers", "bin/Data/data.unity3d"};
            for (const char *file : files) {
                jstring path = env->NewStringUTF(file);
                jobject stream = env->CallObjectMethod(assets, open, path);
                if (failed() || !stream) continue;
                jclass input = env->GetObjectClass(stream);
                int n = env->CallIntMethod(stream, env->GetMethodID(input, "read", "([B)I"), buffer);
                bool bad = failed();
                env->CallVoidMethod(stream, env->GetMethodID(input, "close", "()V"));
                failed();
                if (bad || n <= 0) continue;
                char data[4096];
                env->GetByteArrayRegion(buffer, 0, n, (jbyte *) data);
                if (findVersion(data, n, unity)) break;
            }
        } while (false);
        env->PopLocalFrame(nullptr);
    }

    // только из главного потока Unity
    static void fetch() {
        if (done) return;
        void *lib = dlopen("libil2cpp.so", RTLD_NOLOAD | RTLD_LAZY);
        auto resolve = lib ? (void *(*)(const char *)) dlsym(lib, "il2cpp_resolve_icall") : nullptr;
        read(resolve, "UnityEngine.Application::get_version", app);
        read(resolve, "UnityEngine.Application::get_unityVersion", unity);
        if (strcmp(app, "unknown") == 0) readFromAndroid();
        if (strcmp(unity, "unknown") == 0) readUnityFromAssets();
        done = true;
    }
}
#endif
