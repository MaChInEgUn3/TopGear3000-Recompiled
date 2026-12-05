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
   home space), then a call, so fn starts as any function does. The callee-saved registers are
   cleared first: fn's first frames keep them on the new stack, and the thread's values there
   (addresses on its own stack and heap) would be copied by a save state for nothing (docs/
   DECISIONS.md, "Save states, phase 2"). */
__attribute__((noinline, noipa, noreturn)) static void start_on(char* top, void (*fn)(void)) {
#if defined(__x86_64__)
    __asm__ volatile("mov %0, %%rsp\n\t"
                     "xor %%ebx, %%ebx\n\txor %%ebp, %%ebp\n\t"
                     "xor %%r12d, %%r12d\n\txor %%r13d, %%r13d\n\txor %%r14d, %%r14d\n\txor %%r15d, %%r15d\n\t"
#if defined(_WIN32)
                     "xor %%esi, %%esi\n\txor %%edi, %%edi\n\t"
                     "pxor %%xmm6, %%xmm6\n\tpxor %%xmm7, %%xmm7\n\tpxor %%xmm8, %%xmm8\n\tpxor %%xmm9, %%xmm9\n\t"
                     "pxor %%xmm10, %%xmm10\n\tpxor %%xmm11, %%xmm11\n\tpxor %%xmm12, %%xmm12\n\t"
                     "pxor %%xmm13, %%xmm13\n\tpxor %%xmm14, %%xmm14\n\tpxor %%xmm15, %%xmm15\n\t"
#endif
                     "call *%1\n\tud2"
                     :
                     : "d"(top), "a"(fn)
                     : "memory");
#elif defined(__i386__)
    __asm__ volatile("mov %0, %%esp\n\txor %%ebx, %%ebx\n\txor %%esi, %%esi\n\txor %%edi, %%edi\n\t"
                     "xor %%ebp, %%ebp\n\tcall *%1\n\tud2"
                     :
                     : "d"(top), "a"(fn)
                     : "memory");
#else
    __asm__ volatile("mov sp, %0\n\t"
                     "mov x19, xzr\n\tmov x20, xzr\n\tmov x21, xzr\n\tmov x22, xzr\n\tmov x23, xzr\n\t"
                     "mov x24, xzr\n\tmov x25, xzr\n\tmov x26, xzr\n\tmov x27, xzr\n\tmov x28, xzr\n\t"
                     "mov x29, xzr\n\tmovi d8, #0\n\tmovi d9, #0\n\tmovi d10, #0\n\tmovi d11, #0\n\t"
                     "movi d12, #0\n\tmovi d13, #0\n\tmovi d14, #0\n\tmovi d15, #0\n\tblr %1\n\tbrk #0"
                     :
                     : "r"(top), "r"(fn)
                     : "memory");
#endif
    __builtin_unreachable();
}

/* The calling function's stack pointer, for coro_ctx.sp. */
#if defined(__x86_64__)
#define READ_SP(v) __asm__ volatile("mov %%rsp, %0" : "=r"(v))
#elif defined(__i386__)
#define READ_SP(v) __asm__ volatile("mov %%esp, %0" : "=r"(v))
#else
#define READ_SP(v) __asm__ volatile("mov %0, sp" : "=r"(v))
#endif

__attribute__((noinline, noipa)) void coro_start(coro_ctx* from, void* lo, size_t size, void (*fn)(void)) {
    char* top = (char*)(((uintptr_t)lo + size) & ~(uintptr_t)15u) - 32;
    enter_stack(lo, size);
    READ_SP(from->sp);
    if (__builtin_setjmp(from->jb) == 0) {
        start_on(top, fn);
    }
}

__attribute__((noinline, noipa)) void coro_switch(coro_ctx* from, const coro_ctx* to, void* to_lo, size_t to_size) {
    enter_stack(to_lo, to_size);
    READ_SP(from->sp);
    if (__builtin_setjmp(from->jb) == 0) {
        jump_raw(to->jb);
    }
}

__attribute__((noinline, noipa, noreturn)) void coro_jump(const coro_ctx* to, void* to_lo, size_t to_size) {
    enter_stack(to_lo, to_size);
    jump_raw(to->jb);
}

static _Alignas(64) unsigned char s_game_stack[CORO_GAME_STACK_SIZE];

unsigned char* coro_game_stack(void) {
    return s_game_stack;
}

bool coro_on_own_stack(uintptr_t sp) {
    return s_lo != NULL && sp >= (uintptr_t)s_lo && sp < (uintptr_t)s_hi;
}
