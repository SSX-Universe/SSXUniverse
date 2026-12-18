// A diagnostic: a hardware write watchpoint on every thread of the process (Windows x64 only). When the watched
// bytes are written, the writer's instruction address and return address are printed; symbolise them with
// llvm-symbolizer against the game library. Not used by the game; call port::debug_watch from a temporary hook.
#include "debugwatch.h"

#include <stdio.h>

#if defined(_WIN32) && defined(_M_X64)
#include <windows.h>
#include <tlhelp32.h>

namespace {

void* g_addr;

LONG CALLBACK watch_handler(EXCEPTION_POINTERS* e)
{
    if (e->ExceptionRecord->ExceptionCode == EXCEPTION_SINGLE_STEP && (e->ContextRecord->Dr6 & 1)) {
        fprintf(stderr, "[ssx3ar] WATCH %p written at rip %p (thread %lu, value now %016llx)\n", g_addr,
                (void*)e->ContextRecord->Rip, GetCurrentThreadId(), *(unsigned long long*)g_addr);
        e->ContextRecord->Dr6 = 0;
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

DWORD WINAPI arm_all(void*)
{
    DWORD self = GetCurrentThreadId();
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    THREADENTRY32 te;
    te.dwSize = sizeof(te);
    for (BOOL ok = Thread32First(snap, &te); ok; ok = Thread32Next(snap, &te)) {
        if (te.th32OwnerProcessID != GetCurrentProcessId() || te.th32ThreadID == self) continue;
        HANDLE t = OpenThread(THREAD_GET_CONTEXT | THREAD_SET_CONTEXT | THREAD_SUSPEND_RESUME, FALSE, te.th32ThreadID);
        if (!t) continue;
        SuspendThread(t);
        CONTEXT c = {};
        c.ContextFlags = CONTEXT_DEBUG_REGISTERS;
        GetThreadContext(t, &c);
        c.Dr0 = (DWORD64)g_addr;
        c.Dr7 = 1 | (1u << 16) | (3u << 18); // local enable, break on write, 8 bytes
        SetThreadContext(t, &c);
        ResumeThread(t);
        CloseHandle(t);
    }
    CloseHandle(snap);
    return 0;
}

} // namespace

void port::debug_watch(void* addr)
{
    static bool installed = false;
    if (!installed) {
        installed = true;
        AddVectoredExceptionHandler(1, watch_handler);
    }
    g_addr = (void*)((uintptr_t)addr & ~(uintptr_t)7);
    fprintf(stderr, "[ssx3ar] WATCH armed on %p\n", g_addr);
    HANDLE h = CreateThread(0, 0, arm_all, 0, 0, 0);
    WaitForSingleObject(h, INFINITE);
    CloseHandle(h);
}
#else
void port::debug_watch(void*) {}
#endif
