// SPDX-License-Identifier: GPL-3.0-or-later

/* Two contexts on one thread (coroutine.h). Proven first on its own (a small program at -O0, -O2,
   -O3 without frame pointer and -O3 with LTO, Windows: 400 switches with deep recursion on the
   second stack, its stack and context copied and written back mid-way and the same results
   after; the C library's longjmp on the thread's stack afterwards), then in the port.

   Every function that switches is `noipa`: with GCC's interprocedural register allocation
   (-fipa-ra, on at -O2) a caller in the same unit would keep values in registers the switch's
   own code does not touch, but the other context's code does (seen in the small program: -O2
   hung, -O2 -fno-ipa-ra did not). */

#include "coroutine.h"

#ifdef _WIN32
#include <windows.h>
#endif

#if !defined(__x86_64__) && !defined(__i386__) && !defined(__aarch64__)
#error "coroutine.c: the first entry onto a new stack has code for x86-64, x86 and AArch64 only"
#endif

/* The port-owned stack running now (none: the thread's own), and on Windows the thread's own
   limits while it is away. */
static char* s_lo;
static char* s_hi;
#ifdef _WIN32
static void* s_thread_base;
static void* s_thread_limit;
#endif

static void enter_stack(void* lo, size_t size) {
    char* const new_lo = (char*)lo;
    char* const new_hi = new_lo != NULL ? new_lo + size : NULL;
#ifdef _WIN32
    NT_TIB* tib = (NT_TIB*)NtCurrentTeb();
    if (s_lo == NULL && new_lo != NULL) {
        s_thread_base = tib->StackBase;
        s_thread_limit = tib->StackLimit;
    }
    if (new_lo != NULL) {
        tib->StackBase = new_hi;
        tib->StackLimit = new_lo;
    } else if (s_lo != NULL) {
        tib->StackBase = s_thread_base;
        tib->StackLimit = s_thread_limit;
    }
#endif
    s_lo = new_lo;
    s_hi = new_hi;
}

__attribute__((noinline, noipa, noreturn)) static void jump_raw(void* const* jb) {
    __builtin_longjmp((void**)jb, 1);
}

/* On the new stack: the stack pointer at its top (16-byte aligned, 32 bytes left for Windows'
   home space), then a call, so fn starts as any function does. */
__attribute__((noinline, noipa, noreturn)) static void start_on(char* top, void (*fn)(void)) {
#if defined(__x86_64__)
    __asm__ volatile("mov %0, %%rsp\n\tcall *%1\n\tud2" : : "r"(top), "r"(fn) : "memory");
#elif defined(__i386__)
    __asm__ volatile("mov %0, %%esp\n\tcall *%1\n\tud2" : : "r"(top), "r"(fn) : "memory");
#else
    __asm__ volatile("mov sp, %0\n\tblr %1\n\tbrk #0" : : "r"(top), "r"(fn) : "memory");
#endif
    __builtin_unreachable();
}

__attribute__((noinline, noipa)) void coro_start(coro_ctx* from, void* lo, size_t size, void (*fn)(void)) {
    char* top = (char*)(((uintptr_t)lo + size) & ~(uintptr_t)15u) - 32;
    enter_stack(lo, size);
    if (__builtin_setjmp(from->jb) == 0) {
        start_on(top, fn);
    }
}

__attribute__((noinline, noipa)) void coro_switch(coro_ctx* from, const coro_ctx* to, void* to_lo, size_t to_size) {
    enter_stack(to_lo, to_size);
    if (__builtin_setjmp(from->jb) == 0) {
        jump_raw(to->jb);
    }
}

__attribute__((noinline, noipa, noreturn)) void coro_jump(const coro_ctx* to, void* to_lo, size_t to_size) {
    enter_stack(to_lo, to_size);
    jump_raw(to->jb);
}

bool coro_on_own_stack(uintptr_t sp) {
    return s_lo != NULL && sp >= (uintptr_t)s_lo && sp < (uintptr_t)s_hi;
}
