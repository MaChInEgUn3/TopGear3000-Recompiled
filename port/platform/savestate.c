// SPDX-License-Identifier: GPL-3.0-or-later

/* Save states (savestate.h; docs/DECISIONS.md, "Save states (in-session)", "phase 1.5" and
   "phase 2"). This file is not one of the saved modules: its own variables (the slots, the
   requests, the test's records) live outside the saved sections, so a load leaves them as they
   are. */

#if defined(_WIN32)
#define _CRT_RAND_S /* rand_s: the slots' key (the operating system's random numbers) */
#endif

#include "savestate.h"

#include "menu_text.h"

#include <SDL3/SDL.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#include <windows.h>
#else
#include <sys/random.h>
#endif

#include "coroutine.h"
#include "overlay.h"
#include "port.h"
#include "sha1.h"

extern const uint8_t* g_rom; /* frame.c: the ROM the game reads (rom_fixed_copy, rom.c) */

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

/* ---- The blocks made once at start --------------------------------------------------------- */

/* Bump allocation in the program's own memory (savestate.h): the assets assets_init unpacks.
   Measured: 1.1 MB (the USA cartridge). Past the end, malloc: a state whose memory points
   there is then kept for the session only (the scan below sees it). */
#define FIXED_SIZE ((size_t)4u << 20)
static _Alignas(16) unsigned char g_fixed[FIXED_SIZE];
static size_t g_fixed_used;
static bool g_fixed_overflow;

void* port_fixed_alloc(size_t size) {
    const size_t need = (size + 15u) & ~(size_t)15u;
    if (need > FIXED_SIZE - g_fixed_used) {
        if (!g_fixed_overflow) {
            fprintf(stderr, "save states: the fixed blocks are full (%zu bytes); the rest from the C library's "
                            "heap, so the slots cannot be kept on disk\n",
                    FIXED_SIZE);
        }
        g_fixed_overflow = true;
        return malloc(size ? size : 1u);
    }
    void* p = g_fixed + g_fixed_used;
    g_fixed_used += need;
    return p;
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
    uintptr_t stack_lo;       /* the game's stack from here up to its top */
    size_t stack_n;
    unsigned char* stack;
    size_t stack_cap;
    unsigned char* data;
    unsigned char* bss;
    unsigned char* heap;
    size_t heap_top;
    size_t heap_cap;
} snapshot;

/* The slots (SAVESTATE_SLOTS, in memory: each about 3.7 MB once used), and after them the hidden
   snapshot of the first refresh that Reset goes back to (BOOT_SLOT, never on disk). */
#define BOOT_SLOT SAVESTATE_SLOTS
static snapshot g_slots[SAVESTATE_SLOTS + 1];
static int g_current;                   /* F5 / F9's slot (F6 / F7 or the menu change it) */
static int g_loaded = -1;               /* the slot the last load came from */
static unsigned char* g_stack_base;     /* the game's stack (coroutine.h) */
static size_t g_stack_size;
static const coro_ctx* g_game;          /* where the game's code waits */
static bool g_available;
static char g_note[192];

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

static unsigned char* data_at(void) {
#if defined(TG3000_SAVE_STATES)
    return (unsigned char*)__tg3000_state_data_start;
#else
    return NULL;
#endif
}

static unsigned char* bss_at(void) {
#if defined(TG3000_SAVE_STATES)
    return (unsigned char*)__tg3000_state_bss_start;
#else
    return NULL;
#endif
}

static bool g_test_on;
static unsigned long g_test_save;
static unsigned long g_test_load;
static bool g_test_loaded;
static bool g_test_done;
/* --state-file-test: its mode and frames */
static int g_file_mode; /* 0 none, 1 save, 2 load, 3 build, 4 damage, 5 twin */
static unsigned long g_file_a;
static unsigned long g_file_b;
static bool g_file_asked;
static bool g_file_refused;

void savestate_init(void* game_stack, size_t game_stack_size, const void* game_ctx, const void* check) {
    g_stack_base = (unsigned char*)game_stack;
    g_stack_size = game_stack_size;
    g_game = (const coro_ctx*)game_ctx;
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

const char* savestate_last_note(void) {
    return g_note;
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

static bool snapshot_buffers(snapshot* s, size_t stack_n, size_t heap_top) {
    if (s->data == NULL) {
        s->data = (unsigned char*)malloc(data_size() + 1u);
    }
    if (s->bss == NULL) {
        s->bss = (unsigned char*)malloc(bss_size() + 1u);
    }
    return s->data != NULL && s->bss != NULL && grow(&s->stack, &s->stack_cap, stack_n + 1u)
           && grow(&s->heap, &s->heap_cap, heap_top + 1u);
}

/* The game's stack in use: from where its code waits (its context's stack pointer) to the top. */
static bool game_stack_in_use(uintptr_t* lo, size_t* n) {
    if (g_game == NULL || g_stack_base == NULL) {
        return false;
    }
    const uintptr_t base = (uintptr_t)g_stack_base;
    const uintptr_t top = base + g_stack_size;
    const uintptr_t sp = (uintptr_t)g_game->sp & ~(uintptr_t)15u;
    if (sp <= base || sp >= top) {
        return false;
    }
    *lo = sp;
    *n = (size_t)(top - sp);
    return true;
}

/* Copies the saved modules' globals, the state heap and the game's stack in use (the game's code
   waits on its own stack while this runs on the thread's). */
static int capture(snapshot* s, const char* screen, unsigned long frame) {
    uintptr_t lo = 0;
    size_t n = 0;
    if (!game_stack_in_use(&lo, &n)) {
        return -1;
    }
    if (!snapshot_buffers(s, n, g_heap_top)) {
        return -2;  /* the last saved state, if any, is still whole */
    }
    memcpy(s->stack, (const void*)lo, n);
    memcpy(s->data, data_at(), data_size());
    memcpy(s->bss, bss_at(), bss_size());
    memcpy(s->heap, g_heap, g_heap_top);
    s->heap_top = g_heap_top;
    s->stack_lo = lo;
    s->stack_n = n;
    snprintf(s->screen, sizeof s->screen, "%s", screen != NULL ? screen : "");
    s->frame = frame;
    s->have = true;
    return 0;
}

/* Writes a snapshot back (the game waits; the refresh then goes on from it). */
static void restore(const snapshot* s) {
    memcpy((void*)s->stack_lo, s->stack, s->stack_n);
    memcpy(data_at(), s->data, data_size());
    memcpy(bss_at(), s->bss, bss_size());
    memcpy(g_heap, s->heap, s->heap_top);
    g_heap_top = s->heap_top;
}

/* ---- Phase 2: the slots on disk ------------------------------------------------------------ */

/* What makes this run's addresses the saved run's: the program file (its SHA-1), the program
   loaded where it was linked (Windows: no dynamic base, and at its image base; Linux: not
   position-independent), and every address a state depends on (the file's header). */
#if !defined(_WIN32)
extern char __executable_start[];
extern char _end[];
#endif

static char g_dir[1024];            /* the slots' folder, with its separator; "" when off */
static bool g_disk;                 /* the slots are kept on disk in this run */
static char g_disk_off[160];        /* why not, when the folder was given */
static uint8_t g_exe_sha1[20];
static uint8_t g_rom_sha1[20];
static uintptr_t g_image_lo, g_image_hi;
static uint8_t g_key[32];
static bool g_have_key;

#define STATE_MAGIC "TG3000ST"
#define STATE_FORMAT 1u

typedef struct {
    char magic[8];
    uint32_t format;
    uint32_t header_size;
    uint8_t exe_sha1[20];
    uint8_t rom_sha1[20];
    uint8_t fixed_sha1[20];
    uint32_t pad0;
    uint64_t image_lo, image_hi;
    uint64_t data_at, data_n, bss_at, bss_n;
    uint64_t heap_at, heap_cap, heap_top;
    uint64_t stack_at, stack_size, stack_lo, stack_n;
    uint64_t rom_at, fixed_at, fixed_used;
    uint64_t frame;
    char screen[32];
} file_header;

/* A slot's file as listed at start (its header; checked again in full when loaded). */
typedef struct {
    bool present;      /* a file is there */
    bool ok;           /* its header matches this run */
    char screen[32];
    unsigned long frame;
    char why[96];      /* when not ok: why, for the label and the notice */
} disk_slot;
static disk_slot g_files[SAVESTATE_SLOTS];

static void slot_path(int slot, char* out, size_t n, const char* ext) {
    snprintf(out, n, "%sslot%d.%s", g_dir, slot + 1, ext);
}

__attribute__((unused)) static bool hash_program(uint8_t out[20]) {
#if defined(_WIN32)
    wchar_t path[MAX_PATH * 4];
    const DWORD len = GetModuleFileNameW(NULL, path, (DWORD)(sizeof path / sizeof path[0]));
    if (len == 0u || len >= sizeof path / sizeof path[0]) {
        return false;
    }
    FILE* f = _wfopen(path, L"rb");
#else
    FILE* f = fopen("/proc/self/exe", "rb");
#endif
    if (f == NULL) {
        return false;
    }
    sha1_ctx c;
    sha1_init(&c);
    unsigned char buf[65536];
    unsigned char head[4096];
    size_t head_n = 0;
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0u) {
        if (head_n == 0u) {
            head_n = n < sizeof head ? n : sizeof head;
            memcpy(head, buf, head_n);
        }
        sha1_update(&c, buf, n);
    }
    const bool bad = ferror(f) != 0;
    fclose(f);
    if (bad) {
        return false;
    }
    sha1_final(&c, out);
    /* the program loaded where it was linked */
#if defined(_WIN32)
    g_image_lo = (uintptr_t)GetModuleHandleW(NULL);
    const IMAGE_DOS_HEADER* dos = (const IMAGE_DOS_HEADER*)g_image_lo;
    const IMAGE_NT_HEADERS* nt = (const IMAGE_NT_HEADERS*)(g_image_lo + (uintptr_t)dos->e_lfanew);
    g_image_hi = g_image_lo + nt->OptionalHeader.SizeOfImage;
    if (head_n < 0x40u) {
        return false;
    }
    uint32_t pe = 0;
    memcpy(&pe, head + 0x3Cu, 4u);
    if ((size_t)pe + 24u + 0x48u > head_n) {
        return false;
    }
    const unsigned char* opt = head + pe + 24u;
    uint16_t magic = 0;
    memcpy(&magic, opt, 2u);
    uint64_t base = 0;
    uint16_t dll = 0;
    if (magic == 0x20Bu) { /* PE32+ */
        memcpy(&base, opt + 24u, 8u);
        memcpy(&dll, opt + 70u, 2u);
    } else {
        uint32_t b32 = 0;
        memcpy(&b32, opt + 28u, 4u);
        base = b32;
        memcpy(&dll, opt + 70u, 2u);
    }
    if ((dll & 0x0040u) != 0u) { /* IMAGE_DLLCHARACTERISTICS_DYNAMIC_BASE */
        snprintf(g_disk_off, sizeof g_disk_off, "this build lets Windows move the program");
        return false;
    }
    if (base != (uint64_t)g_image_lo) {
        snprintf(g_disk_off, sizeof g_disk_off, "Windows moved the program from its usual address this run");
        return false;
    }
#else
    g_image_lo = (uintptr_t)__executable_start;
    g_image_hi = (uintptr_t)_end;
    if (head_n < 18u || memcmp(head, "\177ELF", 4u) != 0 || head[16] != 2u) { /* ET_EXEC */
        snprintf(g_disk_off, sizeof g_disk_off, "this build is position-independent");
        return false;
    }
#endif
    return true;
}

static void hash_fixed(uint8_t out[20]) {
    sha1_ctx c;
    sha1_init(&c);
    sha1_update(&c, &g_fixed_used, sizeof g_fixed_used);
    sha1_update(&c, g_fixed, g_fixed_used);
    sha1_final(&c, out);
}

static void header_fill(file_header* h, const snapshot* s) {
    memset(h, 0, sizeof *h);
    memcpy(h->magic, STATE_MAGIC, 8u);
    h->format = STATE_FORMAT;
    h->header_size = (uint32_t)sizeof *h;
    memcpy(h->exe_sha1, g_exe_sha1, 20u);
    memcpy(h->rom_sha1, g_rom_sha1, 20u);
    hash_fixed(h->fixed_sha1);
    h->image_lo = g_image_lo;
    h->image_hi = g_image_hi;
    h->data_at = (uintptr_t)data_at();
    h->data_n = data_size();
    h->bss_at = (uintptr_t)bss_at();
    h->bss_n = bss_size();
    h->heap_at = (uintptr_t)g_heap;
    h->heap_cap = STATE_HEAP_SIZE;
    h->stack_at = (uintptr_t)coro_game_stack();  /* known before savestate_init (the slots' listing) */
    h->stack_size = CORO_GAME_STACK_SIZE;
    h->rom_at = (uintptr_t)g_rom;
    h->fixed_at = (uintptr_t)g_fixed;
    h->fixed_used = g_fixed_used;
    if (s != NULL) {
        h->heap_top = s->heap_top;
        h->stack_lo = s->stack_lo;
        h->stack_n = s->stack_n;
        h->frame = s->frame;
        memcpy(h->screen, s->screen, sizeof h->screen);
    }
}

/* A header against this run: NULL when it matches, else why not (a slot's notice). */
static const char* header_check(const file_header* h, bool full) {
    file_header now;
    header_fill(&now, NULL);
    if (memcmp(h->magic, STATE_MAGIC, 8u) != 0 || h->header_size != sizeof *h) {
        return "is not a save state file";
    }
    if (h->format != STATE_FORMAT || memcmp(h->exe_sha1, now.exe_sha1, 20u) != 0) {
        return "was saved by a different build";
    }
    if (memcmp(h->rom_sha1, now.rom_sha1, 20u) != 0 || h->rom_at != now.rom_at) {
        return "was saved with another cartridge";
    }
    if (h->image_lo != now.image_lo || h->image_hi != now.image_hi || h->data_at != now.data_at
        || h->data_n != now.data_n || h->bss_at != now.bss_at || h->bss_n != now.bss_n || h->heap_at != now.heap_at
        || h->heap_cap != now.heap_cap || h->stack_at != now.stack_at || h->stack_size != now.stack_size
        || h->fixed_at != now.fixed_at) {
        return "was saved by a different build";  /* the same program file at other addresses */
    }
    /* the state's own extents, inside this run's memory */
    if (h->heap_top > h->heap_cap || h->stack_n == 0u || h->stack_n > h->stack_size
        || h->stack_lo != h->stack_at + h->stack_size - h->stack_n || h->stack_lo <= h->stack_at + 4096u) {
        return "is damaged";
    }
    if (full && (h->fixed_used != now.fixed_used || memcmp(h->fixed_sha1, now.fixed_sha1, 20u) != 0)) {
        return "was saved by a different build";  /* the assets unpacked otherwise */
    }
    return NULL;
}

static bool random_bytes(uint8_t* out, size_t n) {
#if defined(_WIN32)
    for (size_t i = 0; i < n; i += 4u) {
        unsigned int v = 0;
        if (rand_s(&v) != 0) {
            return false;
        }
        for (size_t k = 0; k < 4u && i + k < n; ++k) {
            out[i + k] = (uint8_t)(v >> (8u * k));
        }
    }
    return true;
#else
    size_t got = 0;
    while (got < n) {
        const ssize_t r = getrandom(out + got, n - got, 0);
        if (r <= 0) {
            return false;
        }
        got += (size_t)r;
    }
    return true;
#endif
}

/* The key of this folder's digests: random, made with the first save. A file made elsewhere (or
   changed by hand) does not match it, so it is refused: a state is code addresses, never to be
   taken from someone else. */
static bool load_key(bool make) {
    if (g_have_key) {
        return true;
    }
    char path[1100];
    snprintf(path, sizeof path, "%skey", g_dir);
    SDL_IOStream* io = SDL_IOFromFile(path, "rb");
    if (io != NULL) {
        const size_t n = SDL_ReadIO(io, g_key, sizeof g_key);
        SDL_CloseIO(io);
        g_have_key = n == sizeof g_key;
        return g_have_key;
    }
    if (!make || !random_bytes(g_key, sizeof g_key)) {
        return false;
    }
    io = SDL_IOFromFile(path, "wb");
    if (io == NULL) {
        return false;
    }
    const bool ok = SDL_WriteIO(io, g_key, sizeof g_key) == sizeof g_key;
    SDL_CloseIO(io);
    g_have_key = ok;
    return ok;
}

static void list_slot(int slot) {
    disk_slot* d = &g_files[slot];
    memset(d, 0, sizeof *d);
    char path[1100];
    slot_path(slot, path, sizeof path, "tgstate");
    SDL_IOStream* io = SDL_IOFromFile(path, "rb");
    if (io == NULL) {
        return;
    }
    file_header h;
    const size_t n = SDL_ReadIO(io, &h, sizeof h);
    SDL_CloseIO(io);
    d->present = true;
    const char* why = n == sizeof h ? header_check(&h, false) : "is damaged";
    if (why != NULL) {
        snprintf(d->why, sizeof d->why, "%s", why);
        return;
    }
    d->ok = true;
    memcpy(d->screen, h.screen, sizeof d->screen);
    d->screen[sizeof d->screen - 1u] = '\0';
    d->frame = (unsigned long)h.frame;
}

void savestate_use_dir(const char* dir) {
    g_disk = false;
    g_disk_off[0] = '\0';
    if (dir == NULL || dir[0] == '\0') {
        g_dir[0] = '\0';
        return;
    }
    const size_t len = strlen(dir);
    const bool sep = dir[len - 1u] == '/' || dir[len - 1u] == '\\';
    snprintf(g_dir, sizeof g_dir, "%s%s", dir, sep ? "" : "/");
#if defined(TG3000_STATE_FILES)
    if (!hash_program(g_exe_sha1)) {
        if (g_disk_off[0] == '\0') {
            snprintf(g_disk_off, sizeof g_disk_off, "the program file could not be read");
        }
    } else if (g_rom == NULL) {
        snprintf(g_disk_off, sizeof g_disk_off, "no cartridge");
    } else {
        sha1(g_rom, 1048576u, g_rom_sha1);
        g_disk = true;
    }
#else
    snprintf(g_disk_off, sizeof g_disk_off, "this build keeps them for the session only");
    if (g_file_mode != 0) {
        printf("state file test: the slots are not kept on disk in this build (TG3000_STATE_FILES=OFF)\n");
        fflush(stdout);
        exit(77);
    }
#endif
    if (!g_disk) {
        fprintf(stderr, "save states: the slots are not kept on disk (%s)\n", g_disk_off);
        return;
    }
    SDL_CreateDirectory(g_dir);  /* may exist already */
    for (int i = 0; i < SAVESTATE_SLOTS; ++i) {
        list_slot(i);
    }
}

/* ---- Writing and reading a slot's file ----------------------------------------------------- */

typedef struct {
    const void* p;
    size_t n;
} piece;

static void digest(const file_header* h, const piece* parts, int count, uint8_t out[20]) {
    sha1_ctx c;
    hmac_sha1_init(&c, g_key, sizeof g_key);
    sha1_update(&c, h, sizeof *h);
    for (int i = 0; i < count; ++i) {
        sha1_update(&c, parts[i].p, parts[i].n);
    }
    hmac_sha1_final(&c, g_key, sizeof g_key, out);
}

static bool write_file(int slot, const snapshot* s) {
    if (!load_key(true)) {
        snprintf(g_note, sizeof g_note, "its folder cannot be written");
        return false;
    }
    file_header h;
    header_fill(&h, s);
    const piece parts[4] = {{s->data, data_size()}, {s->bss, bss_size()}, {s->heap, s->heap_top}, {s->stack, s->stack_n}};
    uint8_t mac[20];
    digest(&h, parts, 4, mac);
    char tmp[1100];
    char path[1100];
    slot_path(slot, tmp, sizeof tmp, "tmp");
    slot_path(slot, path, sizeof path, "tgstate");
    SDL_IOStream* io = SDL_IOFromFile(tmp, "wb");
    bool ok = io != NULL;
    if (ok) {
        ok = SDL_WriteIO(io, &h, sizeof h) == sizeof h;
        for (int i = 0; i < 4 && ok; ++i) {
            ok = SDL_WriteIO(io, parts[i].p, parts[i].n) == parts[i].n;
        }
        ok = ok && SDL_WriteIO(io, mac, sizeof mac) == sizeof mac;
        ok = SDL_CloseIO(io) && ok;
    }
    ok = ok && SDL_RenamePath(tmp, path);
    if (!ok) {
        SDL_RemovePath(tmp);
        snprintf(g_note, sizeof g_note, "its file could not be written");
        return false;
    }
    list_slot(slot);
    return true;
}

static void forget_file(int slot) {
    char path[1100];
    slot_path(slot, path, sizeof path, "tgstate");
    SDL_RemovePath(path);
    memset(&g_files[slot], 0, sizeof g_files[slot]);
}

/* Reads slot's file into its snapshot, checked in full first. */
static bool read_file(int slot) {
    disk_slot* d = &g_files[slot];
    if (!d->ok) {
        snprintf(g_note, sizeof g_note, tr("Slot %d %s"), slot + 1, tr(d->why[0] ? d->why : "cannot be read"));
        return false;
    }
    char path[1100];
    slot_path(slot, path, sizeof path, "tgstate");
    SDL_IOStream* io = SDL_IOFromFile(path, "rb");
    file_header h;
    const char* why = NULL;
    if (io == NULL || SDL_ReadIO(io, &h, sizeof h) != sizeof h) {
        why = "is damaged";
    } else {
        why = header_check(&h, true);
    }
    snapshot* s = &g_slots[slot];
    unsigned char* stack = NULL;
    unsigned char* heap = NULL;
    unsigned char* data = NULL;
    unsigned char* bss = NULL;
    if (why == NULL) {
        stack = (unsigned char*)malloc(h.stack_n + 1u);
        heap = (unsigned char*)malloc(h.heap_top + 1u);
        data = (unsigned char*)malloc(data_size() + 1u);
        bss = (unsigned char*)malloc(bss_size() + 1u);
        if (stack == NULL || heap == NULL || data == NULL || bss == NULL) {
            why = "cannot be read (out of memory)";
        }
    }
    if (why == NULL) {
        const piece parts[4] = {{data, data_size()}, {bss, bss_size()}, {heap, (size_t)h.heap_top}, {stack, (size_t)h.stack_n}};
        uint8_t mac[20];
        uint8_t want[20];
        bool ok = load_key(false);
        for (int i = 0; i < 4 && ok; ++i) {
            ok = SDL_ReadIO(io, (void*)parts[i].p, parts[i].n) == parts[i].n;
        }
        uint8_t extra;
        ok = ok && SDL_ReadIO(io, mac, sizeof mac) == sizeof mac && SDL_ReadIO(io, &extra, 1u) == 0u;
        if (ok) {
            digest(&h, parts, 4, want);
            ok = memcmp(mac, want, sizeof mac) == 0;
        }
        if (!ok) {
            why = "is damaged (or was made on another computer)";
        }
    }
    if (why == NULL && g_game != NULL) {
        /* the game's context in the file's memory must wait where its stack part starts */
        const uintptr_t off = (uintptr_t)g_game - (uintptr_t)bss_at();
        coro_ctx c;
        if (off + sizeof c > bss_size()) {
            why = "was saved by a different build";
        } else {
            memcpy(&c, bss + off, sizeof c);
            if (((uintptr_t)c.sp & ~(uintptr_t)15u) != (uintptr_t)h.stack_lo) {
                why = "is damaged";
            }
        }
    }
    if (io != NULL) {
        SDL_CloseIO(io);
    }
    if (why != NULL) {
        free(stack);
        free(heap);
        free(data);
        free(bss);
        snprintf(g_note, sizeof g_note, tr("Slot %d %s"), slot + 1, tr(why));
        return false;
    }
    free(s->stack);
    free(s->heap);
    free(s->data);
    free(s->bss);
    s->stack = stack;
    s->stack_cap = h.stack_n + 1u;
    s->heap = heap;
    s->heap_cap = h.heap_top + 1u;
    s->data = data;
    s->bss = bss;
    s->stack_lo = (uintptr_t)h.stack_lo;
    s->stack_n = (size_t)h.stack_n;
    s->heap_top = (size_t)h.heap_top;
    memcpy(s->screen, h.screen, sizeof s->screen);
    s->screen[sizeof s->screen - 1u] = '\0';
    s->frame = (unsigned long)h.frame;
    s->have = true;
    return true;
}

/* ---- Save, load, the slots' labels ---------------------------------------------------------- */

static bool g_test_file_save;
static bool g_test_file_wrote;
static void test_file_tamper(int slot);
static void test_file_twin(const snapshot* s);

int savestate_save(int slot, const char* screen, unsigned long frame) {
    if (!g_available || slot < 0 || slot >= SAVESTATE_SLOTS) {
        return -1;
    }
    snapshot* s = &g_slots[slot];
    const int r = capture(s, screen, frame);
    if (r != 0) {
        return r;
    }
    printf("save state: %zu bytes of globals, %zu of the state heap, %zu of the stack\n", data_size() + bss_size(),
           s->heap_top, s->stack_n);
    if (g_dir[0] == '\0') {
        return 0;  /* the session's slots only (tests, replays) */
    }
    g_note[0] = '\0';
    if (!g_disk) {
        snprintf(g_note, sizeof g_note, "%s", g_disk_off);
    } else if (g_fixed_overflow) {
        snprintf(g_note, sizeof g_note, "the program's start-up blocks did not fit");
    } else if (g_file_mode == 5) {
        test_file_twin(s);  /* the test's second run: compared with the first run's file, not written */
        return 0;
    } else if (write_file(slot, s)) {
        if (g_test_file_save) {
            g_test_file_wrote = true;
            test_file_tamper(slot);
        }
        return 0;
    }
    forget_file(slot);  /* an older file would come back in the next run in place of this state */
    return 1;
}

bool savestate_have(int slot) {
    return slot >= 0 && slot < SAVESTATE_SLOTS && (g_slots[slot].have || (g_disk && g_files[slot].present));
}

bool savestate_load_ready(int slot) {
    g_note[0] = '\0';
    if (!g_available || slot < 0 || slot >= SAVESTATE_SLOTS) {
        snprintf(g_note, sizeof g_note, "%s", tr("Save states are off in this build"));
        return false;
    }
    if (g_slots[slot].have) {
        return true;
    }
    if (!g_disk || !g_files[slot].present) {
        snprintf(g_note, sizeof g_note, tr("Nothing in slot %d"), slot + 1);
        return false;
    }
    return read_file(slot);
}

bool savestate_load(int slot) {
    if (!g_available || slot < 0 || slot >= SAVESTATE_SLOTS || !g_slots[slot].have) {
        return false;
    }
    restore(&g_slots[slot]);
    g_loaded = slot;
    if (g_file_mode == 2) {
        g_test_loaded = true;  /* the compare starts only after a load that happened */
    }
    return true;
}

bool savestate_slot_info(int slot, char* screen, size_t n, unsigned long* frame) {
    if (slot < 0 || slot >= SAVESTATE_SLOTS) {
        return false;
    }
    const char* label = NULL;
    unsigned long at = 0;
    if (g_slots[slot].have) {
        label = g_slots[slot].screen;
        at = g_slots[slot].frame;
    } else if (g_disk && g_files[slot].ok) {
        label = g_files[slot].screen;
        at = g_files[slot].frame;
    } else {
        return false;
    }
    if (screen != NULL && n > 0u) {
        snprintf(screen, n, "%s", label);
    }
    if (frame != NULL) {
        *frame = at;
    }
    return true;
}

void savestate_describe(int slot, char* out, size_t n) {
    char screen[32];
    unsigned long frame = 0;
    if (!savestate_slot_info(slot, screen, sizeof screen, &frame)) {
        if (slot >= 0 && slot < SAVESTATE_SLOTS && g_disk && g_files[slot].present) {
            snprintf(out, n, tr("file %s"), tr(g_files[slot].why));
        } else {
            snprintf(out, n, "%s", tr("empty"));
        }
        return;
    }
    /* the session's time: refreshes at the console's 60.0988 a second */
    const unsigned long s = (unsigned long)((double)frame / 60.0988);
    snprintf(out, n, "%s, %lu:%02lu:%02lu", tr(screen), s / 3600u, (s / 60u) % 60u, s % 60u);
}

/* ---- Reset: the first refresh's snapshot --------------------------------------------------- */

static bool g_boot_tried;  /* savestate.c is not saved: a reset leaves this true */
static bool g_test_reset;

int savestate_boot(unsigned long frame) {
    if (g_boot_tried) {
        return -3;
    }
    g_boot_tried = true;
    if (!g_available) {
        return -1;
    }
    if (g_test_reset) {
        g_test_save = frame;  /* the reset test compares from the first refresh on */
    }
    return capture(&g_slots[BOOT_SLOT], "Start", frame);
}

bool savestate_can_reset(void) {
    return g_available && g_slots[BOOT_SLOT].have;
}

bool savestate_reset(void) {
    if (!savestate_can_reset()) {
        return false;
    }
    restore(&g_slots[BOOT_SLOT]);
    g_loaded = -1;
    return true;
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


int savestate_take_request(unsigned long frame, int* slot) {
    *slot = g_current;
    if (g_file_mode != 0) {
        if (!g_file_asked && g_file_mode != 2 && frame == g_file_a && !g_test_file_wrote) {
            g_test_file_wrote = g_file_mode == 5;  /* twin: once */
            *slot = 0;
            return SAVESTATE_SAVE;
        }
        const unsigned long load_at = g_file_mode == 2 ? g_file_a : g_file_b;
        if (!g_file_asked && g_file_mode >= 2 && g_file_mode <= 4 && frame == load_at) {
            g_file_asked = true;
            if (g_file_mode != 2) {
                /* the session's copy dropped: the load must come from the changed file */
                g_slots[0].have = false;
            }
            *slot = 0;
            return SAVESTATE_LOAD;
        }
    } else if (g_test_on && g_test_reset) {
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

void savestate_notify(void* sdl_window, unsigned long frame, const char* what) {
    printf("%s at frame %lu\n", what, frame);
    fflush(stdout);
    port_report_note(frame, what);
    if (g_file_mode >= 3 && g_file_asked && !g_file_refused && strncmp(what, "Slot 1 ", 7) == 0) {
        g_file_refused = true;
        printf("state file test: refused (%s)\n", what);
        fflush(stdout);
    }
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

/* ---- --state-test, --reset-test, --state-file-test ----------------------------------------- */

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

/* The recorded refreshes of "save", for "load" (in the slots' folder: the test's own). */
static void hashes_path(char* out, size_t n) {
    snprintf(out, n, "%sstate_file_test.hashes", g_dir);
}

void savestate_set_file_test(const char* mode, unsigned long a, unsigned long b) {
    g_test_on = true;
    g_file_a = a;
    g_file_b = b;
    if (strcmp(mode, "save") == 0) {
        g_file_mode = 1;
        g_test_file_save = true;
        if (b <= a) {
            port_fatal("--state-file-test save: the end frame must come after the save frame");
        }
        g_test_save = a;
        g_test_load = b;
        g_test_first = (frame_hashes*)calloc(b - a, sizeof *g_test_first);
    } else if (strcmp(mode, "load") == 0) {
        g_file_mode = 2;
    } else if (strcmp(mode, "build") == 0 || strcmp(mode, "damage") == 0) {
        g_file_mode = mode[0] == 'b' ? 3 : 4;
        g_test_file_save = true;
        if (b <= a) {
            port_fatal("--state-file-test: the load frame must come after the save frame");
        }
        g_test_save = g_test_load = (unsigned long)-1;  /* no picture compare */
    } else if (strcmp(mode, "twin") == 0) {
        /* another run to the same refresh, its C library heap laid out otherwise: a block kept
           from the start moves every later allocation (SDL's, the movie's ...) */
        g_file_mode = 5;
        g_test_save = g_test_load = (unsigned long)-1;
        static void* volatile s_shift;
        s_shift = malloc((size_t)3u << 20 | 0x1230u);
        if (s_shift != NULL) {
            memset(s_shift, 0xA5, 4096u);
        }
    } else {
        port_fatal("--state-file-test: the mode is save, load, build, damage or twin");
    }
    if (g_file_mode == 1 && g_test_first == NULL) {
        port_fatal("--state-file-test: out of memory");
    }
}

/* "load": the recorded refreshes, read once the folder is known (savestate_use_dir ran). */
static bool test_file_read_hashes(void) {
    char path[1100];
    hashes_path(path, sizeof path);
    SDL_IOStream* io = SDL_IOFromFile(path, "rb");
    if (io == NULL) {
        return false;
    }
    uint64_t range[2] = {0, 0};
    bool ok = SDL_ReadIO(io, range, sizeof range) == sizeof range && range[1] > range[0];
    if (ok) {
        g_test_save = (unsigned long)range[0];
        g_test_load = (unsigned long)range[1];
        g_test_first = (frame_hashes*)calloc(g_test_load - g_test_save, sizeof *g_test_first);
        ok = g_test_first != NULL
             && SDL_ReadIO(io, g_test_first, (g_test_load - g_test_save) * sizeof *g_test_first)
                    == (g_test_load - g_test_save) * sizeof *g_test_first;
    }
    SDL_CloseIO(io);
    return ok;
}

static void test_file_write_hashes(void) {
    char path[1100];
    hashes_path(path, sizeof path);
    SDL_IOStream* io = SDL_IOFromFile(path, "wb");
    const uint64_t range[2] = {g_test_save, g_test_load};
    bool ok = io != NULL && SDL_WriteIO(io, range, sizeof range) == sizeof range
              && SDL_WriteIO(io, g_test_first, (g_test_load - g_test_save) * sizeof *g_test_first)
                     == (g_test_load - g_test_save) * sizeof *g_test_first;
    if (io != NULL) {
        ok = SDL_CloseIO(io) && ok;
    }
    if (ok && g_test_file_wrote) {
        printf("state file test: saved slot 1 at frame %lu to disk, frames %lu-%lu recorded\n", g_test_save,
               g_test_save, g_test_load - 1u);
    } else {
        printf("state file test: FAIL, %s\n", g_test_file_wrote ? "the recorded frames could not be written"
                                                                : "slot 1 was not written to disk");
    }
    fflush(stdout);
}

/* "build" / "damage": the file just written, changed as another build's or as damaged. */
static void test_file_tamper(int slot) {
    if (g_file_mode < 3) {
        return;
    }
    char path[1100];
    slot_path(slot, path, sizeof path, "tgstate");
    size_t n = 0;
    unsigned char* f = (unsigned char*)SDL_LoadFile(path, &n);
    if (f == NULL || n < sizeof(file_header) + 64u) {
        port_fatal("--state-file-test: the slot's file cannot be read back");
    }
    file_header* h = (file_header*)(void*)f;
    if (g_file_mode == 3) {
        /* another build: its program digest, the file's own digest made again with this key */
        h->exe_sha1[0] ^= 0x5Au;
        const unsigned char* payload = f + sizeof *h;
        const piece parts[1] = {{payload, n - sizeof *h - 20u}};
        digest(h, parts, 1, f + n - 20u);
    } else {
        f[sizeof *h + (n - sizeof *h - 20u) / 2u] ^= 0x01u;  /* one bit of the memory */
    }
    SDL_IOStream* io = SDL_IOFromFile(path, "wb");
    if (io == NULL || SDL_WriteIO(io, f, n) != n || !SDL_CloseIO(io)) {
        port_fatal("--state-file-test: the slot's file cannot be changed");
    }
    SDL_free(f);
    list_slot(slot);
    printf("state file test: slot 1's file changed (%s)\n", g_file_mode == 3 ? "another build" : "one bit");
    fflush(stdout);
}

/* "twin": this run's state at the save refresh against the first run's file in the folder,
   byte for byte. Any byte that depends on where this process's C library heap, its thread's
   stack or its options are would differ (docs/DECISIONS.md, "Save states, phase 2"). */
static void test_file_twin(const snapshot* s) {
    char path[1100];
    slot_path(0, path, sizeof path, "tgstate");
    size_t n = 0;
    unsigned char* f = (unsigned char*)SDL_LoadFile(path, &n);
    const file_header* h = (const file_header*)(const void*)f;
    if (f == NULL || n < sizeof *h + 20u || h->stack_n != s->stack_n || h->heap_top != s->heap_top
        || h->data_n != data_size() || h->bss_n != bss_size() || h->frame != s->frame) {
        printf("state file test: FAIL, the first run's file is missing or not of this refresh\n");
        fflush(stdout);
        SDL_free(f);
        return;
    }
    const struct {
        const char* what;
        const unsigned char* mine;
        size_t n;
        uintptr_t at;
    } parts[4] = {{"saved data", s->data, data_size(), (uintptr_t)data_at()},
                  {"saved bss", s->bss, bss_size(), (uintptr_t)bss_at()},
                  {"state heap", s->heap, s->heap_top, (uintptr_t)g_heap},
                  {"game stack", s->stack, s->stack_n, s->stack_lo}};
    const unsigned char* theirs = f + sizeof *h;
    unsigned long differ = 0;
    size_t total = 0;
    for (int i = 0; i < 4; ++i) {
        for (size_t k = 0; k < parts[i].n; ++k) {
            if (parts[i].mine[k] != theirs[k]) {
                if (differ < 12u) {
                    printf("state file test: %s +0x%zx (at %p) differs: %02X here, %02X in the first run\n",
                           parts[i].what, k, (void*)(parts[i].at + k), parts[i].mine[k], theirs[k]);
                }
                ++differ;
            }
        }
        theirs += parts[i].n;
        total += parts[i].n;
    }
    if (differ == 0u) {
        printf("state file test: PASS, the second run's state at frame %lu is the first run's, byte for byte "
               "(%zu bytes)\n",
               s->frame, total);
    } else {
        printf("state file test: FAIL, %lu of %zu bytes differ from the first run's state\n", differ, total);
    }
    fflush(stdout);
    SDL_free(f);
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
    if (g_file_mode == 2 && g_test_first == NULL && !g_test_done) {
        if (!test_file_read_hashes()) {
            printf("state file test: FAIL, the first run's recorded frames are not in the folder\n");
            fflush(stdout);
            g_test_done = true;
        }
        if (g_dir[0] == '\0' || !g_disk) {
            printf("state file test: FAIL, the slots are not kept on disk in this run (%s)\n",
                   g_dir[0] ? g_disk_off : "no --state-dir");
            fflush(stdout);
            g_test_done = true;
        }
    }
    if (g_file_mode >= 3) {
        if (!g_test_done && g_file_asked && frame >= g_file_b + 60u) {
            g_test_done = true;
            if (g_file_refused && g_loaded < 0) {
                printf("state file test: PASS, the changed file was refused and the game went on\n");
            } else {
                printf("state file test: FAIL, the changed file was %s\n", g_loaded >= 0 ? "loaded" : "not refused");
            }
            fflush(stdout);
        }
        return;
    }
    if (!g_test_on || g_test_done || frame < g_test_save) {
        return;
    }
    if (frame >= g_test_load) {
        if (g_file_mode == 1) {
            g_test_done = true;
            test_file_write_hashes();
            return;
        }
        if (g_file_mode == 2 && !g_test_loaded) {
            g_test_done = true;
            printf("state test: FAIL, slot 1 was not loaded from disk (%s)\n", g_note[0] ? g_note : "not asked");
            fflush(stdout);
            return;
        }
        if (g_test_loaded) {
            g_test_done = true;
            const char* what = g_file_mode == 2 ? "load from disk" : g_test_reset ? "reset" : "load";
            if (g_test_bad == 0u && g_test_compared == g_test_load - g_test_save) {
                printf("state test: PASS, frames %lu-%lu after the %s are the first run's (%lu pictures, game "
                       "memory, sound)\n",
                       g_test_save, g_test_load - 1u, what, g_test_compared);
            } else if (g_test_compared == 0u) {
                printf("state test: FAIL, no state was loaded%s%s\n",
                       g_test_reset ? " (no snapshot of the first refresh)" : "",
                       g_note[0] ? g_note : "");
            } else {
                printf("state test: FAIL, %lu of %lu frames differ after the %s (first: frame %lu, %s)\n",
                       g_test_bad, g_test_compared, what, g_test_first_bad,
                       g_test_first_bad_what ? g_test_first_bad_what : "-");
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
        if (g_file_mode != 2) {
            *first = h;
        }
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
