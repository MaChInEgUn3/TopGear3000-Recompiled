// SPDX-License-Identifier: GPL-3.0-or-later

/* A crash's last words (crash.h): on a fault, one line to stderr with the frame, the fault and
   where it happened in the program (the address relative to the program's base, which addr2line
   turns into a source line), then the program ends as it would have. For the rare faults seen
   only in a full test run; a tester's crash leaves the same line. */

#if !defined(_WIN32) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE  /* sigaction, siginfo_t and backtrace under a strict C standard */
#endif

#include "crash.h"

#include <stdint.h>
#include <stdio.h>

#include "coroutine.h"
#include "port.h"

#ifdef _WIN32
#include <windows.h>

static LONG WINAPI crash_filter(EXCEPTION_POINTERS* info) {
    const EXCEPTION_RECORD* r = info->ExceptionRecord;
    const HMODULE base = GetModuleHandleA(NULL);
    const uintptr_t at = (uintptr_t)r->ExceptionAddress;
    HMODULE in = NULL;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       (LPCSTR)r->ExceptionAddress, &in);
    char module[MAX_PATH] = "?";
    if (in != NULL) {
        GetModuleFileNameA(in, module, sizeof module);
    }
    fprintf(stderr, "FATAL (frame %lu): crash %08lX at %s+0x%llx (thread %lu)",
            port_frame_number(), (unsigned long)r->ExceptionCode, module,
            (unsigned long long)(at - (uintptr_t)(in != NULL ? in : base)), (unsigned long)GetCurrentThreadId());
    if (r->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && r->NumberParameters >= 2) {
        fprintf(stderr, ", %s 0x%llx", r->ExceptionInformation[0] ? "writing" : "reading",
                (unsigned long long)r->ExceptionInformation[1]);
    }
    fprintf(stderr, "\n");
    /* the return addresses on the faulting thread's stack that fall in the program */
    const CONTEXT* c = info->ContextRecord;
#if defined(_M_X64) || defined(__x86_64__)
    const uintptr_t* sp = (const uintptr_t*)c->Rsp;
#else
    const uintptr_t* sp = (const uintptr_t*)c->Esp;
#endif
    const uintptr_t lo = (uintptr_t)base;
    IMAGE_DOS_HEADER* dos = (IMAGE_DOS_HEADER*)base;
    IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)((char*)base + dos->e_lfanew);
    const uintptr_t hi = lo + nt->OptionalHeader.SizeOfImage;
    int shown = 0;
    fprintf(stderr, "FATAL stack (program offsets):");
    for (int i = 0; i < 4096 && shown < 16; ++i) {
        uintptr_t v;
        if (IsBadReadPtr(sp + i, sizeof v)) {
            break;
        }
        v = sp[i];
        if (v > lo && v < hi) {
            fprintf(stderr, " 0x%llx", (unsigned long long)(v - lo));
            ++shown;
        }
    }
    fprintf(stderr, "\n");
    fflush(stderr);
    return EXCEPTION_CONTINUE_SEARCH;
}

/* A fault on a stack of the port's own (coroutine.h: the game's code's, the two-task screens'
   second task's): Windows' search for a handler cannot walk from such a stack back to the
   thread's start, so the filter above is never called (seen on a small program); a vectored
   handler sees the fault first. Only faults on those stacks, only the kinds no code of the port
   handles (SDL, the drivers and the menu run on the thread's own stack). */
static LONG WINAPI crash_vectored(EXCEPTION_POINTERS* info) {
    const DWORD code = info->ExceptionRecord->ExceptionCode;
    const bool fault = code == EXCEPTION_ACCESS_VIOLATION || code == EXCEPTION_ILLEGAL_INSTRUCTION
                       || code == EXCEPTION_INT_DIVIDE_BY_ZERO || code == EXCEPTION_STACK_OVERFLOW
                       || code == EXCEPTION_PRIV_INSTRUCTION || code == EXCEPTION_ARRAY_BOUNDS_EXCEEDED;
#if defined(_M_X64) || defined(__x86_64__)
    const uintptr_t sp = (uintptr_t)info->ContextRecord->Rsp;
#else
    const uintptr_t sp = (uintptr_t)info->ContextRecord->Esp;
#endif
    if (fault && coro_on_own_stack(sp)) {
        crash_filter(info);
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

void crash_handler_install(void) {
    SetUnhandledExceptionFilter(crash_filter);
    AddVectoredExceptionHandler(0, crash_vectored);
}

#else
#include <signal.h>
#include <string.h>
#include <unistd.h>
#if defined(__GLIBC__)
#include <execinfo.h>
#endif

static void crash_signal(int sig, siginfo_t* si, void* uc) {
    (void)uc;
    fprintf(stderr, "FATAL (frame %lu): signal %d at address %p\n", port_frame_number(), sig, si->si_addr);
#if defined(__GLIBC__)
    void* frames[24];
    const int n = backtrace(frames, 24);
    backtrace_symbols_fd(frames, n, 2);
#endif
    fflush(stderr);
    signal(sig, SIG_DFL);
    raise(sig);
}

void crash_handler_install(void) {
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_sigaction = crash_signal;
    sa.sa_flags = SA_SIGINFO | SA_RESETHAND;
    sigaction(SIGSEGV, &sa, NULL);
    sigaction(SIGBUS, &sa, NULL);
    sigaction(SIGILL, &sa, NULL);
    sigaction(SIGFPE, &sa, NULL);
}
#endif
