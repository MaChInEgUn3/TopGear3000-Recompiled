// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef TG3000_SAVESTATE_H
#define TG3000_SAVESTATE_H

/* Save states (docs/DECISIONS.md, "Save states (in-session)", "phase 1.5", "phase 2"): a snapshot
   of the port's own program state at the top of a refresh, where the game's code is waiting for
   the next frame. No emulation: the game is the port's C program, and what is copied is that
   program's memory: (a) the game-state modules' globals, placed by the linker in two sections of
   their own (port/platform/savestate_*.ld: the decomp's library, the screens, the sound player,
   the assets, frame.c ...), (b) the state heap below (the blocks those modules free and allocate
   again while playing), (c) the game's own stack (coroutine.h) from where its code waits up to
   its top. The refresh runs on the thread's own stack, so a load writes the three back while the
   game waits, and the refresh goes on from the loaded state.

   Phase 2: the slots are also kept on disk (savestate_use_dir), next to tg3000.ini, and read back
   in the next run. Every address in a state is the same in every run of the same program (the
   program not moved by address randomisation, the game's stack and everything saved memory points
   to in the program's own memory); a file is refused, with a notice and nothing changed, unless
   the program, the cartridge, the addresses and the file's digest all match. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* A variable of a saved module that a load must leave as it is: SDL handles, buffers the
   presentation reallocates, the player's settings, the pacing, test output files, and anything
   that is this process's own (a C library jump buffer, a file name from the command line). */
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

/* Blocks made once at start and never freed (the assets assets_init unpacks from the ROM): in
   the program's own memory, so at the same address in every run; their contents are checked
   when a file is loaded. Not saved with a state (they never change). */
void* port_fixed_alloc(size_t size);

/* port_run, before the game's code runs: the game's stack (coroutine.h), its context (a
   coro_ctx: where it waits for a refresh), and `check`, an address that must lie in the saved
   sections (g_ram): if it does not, the build placed the sections wrongly and save states stay
   off. */
void savestate_init(void* game_stack, size_t game_stack_size, const void* game_ctx, const void* check);
bool savestate_available(void);

/* The slots (phase 1.5): F5 saves to the current one, F9 loads it, F6 / F7 or the menu's Save
   states section choose it. */
#define SAVESTATE_SLOTS 10

/* Phase 2: keep the slots in `dir` (created if missing) and list what it holds. A player's run
   (main.c: the folder of tg3000.ini) or a test (--state-dir). Without it the slots are for the
   session only. Call after the ROM is read. */
void savestate_use_dir(const char* dir);

/* Save to `slot` (0 .. SAVESTATE_SLOTS - 1), labelled with the screen shown and the session's
   refresh count. Returns 0 after saving (and writing the file when slots are kept on disk), 1
   when saved but kept for this session only (savestate_last_note says why), -1 when save states
   are not available, -2 when memory for the copy could not be had (the slot keeps its last
   state). Call only from the save point: the top of a refresh, or the menu's pause there. */
int savestate_save(int slot, const char* screen, unsigned long frame);
/* Something to load in `slot`: in memory, or a file on disk (perhaps one that will be refused). */
bool savestate_have(int slot);
/* Before a load: the slot's state ready in memory (a file read and checked); false when it is
   refused (savestate_last_note: the notice). Nothing is changed either way. */
bool savestate_load_ready(int slot);
/* Back to the state in `slot` (after savestate_load_ready); false if there is none. */
bool savestate_load(int slot);
/* The last refusal or session-only reason, as a notice ("Slot 3 was saved by a different build"). */
const char* savestate_last_note(void);
int savestate_current_slot(void);
void savestate_set_current_slot(int slot); /* wraps around */
int savestate_loaded_slot(void);           /* the slot the last load came from, -1 before any */
/* A slot's label: false when it is empty (or holds a refused file). */
bool savestate_slot_info(int slot, char* screen, size_t n, unsigned long* frame);
/* "empty", the screen and the session's time (h:mm:ss) when it was saved, or why its file
   cannot be loaded. */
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
   at its first refresh, a hidden snapshot taken there (never written to disk). Not one of the
   slots: no menu entry, no F6 / F7 step, no "slot N" notice, and savestate_loaded_slot() reads -1
   after it. */
/* At every save point at the top of a refresh: the first call takes the snapshot (quietly);
   later calls return -3 at once. Returns 0 after taking it, -1 / -2 as savestate_save (no reset
   in this session then). */
int savestate_boot(unsigned long frame);
bool savestate_can_reset(void);
void savestate_ask_reset(void);
/* Back to the first refresh; false if there is no snapshot of it. */
bool savestate_reset(void);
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
/* Test only, with --state-dir (phase 2, docs/DECISIONS.md): "save SAVE END" saves slot 1 to disk
   at refresh SAVE and records the refreshes SAVE..END-1 in the folder; "load AT" (another
   process) loads slot 1 from disk at refresh AT, then the recorded refreshes must run again
   exactly; "build SAVE AT" / "damage SAVE AT" save at SAVE, change the file (another build's
   program digest, the digest kept right / one byte of the memory) and ask for it at AT: it must
   be refused with its notice and the game go on. */
void savestate_set_file_test(const char* mode, unsigned long a, unsigned long b);
void savestate_frame_end(void* sdl_window, unsigned long frame, const uint32_t* picture, size_t picture_words,
                         const uint8_t* ram, size_t ram_size, const uint8_t sound_msg[16], uint64_t mixer_hash);

#ifdef __cplusplus
}
#endif

#endif
