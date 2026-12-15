// SPDX-License-Identifier: GPL-3.0-or-later

#include <SDL3/SDL.h>

#include <setjmp.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assets.h"
#include "boot.h"
#include "bonus_helper.h"
#include "cheats.h"
#include "bonus_mod.h"
#include "race_info.h"
#include "very_hard_mod.h"
#include "auto_drive.h"
#include "whiteout_mod.h"
#include "ending.h"
#include "frame.h"
#include "misc.h"
#include "mixer.h"
#include "menu_text.h"
#include "overlay.h"
#include "password.h"
#include "password_typer.h"
#include "password_vault.h"
#include "track_records.h"
#include "race_frame.h"
#include "platform.h"
#include "port.h"
#include "gpu_present.h"
#include "gpu_race3d.h"
#include "gpu_road.h"
#include "present_filter.h"
#include "slang_present.h"
#include "coroutine.h"
#include "rom_release.h"
#include "savestate.h"
#include "screens.h"
#include "settings.h"
#include "sequencer.h"
#include "sound.h"
#include "tg3000.h"
#include "vs.h"

uint8_t g_ram[TG3000_WRAM_SIZE];
const uint8_t* g_rom = NULL;

static bool nmi_enabled = true;
static uint8_t g_sound_last_msg[16];
static unsigned long g_sound_last_frame = 0;

/* frame.c is one of the modules a save state keeps (savestate.h); PORT_UNSAVED marks what a load
   leaves as it is: the SDL handles, the presentation's buffers, the pacing, the settings. */
static SDL_Renderer* g_renderer PORT_UNSAVED = NULL;
static SDL_Texture* g_texture PORT_UNSAVED = NULL;
static bool g_texture_shown PORT_UNSAVED = false;  /* the last picture was g_texture (the menu's pause shows it again) */
static const char* g_screen_shown = "none";  /* the screen the last picture showed (a save state's label) */
static uint32_t g_fb[SCREEN_WIDTH * SCREEN_HEIGHT];
static unsigned long g_frame_count = 0;
static uint64_t g_next_frame_ns PORT_UNSAVED = 0;
static volatile bool g_screen_returned = false;  /* read after longjmp */
/* The run's options and the C library's jump buffer are this process's: a state from another run
   (a save state file, docs/DECISIONS.md "Save states, phase 2") must not bring back its own. */
static unsigned long g_frame_limit PORT_UNSAVED = 0;
static jmp_buf g_quit_jmp PORT_UNSAVED;
static unsigned long g_test_press_frame PORT_UNSAVED = 0;
static bool g_test_expect_return PORT_UNSAVED = false;
static unsigned long g_shot_frame PORT_UNSAVED = 0;
static const char* g_start_wram_path PORT_UNSAVED = NULL;
static const char* g_shot_path PORT_UNSAVED = NULL;
static unsigned long g_window_shot_frame PORT_UNSAVED;
static const char* g_window_shot_path PORT_UNSAVED;
static unsigned long g_shots_first PORT_UNSAVED = 0;
static unsigned long g_shots_last PORT_UNSAVED = 0;
static const char* g_shots_dir PORT_UNSAVED = NULL;
static unsigned long g_shots_every PORT_UNSAVED = 1;
static unsigned long g_wram_out_frame PORT_UNSAVED = 0;
/* --bonus-trace (tests): the secret-bonus helper's end-of-race state and prizes (bonus_helper.c). */
static bool g_bonus_trace PORT_UNSAVED = false;
/* --race-info-trace (tests): the top five, fuel and protection (race_info.c). */
static bool g_race_info_trace PORT_UNSAVED = false;
/* --pads-trace (tests): a line whenever the game's pad words or its VS players word change. */
static bool g_pads_trace PORT_UNSAVED = false;
static const char* g_wram_out_path PORT_UNSAVED = NULL;
/* --wram-at, repeatable (test only): the original's memory handed over at these refreshes */
#define WRAM_AT_MAX 2048
static unsigned long g_wram_at_frame[WRAM_AT_MAX] PORT_UNSAVED;
static const char* g_wram_at_path[WRAM_AT_MAX] PORT_UNSAVED;
static int g_wram_at_n PORT_UNSAVED = 0;
/* --wram-poke, repeatable (test only): a 16-bit word written into game memory at a refresh, after
   any --wram-at of that refresh (e.g. the VS race index $0444, to reach a later VS track) */
#define WRAM_POKE_MAX 64
static unsigned long g_wram_poke_frame[WRAM_POKE_MAX] PORT_UNSAVED;
static uint32_t g_wram_poke_addr[WRAM_POKE_MAX] PORT_UNSAVED;
static uint16_t g_wram_poke_value[WRAM_POKE_MAX] PORT_UNSAVED;
static int g_wram_poke_n PORT_UNSAVED = 0;
static unsigned long g_compare_frame PORT_UNSAVED = 0;
static const char* g_compare_path PORT_UNSAVED = NULL;
static bool g_fast PORT_UNSAVED = false;

/* The two-task screens (platform_task_split): task 2 runs on this thread, on a stack the port
   owns (coroutine.h), its turn inside task 1's refresh. The stack, the two contexts and the flags
   are frame.c's globals: a save state keeps them (docs/DECISIONS.md, "Save states, phase 1.5").
   The stack's size: the deepest use measured over shop_lvl5 (five two-task screens: the shop, the
   championship, the ticker) was 863 bytes; 128 KB leaves room for what a fault or port_fatal's
   message box may need there. The guard words at its bottom are checked after each turn. */
#define TASK2_STACK_SIZE ((size_t)128u * 1024u)
#define TASK2_GUARD_WORDS 16u
#define TASK2_GUARD 0x5441534B32475244ULL
static bool g_split_active = false;
static bool g_task2_running = false;
static bool g_task2_started = false;
static bool g_in_task2 = false;
static void (*g_task2_fn)(uint16_t) = NULL;
/* task 1's side of the switch: the refresh, on the thread's own stack (this process's) */
static coro_ctx g_task1_ctx PORT_UNSAVED;
static coro_ctx g_task2_ctx;
static _Alignas(64) unsigned char g_task2_stack[TASK2_STACK_SIZE];

/* The game's code on its own stack (coroutine.h; docs/DECISIONS.md, "Save states, phase 2"): its
   context, where it waits for a refresh, is saved (the stack's part in use is copied with it);
   the refresh's side, on the thread's own stack, is this process's. The screens to run are the
   command line's. */
static coro_ctx g_game_ctx;
static coro_ctx g_host_ctx PORT_UNSAVED;
#define SCREEN_LIST_MAX 16
static char g_screen_list[256] PORT_UNSAVED;
static char* g_screen_names[SCREEN_LIST_MAX] PORT_UNSAVED;
static int g_screen_count PORT_UNSAVED;
#define GAME_GUARD_WORDS 16u

static void game_stack_check(void) {
    const uint64_t* guard = (const uint64_t*)(const void*)coro_game_stack();
    for (unsigned i = 0; i < GAME_GUARD_WORDS; ++i) {
        if (guard[i] != TASK2_GUARD) {
            port_fatal("the game's code ran past the bottom of its stack");
        }
    }
}

static void refresh(void);

/* A refresh asked by the game's code (its frame waits): back to the refresh's side, which runs
   it and comes back. */
static void game_refresh(void) {
    if (g_in_task2) {
        port_fatal("a refresh asked from the two-task screen's second task");
    }
    coro_switch(&g_game_ctx, &g_host_ctx, NULL, 0);
}

typedef struct {
    long step;
    uint16_t mask;
    uint8_t pad;                        /* 0: controller 1; 1-3: players 2-4 (a "2:", "3:" or "4:" line) */
} MovieEvent;

static MovieEvent* g_movie_events PORT_UNSAVED = NULL;  /* the movie: this run's (its place is saved) */
static size_t g_movie_len PORT_UNSAVED = 0;
static size_t g_movie_idx = 0;
static uint16_t g_movie_held = 0;
static uint16_t g_movie_held_p[4];      /* players 2-4's buttons ([1..3]: "2:", "3:", "4:" lines) */
static long g_movie_offset PORT_UNSAVED = 0;
/* --movie-offset-from FRAME N, given once per re-alignment (the console's longer loads): from
   port frame FRAME on, the offset is N; the switch with the latest FRAME not after the frame
   wins. */
#define MAX_MOVIE_OFFSET_SWITCHES 16
static unsigned long g_movie_switch_frame[MAX_MOVIE_OFFSET_SWITCHES] PORT_UNSAVED;
static long g_movie_switch_value[MAX_MOVIE_OFFSET_SWITCHES] PORT_UNSAVED;
static int g_movie_switches PORT_UNSAVED = 0;

static uint16_t movie_buttons_for_frame(unsigned long frame) {
    if (g_movie_events == NULL) {
        return 0;
    }
    long offset = g_movie_offset;
    unsigned long best = 0;
    bool found = false;
    for (int i = 0; i < g_movie_switches; ++i) {
        if (frame >= g_movie_switch_frame[i] && (!found || g_movie_switch_frame[i] >= best)) {
            best = g_movie_switch_frame[i];
            offset = g_movie_switch_value[i];
            found = true;
        }
    }
    long step = (long)frame + offset;
    while (g_movie_idx < g_movie_len && g_movie_events[g_movie_idx].step <= step) {
        if (g_movie_events[g_movie_idx].pad != 0u) {
            g_movie_held_p[g_movie_events[g_movie_idx].pad] = g_movie_events[g_movie_idx].mask;
        } else {
            g_movie_held = g_movie_events[g_movie_idx].mask;
        }
        ++g_movie_idx;
    }
    return g_movie_held;
}

void platform_set_interrupts(uint8_t value) {
    nmi_enabled = (value & 0x80) != 0;
}

bool video_is_pal(void) {
    return false;
}

bool sound_is_ready(void) {
    return true;
}

/* Test only (--sound-replay FILE): the messages the original game sent to its sound driver,
   recorded on the decomp's bench (one per line: a frame number, then the 16 bytes in hex). From
   the port's first message that asks for song 1, each message is replaced by the next recorded
   one (the file starts with the original's song request), so that the native player hears what
   the original's driver heard: in a race, the engine and the race's effects (the port cannot
   run a race yet). */
static uint8_t (*g_replay)[16] PORT_UNSAVED;  /* the recording: this run's (its place is saved) */
static size_t g_replay_len PORT_UNSAVED;
static size_t g_replay_at;
static bool g_replay_on;

bool port_set_sound_replay(const char* path) {
    FILE* f = fopen(path, "r");
    if (f == NULL) return false;
    char line[256];
    size_t cap = 0;
    while (fgets(line, sizeof line, f) != NULL) {
        if (line[0] == '#' || line[0] == '\n' || line[0] == '\r') continue;
        unsigned b[16];
        unsigned long frame;
        if (sscanf(line, "%lu %x %x %x %x %x %x %x %x %x %x %x %x %x %x %x %x", &frame, &b[0], &b[1], &b[2],
                   &b[3], &b[4], &b[5], &b[6], &b[7], &b[8], &b[9], &b[10], &b[11], &b[12], &b[13], &b[14],
                   &b[15]) != 17) {
            fclose(f);
            port_fatal("--sound-replay: a line is not a frame and 16 bytes");
        }
        if (g_replay_len == cap) {
            cap = cap ? cap * 2 : 4096;
            uint8_t (*next)[16] = realloc(g_replay, cap * sizeof *g_replay);
            if (next == NULL) port_fatal("--sound-replay: out of memory");
            g_replay = next;
        }
        for (int i = 0; i < 16; ++i) g_replay[g_replay_len][i] = (uint8_t)b[i];
        ++g_replay_len;
    }
    fclose(f);
    if (g_replay_len == 0 || g_replay[0][2] != 1) port_fatal("--sound-replay: the file must start with a request for song 1");
    return true;
}

void sound_send_frame(const uint8_t msg[16]) {
    if (g_replay != NULL) {
        if (!g_replay_on && msg[2] == 1) g_replay_on = true;
        if (g_replay_on) {
            if (g_replay_at >= g_replay_len) return;  /* the recording has ended */
            msg = g_replay[g_replay_at++];
            if (g_replay_at == g_replay_len) {
                printf("sound replay: %zu messages played\n", g_replay_len);
                fflush(stdout);
            }
        }
    }
    memcpy(g_sound_last_msg, msg, sizeof(g_sound_last_msg));
    g_sound_last_frame = g_frame_count;
    (void)g_sound_last_frame;
    /* One step of the native player per message, as the original driver takes one. */
    sequencer_message(msg);
}

unsigned long port_frame_number(void) {
    return g_frame_count;
}

/* Test only (--sound-effect FRAME ID): at FRAME, the menus' effect request ID, written as the
   game's own menu code writes it (func_80894E: volume $FF, note 0, all voices). */
#define MAX_TEST_EFFECTS 32
static unsigned long g_test_effect_frame[MAX_TEST_EFFECTS] PORT_UNSAVED;
static uint8_t g_test_effect_id[MAX_TEST_EFFECTS] PORT_UNSAVED;
static int g_test_effects PORT_UNSAVED;

void port_add_test_effect(unsigned long frame, uint8_t id) {
    if (g_test_effects >= MAX_TEST_EFFECTS) port_fatal("--sound-effect: too many");
    g_test_effect_frame[g_test_effects] = frame;
    g_test_effect_id[g_test_effects] = id;
    ++g_test_effects;
}

static void test_effects_for_frame(unsigned long frame) {
    for (int i = 0; i < g_test_effects; ++i) {
        if (g_test_effect_frame[i] != frame) continue;
        wr8(0x0463, g_test_effect_id[i]);
        wr8(0x0464, 0xFF);
        wr8(0x0465, 0x00);
        wr8(0x0466, 0xFF);
        wr8(0x0467, 0x00);
    }
}

const uint8_t* port_sound_last_message(void) {
    return g_sound_last_msg;
}

/* No DSP-4 byte port: since decomp 9b02d0e (request A done) the game's C never calls
   dsp4_port_write16/dsp4_port_read16, so the port defines neither (all its DSP-4 is the decomp's
   native src/dsp4.c). */

static bool screen_guard_trip(const char* what);

void port_fatal(const char* what) {
    screen_guard_trip(what);  /* another release, inside a screen's drawing: back, not drawn */
    fprintf(stderr, "FATAL (frame %lu): %s\n", g_frame_count, what);
    const char* dir = port_report_dir();
    port_report_stop(g_frame_count, what);
    /* The error box waits for a click: shown to a player, not in a test run (--frames, or
       headless), where nobody is there to close it and a hidden window would hold the suite. */
    if (getenv("TG3000_HEADLESS") == NULL && g_frame_limit == 0) {
        char text[1600];
        if (dir != NULL) {
            snprintf(text, sizeof text, tr("%s\n\n(frame %lu) Report saved in:\n%s"), what, g_frame_count, dir);
        } else {
            snprintf(text, sizeof text, "%s", what);
        }
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Top Gear 3000", text, NULL);
    }
    exit(1);
}

static void run_mode1_irqs(void);
static void run_vs_irqs(void);

/* EXPERIMENTAL (--race-60, [game] race_60; off by default): the race one refresh a step
   (docs/DECISIONS.md, "Experimental: 60 pictures a second in the race"). */
static bool g_race_60 PORT_UNSAVED = false;

void port_set_race_60(bool on) {
    g_race_60 = on;
}

/* The one-player race's HUD with one refresh a step. nmi_race_full draws the HUD only when its
   transfer budget is still whole, i.e. on a refresh that took no frame; with one refresh a step
   every refresh takes one, so the HUD would never be drawn again (and race_hud_digits, which the
   body runs only once the last HUD was drawn, $00B8 bit 2, would stop too). Here, after a
   frame-taking NMI, the part of the game's NMI that a refresh taking no frame would have run:
   $00B8 bit 2 cleared and, if it was set, race_hud_draw (the game's own code; no transfer budget,
   no hardware modelled). Once a step, as with 2 or 3 refreshes (the body sets bit 2 once a step). */
static void race_60_hud(void) {
    if (!g_race_60) {
        return;
    }
    const uint16_t b8 = rd16(0x00B8);
    if ((b8 & 0x0004u) != 0u) {
        wr16(0x00B8, (uint16_t)(b8 & ~0x0004u));
        race_hud_draw();
    }
}

uint16_t port_nmi_hook(void) {
    return code_us(0x80, rd16(0x0008));
}

static void run_nmi_dispatch(void) {
    uint8_t op = rd8(0x0000);
    if (op != 0x5C) {
        char msg[128];
        snprintf(msg, sizeof(msg), "unexpected NMI vector opcode 0x%02X at $0000", op);
        port_fatal(msg);
    }

    uint32_t target = (uint32_t)rd8(0x0001)
                    | ((uint32_t)rd8(0x0002) << 8)
                    | ((uint32_t)rd8(0x0003) << 16);

    if (target == 0x808807u) {
        /* the bank-$80 hook as the USA's address: on another release the decomp writes that
           release's (tg3000_rom16); the race's, VS's and mode 1's below are written as the USA's
           (the same places in the three ROMs) */
        uint16_t sub = port_nmi_hook();
        race_start_screen_note_nmi(sub);
        nmi_prologue();
        switch (sub) {
            case 0x8934: nmi_tail(); break;
            case 0xFBD1: nmi_target_80FBD1(); break;
            case 0xFC14: nmi_target_80FC14(); break;
            case 0xFC5F: nmi_target_80FC5F(); break;
            case 0xE28C: nmi_target_80E28C(); break;
            case 0xE175: nmi_target_80E175(); break;
            case 0xD784: nmi_target_80D784(); break;
            /* The game's ending's three scenes (decomp 7bf46c9, ending_run). */
            case 0xFCAD: assets_ending_note_nmi(); nmi_target_80FCAD(); break;
            case 0xFCCB: assets_ending_note_nmi(); nmi_target_80FCCB(); break;
            case 0xFCE9: assets_ending_note_nmi(); nmi_target_80FCE9(); break;
            case 0xB97B:
                port_fatal("the two-task screens (championship, shop) are not supported yet");
                break;
            default: {
                char msg[128];
                snprintf(msg, sizeof(msg), "unknown NMI dispatch target 0x%04X", sub);
                port_fatal(msg);
                break;
            }
        }
    } else if (target == 0x858377u) {
        /* The race NMI (set by race_load, $82:8428): its prologue, then its two targets
           (measured on the bench, autopilot_60k.txt: $838A on the two frames before the road's
           first frame, $83CE on every race frame after). The race's first slice is drawn after
           it (race_screen.c). */
        uint16_t sub = rd16(0x0008);
        race_screen_note_nmi(sub);
        nmi_race_prologue();
        switch (sub) {
            case 0x838A: nmi_race_tail(); break;
            case 0x83CE: {
                const bool takes = (rd16(0x00B8) & 0x0001u) != 0u;
                nmi_race_full();
                if (takes) {
                    race_60_hud();
                }
                break;
            }
            default: {
                char msg[128];
                snprintf(msg, sizeof(msg), "unknown race NMI target 0x%04X", sub);
                port_fatal(msg);
                break;
            }
        }
    } else if (target == 0x838623u) {
        /* The race wrapper's own NMI (race_wrapper_head sets it; race_load replaces it before
           any wait, so the one-player race never runs it). The VS race's load waits under it
           (vs_race_load to vs_race_start; bench: about 97 frames). In C since decomp 1ad12bb
           (request V): the sound frame, the pads, $0024 and $00BA counted; no dispatch. */
        nmi_race_wrapper();
    } else if (target == 0x839721u) {
        /* The VS race's NMI (vs_race_start sets it, with $0008 = $9777): its prologue, then its
           one target, the full frame. Nothing of the VS race is drawn yet. */
        uint16_t sub = rd16(0x0008);
        race_screen_note_nmi(sub);  /* the frame taken, the two scroll tables it loads */
        nmi_vs_prologue();
        if (sub == 0x9777u) {
            assets_race_set_view(0);
            nmi_vs_full();
            run_vs_irqs();
            assets_race_set_view(0);
        } else {
            char msg[128];
            snprintf(msg, sizeof(msg), "unknown VS race NMI target 0x%04X", sub);
            port_fatal(msg);
        }
    } else if (target == 0x858AF2u) {
        /* Mode 1's NMI (the race wrapper's two-view race, the title's second demo; mode1_load
           sets it with $0008 = $8B05, mode1_track_start_head with $8B49): its prologue, then
           the tail or the full frame. In C since decomp adaebdb. Nothing of mode 1 is drawn yet;
           its raster IRQs are not run (the port runs no raster IRQ in the races). */
        uint16_t sub = rd16(0x0008);
        race_screen_note_nmi(sub);  /* which view it takes, the scroll tables it names */
        nmi_mode1_prologue();
        switch (sub) {
            case 0x8B05: nmi_mode1_tail(); break;
            case 0x8B49: assets_race_set_view(0); nmi_mode1_full(); run_mode1_irqs(); assets_race_set_view(0); break;
            default: {
                char msg[128];
                snprintf(msg, sizeof(msg), "unknown mode 1 NMI target 0x%04X", sub);
                port_fatal(msg);
                break;
            }
        }
    } else {
        char msg[128];
        snprintf(msg, sizeof(msg), "unknown NMI vector target 0x%06X", (unsigned int)target);
        port_fatal(msg);
    }
}

bool port_in_second_task(void) {
    return g_in_task2;
}

/* Task 2's first frame on its own stack: the game's task, then back to task 1 for good. */
static void task2_main(void) {
    g_task2_fn(0x0200);
    g_task2_running = false;
    g_in_task2 = false;
    coro_jump(&g_task1_ctx, NULL, 0);
}

/* Task 1, inside its refresh: task 2 runs until it waits for the next frame (or returns). */
static void task2_turn(void) {
    g_in_task2 = true;
    if (!g_task2_started) {
        g_task2_started = true;
        uint64_t* guard = (uint64_t*)(void*)g_task2_stack;
        for (unsigned i = 0; i < TASK2_GUARD_WORDS; ++i) {
            guard[i] = TASK2_GUARD;
        }
        coro_start(&g_task1_ctx, g_task2_stack, sizeof g_task2_stack, task2_main);
    } else {
        coro_switch(&g_task1_ctx, &g_task2_ctx, g_task2_stack, sizeof g_task2_stack);
    }
    g_in_task2 = false;
    const uint64_t* guard = (const uint64_t*)(const void*)g_task2_stack;
    for (unsigned i = 0; i < TASK2_GUARD_WORDS; ++i) {
        if (guard[i] != TASK2_GUARD) {
            port_fatal("the two-task screen's second task ran past the bottom of its stack");
        }
    }
}

/* Task 2 (platform_wait_vblank): back to task 1 until its next refresh gives the turn. */
static void task2_yield(void) {
    coro_switch(&g_task2_ctx, &g_task1_ctx, NULL, 0);
}

/* The split ends (platform_task_join, a quit, a load): task 2, if it still runs, is left where
   it waits; its stack is the port's own memory, nothing to free. */
static void task_cleanup_split(void) {
    if (!g_split_active) {
        return;
    }
    g_task2_fn = NULL;
    g_task2_running = false;
    g_task2_started = false;
    g_in_task2 = false;
    g_split_active = false;
    cheats_shop_join(g_frame_count);  /* the shop unlock's real counts back (cheats.h) */
}

void platform_task_split(void (*task)(uint16_t dp)) {
    if (g_split_active) {
        port_fatal("nested platform_task_split is not supported");
    }
    if (task == NULL) {
        port_fatal("platform_task_split called with NULL task");
    }
    g_task2_fn = task;
    champ_screen_note_split();
    /* the shop unlock (cheats.h): the shop's lists raised before either task reads them */
    cheats_shop_split(g_frame_count);
    g_task2_running = true;
    g_task2_started = false;  /* its first turn comes at task 1's next frame wait */
    g_in_task2 = false;
    g_split_active = true;
}

void platform_task_join(void) {
    if (!g_split_active) {
        return;
    }
    if (g_in_task2) {
        port_fatal("platform_task_join called from task 2");
    }
    task_cleanup_split();
}

/* While a password is typed in (password_typer.c), a key or a button the player presses stops
   it, and only stops it; not F5 (a save), F9 (a load, which stops it itself), F6/F7 (the save
   slot), F12, nor a modifier alone. */
static bool stops_typing(const SDL_Event* e) {
    if (e->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
        return true;
    }
    if (e->type != SDL_EVENT_KEY_DOWN || e->key.repeat) {
        return false;
    }
    const SDL_Keycode k = e->key.key;
    return k != SDLK_F5 && k != SDLK_F9 && k != SDLK_F6 && k != SDLK_F7 && k != SDLK_F12 && k != SDLK_LCTRL && k != SDLK_RCTRL && k != SDLK_LSHIFT
           && k != SDLK_RSHIFT && k != SDLK_LALT && k != SDLK_RALT && k != SDLK_LGUI && k != SDLK_RGUI;
}

/* The event queue: quit, the in-game menu's events (overlay.h: F10, Alt+Enter, the keyboard
   while it is open), Esc, F12, Ctrl+V, the controllers plugged in or out. Then the menu's choices
   are applied, once, before anything reads this refresh's buttons. */
static void state_point(void);
static void state_slot_step(int d);

static void poll_events(void) {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_EVENT_QUIT) {
            task_cleanup_split();
            longjmp(g_quit_jmp, 1);
        }
        if (overlay_event(&event)) {
            continue;
        }
        if (password_typer_active() && stops_typing(&event)) {
            password_typer_cancel(g_frame_count, SDL_GetRenderWindow(g_renderer), "a key");
            continue;
        }
        if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_V && (event.key.mod & SDL_KMOD_CTRL) != 0) {
            /* Ctrl+V: the clipboard's password typed in on the PASSWORD screen (password_typer.c) */
            if (!event.key.repeat) {
                char* clip = SDL_GetClipboardText();
                password_typer_request(clip != NULL ? clip : "");
                SDL_free(clip);
                port_input_hide_key(event.key.scancode);
            }
            continue;
        }
        if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_ESCAPE && !event.key.repeat) {
            task_cleanup_split();
            longjmp(g_quit_jmp, 1);
        }
        if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_F12 && !event.key.repeat) {
            port_report_mark(g_frame_count);  /* --debug-report: a moment the tester marks */
        }
        if (event.type == SDL_EVENT_KEY_DOWN && (event.key.key == SDLK_F5 || event.key.key == SDLK_F9)) {
            /* save states: taken at the next refresh's start (state_point), the current slot */
            if (!event.key.repeat) {
                savestate_request(event.key.key == SDLK_F5 ? SAVESTATE_SAVE : SAVESTATE_LOAD, -1);
            }
            continue;
        }
        if (event.type == SDL_EVENT_KEY_DOWN && (event.key.key == SDLK_F6 || event.key.key == SDLK_F7)) {
            if (!event.key.repeat) {
                state_slot_step(event.key.key == SDLK_F6 ? -1 : 1);  /* the save states' slot */
            }
            continue;
        }
        port_input_event(&event);
    }
    overlay_sync();
    bonus_mod_sync(g_frame_count);  /* bonus B, a mod (off unless asked): the same sync point */
    whiteout_mod_sync(g_frame_count);  /* White out, a mod (off unless asked): the same */
    very_hard_mod_sync(g_frame_count);  /* Very Hard, a mod (off unless asked): the same */
    port_input_set_blocked(overlay_open());  /* the menu open: the game sees no button */
}

/* The game's picture in the window: where the in-game menu puts it (below its bar, integer
   scaled) when the menu runs; otherwise the renderer's 256x224 logical presentation (main.c), as
   in every test. */
/* The internal resolution (QoL, [game] internal_scale; docs/DECISIONS.md, "Internal
   resolution"): on a player's window, the one-player race's road and the Mode 7 screens'
   picture (title, intro, ticker) are drawn again at k times the game's lines and columns
   (race_screen_draw_hd, title/intro/ticker_screen_draw_hd), k the smaller of the setting and
   the window's whole scale. Every other screen, and every test, shows the 256x224 picture as
   before. */
static uint32_t* g_hd PORT_UNSAVED;
static int g_hd_k PORT_UNSAVED;
static SDL_Texture* g_hd_tex PORT_UNSAVED;
static SDL_Texture* g_present_tex PORT_UNSAVED;  /* the texture the last picture was drawn from */
static const uint32_t* g_present_argb PORT_UNSAVED; /* the last picture's pixels, w x h, for a shader preset */
static int g_present_argb_w PORT_UNSAVED;
static int g_present_argb_h PORT_UNSAVED;
static int g_hd_check PORT_UNSAVED;              /* --hd-check K (tests) */

/* The screens that draw at k, by the name present_frame gives the picture drawn. */
typedef struct {
    const char* name;
    bool (*draw)(const uint32_t* fb, uint32_t* hd, int k);
    unsigned long pass;     /* --hd-check: the frames checked before the pass line */
    unsigned long checked;
    double ms;              /* --hd-check: the time drawing them took */
} hd_screen;
static hd_screen g_hd_screens[] PORT_UNSAVED = {
    {"race", race_screen_draw_hd, 300u, 0u, 0.0},
    {"title", title_screen_draw_hd, 2600u, 0u, 0.0},
    {"intro", intro_screen_draw_hd, 1400u, 0u, 0.0},
    {"ticker", ticker_screen_draw_hd, 600u, 0u, 0.0},
};

static hd_screen* hd_screen_for(const char* drawn_name) {
    for (size_t i = 0; i < sizeof(g_hd_screens) / sizeof(g_hd_screens[0]); ++i) {
        if (strcmp(g_hd_screens[i].name, drawn_name) == 0) {
            return &g_hd_screens[i];
        }
    }
    return NULL;
}

void port_set_hd_check(int k) {
    g_hd_check = k;
}

static bool hd_buffer_for(int k, bool texture) {
    if (g_hd_k != k) {
        free(g_hd);
        g_hd = (uint32_t*)malloc((size_t)SCREEN_WIDTH * (size_t)SCREEN_HEIGHT * (size_t)(k * k) * sizeof(uint32_t));
        if (g_hd_tex != NULL) {
            SDL_DestroyTexture(g_hd_tex);
            g_hd_tex = NULL;
        }
        g_hd_k = g_hd != NULL ? k : 0;
        if (g_hd == NULL) {
            return false;
        }
    }
    if (texture && g_hd_tex == NULL) {
        g_hd_tex = SDL_CreateTexture(g_renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING,
                                     SCREEN_WIDTH * k, SCREEN_HEIGHT * k);
        if (g_hd_tex == NULL) {
            return false;
        }
        SDL_SetTextureScaleMode(g_hd_tex, SDL_SCALEMODE_NEAREST);
    }
    return true;
}

/* The scale to draw the race or a Mode 7 screen at now: 1 (the 256x224 picture) outside a
   player's window. */
static int hd_scale_now(void) {
    const int want = settings_current()->internal_scale;
    SDL_FRect dst;
    if (want < 2 || !overlay_game_rect(&dst)) {
        return 1;
    }
    const int win = (int)(dst.h / (float)SCREEN_HEIGHT + 0.5f);
    return want < win ? want : win;
}

/* Tests (--hd-check K): a screen drawn at K must give the 256x224 picture back at every
   (K x, K y) (sub-row and sub-column 0 are the game's own row and column). */
static void hd_check_screen(hd_screen* sc) {
    if (!hd_buffer_for(g_hd_check, false)) {
        return;
    }
    const uint64_t t0 = SDL_GetPerformanceCounter();
    if (!sc->draw(g_fb, g_hd, g_hd_check)) {
        return;
    }
    sc->ms += (double)(SDL_GetPerformanceCounter() - t0) * 1000.0 / (double)SDL_GetPerformanceFrequency();
    const int k = g_hd_check;
    const size_t W = (size_t)SCREEN_WIDTH * (size_t)k;
    unsigned bad = 0;
    for (int y = 0; y < SCREEN_HEIGHT; ++y) {
        for (int x = 0; x < SCREEN_WIDTH; ++x) {
            if (g_hd[(size_t)(y * k) * W + (size_t)(x * k)] != g_fb[y * SCREEN_WIDTH + x]) {
                ++bad;
            }
        }
    }
    if (bad != 0u) {
        printf("hd check mismatch: frame %lu, %u pixels\n", g_frame_count, bad);
    }
    if (++sc->checked == sc->pass) {
        printf("hd check: %lu %s frames at %dx give the picture back\n", sc->pass, sc->name, k);
        printf("hd check time: %s at %dx, %.2f ms a picture\n", sc->name, k, sc->ms / (double)sc->checked);
    }
    fflush(stdout);
}

/* Tests (--gpu-road-check K, a hidden window on the GPU renderer): every race picture's larger
   road drawn both ways at K, the CPU's (race_screen_draw_hd) and the shader's (gpu_road.c, read
   back), and the pixels that differ counted (docs/DECISIONS.md, "The race's road drawn by a
   shader"). Pictures the shader declines are counted as the CPU's. */
static int g_gpu_road_check PORT_UNSAVED;
static struct {
    unsigned long checked, by_shader, by_cpu, pixels;
    unsigned largest;  /* the largest difference in one colour channel */
    double ms;         /* the shader's draw and read-back */
} g_grc PORT_UNSAVED;
#define GPU_ROAD_CHECK_PASS 300u

static void gpu_road_check_line(const char* what) {
    printf("gpu road check%s: %lu race frames at %dx: %lu by the shader, %lu by the CPU, %lu pixels differ "
           "(largest channel difference %u), %.2f ms a picture drawn and read back\n",
           what, g_grc.checked, g_gpu_road_check, g_grc.by_shader, g_grc.by_cpu, g_grc.pixels, g_grc.largest,
           g_grc.by_shader != 0u ? g_grc.ms / (double)g_grc.by_shader : 0.0);
    fflush(stdout);
}

/* the whole run's count, at the end (the pass line comes at GPU_ROAD_CHECK_PASS) */
static void gpu_road_check_total(void) {
    gpu_road_check_line(" total");
}

void port_set_gpu_road_check(int k) {
    g_gpu_road_check = k;
    atexit(gpu_road_check_total);
}

static void gpu_road_check_picture(void) {
    const int k = g_gpu_road_check;
    if (!hd_buffer_for(k, false) || !race_screen_draw_hd(g_fb, g_hd, k)) {
        return;  /* not a race picture drawn (a blank one) */
    }
    const uint64_t t0 = SDL_GetPerformanceCounter();
    SDL_Texture* t = gpu_road_draw(g_renderer, g_texture, k);
    ++g_grc.checked;
    if (t == NULL) {
        ++g_grc.by_cpu;
        printf("gpu road check: frame %lu by the CPU: %s\n", g_frame_count, race_screen_gpu_declined());
    } else {
        SDL_Texture* before = SDL_GetRenderTarget(g_renderer);
        SDL_Surface* s = SDL_SetRenderTarget(g_renderer, t) ? SDL_RenderReadPixels(g_renderer, NULL) : NULL;
        SDL_SetRenderTarget(g_renderer, before);
        SDL_Surface* argb = s;
        if (s != NULL && s->format != SDL_PIXELFORMAT_ARGB8888) {
            argb = SDL_ConvertSurface(s, SDL_PIXELFORMAT_ARGB8888);
        }
        g_grc.ms += (double)(SDL_GetPerformanceCounter() - t0) * 1000.0 / (double)SDL_GetPerformanceFrequency();
        const int W = SCREEN_WIDTH * k, H = SCREEN_HEIGHT * k;
        if (argb == NULL || argb->w != W || argb->h != H) {
            printf("gpu road check: frame %lu, no read-back (%s)\n", g_frame_count, SDL_GetError());
            g_grc.pixels += (unsigned long)W * (unsigned long)H;
        } else {
            ++g_grc.by_shader;
            unsigned long bad = 0;
            for (int Y = 0; Y < H; ++Y) {
                const uint32_t* got = (const uint32_t*)((const uint8_t*)argb->pixels + (size_t)Y * (size_t)argb->pitch);
                const uint32_t* want = &g_hd[(size_t)Y * (size_t)W];
                for (int X = 0; X < W; ++X) {
                    const uint32_t a = got[X], b = want[X];
                    if (((a ^ b) & 0x00FFFFFFu) == 0u) {
                        continue;
                    }
                    ++bad;
                    for (int sh = 0; sh <= 16; sh += 8) {
                        const int d = (int)((a >> sh) & 0xFFu) - (int)((b >> sh) & 0xFFu);
                        const unsigned ad = (unsigned)(d < 0 ? -d : d);
                        if (ad > g_grc.largest) {
                            g_grc.largest = ad;
                        }
                    }
                }
            }
            if (bad != 0u) {
                printf("gpu road check mismatch: frame %lu, %lu pixels\n", g_frame_count, bad);
            }
            g_grc.pixels += bad;
        }
        if (argb != NULL && argb != s) {
            SDL_DestroySurface(argb);
        }
        if (s != NULL) {
            SDL_DestroySurface(s);
        }
    }
    if (g_grc.checked == GPU_ROAD_CHECK_PASS) {
        gpu_road_check_line("");
    }
    fflush(stdout);
}

/* 3D mode (experimental, [video] race_3d; docs/DECISIONS.md, "3D mode (experimental)" and its
   phases): a lit race picture (one player; phase 3 the split race's two views, phase 4 the VS
   race's four) drawn as a 3D scene by gpu_race3d.c from race_screen_3d_facts, in a
   player's window on the GPU renderer; every picture it does not draw is shown as today. The
   reason a race picture stays 2D goes to the debug report once, when it changes ("# 3d:"); tests
   (--race-3d-check N) count the pictures each way. Presentation only: the game's memory and its
   timing are the same (the determinism test compares them). */
static race_3d_facts g_r3f PORT_UNSAVED;
static char g_r3_last[400] PORT_UNSAVED;   /* the last reason noted ("" drawn in 3D; phase 4: room for the
                                               VS race's four views' reasons) */
static bool g_r3_noted PORT_UNSAVED;
static int g_r3_check PORT_UNSAVED;         /* --race-3d-check N */
static unsigned long g_r3_shot_first PORT_UNSAVED;  /* --race-3d-shots FIRST EVERY DIR (with the check) */
static unsigned long g_r3_shot_every PORT_UNSAVED;
static const char* g_r3_shot_dir PORT_UNSAVED;
static struct {
    unsigned long checked, in_3d, in_2d;
    double ms;  /* the facts and the scene queued, a picture */
    unsigned long cards[3];  /* the cards drawn, by RACE_3D_CARD_* */
    unsigned long views_2d;  /* phase 3: split race views shown in 2D in a picture otherwise in 3D */
    unsigned long split_3d;  /* split race pictures with both views in 3D */
    unsigned long vs_3d;     /* phase 4: VS race pictures with all four views in 3D */
    unsigned long vs_views_2d;  /* phase 4: VS race views shown in 2D in a picture otherwise in 3D */
} g_r3c PORT_UNSAVED;

static void race_3d_check_line(const char* what) {
    printf("race 3d check%s: %lu race frames: %lu in 3D, %lu shown in 2D, %.2f ms a picture for the facts and "
           "the scene; cards: %lu at their own depth, %lu own but by their box, %lu cut by their box; split race: "
           "%lu pictures with both views in 3D, %lu views shown in 2D in pictures otherwise in 3D; VS race: %lu "
           "pictures with all four views in 3D, %lu views shown in 2D in pictures otherwise in 3D\n",
           what, g_r3c.checked, g_r3c.in_3d, g_r3c.in_2d, g_r3c.in_3d != 0u ? g_r3c.ms / (double)g_r3c.in_3d : 0.0,
           g_r3c.cards[RACE_3D_CARD_OWN], g_r3c.cards[RACE_3D_CARD_OWN_BOX], g_r3c.cards[RACE_3D_CARD_BOX],
           g_r3c.split_3d, g_r3c.views_2d - g_r3c.vs_views_2d, g_r3c.vs_3d, g_r3c.vs_views_2d);
    const race_3d_ahead_check a = race_screen_3d_ahead_check();
    printf("race 3d road ahead%s: %lu rows compared with the game's own, %lu unlike, %lu views cut short; %lu views "
           "without their sprite stream\n", what, a.rows, a.unlike, a.cut, a.no_stream);
    fflush(stdout);
}

static void race_3d_check_total(void) {
    race_3d_check_line(" total");
}

void port_set_race_3d_check(int n) {
    g_r3_check = n;
    atexit(race_3d_check_total);
}

/* Tests (--race-3d-cards F, with the check): frame F's cards counted, and the pairs of cards of
   their own (a car's or an object's) whose boxes overlap on the screen at different depths, and how
   many of those are two cars. */
static unsigned long g_r3_cards_frame PORT_UNSAVED;

void port_set_race_3d_cards(unsigned long frame) {
    g_r3_cards_frame = frame;
}

static void race_3d_cards_line(void) {
    int cards = 0, own = 0, pairs = 0, car_pairs = 0, near = 0, owners = 0;
    for (int v = 0; v < g_r3f.views; ++v) {  /* (the split race: both views', each view's own pairs) */
        const race_3d_view* f = &g_r3f.view[v];
        if (!f->in_3d) {
            continue;
        }
        cards += f->cards;
        owners += f->owners;
        for (int i = 0; i < f->cards; ++i) {
            const race_3d_card* a = &f->card[i];
            if (a->from != RACE_3D_CARD_OWN || a->ahead) {
                continue;
            }
            ++own;
            for (int j = i + 1; j < f->cards; ++j) {
                const race_3d_card* b = &f->card[j];
                if (b->from == RACE_3D_CARD_OWN && !b->ahead && a->x0 < b->x1 && b->x0 < a->x1 && a->y0 < b->y1 && b->y0 < a->y1
                    && (a->z - b->z > 1.0f || b->z - a->z > 1.0f)) {
                    ++pairs;
                    car_pairs += a->owner == RACE_3D_OWNER_CAR && b->owner == RACE_3D_OWNER_CAR;
                }
            }
        }
        /* phase 3: road 2's lines below the first row */
        for (int i = 0; i < f->near_n; ++i) {
            near += f->near_r2[i] >= f->near_l2[i];
        }
    }
    /* phase 3: the game's message line (BG3's strips, rows 15-16 columns 9-21 of the one-player
       race's HUD: the "7TH" text) by layer */
    int hud_px = 0, obj_px = 0;
    for (int y = 120; y < 136; ++y) {
        for (int x = 72; x < 176; ++x) {
            obj_px += (g_r3f.layers[y * SCREEN_WIDTH + x] >> 24) != 0u;
            hud_px += (g_r3f.layers[(SCREEN_HEIGHT + y) * SCREEN_WIDTH + x] >> 24) != 0u;
        }
    }
    int views_3d = 0;
    for (int v = 0; v < g_r3f.views; ++v) {
        views_3d += g_r3f.view[v].in_3d ? 1 : 0;
    }
    printf("race 3d cards at frame %lu: %d cards, %d at their own depth, %d overlapping pairs at different depths, "
           "%d of them two cars; road 2 on %d lines below the first row; the message line: %d pixels in the HUD "
           "layer, %d in the objects layer; %d view(s) in 3D of %d, %d owners\n",
           g_frame_count, cards, own, pairs, car_pairs, near, hud_px, obj_px, views_3d, g_r3f.views, owners);
    if (g_r3f.views == 4) {  /* phase 4: each VS view's own cards and owners */
        for (int v = 0; v < 4; ++v) {
            const race_3d_view* f = &g_r3f.view[v];
            int own_v = 0;
            for (int i = 0; i < f->cards; ++i) {
                own_v += f->card[i].from == RACE_3D_CARD_OWN;
            }
            printf("race 3d cards at frame %lu: player %d's view %s: %d cards, %d at their own depth, %d owners\n",
                   g_frame_count, v + 1, f->in_3d ? "in 3D" : "in 2D", f->in_3d ? f->cards : 0, f->in_3d ? own_v : 0,
                   f->in_3d ? f->owners : 0);
        }
    }
    fflush(stdout);
}

void port_set_race_3d_shots(unsigned long first, unsigned long every, const char* dir) {
    g_r3_shot_first = first;
    g_r3_shot_every = every < 1u ? 1u : every;
    g_r3_shot_dir = dir;
}

/* 3D asked for now: the setting on and the 3D pipelines started on this renderer. */
static bool race_3d_asked(void) {
    return settings_current()->race_3d && gpu_race3d_ready(g_renderer);
}

/* The scale of the 3D picture: the window's whole scale (a test's hidden window: 2). */
static int race_3d_scale(void) {
    SDL_FRect dst;
    if (g_r3_check != 0 || !overlay_game_rect(&dst)) {
        return 2;
    }
    const int k = (int)(dst.h / (float)SCREEN_HEIGHT + 0.5f);
    return k < 1 ? 1 : (k > 8 ? 8 : k);
}

/* Note why this race picture is or is not drawn in 3D (why NULL: in 3D). */
static void race_3d_note(const char* why) {
    const char* now = why != NULL ? why : "";
    /* (compared as far as kept: a longer reason noted once, not again at every picture) */
    if (g_r3_noted && strncmp(now, g_r3_last, sizeof g_r3_last - 1u) == 0) {
        return;
    }
    g_r3_noted = true;
    SDL_strlcpy(g_r3_last, now, sizeof g_r3_last);
    char line[440];
    if (why == NULL) {
        snprintf(line, sizeof line, "the race drawn in 3D");
    } else if (strncmp(why, "the race drawn in 3D", 20) == 0) {  /* phase 3: one split view in 2D */
        snprintf(line, sizeof line, "%s", why);
    } else {
        snprintf(line, sizeof line, "the race shown in 2D: %s", why);
    }
    port_report_3d(g_frame_count, line);
    if (g_r3_check != 0) {
        printf("race 3d check: frame %lu, %s\n", g_frame_count, line);
    }
}

/* A shot of the 3D picture (developers, with --race-3d-check): the texture read back as
   DIR/race3d_NNNNN.bmp. */
static void race_3d_shot(SDL_Texture* t) {
    char path[1200];
    snprintf(path, sizeof path, "%s/race3d_%05lu.bmp", g_r3_shot_dir, g_frame_count);
    SDL_Texture* before = SDL_GetRenderTarget(g_renderer);
    SDL_Surface* s = SDL_SetRenderTarget(g_renderer, t) ? SDL_RenderReadPixels(g_renderer, NULL) : NULL;
    SDL_SetRenderTarget(g_renderer, before);
    if (s == NULL || !SDL_SaveBMP(s, path)) {
        printf("race 3d check: frame %lu, no shot (%s)\n", g_frame_count, SDL_GetError());
    } else {
        printf("race 3d check: frame %lu saved to %s\n", g_frame_count, path);
    }
    if (s != NULL) {
        SDL_DestroySurface(s);
    }
}

static bool race_3d_facts_guarded(bool* blank, const char** why);

/* The last picture as a 3D scene, or NULL (then it is shown as today). */
static SDL_Texture* race_3d_picture(void) {
    const uint64_t t0 = SDL_GetPerformanceCounter();
    const char* why = NULL;
    bool blank = false;
    SDL_Texture* t = NULL;
    gpu_race3d_set_camera(settings_current()->race_3d_camera);  /* the Video menu applies it at once */
    /* All three cartridges (the Japanese since 2026-12-09, DECISIONS "The Japanese race in 3D"):
       off the USA one, the facts run under the screen guard (race_3d_facts_guarded). */
    if (!race_3d_facts_guarded(&blank, &why)) {
        /* (why set) */
    } else if ((t = gpu_race3d_draw(g_renderer, &g_r3f, race_3d_scale())) == NULL) {
        why = gpu_race3d_failure();
    } else if (g_r3f.views == 2 && (!g_r3f.view[0].in_3d || !g_r3f.view[1].in_3d)) {
        /* phase 3: one view of the split race in 2D, the other in 3D */
        static char part[200] PORT_UNSAVED;
        const int v = g_r3f.view[0].in_3d ? 1 : 0;
        snprintf(part, sizeof part, "the race drawn in 3D, the split race's %s view in 2D: %s", v == 0 ? "top" : "bottom",
                 g_r3f.view[v].why);
        why = part;
    } else if (g_r3f.views == 4) {
        /* phase 4: a VS view in 2D, the others in 3D (the first such view named) */
        for (int v = 0; v < 4; ++v) {
            if (!g_r3f.view[v].in_3d) {
                static char part[200] PORT_UNSAVED;
                snprintf(part, sizeof part, "the race drawn in 3D, the VS race's player %d's view in 2D: %s", v + 1,
                         g_r3f.view[v].why);
                why = part;
                break;
            }
        }
    }
    if (blank) {
        return NULL;  /* a forced-blank picture: black, as today; nothing to report */
    }
    race_3d_note(why);
    if (g_r3_check != 0) {
        ++g_r3c.checked;
        if (t != NULL) {
            ++g_r3c.in_3d;
            int views_3d = 0;
            for (int v = 0; v < g_r3f.views; ++v) {
                const race_3d_view* f = &g_r3f.view[v];
                if (!f->in_3d) {
                    ++g_r3c.views_2d;
                    continue;
                }
                ++views_3d;
                for (int i = 0; i < f->cards; ++i) {
                    ++g_r3c.cards[f->card[i].from % 3u];
                }
            }
            g_r3c.split_3d += g_r3f.views == 2 && views_3d == 2;
            g_r3c.vs_3d += g_r3f.views == 4 && views_3d == 4;
            g_r3c.vs_views_2d += g_r3f.views == 4 ? (unsigned long)(4 - views_3d) : 0u;
            if (g_r3_cards_frame != 0u && g_frame_count == g_r3_cards_frame) {
                race_3d_cards_line();
            }
            g_r3c.ms += (double)(SDL_GetPerformanceCounter() - t0) * 1000.0 / (double)SDL_GetPerformanceFrequency();
            if (g_r3_shot_dir != NULL && g_frame_count >= g_r3_shot_first
                && (g_frame_count - g_r3_shot_first) % g_r3_shot_every == 0u) {
                race_3d_shot(t);
            }
        } else {
            ++g_r3c.in_2d;
        }
        if (g_r3c.checked == (unsigned long)g_r3_check) {
            race_3d_check_line("");
        }
    }
    return t;
}

static void draw_game_texture(void) {
    port_present_picture();
}

/* The last picture on the window (frame.c's own path, draw_game_texture): a preset when one is
   loaded and drew, else the picture filters; the menu's rectangle, or the whole window without
   the menu. Tests call it (a generated picture, a hidden window). */
void port_present_picture(void) {
    SDL_Texture* tex = g_present_tex != NULL ? g_present_tex : g_texture;
    SDL_FRect dst;
    if (overlay_game_rect(&dst)) {
        /* a player's window: the chosen picture filter, as a shader on the GPU renderer
           (gpu_present.c), else present_filter.c's (sharp is the plain draw) */
        const port_settings* s = settings_current();
        /* a RetroArch shader preset (slang_present.c), when one is loaded: it draws the finished
           picture instead of the filters (its own texture at the picture's rectangle) */
        SDL_Texture* slang = NULL;
        if (slang_present_loaded()) {
            if (tex == g_texture && g_present_argb != NULL) {
                slang = slang_present_draw(g_renderer, g_present_argb, g_present_argb_w, g_present_argb_h,
                                           g_present_argb_w * (int)sizeof(uint32_t), (int)dst.w, (int)dst.h,
                                           g_frame_count);
            } else if (tex != g_texture) {
                /* the picture the GPU drew (the 3D race, the larger internal resolution): read
                   back and through the preset, never the 2D picture in its place */
                slang = slang_present_draw_gpu(g_renderer, tex, (int)dst.w, (int)dst.h, g_frame_count);
            }
        }
        if (slang != NULL) {
            SDL_RenderTexture(g_renderer, slang, NULL, &dst);
        } else if (!gpu_present_draw(g_renderer, tex, &dst, s->picture_filter, s->crt_curvature)) {
            present_filter_draw(g_renderer, tex, &dst, s->picture_filter);
        }
    } else {
        SDL_RenderTexture(g_renderer, tex, NULL, NULL);
    }
}

void port_set_present_picture(SDL_Renderer* renderer, SDL_Texture* texture, const uint32_t* argb, int w, int h) {
    g_renderer = renderer;
    g_texture = texture;
    g_present_tex = texture;
    g_present_argb = argb;
    g_present_argb_w = w;
    g_present_argb_h = h;
}

/* "Pause game" in the in-game menu: no refresh runs (no game frame, no sound, no frame counted
   or recorded); the last picture and the menu are shown until the player resumes or closes the
   menu. Before the refresh's own events, so a replay of the session stays exact. */
static void hold_while_paused(void) {
    if (!overlay_paused()) {
        return;
    }
    while (overlay_paused()) {
        poll_events();
        if (savestate_pending()) {
            state_point();  /* a save or load chosen while paused: the game waits here as at the top */
        }
        SDL_SetRenderDrawColor(g_renderer, 0, 0, 0, 255);
        SDL_RenderClear(g_renderer);
        if (g_texture_shown) {
            draw_game_texture();
        }
        overlay_frame();
        overlay_capture_tick(g_frame_count);  /* developers' --menu-capture only: its scripts go on while paused */
        SDL_RenderPresent(g_renderer);
        SDL_Delay(16);
    }
    g_next_frame_ns = 0;  /* the pacing starts again from now */
}

/* --pads-trace: what the game's pad read (decomp pads_read) left at its frame's end: the held
   words of controller 1 and the four multitap pads ($000C, $0010, $0014, $0018, $001C; an absent
   pad reads 0001), and $03DC (the VS race's players, vs_players_set: their pads at bits 4-7, mode
   2). Printed at a refresh's start when one of them changed. */
static void pads_trace(unsigned long frame) {
    static uint16_t last[6] PORT_UNSAVED;
    static bool started PORT_UNSAVED = false;
    const uint16_t now[6] = {rd16(0x000C), rd16(0x0010), rd16(0x0014), rd16(0x0018), rd16(0x001C), rd16(0x03DC)};
    if (started && memcmp(now, last, sizeof now) == 0) {
        return;
    }
    started = true;
    memcpy(last, now, sizeof last);
    printf("pads: frame %lu held %04X %04X %04X %04X %04X vs %04X\n", frame, now[0], now[1], now[2], now[3], now[4],
           now[5]);
}

static void pump_events_and_input(void) {
    poll_events();
    /* Test-only scripted press (--press) and movie replay (--movie): OR'd into controller 1. */
    uint16_t test_mask = 0;
    if (g_test_press_frame != 0 && g_frame_count >= g_test_press_frame &&
        g_frame_count < g_test_press_frame + 6) {
        test_mask |= 0x8080u;
    }
    test_mask |= movie_buttons_for_frame(g_frame_count);
    port_input_set_test_mask(test_mask);
    for (int p = 1; p < 4; ++p) {
        port_input_set_test_mask_player(p, g_movie_held_p[p]);  /* the movie's "2:" ... "4:" lines */
    }
    /* a password typed in (QoL): this refresh's buttons, from where the game's cursor is */
    password_typer_frame(g_frame_count, SDL_GetRenderWindow(g_renderer));
    auto_drive_frame(g_frame_count);  /* developers: --auto-drive */
    test_effects_for_frame(g_frame_count);
    if (port_report_dir() != NULL) {  /* --debug-report: this frame's buttons, as the game reads them */
        uint16_t pad[4] = {input_pad1(), 0, 0, 0};
        bool present[4] = {true, false, false, false};
        for (int p = 1; p < 4; ++p) {
            pad[p] = port_input_pad_now(p, &present[p]);
        }
        port_report_inputs(g_frame_count, pad, present);
    }

    for (int wa = 0; wa < g_wram_at_n; ++wa) {
        if (g_wram_at_path[wa] == NULL || g_frame_count != g_wram_at_frame[wa]) {
            continue;
        }
        /* Test only (--wram-at): the original's memory handed over at this refresh. */
        FILE* hf = fopen(g_wram_at_path[wa], "rb");
        if (hf == NULL || fread(g_ram, 1, sizeof(g_ram), hf) != sizeof(g_ram)) {
            if (hf != NULL) {
                fclose(hf);
            }
            port_fatal("--wram-at: cannot read a 131072-byte game memory file");
        }
        fclose(hf);
        printf("game memory handed over at frame %lu\n", g_frame_count);
        g_wram_at_path[wa] = NULL;
    }
    for (int wp = 0; wp < g_wram_poke_n; ++wp) {
        if (g_frame_count != g_wram_poke_frame[wp]) {
            continue;
        }
        /* Test only (--wram-poke): one word of game memory set at this refresh. */
        const uint32_t a = g_wram_poke_addr[wp];
        g_ram[a] = (uint8_t)(g_wram_poke_value[wp] & 0xFFu);
        g_ram[a + 1u] = (uint8_t)(g_wram_poke_value[wp] >> 8);
        printf("game memory word $%05X set to $%04X at frame %lu\n", (unsigned)a,
               (unsigned)g_wram_poke_value[wp], g_frame_count);
    }
    if (g_bonus_trace) {
        bonus_helper_trace(g_frame_count);
    }
    if (g_race_info_trace) {
        race_info_trace(g_frame_count);
    }
    if (g_pads_trace) {
        pads_trace(g_frame_count);
    }
    password_vault_frame(g_frame_count);  /* read only (QoL): the passwords shown, */
    track_records_frame(g_frame_count);   /* the race clock at each lap */
    if (g_wram_out_path != NULL && g_frame_count == g_wram_out_frame) {
        FILE* wf = fopen(g_wram_out_path, "wb");
        if (wf == NULL || fwrite(g_ram, 1, sizeof(g_ram), wf) != sizeof(g_ram)) {
            if (wf != NULL) {
                fclose(wf);
            }
            port_fatal("--wram-out: failed to write game memory file");
        }
        fclose(wf);
        g_wram_out_path = NULL;
    }
}

bool port_split_active(void) {
    return g_split_active;
}

int port_current_task_half(void) {
    if (g_split_active && g_in_task2) {
        return 1;
    }
    return 0;
}

/* The picture as a 24-bit BMP (tests). */
static void write_picture_bmp(const char* path) {
    FILE* f = fopen(path, "wb");
    if (f == NULL) {
        port_fatal("failed to open screenshot path for writing");
    }
    const uint32_t width = SCREEN_WIDTH;
    const uint32_t height = SCREEN_HEIGHT;
    const uint32_t image_size = width * height * 3u;
    const uint32_t file_size = 54u + image_size;
    uint8_t hdr[54];
    memset(hdr, 0, sizeof(hdr));
    hdr[0] = 'B';
    hdr[1] = 'M';
    hdr[2] = (uint8_t)(file_size & 0xFFu);
    hdr[3] = (uint8_t)((file_size >> 8) & 0xFFu);
    hdr[4] = (uint8_t)((file_size >> 16) & 0xFFu);
    hdr[5] = (uint8_t)((file_size >> 24) & 0xFFu);
    hdr[10] = 54u;
    hdr[14] = 40u;
    hdr[18] = (uint8_t)(width & 0xFFu);
    hdr[19] = (uint8_t)((width >> 8) & 0xFFu);
    hdr[22] = (uint8_t)(height & 0xFFu);
    hdr[23] = (uint8_t)((height >> 8) & 0xFFu);
    hdr[26] = 1u;
    hdr[28] = 24u;
    hdr[34] = (uint8_t)(image_size & 0xFFu);
    hdr[35] = (uint8_t)((image_size >> 8) & 0xFFu);
    hdr[36] = (uint8_t)((image_size >> 16) & 0xFFu);
    hdr[37] = (uint8_t)((image_size >> 24) & 0xFFu);
    fwrite(hdr, 1, sizeof(hdr), f);
    uint8_t row[SCREEN_WIDTH * 3];
    for (int y = SCREEN_HEIGHT - 1; y >= 0; --y) {
        const uint32_t* src = &g_fb[y * SCREEN_WIDTH];
        for (int x = 0; x < SCREEN_WIDTH; ++x) {
            uint32_t px = src[x];
            row[x * 3 + 0] = (uint8_t)(px & 0xFFu);
            row[x * 3 + 1] = (uint8_t)((px >> 8) & 0xFFu);
            row[x * 3 + 2] = (uint8_t)((px >> 16) & 0xFFu);
        }
        fwrite(row, 1, sizeof(row), f);
    }
    fclose(f);
}

/* Test only (--compare): count the pixels that differ from a bench picture (PNG, 256x224),
   only where `mask` is non-zero (all pixels when it is NULL). */
static void compare_picture(const char* path, const uint8_t* mask, const char* drawn_name) {
    SDL_Surface* png = SDL_LoadPNG(path);
    if (png == NULL) {
        port_fatal("--compare: cannot read the reference picture");
    }
    SDL_Surface* rgb = SDL_ConvertSurface(png, SDL_PIXELFORMAT_ARGB8888);
    SDL_DestroySurface(png);
    if (rgb == NULL || rgb->w != SCREEN_WIDTH || rgb->h != SCREEN_HEIGHT) {
        port_fatal("--compare: the reference picture is not 256x224");
    }
    unsigned long compared = 0, differ = 0;
    int first_x = -1, first_y = -1;
    for (int y = 0; y < SCREEN_HEIGHT; ++y) {
        const uint32_t* row =
            (const uint32_t*)((const uint8_t*)rgb->pixels + (size_t)y * (size_t)rgb->pitch);
        for (int x = 0; x < SCREEN_WIDTH; ++x) {
            int i = y * SCREEN_WIDTH + x;
            if (mask != NULL && mask[i] == 0u) {
                continue;
            }
            ++compared;
            if ((row[x] & 0x00FFFFFFu) != (g_fb[i] & 0x00FFFFFFu)) {
                if (differ++ == 0) {
                    first_x = x;
                    first_y = y;
                }
            }
        }
    }
    SDL_DestroySurface(rgb);
    printf("frame %lu drawn %s compared %lu of %d pixels with the reference: %lu differ",
           g_frame_count, drawn_name, compared, SCREEN_WIDTH * SCREEN_HEIGHT, differ);
    if (differ > 0) {
        printf(" (first at %d,%d)", first_x, first_y);
    }
    printf("\n");
    fflush(stdout);
}

/* The Japanese and European releases (docs/releases-jp-eu.md): a native screen is drawn from
   facts measured on the USA cartridge. On those releases a fact that misses does not stop the
   game: port_fatal, while a screen is being picked or drawn, comes back here, the screen is noted
   once (its name and the fact) and not drawn (black), and the game goes on. On the USA ROM the
   guard is never armed: the same FATAL as always. */
static jmp_buf g_screen_guard PORT_UNSAVED;  /* set and used inside one refresh */
static bool g_screen_guard_on = false;
static const char* volatile g_guard_screen = "a screen";

static bool screen_guard_trip(const char* what) {
    if (!g_screen_guard_on) {
        return false;
    }
    g_screen_guard_on = false;
    static const char* noted[32];
    static int n_noted;
    const char* screen = g_guard_screen;
    bool seen = false;
    for (int i = 0; i < n_noted; ++i) {
        seen = seen || noted[i] == screen;
    }
    if (!seen) {
        if (n_noted < 32) {
            noted[n_noted++] = screen;
        }
        fprintf(stderr, "release %s: %s not drawn (frame %lu, a fact measured on the USA cartridge: %s)\n",
                rom_release_name(rom_release_current()), screen, g_frame_count, what);
        fflush(stderr);
    }
    longjmp(g_screen_guard, 1);
}

static bool pick_and_draw_screen(bool before_nmi, const char** out_name);

static bool pick_and_draw_guarded(bool before_nmi, const char** out_name) {
    if (g_release == TG3000_USA) {
        return pick_and_draw_screen(before_nmi, out_name);
    }
    g_guard_screen = "a screen";
    if (setjmp(g_screen_guard) != 0) {
        *out_name = "none";
        return false;
    }
    g_screen_guard_on = true;
    const bool any = pick_and_draw_screen(before_nmi, out_name);
    g_screen_guard_on = false;
    return any;
}

/* 3D phase 5: the 3D facts of the last race picture (race_screen_3d_facts), false and *why on
   anything they do not know. On the European cartridge they run under the same guard as the 2D
   drawing: the facts read the bands and tables the 2D pass of the same picture already read (it
   would have stopped first), so a stop here is not expected; if one comes, the picture is shown in
   2D, noted once, and the game goes on. On the USA ROM the guard is never armed. */
static bool race_3d_facts_guarded(bool* blank, const char** why) {
    if (g_release == TG3000_USA) {
        const bool ok = race_screen_3d_facts(&g_r3f, g_fb, blank);
        *why = ok ? NULL : race_screen_3d_declined();
        return ok;
    }
    g_guard_screen = "the 3D race";
    if (setjmp(g_screen_guard) != 0) {
        *blank = false;
        *why = "a fact measured on the USA cartridge missed on this release (noted on stderr)";
        return false;
    }
    g_screen_guard_on = true;
    const bool ok = race_screen_3d_facts(&g_r3f, g_fb, blank);
    g_screen_guard_on = false;
    *why = ok ? NULL : race_screen_3d_declined();
    return ok;
}

static bool pick_and_draw_screen(bool before_nmi, const char** out_name) {
    /* The pre-race screen alone is drawn before the NMI (race_start_screen_note_nmi); the
       others after it. */
    bool active_credits = !before_nmi && (credits_screen_active() || ending_screen_active());
    bool active_racestart = !active_credits && (before_nmi || race_start_screen_first_after_nmi());
    bool active_intro = !active_racestart && !active_credits && intro_screen_active();
    bool active_title = !active_racestart && !active_credits && !active_intro && title_screen_active();
    bool active_results = !active_racestart && !active_credits && !active_intro && !active_title
                          && results_screen_active();
    bool active_champ = !active_racestart && !active_credits && !active_intro && !active_title && !active_results
                        && champ_screen_active();
    bool active_shop = !active_racestart && !active_credits && !active_intro && !active_title && !active_results
                       && !active_champ && shop_screen_active();
    bool active_ticker = !active_racestart && !active_credits && !active_intro && !active_title && !active_results
                         && !active_champ && !active_shop && ticker_screen_active();
    bool active_race = !active_racestart && !active_credits && !active_intro && !active_title && !active_results
                       && !active_champ && !active_shop && !active_ticker && race_screen_active();
    int active_menu = (active_credits || active_intro || active_title || active_results || active_champ
                       || active_shop || active_ticker || active_racestart || active_race)
                          ? -1
                          : menu_screen_active();
    const char* drawn_name = "none";
    g_guard_screen = active_credits ? "the ending or credits" : active_intro ? "the intro"
                   : active_title ? "the title" : active_results ? "the results"
                   : active_champ ? "the championship screen" : active_shop ? "the shop"
                   : active_ticker ? "the ticker" : active_racestart ? "the pre-race screen"
                   : active_race ? "the race" : active_menu >= 0 ? menu_screen_name(active_menu)
                   : "a screen";
    if (active_credits && ending_screen_active()) {
        ending_screen_draw(g_fb);
        drawn_name = "ending";
    } else if (active_credits) {
        credits_screen_draw(g_fb);
        drawn_name = "credits";
    } else if (active_intro) {
        intro_screen_draw(g_fb);
        drawn_name = "intro";
    } else if (active_title) {
        title_screen_draw(g_fb);
        drawn_name = "title";
    } else if (active_results) {
        results_screen_draw(g_fb);
        drawn_name = "results";
    } else if (active_champ) {
        champ_screen_draw(g_fb);
        drawn_name = "champ";
    } else if (active_shop) {
        shop_screen_draw(g_fb);
        drawn_name = "shop";
    } else if (active_ticker) {
        ticker_screen_draw(g_fb);
        drawn_name = "ticker";
    } else if (active_racestart) {
        race_start_screen_draw(g_fb);
        drawn_name = "race_start";
    } else if (active_race) {
        race_screen_draw(g_fb);
        drawn_name = "race";
    } else if (active_menu >= 0) {
        menu_screen_draw(active_menu, g_fb);
        drawn_name = menu_screen_name(active_menu);
    }
    *out_name = drawn_name;
    return active_credits || active_intro || active_title || active_results || active_champ || active_shop
           || active_ticker || active_racestart || active_race || active_menu >= 0;
}

static void present_frame(bool before_nmi) {
    const char* drawn_name = "none";
    race_screen_3d_record(race_3d_asked());  /* 3D mode: what the next race picture's facts need */
    const bool any_screen = pick_and_draw_guarded(before_nmi, &drawn_name);
    g_screen_shown = drawn_name;
    if (any_screen) {
        uint64_t pt = present_timing_now();  /* developers' --present-timing only */
        SDL_UpdateTexture(g_texture, NULL, g_fb, SCREEN_WIDTH * (int)sizeof(uint32_t));
        present_timing_add(PRESENT_PART_UPLOAD, pt);
        g_present_tex = g_texture;
        g_present_argb = g_fb;
        g_present_argb_w = SCREEN_WIDTH;
        g_present_argb_h = SCREEN_HEIGHT;
        hd_screen* hd_sc = hd_screen_for(drawn_name);
        if (hd_sc != NULL && g_hd_check >= 2) {
            hd_check_screen(hd_sc);
        }
        if (hd_sc != NULL && g_gpu_road_check >= 2 && strcmp(hd_sc->name, "race") == 0) {
            gpu_road_check_picture();
        }
        /* 3D mode (experimental): the race (one player, the split race, the VS race) as a 3D
           scene; anything it does not draw is shown as below */
        SDL_Texture* race_3d = NULL;
        if (strcmp(drawn_name, "race") == 0 && settings_current()->race_3d) {
            if (race_3d_asked()) {
                race_3d = race_3d_picture();
            } else {
                race_3d_note(strncmp(gpu_present_in_use(), SDL_GPU_RENDERER, strlen(SDL_GPU_RENDERER)) == 0
                                 ? gpu_race3d_failure()
                                 : "not the GPU renderer (3D needs it)");
            }
        }
        /* (the internal resolution: on the USA cartridge only for now; its drawing has no guard) */
        const int hk = race_3d == NULL && hd_sc != NULL && g_release == TG3000_USA ? hd_scale_now() : 1;
        /* GPU phase 3: the race's larger road drawn by the GPU renderer's shader (gpu_road.c);
           anything it does not draw, the CPU draws as before */
        SDL_Texture* gpu_road = NULL;
        if (race_3d != NULL) {
            g_present_tex = race_3d;
        } else if (hk >= 2 && strcmp(hd_sc->name, "race") == 0) {
            pt = present_timing_now();  /* (--present-timing: the facts, their upload, the draw queued) */
            gpu_road = gpu_road_draw(g_renderer, g_texture, hk);
            present_timing_add(PRESENT_PART_UPLOAD, pt);
        }
        if (gpu_road != NULL) {
            g_present_tex = gpu_road;
        } else if (hk >= 2 && hd_buffer_for(hk, true) && hd_sc->draw(g_fb, g_hd, hk)) {
            pt = present_timing_now();
            SDL_UpdateTexture(g_hd_tex, NULL, g_hd, SCREEN_WIDTH * hk * (int)sizeof(uint32_t));
            present_timing_add(PRESENT_PART_UPLOAD, pt);
            g_present_tex = g_hd_tex;
            g_present_argb = g_hd;
            g_present_argb_w = SCREEN_WIDTH * hk;
            g_present_argb_h = SCREEN_HEIGHT * hk;
        }
        pt = present_timing_now();
        SDL_SetRenderDrawColor(g_renderer, 0, 0, 0, 255);
        SDL_RenderClear(g_renderer);
        draw_game_texture();
        present_timing_add(PRESENT_PART_DRAW, pt);
        g_texture_shown = true;
    } else {
        g_texture_shown = false;
        for (int i = 0; i < SCREEN_WIDTH * SCREEN_HEIGHT; ++i) {
            g_fb[i] = 0xFF000000u;
        }
        SDL_SetRenderDrawColor(g_renderer, 0, 0, 0, 255);
        SDL_RenderClear(g_renderer);
    }

    if (g_shot_path != NULL && g_frame_count == g_shot_frame) {
        /* The picture's fingerprint (FNV-1a 64 of its RGB bytes, top to bottom): a test can
           check a screen against a known value without any picture in the repository. */
        uint64_t h = 0xCBF29CE484222325ULL;
        for (int i = 0; i < SCREEN_WIDTH * SCREEN_HEIGHT; ++i) {
            for (int sh = 16; sh >= 0; sh -= 8) {
                h ^= (g_fb[i] >> sh) & 0xFFu;
                h *= 0x100000001B3ULL;
            }
        }
        printf("frame %lu picture hash %016llx brightness %u drawn %s\n", g_frame_count,
               (unsigned long long)h, (unsigned)(rd8(0x019Bu) & 0x0Fu),
               drawn_name);

        SDL_Surface* surf = SDL_RenderReadPixels(g_renderer, NULL);
        if (surf == NULL) {
            printf("window check: unavailable (%s)\n", SDL_GetError());
        } else {
            SDL_FRect dst_rect;
            if (!SDL_GetRenderLogicalPresentationRect(g_renderer, &dst_rect)) {
                printf("window check: unavailable (%s)\n", SDL_GetError());
                SDL_DestroySurface(surf);
            } else {
                SDL_Surface* argb = surf;
                if (surf->format != SDL_PIXELFORMAT_ARGB8888) {
                    argb = SDL_ConvertSurface(surf, SDL_PIXELFORMAT_ARGB8888);
                    SDL_DestroySurface(surf);
                }
                if (argb == NULL) {
                    printf("window check: unavailable (%s)\n", SDL_GetError());
                } else {
                    int rx = (int)(dst_rect.x + 0.5f);
                    int ry = (int)(dst_rect.y + 0.5f);
                    int rw = (int)(dst_rect.w + 0.5f);
                    int rh = (int)(dst_rect.h + 0.5f);
                    int mismatched = 0;
                    if (SDL_MUSTLOCK(argb)) {
                        SDL_LockSurface(argb);
                    }
                    const uint8_t* base = (const uint8_t*)argb->pixels;
                    for (int gy = 0; gy < SCREEN_HEIGHT; ++gy) {
                        int y0 = ry + (gy * rh) / SCREEN_HEIGHT;
                        int y1 = ry + ((gy + 1) * rh) / SCREEN_HEIGHT;
                        for (int gx = 0; gx < SCREEN_WIDTH; ++gx) {
                            int x0 = rx + (gx * rw) / SCREEN_WIDTH;
                            int x1 = rx + ((gx + 1) * rw) / SCREEN_WIDTH;
                            uint32_t expected_rgb = g_fb[gy * SCREEN_WIDTH + gx] & 0x00FFFFFFu;
                            bool match = (x1 > x0) && (y1 > y0);
                            for (int wy = y0; wy < y1 && match; ++wy) {
                                if (wy < 0 || wy >= argb->h) {
                                    match = false;
                                    break;
                                }
                                const uint32_t* row =
                                    (const uint32_t*)(base + (size_t)wy * (size_t)argb->pitch);
                                for (int wx = x0; wx < x1; ++wx) {
                                    if (wx < 0 || wx >= argb->w ||
                                        (row[wx] & 0x00FFFFFFu) != expected_rgb) {
                                        match = false;
                                        break;
                                    }
                                }
                            }
                            if (!match) {
                                ++mismatched;
                            }
                        }
                    }
                    if (SDL_MUSTLOCK(argb)) {
                        SDL_UnlockSurface(argb);
                    }
                    SDL_DestroySurface(argb);
                    printf("window check: scale %dx%d at (%d,%d), %d mismatched game pixels\n",
                           rw, rh, rx, ry, mismatched);
                }
            }
        }
        fflush(stdout);

        if (strcmp(g_shot_path, "-") != 0) {
            write_picture_bmp(g_shot_path);
        }
        g_shot_path = NULL;
    }
    /* Test only (--compare): the picture against a bench picture, where the screen drew. */
    if (g_compare_path != NULL && g_frame_count == g_compare_frame) {
        compare_picture(g_compare_path, strcmp(drawn_name, "race") == 0 ? race_screen_drawn_mask() : NULL, drawn_name);
        g_compare_path = NULL;
    }
    /* Test only (--shots): every picture of a range of frames, for comparing with the bench. */
    if (g_shots_dir != NULL && g_frame_count >= g_shots_first && g_frame_count <= g_shots_last
        && (g_frame_count - g_shots_first) % g_shots_every == 0u) {
        char path[1024];
        snprintf(path, sizeof(path), "%s/port_%05lu.bmp", g_shots_dir, g_frame_count);
        write_picture_bmp(path);
    }

    /* The in-game menu over the picture (after the tests' reads of it; never in tests). */
    uint64_t pt = present_timing_now();
    overlay_frame();
    present_timing_add(PRESENT_PART_MENU, pt);
    overlay_capture_tick(g_frame_count);  /* developers' --menu-capture only */
    pt = present_timing_now();
    SDL_RenderPresent(g_renderer);
    present_timing_add(PRESENT_PART_PRESENT, pt);
    present_timing_frame(g_frame_count);
    if (g_window_shot_path != NULL && g_frame_count == g_window_shot_frame) {
        /* --window-shot (developers): the window's own pixels, after the preset and the menu bar */
        SDL_Surface* surface = SDL_RenderReadPixels(g_renderer, NULL);
        if (surface == NULL || !SDL_SaveBMP(surface, g_window_shot_path)) {
            fprintf(stderr, "window shot: %s not saved: %s\n", g_window_shot_path, SDL_GetError());
        } else {
            printf("window shot: %s\n", g_window_shot_path);
            fflush(stdout);
        }
        if (surface != NULL) {
            SDL_DestroySurface(surface);
        }
        g_window_shot_path = NULL; /* once, then the game goes on */
    }
}

static void pace_frame(void) {
    if (!g_fast) {
        const uint64_t frame_ns = 16639267ULL;
        uint64_t now = SDL_GetTicksNS();
        if (g_next_frame_ns == 0) {
            g_next_frame_ns = now + frame_ns;
        }
        if (now < g_next_frame_ns) {
            SDL_DelayPrecise(g_next_frame_ns - now);
            g_next_frame_ns += frame_ns;
        } else if (now - g_next_frame_ns > frame_ns * 3ULL) {
            g_next_frame_ns = now + frame_ns;
        } else {
            g_next_frame_ns += frame_ns;
        }
    }
}

/* Race pacing (docs/DECISIONS.md, "Race pacing"): the screen refreshes each step of the
   one-player race loop takes. On the console a step takes as many refreshes as its CPU and DSP-4
   work lasts (2-4, measured); the game counts them ($00BA, kept in $1E9E by race_frame_rest) and
   moves everything by that count. The port has no CPU time, so its loop would take 1 refresh a
   step (the wait sees one NMI, which takes the frame) and never redraw the HUD (drawn only by
   NMIs that do not take a frame). A port setting, not a CPU model: 2 (default) or 3 refreshes a
   step, every refresh a whole NMI as the game has it (pads, sound message, the HUD), presented
   and paced to 60.0988 Hz. Test only: --race-refresh-replay plays the counts the original took,
   recorded on the decomp's bench (like --movie, a recording, not a model). */
static int g_race_refreshes PORT_UNSAVED = 2;
static uint8_t* g_rr_replay PORT_UNSAVED;  /* the recording: this run's (its place is saved) */
static size_t g_rr_len PORT_UNSAVED;
static size_t g_rr_at = 1;  /* the file's step 1 has no wait to go to (race_wait_refreshes) */

bool port_set_race_refreshes(int n) {
    if (n != 2 && n != 3) return false;
    g_race_refreshes = n;
    return true;
}

bool port_set_race_refresh_replay(const char* path) {
    FILE* f = fopen(path, "r");
    if (f == NULL) return false;
    char line[128];
    size_t cap = 0;
    while (fgets(line, sizeof line, f) != NULL) {
        if (line[0] == '#' || line[0] == '\n' || line[0] == '\r') continue;
        char* end = NULL;
        unsigned long n = strtoul(line, &end, 10);
        if (end == line || n < 1 || n > 15) {
            fclose(f);
            port_fatal("--race-refresh-replay: a line is not a refresh count (1-15)");
        }
        if (g_rr_len == cap) {
            cap = cap ? cap * 2 : 4096;
            uint8_t* next = realloc(g_rr_replay, cap);
            if (next == NULL) port_fatal("--race-refresh-replay: out of memory");
            g_rr_replay = next;
        }
        g_rr_replay[g_rr_len++] = (uint8_t)n;
    }
    fclose(f);
    if (g_rr_len < 2) port_fatal("--race-refresh-replay: fewer than two refresh counts in the file");
    return true;
}

/* How many refreshes this wait takes, read from the game's state before its NMI runs: N at the
   race loop's wait (race_frame_wait), 1 at any other. The port reaches one wait per step, the
   loop's, with the frame requested ($00B8 bit 0): the first NMI takes it, the others are the
   HUD's (on the console they come during the step's body; the port can only place them at its
   wait). The race's other waits are frame waits (wait_frames: the frame counter must reach an
   exact value, so they get one refresh each): the pause's ($0026 bit 4), race_end's (the loop
   over: race_frame_rest's own end test, $0146 = 0 and no brightness in $014A, still holds; no NMI
   runs between the rest and the next wait in the port) and race_track_start_tail's before step 1
   (the frame not requested). So step 1 takes 1 refresh in the port: the console's step 1 counts
   from that frame wait, which the port cannot stretch.
   Mode 1 (the two-view race, vector $85:8AF2, $0008 = $8B49) likewise: its loop's first wait
   (mode1_frame_wait, the top view requested) is the one the port reaches with the frame
   requested; its first NMI takes both views, the others are the HUD's (nmi_mode1_full draws the
   HUD only with its transfer budget untouched, so with 1 refresh a step it never would); the
   second wait (mode1_frame_wait2) finds the bottom view already taken. Its pause and end are the
   race's ($0026 bit 4; mode1_frame_rest_at's end test is race_frame_rest's). The replay file
   (--race-refresh-replay) feeds the first race either kind reaches; without it, the setting. */
static int race_wait_refreshes(void) {
    const bool one = rd16(0x0001) == 0x8377 && rd16(0x0008) == 0x83CE;
    const bool two_view = rd16(0x0001) == 0x8AF2 && rd16(0x0008) == 0x8B49;
    if (!nmi_enabled || rd8(0x0000) != 0x5C || rd8(0x0003) != 0x85 || (!one && !two_view)
        || (rd16(0x00B8) & 0x0001) == 0 || (rd16(0x0026) & 0x0010) != 0
        || (rd16(0x0146) == 0 && (rd16(0x014A) & 0x0F00) == 0)) {
        return 1;
    }
    if (g_rr_replay != NULL && g_rr_at < g_rr_len) {
        if (g_rr_at == 1) {
            printf("race refresh replay: step 2 at frame %lu (%s)\n", g_frame_count,
                   two_view ? "mode 1" : "one player");
            fflush(stdout);
        }
        int n = g_rr_replay[g_rr_at++];
        if (g_rr_at == g_rr_len) {
            printf("race refresh replay: steps 2-%zu played\n", g_rr_len);
            fflush(stdout);
        }
        return n;
    }
    return g_race_60 ? 1 : g_race_refreshes;
}

static void refresh(void);

/* Mode 1 flagged a view ($00B8 bit 2 at mode1_frame_head's end, bit 1 at mode1_frame_view1's;
   decomp request AM). On the console the next NMI comes during the work that follows, so each
   NMI takes one view; the port, which runs NMIs only at waits, used to reach mode1_frame_wait with
   both pending, and mode1_view_scrolls then wrote only the last view's horizon slots (the top
   view flickered). Here: the race pacing's N refreshes (the first NMI takes this view, the others
   are the HUD's), so a step takes 2N, and the loop's waits find their view already taken. */
static bool g_split_smooth PORT_UNSAVED = false;
static unsigned g_split_flags = 0;

void port_set_split_smooth(bool on) {
    g_split_smooth = on;
}

void port_set_pads_trace(bool on) {
    g_pads_trace = on;
}

void port_set_race_info_trace(bool on) {
    g_race_info_trace = on;
}

void port_set_bonus_trace(bool on) {
    g_bonus_trace = on;
}

void platform_view_flagged(uint16_t bit) {
    (void)bit;
    if (!nmi_enabled || rd8(0x0000) != 0x5C || rd8(0x0003) != 0x85 || rd16(0x0001) != 0x8AF2
        || rd16(0x0008) != 0x8B49 || (rd16(0x0026) & 0x0010) != 0) {
        return;
    }
    /* The original's pacing: N refreshes a view (the first takes it, the others draw the HUD).
       --split-smooth (a QoL, off by default): one refresh a view, and one more after every fourth
       view (every other step's second) for the HUD (nmi_mode1_full draws it only when no view is
       pending). The game moves everything by the refreshes counted ($1E9E), so the cars' speed
       stays the same; only the pictures come more often. */
    int n = g_race_refreshes;
    /* --race-60 (experimental): a split race cannot take less than one refresh a view, so it is
       paced as --split-smooth (docs/DECISIONS.md). */
    if (g_split_smooth || g_race_60) {
        n = (++g_split_flags % 4u) == 0u ? 2 : 1;
    }
    for (int i = 0; i < n; ++i) {
        game_refresh();
    }
}

/* The raster IRQ's line as the game last set it (the port runs the IRQ code at no line: only
   whether the game left one set matters, for mode 1's chain below). */
static uint16_t g_irq_v = 0;
void platform_set_irq_v(uint16_t line) { g_irq_v = line; }
void platform_set_irq_v_low(uint8_t line) { g_irq_v = (uint16_t)((g_irq_v & 0xFF00u) | line); }
void platform_set_irq_v_high(uint8_t line) { g_irq_v = (uint16_t)((g_irq_v & 0x00FFu) | ((uint16_t)line << 8)); }

/* Mode 1's raster IRQs, run once after each full NMI as the game chains them through its
   trampoline $0005: the top view's band IRQs ($85:93A7, irq_mode1_band), the split ($85:9405,
   irq_mode1_split: the bottom view's sprite table, colours, windows and colour maths; it also
   puts $02FD back to $215E), then the bottom view's band IRQs ($85:956B, irq_mode1_band2) until
   the game leaves no line set (or names a handler already past this frame). The port runs them at no raster line (it draws each view from
   what they send: notes/race/MODE1.md); any other handler ends the chain. */
static void run_mode1_irqs(void) {
    bool split = false;
    for (int n = 0; n < 128; ++n) {
        const uint16_t h = rd16(0x0005u);
        if (h == 0x93A7u && !split) {
            irq_mode1_band();
        } else if (h == 0x9405u && !split) {
            /* once a frame: the next one after it (its own $0036 on the load's first frames)
               would come at the next frame's line */
            assets_race_set_view(1); /* its sends are the bottom view's */
            irq_mode1_split();
            split = true;
        } else if (h == 0x956Bu && split) {
            if (g_irq_v == 0u) {
                return;
            }
            irq_mode1_band2();
        } else {
            return;
        }
    }
    port_fatal("mode 1's raster IRQs: more than 128 in one frame");
}

/* The VS race's raster IRQs, as mode 1's (decomp race_frame.c): the top pair's bands
   (irq_vs_band, $83:8A26), the split once ($83:8A84, irq_vs_split: its sends are the bottom
   pair's), the bottom pair's bands ($83:8BE3). The port draws from the game's tables, not from
   these calls' register writes; they run for what they send (the bottom pair's sprite table). */
static void run_vs_irqs(void) {
    bool split = false;
    for (int n = 0; n < 128; ++n) {
        const uint16_t h = rd16(0x0005u);
        if (h == 0x8A26u && !split) {
            irq_vs_band();
        } else if (h == 0x8A84u && !split) {
            assets_race_set_view(1);
            irq_vs_split();
            split = true;
        } else if (h == 0x8BE3u && split) {
            if (g_irq_v == 0u) {
                return;
            }
            irq_vs_band2();
        } else {
            return;
        }
    }
    port_fatal("the VS race's raster IRQs: more than 128 in one frame");
}

/* Test only (--race-trace): the race's state at the end of every loop step (the rest, before its
   way-out test), to measure the pacing settings against each other. "game" is the game time the
   cars have moved by so far: 1 (race_track_start_tail's $1E9E for step 1) plus every count a rest
   kept before this one (a step's head and body move by the count the last rest kept); "nmis" adds
   this rest's count (the race clock runs in the NMI). Then the clock ($5A-$5C, BCD), the two
   players' records ($0200, $02B3: speed +$12/+$14, track position +$25/+$27, sideways +$04/+$06,
   side speed +$21) and
   the 20 cars' progress ($FAB5/$FAB7/$FAD3 + n*$35). One line a step; the reader picks the game
   times both runs reach. */
static bool g_race_trace PORT_UNSAVED = false;
static uint32_t g_trace_gen = 0xFFFFFFFFu;
static unsigned long g_trace_game = 1;

void port_set_race_trace(bool on) {
    g_race_trace = on;
}

static void race_trace_step(void) {
    if (!g_race_trace) {
        return;
    }
    const uint32_t gen = assets_race()->generation;
    if (gen != g_trace_gen) {
        g_trace_gen = gen;
        g_trace_game = 1;
    }
    const uint16_t kept = rd16(0x1E9Eu);
    const uint16_t v = rd16(0x0001u);
    printf("race-trace %s game %lu nmis %lu frame %lu count %u clock %02X:%02X.%02X",
           v == 0x8377u ? "one" : v == 0x8AF2u ? "mode1" : v == 0x9721u ? "vs" : "other",
           g_trace_game, g_trace_game - 1u + kept, g_frame_count, (unsigned)kept, rd8(0x005Cu),
           rd8(0x005Bu), rd8(0x005Au));
    static const uint16_t players[2] = {0x0200u, 0x02B3u};
    for (int p = 0; p < 2; ++p) {
        const uint16_t d = players[p];
        printf(" p%d %u %u %d %d", p + 1,
               (unsigned)(rd16(d + 0x12u) | ((uint32_t)rd16(d + 0x14u) << 16)),
               (unsigned)(rd16(d + 0x25u) | ((uint32_t)rd16(d + 0x27u) << 16)),
               (int)(int32_t)(rd16(d + 0x04u) | ((uint32_t)rd16(d + 0x06u) << 16)),
               (int)(int16_t)rd16(d + 0x21u));
    }
    printf(" cars");
    for (uint32_t n = 0; n < 20u; ++n) {
        const uint32_t x = n * 0x35u;
        const uint64_t prog = (uint64_t)rd16(0xFAB5u + x) | ((uint64_t)rd16(0xFAB7u + x) << 16)
                              | ((uint64_t)rd16(0xFAD3u + x) << 32);
        printf(" %llu", (unsigned long long)prog);
    }
    printf("\n");
    g_trace_game += kept;
}

/* Port request AI (decomp 121b542): the race loops' way-out test ($0146 == 0, $014A's bits 8-11
   clear). On the console the step's non-taking NMIs run after the frame tail's write of $0146;
   this port runs a step's NMIs at its wait, before that write. The fade steps per loop step are
   the same either way; the one effect lost is a finished fade's $0146 cleared again after the
   tail rewrote it (a demo left with a held button). So: no NMI here (one would take the frame
   and shift every hand-over), and nmi_race_tail's step only in the state where it cannot change
   the brightness: $014A already at $0148 clears $0146 (docs/DECISIONS.md, "Race pacing"). A
   held-button demo ends at most one loop step later than on the console. */
void platform_frame_overrun(void) {
    race_trace_step();
    if (rd16(0x0146u) != 0u && rd16(0x014Au) == rd16(0x0148u)) {
        wr16(0x0146u, 0u);
    }
    /* After the race's pause (a tester's report, 2026-12-03): race_frame_rest requested a frame
       ($00B8 bit 0) before its Start test, and the pause's own NMIs took it; the step's count
       ($00BA) is cleared after the pause. The next race_frame_wait then finds no frame pending
       and the port runs no NMI before the next rest reads the count: 0, and the step moves
       everything by 0 frames, which the speed's loops take as 65536 (the speed jumps to its top
       with the accelerator held, to 0 without). On the console the step's own work spans its
       NMIs (the bench: $1E9E = 3 after a pause, the speed going on). Here: the race pacing's
       refreshes, as a step's, where no frame is pending and none has run since the rest (only
       after a pause: any other step's rest leaves its request pending here). */
    const bool one = rd16(0x0001u) == 0x8377u && rd16(0x0008u) == 0x83CEu;
    if (nmi_enabled && rd8(0x0000u) == 0x5Cu && rd8(0x0003u) == 0x85u && one
        && (rd16(0x00B8u) & 0x0001u) == 0u && rd16(0x00BAu) == 0u && (rd16(0x0026u) & 0x0010u) == 0u
        && rd16(0x0146u) == 0u) {
        const int n = g_race_60 ? 1 : g_race_refreshes;
        for (int i = 0; i < n; ++i) {
            game_refresh();
        }
    }
}

void platform_wait_vblank(void) {
    if (g_split_active && g_in_task2) {
        task2_yield();
        return;
    }
    int n = g_split_active ? 1 : race_wait_refreshes();
    for (int i = 0; i < n; ++i) {
        game_refresh();
    }
}

/* The screen the last picture showed, as a save state's label. */
static const char* screen_label(void) {
    static const struct {
        const char* drawn;
        const char* label;
    } k_names[] = {{"race", "Race"},       {"race_start", "Pre-race"}, {"shop", "Shop"},
                   {"champ", "Championship"}, {"ticker", "Ticker"},   {"results", "Results"},
                   {"title", "Title"},     {"intro", "Intro"},        {"credits", "Credits"},
                   {"ending", "Ending"},   {"vs", "VS race"},         {"none", "Black screen"}};
    for (size_t i = 0; i < sizeof k_names / sizeof k_names[0]; ++i) {
        if (strcmp(g_screen_shown, k_names[i].drawn) == 0) {
            return k_names[i].label;
        }
    }
    return "Menu";
}

/* Save states (savestate.h; docs/DECISIONS.md, "Save states (in-session)", "phase 1.5" and
   "phase 2"): the save point, the top of a refresh (or the menu's pause held there), on the
   thread's own stack, the game's code waiting on its own stack for this refresh. F5/F9
   (poll_events), the menu or --state-test ask; the request is taken here. The two-task screens
   save too: task 2's stack and context are frame.c's globals. A load writes the state back while
   the game waits; this refresh then goes on from the loaded state. A load on a two-task screen
   leaves its task 2 (the loaded state brings back its own, or none). */
static void state_loaded(SDL_Window* window, const char* text, const char* why) {
    track_records_note_load();  /* no record across a load (track_records.h) */
    /* a password being typed in is the port's input, not the game's: a load stops it */
    password_typer_cancel(g_frame_count, window, why);
    savestate_notify(window, g_frame_count, text);
}

static void state_point(void) {
    /* Reset (docs/DECISIONS.md, "Reset"): the first refresh's snapshot, taken quietly here. */
    savestate_boot(g_frame_count);
    int slot = 0;
    const int req = savestate_take_request(g_frame_count, &slot);
    if (req == SAVESTATE_NONE) {
        return;
    }
    SDL_Window* window = SDL_GetRenderWindow(g_renderer);
    char text[192];
    if (req == SAVESTATE_RESET) {
        if (!savestate_can_reset()) {
            savestate_notify(window, g_frame_count, tr("Cannot reset: save states are off in this build"));
            return;
        }
        if (g_split_active) {
            task_cleanup_split();
        }
        savestate_reset();
        state_loaded(window, tr("Game reset"), "the game reset");
        return;
    }
    if (req == SAVESTATE_SAVE) {
        const int r = savestate_save(slot, screen_label(), g_frame_count);
        if (r == 0) {
            snprintf(text, sizeof text, tr("Saved to slot %d"), slot + 1);
        } else if (r == 1) {
            snprintf(text, sizeof text, tr("Saved to slot %d, for this session only (%s)"), slot + 1,
                     savestate_last_note());
        } else {
            snprintf(text, sizeof text, tr("Cannot save on this screen (%s)"),
                     tr(r == -1 ? "save states are off in this build" : "out of memory"));
        }
        savestate_notify(window, g_frame_count, text);
    } else if (req == SAVESTATE_LOAD) {
        if (!savestate_have(slot)) {
            snprintf(text, sizeof text, tr("Nothing in slot %d"), slot + 1);
            savestate_notify(window, g_frame_count, text);
            return;
        }
        /* a state kept on disk is read and checked first: refused, nothing changes */
        if (!savestate_load_ready(slot)) {
            savestate_notify(window, g_frame_count, savestate_last_note());
            return;
        }
        if (g_split_active) {
            savestate_notify(window, g_frame_count, "loading on a two-task screen: its second task ended");
            task_cleanup_split();
        }
        savestate_load(slot);
        snprintf(text, sizeof text, tr("Loaded slot %d"), slot + 1);
        state_loaded(window, text, "a state loaded");
    }
}

/* F6 / F7: the previous or next slot (a notice says what it holds). */
static void state_slot_step(int d) {
    savestate_set_current_slot(savestate_current_slot() + d);
    char what[64];
    char text[96];
    savestate_describe(savestate_current_slot(), what, sizeof what);
    snprintf(text, sizeof text, tr("Slot %d: %s"), savestate_current_slot() + 1, what);
    savestate_notify(SDL_GetRenderWindow(g_renderer), g_frame_count, text);
}

/* One screen refresh: input, the NMI, the picture, a frame of sound, the 60.0988 Hz pacing. */
static void refresh(void) {
    state_point();
    /* The in-game menu's pause, if chosen: held here, before this refresh starts. */
    hold_while_paused();
    /* a) Pump SDL events first, so the game's frame code (which reads the pads) sees this
       frame's input, not the last one's. */
    pump_events_and_input();

    if (g_split_active) {
        /* Two-task split active: IRQ -> task 2 turn -> draw+present -> NMI -> pacing. */
        champ_screen_note_irq();  /* the bottom half as irq_menu_frame sends it */
        irq_menu_frame();
        irq_menu_frame_tail();
        if (g_task2_running) {
            task2_turn();
        }
        present_frame(false);
        ticker_screen_note_nmi();
        nmi_prologue();   /* every NMI starts with it, then the $0008 target (here $B97B) */
        champ_screen_note_nmi();  /* the top half as nmi_menu_frame sends it */
        nmi_menu_frame();
        nmi_menu_frame_tail();
        nmi_tail();
    } else {
        /* b) The pre-race screen: drawn now, before the NMI (its frame code's output belongs to
              the picture the last NMI started; see race_start_screen_note_nmi) */
        bool early = race_start_screen_active();
        if (early) {
            present_frame(true);
        }
        /* c) Run the game's frame code */
        if (nmi_enabled) {
            run_nmi_dispatch();
        }
        /* d) Draw */
        if (!early) {
            present_frame(false);
        }
    }

    /* d) One frame of sound from the mixer, then pace to 60.0988 fps */
    mixer_output_frame();
    pace_frame();
    savestate_frame_end(SDL_GetRenderWindow(g_renderer), g_frame_count, g_fb, (size_t)SCREEN_WIDTH * SCREEN_HEIGHT,
                        g_ram, sizeof g_ram, g_sound_last_msg, mixer_frame_hash());

    /* e) Frame counter and limit check */
    g_frame_count++;
    if (g_frame_limit > 0 && g_frame_count >= g_frame_limit) {
        task_cleanup_split();
        longjmp(g_quit_jmp, 1);
    }
}

void port_set_test_options(unsigned long press_frame, bool expect_return) {
    g_test_press_frame = press_frame;
    g_test_expect_return = expect_return;
}

void port_set_start_wram(const char* path) {
    g_start_wram_path = path;
}

void port_set_shot(unsigned long frame, const char* path) {
    g_shot_frame = frame;
    g_shot_path = path;
}

/* --window-shot FRAME FILE (developers): the window's own pixels at FRAME, saved as a BMP */
void port_set_window_shot(unsigned long frame, const char* path) {
    g_window_shot_frame = frame;
    g_window_shot_path = path;
}

void port_set_shots(unsigned long first, unsigned long last, unsigned long every, const char* dir) {
    g_shots_first = first;
    g_shots_last = last;
    g_shots_every = every ? every : 1u;
    g_shots_dir = dir;
}

void port_set_wram_out(unsigned long frame, const char* path) {
    g_wram_out_frame = frame;
    g_wram_out_path = path;
}

void port_set_wram_at(unsigned long frame, const char* path) {
    if (g_wram_at_n >= WRAM_AT_MAX) {
        port_fatal("--wram-at: more than 2048 hand-overs");
    }
    g_wram_at_frame[g_wram_at_n] = frame;
    g_wram_at_path[g_wram_at_n] = path;
    ++g_wram_at_n;
}

void port_set_wram_poke(unsigned long frame, uint32_t addr, uint16_t value) {
    if (g_wram_poke_n >= WRAM_POKE_MAX || addr + 1u >= sizeof(g_ram)) {
        port_fatal("--wram-poke: more than 64 words, or an address past game memory");
    }
    g_wram_poke_frame[g_wram_poke_n] = frame;
    g_wram_poke_addr[g_wram_poke_n] = addr;
    g_wram_poke_value[g_wram_poke_n] = value;
    ++g_wram_poke_n;
}

void port_set_compare(unsigned long frame, const char* path) {
    g_compare_frame = frame;
    g_compare_path = path;
}

void port_set_fast(bool fast) {
    g_fast = fast;
}

void port_set_movie(const char* path, long offset) {
    static const char button_chars[] = "BYsSUDLRAXlr";
    free(g_movie_events);
    g_movie_events = NULL;
    g_movie_len = 0;
    g_movie_idx = 0;
    g_movie_held = 0;
    memset(g_movie_held_p, 0, sizeof g_movie_held_p);
    g_movie_offset = offset;
    g_movie_switches = 0;

    FILE* f = fopen(path, "r");
    if (f == NULL) {
        port_fatal("--movie: failed to open movie file");
    }
    char line[256];
    size_t cap = 0;
    bool pad2_absent = false;  /* a tester's session recorded with no controller 2 (report.c) */
    /* players 3 and 4 (a multitap in port 2): only when the movie says so */
    bool pad3_present = false;
    bool pad4_present = false;
    while (fgets(line, sizeof(line), f) != NULL) {
        if (strncmp(line, "# pad2: absent", 14) == 0) {
            pad2_absent = true;
        }
        if (strncmp(line, "# pad3: present", 15) == 0) {
            pad3_present = true;
        }
        if (strncmp(line, "# pad4: present", 15) == 0) {
            pad4_present = true;
        }
        if (line[0] == '#' || line[0] == '\n' || line[0] == '\r') {
            continue;
        }
        long step = 0;
        char buttons[64] = ".";
        if (sscanf(line, "%ld %63s", &step, buttons) < 1) {
            continue;
        }
        /* "2:<buttons>": controller 2 (the decomp bench's movie format since 2053ba1); "3:" and
           "4:" players 3 and 4, the port's own. */
        uint8_t pad = 0;
        const char* from = buttons;
        if (buttons[0] >= '2' && buttons[0] <= '4' && buttons[1] == ':') {
            pad = (uint8_t)(buttons[0] - '1');
            from = buttons + 2;
        }
        uint16_t mask = 0;
        for (const char* c = from; *c != '\0'; ++c) {
            const char* p = strchr(button_chars, *c);
            if (p != NULL) {
                mask |= (uint16_t)(0x8000u >> (p - button_chars));
            }
        }
        if (g_movie_len == cap) {
            cap = cap != 0 ? cap * 2 : 64;
            MovieEvent* next = (MovieEvent*)realloc(g_movie_events, cap * sizeof(*next));
            if (next == NULL) {
                fclose(f);
                port_fatal("--movie: out of memory");
            }
            g_movie_events = next;
        }
        g_movie_events[g_movie_len].step = step;
        g_movie_events[g_movie_len].mask = mask;
        g_movie_events[g_movie_len].pad = pad;
        ++g_movie_len;
    }
    fclose(f);
    port_input_set_pad_present(1, !pad2_absent);
    port_input_set_pad_present(2, pad3_present);
    port_input_set_pad_present(3, pad4_present);
}

void port_set_movie_offset_from(unsigned long frame, long offset) {
    if (g_movie_switches >= MAX_MOVIE_OFFSET_SWITCHES) port_fatal("--movie-offset-from: too many");
    g_movie_switch_frame[g_movie_switches] = frame;
    g_movie_switch_value[g_movie_switches] = offset;
    ++g_movie_switches;
}

/* The game's side, on its own stack: the screens asked for, one after the other. */
static void run_screen(const char* name);

static void game_entry(void) {
    for (int i = 0; i < g_screen_count; ++i) {
        const char* name = g_screen_names[i];
        run_screen(name);
        printf("screen %s returned at frame %lu (game frame counter %u)\n", name, g_frame_count,
               (unsigned)rd16(FRAME_COUNTER));
        fflush(stdout);
    }
    g_screen_returned = true;
    for (;;) {
        platform_wait_vblank();
    }
}

static void run_screen(const char* name) {
    if (strcmp(name, "game") == 0) {
        game_main();  /* the whole game, the original's order (decomp f3f7d5a); never returns */
    } else if (strcmp(name, "boot") == 0) {
        game_boot();  /* the game's own start-up (decomp b284d72) */
    } else if (strcmp(name, "title_card") == 0) {
        title_card_show();
    } else if (strcmp(name, "intro") == 0) {
        intro_screen();
        results_init();
    } else if (strcmp(name, "title") == 0) {
        title_screen_run(rd16(0x047B));  /* as game_main's call (boot.c) */
    } else if (strcmp(name, "password_show") == 0) {
        password_show();
    } else if (strcmp(name, "lost") == 0) {
        options_entry(3);  /* the championship lost: FAILED TO QUALIFY ($8A:C379) */
    } else if (strcmp(name, "vs") == 0) {
        vs_screen();
    } else if (strcmp(name, "options") == 0) {
        options_screens(0);
    } else if (strcmp(name, "results") == 0) {
        results_screen_run();
    } else if (strcmp(name, "ticker") == 0) {
        ticker_screen();
    } else if (strcmp(name, "race") == 0) {
        /* The one-player race from its wrapper (with --wram notes/race/wram_before_race.bin,
           the original's memory at $82:8342, dumped on the decomp's bench by
           tools/make_reference_memory.sh) */
        race_wrapper();
    } else if (strcmp(name, "ending") == 0) {
        /* Test only: the game's ending from its entry (ending_run, $8A:D017; with --wram, the
           original's memory there, dumped on the decomp's bench at that PC from ending.txt):
           its scenes and its credits without the last race before them */
        ending_run(0);
    } else if (strcmp(name, "race_wait") == 0) {
        /* Test only: the race loop's wait alone (race_frame_wait), from the original's memory
           at that wait with the frame requested (with --wram notes/race/wram_race_wait.bin,
           dumped on the decomp's bench by tools/make_reference_memory.sh): the refreshes
           one race step takes in the port, and what its NMIs left (the count $00BA the
           step will keep, the request bits of $00B8: bit 2 cleared by the HUD's NMI). */
        unsigned long from = g_frame_count;
        uint16_t b8 = rd16(0x00B8);
        race_frame_wait();
        printf("race wait: %lu refreshes, $00BA %u, $00B8 %04X -> %04X\n", g_frame_count - from,
               (unsigned)rd16(0x00BA), (unsigned)b8, (unsigned)rd16(0x00B8));
        fflush(stdout);
    } else if (strcmp(name, "sound_menu") == 0) {
        /* The menus' set as the game loads it after a race: the driver's start-up first
           (the native player reads its balance table), then the set and its song request,
           with the master volume faded up as the game does after loading it. */
        sound_boot(DP);
        sound_load_menu(DP, 1);
        wr16(0x03E0, 0x0001);
        port_sound_print_set_summary();
    } else if (strncmp(name, "sound_set", 9) == 0 && name[9] >= '0' && name[9] <= '7' && name[10] == '\0') {
        /* Test scaffold: set N (the race sets 3-6 cannot be reached in the port yet) loaded by
           the game's own loader after the driver's start-up, its song asked for, the music,
           effect and master volumes full (as the race and VS loaders leave them, and as the
           race sends them). With --sound-replay, the original's recorded messages follow. */
        sound_boot(DP);
        sound_load_set(DP, (uint16_t)(name[9] - '0'));
        wr8(0x045D, 0x7F);
        wr8(0x045E, 0x7F);
        wr8(0x045C, 0x7F);
        wr8(0x045F, 0x01);
        port_sound_print_set_summary();
    } else {
        char msg[128];
        snprintf(msg, sizeof(msg), "unknown screen: %s", name);
        port_fatal(msg);
    }
}

int port_run(SDL_Renderer* r, const char* screen, unsigned long frame_limit) {
    g_renderer = r;
    g_frame_limit = frame_limit;
    g_frame_count = 0;
    g_next_frame_ns = 0;
    g_screen_returned = false;
    g_movie_idx = 0;
    g_movie_held = 0;
    memset(g_movie_held_p, 0, sizeof g_movie_held_p);
    /* save states: the game's stack (coroutine.h), its context, the game memory's place */
    savestate_init(coro_game_stack(), CORO_GAME_STACK_SIZE, &g_game_ctx, g_ram);

    if (g_texture == NULL) {
        g_texture = SDL_CreateTexture(g_renderer, SDL_PIXELFORMAT_ARGB8888,
                                      SDL_TEXTUREACCESS_STREAMING, SCREEN_WIDTH, SCREEN_HEIGHT);
        if (g_texture == NULL) {
            port_fatal("SDL_CreateTexture failed");
        }
        SDL_SetTextureScaleMode(g_texture, SDL_SCALEMODE_NEAREST);
    }

    if (setjmp(g_quit_jmp) != 0) {
        free(g_movie_events);
        g_movie_events = NULL;
        g_movie_len = 0;
        for (int p = 1; p < 4; ++p) {
            port_input_set_pad_present(p, false);
        }
        if (g_texture != NULL) {
            SDL_DestroyTexture(g_texture);
            g_texture = NULL;
        }
        if (g_hd_tex != NULL) {
            SDL_DestroyTexture(g_hd_tex);
            g_hd_tex = NULL;
        }
        g_present_tex = NULL;
        free(g_hd);
        g_hd = NULL;
        g_hd_k = 0;
        if (g_test_expect_return && !g_screen_returned) {
            fprintf(stderr, "FAIL: screen %s did not return within %lu frames\n", screen,
                    g_frame_count);
            return 2;
        }
        return 0;
    }

    assets_init();
    memset(g_ram, 0, sizeof(g_ram));
    if (g_start_wram_path != NULL) {
        /* Test only: start from game memory saved elsewhere (e.g. the decomp's bench just before
           a screen), so the port shows the same game state as the original. */
        FILE* f = fopen(g_start_wram_path, "rb");
        if (f == NULL || fread(g_ram, 1, sizeof(g_ram), f) != sizeof(g_ram)) {
            port_fatal("--wram: cannot read a 131072-byte game memory file");
        }
        fclose(f);
    } else {
        interrupt_vectors_init();
    }
    nmi_enabled = true;

    /* `screen` may list several screens, comma-separated, run one after the other in the same
       game memory (tests: what the port draws when one screen follows another). */
    snprintf(g_screen_list, sizeof g_screen_list, "%s", screen);
    g_screen_count = 0;
    for (char* name = strtok(g_screen_list, ","); name != NULL && g_screen_count < SCREEN_LIST_MAX;
         name = strtok(NULL, ",")) {
        g_screen_names[g_screen_count++] = name;
    }
    memset(coro_game_stack(), 0, CORO_GAME_STACK_SIZE);
    for (unsigned i = 0; i < GAME_GUARD_WORDS; ++i) {
        ((uint64_t*)(void*)coro_game_stack())[i] = TASK2_GUARD;
    }

    /* The game's code runs on its own stack (coroutine.h; docs/DECISIONS.md, "Save states, phase
       2"); each refresh it asks for comes back here, on the thread's own stack, where the refresh
       runs (SDL, the menu, the drawing never run on the game's stack), then the game goes on. */
    coro_start(&g_host_ctx, coro_game_stack(), CORO_GAME_STACK_SIZE, game_entry);
    for (;;) {
        game_stack_check();
        refresh();
        coro_switch(&g_host_ctx, &g_game_ctx, coro_game_stack(), CORO_GAME_STACK_SIZE);
    }
}


/* The decomp reached code it has not ported yet (tg3000_unported, decomp request 2): stop with
   its name instead of a bare crash. */
void platform_unported(const char* what) {
    char msg[160];
    snprintf(msg, sizeof(msg), "the game reached code not converted to C yet: %s", what);
    port_fatal(msg);
}

/* Decomp b284d72 (game_boot): the console's start-up waits. The port has no vertical blank
   to wait for before the first frame and no DSP-4 chip to wait for: return at once. */
void platform_wait_vblank_start(void) {}
void platform_wait_dsp4_start(void) {}
