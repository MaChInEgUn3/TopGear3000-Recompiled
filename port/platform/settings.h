// SPDX-License-Identifier: GPL-3.0-or-later

/* The settings file (settings.c): tg3000.ini next to the program, written with the defaults when
   missing. Command-line options override it; runs with --frames or --movie (tests, replays) do
   not read it (docs/DECISIONS.md, "Settings file and key remapping"). */

#ifndef TG3000_SETTINGS_H
#define TG3000_SETTINGS_H

#include <SDL3/SDL.h>
#include <stdbool.h>
#include <stdint.h>

/* The SNES controller's 12 buttons, in the file's order. */
#define SETTINGS_BUTTONS 12

typedef struct {
    const char* name;  /* the key in [keys] and [pad] */
    uint16_t bit;      /* the button's bit in the controller word ($8000 B ... $0010 R) */
} settings_button;

extern const settings_button settings_buttons[SETTINGS_BUTTONS];

typedef struct {
    bool split_smooth;   /* [game] split_smooth, as --split-smooth */
    int race_refreshes;  /* [game] race_refreshes, as --race-refreshes: 2 or 3 */
    bool race_60;        /* [game] race_60, as --race-60: EXPERIMENTAL, one refresh a race step */
    int window_scale;    /* [game] window_scale: the window is 256x224 times this */
    bool fullscreen;     /* [game] fullscreen */
    bool show_menu;      /* [game] show_menu: the in-game menu's bar above the picture (overlay.cpp) */
    bool bonus_helper;   /* [game] bonus_helper: the secret bonuses' state on the bar in a race */
    bool bonus_b_mod;    /* [game] bonus_b_mod: a MOD, not the original game: bonus B paid for a jump or warp at the line (bonus_mod.h) */
    char rom_path[512];  /* [game] rom: the cartridge file the player chose at the first start */
    int internal_scale;  /* [game] internal_scale: 1 (the original) to 8, the race's road and the Mode 7 screens drawn at more lines */
    int picture_filter;  /* [game] picture_filter: present_filter.h's PICTURE_* (sharp, smooth, scanlines, crt) */
    bool crt_curvature;  /* [game] crt_curvature: the CRT filter's glass bent (the GPU renderer's shader only) */
    int renderer;        /* [game] renderer: gpu_present.h's RENDERER_* (auto, gpu, classic), as --renderer; next start */
    int speed_units;     /* [game] speed_units: speed_units.h's SPEED_UNITS_* (game, kph, mph) */
    int music_volume;    /* [sound] music: 0 to 100 (%), the songs */
    int effects_volume;  /* [sound] effects: 0 to 100 (%), the sound effects and the race's engine */
    bool mute_unfocused; /* [sound] mute_unfocused: silent while the window is not in front */
    bool cheat_shop_unlock; /* [cheats] shop_unlock, as --cheat-shop-unlock: every shop list and item any championship offers, at its price (cheats.h) */
    SDL_Scancode keys[SETTINGS_BUTTONS];     /* [keys], by settings_buttons' order */
    SDL_GamepadButton pad[SETTINGS_BUTTONS]; /* [pad], by settings_buttons' order */
} port_settings;

/* The window scale's range ([game] window_scale). */
#define SETTINGS_WINDOW_SCALE_MAX 8

/* The settings in effect: the defaults until main changes them. */
port_settings* settings_current(void);
void settings_defaults(port_settings* s);
/* Read tg3000.ini next to the program into s (write it with the defaults when missing). A bad
   line is reported on stderr and keeps its default; nothing here stops the program. */
void settings_load_file(port_settings* s);
/* The settings as the file holds them (read by settings_load_file, before the command line
   changes the ones in effect; the defaults when it was not read): what the in-game menu edits
   and saves, so an option given on the command line never ends up in the file. */
port_settings* settings_file(void);
/* Write s to tg3000.ini next to the program, the whole file (the same layout and comments as the
   defaults'; lines a player added by hand are not kept). False when it cannot be written. */
bool settings_save_file(const port_settings* s);

#endif
