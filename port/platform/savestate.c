// SPDX-License-Identifier: GPL-3.0-or-later

/* Save states inside one session (savestate.h; docs/DECISIONS.md, "Save states (in-session)").
   This file is not one of the saved modules: its own variables (the slot, the requests, the
   test's records) live outside the saved sections, so a load leaves them as they are. */

#include "savestate.h"

#include <SDL3/SDL.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "overlay.h"
#include "port.h"

/* ---- The state heap ------------------------------------------------------------------------ */

/* A first-fit arena: each block a 16-byte header (payload size, in use) and its payload, one
   after the other from the start; g_heap_top is the end of the last block. Freed blocks are
   joined to the free blocks after them when the next allocation walks past. The few dozen blocks
   of a sound set make the walk short. Saved up to g_heap_top. */
#define STATE_HEAP_SIZE ((size_t)8u << 20)
#define HEAP_ALIGN 16u

typedef struct {
    uint32_t size;  /* payload bytes, a multiple of 16 */
    uint32_t used;
    uint64_t pad;
} heap_block;

static _Alignas(16) unsigned char g_heap[STATE_HEAP_SIZE];
static size_t g_heap_top;

static heap_block* block_at(size_t off) {
    return (heap_block*)(void*)(g_heap + off);
}

void* state_heap_alloc(size_t size) {
    if (size == 0u) {
        size = 1u;
    }
    if (size > STATE_HEAP_SIZE) {
        port_fatal("the state heap: a block larger than the heap");
    }
    const size_t need = (size + HEAP_ALIGN - 1u) & ~(size_t)(HEAP_ALIGN - 1u);
    size_t off = 0;
    while (off < g_heap_top) {
        heap_block* b = block_at(off);
        if (!b->used) {
            size_t next = off + sizeof(heap_block) + b->size;
            while (next < g_heap_top && !block_at(next)->used) {
                b->size += (uint32_t)(sizeof(heap_block) + block_at(next)->size);
                next = off + sizeof(heap_block) + b->size;
            }
            if (next >= g_heap_top) {
                g_heap_top = off;  /* a free run up to the top: give it back to the top */
                break;
            }
            if (b->size >= need) {
                if (b->size - need >= 2u * sizeof(heap_block)) {
                    heap_block* rest = block_at(off + sizeof(heap_block) + need);
                    rest->size = (uint32_t)(b->size - need - sizeof(heap_block));
                    rest->used = 0;
                    b->size = (uint32_t)need;
                }
                b->used = 1;
                return b + 1;
            }
        }
        off += sizeof(heap_block) + b->size;
    }
    if (g_heap_top + sizeof(heap_block) + need > STATE_HEAP_SIZE) {
        port_fatal("the state heap is full");
    }
    heap_block* b = block_at(g_heap_top);
    b->size = (uint32_t)need;
    b->used = 1;
    g_heap_top += sizeof(heap_block) + need;
    return b + 1;
}

void state_heap_free(void* p) {
    if (p == NULL) {
        return;
    }
    unsigned char* c = (unsigned char*)p;
    if (c < g_heap + sizeof(heap_block) || c >= g_heap + g_heap_top) {
        port_fatal("the state heap: a block freed that it did not give");
    }
    heap_block* b = (heap_block*)(void*)c - 1;
    if (!b->used) {
        port_fatal("the state heap: a block freed twice");
    }
    b->used = 0;
    if ((size_t)(c - g_heap) + b->size == g_heap_top) {
        g_heap_top = (size_t)((unsigned char*)b - g_heap);
    }
}

/* ---- The snapshot -------------------------------------------------------------------------- */

#if defined(TG3000_SAVE_STATES)
/* The saved modules' globals (port/platform/savestate_*.ld). */
extern char __tg3000_state_data_start[];
extern char __tg3000_state_data_end[];
extern char __tg3000_state_bss_start[];
extern char __tg3000_state_bss_end[];
#endif

typedef struct {
    bool have;
    char screen[32];          /* what the player saw when it was saved ... */
    unsigned long frame;      /* ... and the session's refresh count then */
    void* ctx[5];             /* __builtin_setjmp's buffer: the save point's frame, stack, label */
    char* stack_lo;           /* the lowest stack address saved; the top is g_stack_top */
    size_t stack_n;
    unsigned char* stack;
    size_t stack_cap;
    unsigned char* data;
    unsigned char* bss;
    unsigned char* heap;
    size_t heap_top;
    size_t heap_cap;
} snapshot;

/* The slots (SAVESTATE_SLOTS, in memory: each about 3.3 MB once used), and after them the hidden
   snapshot of the first refresh that Reset goes back to (BOOT_SLOT). */
#define BOOT_SLOT SAVESTATE_SLOTS
static snapshot g_slots[SAVESTATE_SLOTS + 1];
static snapshot* g_slot = &g_slots[0];  /* the one being saved or loaded */
static int g_current;                   /* F5 / F9's slot (F6 / F7 or the menu change it) */
static int g_loaded = -1;               /* the slot the last load came from */
static void* g_ctx_new[5];
static char* g_stack_top;
static bool g_available;
static bool g_capture_failed;

static size_t data_size(void) {
#if defined(TG3000_SAVE_STATES)
    return (size_t)(__tg3000_state_data_end - __tg3000_state_data_start);
#else
    return 0;
#endif
}

static size_t bss_size(void) {
#if defined(TG3000_SAVE_STATES)
    return (size_t)(__tg3000_state_bss_end - __tg3000_state_bss_start);
#else
    return 0;
#endif
}

static bool g_test_on;
static unsigned long g_test_save;
static unsigned long g_test_load;

void savestate_init(void* stack_top, const void* check) {
    g_stack_top = (char*)stack_top;
#if defined(TG3000_SAVE_STATES)
    const char* c = (const char*)check;
    g_available = (c >= __tg3000_state_bss_start && c < __tg3000_state_bss_end)
                  || (c >= __tg3000_state_data_start && c < __tg3000_state_data_end);
    if (!g_available) {
        fprintf(stderr, "save states: the game memory is not in the saved sections; save states are off\n");
        if (g_test_on) {
            printf("state test: FAIL, the saved sections do not hold the game memory\n");
            fflush(stdout);
            exit(1);
        }
    }
#else
    (void)check;
    g_available = false;
    if (g_test_on) {
        printf("state test: save states are not in this build\n");
        fflush(stdout);
        exit(77);
    }
#endif
}

bool savestate_available(void) {
    return g_available;
}

bool savestate_have(int slot) {
    return slot >= 0 && slot < SAVESTATE_SLOTS && g_slots[slot].have;
}

int savestate_current_slot(void) {
    return g_current;
}

void savestate_set_current_slot(int slot) {
    g_current = ((slot % SAVESTATE_SLOTS) + SAVESTATE_SLOTS) % SAVESTATE_SLOTS;
}

int savestate_loaded_slot(void) {
    return g_loaded;
}

bool savestate_slot_info(int slot, char* screen, size_t n, unsigned long* frame) {
    if (!savestate_have(slot)) {
        return false;
    }
    if (screen != NULL && n > 0u) {
        snprintf(screen, n, "%s", g_slots[slot].screen);
    }
    if (frame != NULL) {
        *frame = g_slots[slot].frame;
    }
    return true;
}

static bool grow(unsigned char** p, size_t* cap, size_t n) {
    if (n <= *cap) {
        return true;
    }
    unsigned char* next = (unsigned char*)realloc(*p, n);
    if (next == NULL) {
        return false;
    }
    *p = next;
    *cap = n;
    return true;
}

/* Copies the stack from its own frame up to the top (the save point's frame and every caller's up
   to port_run), the saved modules' globals and the state heap. Called by savestate_save after
   __builtin_setjmp, so everything the resumed save point needs is above this frame. */
__attribute__((noinline)) static void capture(void) {
    volatile char marker = 0;
    char* lo = (char*)((uintptr_t)&marker & ~(uintptr_t)15u);
    const size_t n = (size_t)(g_stack_top - lo);
    if (g_slot->data == NULL) {
        g_slot->data = (unsigned char*)malloc(data_size() + 1u);
        g_slot->bss = (unsigned char*)malloc(bss_size() + 1u);
    }
    if (g_slot->data == NULL || g_slot->bss == NULL || !grow(&g_slot->stack, &g_slot->stack_cap, n)
        || !grow(&g_slot->heap, &g_slot->heap_cap, g_heap_top + 1u)) {
        g_capture_failed = true;  /* the last saved state, if any, is still whole */
        return;
    }
    memcpy(g_slot->stack, lo, n);
#if defined(TG3000_SAVE_STATES)
    memcpy(g_slot->data, __tg3000_state_data_start, data_size());
    memcpy(g_slot->bss, __tg3000_state_bss_start, bss_size());
#endif
    memcpy(g_slot->heap, g_heap, g_heap_top);
    g_slot->heap_top = g_heap_top;
    g_slot->stack_lo = lo;
    g_slot->stack_n = n;
    memcpy(g_slot->ctx, g_ctx_new, sizeof g_slot->ctx);
    g_slot->have = true;
    g_capture_failed = false;
}

/* Saves into slot `slot` (BOOT_SLOT included); its frame and its callers' are on the copied
   stack, so a load returns from here a second time, with 1. */
__attribute__((noinline)) static int save_into(int slot, const char* screen, unsigned long frame, bool quiet) {
    g_slot = &g_slots[slot];
    if (__builtin_setjmp(g_ctx_new) == 0) {
        capture();
        if (g_capture_failed) {
            return -2;
        }
        snprintf(g_slot->screen, sizeof g_slot->screen, "%s", screen != NULL ? screen : "");
        g_slot->frame = frame;
        if (!quiet) {
            printf("save state: %zu bytes of globals, %zu of the state heap, %zu of the stack\n",
                   data_size() + bss_size(), g_slot->heap_top, g_slot->stack_n);
        }
        return 0;
    }
    return 1;  /* a load jumped here */
}

__attribute__((noinline)) int savestate_save(int slot, const char* screen, unsigned long frame) {
    if (!g_available || g_stack_top == NULL || slot < 0 || slot >= SAVESTATE_SLOTS) {
        return -1;
    }
    return save_into(slot, screen, frame, false);
}

/* Runs below the saved stack (savestate_load made room): writes the stack, the globals and the
   heap back, then jumps to the save point, which returns from savestate_save a second time. */
__attribute__((noinline, noreturn)) static void restore_low(void) {
    memcpy(g_slot->stack_lo, g_slot->stack, g_slot->stack_n);
#if defined(TG3000_SAVE_STATES)
    memcpy(__tg3000_state_data_start, g_slot->data, data_size());
    memcpy(__tg3000_state_bss_start, g_slot->bss, bss_size());
#endif
    memcpy(g_heap, g_slot->heap, g_slot->heap_top);
    g_heap_top = g_slot->heap_top;
    __builtin_longjmp(g_slot->ctx, 1);
}

__attribute__((noinline)) void savestate_load(int slot) {
    if (!g_available || !savestate_have(slot)) {
        return;
    }
    g_slot = &g_slots[slot];
    g_loaded = slot;
    /* The saved stack is written back in place: first move this thread's stack pointer below
       its lowest saved address (16 KB below, room for restore_low and memcpy). */
    volatile char here = 0;
    ptrdiff_t need = (char*)&here - g_slot->stack_lo + 16384;
    if (need < 64) {
        need = 64;
    }
    volatile char* room = (volatile char*)__builtin_alloca((size_t)need);
    room[0] = here;
    restore_low();
}

/* ---- Reset: the first refresh's snapshot --------------------------------------------------- */

static bool g_boot_tried;  /* savestate.c is not saved: a reset leaves this true */
static bool g_test_reset;

__attribute__((noinline)) int savestate_boot(unsigned long frame) {
    if (g_boot_tried) {
        return -3;
    }
    g_boot_tried = true;
    if (!g_available || g_stack_top == NULL) {
        return -1;
    }
    if (g_test_reset) {
        g_test_save = frame;  /* the reset test compares from the first refresh on */
    }
    return save_into(BOOT_SLOT, "Start", frame, true);
}

bool savestate_can_reset(void) {
    return g_available && g_slots[BOOT_SLOT].have;
}

__attribute__((noinline)) void savestate_reset(void) {
    if (!savestate_can_reset()) {
        return;
    }
    g_slot = &g_slots[BOOT_SLOT];
    g_loaded = -1;
    volatile char here = 0;
    ptrdiff_t need = (char*)&here - g_slot->stack_lo + 16384;
    if (need < 64) {
        need = 64;
    }
    volatile char* room = (volatile char*)__builtin_alloca((size_t)need);
    room[0] = here;
    restore_low();
}

/* ---- Requests, feedback ---------------------------------------------------------------------- */

static int g_request;
static int g_request_slot;
static char g_title[256];
static bool g_title_kept;
static int g_title_left;

void savestate_request(int what, int slot) {
    g_request = what;
    g_request_slot = slot;
}

int savestate_slot_count(void) {
    return SAVESTATE_SLOTS;
}

void savestate_ask_save(int slot) {
    savestate_request(SAVESTATE_SAVE, slot);
}

void savestate_ask_load(int slot) {
    savestate_request(SAVESTATE_LOAD, slot);
}

void savestate_ask_reset(void) {
    g_request = SAVESTATE_RESET;
    g_request_slot = -1;
}

bool savestate_pending(void) {
    return g_request != SAVESTATE_NONE;
}

static bool g_test_loaded;
static bool g_test_done;

int savestate_take_request(unsigned long frame, int* slot) {
    *slot = g_current;
    if (g_test_on && g_test_reset) {
        if (!g_test_loaded && frame == g_test_load) {
            g_test_loaded = true;
            return SAVESTATE_RESET;
        }
    } else if (g_test_on) {
        if (!g_test_loaded && frame == g_test_save) {
            return SAVESTATE_SAVE;
        }
        if (!g_test_loaded && frame == g_test_load) {
            g_test_loaded = true;
            return SAVESTATE_LOAD;
        }
    }
    const int r = g_request;
    if (r != SAVESTATE_NONE && g_request_slot >= 0 && g_request_slot < SAVESTATE_SLOTS) {
        *slot = g_request_slot;
    }
    g_request = SAVESTATE_NONE;
    return r;
}

void savestate_describe(int slot, char* out, size_t n) {
    char screen[32];
    unsigned long frame = 0;
    if (!savestate_slot_info(slot, screen, sizeof screen, &frame)) {
        snprintf(out, n, "empty");
        return;
    }
    /* the session's time: refreshes at the console's 60.0988 a second */
    const unsigned long s = (unsigned long)((double)frame / 60.0988);
    snprintf(out, n, "%s, %lu:%02lu:%02lu", screen, s / 3600u, (s / 60u) % 60u, s % 60u);
}

void savestate_notify(void* sdl_window, unsigned long frame, const char* what) {
    printf("%s at frame %lu\n", what, frame);
    fflush(stdout);
    port_report_note(frame, what);
    if (!g_test_on) {
        overlay_toast(what);  /* on the picture, for two seconds (the menu's; nothing when it does not run) */
    }
    SDL_Window* w = (SDL_Window*)sdl_window;
    if (w == NULL || g_test_on) {
        return;
    }
    if (!g_title_kept) {
        const char* t = SDL_GetWindowTitle(w);
        snprintf(g_title, sizeof g_title, "%s", t != NULL ? t : "Top Gear 3000");
        g_title_kept = true;
    }
    char text[320];
    snprintf(text, sizeof text, "%s - %s", g_title, what);
    SDL_SetWindowTitle(w, text);
    g_title_left = 120;  /* refreshes: about two seconds */
}

/* ---- --state-test -------------------------------------------------------------------------- */

typedef struct {
    uint64_t picture;
    uint64_t memory;
    uint64_t sound;
} frame_hashes;

static frame_hashes* g_test_first;
static unsigned long g_test_compared;
static unsigned long g_test_bad;
static unsigned long g_test_first_bad;
static const char* g_test_first_bad_what;

void savestate_set_test(unsigned long save_frame, unsigned long load_frame) {
    if (load_frame <= save_frame) {
        port_fatal("--state-test: the load frame must come after the save frame");
    }
    g_test_on = true;
    g_test_save = save_frame;
    g_test_load = load_frame;
    g_test_first = (frame_hashes*)calloc(load_frame - save_frame, sizeof *g_test_first);
    if (g_test_first == NULL) {
        port_fatal("--state-test: out of memory");
    }
}

void savestate_set_reset_test(unsigned long load_frame) {
    if (load_frame < 2u) {
        port_fatal("--reset-test: the reset frame must come after the first refreshes");
    }
    g_test_on = true;
    g_test_reset = true;
    g_test_save = 0;  /* the first refresh's, once savestate_boot takes it */
    g_test_load = load_frame;
    g_test_first = (frame_hashes*)calloc(load_frame, sizeof *g_test_first);
    if (g_test_first == NULL) {
        port_fatal("--reset-test: out of memory");
    }
}

static uint64_t fnv(uint64_t h, const void* p, size_t n) {
    const unsigned char* b = (const unsigned char*)p;
    for (size_t i = 0; i < n; ++i) {
        h ^= b[i];
        h *= 0x100000001B3ULL;
    }
    return h;
}

void savestate_frame_end(void* sdl_window, unsigned long frame, const uint32_t* picture, size_t picture_words,
                         const uint8_t* ram, size_t ram_size, const uint8_t sound_msg[16], uint64_t mixer_hash) {
    if (g_title_left > 0 && --g_title_left == 0 && sdl_window != NULL) {
        SDL_SetWindowTitle((SDL_Window*)sdl_window, g_title);
    }
    if (!g_test_on || g_test_done || frame < g_test_save) {
        return;
    }
    if (frame >= g_test_load) {
        if (g_test_loaded) {
            g_test_done = true;
            if (g_test_bad == 0u && g_test_compared == g_test_load - g_test_save) {
                printf("state test: PASS, frames %lu-%lu after the %s are the first run's (%lu pictures, game "
                       "memory, sound)\n",
                       g_test_save, g_test_load - 1u, g_test_reset ? "reset" : "load", g_test_compared);
            } else if (g_test_compared == 0u) {
                printf("state test: FAIL, no state was loaded%s\n",
                       g_test_reset ? " (no snapshot of the first refresh)" : "");
            } else {
                printf("state test: FAIL, %lu of %lu frames differ after the %s (first: frame %lu, %s)\n",
                       g_test_bad, g_test_compared, g_test_reset ? "reset" : "load", g_test_first_bad, g_test_first_bad_what ? g_test_first_bad_what : "-");
            }
            fflush(stdout);
        }
        return;
    }
    const uint64_t basis = 0xCBF29CE484222325ULL;
    frame_hashes h;
    h.picture = fnv(basis, picture, picture_words * sizeof *picture);
    h.memory = fnv(basis, ram, ram_size);
    h.sound = fnv(fnv(basis, sound_msg, 16u), &mixer_hash, sizeof mixer_hash);
    frame_hashes* first = &g_test_first[frame - g_test_save];
    if (!g_test_loaded) {
        *first = h;
        return;
    }
    ++g_test_compared;
    const char* what = h.picture != first->picture ? "picture"
                       : h.memory != first->memory ? "game memory"
                       : h.sound != first->sound   ? "sound"
                                                   : NULL;
    if (what != NULL) {
        if (g_test_bad++ == 0u) {
            g_test_first_bad = frame;
            g_test_first_bad_what = what;
        }
    }
}
