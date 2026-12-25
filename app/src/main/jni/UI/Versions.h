#ifndef VERSIONS_H
#define VERSIONS_H
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <dlfcn.h>
#include <jni.h>
#include "Includes/Logger.h"

namespace VERSIONS {
    static char app[64] = "waiting...";
    static char unity[64] = "waiting...";
    static std::atomic<bool> done{false};
    static JavaVM *vm = nullptr;

    struct MonoStr { void *klass; void *monitor; int32_t length; uint16_t chars[1]; };

    static JavaVM *getVM() {
        if (vm) return vm;
        void *lib = dlopen("libnativehelper.so", RTLD_LAZY);
        if (!lib) lib = dlopen("libart.so", RTLD_LAZY);
        if (lib) {
            typedef jint (*GetVMs_t)(JavaVM **, jsize, jsize *);
            auto fn = (GetVMs_t)dlsym(lib, "JNI_GetCreatedJavaVMs");
            if (fn) {
                JavaVM *vms[1];
                jsize n = 0;
                if (fn(vms, 1, &n) == JNI_OK && n > 0) {
                    vm = vms[0];
                    return vm;
                }
            }
        }
        return nullptr;
    }

    static JNIEnv *getEnv() {
        JavaVM *v = getVM();
        if (!v) return nullptr;
        JNIEnv *env = nullptr;
        jint r = v->GetEnv((void **) &env, JNI_VERSION_1_6);
        if (r == JNI_OK) return env;
        if (r == JNI_EDETACHED) {
            if (v->AttachCurrentThread(&env, nullptr) != JNI_OK) return nullptr;
            return env;
        }
        return nullptr;
    }

    static void read(void *(*resolve)(const char *), const char *name, char *out) {
        strcpy(out, "unknown");
        auto fn = resolve ? (MonoStr *(*)()) resolve(name) : nullptr;
        MonoStr *s = fn ? fn() : nullptr;
        if (!s) return;
        if (s->length <= 0 || s->length > 63) return;
        int n = s->length;
        for (int i = 0; i < n; i++) out[i] = s->chars[i] < 128 ? (char) s->chars[i] : '?';
        out[n] = 0;
    }

    static void readFromAndroid() {
        JNIEnv *env = getEnv();
        if (!env) return;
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

    static void readUnityFromAssets() {
        JNIEnv *env = getEnv();
        if (!env) return;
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

    static void fetch() {
        if (done) return;

        void *lib = dlopen("libil2cpp.so", RTLD_NOLOAD | RTLD_LAZY);
        auto resolve = lib ? (void *(*)(const char *)) dlsym(lib, "il2cpp_resolve_icall") : nullptr;
        if (resolve) {
            read(resolve, "UnityEngine.Application::get_version", app);
            read(resolve, "UnityEngine.Application::get_unityVersion", unity);
        }
        if (strcmp(app, "unknown") == 0 || strcmp(app, "waiting...") == 0) readFromAndroid();
        if (strcmp(unity, "unknown") == 0 || strcmp(unity, "waiting...") == 0) readUnityFromAssets();

        bool appOk = strcmp(app, "unknown") != 0 && strcmp(app, "waiting...") != 0;
        bool unityOk = strcmp(unity, "unknown") != 0 && strcmp(unity, "waiting...") != 0;
        if (appOk && unityOk) done = true;
    }
}
#endif
