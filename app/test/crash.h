#pragma once
// Says where a test program crashed. addr2line -e tests.exe turns the addresses of the program into lines.
#include <windows.h>
#include <cstdio>

inline void crashPlace(const char* name, DWORD at) {
    MEMORY_BASIC_INFORMATION m{};
    if (!VirtualQuery((void*)at, &m, sizeof m) || m.State != MEM_COMMIT || !(m.Protect & 0xF0) || m.Type != MEM_IMAGE) return;
    char file[MAX_PATH] = "";
    GetModuleFileNameA((HMODULE)m.AllocationBase, file, MAX_PATH);
    const char* last = strrchr(file, '\\');
    printf("  %s %08lX %s+%lX\n", name, at, last ? last + 1 : file, at - (DWORD)m.AllocationBase);
}
inline LONG WINAPI crashed(EXCEPTION_POINTERS* e) {
    const EXCEPTION_RECORD& r = *e->ExceptionRecord;
    const CONTEXT& c = *e->ContextRecord;
    printf("  FAIL crashed with %08lX at %08lX", r.ExceptionCode, (DWORD)r.ExceptionAddress);
    if (r.NumberParameters > 1) printf(", address %08lX", (DWORD)r.ExceptionInformation[1]);
    printf("\n  eax %08lX ebx %08lX ecx %08lX edx %08lX esi %08lX edi %08lX ebp %08lX esp %08lX\n", c.Eax, c.Ebx, c.Ecx, c.Edx, c.Esi, c.Edi, c.Ebp, c.Esp);
    crashPlace("at", c.Eip);
    MEMORY_BASIC_INFORMATION m{};
    VirtualQuery((void*)c.Esp, &m, sizeof m);
    DWORD end = (DWORD)m.BaseAddress + (DWORD)m.RegionSize;
    int n = 0;
    for (DWORD p = c.Esp & ~3u; p + 4 <= end && n < 400; p += 4, n++) crashPlace("on the stack", *(DWORD*)p);
    fflush(stdout);
    ExitProcess(3);
}
inline void tellCrashes() { SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX); SetUnhandledExceptionFilter(crashed); }
