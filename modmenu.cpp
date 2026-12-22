#include <jni.h>
#include <android/log.h>
#include <dlfcn.h>
#include <link.h>
#include <unistd.h>
#include <EGL/egl.h>
#include <GLES3/gl3.h>

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "imgui.h"
#include "imgui_impl_opengl3.h"

#define LOG_TAG "NativeMod"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

namespace Mod {

constexpr uintptr_t InitBase                     = 0xA342EFC;
constexpr uintptr_t CurrentMatch                 = 0x50;
constexpr uintptr_t LocalPlayer                  = 0x94;
constexpr uintptr_t CameraControllerManager      = 0x74;
constexpr uintptr_t DictionaryEntities           = 0x68;

constexpr uintptr_t Player_IsDead                = 0x50;
constexpr uintptr_t Player_Speed                 = 0x3BC;
constexpr uintptr_t Player_AimRotation           = 0x440;
constexpr uintptr_t Player_Weapon                = 0x434;
constexpr uintptr_t Player_TeamModeID            = 0x2D4;
constexpr uintptr_t Player_Name                  = 0x320;
constexpr uintptr_t Player_Attributes            = 0x500;
constexpr uintptr_t Player_UniqueID              = 0x3C;
constexpr uintptr_t MainCameraTransform          = 0x28C;
constexpr uintptr_t FollowCamera                 = 0x494;

constexpr uintptr_t BoneHead                     = 0x49C;
constexpr uintptr_t BoneNeck                     = 0x4A4;
constexpr uintptr_t BoneChest                    = 0x4A8;
constexpr uintptr_t BonePelvis                   = 0x4B4;
constexpr uintptr_t BoneRightHand                = 0x498;
constexpr uintptr_t BoneLeftHand                 = 0x4C8;

struct Vec3 { float x, y, z; };

struct FeatureFlags {
    std::atomic<bool> aimbot{false};
    std::atomic<bool> esp{false};
    std::atomic<bool> noRecoil{false};
    std::atomic<bool> speedHack{false};
    std::atomic<bool> wallhack{false};
    std::atomic<bool> menuOpen{true};
};

FeatureFlags flags;

struct Settings {
    std::atomic<float> fov{120.0f};
    std::atomic<float> smooth{5.0f};
    std::atomic<float> maxDistance{150.0f};
    std::atomic<float> speedValue{1.5f};
    std::atomic<int> targetBone{0};
};

Settings cfg;

struct Il2CppDomain;
struct Il2CppAssembly;
struct Il2CppImage;
struct Il2CppClass;
struct Il2CppMethod;

using DomainGet = Il2CppDomain* (*)();
using DomainGetAssemblies = const Il2CppAssembly** (*)(Il2CppDomain*, size_t*);
using AssemblyGetImage = const Il2CppImage* (*)(const Il2CppAssembly*);
using ClassFromName = Il2CppClass* (*)(const Il2CppImage*, const char*, const char*);
using ClassGetMethodFromName = const Il2CppMethod* (*)(Il2CppClass*, const char*, int);
using ResolveIcall = void* (*)(const char*);

struct Runtime {
    void* il2cppHandle = nullptr;
    void* eglHandle = nullptr;
    Il2CppDomain* domain = nullptr;
    DomainGet getDomain = nullptr;
    DomainGetAssemblies getAssemblies = nullptr;
    AssemblyGetImage getImage = nullptr;
    ClassFromName classFromName = nullptr;
    ClassGetMethodFromName getMethod = nullptr;
    ResolveIcall resolveIcall = nullptr;
    void* eglSwapBuffers = nullptr;
    std::atomic<bool> initialized{false};
    std::atomic<bool> running{true};
    std::mutex mutex;
};

Runtime rt;

template<typename T>
T resolveSym(void* handle, const char* name) {
    return handle ? reinterpret_cast<T>(dlsym(handle, name)) : nullptr;
}

template<typename T>
bool readField(uintptr_t obj, uintptr_t off, T& out) {
    if (!obj || !off) return false;
    std::memcpy(&out, reinterpret_cast<const void*>(obj + off), sizeof(T));
    return true;
}

template<typename T>
bool writeField(uintptr_t obj, uintptr_t off, const T& val) {
    if (!obj || !off) return false;
    std::memcpy(reinterpret_cast<void*>(obj + off), &val, sizeof(T));
    return true;
}

uintptr_t findBase(const char* name) {
    struct Data { const char* name; uintptr_t base; };
    Data d{name, 0};
    dl_iterate_phdr([](dl_phdr_info* info, size_t, void* ctx) -> int {
        auto* d = static_cast<Data*>(ctx);
        if (info->dlpi_name && std::strstr(info->dlpi_name, d->name)) {
            d->base = static_cast<uintptr_t>(info->dlpi_addr);
            return 1;
        }
        return 0;
    }, &d);
    return d.base;
}

uintptr_t getMatchGameBase() {
    uintptr_t il2cppBase = findBase("libil2cpp.so");
    if (!il2cppBase) return 0;
    return il2cppBase + InitBase;
}

uintptr_t getCurrentMatch() {
    uintptr_t mg = getMatchGameBase();
    if (!mg) return 0;
    uintptr_t match = 0;
    readField(mg, CurrentMatch, match);
    return match;
}

uintptr_t getLocalPlayer() {
    uintptr_t match = getCurrentMatch();
    if (!match) return 0;
    uintptr_t lp = 0;
    readField(match, LocalPlayer, lp);
    return lp;
}

void updateAimbot() {
    if (!flags.aimbot.load()) return;
    uintptr_t lp = getLocalPlayer();
    if (!lp) return;

    Vec3 cur{};
    readField(lp, Player_AimRotation, cur);
    // placeholder aim logic - needs entity iteration
    (void)cur;
}

void updateSpeedHack() {
    if (!flags.speedHack.load()) return;
    uintptr_t lp = getLocalPlayer();
    if (!lp) return;
    float sp = cfg.speedValue.load();
    writeField(lp, Player_Speed, sp);
}

void updateNoRecoil() {
    if (!flags.noRecoil.load()) return;
    uintptr_t lp = getLocalPlayer();
    if (!lp) return;
    uintptr_t weapon = 0;
    readField(lp, Player_Weapon, weapon);
    if (!weapon) return;
    float zero = 0.0f;
    writeField(weapon, 0x3B0, zero);
}

void initialize() {
    while (rt.running.load()) {
        if (!rt.il2cppHandle) {
            rt.il2cppHandle = dlopen("libil2cpp.so", RTLD_NOW | RTLD_LOCAL);
        }
        if (!rt.eglHandle) {
            rt.eglHandle = dlopen("libEGL.so", RTLD_NOW | RTLD_LOCAL);
        }
        if (rt.il2cppHandle && rt.eglHandle) {
            rt.getDomain = resolveSym<DomainGet>(rt.il2cppHandle, "il2cpp_domain_get");
            rt.getAssemblies = resolveSym<DomainGetAssemblies>(rt.il2cppHandle, "il2cpp_domain_get_assemblies");
            rt.getImage = resolveSym<AssemblyGetImage>(rt.il2cppHandle, "il2cpp_assembly_get_image");
            rt.classFromName = resolveSym<ClassFromName>(rt.il2cppHandle, "il2cpp_class_from_name");
            rt.getMethod = resolveSym<ClassGetMethodFromName>(rt.il2cppHandle, "il2cpp_class_get_method_from_name");
            rt.resolveIcall = resolveSym<ResolveIcall>(rt.il2cppHandle, "il2cpp_resolve_icall");
            rt.eglSwapBuffers = dlsym(rt.eglHandle, "eglSwapBuffers");
            rt.initialized.store(true);
            break;
        }
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }

    while (rt.running.load()) {
        updateAimbot();
        updateSpeedHack();
        updateNoRecoil();
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }
}

} // namespace Mod

extern "C" JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM* vm, void*) {
    JNIEnv* env = nullptr;
    if (vm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) != JNI_OK) {
        return JNI_ERR;
    }
    std::thread(Mod::initialize).detach();
    LOGI("JNI_OnLoad");
    return JNI_VERSION_1_6;
}

extern "C" JNIEXPORT void JNICALL
Java_com_mod_NativeBridge_setAimbot(JNIEnv*, jclass, jboolean v) { Mod::flags.aimbot = v == JNI_TRUE; }
extern "C" JNIEXPORT void JNICALL
Java_com_mod_NativeBridge_setEsp(JNIEnv*, jclass, jboolean v) { Mod::flags.esp = v == JNI_TRUE; }
extern "C" JNIEXPORT void JNICALL
Java_com_mod_NativeBridge_setNoRecoil(JNIEnv*, jclass, jboolean v) { Mod::flags.noRecoil = v == JNI_TRUE; }
extern "C" JNIEXPORT void JNICALL
Java_com_mod_NativeBridge_setSpeed(JNIEnv*, jclass, jboolean v) { Mod::flags.speedHack = v == JNI_TRUE; }
