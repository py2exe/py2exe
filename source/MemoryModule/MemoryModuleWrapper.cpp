#include "stdafx.h"

#include "MemoryModuleWrapper.h"
#include "Initialize.h"
#include "LoadDllMemoryApi.h"

#include <stdio.h>
#include <string.h>
#include <wchar.h>

static __declspec(thread) CustomLoadLibraryFunc tl_loadLib = nullptr;
static __declspec(thread) CustomFreeLibraryFunc tl_freeLib = nullptr;
static __declspec(thread) void* tl_userdata = nullptr;

static MM_IAT_RESOLVER s_py2exeResolver = {};
static bool s_resolverRegistered = false;

static HMODULE WINAPI BridgeLoadLibraryA(LPCSTR lpLibFileName) {
    // Fast-path: return immediately if already mapped in the process PEB
    HMODULE existing = GetModuleHandleA(lpLibFileName);
    if (existing) {
        return existing;
    }

    if (tl_loadLib) {
        HMODULE mod = tl_loadLib(lpLibFileName, tl_userdata);
        if (mod) {
            return mod;
        }
    }
    return LoadLibraryA(lpLibFileName);
}

static BOOL WINAPI BridgeFreeLibrary(HMODULE hLibModule) {
    if (tl_freeLib) {
        tl_freeLib(hLibModule, tl_userdata);
        return TRUE;
    }
    return FreeLibrary(hLibModule);
}

extern "C" void MemModuleInit(void) {
    NTSTATUS initStatus = MmInitialize();

#ifdef VERBOSE
    if (!NT_SUCCESS(initStatus)) {
        fprintf(stderr, "[MemoryModulePP] MmInitialize() failed: NTSTATUS=0x%08lX\n",
                (unsigned long)initStatus);
        fflush(stderr);
    }
#endif

    // Insert a real resolver node into MmpIatResolverList (MmpIatResolverHead is a sentinel node)
    if (MmpGlobalDataPtr && MmpGlobalDataPtr->MmpIat && !s_resolverRegistered) {
        EnterCriticalSection(&MmpGlobalDataPtr->MmpIat->MmpIatResolverListLock);
        s_py2exeResolver.LoadLibraryProv = BridgeLoadLibraryA;
        s_py2exeResolver.FreeLibraryProv = BridgeFreeLibrary;
        InsertHeadList(
            &MmpGlobalDataPtr->MmpIat->MmpIatResolverHead.InMmpIatResolverList,
            &s_py2exeResolver.InMmpIatResolverList
        );
        s_resolverRegistered = true;
        LeaveCriticalSection(&MmpGlobalDataPtr->MmpIat->MmpIatResolverListLock);
    }
}

extern "C" void MemModuleCleanup(void) {
    if (MmpGlobalDataPtr && MmpGlobalDataPtr->MmpIat && s_resolverRegistered) {
        EnterCriticalSection(&MmpGlobalDataPtr->MmpIat->MmpIatResolverListLock);
        RemoveEntryList(&s_py2exeResolver.InMmpIatResolverList);
        s_resolverRegistered = false;
        LeaveCriticalSection(&MmpGlobalDataPtr->MmpIat->MmpIatResolverListLock);
    }
    MmCleanup();
}

extern "C" HMEMORYMODULE MemoryLoadLibraryExNamed(
    LPCSTR name,
    const void* data, size_t size,
    CustomAllocFunc, CustomFreeFunc,
    CustomLoadLibraryFunc loadLibraryFn,
    CustomGetProcAddressFunc,
    CustomFreeLibraryFunc freeLibraryFn,
    void* userdata
) {
    // Save previous TLS state to support recursive dependency loads (e.g., _ctypes.pyd -> libffi-8.dll)
    CustomLoadLibraryFunc prevLoad = tl_loadLib;
    CustomFreeLibraryFunc prevFree = tl_freeLib;
    void* prevData = tl_userdata;

    tl_loadLib = loadLibraryFn;
    tl_freeLib = freeLibraryFn;
    tl_userdata = userdata;

    HMEMORYMODULE hMod = nullptr;

    wchar_t wModName[MAX_PATH] = {0};
    wchar_t wFullName[MAX_PATH] = {0};

    if (name && name[0]) {
        const char* base = strrchr(name, '\\');
        const char* fwd = strrchr(name, '/');
        if (fwd && (!base || fwd > base)) {
            base = fwd;
        }
        base = base ? base + 1 : name;
        MultiByteToWideChar(CP_UTF8, 0, base, -1, wModName, MAX_PATH);
    } else {
        swprintf_s(wModName, L"py2exe_mem_%p.dll", data);
    }

    // Build wFullName in the same directory as the running .exe so Windows path APIs accept it
    GetModuleFileNameW(nullptr, wFullName, MAX_PATH);
    wchar_t* lastSlash = wcsrchr(wFullName, L'\\');
    if (lastSlash) {
        *(lastSlash + 1) = L'\0';
        wcscat_s(wFullName, MAX_PATH, wModName);
    } else {
        wcscpy_s(wFullName, MAX_PATH, wModName);
    }

    NTSTATUS status = LdrLoadDllMemoryExW(
        &hMod,
        nullptr,
        LOAD_FLAGS_PASS_IMAGE_CHECK,
        const_cast<void*>(data),
        0,
        wModName,
        wFullName
    );

#ifdef VERBOSE
    if (!NT_SUCCESS(status)) {
        fprintf(stderr, "[MemoryModulePP] LdrLoadDllMemoryExW('%ls') failed: NTSTATUS=0x%08lX\n",
                wModName, (unsigned long)status);
        fflush(stderr);
    }
#endif

    tl_loadLib = prevLoad;
    tl_freeLib = prevFree;
    tl_userdata = prevData;

    return NT_SUCCESS(status) ? hMod : nullptr;
}

extern "C" HMEMORYMODULE MemoryLoadLibraryEx(
    const void* data, size_t size,
    CustomAllocFunc allocFn, CustomFreeFunc freeFn,
    CustomLoadLibraryFunc loadLibraryFn,
    CustomGetProcAddressFunc getProcAddressFn,
    CustomFreeLibraryFunc freeLibraryFn,
    void* userdata
) {
    return MemoryLoadLibraryExNamed(
        nullptr,
        data, size,
        allocFn, freeFn,
        loadLibraryFn, getProcAddressFn, freeLibraryFn,
        userdata
    );
}

extern "C" FARPROC MemoryGetProcAddress(HMEMORYMODULE mod, LPCSTR name) {
    return GetProcAddress(mod, name);
}

extern "C" LPVOID MemoryDefaultAlloc(LPVOID address, SIZE_T size, DWORD allocationType, DWORD protect, void*) {
    return VirtualAlloc(address, size, allocationType, protect);
}

extern "C" BOOL MemoryDefaultFree(LPVOID lpAddress, SIZE_T dwSize, DWORD dwFreeType, void*) {
    return VirtualFree(lpAddress, dwSize, dwFreeType);
}
