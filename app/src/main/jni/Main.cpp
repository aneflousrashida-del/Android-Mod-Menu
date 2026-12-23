#include <list>
#include <vector>
#include <cstring>
#include <pthread.h>
#include <thread>
#include <string>
#include <jni.h>
#include <unistd.h>
#include <fstream>
#include <iostream>
#include <dlfcn.h>
#include "Includes/Logger.h"
#include "Includes/obfuscate.h"
#include "Includes/Utils.hpp"
#include "Menu/Menu.hpp"
#include "Menu/Jni.hpp"
#include "Includes/Macros.h"

// --- إعدادات الزوم ---
bool zoomEnabled = false;
float zoomValue = 3.0f;

// مؤشرات دوال محرك Unity القياسية
void* (*il2cpp_resolve_icall)(const char* name);
void* (*il2cpp_domain_get)();
void* (*il2cpp_domain_assembly_open)(void* domain, const char* name);
void* (*il2cpp_assembly_get_image)(void* assembly);
void* (*il2cpp_class_from_name)(void* image, const char* namespaze, const char* name);
void* (*il2cpp_class_get_method_from_name)(void* klass, const char* name, int argsCount);

void* (*Camera_get_main)();
void (*Camera_set_orthographicSize)(void* camera, float value);

void InitUnityCamera() {
    if (Camera_get_main && Camera_set_orthographicSize) return;

    void* handle = dlopen(OBFUSCATE("libil2cpp.so"), RTLD_LAZY);
    if (!handle) return;

    il2cpp_resolve_icall = (void* (*)(const char*))dlsym(handle, OBFUSCATE("il2cpp_resolve_icall"));
    if (il2cpp_resolve_icall) {
        Camera_get_main = (void* (*)())il2cpp_resolve_icall(OBFUSCATE("UnityEngine.Camera::get_main()"));
        Camera_set_orthographicSize = (void (*)(void*, float))il2cpp_resolve_icall(OBFUSCATE("UnityEngine.Camera::set_orthographicSize(System.Single)"));
    }

    // كود الأمان المزدوج للبحث في كلاس الكاميرا مباشرة إذا لم تتوفر الدالة كـ icall
    if (!Camera_set_orthographicSize) {
        il2cpp_domain_get = (void* (*)())dlsym(handle, OBFUSCATE("il2cpp_domain_get"));
        il2cpp_domain_assembly_open = (void* (*)(void*, const char*))dlsym(handle, OBFUSCATE("il2cpp_domain_assembly_open"));
        il2cpp_assembly_get_image = (void* (*)(void*))dlsym(handle, OBFUSCATE("il2cpp_assembly_get_image"));
        il2cpp_class_from_name = (void* (*)(void*, const char*, const char*))dlsym(handle, OBFUSCATE("il2cpp_class_from_name"));
        il2cpp_class_get_method_from_name = (void* (*)(void*, const char*, int))dlsym(handle, OBFUSCATE("il2cpp_class_get_method_from_name"));

        if (il2cpp_domain_get && il2cpp_domain_assembly_open && il2cpp_assembly_get_image && il2cpp_class_from_name && il2cpp_class_get_method_from_name) {
            void* domain = il2cpp_domain_get();
            void* assembly = il2cpp_domain_assembly_open(domain, OBFUSCATE("UnityEngine.CoreModule"));
            if (assembly) {
                void* image = il2cpp_assembly_get_image(assembly);
                void* camClass = il2cpp_class_from_name(image, OBFUSCATE("UnityEngine"), OBFUSCATE("Camera"));
                if (camClass) {
                    if (!Camera_get_main) {
                        void* getMainMethod = il2cpp_class_get_method_from_name(camClass, OBFUSCATE("get_main"), 0);
                        if (getMainMethod) Camera_get_main = (void* (*)())(*(void**)getMainMethod);
                    }
                    void* setOrthoMethod = il2cpp_class_get_method_from_name(camClass, OBFUSCATE("set_orthographicSize"), 1);
                    if (setOrthoMethod) Camera_set_orthographicSize = (void (*)(void*, float))(*(void**)setOrthoMethod);
                }
            }
        }
    }
}

void UpdateZoom() {
    InitUnityCamera();
    if (Camera_get_main && Camera_set_orthographicSize) {
        void* mainCam = Camera_get_main();
        if (mainCam) {
            Camera_set_orthographicSize(mainCam, zoomEnabled ? zoomValue : 3.0f);
        }
    }
}

// --- عناصر القائمة العائمة (مخصصة للزوم فقط) ---
jobjectArray GetFeatureList(JNIEnv *env, jobject context) {
    jobjectArray ret;

    const char *features[] = {
            OBFUSCATE("Toggle_Enable Zoom"),
            OBFUSCATE("SeekBar_Zoom Level_3_15"),
    };

    int Total_Feature = (sizeof features / sizeof features[0]);
    ret = (jobjectArray)
            env->NewObjectArray(Total_Feature, env->FindClass(OBFUSCATE("java/lang/String")),
                                env->NewStringUTF(""));

    for (int i = 0; i < Total_Feature; i++)
        env->SetObjectArrayElement(ret, i, env->NewStringUTF(features[i]));

    return (ret);
}

// --- استقبال أوامر القائمة (مطابق لتعريف NepMods الأصلي) ---
void Changes(JNIEnv *env, jclass clazz, jobject obj, jint featNum, jstring featName, jint value, jlong Lvalue, jboolean boolean, jstring text) {
    switch (featNum) {
        case 0:
            zoomEnabled = boolean;
            if (!zoomEnabled) UpdateZoom(); // إعادة الرؤية لوضعها الطبيعي فوراً عند الإيقاف
            break;
        case 1:
            zoomValue = (float)value;
            break;
    }
}

#define targetLibName OBFUSCATE("libil2cpp.so")

ElfScanner g_il2cppELF;

// --- حلقة العمل في الخلفية لتثبيت الزوم ومنع اللعبة من إرجاعه ---
void *hack_thread(void *) {
    LOGI(OBFUSCATE("pthread created"));

    do {
        sleep(1);
        g_il2cppELF = ElfScanner::createWithPath(targetLibName);
    } while (!g_il2cppELF.isValid());

    LOGI(OBFUSCATE("%s has been loaded"), (const char *) targetLibName);
    sleep(3); // انتظار استقرار محرك Unity

    while (true) {
        if (zoomEnabled) {
            UpdateZoom();
        }
        usleep(50000); // تحديث كل 0.05 ثانية
    }

    return nullptr;
}

__attribute__((constructor))
void lib_main() {
    pthread_t ptid;
    pthread_create(&ptid, NULL, hack_thread, NULL);
}
