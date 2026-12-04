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

/* Returns 0 after saving, 1 when a load resumed here (the second return), -1 when no state was
   saved (save states not available). Call only from the save point, the top of a refresh. */
int savestate_save(void);
bool savestate_have(void);
/* Back to the last saved state; returns only if there is none. */
void savestate_load(void);

/* The save point's requests: F5 / F9 (frame.c's event loop), or --state-test's frames. */
enum { SAVESTATE_NONE = 0, SAVESTATE_SAVE = 1, SAVESTATE_LOAD = 2 };
void savestate_request(int what);
int savestate_take_request(unsigned long frame);
/* The player's feedback (the window's title for two seconds; a debug report's line). */
void savestate_notify(void* sdl_window, unsigned long frame, const char* what);

/* Test only (--state-test SAVE LOAD): save at the top of refresh SAVE, load at the top of refresh
   LOAD, then check that the refreshes SAVE..LOAD-1 run again exactly as the first time (picture,
   game memory, sound message, mixer output). */
void savestate_set_test(unsigned long save_frame, unsigned long load_frame);
void savestate_frame_end(void* sdl_window, unsigned long frame, const uint32_t* picture, size_t picture_words,
                         const uint8_t* ram, size_t ram_size, const uint8_t sound_msg[16], uint64_t mixer_hash);

#endif
