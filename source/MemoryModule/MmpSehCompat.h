#pragma once

#include <windows.h>

#if defined(_MSC_VER)

#define MMP_TRY                     __try {
#define MMP_EXCEPT(filter)          } __except (filter) {
#define MMP_END_EXCEPT              }
#define MMP_GET_EXCEPTION_CODE()    GetExceptionCode()
#define MMP_LEAVE                   __leave

#define MMP_FINALLY_TRY             __try {
#define MMP_FINALLY_BEGIN           } __finally {
#define MMP_FINALLY_END             }
#define MMP_FINALLY_LEAVE           __leave

#else

#include <setjmp.h>
#include <utility>

template <typename F>
struct MmpScopeExit {
    F fn;
    ~MmpScopeExit() { fn(); }
};
template <typename F>
MmpScopeExit<F> MmpMakeScopeExit(F&& f) { return MmpScopeExit<F>{std::forward<F>(f)}; }

#define MMP_CONCAT_INNER(a, b) a##b
#define MMP_CONCAT(a, b) MMP_CONCAT_INNER(a, b)

#define MMP_FINALLY_TRY                                     \
    {                                                       \
        __label__ _mmp_finally_leave;                       \
        (void)&&_mmp_finally_leave;                         \
        {                                                   \
            {

#define MMP_FINALLY_BEGIN                                   \
            }                                               \
            _mmp_finally_leave:;                            \
        }                                                   \
        auto _mmp_finally_fn = [&]() {

#define MMP_FINALLY_END                                     \
        };                                                  \
        struct _MmpScopeExit {                              \
            decltype(_mmp_finally_fn)& fn;                  \
            ~_MmpScopeExit() { fn(); }                      \
        } _mmp_scope_exit{_mmp_finally_fn};                 \
    }

#define MMP_FINALLY_LEAVE goto _mmp_finally_leave

struct MmpSehFrame {
    jmp_buf env;
    DWORD exceptionCode;
    MmpSehFrame* prev;
};

inline thread_local MmpSehFrame* g_mmpSehTop = nullptr;
inline PVOID g_mmpVehHandle = nullptr;

inline LONG CALLBACK MmpVectoredHandler(PEXCEPTION_POINTERS ep) {
    if (g_mmpSehTop && (ep->ExceptionRecord->ExceptionFlags & EXCEPTION_NONCONTINUABLE) == 0) {
        DWORD code = ep->ExceptionRecord->ExceptionCode;
        if (code == static_cast<DWORD>(EXCEPTION_ACCESS_VIOLATION) ||
            code == static_cast<DWORD>(EXCEPTION_IN_PAGE_ERROR) ||
            code == static_cast<DWORD>(EXCEPTION_ILLEGAL_INSTRUCTION) ||
            code == static_cast<DWORD>(EXCEPTION_INT_DIVIDE_BY_ZERO) ||
            code == static_cast<DWORD>(EXCEPTION_STACK_OVERFLOW) ||
            (code & 0xC0000000) == 0xC0000000) {
            g_mmpSehTop->exceptionCode = code;
            longjmp(g_mmpSehTop->env, 1);
        }
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

inline void MmpEnsureVehInstalled() {
    if (!g_mmpVehHandle) {
        PVOID h = AddVectoredExceptionHandler(1, MmpVectoredHandler);
        if (InterlockedCompareExchangePointer(&g_mmpVehHandle, h, nullptr) != nullptr && h) {
            RemoveVectoredExceptionHandler(h);
        }
    }
}

#define MMP_TRY                                             \
    do {                                                    \
        __label__ _mmp_seh_leave;                           \
        (void)&&_mmp_seh_leave;                             \
        MmpEnsureVehInstalled();                            \
        MmpSehFrame _mmp_frame;                             \
        _mmp_frame.exceptionCode = 0;                       \
        _mmp_frame.prev = g_mmpSehTop;                      \
        g_mmpSehTop = &_mmp_frame;                          \
        if (setjmp(_mmp_frame.env) == 0) {                  \
            {

#define MMP_LEAVE goto _mmp_seh_leave

#define MMP_EXCEPT(filter)                                  \
            }                                               \
            _mmp_seh_leave:;                                \
            g_mmpSehTop = _mmp_frame.prev;                  \
        } else {                                            \
            g_mmpSehTop = _mmp_frame.prev;                  \
            DWORD _mmp_filter = (filter);                   \
            if (_mmp_filter != 0) {

#define MMP_END_EXCEPT                                      \
            } else {                                        \
                RaiseException(_mmp_frame.exceptionCode, 0, 0, nullptr); \
            }                                               \
        }                                                   \
    } while (0);

#define MMP_GET_EXCEPTION_CODE() (_mmp_frame.exceptionCode)

#endif
