#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>

// Our mod is delivered as winhttp.dll, which UnityPlayer.dll imports.
// Forward the four WinHTTP entry points Unity/Steam need to the real system DLL,
// then let the Finley runtime patch initialize on its own worker thread.
extern "C" void FinleyModStart(HMODULE selfModule);

static HMODULE g_realWinHttp = nullptr;
static INIT_ONCE g_realOnce = INIT_ONCE_STATIC_INIT;

static BOOL CALLBACK LoadRealWinHttp(PINIT_ONCE, PVOID, PVOID*) {
    WCHAR path[MAX_PATH];
    UINT n = GetSystemDirectoryW(path, MAX_PATH - 24);
    if (n == 0 || n >= MAX_PATH - 24) {
        return FALSE;
    }
    wcscat_s(path, MAX_PATH, L"\\winhttp.dll");
    g_realWinHttp = LoadLibraryExW(path, nullptr,
                                   LOAD_LIBRARY_SEARCH_SYSTEM32 | LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR);
    return g_realWinHttp != nullptr;
}

static HMODULE RealWinHttp() {
    InitOnceExecuteOnce(&g_realOnce, &LoadRealWinHttp, nullptr, nullptr);
    return g_realWinHttp;
}

typedef void* (WINAPI* PFN_WinHttpOpen)(LPCWSTR, DWORD, LPCWSTR, LPCWSTR, DWORD);
typedef BOOL (WINAPI* PFN_WinHttpCloseHandle)(void*);
typedef BOOL (WINAPI* PFN_WinHttpGetProxyForUrl)(void*, LPCWSTR, void*, void*);
typedef BOOL (WINAPI* PFN_WinHttpGetIEProxyConfigForCurrentUser)(void*);

extern "C" __declspec(dllexport) void* WINAPI WinHttpOpen(
    LPCWSTR agent, DWORD accessType, LPCWSTR proxy, LPCWSTR proxyBypass, DWORD flags) {
    HMODULE real = RealWinHttp();
    if (!real) {
        SetLastError(ERROR_PROC_NOT_FOUND);
        return nullptr;
    }
    auto fn = reinterpret_cast<PFN_WinHttpOpen>(GetProcAddress(real, "WinHttpOpen"));
    if (!fn) {
        SetLastError(ERROR_PROC_NOT_FOUND);
        return nullptr;
    }
    return fn(agent, accessType, proxy, proxyBypass, flags);
}

extern "C" __declspec(dllexport) BOOL WINAPI WinHttpCloseHandle(void* handle) {
    HMODULE real = RealWinHttp();
    if (!real) {
        SetLastError(ERROR_PROC_NOT_FOUND);
        return FALSE;
    }
    auto fn = reinterpret_cast<PFN_WinHttpCloseHandle>(GetProcAddress(real, "WinHttpCloseHandle"));
    if (!fn) {
        SetLastError(ERROR_PROC_NOT_FOUND);
        return FALSE;
    }
    return fn(handle);
}

extern "C" __declspec(dllexport) BOOL WINAPI WinHttpGetProxyForUrl(
    void* session, LPCWSTR url, void* autoProxyOptions, void* proxyInfo) {
    HMODULE real = RealWinHttp();
    if (!real) {
        SetLastError(ERROR_PROC_NOT_FOUND);
        return FALSE;
    }
    auto fn = reinterpret_cast<PFN_WinHttpGetProxyForUrl>(GetProcAddress(real, "WinHttpGetProxyForUrl"));
    if (!fn) {
        SetLastError(ERROR_PROC_NOT_FOUND);
        return FALSE;
    }
    return fn(session, url, autoProxyOptions, proxyInfo);
}

extern "C" __declspec(dllexport) BOOL WINAPI WinHttpGetIEProxyConfigForCurrentUser(void* proxyConfig) {
    HMODULE real = RealWinHttp();
    if (!real) {
        SetLastError(ERROR_PROC_NOT_FOUND);
        return FALSE;
    }
    auto fn = reinterpret_cast<PFN_WinHttpGetIEProxyConfigForCurrentUser>(
        GetProcAddress(real, "WinHttpGetIEProxyConfigForCurrentUser"));
    if (!fn) {
        SetLastError(ERROR_PROC_NOT_FOUND);
        return FALSE;
    }
    return fn(proxyConfig);
}

extern "C" BOOL WINAPI DllMain(HINSTANCE selfModule, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(selfModule);
        FinleyModStart(selfModule);
    }
    return TRUE;
}
