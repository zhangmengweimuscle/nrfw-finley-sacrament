#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>

#include "MinHook.h"

// ============================================================================
// Finley in Sacrament (Open Beta 37081)
//
// The playtest turns Finley into the weekly/daily RareItemMerchant activity
// with seven roaming spots. This runtime mod:
//   * blocks the roaming-location selection and reactivation calls;
//   * inactivates a roaming Finley that was already selected in an old save;
//   * spawns the original npcFinleyVendor next to his Sacrament shop.
//
// All game types/methods are resolved dynamically through the exported IL2CPP
// API. No game RVA is baked into this source.
// ============================================================================

namespace {

constexpr const char* kModName = "Finley in Sacrament";
constexpr const char* kModVersion = "0.1.0";

constexpr int64_t kFinleyInteractionStatesEventGuid = 724335397080879778LL;
constexpr int64_t kOpenedCellDoorMask = 1LL << 13;
constexpr int64_t kFinleyVendorNpcGuidFallback = 4321763088124914143LL;
constexpr int64_t kFinleyActivityGuids[7] = {
    376548066159491217LL,   // Coast Tower Cellar
    2771703649680397047LL,  // Hollow Tower
    2898907770652621118LL,  // Tree Stump Vista
    4426893602374120126LL,  // River West
    1289118062804936934LL,  // Prison Cells Top
    3160368793083571026LL,  // West Dam
    2267560322600029653LL,  // Water Room B Pipe
};

struct Il2CppDomain;
struct Il2CppAssembly;
struct Il2CppImage;
struct Il2CppClass;
struct Il2CppObject;
struct Il2CppType;
struct Il2CppThread;
struct MethodInfo;
struct FieldInfo;

using FnDomainGet = Il2CppDomain* (*)();
using FnDomainGetAssemblies = const Il2CppAssembly** (*)(const Il2CppDomain*, size_t*);
using FnAssemblyGetImage = const Il2CppImage* (*)(const Il2CppAssembly*);
using FnImageGetName = const char* (*)(const Il2CppImage*);
using FnThreadAttach = Il2CppThread* (*)(Il2CppDomain*);
using FnClassFromName = Il2CppClass* (*)(const Il2CppImage*, const char*, const char*);
using FnClassFromType = Il2CppClass* (*)(const Il2CppType*);
using FnClassGetMethods = const MethodInfo* (*)(Il2CppClass*, void**);
using FnClassGetFieldFromName = FieldInfo* (*)(Il2CppClass*, const char*);
using FnFieldGetOffset = size_t (*)(FieldInfo*);
using FnMethodGetName = const char* (*)(const MethodInfo*);
using FnMethodGetParamCount = uint32_t (*)(const MethodInfo*);
using FnMethodGetParam = const Il2CppType* (*)(const MethodInfo*, uint32_t);
using FnClassGetName = const char* (*)(Il2CppClass*);
using FnRuntimeInvoke = Il2CppObject* (*)(const MethodInfo*, void*, void**, Il2CppObject**);
using FnObjectUnbox = void* (*)(Il2CppObject*);
using FnObjectGetClass = Il2CppClass* (*)(Il2CppObject*);
using FnClassGetType = const Il2CppType* (*)(Il2CppClass*);
using FnTypeGetObject = Il2CppObject* (*)(const Il2CppType*);

struct Api {
    FnDomainGet domain_get = nullptr;
    FnDomainGetAssemblies domain_get_assemblies = nullptr;
    FnAssemblyGetImage assembly_get_image = nullptr;
    FnImageGetName image_get_name = nullptr;
    FnThreadAttach thread_attach = nullptr;
    FnClassFromName class_from_name = nullptr;
    FnClassFromType class_from_type = nullptr;
    FnClassGetMethods class_get_methods = nullptr;
    FnClassGetFieldFromName class_get_field_from_name = nullptr;
    FnFieldGetOffset field_get_offset = nullptr;
    FnMethodGetName method_get_name = nullptr;
    FnMethodGetParamCount method_get_param_count = nullptr;
    FnMethodGetParam method_get_param = nullptr;
    FnClassGetName class_get_name = nullptr;
    FnRuntimeInvoke runtime_invoke = nullptr;
    FnObjectUnbox object_unbox = nullptr;
    FnObjectGetClass object_get_class = nullptr;
    FnClassGetType class_get_type = nullptr;
    FnTypeGetObject type_get_object = nullptr;
};

struct Config {
    int enabled = 1;
    int spawnWithoutRescue = 0;
    int cleanupRemote = 1;
    int verbose = 0;
    int autoTest = 0;
    int autoQuitSeconds = 75;
    int testOnly = 0;
    int spawnDelayTicks = 20;
    float x = 266.83f;
    float y = 67.02f;
    float z = 211.49f;
    float angle = 3.14159265f;
};

struct Runtime {
    const Il2CppImage* image = nullptr;
    Il2CppClass* staticAssets = nullptr;
    Il2CppClass* spawningApi = nullptr;
    Il2CppClass* legacyQuestApi = nullptr;
    Il2CppClass* activityApi = nullptr;
    Il2CppClass* repeatableSystem = nullptr;
    Il2CppClass* rareSystem = nullptr;
    Il2CppClass* rareStrategy = nullptr;
    Il2CppClass* baseStrategy = nullptr;
    Il2CppClass* integrationGroupApi = nullptr;
    Il2CppClass* frameClass = nullptr;
    Il2CppClass* frameBaseClass = nullptr;
    Il2CppClass* deterministicFrameClass = nullptr;

    const MethodInfo* getVendorNpc = nullptr;
    const MethodInfo* spawnEntity = nullptr;
    const MethodInfo* generateIntegrationGroup = nullptr;
    const MethodInfo* isWorldEventFlagSet = nullptr;
    const MethodInfo* getWorldEventFlagState = nullptr;
    const MethodInfo* getStateForActivity = nullptr;
    const MethodInfo* inactivateActivity = nullptr;
    const MethodInfo* frameExists = nullptr;
    const MethodInfo* repeatableUpdate = nullptr;
    const MethodInfo* doesMeetSelectionRequirements = nullptr;
    const MethodInfo* activateIfConditionsPass = nullptr;
    size_t verifiedFieldOffset = 0x18;
};

struct AutoTestRuntime {
    Il2CppClass* pressStartClass = nullptr;
    Il2CppClass* selectScreenClass = nullptr;
    Il2CppClass* realmsBrowseClass = nullptr;
    Il2CppClass* realmButtonClass = nullptr;
    const MethodInfo* findObjectOfType = nullptr;
    const MethodInfo* proceedToPlaymode = nullptr;
    const MethodInfo* onRealmsPressed = nullptr;
    const MethodInfo* getLastRealmButton = nullptr;
    const MethodInfo* getRealmTarget = nullptr;
    const MethodInfo* onConnectToRealm = nullptr;
    size_t playerRealmsOffset = 0;
    size_t realmButtonsOffset = 0;
};

struct FPVector3Raw {
    int64_t X;
    int64_t Y;
    int64_t Z;
};

static Config g_cfg;
static Api g_api;
static Runtime g_rt;
static AutoTestRuntime g_auto;
static HMODULE g_gameAssembly = nullptr;
static uintptr_t g_gameAssemblyBase = 0;
static uintptr_t g_gameAssemblyEnd = 0;
static HMODULE g_selfModule = nullptr;
static bool g_logReady = false;
static CRITICAL_SECTION g_logLock;
static WCHAR g_gameDir[MAX_PATH] = {};
static WCHAR g_logPath[MAX_PATH * 2] = {};
static WCHAR g_iniPath[MAX_PATH * 2] = {};
static volatile LONG g_started = 0;
static uint64_t g_lastDiagAt = 0;
static int g_lastDiagStage = -1;

static void (*g_origRepeatableUpdate)(void*, void*, const MethodInfo*) = nullptr;
static bool (*g_origDoesMeetSelectionRequirements)(void*, void*, void*, const MethodInfo*) = nullptr;
static void (*g_origActivateIfConditionsPass)(void*, void*, const MethodInfo*) = nullptr;
static bool g_hookRepeatableUpdate = false;
static bool g_hookSelection = false;
static bool g_hookActivate = false;

struct FrameTracker {
    void* frame = nullptr;
    uint64_t tick = 0;
    bool rescueKnown = false;
    bool rescue = false;
    uint64_t lastRescueCheckTick = 0;
    uint64_t lastCleanupTick = 0;
    uint64_t lastExistsCheckTick = 0;
    uint64_t lastSpawnAttemptTick = 0;
    uint64_t cityNpc = 0;
    int cleanupsDone = 0;
    int spawnAttempts = 0;
    bool loggedFirstSpawn = false;
};
static FrameTracker g_tracker;

static void LogRaw(const char* line) {
    if (!g_logReady) {
        return;
    }
    EnterCriticalSection(&g_logLock);
    HANDLE h = CreateFileW(g_logPath, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        WriteFile(h, line, static_cast<DWORD>(strlen(line)), &written, nullptr);
        CloseHandle(h);
    }
    LeaveCriticalSection(&g_logLock);
}

static void Log(const char* fmt, ...) {
    if (!g_logReady) {
        return;
    }
    char buffer[1536];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buffer, sizeof(buffer) - 2, fmt, args);
    va_end(args);
    size_t n = strlen(buffer);
    if (n == 0 || buffer[n - 1] != '\n') {
        buffer[n++] = '\n';
        buffer[n] = '\0';
    }
    LogRaw(buffer);
}

static void InitPathsAndLog(HMODULE selfModule) {
    g_selfModule = selfModule;
    DWORD n = GetModuleFileNameW(nullptr, g_gameDir, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) {
        return;
    }
    WCHAR* slash = wcsrchr(g_gameDir, L'\\');
    if (!slash) {
        return;
    }
    *slash = L'\0';
    swprintf_s(g_logPath, L"%s\\finley_sacrament_mod.log", g_gameDir);
    swprintf_s(g_iniPath, L"%s\\finley_sacrament.ini", g_gameDir);
    InitializeCriticalSection(&g_logLock);
    g_logReady = true;
}

static float ReadIniFloat(const WCHAR* key, float fallback) {
    WCHAR buf[64] = {};
    GetPrivateProfileStringW(L"Finley", key, L"", buf, 64, g_iniPath);
    if (!buf[0]) {
        return fallback;
    }
    return static_cast<float>(wcstod(buf, nullptr));
}

static void LoadConfig() {
    Config cfg;
    cfg.enabled = GetPrivateProfileIntW(L"Finley", L"enabled", 1, g_iniPath) != 0;
    cfg.spawnWithoutRescue = GetPrivateProfileIntW(L"Finley", L"spawn_without_rescue", 0, g_iniPath) != 0;
    cfg.cleanupRemote = GetPrivateProfileIntW(L"Finley", L"cleanup_remote", 1, g_iniPath) != 0;
    cfg.verbose = GetPrivateProfileIntW(L"Finley", L"verbose", 0, g_iniPath) != 0;
    cfg.autoTest = GetPrivateProfileIntW(L"Finley", L"autotest", 0, g_iniPath);
    cfg.autoQuitSeconds = GetPrivateProfileIntW(L"Finley", L"autotest_quit_seconds", 75, g_iniPath);
    cfg.testOnly = GetPrivateProfileIntW(L"Finley", L"test_only", 0, g_iniPath) != 0;
    cfg.spawnDelayTicks = GetPrivateProfileIntW(L"Finley", L"spawn_delay_ticks", 20, g_iniPath);
    if (cfg.spawnDelayTicks < 0) {
        cfg.spawnDelayTicks = 0;
    }
    cfg.x = ReadIniFloat(L"x", cfg.x);
    cfg.y = ReadIniFloat(L"y", cfg.y);
    cfg.z = ReadIniFloat(L"z", cfg.z);
    cfg.angle = ReadIniFloat(L"angle", cfg.angle);
    g_cfg = cfg;
}

static int64_t ToFp(float v) {
    return static_cast<int64_t>(std::llround(static_cast<double>(v) * 65536.0));
}

template <typename T>
static bool ResolveProc(HMODULE module, const char* name, T& out) {
    out = reinterpret_cast<T>(GetProcAddress(module, name));
    return out != nullptr;
}

static bool ResolveApi(HMODULE gameAssembly) {
    bool ok = true;
    ok &= ResolveProc(gameAssembly, "il2cpp_domain_get", g_api.domain_get);
    ok &= ResolveProc(gameAssembly, "il2cpp_domain_get_assemblies", g_api.domain_get_assemblies);
    ok &= ResolveProc(gameAssembly, "il2cpp_assembly_get_image", g_api.assembly_get_image);
    ok &= ResolveProc(gameAssembly, "il2cpp_image_get_name", g_api.image_get_name);
    ok &= ResolveProc(gameAssembly, "il2cpp_thread_attach", g_api.thread_attach);
    ok &= ResolveProc(gameAssembly, "il2cpp_class_from_name", g_api.class_from_name);
    ok &= ResolveProc(gameAssembly, "il2cpp_class_from_type", g_api.class_from_type);
    ok &= ResolveProc(gameAssembly, "il2cpp_class_get_methods", g_api.class_get_methods);
    ok &= ResolveProc(gameAssembly, "il2cpp_class_get_field_from_name", g_api.class_get_field_from_name);
    ok &= ResolveProc(gameAssembly, "il2cpp_field_get_offset", g_api.field_get_offset);
    ok &= ResolveProc(gameAssembly, "il2cpp_method_get_name", g_api.method_get_name);
    ok &= ResolveProc(gameAssembly, "il2cpp_method_get_param_count", g_api.method_get_param_count);
    ok &= ResolveProc(gameAssembly, "il2cpp_method_get_param", g_api.method_get_param);
    ok &= ResolveProc(gameAssembly, "il2cpp_class_get_name", g_api.class_get_name);
    ok &= ResolveProc(gameAssembly, "il2cpp_runtime_invoke", g_api.runtime_invoke);
    ok &= ResolveProc(gameAssembly, "il2cpp_object_unbox", g_api.object_unbox);
    ok &= ResolveProc(gameAssembly, "il2cpp_object_get_class", g_api.object_get_class);
    ok &= ResolveProc(gameAssembly, "il2cpp_class_get_type", g_api.class_get_type);
    ok &= ResolveProc(gameAssembly, "il2cpp_type_get_object", g_api.type_get_object);
    return ok;
}

static const MethodInfo* FindMethod(Il2CppClass* cls, const char* name, uint32_t argc,
                                    const char* param1ClassName = nullptr) {
    if (!cls || !g_api.class_get_methods) {
        return nullptr;
    }
    void* iter = nullptr;
    while (const MethodInfo* m = g_api.class_get_methods(cls, &iter)) {
        const char* mname = g_api.method_get_name(m);
        if (!mname || strcmp(mname, name) != 0) {
            continue;
        }
        if (g_api.method_get_param_count(m) != argc) {
            continue;
        }
        if (param1ClassName) {
            const Il2CppType* p1 = g_api.method_get_param(m, 1);
            Il2CppClass* pc = p1 ? g_api.class_from_type(p1) : nullptr;
            const char* pcn = pc ? g_api.class_get_name(pc) : nullptr;
            if (!pcn || strcmp(pcn, param1ClassName) != 0) {
                continue;
            }
        }
        return m;
    }
    return nullptr;
}

static void* MethodPointer(const MethodInfo* m) {
    if (!m) {
        return nullptr;
    }
    return *reinterpret_cast<void* const*>(m);
}

static bool IsGameAddress(void* ptr) {
    uintptr_t a = reinterpret_cast<uintptr_t>(ptr);
    return g_gameAssemblyBase && a >= g_gameAssemblyBase && a < g_gameAssemblyEnd;
}

static void Diag(int stage, const char* fmt, ...) {
    uint64_t now = GetTickCount64();
    if (stage == g_lastDiagStage && now - g_lastDiagAt < 5000) {
        return;
    }
    g_lastDiagStage = stage;
    g_lastDiagAt = now;
    char detail[768];
    va_list args;
    va_start(args, fmt);
    vsnprintf(detail, sizeof(detail), fmt, args);
    va_end(args);
    Log("[diag:%d] %s", stage, detail);
}

static bool TryResolveRuntime() {
    if (!g_gameAssembly) {
        g_gameAssembly = GetModuleHandleW(L"GameAssembly.dll");
    }
    if (!g_gameAssembly) {
        Diag(1, "GameAssembly.dll not loaded yet");
        return false;
    }

    if (!g_api.domain_get) {
        if (!ResolveApi(g_gameAssembly)) {
            Diag(2, "one or more required IL2CPP exports are missing");
            return false;
        }
        const uint8_t* base = reinterpret_cast<const uint8_t*>(g_gameAssembly);
        const IMAGE_DOS_HEADER* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
        if (dos->e_magic != IMAGE_DOS_SIGNATURE) {
            Diag(2, "GameAssembly has an invalid DOS header");
            return false;
        }
        const IMAGE_NT_HEADERS64* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
        if (nt->Signature != IMAGE_NT_SIGNATURE) {
            Diag(2, "GameAssembly has an invalid PE header");
            return false;
        }
        g_gameAssemblyBase = reinterpret_cast<uintptr_t>(base);
        g_gameAssemblyEnd = g_gameAssemblyBase + nt->OptionalHeader.SizeOfImage;
    }

    Il2CppDomain* domain = g_api.domain_get();
    if (!domain) {
        Diag(3, "il2cpp_domain_get() returned null on worker thread");
        return false;
    }
    static bool threadAttached = false;
    if (!threadAttached) {
        Il2CppThread* thread = g_api.thread_attach(domain);
        Log("[init] il2cpp_thread_attach(domain=%p) -> %p", domain, thread);
        threadAttached = true;
    }

    size_t count = 0;
    const Il2CppAssembly** assemblies = g_api.domain_get_assemblies(domain, &count);
    if (!assemblies || count == 0) {
        Diag(4, "domain_get_assemblies returned assemblies=%p count=%llu",
             static_cast<const void*>(assemblies), static_cast<unsigned long long>(count));
        return false;
    }

    const Il2CppImage* candidate = nullptr;
    Il2CppClass* staticAssets = nullptr;
    for (size_t i = 0; i < count; ++i) {
        const Il2CppImage* img = g_api.assembly_get_image(assemblies[i]);
        const char* iname = img ? g_api.image_get_name(img) : nullptr;
        if (!iname || !strstr(iname, "forsaken")) {
            continue;
        }
        Il2CppClass* cls = g_api.class_from_name(img, "Quantum", "StaticAssets");
        if (cls) {
            candidate = img;
            staticAssets = cls;
            break;
        }
    }
    if (!candidate || !staticAssets) {
        Diag(5, "no Quantum.StaticAssets in a forsaken image (assemblies=%llu)",
             static_cast<unsigned long long>(count));
        static bool dumpedNames = false;
        if (!dumpedNames) {
            dumpedNames = true;
            for (size_t i = 0; i < count && i < 200; ++i) {
                const Il2CppImage* img = g_api.assembly_get_image(assemblies[i]);
                const char* iname = img ? g_api.image_get_name(img) : nullptr;
                if (iname && (strstr(iname, "forsaken") || strstr(iname, "quantum") || strstr(iname, "Forsaken"))) {
                    Log("[diag] image[%llu]=%s", static_cast<unsigned long long>(i), iname);
                }
            }
        }
        return false;
    }

    g_rt.image = candidate;
    g_rt.staticAssets = staticAssets;
    g_rt.spawningApi = g_api.class_from_name(candidate, "Quantum", "SpawningAPI");
    g_rt.legacyQuestApi = g_api.class_from_name(candidate, "Quantum", "LegacyQuestAPI");
    g_rt.activityApi = g_api.class_from_name(candidate, "Quantum", "ActivityAPI");
    g_rt.repeatableSystem = g_api.class_from_name(candidate, "Quantum", "RepeatableActivitySystem");
    g_rt.rareSystem = g_api.class_from_name(candidate, "Quantum", "RareItemMerchantActivitySystem");
    g_rt.rareStrategy = g_api.class_from_name(candidate, "Quantum", "RareItemMerchantLocationDirectorStrategyData");
    g_rt.baseStrategy = g_api.class_from_name(candidate, "Quantum", "BaseRepeatableActivityDirectorStrategyData");
    g_rt.integrationGroupApi = g_api.class_from_name(candidate, "Quantum", "IntegrationGroupAPI");
    g_rt.frameClass = g_api.class_from_name(candidate, "Quantum", "Frame");
    g_rt.frameBaseClass = g_api.class_from_name(candidate, "Quantum.Core", "FrameBase");
    g_rt.deterministicFrameClass = g_api.class_from_name(candidate, "Photon.Deterministic", "DeterministicFrame");

    if (!g_rt.spawningApi || !g_rt.legacyQuestApi || !g_rt.activityApi ||
        !g_rt.repeatableSystem || !g_rt.rareSystem || !g_rt.rareStrategy || !g_rt.frameClass) {
        Diag(6, "class lookup failed: spawning=%p quest=%p activity=%p repeatable=%p rareSystem=%p rareStrategy=%p frame=%p",
             static_cast<void*>(g_rt.spawningApi), static_cast<void*>(g_rt.legacyQuestApi),
             static_cast<void*>(g_rt.activityApi), static_cast<void*>(g_rt.repeatableSystem),
             static_cast<void*>(g_rt.rareSystem), static_cast<void*>(g_rt.rareStrategy),
             static_cast<void*>(g_rt.frameClass));
        return false;
    }

    g_rt.getVendorNpc = FindMethod(g_rt.staticAssets, "get_FinleyVendorNpcData", 0);
    g_rt.spawnEntity = FindMethod(g_rt.spawningApi, "SpawnEntity", 6, "AssetRefNpcData");
    g_rt.generateIntegrationGroup = FindMethod(
        g_rt.integrationGroupApi, "GenerateIntegrationGroupEntity", 1);
    g_rt.isWorldEventFlagSet = FindMethod(g_rt.legacyQuestApi, "IsWorldEventFlagSet", 3, "AssetRefWorldEventData");
    g_rt.getWorldEventFlagState = FindMethod(g_rt.legacyQuestApi, "GetWorldEventFlagState", 2, "AssetRefWorldEventData");
    g_rt.getStateForActivity = FindMethod(g_rt.activityApi, "GetStateForActivity", 2, "AssetRefActivityData");
    g_rt.inactivateActivity = FindMethod(g_rt.activityApi, "DoInactivateActivity", 3, "AssetRefActivityData");
    g_rt.frameExists = FindMethod(g_rt.frameBaseClass, "Exists", 1, "EntityRef");
    g_rt.repeatableUpdate = FindMethod(g_rt.repeatableSystem, "Update", 1);
    g_rt.doesMeetSelectionRequirements = FindMethod(g_rt.baseStrategy, "DoesMeetSelectionRequirements", 2);
    g_rt.activateIfConditionsPass = FindMethod(g_rt.rareSystem, "ActivateIfConditionsPass", 2);

    const Il2CppImage* unityImage = nullptr;
    for (size_t i = 0; i < count; ++i) {
        const Il2CppImage* img = g_api.assembly_get_image(assemblies[i]);
        const char* iname = img ? g_api.image_get_name(img) : nullptr;
        if (iname && strstr(iname, "UnityEngine.CoreModule")) {
            unityImage = img;
            break;
        }
    }
    if (unityImage) {
        Il2CppClass* unityObject = g_api.class_from_name(unityImage, "UnityEngine", "Object");
        g_auto.findObjectOfType = FindMethod(unityObject, "FindObjectOfType", 2, "Type");
    }
    g_auto.pressStartClass = g_api.class_from_name(candidate, "Moon.Forsaken", "MainMenuPressStartScreen");
    g_auto.selectScreenClass = g_api.class_from_name(candidate, "Moon.Forsaken", "MainMenuSelectScreen");
    g_auto.realmsBrowseClass = g_api.class_from_name(candidate, "Moon.Forsaken", "MainMenuRealmsBrowse");
    g_auto.realmButtonClass = g_api.class_from_name(candidate, "Moon.Forsaken", "MainMenuBrowseRealmButton");
    g_auto.proceedToPlaymode = FindMethod(g_auto.pressStartClass, "ProceedToPlaymodeSelection", 0);
    g_auto.onRealmsPressed = FindMethod(g_auto.selectScreenClass, "OnRealmsButtonPressed", 0);
    g_auto.getLastRealmButton = FindMethod(g_auto.realmsBrowseClass, "GetLastSelectedRealmButton", 0);
    g_auto.getRealmTarget = FindMethod(g_auto.realmButtonClass, "get_RealmTarget", 0);
    g_auto.onConnectToRealm = FindMethod(g_auto.realmsBrowseClass, "OnConnectToRealm", 4);
    if (g_auto.realmsBrowseClass) {
        FieldInfo* realmsField = g_api.class_get_field_from_name(g_auto.realmsBrowseClass, "m_playerRealms");
        if (realmsField) {
            g_auto.playerRealmsOffset = g_api.field_get_offset(realmsField);
        }
        FieldInfo* buttonsField = g_api.class_get_field_from_name(g_auto.realmsBrowseClass, "m_realmButtons");
        if (buttonsField) {
            g_auto.realmButtonsOffset = g_api.field_get_offset(buttonsField);
        }
    }

    if (g_rt.deterministicFrameClass) {
        FieldInfo* verifiedField = g_api.class_get_field_from_name(g_rt.deterministicFrameClass, "Verified");
        if (verifiedField) {
            size_t offset = g_api.field_get_offset(verifiedField);
            if (offset > 0 && offset < 0x100) {
                g_rt.verifiedFieldOffset = offset;
            }
        }
    }

    bool methodsOk = g_rt.getVendorNpc && g_rt.spawnEntity && g_rt.isWorldEventFlagSet &&
                     g_rt.getStateForActivity && g_rt.inactivateActivity && g_rt.repeatableUpdate;
    if (!methodsOk) {
        Diag(7, "method lookup failed: vendorNpc=%p spawn=%p questFlag=%p state=%p inactivate=%p exists=%p update=%p select=%p activate=%p",
             MethodPointer(g_rt.getVendorNpc), MethodPointer(g_rt.spawnEntity),
             MethodPointer(g_rt.isWorldEventFlagSet), MethodPointer(g_rt.getStateForActivity),
             MethodPointer(g_rt.inactivateActivity), MethodPointer(g_rt.frameExists),
             MethodPointer(g_rt.repeatableUpdate), MethodPointer(g_rt.doesMeetSelectionRequirements),
             MethodPointer(g_rt.activateIfConditionsPass));
    }
    return methodsOk;
}

static bool InvokeBool(const MethodInfo* method, void** args, bool* out) {
    if (!method) {
        return false;
    }
    Il2CppObject* exc = nullptr;
    Il2CppObject* result = g_api.runtime_invoke(method, nullptr, args, &exc);
    if (exc || !result) {
        const char* excName = "none";
        if (exc && g_api.object_get_class && g_api.class_get_name) {
            Il2CppClass* excClass = g_api.object_get_class(exc);
            if (excClass) {
                excName = g_api.class_get_name(excClass);
            }
        }
        Log("[invoke] %s failed: exc=%p (%s) result=%p",
            g_api.method_get_name(method), static_cast<void*>(exc), excName ? excName : "?",
            static_cast<void*>(result));
        return false;
    }
    void* value = g_api.object_unbox(result);
    if (!value) {
        return false;
    }
    *out = *reinterpret_cast<uint8_t*>(value) != 0;
    return true;
}

static bool InvokeInt32(const MethodInfo* method, void** args, int32_t* out) {
    if (!method) {
        return false;
    }
    Il2CppObject* exc = nullptr;
    Il2CppObject* result = g_api.runtime_invoke(method, nullptr, args, &exc);
    if (exc || !result) {
        return false;
    }
    void* value = g_api.object_unbox(result);
    if (!value) {
        return false;
    }
    *out = *reinterpret_cast<int32_t*>(value);
    return true;
}

static bool InvokeInt64(const MethodInfo* method, void** args, int64_t* out) {
    if (!method) {
        return false;
    }
    Il2CppObject* exc = nullptr;
    Il2CppObject* result = g_api.runtime_invoke(method, nullptr, args, &exc);
    if (exc || !result) {
        Log("[invoke] %s failed: exc=%p result=%p", g_api.method_get_name(method),
            static_cast<void*>(exc), static_cast<void*>(result));
        return false;
    }
    void* value = g_api.object_unbox(result);
    if (!value) {
        return false;
    }
    *out = *reinterpret_cast<int64_t*>(value);
    return true;
}

// Returns 1 = rescued, 0 = not rescued, -1 = the game call failed (retry later).
static int QueryRescue(void* frame) {
    if (!frame || !g_rt.isWorldEventFlagSet) {
        return -1;
    }
    void* frameArg = frame;
    int64_t eventGuid = kFinleyInteractionStatesEventGuid;
    int64_t mask = kOpenedCellDoorMask;
    // il2cpp_runtime_invoke takes each reference argument as the pointer
    // itself (frame), while value-type arguments are passed by address.
    // Passing &frame here made the game read our stack variable as a Frame,
    // which was the root cause of the earlier flag-call exception and the
    // GenerateIntegrationGroupEntity crash.
    void* args[3] = {frame, &eventGuid, &mask};
    bool value = false;
    if (!InvokeBool(g_rt.isWorldEventFlagSet, args, &value)) {
        Log("[quest] IsWorldEventFlagSet invocation failed");
        return -1;
    }
    int64_t flagState = 0;
    bool stateOk = false;
    if (g_rt.getWorldEventFlagState) {
        void* args2[2] = {frame, &eventGuid};
        stateOk = InvokeInt64(g_rt.getWorldEventFlagState, args2, &flagState);
    }
    if (g_cfg.verbose) {
        Log("[quest] finleyInteractionStates flag=%d stateOk=%d rawMask=0x%llX rawBit13=%d",
            value ? 1 : 0, stateOk ? 1 : 0, static_cast<unsigned long long>(flagState),
            (flagState & kOpenedCellDoorMask) ? 1 : 0);
    }
    return value ? 1 : 0;
}

static bool QueryCityNpcExists(void* frame, uint64_t entityRaw) {
    if (!frame || !entityRaw || !g_rt.frameExists) {
        // Newer metadata may declare Exists on a different base type than the
        // two classes searched above. Treat our entity as alive for this frame
        // rather than risk spawning duplicates every second.
        return true;
    }
    uint64_t entityArg = entityRaw;
    void* args[1] = {&entityArg};
    Il2CppObject* exc = nullptr;
    Il2CppObject* result = g_api.runtime_invoke(g_rt.frameExists, frame, args, &exc);
    if (exc || !result) {
        return false;
    }
    void* value = g_api.object_unbox(result);
    return value && *reinterpret_cast<uint8_t*>(value) != 0;
}

static void DeactivateRemoteFinley(void* frame, uint64_t tick) {
    if (!frame || !g_cfg.cleanupRemote) {
        return;
    }
    for (int64_t guid : kFinleyActivityGuids) {
        int64_t activityArg = guid;
        void* getArgs[2] = {frame, &activityArg};
        int32_t status = -1;
        if (!InvokeInt32(g_rt.getStateForActivity, getArgs, &status)) {
            Log("[cleanup] GetStateForActivity failed for activity=%lld", static_cast<long long>(guid));
            continue;
        }
        if (status == 0) {
            continue;
        }
        if (status == 2 || g_cfg.verbose) {
            Log("[cleanup] tick=%llu activity=%lld status=%d",
                static_cast<unsigned long long>(tick), static_cast<long long>(guid), status);
        }
        if (status == 2 && g_rt.inactivateActivity) {
            int64_t activityArg2 = guid;
            uint64_t heroArg = 0;
            void* inactivateArgs[3] = {frame, &activityArg2, &heroArg};
            Il2CppObject* exc = nullptr;
            g_api.runtime_invoke(g_rt.inactivateActivity, nullptr, inactivateArgs, &exc);
            Log("[cleanup] DoInactivateActivity(%lld) exc=%p",
                static_cast<long long>(guid), static_cast<void*>(exc));
        }
    }
}

static uint64_t SpawnCityFinley(void* frame) {
    if (!frame || !g_rt.spawnEntity) {
        return 0;
    }

    int64_t npcRef = kFinleyVendorNpcGuidFallback;
    if (g_rt.getVendorNpc) {
        Il2CppObject* exc = nullptr;
        Il2CppObject* result = g_api.runtime_invoke(g_rt.getVendorNpc, nullptr, nullptr, &exc);
        if (!exc && result) {
            void* value = g_api.object_unbox(result);
            if (value) {
                npcRef = *reinterpret_cast<int64_t*>(value);
            }
        }
    }

    void* frameArg = frame;
    int64_t npcArg = npcRef;
    FPVector3Raw position{ToFp(g_cfg.x), ToFp(g_cfg.y), ToFp(g_cfg.z)};
    int64_t angleArg = ToFp(g_cfg.angle);
    uint64_t integrationGroupArg = 0;
    int32_t difficultyArg = 2;  // EnemyDifficulty.Normal

    // SpawnEntity attaches the new NPC to an integration group. Passing a zero
    // EntityRef crashes in InstanceDataStorage.TryLookup, so create a real
    // dynamic group for this frame first.
    if (!g_rt.generateIntegrationGroup) {
        Log("[spawn] FAILED: IntegrationGroupAPI.GenerateIntegrationGroupEntity missing");
        return 0;
    }
    {
        void* groupArgs[1] = {frame};
        Il2CppObject* groupExc = nullptr;
        Il2CppObject* groupResult = g_api.runtime_invoke(
            g_rt.generateIntegrationGroup, nullptr, groupArgs, &groupExc);
        if (groupExc || !groupResult) {
            Log("[spawn] FAILED: GenerateIntegrationGroupEntity exc=%p result=%p",
                static_cast<void*>(groupExc), static_cast<void*>(groupResult));
            return 0;
        }
        void* groupValue = g_api.object_unbox(groupResult);
        if (!groupValue) {
            Log("[spawn] FAILED: GenerateIntegrationGroupEntity unbox returned null");
            return 0;
        }
        integrationGroupArg = *reinterpret_cast<uint64_t*>(groupValue);
        Log("[spawn] generated IntegrationGroup entity=%llu (0x%llX)",
            static_cast<unsigned long long>(integrationGroupArg),
            static_cast<unsigned long long>(integrationGroupArg));
        if (integrationGroupArg == 0) {
            Log("[spawn] FAILED: GenerateIntegrationGroupEntity returned zero EntityRef");
            return 0;
        }
    }

    void* args[6] = {
        frame,
        &npcArg,
        &position,
        &angleArg,
        &integrationGroupArg,
        &difficultyArg,
    };

    Log("[spawn] calling SpawningAPI.SpawnEntity npc=%lld pos=(%.3f, %.3f, %.3f) angle=%.3f",
        static_cast<long long>(npcRef), g_cfg.x, g_cfg.y, g_cfg.z, g_cfg.angle);
    Il2CppObject* exc = nullptr;
    Il2CppObject* result = g_api.runtime_invoke(g_rt.spawnEntity, nullptr, args, &exc);
    if (exc) {
        Log("[spawn] FAILED: IL2CPP exception=%p", static_cast<void*>(exc));
        return 0;
    }
    if (!result) {
        Log("[spawn] FAILED: null boxed result");
        return 0;
    }
    void* value = g_api.object_unbox(result);
    if (!value) {
        Log("[spawn] FAILED: null unboxed result");
        return 0;
    }
    uint64_t raw = *reinterpret_cast<uint64_t*>(value);
    Log("[spawn] result EntityRef=%llu (0x%llX)",
        static_cast<unsigned long long>(raw), static_cast<unsigned long long>(raw));
    return raw;
}

// ---------------------------------------------------------------------------
// Optional self-test harness (autotest=1 in the INI, disabled by default).
// It uses the game's own menu methods on the Unity main thread to open the
// realm list and continue the most recent realm, solely so the mod can be
// exercised without any synthetic keyboard/mouse input. Final users never
// need this; with autotest=0 the window proc/timer are not touched.
// ---------------------------------------------------------------------------

static HWND g_unityWindow = nullptr;
static WNDPROC g_previousWndProc = nullptr;
static constexpr UINT_PTR kAutoTestTimerId = 0x46534D31;  // 'FSM1'
static uint64_t g_autoStartTick = 0;
static uint64_t g_autoHardDeadline = 0;
static uint64_t g_autoQuitAt = 0;
static uint64_t g_autoLastStepTick = 0;
static int g_autoStep = 0;
static int g_autoAttempts = 0;
static bool g_autoQuitLogged = false;

static Il2CppObject* InvokeObject(const MethodInfo* method, void* self, void** args, const char* label) {
    if (!method) {
        Log("[autotest] %s: method missing", label);
        return nullptr;
    }
    Il2CppObject* exc = nullptr;
    Il2CppObject* result = g_api.runtime_invoke(method, self, args, &exc);
    if (exc) {
        Log("[autotest] %s: exception=%p", label, static_cast<void*>(exc));
        return nullptr;
    }
    return result;
}

static void* FindUnityObjectOfType(Il2CppClass* cls) {
    if (!cls || !g_auto.findObjectOfType || !g_api.class_get_type || !g_api.type_get_object) {
        return nullptr;
    }
    const Il2CppType* type = g_api.class_get_type(cls);
    Il2CppObject* typeObject = type ? g_api.type_get_object(type) : nullptr;
    if (!typeObject) {
        return nullptr;
    }
    uint8_t includeInactive = 1;
    void* args[2] = {typeObject, &includeInactive};
    return InvokeObject(g_auto.findObjectOfType, nullptr, args, "FindObjectOfType");
}

static void* ReadFirstListElement(void* listObject) {
    if (!listObject) {
        return nullptr;
    }
    void* items = *reinterpret_cast<void**>(reinterpret_cast<char*>(listObject) + 0x10);
    int32_t size = *reinterpret_cast<int32_t*>(reinterpret_cast<char*>(listObject) + 0x18);
    if (!items || size <= 0) {
        return nullptr;
    }
    return *reinterpret_cast<void**>(reinterpret_cast<char*>(items) + 0x20);
}

static void LogAutoTestRuntime() {
    Log("[autotest] resolved: pressStart=%p select=%p browse=%p button=%p findObject=%p proceed=%p realmsPressed=%p lastButton=%p connect=%p target=%p playerRealmsOff=0x%llX buttonsOff=0x%llX",
        static_cast<void*>(g_auto.pressStartClass), static_cast<void*>(g_auto.selectScreenClass),
        static_cast<void*>(g_auto.realmsBrowseClass), static_cast<void*>(g_auto.realmButtonClass),
        MethodPointer(g_auto.findObjectOfType), MethodPointer(g_auto.proceedToPlaymode),
        MethodPointer(g_auto.onRealmsPressed), MethodPointer(g_auto.getLastRealmButton),
        MethodPointer(g_auto.onConnectToRealm), MethodPointer(g_auto.getRealmTarget),
        static_cast<unsigned long long>(g_auto.playerRealmsOffset),
        static_cast<unsigned long long>(g_auto.realmButtonsOffset));
}

static void TryAutoJoinRealm() {
    void* browse = FindUnityObjectOfType(g_auto.realmsBrowseClass);
    if (!browse) {
        return;
    }
    void* target = nullptr;
    void* button = InvokeObject(g_auto.getLastRealmButton, browse, nullptr, "GetLastSelectedRealmButton");
    if (button) {
        target = InvokeObject(g_auto.getRealmTarget, button, nullptr, "get_RealmTarget");
    }
    if (!target && g_auto.playerRealmsOffset) {
        void* list = *reinterpret_cast<void**>(reinterpret_cast<char*>(browse) + g_auto.playerRealmsOffset);
        target = ReadFirstListElement(list);
        if (target) {
            Log("[autotest] target taken from m_playerRealms list=%p", list);
        }
    }
    if (!target && g_auto.realmButtonsOffset) {
        void* list = *reinterpret_cast<void**>(reinterpret_cast<char*>(browse) + g_auto.realmButtonsOffset);
        void* firstButton = ReadFirstListElement(list);
        if (firstButton) {
            target = InvokeObject(g_auto.getRealmTarget, firstButton, nullptr, "get_RealmTarget(list)");
        }
    }
    Log("[autotest] browse=%p lastButton=%p target=%p", browse, button, target);
    if (!target) {
        return;
    }
    uint8_t playPrologue = 0;
    uint8_t respawnAtWhisper = 0;
    void* args[4] = {target, nullptr, &playPrologue, &respawnAtWhisper};
    InvokeObject(g_auto.onConnectToRealm, browse, args, "MainMenuRealmsBrowse.OnConnectToRealm");
    Log("[autotest] OnConnectToRealm invoked on target=%p", target);
    g_autoStep = 3;
    g_autoAttempts = 0;
}

static void AutoTestTick() {
    if (!g_cfg.autoTest) {
        return;
    }
    uint64_t now = GetTickCount64();
    if (g_autoStartTick == 0) {
        g_autoStartTick = now;
        g_autoHardDeadline = now + static_cast<uint64_t>(g_cfg.autoQuitSeconds + 30) * 1000;
        Log("[autotest] timer started; hard deadline in %d seconds", g_cfg.autoQuitSeconds + 30);
    }
    if (g_tracker.frame && g_autoStep < 4) {
        g_autoStep = 4;
        g_autoQuitAt = now + static_cast<uint64_t>(g_cfg.autoQuitSeconds) * 1000;
        Log("[autotest] world frame detected; will exit at tick=%llu",
            static_cast<unsigned long long>(g_autoQuitAt));
        return;
    }
    if (g_autoStep >= 4) {
        if (now >= g_autoQuitAt && !g_autoQuitLogged) {
            g_autoQuitLogged = true;
            Log("[autotest] exiting test process now");
            TerminateProcess(GetCurrentProcess(), 0);
        }
        return;
    }
    if (now >= g_autoHardDeadline) {
        Log("[autotest] hard deadline reached without loading a realm; exiting test process");
        TerminateProcess(GetCurrentProcess(), 0);
        return;
    }
    if (now - g_autoStartTick < 10000 || now - g_autoLastStepTick < 3000) {
        return;
    }
    g_autoLastStepTick = now;

    TryAutoJoinRealm();
    if (g_autoStep == 3) {
        return;
    }

    if (g_autoStep == 0) {
        void* pressStart = FindUnityObjectOfType(g_auto.pressStartClass);
        Log("[autotest] pressStart instance=%p", pressStart);
        if (pressStart) {
            InvokeObject(g_auto.proceedToPlaymode, pressStart, nullptr, "ProceedToPlaymodeSelection");
            Log("[autotest] ProceedToPlaymodeSelection invoked");
        }
        g_autoStep = 1;
        return;
    }

    void* selectScreen = FindUnityObjectOfType(g_auto.selectScreenClass);
    Log("[autotest] selectScreen instance=%p", selectScreen);
    if (selectScreen) {
        InvokeObject(g_auto.onRealmsPressed, selectScreen, nullptr, "OnRealmsButtonPressed");
        Log("[autotest] OnRealmsButtonPressed invoked");
        g_autoStep = 2;
        ++g_autoAttempts;
    }
    return;
}

static LRESULT CALLBACK AutoTestWndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_TIMER && wParam == kAutoTestTimerId) {
        AutoTestTick();
        return 0;
    }
    return g_previousWndProc ? CallWindowProcW(g_previousWndProc, hwnd, message, wParam, lParam)
                             : DefWindowProcW(hwnd, message, wParam, lParam);
}

static BOOL CALLBACK FindUnityWindowProc(HWND hwnd, LPARAM lParam) {
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid != GetCurrentProcessId() || !IsWindowVisible(hwnd)) {
        return TRUE;
    }
    WCHAR className[64] = {};
    GetClassNameW(hwnd, className, 64);
    if (wcscmp(className, L"UnityWndClass") == 0) {
        *reinterpret_cast<HWND*>(lParam) = hwnd;
        return FALSE;
    }
    return TRUE;
}

static void SetupAutoTest() {
    if (!g_cfg.autoTest) {
        return;
    }
    LogAutoTestRuntime();
    if (!g_auto.findObjectOfType || !g_auto.pressStartClass || !g_auto.selectScreenClass ||
        !g_auto.realmsBrowseClass || !g_auto.onRealmsPressed || !g_auto.onConnectToRealm ||
        !g_auto.getLastRealmButton || !g_auto.getRealmTarget) {
        Log("[autotest] required menu types/methods missing; self-test disabled");
        return;
    }
    for (int i = 0; i < 120 && !g_unityWindow; ++i) {
        EnumWindows(&FindUnityWindowProc, reinterpret_cast<LPARAM>(&g_unityWindow));
        if (!g_unityWindow) {
            Sleep(250);
        }
    }
    if (!g_unityWindow) {
        Log("[autotest] Unity window not found; self-test disabled");
        return;
    }
    g_previousWndProc = reinterpret_cast<WNDPROC>(
        SetWindowLongPtrW(g_unityWindow, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&AutoTestWndProc)));
    if (!g_previousWndProc) {
        Log("[autotest] SetWindowLongPtrW failed error=%lu", GetLastError());
        return;
    }
    UINT_PTR timer = SetTimer(g_unityWindow, kAutoTestTimerId, 1000, nullptr);
    Log("[autotest] hwnd=%p previousWndProc=%p timer=%llu", g_unityWindow,
        reinterpret_cast<void*>(g_previousWndProc), static_cast<unsigned long long>(timer));
}

static void OnVerifiedFrame(void* frame, uint64_t tick) {
    if (!g_cfg.enabled) {
        return;
    }

    FrameTracker& t = g_tracker;
    if (frame != t.frame) {
        t = FrameTracker{};
        t.frame = frame;
        Log("[frame] new verified Frame=%p", frame);
    }

    const uint64_t queryPeriod = t.rescueKnown ? 30 : 5;
    if (t.lastRescueCheckTick == 0 || tick - t.lastRescueCheckTick >= queryPeriod) {
        int query = QueryRescue(frame);
        t.lastRescueCheckTick = tick;
        if (query >= 0) {
            const bool wasKnown = t.rescueKnown;
            const bool previousRescue = t.rescue;
            t.rescueKnown = true;
            t.rescue = query != 0;
            if (g_cfg.verbose || !wasKnown || previousRescue != t.rescue) {
                Log("[state] tick=%llu rescue=%d",
                    static_cast<unsigned long long>(tick), t.rescue ? 1 : 0);
            }
        } else {
            // The first simulation ticks can run before the quest/world-state
            // object is ready. Never cache that failure as "not rescued".
            t.rescueKnown = false;
            t.rescue = false;
        }
    }
    bool actualRescue = t.rescue;
    if (g_cfg.testOnly) {
        // Diagnostic pass: only the per-frame hook and the read-only flag
        // queries are allowed. Never spawn or deactivate anything.
        return;
    }
    const bool active = actualRescue || g_cfg.spawnWithoutRescue != 0;
    if (!active) {
        return;
    }

    // Remove any Finley activity that an old save already had selected. Wait
    // until the frame has settled (same delay as the city spawn) before making
    // any state-changing calls. The activation detour above keeps it from
    // coming back afterwards.
    if (tick >= static_cast<uint64_t>(g_cfg.spawnDelayTicks) &&
        (t.lastCleanupTick == 0 || tick - t.lastCleanupTick >= 600)) {
        DeactivateRemoteFinley(frame, tick);
        t.lastCleanupTick = tick;
        ++t.cleanupsDone;
    }

    bool exists = false;
    if (t.cityNpc != 0) {
        if (tick - t.lastExistsCheckTick >= 30) {
            exists = QueryCityNpcExists(frame, t.cityNpc);
            t.lastExistsCheckTick = tick;
            if (!exists) {
                Log("[spawn] previously spawned city Finley %llu no longer exists",
                    static_cast<unsigned long long>(t.cityNpc));
                t.cityNpc = 0;
            }
        } else {
            exists = true;
        }
    }

    if (!exists) {
        if (t.spawnAttempts == 0 || tick - t.lastSpawnAttemptTick >= 120) {
            // Let the newly-created frame settle for a few ticks before adding
            // an NPC to it.
            if (tick >= static_cast<uint64_t>(g_cfg.spawnDelayTicks)) {
                t.lastSpawnAttemptTick = tick;
                ++t.spawnAttempts;
                uint64_t raw = SpawnCityFinley(frame);
                if (raw != 0) {
                    t.cityNpc = raw;
                    t.lastExistsCheckTick = tick;
                    Log("[spawn] city Finley ready entity=%llu tick=%llu attempts=%d",
                        static_cast<unsigned long long>(raw),
                        static_cast<unsigned long long>(tick), t.spawnAttempts);
                } else {
                    Log("[spawn] attempt %d returned 0 at tick=%llu",
                        t.spawnAttempts, static_cast<unsigned long long>(tick));
                }
            }
        }
    } else if (g_cfg.verbose) {
        Log("[state] city Finley %llu still present at tick=%llu",
            static_cast<unsigned long long>(t.cityNpc), static_cast<unsigned long long>(tick));
    }
}

static void OnSimFrame(void* frame) {
    if (!frame || !g_cfg.enabled) {
        return;
    }
    ++g_tracker.tick;
    const uint8_t verified = *reinterpret_cast<uint8_t*>(reinterpret_cast<uint8_t*>(frame) + g_rt.verifiedFieldOffset);
    if (!verified) {
        if (g_cfg.verbose && g_tracker.tick < 20) {
            Log("[frame] predicted Frame=%p skipped", frame);
        }
        return;
    }
    OnVerifiedFrame(frame, g_tracker.tick);
}

static void DetourRepeatableUpdate(void* self, void* frame, const MethodInfo* method) {
    if (g_origRepeatableUpdate) {
        g_origRepeatableUpdate(self, frame, method);
    }
    OnSimFrame(frame);
}

static void DetourActivateIfConditionsPass(void*, void*, const MethodInfo*) {
    // Never let a paused/inactivated Finley spot reactivate itself.
}

static bool InstallHook(const char* label, const MethodInfo* method, void* detour, void** original) {
    if (!method) {
        Log("[hook] %s: method not resolved", label);
        return false;
    }
    void* target = MethodPointer(method);
    if (!IsGameAddress(target)) {
        Log("[hook] %s: method pointer %p outside GameAssembly", label, target);
        return false;
    }
    MH_STATUS st = MH_CreateHook(target, detour, original);
    Log("[hook] %s target=%p rva=0x%llX MH_CreateHook=%d", label, target,
        static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(target) - g_gameAssemblyBase),
        static_cast<int>(st));
    return st == MH_OK;
}

static bool InstallHooks() {
    MH_STATUS init = MH_Initialize();
    Log("[init] MH_Initialize=%d", static_cast<int>(init));
    if (init != MH_OK && init != MH_ERROR_ALREADY_INITIALIZED) {
        return false;
    }

    g_hookRepeatableUpdate = InstallHook(
        "RepeatableActivitySystem.Update", g_rt.repeatableUpdate,
        reinterpret_cast<void*>(&DetourRepeatableUpdate),
        reinterpret_cast<void**>(&g_origRepeatableUpdate));
    // Do NOT hook BaseRepeatableActivityDirectorStrategyData.DoesMeetSelectionRequirements.
    // That virtual method shares a trivial implementation with many unrelated
    // predicates, and its `this` argument is not guaranteed to be a valid object
    // in every call path. Calling il2cpp_object_get_class on it crashed startup
    // (RVA 0x47DF4) on 2026-12-27. Remote spots are instead kept down by the
    // ActivateIfConditionsPass detour and the periodic inactivate cleanup.
    g_hookSelection = false;
    g_hookActivate = InstallHook(
        "RareItemMerchantActivitySystem.ActivateIfConditionsPass",
        g_rt.activateIfConditionsPass,
        reinterpret_cast<void*>(&DetourActivateIfConditionsPass),
        reinterpret_cast<void**>(&g_origActivateIfConditionsPass));

    if (!g_hookRepeatableUpdate) {
        Log("[init] ERROR: required per-frame hook could not be installed; mod inactive");
        return false;
    }
    MH_STATUS enable = MH_EnableHook(MH_ALL_HOOKS);
    Log("[init] MH_EnableHook=%d selectionHook=%d activateHook=%d",
        static_cast<int>(enable), g_hookSelection ? 1 : 0, g_hookActivate ? 1 : 0);
    return enable == MH_OK;
}

static DWORD WINAPI ModThread(LPVOID) {
    Sleep(500);
    Log("=== %s %s ===", kModName, kModVersion);
    Log("[init] DLL module=%p gameDir=%ls", g_selfModule, g_gameDir);
    LoadConfig();
    Log("[config] enabled=%d spawn_without_rescue=%d cleanup_remote=%d verbose=%d test_only=%d spawn_delay_ticks=%d pos=(%.3f,%.3f,%.3f) angle=%.3f",
        g_cfg.enabled, g_cfg.spawnWithoutRescue, g_cfg.cleanupRemote, g_cfg.verbose, g_cfg.testOnly,
        g_cfg.spawnDelayTicks,
        g_cfg.x, g_cfg.y, g_cfg.z, g_cfg.angle);

    if (!g_cfg.enabled) {
        Log("[init] disabled by config");
        return 0;
    }

    bool resolved = false;
    for (int attempt = 0; attempt < 240; ++attempt) {
        if (TryResolveRuntime()) {
            resolved = true;
            break;
        }
        Sleep(500);
    }
    if (!resolved) {
        Log("[init] ERROR: could not resolve IL2CPP runtime/classes/methods; mod inactive");
        return 0;
    }

    Log("[init] GameAssembly=%p base=0x%llX image=%s verifiedOffset=0x%llX",
        g_gameAssembly,
        static_cast<unsigned long long>(g_gameAssemblyBase),
        g_api.image_get_name(g_rt.image),
        static_cast<unsigned long long>(g_rt.verifiedFieldOffset));
    Log("[resolve] getVendorNpc=%p spawnEntity=%p isWorldEventFlagSet=%p getState=%p inactivate=%p exists=%p",
        MethodPointer(g_rt.getVendorNpc), MethodPointer(g_rt.spawnEntity),
        MethodPointer(g_rt.isWorldEventFlagSet), MethodPointer(g_rt.getStateForActivity),
        MethodPointer(g_rt.inactivateActivity), MethodPointer(g_rt.frameExists));
    Log("[resolve] update=%p doesMeetSelection=%p activateIfConditionsPass=%p",
        MethodPointer(g_rt.repeatableUpdate), MethodPointer(g_rt.doesMeetSelectionRequirements),
        MethodPointer(g_rt.activateIfConditionsPass));

    if (!InstallHooks()) {
        Log("[init] ERROR: hook installation failed; mod inactive");
        return 0;
    }
    Log("[init] hooks active");
    SetupAutoTest();
    return 0;
}

}  // namespace

extern "C" void FinleyModStart(HMODULE selfModule) {
    if (InterlockedCompareExchange(&g_started, 1, 0) != 0) {
        return;
    }
    InitPathsAndLog(selfModule);
    HANDLE thread = CreateThread(nullptr, 0, &ModThread, nullptr, 0, nullptr);
    if (thread) {
        CloseHandle(thread);
    }
}
