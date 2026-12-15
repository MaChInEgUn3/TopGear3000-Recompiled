// SPDX-License-Identifier: GPL-3.0-or-later

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "res/window_icon.h"
#include "mixer.h"
#include "cheats.h"
#include "bonus_mod.h"
#include "auto_drive.h"
#include "very_hard_mod.h"
#include "very_hard_rivals.h"
#include "whiteout_mod.h"
#include "console.h"
#include "crash.h"
#include "gpu_present.h"
#include "gpu_race3d.h"
#include "gpu_road.h"
#include "menu_text.h"
#include "overlay.h"
#include "password_typer.h"
#include "password_vault.h"
#include "port.h"
#include "present_filter.h"
#include "rom.h"
#include "rom_release.h"
#include "savestate.h"
#include "sequencer.h"
#include "settings.h"
#include "sha1.h"
#include "slang_present.h"
#include "speed_units.h"
#include "tg3000.h"
#include "track_records.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void format_hex(const uint8_t digest[20], char out[41]) {
    static const char hex[] = "0123456789abcdef";
    for (size_t i = 0; i < 20; ++i) {
        out[i * 2] = hex[(digest[i] >> 4) & 0xF];
        out[i * 2 + 1] = hex[digest[i] & 0xF];
    }
    out[40] = '\0';
}

static bool check_sha1_vector(const char* label, const uint8_t* data, size_t len,
                              const char* expected_hex) {
    uint8_t digest[20];
    char actual_hex[41];
    sha1(data, len, digest);
    format_hex(digest, actual_hex);

    if (strcmp(actual_hex, expected_hex) == 0) {
        printf("PASS %s: %s\n", label, actual_hex);
        return true;
    }
    printf("FAIL %s: expected %s, got %s\n", label, expected_hex, actual_hex);
    return false;
}

static int run_selftest(void) {
    bool ok = true;

    const char* v1 = "abc";
    ok &= check_sha1_vector("abc", (const uint8_t*)v1, strlen(v1),
                            "a9993e364706816aba3e25717850c26c9cd0d89d");

    ok &= check_sha1_vector("empty", (const uint8_t*)"", 0,
                            "da39a3ee5e6b4b0d3255bfef95601890afd80709");

    const char* v3 = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
    ok &= check_sha1_vector("448-bit", (const uint8_t*)v3, strlen(v3),
                            "84983e441c3bd26ebaae4aa1f95129e5e54670f1");

    const size_t million = 1000000U;
    uint8_t* big = (uint8_t*)malloc(million);
    if (big == NULL) {
        fprintf(stderr, "FAIL million-a: out of memory\n");
        return 1;
    }
    memset(big, 'a', million);
    ok &= check_sha1_vector("million-a", big, million,
                            "34aa973cd4c4daa4f61eeb2bdbad27316534016f");
    free(big);

    return ok ? 0 : 1;
}

/* The first start: no cartridge where the game looks for it. The player picks the file (SDL's
   open dialog); the choice is remembered in tg3000.ini ([game] rom). Never in tests or replays. */
static SDL_AtomicInt g_pick_done;
static char g_pick_path[1024];

static void SDLCALL rom_picked(void* userdata, const char* const* list, int filter) {
    (void)userdata;
    (void)filter;
    if (list != NULL && list[0] != NULL) {
        SDL_strlcpy(g_pick_path, list[0], sizeof g_pick_path);
    }
    SDL_SetAtomicInt(&g_pick_done, 1);
}

static bool rom_pick(void) {
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        return false;
    }
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, "Top Gear 3000",
                             tr("Choose your Top Gear 3000 cartridge file (the USA version, .sfc or .smc). "
                                "The game remembers it for the next starts."),
                             NULL);
    const SDL_DialogFileFilter filters[] = {{tr("SNES cartridge (*.sfc, *.smc)"), "sfc;smc"}, {tr("All files"), "*"}};
    g_pick_path[0] = '\0';
    SDL_SetAtomicInt(&g_pick_done, 0);
    SDL_ShowOpenFileDialog(rom_picked, NULL, NULL, filters, 2, NULL, false);
    while (SDL_GetAtomicInt(&g_pick_done) == 0) {
        SDL_PumpEvents();
        SDL_Delay(10);
    }
    return g_pick_path[0] != '\0';
}

/* The release the last cartridge file read is (USA, Japan, Europe: docs/releases-jp-eu.md). */
static TgRelease g_rom_release = TG3000_USA;

static rom_status load_rom(const char* path, uint8_t** out_data, size_t* out_size) {
    return rom_load_release(path, out_data, out_size, &g_rom_release);
}

static rom_status load_default_or_path(const char* explicit_path,
                                        uint8_t** out_data,
                                        size_t* out_size,
                                        const char** out_used_path) {
    if (explicit_path != NULL) {
        *out_used_path = explicit_path;
        return load_rom(explicit_path, out_data, out_size);
    }

    *out_used_path = "input/TG3000.sfc";
    rom_status st = load_rom(*out_used_path, out_data, out_size);
    if (st == ROM_NOT_FOUND) {
        *out_used_path = "TG3000.sfc";
        st = load_rom(*out_used_path, out_data, out_size);
    }
    return st;
}

static void print_usage(const char* prog) {
    fprintf(stderr,
            "Usage: %s [--selftest] [--check-rom] [--screen NAME] [--frames N] [--press F] "
            "[--movie FILE] [--movie-offset N] [--movie-offset-from FRAME N] [--expect-return] "
            "[--fast] [--shot F PATH] [--window-shot F PATH] [--shots FIRST LAST EVERY DIR] "
            "[--wram FILE] [--wram-out F PATH] [--wram-at F FILE] [--wram-poke F ADDR VALUE] [--wram-chain DIR S0 S1 F0] [--compare F PNG] "
            "[--sound-events FILE] [--sound-wav FILE] [--sound-device-check] "
            "[--sound-effect FRAME ID] [--sound-replay FILE] [--race-refreshes 2|3] [--race-60] [--split-smooth] "
            "[--bonus-trace] [--bonus-b-mod] [--whiteout-mod] [--very-hard-mod] [--very-hard-start] [--very-hard-trace] [--very-hard-parts ETGAB] [--very-hard-seed N] [--very-hard-season SEEDS PACE LEAST] [--save-dir DIR] [--auto-drive FRAME] [--auto-drive-nitro FRAME] [--race-info-trace] [--race-top5] [--race-map5] [--race-percent] [--password-trace] [--password-type TEXT FRAME] [--records-trace] [--speed-units game|kph|mph] "
            "[--cheat-shop-unlock] [--cheat-trace] [--race-trace] [--pads-trace] [--menu-capture DIR F W H] [--hd-check K] [--gpu-road-check K] [--gpu-road on|off] [--internal-scale K] "
            "[--race-3d on|off] [--race-3d-check N] [--race-3d-shots FIRST EVERY DIR] [--race-3d-camera chase|low|high|game] [--race-3d-cards F] [--settings-check FILE] "
            "[--state-test SAVE_FRAME LOAD_FRAME] [--reset-test FRAME] [--state-dir DIR] "
            "[--state-file-test save|load|build|damage FRAME FRAME] "
            "[--renderer auto|gpu|classic] [--picture-filter NAME] [--crt-curvature] [--slang-preset FILE] [--present-timing F N] "
            "[--race-refresh-replay FILE] [--menu-language auto|en|pt] [--menu-text-check] [--debug-report] [path/to/TG3000.sfc]\n",
            prog);
}

/* The game cannot open: said in a box too, as a player sees no terminal. */
static void start_failed(const char* what, bool box) {
    char msg[512];
    snprintf(msg, sizeof msg, "%s failed: %s", what, SDL_GetError());
    fprintf(stderr, "%s\n", msg);
    if (box && getenv("TG3000_HEADLESS") == NULL) {
        snprintf(msg, sizeof msg, tr("%s failed: %s"), what, SDL_GetError());
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Top Gear 3000", msg, NULL);
    }
}

int main(int argc, char* argv[]) {
    bool selftest = false;
    bool check_rom = false;
    bool frames_given = false;
    const char* wram_path = NULL;
    bool expect_return = false;
    bool fast = false;
    unsigned long press_frame = 0;
    unsigned long frame_limit = 0;
    unsigned long shot_frame = 0;
    const char* shot_path = NULL;
    unsigned long shots_first = 0;
    unsigned long shots_last = 0;
    unsigned long shots_every = 1;
    const char* shots_dir = NULL;
    const char* movie_path = NULL;
    const char* state_dir = NULL;  /* --state-dir (tests): the save state slots' folder */
    long movie_offset = 0;
    int movie_offset_from_count = 0;
    unsigned long movie_offset_from_frame[16];
    long movie_offset_from_value[16];
    unsigned long wram_out_frame = 0;
    const char* wram_out_path = NULL;
    unsigned long wram_at_frame = 0;
    const char* wram_at_path = NULL;
    unsigned long compare_frame = 0;
    const char* compare_path = NULL;
    const char* screen = "game";
    const char* rom_path = NULL;
    const char* sound_events_path = NULL;
    const char* sound_wav_path = NULL;
    const char* sound_replay_path = NULL;
    const char* race_refresh_replay_path = NULL;
    bool debug_report = false;  /* testers: reports/<date_time> next to the program (report.c) */
    int race_refreshes = 0;
    const char* menu_capture_dir = NULL;  /* developers: --menu-capture DIR FRAME W H */
    unsigned long menu_capture_frame = 0;
    int menu_capture_w = 0, menu_capture_h = 0;
    int internal_scale_opt = 0;  /* --internal-scale K; 0: the settings file's */
    int gpu_road_check = 0;      /* tests: --gpu-road-check K (a hidden window on the GPU renderer) */
    int race_3d_check = 0;       /* tests: --race-3d-check N (a hidden window on the GPU renderer) */
    int race_3d_opt = -1;        /* --race-3d on|off; -1: the settings file's */
    int race_3d_camera_opt = -1; /* --race-3d-camera NAME; -1: the settings file's */
    const char* settings_check_path = NULL;  /* tests: --settings-check FILE */
    bool bonus_b_mod_opt = false;     /* --bonus-b-mod (tests) */
    bool whiteout_mod_opt = false;    /* --whiteout-mod */
    bool very_hard_mod_opt = false;   /* --very-hard-mod */
    const char* save_dir = NULL;      /* --save-dir */
    int season_seeds = 0, season_pace = 0, season_least = 0;  /* --very-hard-season */
    bool race_top5_opt = false;       /* --race-top5 */
    bool race_map5_opt = false;       /* --race-map5 */
    int menu_language_opt = -1;       /* --menu-language; -1: the settings file's */
    bool race_percent_opt = false;    /* --race-percent */
    bool split_smooth_opt = false;     /* --race-refreshes; 0: the settings file's (settings.c) */
    int speed_units_opt = -1;          /* --speed-units: the settings file's when -1 */
    bool race_60_opt = false;          /* --race-60: experimental, one refresh a race step */
    int renderer_opt = -1;             /* --renderer; -1: the settings file's */
    int picture_filter_opt = -1;       /* --picture-filter; -1: the settings file's */
    const char* slang_preset_opt = NULL; /* --slang-preset FILE */
    bool crt_curvature_opt = false;    /* --crt-curvature */
    bool shop_unlock_opt = false;      /* --cheat-shop-unlock: over the settings file's [cheats] shop_unlock */

    console_attach();
    crash_handler_install();  /* a fault prints its frame and place (crash.c) */

    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--selftest") == 0) {
            selftest = true;
        } else if (strcmp(argv[i], "--check-rom") == 0) {
            check_rom = true;
        } else if (strcmp(argv[i], "--screen") == 0 && i + 1 < argc) {
            screen = argv[++i];
        } else if (strcmp(argv[i], "--frames") == 0 && i + 1 < argc) {
            frames_given = true;
            frame_limit = strtoul(argv[++i], NULL, 10);
        } else if (strcmp(argv[i], "--press") == 0 && i + 1 < argc) {
            press_frame = strtoul(argv[++i], NULL, 10);
        } else if (strcmp(argv[i], "--movie") == 0 && i + 1 < argc) {
            movie_path = argv[++i];
        } else if (strcmp(argv[i], "--movie-offset") == 0 && i + 1 < argc) {
            movie_offset = strtol(argv[++i], NULL, 10);
        } else if (strcmp(argv[i], "--movie-offset-from") == 0 && i + 2 < argc) {
            if (movie_offset_from_count >= 16) {
                fprintf(stderr, "--movie-offset-from: at most 16\n");
                return 1;
            }
            movie_offset_from_frame[movie_offset_from_count] = strtoul(argv[++i], NULL, 10);
            movie_offset_from_value[movie_offset_from_count] = strtol(argv[++i], NULL, 10);
            ++movie_offset_from_count;
        } else if (strcmp(argv[i], "--wram") == 0 && i + 1 < argc) {
            wram_path = argv[++i];
            port_set_start_wram(wram_path);
        } else if (strcmp(argv[i], "--wram-out") == 0 && i + 2 < argc) {
            wram_out_frame = strtoul(argv[++i], NULL, 10);
            wram_out_path = argv[++i];
        } else if (strcmp(argv[i], "--wram-at") == 0 && i + 2 < argc) {
            wram_at_frame = strtoul(argv[++i], NULL, 10);
            wram_at_path = argv[++i];
            port_set_wram_at(wram_at_frame, wram_at_path);  /* repeatable: one per refresh */
        } else if (strcmp(argv[i], "--wram-poke") == 0 && i + 3 < argc) {
            const unsigned long pf = strtoul(argv[++i], NULL, 10);
            const uint32_t pa = (uint32_t)strtoul(argv[++i], NULL, 0);
            const uint16_t pv = (uint16_t)strtoul(argv[++i], NULL, 0);
            port_set_wram_poke(pf, pa, pv);  /* test only, repeatable */
        } else if (strcmp(argv[i], "--wram-chain") == 0 && i + 4 < argc) {
            /* --wram-at for every step S0..S1 of a bench_nmi_wram.sh folder: DIR/wram_nmi_S.bin
               at frame F0 + S - S0 (one argument instead of hundreds: Windows' command line) */
            const char* dir = argv[++i];
            const unsigned long s0 = strtoul(argv[++i], NULL, 10);
            const unsigned long s1 = strtoul(argv[++i], NULL, 10);
            const unsigned long f0 = strtoul(argv[++i], NULL, 10);
            for (unsigned long s = s0; s <= s1; ++s) {
                const size_t len = strlen(dir) + 32u;
                char* path = (char*)malloc(len);
                if (path == NULL) {
                    port_fatal("--wram-chain: out of memory");
                }
                snprintf(path, len, "%s/wram_nmi_%lu.bin", dir, s);
                port_set_wram_at(f0 + (s - s0), path);
                if (s == s0) {
                    wram_at_path = path;
                }
            }
        } else if (strcmp(argv[i], "--compare") == 0 && i + 2 < argc) {
            compare_frame = strtoul(argv[++i], NULL, 10);
            compare_path = argv[++i];
        } else if (strcmp(argv[i], "--shot") == 0 && i + 2 < argc) {
            shot_frame = strtoul(argv[++i], NULL, 10);
            shot_path = argv[++i];
        } else if (strcmp(argv[i], "--window-shot") == 0 && i + 2 < argc) {
            /* developers: the window's own pixels at a frame, after the preset and the menu bar */
            const unsigned long wf = strtoul(argv[++i], NULL, 10);
            port_set_window_shot(wf, argv[++i]);
        } else if (strcmp(argv[i], "--shots") == 0 && i + 4 < argc) {
            shots_first = strtoul(argv[++i], NULL, 10);
            shots_last = strtoul(argv[++i], NULL, 10);
            shots_every = strtoul(argv[++i], NULL, 10);
            shots_dir = argv[++i];
        } else if (strcmp(argv[i], "--sound-events") == 0 && i + 1 < argc) {
            sound_events_path = argv[++i];
        } else if (strcmp(argv[i], "--sound-device-check") == 0) {
            mixer_device_check();
        } else if (strcmp(argv[i], "--sound-wav") == 0 && i + 1 < argc) {
            sound_wav_path = argv[++i];
        } else if (strcmp(argv[i], "--sound-replay") == 0 && i + 1 < argc) {
            sound_replay_path = argv[++i];
        } else if (strcmp(argv[i], "--sound-effect") == 0 && i + 2 < argc) {
            unsigned long effect_frame = strtoul(argv[++i], NULL, 10);
            port_add_test_effect(effect_frame, (uint8_t)strtoul(argv[++i], NULL, 0));
        } else if (strcmp(argv[i], "--menu-capture") == 0 && i + 4 < argc) {
            menu_capture_dir = argv[++i];  /* developers: the menu's look at a window size, silent */
            menu_capture_frame = strtoul(argv[++i], NULL, 10);
            menu_capture_w = atoi(argv[++i]);
            menu_capture_h = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--internal-scale") == 0 && i + 1 < argc) {
            internal_scale_opt = atoi(argv[++i]);  /* QoL: the race's road and the Mode 7 screens at K times the lines */
            if (internal_scale_opt < 1 || internal_scale_opt > 8) {
                print_usage(argv[0]);
                return 1;
            }
        } else if (strcmp(argv[i], "--state-test") == 0 && i + 2 < argc) {
            /* tests: save at one refresh, load at a later one, the replay checked (savestate.h) */
            const unsigned long save_frame = strtoul(argv[++i], NULL, 10);
            savestate_set_test(save_frame, strtoul(argv[++i], NULL, 10));
        } else if (strcmp(argv[i], "--reset-test") == 0 && i + 1 < argc) {
            /* tests: Game > Reset game at one refresh, the replay from the first refresh checked */
            savestate_set_reset_test(strtoul(argv[++i], NULL, 10));
        } else if (strcmp(argv[i], "--state-dir") == 0 && i + 1 < argc) {
            /* tests: keep the save state slots in this folder (a player's run: next to tg3000.ini) */
            state_dir = argv[++i];
        } else if (strcmp(argv[i], "--state-file-test") == 0 && i + 3 < argc) {
            /* tests (with --state-dir): slots kept on disk, saved by one process, loaded by another */
            const char* mode = argv[++i];
            const unsigned long first = strtoul(argv[++i], NULL, 10);
            savestate_set_file_test(mode, first, strtoul(argv[++i], NULL, 10));
        } else if (strcmp(argv[i], "--renderer") == 0 && i + 1 < argc) {
            /* what draws a player's window (gpu_present.h); tests and headless runs: software */
            const char* v = argv[++i];
            for (int r = 0; r < RENDERER_SETTING_COUNT; ++r) {
                if (strcmp(v, gpu_present_renderer_names[r]) == 0) {
                    renderer_opt = r;
                }
            }
            if (renderer_opt < 0) {
                print_usage(argv[0]);
                return 1;
            }
        } else if (strcmp(argv[i], "--picture-filter") == 0 && i + 1 < argc) {
            const char* v = argv[++i];  /* sharp, smooth, scanlines, crt (present_filter.h) */
            for (int f = 0; f < PICTURE_FILTER_COUNT; ++f) {
                if (strcmp(v, present_filter_names[f]) == 0) {
                    picture_filter_opt = f;
                }
            }
            if (picture_filter_opt < 0) {
                print_usage(argv[0]);
                return 1;
            }
        } else if (strcmp(argv[i], "--crt-curvature") == 0) {
            crt_curvature_opt = true;
        } else if (strcmp(argv[i], "--slang-preset") == 0 && i + 1 < argc) {
            slang_preset_opt = argv[++i];  /* a RetroArch shader preset drawn over the picture (slang_present.h) */
        } else if (strcmp(argv[i], "--present-timing") == 0 && i + 2 < argc) {
            /* developers: the time putting each picture on the window takes (gpu_present.c) */
            const unsigned long first = strtoul(argv[++i], NULL, 10);
            present_timing_start(first, strtoul(argv[++i], NULL, 10));
        } else if (strcmp(argv[i], "--hd-check") == 0 && i + 1 < argc) {
            port_set_hd_check(atoi(argv[++i]));  /* tests: the race's internal resolution */
        } else if (strcmp(argv[i], "--gpu-road-check") == 0 && i + 1 < argc) {
            /* tests: the race's road drawn by the GPU renderer's shader against the CPU's, at K */
            gpu_road_check = atoi(argv[++i]);
            if (gpu_road_check < 2 || gpu_road_check > 8) {
                print_usage(argv[0]);
                return 1;
            }
            port_set_gpu_road_check(gpu_road_check);
        } else if (strcmp(argv[i], "--gpu-road") == 0 && i + 1 < argc) {
            /* developers: off keeps the larger road on the CPU on the GPU renderer (measuring) */
            const char* v = argv[++i];
            if (strcmp(v, "on") != 0 && strcmp(v, "off") != 0) {
                print_usage(argv[0]);
                return 1;
            }
            gpu_road_set_enabled(strcmp(v, "on") == 0);
        } else if (strcmp(argv[i], "--race-3d") == 0 && i + 1 < argc) {
            /* EXPERIMENTAL: the one-player race as a 3D scene ([video] race_3d; gpu_race3d.h) */
            const char* v = argv[++i];
            if (strcmp(v, "on") != 0 && strcmp(v, "off") != 0) {
                print_usage(argv[0]);
                return 1;
            }
            race_3d_opt = strcmp(v, "on") == 0 ? 1 : 0;
        } else if (strcmp(argv[i], "--race-3d-check") == 0 && i + 1 < argc) {
            /* tests: the race pictures drawn in 3D in a hidden window on the GPU renderer, counted */
            race_3d_check = atoi(argv[++i]);
            if (race_3d_check < 1) {
                print_usage(argv[0]);
                return 1;
            }
            port_set_race_3d_check(race_3d_check);
        } else if (strcmp(argv[i], "--race-3d-shots") == 0 && i + 3 < argc) {
            /* developers, with --race-3d-check: every EVERY-th 3D picture from FIRST saved as a BMP */
            const unsigned long first3 = strtoul(argv[++i], NULL, 10);
            const unsigned long every3 = strtoul(argv[++i], NULL, 10);
            port_set_race_3d_shots(first3, every3, argv[++i]);
        } else if (strcmp(argv[i], "--race-3d-camera") == 0 && i + 1 < argc) {
            /* the 3D camera ([video] race_3d_camera): chase, low, high, or game (the game's own camera:
               the 3D picture lies over the 2D one, the self-check) */
            const char* v = argv[++i];
            for (int c = 0; c < RACE3D_CAMERAS; ++c) {
                if (strcmp(v, gpu_race3d_camera_names[c]) == 0) {
                    race_3d_camera_opt = c;
                }
            }
            if (race_3d_camera_opt < 0) {
                print_usage(argv[0]);
                return 1;
            }
        } else if (strcmp(argv[i], "--race-3d-cards") == 0 && i + 1 < argc) {
            port_set_race_3d_cards(strtoul(argv[++i], NULL, 10));  /* tests, with --race-3d-check */
        } else if (strcmp(argv[i], "--settings-check") == 0 && i + 1 < argc) {
            settings_check_path = argv[++i];  /* tests: the settings written to FILE and read back */
        } else if (strcmp(argv[i], "--bonus-b-mod") == 0) {
            bonus_b_mod_opt = true;  /* tests: bonus B, a mod (bonus_mod.h); never on in tests otherwise */
        } else if (strcmp(argv[i], "--password-trace") == 0) {
            password_vault_set_trace(true);  /* tests: each password the game shows (password_vault.c) */
        } else if (strcmp(argv[i], "--password-type") == 0 && i + 2 < argc) {
            /* tests: TEXT typed in on the PASSWORD screen from FRAME, as Ctrl+V does (password_typer.c) */
            const char* text = argv[++i];
            password_typer_test(text, strtoul(argv[++i], NULL, 10));
        } else if (strcmp(argv[i], "--records-trace") == 0) {
            track_records_set_trace(true);  /* tests: the race clock's laps (track_records.c) */
        } else if (strcmp(argv[i], "--speed-units") == 0 && i + 1 < argc) {
            const char* u = argv[++i];  /* QoL: both players' speed units (speed_units.h; the menu applies it) */
            for (int k = 0; k < SPEED_UNITS_COUNT; ++k) {
                if (strcmp(u, speed_units_names[k]) == 0) {
                    speed_units_opt = k;
                }
            }
            if (speed_units_opt < 0) {
                print_usage(argv[0]);
                return 1;
            }
        } else if (strcmp(argv[i], "--cheat-shop-unlock") == 0) {
            shop_unlock_opt = true;  /* the shop unlock cheat (cheats.h; docs/DECISIONS.md) */
        } else if (strcmp(argv[i], "--cheat-trace") == 0) {
            cheats_set_trace(true);  /* tests: each shop the unlock raises and gives back */
        } else if (strcmp(argv[i], "--pads-trace") == 0) {
            port_set_pads_trace(true);  /* tests: the game's pad words and VS players word */
        } else if (strcmp(argv[i], "--very-hard-mod") == 0) {
            very_hard_mod_opt = true;  /* Very Hard, a mod (very_hard_mod.h) */
        } else if (strcmp(argv[i], "--save-dir") == 0 && i + 1 < argc) {
            save_dir = argv[++i];  /* tests: the Very Hard save file's folder */
        } else if (strcmp(argv[i], "--very-hard-season") == 0 && i + 3 < argc) {
            season_seeds = atoi(argv[++i]);  /* developers: the balance (very_hard_rivals.h) */
            season_pace = atoi(argv[++i]);
            season_least = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--very-hard-parts") == 0 && i + 1 < argc) {
            vh_rivals_test_parts(atoi(argv[++i]));
        } else if (strcmp(argv[i], "--very-hard-seed") == 0 && i + 1 < argc) {
            vh_rivals_seed((unsigned)strtoul(argv[++i], NULL, 10));
        } else if (strcmp(argv[i], "--very-hard-start") == 0) {
            very_hard_mod_start();
        } else if ((strcmp(argv[i], "--auto-drive") == 0 || strcmp(argv[i], "--auto-drive-nitro") == 0) && i + 1 < argc) {
            const bool nitro = strcmp(argv[i], "--auto-drive-nitro") == 0;
            auto_drive_start(strtoul(argv[++i], NULL, 10), nitro);  /* developers (auto_drive.h) */
        } else if (strcmp(argv[i], "--very-hard-trace") == 0) {
            very_hard_mod_trace(true);
        } else if (strcmp(argv[i], "--whiteout-mod") == 0) {
            whiteout_mod_opt = true;  /* White out, a mod (whiteout_mod.h); in a replay only when asked */
        } else if (strcmp(argv[i], "--race-info-trace") == 0) {
            port_set_race_info_trace(true);  /* tests: the top five, fuel and protection (race_info.h) */
        } else if (strcmp(argv[i], "--race-top5") == 0) {
            race_top5_opt = true;
        } else if (strcmp(argv[i], "--race-map5") == 0) {
            race_map5_opt = true;
        } else if (strcmp(argv[i], "--race-percent") == 0) {
            race_percent_opt = true;
        } else if (strcmp(argv[i], "--bonus-trace") == 0) {
            port_set_bonus_trace(true);  /* tests: the secret-bonus helper's prizes (bonus_helper.c) */
        } else if (strcmp(argv[i], "--split-smooth") == 0) {
            split_smooth_opt = true;  /* QoL: the split race's views drawn more often (docs/DECISIONS.md) */
        } else if (strcmp(argv[i], "--race-60") == 0) {
            /* EXPERIMENTAL: one refresh a race step, 60 pictures a second (docs/DECISIONS.md,
               "Experimental: 60 pictures a second in the race") */
            race_60_opt = true;
        } else if (strcmp(argv[i], "--race-trace") == 0) {
            port_set_race_trace(true);  /* tests: the player's and the cars' state per game second */
        } else if (strcmp(argv[i], "--race-refreshes") == 0 && i + 1 < argc) {
            /* Screen refreshes per race step (docs/DECISIONS.md, "Race pacing"): 2 or 3. */
            const char* v = argv[++i];
            race_refreshes = strcmp(v, "2") == 0 ? 2 : strcmp(v, "3") == 0 ? 3 : 0;
            if (race_refreshes == 0) {
                fprintf(stderr, "--race-refreshes: %s is not allowed (2: the game without the "
                                "console's slowdown, 3: the console's heavy-scene rate)\n", v);
                return 1;
            }
        } else if (strcmp(argv[i], "--race-refresh-replay") == 0 && i + 1 < argc) {
            race_refresh_replay_path = argv[++i];
        } else if (strcmp(argv[i], "--expect-return") == 0) {
            expect_return = true;
        } else if (strcmp(argv[i], "--fast") == 0) {
            fast = true;
        } else if (strcmp(argv[i], "--menu-language") == 0 && i + 1 < argc) {
            ++i;
            for (int k = 0; k < MENU_LANGUAGE_COUNT; ++k) {
                if (strcmp(argv[i], menu_language_names[k]) == 0) {
                    menu_language_opt = k;
                }
            }
            if (menu_language_opt < 0) {
                fprintf(stderr, "--menu-language: %s is not one of auto, en, pt\n", argv[i]);
                return 1;
            }
        } else if (strcmp(argv[i], "--menu-text-check") == 0) {
            return menu_text_check() == 0 ? 0 : 1;  /* tests: the menu's translation (menu_text.h) */
        } else if (strcmp(argv[i], "--debug-report") == 0) {
            debug_report = true;
        } else if (argv[i][0] == '-') {
            print_usage(argv[0]);
            return 1;
        } else if (rom_path == NULL) {
            rom_path = argv[i];
        } else {
            print_usage(argv[0]);
            return 1;
        }
    }

    if (selftest) {
        return run_selftest();
    }
    if (settings_check_path != NULL) {
        /* tests: the 3D settings from the command line written as tg3000.ini would hold them and
           read back (no cartridge, no window; the program's own tg3000.ini untouched) */
        static port_settings want, got;
        settings_defaults(&want);
        if (race_3d_opt >= 0) {
            want.race_3d = race_3d_opt != 0;
        }
        if (race_3d_camera_opt >= 0) {
            want.race_3d_camera = race_3d_camera_opt;
        }
        if (menu_language_opt >= 0) {
            want.menu_language = menu_language_opt;
        }
        if (!settings_round_trip(settings_check_path, &want, &got)) {
            printf("settings check: %s could not be written or read\n", settings_check_path);
            return 1;
        }
        printf("settings check: race_3d=%s race_3d_camera=%s%s\n", got.race_3d ? "on" : "off",
               gpu_race3d_camera_names[got.race_3d_camera],
               got.race_3d == want.race_3d && got.race_3d_camera == want.race_3d_camera ? "" : " (not what was written)");
        printf("settings check: menu_language=%s\n", menu_language_names[got.menu_language]);
        return 0;
    }

    if (!frames_given && movie_path == NULL && !check_rom) {
        /* a player's start: the boxes before tg3000.ini is read speak the system's language */
        menu_text_use(menu_language_opt >= 0 ? menu_language_opt : MENU_LANGUAGE_AUTO);
    }
    uint8_t* rom_data = NULL;
    size_t rom_size = 0;
    const char* used_path = NULL;
    rom_status st = load_default_or_path(rom_path, &rom_data, &rom_size, &used_path);
    /* a player's start with no cartridge found: the one remembered in tg3000.ini, else ask */
    if (st == ROM_NOT_FOUND && rom_path == NULL && !check_rom && !frames_given && movie_path == NULL
        && getenv("TG3000_HEADLESS") == NULL) {
        /* the file's settings over the defaults (a missing or partial file keeps the defaults) */
        static port_settings file;
        settings_defaults(&file);
        settings_load_file(&file);
        menu_text_use(menu_language_opt >= 0 ? menu_language_opt : file.menu_language);
        if (file.rom_path[0] != '\0') {
            used_path = file.rom_path;
            st = load_rom(used_path, &rom_data, &rom_size);
        }
        if (st == ROM_NOT_FOUND && rom_pick()) {
            used_path = g_pick_path;
            st = load_rom(used_path, &rom_data, &rom_size);
            if (st == ROM_OK) {
                SDL_strlcpy(file.rom_path, g_pick_path, sizeof file.rom_path);
                settings_save_file(&file);
            }
        }
    }

    /* The Japanese and European releases: the decomp's map of the ROM, checked against it
       (rom_release.c). The USA ROM needs none. */
    char release_err[256] = "";
    if (st == ROM_OK && !rom_release_apply(rom_data, g_rom_release, release_err, sizeof release_err)) {
        rom_free(rom_data);
        rom_data = NULL;
        st = ROM_BAD_MAP;
    }

    if (check_rom) {
        if (st == ROM_OK) {
            printf("OK: %s (%zu bytes, SHA-1 verified, %s)\n", used_path, rom_size,
                   rom_release_name(g_rom_release));
            rom_free(rom_data);
            return 0;
        }
        fprintf(stderr, "ERROR (%s): %s%s%s\n", used_path, rom_status_text(st),
                release_err[0] ? ": " : "", release_err);
        return 1;
    }

    if (st != ROM_OK) {
        if (frames_given && st == ROM_NOT_FOUND) {
            fprintf(stderr, "SKIP: ROM not found (%s)\n", used_path);
            return 77;
        }
        char msg[1536];
        snprintf(msg, sizeof(msg), "Failed to load ROM (%s): %s%s%s",
                 used_path, rom_status_text(st), release_err[0] ? ": " : "", release_err);
        fprintf(stderr, "%s\n", msg);
        if (getenv("TG3000_HEADLESS") == NULL) {
            snprintf(msg, sizeof msg, tr("Failed to load ROM (%s): %s%s%s"), used_path, tr(rom_status_text(st)),
                     release_err[0] ? ": " : "", release_err);
            SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Top Gear 3000", msg, NULL);
        }
        return 1;
    }

    g_rom = rom_fixed_copy(rom_data, rom_size);  /* a fixed address: save state files (savestate.h) */
    if (g_rom_release == TG3000_USA && getenv("TG3000_TEST_IDENTITY_MAP") != NULL) {
        rom_release_identity_for_tests();  /* tests: the other releases' branches, the USA's places */
        printf("release: USA with an identity map (test)\n");
        fflush(stdout);
    }
    if (g_rom_release != TG3000_USA) {
        printf("release: %s (experimental: the decomp's map, %d ranges; some screens still drawn "
               "as the USA version's, docs/releases-jp-eu.md)\n",
               rom_release_name(g_rom_release), g_rom_piece_count);
        fflush(stdout);
    }

    /* Tests that start from saved game memory (--wram) are skipped where that local file is
       absent (it is game data and never in the repository). */
    if (wram_path != NULL && frames_given) {
        FILE* wf = fopen(wram_path, "rb");
        if (wf == NULL) {
            fprintf(stderr, "SKIP: game memory file not found (%s)\n", wram_path);
            rom_free(rom_data);
            return 77;
        }
        fclose(wf);
    }
    /* The same for the original's memory handed over later (--wram-at) and for a bench picture
       to compare with (--compare): local files. */
    const char* local_files[2] = {wram_at_path, compare_path};
    for (int k = 0; k < 2; ++k) {
        if (local_files[k] != NULL && frames_given) {
            FILE* lf = fopen(local_files[k], "rb");
            if (lf == NULL) {
                fprintf(stderr, "SKIP: local test file not found (%s)\n", local_files[k]);
                rom_free(rom_data);
                return 77;
            }
            fclose(lf);
        }
    }
    /* The same for an input movie kept locally (the port's own test movies under notes/movies/,
       never in git). */
    if (movie_path != NULL && frames_given) {
        FILE* mf = fopen(movie_path, "rb");
        if (mf == NULL) {
            fprintf(stderr, "SKIP: input movie not found (%s)\n", movie_path);
            rom_free(rom_data);
            return 77;
        }
        fclose(mf);
    }
    /* The same for a replay of the original's sound messages (recorded on the bench, local). */
    if (sound_replay_path != NULL && !port_set_sound_replay(sound_replay_path)) {
        fprintf(stderr, "SKIP: recorded sound messages not found (%s)\n", sound_replay_path);
        rom_free(rom_data);
        return 77;
    }

    /* The same for the original's recorded race refresh counts (bench, local). */
    if (race_refresh_replay_path != NULL && !port_set_race_refresh_replay(race_refresh_replay_path)) {
        fprintf(stderr, "SKIP: recorded race refresh counts not found (%s)\n", race_refresh_replay_path);
        rom_free(rom_data);
        return 77;
    }

    /* The settings: tg3000.ini next to the program (settings.c), the command line over it.
       Tests and replays (--frames, --movie) leave the file alone and run on the defaults and
       their own options, so a player's file never changes them. */
    port_settings* cfg = settings_current();
    if (!frames_given && movie_path == NULL) {
        settings_load_file(cfg);
        menu_text_use(cfg->menu_language);  /* tests and replays stay in English */
        password_vault_use_file();  /* a player's passwords.txt and records.txt, next to the program */
        track_records_use_file();
        /* the save state slots, kept in a folder next to tg3000.ini (savestate.h, phase 2) */
        const char* base = SDL_GetBasePath();
        char states[1024];
        snprintf(states, sizeof states, "%sstates", base != NULL ? base : "");
        savestate_use_dir(states);
        char saves[1024];
        snprintf(saves, sizeof saves, "%ssaves", base != NULL ? base : "");
        very_hard_mod_use_dir(saves);  /* Very Hard's championship (very_hard_mod.h) */
    }
    if (state_dir != NULL) {
        savestate_use_dir(state_dir);
    }
    if (season_seeds > 0) {
        vh_rivals_season(season_seeds, season_pace, season_least);
        rom_free(rom_data);
        return 0;
    }
    if (save_dir != NULL) {
        very_hard_mod_use_dir(save_dir);
    }
    if (menu_language_opt >= 0) {
        cfg->menu_language = menu_language_opt;
        menu_text_use(menu_language_opt);
    }
    if (speed_units_opt >= 0) {
        cfg->speed_units = speed_units_opt;
    }
    if (race_refreshes != 0) {
        cfg->race_refreshes = race_refreshes;
    }
    /* bonus B, a mod: the file's bonus_b_mod (a player's run), or --bonus-b-mod (tests) */
    if (bonus_b_mod_opt) {
        cfg->bonus_b_mod = true;
    }
    bonus_mod_set(cfg->bonus_b_mod);
    if (whiteout_mod_opt) {
        cfg->whiteout_mod = true;
    }
    whiteout_mod_set(cfg->whiteout_mod);
    if (very_hard_mod_opt) {
        cfg->very_hard_mod = true;
    }
    very_hard_mod_set(cfg->very_hard_mod);
    cfg->race_top5 = cfg->race_top5 || race_top5_opt;
    cfg->race_map5 = cfg->race_map5 || race_map5_opt;
    cfg->race_percent = cfg->race_percent || race_percent_opt;
    port_set_race_refreshes(cfg->race_refreshes);
    /* the split race's QoL: the file's split_smooth, or --split-smooth over it (the debug report's
       header records the value in effect) */
    if (split_smooth_opt) {
        cfg->split_smooth = true;
    }
    port_set_split_smooth(cfg->split_smooth);
    if (internal_scale_opt != 0) {
        cfg->internal_scale = internal_scale_opt;
    }
    /* EXPERIMENTAL: the file's race_60, or --race-60 over it (recorded in the debug report too) */
    if (race_60_opt) {
        cfg->race_60 = true;
    }
    port_set_race_60(cfg->race_60);
    if (renderer_opt >= 0) {
        cfg->renderer = renderer_opt;
    }
    if (picture_filter_opt >= 0) {
        cfg->picture_filter = picture_filter_opt;
    }
    if (crt_curvature_opt) {
        cfg->crt_curvature = true;
    }
    if (slang_preset_opt != NULL) {
        SDL_strlcpy(cfg->slang_preset, slang_preset_opt, sizeof cfg->slang_preset);
    }
    if (shop_unlock_opt) {
        cfg->cheat_shop_unlock = true;
    }
    if (race_3d_opt >= 0) {
        cfg->race_3d = race_3d_opt != 0;
    }
    if (race_3d_camera_opt >= 0) {
        cfg->race_3d_camera = race_3d_camera_opt;
    }

    if (gpu_road_check != 0 || race_3d_check != 0) {
        cfg->renderer = RENDERER_GPU;  /* the check needs the GPU renderer, in a hidden window */
    }
    if (race_3d_check != 0 && race_3d_opt < 0) {
        cfg->race_3d = true;  /* the check draws in 3D unless --race-3d off asks otherwise */
    }
    const bool hidden_check = gpu_road_check != 0 || race_3d_check != 0;
    if (menu_capture_dir != NULL || hidden_check) {
        SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");  /* a developer's capture never plays sound */
    }
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
        start_failed("SDL_Init", !frames_given && !hidden_check);
        rom_free(rom_data);
        if (gpu_road_check != 0) {
            printf("gpu road check: no video here; skipped\n");
            return 77;
        }
        if (race_3d_check != 0) {
            printf("race 3d check: no video here; skipped\n");
            return 77;
        }
        return 1;
    }

    SDL_Window* window = SDL_CreateWindow(
        "Top Gear 3000", 256 * cfg->window_scale, 224 * cfg->window_scale,
        SDL_WINDOW_RESIZABLE | (cfg->fullscreen ? SDL_WINDOW_FULLSCREEN : 0)
            | (menu_capture_dir != NULL || hidden_check ? SDL_WINDOW_HIDDEN : 0));  /* a developer's capture: never shown */
    if (window == NULL) {
        start_failed("SDL_CreateWindow", !frames_given && !hidden_check);
        if (hidden_check) {
            printf("%s check: no window here; skipped\n", gpu_road_check != 0 ? "gpu road" : "race 3d");
            SDL_Quit();
            rom_free(rom_data);
            return 77;
        }
        SDL_Quit();
        rom_free(rom_data);
        return 1;
    }
    {   /* the port's own icon (port/res/, original art; the Windows program file has it too) */
        SDL_Surface* icon = SDL_CreateSurfaceFrom(WINDOW_ICON_W, WINDOW_ICON_H, SDL_PIXELFORMAT_RGBA32,
                                                  (void*)window_icon_rgba, WINDOW_ICON_W * 4);
        if (icon != NULL) {
            SDL_SetWindowIcon(window, icon);
            SDL_DestroySurface(icon);
        }
    }

    /* Tests and headless runs draw with SDL's software renderer: no graphics driver is loaded
       (several runs at once each starting the GPU's driver crashed inside it now and then:
       docs/DECISIONS.md, "A crash's last words"). A player's window takes SDL's GPU renderer
       with the filters as shaders ([game] renderer auto or gpu, gpu_present.c), else, or on any
       failure there, SDL's default (classic). */
    const char* early_driver = SDL_GetCurrentVideoDriver();
    const bool no_gpu = getenv("TG3000_HEADLESS") != NULL
                        || (early_driver != NULL && SDL_strcasecmp(early_driver, "dummy") == 0);
    SDL_Renderer* renderer = no_gpu ? NULL : gpu_present_create(window, cfg->renderer);
    if (renderer == NULL) {
        renderer = SDL_CreateRenderer(window, no_gpu ? "software" : NULL);
    }
    if (renderer == NULL) {
        start_failed("SDL_CreateRenderer", !frames_given && !hidden_check);
        SDL_DestroyWindow(window);
        SDL_Quit();
        rom_free(rom_data);
        return 1;
    }

    gpu_present_note_renderer(renderer);
    SDL_SetRenderLogicalPresentation(renderer, 256, 224, SDL_LOGICAL_PRESENTATION_INTEGER_SCALE);
    if (gpu_road_check != 0) {
        /* no GPU renderer here (a machine without one, a headless run): nothing to check */
        if (no_gpu || !gpu_road_ready(renderer)) {
            const bool gpu = !no_gpu && strncmp(gpu_present_in_use(), SDL_GPU_RENDERER, strlen(SDL_GPU_RENDERER)) == 0;
            printf("gpu road check: renderer %s, %s\n", gpu_present_in_use(),
                   gpu ? "the road shader did not start" : "no GPU renderer here; skipped");
            SDL_DestroyRenderer(renderer);
            SDL_DestroyWindow(window);
            SDL_Quit();
            rom_free(rom_data);
            return gpu ? 1 : 77;
        }
        printf("gpu road check: renderer %s\n", gpu_present_in_use());
    }
    if (race_3d_check != 0) {
        /* no GPU renderer here: skipped; a GPU renderer whose 3D pipelines did not start: a failure */
        if (no_gpu || !gpu_race3d_ready(renderer)) {
            const bool gpu = !no_gpu && strncmp(gpu_present_in_use(), SDL_GPU_RENDERER, strlen(SDL_GPU_RENDERER)) == 0;
            printf("race 3d check: renderer %s, %s\n", gpu_present_in_use(),
                   gpu ? "the 3D renderer did not start" : "no GPU renderer here; skipped");
            SDL_DestroyRenderer(renderer);
            SDL_DestroyWindow(window);
            SDL_Quit();
            rom_free(rom_data);
            return gpu ? 1 : 77;
        }
        printf("race 3d check: renderer %s\n", gpu_present_in_use());
    }

    /* The in-game menu (F10, overlay.cpp): for a player only. Never in tests or replays
       (--frames, --movie) nor without a real window (TG3000_HEADLESS, the dummy video driver):
       there it is not even started. */
    const char* video_driver = SDL_GetCurrentVideoDriver();
    if (((!frames_given && movie_path == NULL) || menu_capture_dir != NULL) && getenv("TG3000_HEADLESS") == NULL
        && (video_driver == NULL || SDL_strcasecmp(video_driver, "dummy") != 0)
        && !overlay_init(window, renderer)) {
        fprintf(stderr, "the in-game menu could not start; the game runs without it\n");
    }
    /* A RetroArch shader preset ([game] slang_preset, --slang-preset): drawn over the finished
       picture by librashader on a hidden GL context of its own (slang_present.c). A player's
       window only; a missing library or a bad preset says why once and the game goes on. */
    if (cfg->slang_preset[0] != '\0'
        && (frames_given || movie_path != NULL || hidden_check
            || getenv("TG3000_HEADLESS") != NULL || (video_driver != NULL && SDL_strcasecmp(video_driver, "dummy") == 0))) {
        fprintf(stderr, "shader preset: %s (only a player's window draws it)\n", cfg->slang_preset);
    } else if (cfg->slang_preset[0] != '\0' && !slang_present_load(cfg->slang_preset)) {
        fprintf(stderr, "the game's own filters draw; see above\n");
        overlay_preset_failed();
    }
    if (menu_capture_dir != NULL) {
        if (menu_capture_w > 0 && menu_capture_h > 0) {
            SDL_SetWindowSize(window, menu_capture_w, menu_capture_h);
        }
        overlay_capture_start(menu_capture_dir, menu_capture_frame);
        printf("menu capture: renderer %s\n", gpu_present_in_use());
    }

    /* Sound: the device only outside headless runs (tests); the test outputs on request. */
    if (getenv("TG3000_HEADLESS") == NULL) {
        mixer_open_device();
    }
    if (sound_wav_path != NULL) {
        mixer_open_wav(sound_wav_path);
    }
    if (sound_events_path != NULL) {
        sequencer_open_events(sound_events_path);
    }

    port_set_test_options(press_frame, expect_return);
    port_set_fast(fast);
    port_set_shot(shot_frame, shot_path);
    port_set_shots(shots_first, shots_last, shots_every, shots_dir);
    if (movie_path != NULL) {
        port_set_movie(movie_path, movie_offset);
        for (int k = 0; k < movie_offset_from_count; ++k) {
            port_set_movie_offset_from(movie_offset_from_frame[k], movie_offset_from_value[k]);
        }
    }
    if (wram_out_path != NULL) {
        port_set_wram_out(wram_out_frame, wram_out_path);
    }
    if (compare_path != NULL) {
        port_set_compare(compare_frame, compare_path);
    }
    if (debug_report && !port_report_start(argc, argv)) {
        fprintf(stderr, "--debug-report: cannot create the reports folder next to the program\n");
    }
    int rc = port_run(renderer, screen, frame_limit);

    overlay_shutdown();
    slang_present_shutdown();
    gpu_present_shutdown();
    present_filter_shutdown();
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    rom_free(rom_data);
    return rc;
}
