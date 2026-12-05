// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef TG3000_SAVESTATE_H
#define TG3000_SAVESTATE_H

/* Save states inside one session (docs/DECISIONS.md, "Save states (in-session)"): a snapshot of
   the port's own program state at the top of a refresh, where the game's code is waiting for the
   next frame. No emulation: the game is the port's C program, and what is copied is that
   program's memory: (a) the game-state modules' globals, placed by the linker in two sections of
   their own (port/platform/savestate_*.ld: the decomp's library, the screens, the sound player,
   the assets, frame.c ...), (b) the state heap below (the blocks those modules free and allocate
   again while playing), (c) the main thread's stack from port_run down to the save point. A load
   writes the three back and jumps into the saved stack, which returns from savestate_save a
   second time. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* A variable of a saved module that a load must leave as it is: SDL handles, buffers the
   presentation reallocates, the player's settings, the pacing, test output files. */
#if defined(_WIN32)
#define PORT_UNSAVED __attribute__((section(".data$tgkeep")))
#else
#define PORT_UNSAVED __attribute__((section(".data.tgkeep")))
#endif

/* The state heap: a fixed arena owned by the port, saved and restored with the state. For the
   saved modules' blocks that are freed and allocated again while playing (the sound sets, the VS
   panels' arrangement); a pointer to one of these blocks may only be kept in saved memory. */
void* state_heap_alloc(size_t size);
void state_heap_free(void* p);

/* port_run, before the game's code runs: the highest address of the stack that belongs to the
   game (port_run's own frame). `check` is an address that must lie in the saved sections (g_ram):
   if it does not, the build placed the sections wrongly and save states stay off. */
void savestate_init(void* stack_top, const void* check);
bool savestate_available(void);

/* The slots, in memory for the session (phase 1.5): F5 saves to the current one, F9 loads it,
   F6 / F7 or the menu's Save states section choose it. */
#define SAVESTATE_SLOTS 10

/* Save to `slot` (0 .. SAVESTATE_SLOTS - 1), labelled with the screen shown and the session's
   refresh count. Returns 0 after saving, 1 when a load resumed here (the second return), -1 when
   save states are not available, -2 when memory for the copy could not be had (the slot keeps its
   last state). Call only from a save point: the top of a refresh, or the menu's pause there. */
int savestate_save(int slot, const char* screen, unsigned long frame);
bool savestate_have(int slot);
/* Back to the state in `slot`; returns only if there is none. */
void savestate_load(int slot);
int savestate_current_slot(void);
void savestate_set_current_slot(int slot); /* wraps around */
int savestate_loaded_slot(void);           /* the slot the last load came from, -1 before any */
/* A slot's label: false when it is empty. */
bool savestate_slot_info(int slot, char* screen, size_t n, unsigned long* frame);
/* "empty", or the screen and the session's time (h:mm:ss) when it was saved. */
void savestate_describe(int slot, char* out, size_t n);

/* For a menu (any shape): plain calls, safe from the menu's drawing code. A save or load asked
   here is only a request: the next save point (the top of a refresh, or the pause) takes it, and
   the notice on the picture says what happened. */
int savestate_slot_count(void);       /* SAVESTATE_SLOTS */
void savestate_ask_save(int slot);    /* -1: the current slot */
void savestate_ask_load(int slot);    /* -1: the current slot; an empty slot says "Nothing in slot N" */

/* The save point's requests: F5 / F9 (frame.c's event loop), the menu, or --state-test's frames.
   `slot` -1: the current slot. */
enum { SAVESTATE_NONE = 0, SAVESTATE_SAVE = 1, SAVESTATE_LOAD = 2, SAVESTATE_RESET = 3 };

/* Reset (the menu's Game > Reset game; docs/DECISIONS.md, "Reset"): back to the port's own state
   at its first refresh, a hidden snapshot taken there. Not one of the slots: no menu entry, no
   F6 / F7 step, no "slot N" notice, and savestate_loaded_slot() reads -1 after it. */
/* At every save point at the top of a refresh: the first call takes the snapshot (quietly);
   later calls return -3 at once. Returns 1 when a reset resumed here (the second return), 0 after
   taking it, -1 / -2 as savestate_save (no reset in this session then). */
int savestate_boot(unsigned long frame);
bool savestate_can_reset(void);
void savestate_ask_reset(void);
/* Back to the first refresh; returns only if there is no snapshot of it. */
void savestate_reset(void);
/* Test only (--reset-test LOAD): a reset at the top of refresh LOAD, then the refreshes from the
   first one to LOAD-1 must run again exactly as the first time (as --state-test checks them). */
void savestate_set_reset_test(unsigned long load_frame);
void savestate_request(int what, int slot);
bool savestate_pending(void);
int savestate_take_request(unsigned long frame, int* slot);
/* The player's feedback: a notice on the picture (overlay_toast) and the window's title for two
   seconds; stdout; a debug report's line. */
void savestate_notify(void* sdl_window, unsigned long frame, const char* what);

/* Test only (--state-test SAVE LOAD): save at the top of refresh SAVE, load at the top of refresh
   LOAD, then check that the refreshes SAVE..LOAD-1 run again exactly as the first time (picture,
   game memory, sound message, mixer output). */
void savestate_set_test(unsigned long save_frame, unsigned long load_frame);
void savestate_frame_end(void* sdl_window, unsigned long frame, const uint32_t* picture, size_t picture_words,
                         const uint8_t* ram, size_t ram_size, const uint8_t sound_msg[16], uint64_t mixer_hash);

#endif
