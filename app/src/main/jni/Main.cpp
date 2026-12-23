#include <list>
#include <vector>
#include <cstring>
#include <pthread.h>
#include <thread>
#include <string>
#include <jni.h>
#include <unistd.h>
#include <dlfcn.h>
#include "Includes/Logger.h"
#include "Includes/obfuscate.h"
#include "Menu/Menu.hpp"
#include "Menu/Jni.hpp"

// --- إعدادات الزوم ---
bool zoomEnabled = false;
float zoomValue = 3.0f;

// مؤشرات دوال محرك Unity القياسية
void* (*il2cpp_resolve_icall)(const char* name);
void* (*il2cpp_thread_attach)(void* domain);
void* (*il2cpp_domain_get)();

void* (*Camera_get_main)();
void (*Camera_set_orthographicSize)(void* camera, float value);

void InitUnityCamera() {
    if (Camera_get_main && Camera_set_orthographicSize) return;

    void* handle = dlopen(OBFUSCATE("libil2cpp.so"), RTLD_LAZY);
    if (!handle) return;

    il2cpp_domain_get = (void* (*)())dlsym(handle, OBFUSCATE("il2cpp_domain_get"));
    il2cpp_thread_attach = (void* (*)(void*))dlsym(handle, OBFUSCATE("il2cpp_thread_attach"));
    il2cpp_resolve_icall = (void* (*)(const char*))dlsym(handle, OBFUSCATE("il2cpp_resolve_icall"));

    if (il2cpp_resolve_icall) {
        Camera_get_main = (void* (*)())il2cpp_resolve_icall(OBFUSCATE("UnityEngine.Camera::get_main()"));
        Camera_set_orthographicSize = (void (*)(void*, float))il2cpp_resolve_icall(OBFUSCATE("UnityEngine.Camera::set_orthographicSize(System.Single)"));
    }
}

void UpdateZoom() {
    InitUnityCamera();
    if (Camera_get_main && Camera_set_orthographicSize) {
        // ربط الخيط بذاكرة Unity لتجنب الانهيار
        if (il2cpp_domain_get && il2cpp_thread_attach) {
            void* domain = il2cpp_domain_get();
            if (domain) il2cpp_thread_attach(domain);
        }
        void* mainCam = Camera_get_main();
        if (mainCam) {
            Camera_set_orthographicSize(mainCam, zoomEnabled ? zoomValue : 3.0f);
        }
    }
}

// --- عناصر القائمة العائمة ---
jobjectArray GetFeatureList(JNIEnv *env, jobject context) {
    jobjectArray ret;
    const char *features[] = {
            OBFUSCATE("Toggle_Enable Zoom"),
            OBFUSCATE("SeekBar_Zoom Level_3_15"),
    };

    int Total_Feature = (sizeof features / sizeof features[0]);
    ret = (jobjectArray) env->NewObjectArray(Total_Feature, env->FindClass(OBFUSCATE("java/lang/String")), env->NewStringUTF(""));

    for (int i = 0; i < Total_Feature; i++)
        env->SetObjectArrayElement(ret, i, env->NewStringUTF(features[i]));

    return ret;
}

// --- استقبال أوامر القائمة ---
void Changes(JNIEnv *env, jclass clazz, jobject obj, jint featNum, jstring featName, jint value, jlong Lvalue, jboolean boolean, jstring text) {
    switch (featNum) {
        case 0:
            zoomEnabled = boolean;
            if (!zoomEnabled) UpdateZoom();
            break;
        case 1:
            zoomValue = (float)value;
            break;
    }
}

// --- حلقة العمل الآمنة ---
void *hack_thread(void *) {
    while (dlopen(OBFUSCATE("libil2cpp.so"), RTLD_NOLOAD) == nullptr) {
        sleep(1);
    }

    sleep(5); // انتظار استقرار اللعبة

    while (true) {
        if (zoomEnabled) {
            UpdateZoom();
        }
        usleep(50000);
    }
    return nullptr;
}

__attribute__((constructor))
void lib_main() {
    pthread_t ptid;
    pthread_create(&ptid, NULL, hack_thread, NULL);
}
