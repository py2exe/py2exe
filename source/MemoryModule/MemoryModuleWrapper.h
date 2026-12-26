#pragma once

#include <windows.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef HMODULE HMEMORYMODULE;
typedef HMODULE HCUSTOMMODULE;
typedef LPVOID (*CustomAllocFunc)(LPVOID, SIZE_T, DWORD, DWORD, void*);
typedef BOOL (*CustomFreeFunc)(LPVOID, SIZE_T, DWORD, void*);
typedef HCUSTOMMODULE (*CustomLoadLibraryFunc)(LPCSTR, void*);
typedef FARPROC (*CustomGetProcAddressFunc)(HCUSTOMMODULE, LPCSTR, void*);
typedef void (*CustomFreeLibraryFunc)(HCUSTOMMODULE, void*);

void MemModuleInit(void);
void MemModuleCleanup(void);

HMEMORYMODULE MemoryLoadLibraryExNamed(
    LPCSTR name,
    const void* data, size_t size,
    CustomAllocFunc, CustomFreeFunc,
    CustomLoadLibraryFunc loadLibraryFn,
    CustomGetProcAddressFunc,
    CustomFreeLibraryFunc freeLibraryFn,
    void* userdata
);

FARPROC MemoryGetProcAddress(HMEMORYMODULE mod, LPCSTR name);
LPVOID MemoryDefaultAlloc(LPVOID address, SIZE_T size, DWORD allocationType, DWORD protect, void* userdata);
BOOL MemoryDefaultFree(LPVOID lpAddress, SIZE_T dwSize, DWORD dwFreeType, void* userdata);
BOOL MemoryFreeLibrary(HMODULE module);

#ifdef __cplusplus
}
#endif
