// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef TG3000_COROUTINE_H
#define TG3000_COROUTINE_H

/* Two contexts on one thread, each on its own stack (docs/DECISIONS.md, "Save states, phase 1.5"):
   the two-task screens' second task runs on a stack the port owns (frame.c), switched with GCC's
   __builtin_setjmp / __builtin_longjmp (no emulation, no second thread). A context is plain
   memory: kept in a saved module, it comes back with a save state, and so does the stack it
   points into.

   A context's buffer is __builtin_setjmp's (frame pointer, resume label, stack pointer); the
   callee-saved registers are kept by the compiler in the frame of the function that switched.
   On Windows the thread's stack limits (the TEB's, as a fiber switch does) follow the switch.
   This file's own variables are not saved: they only describe the stack running now. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    void* jb[5];
    void* sp; /* the stack pointer where it was saved: the lowest live address of its stack */
} coro_ctx;

/* Save the current context in *from, then run fn from the top of the stack [lo, lo + size).
   fn must never return: it ends with coro_jump to a saved context. */
void coro_start(coro_ctx* from, void* lo, size_t size, void (*fn)(void));
/* Save the current context in *from and resume *to; returns when something resumes *from.
   `to_lo`/`to_size`: the stack *to runs on (NULL for the thread's own stack). */
void coro_switch(coro_ctx* from, const coro_ctx* to, void* to_lo, size_t to_size);
/* Resume *to for good (the current context is left behind). */
__attribute__((noreturn)) void coro_jump(const coro_ctx* to, void* to_lo, size_t to_size);

/* The game's own stack (docs/DECISIONS.md, "Save states, phase 2"): the game's code runs there,
   each refresh it asks for a switch back to the thread's own stack. In the program's own memory
   (not one of the saved modules: a save copies only its part in use), so at the same address in
   every run of the same program. */
#define CORO_GAME_STACK_SIZE ((size_t)1u << 20)
unsigned char* coro_game_stack(void);

/* For the crash report (crash.c): true when sp lies in the port-owned stack running now. */
bool coro_on_own_stack(uintptr_t sp);

#endif
