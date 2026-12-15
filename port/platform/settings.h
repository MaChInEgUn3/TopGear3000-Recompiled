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
    const char* name;  /* the key in [keys], [pad], [pad_alt], [pad2] ... [pad4_alt] */
    uint16_t bit;      /* the button's bit in the controller word ($8000 B ... $0010 R) */
} settings_button;

extern const settings_button settings_buttons[SETTINGS_BUTTONS];

/* The players a controller can play as: [pad]/[pad_alt] player 1, [pad2]/[pad2_alt] player 2,
   [pad3]/[pad3_alt] and [pad4]/[pad4_alt] players 3 and 4 (a multitap in port 2, input.c; they
   have no keyboard). */
#define SETTINGS_PLAYERS 4

/* A controller input a binding names: an SDL_GamepadButton (0 up), a stick direction or a
   trigger (PAD_*), or PAD_NONE. */
typedef int pad_input;
#define PAD_NONE (-1)
/* A stick direction is on past half the stick's travel (16384), a trigger past a third of its
   (10923); either goes off again below 80% of that (input.c). "-" is left or up. */
enum {
    PAD_AXIS_FIRST = 0x100,
    PAD_LEFTX_MINUS = PAD_AXIS_FIRST, /* leftx- */
    PAD_LEFTX_PLUS,                   /* leftx+ */
    PAD_LEFTY_MINUS,                  /* lefty- */
    PAD_LEFTY_PLUS,                   /* lefty+ */
    PAD_RIGHTX_MINUS,                 /* rightx- */
    PAD_RIGHTX_PLUS,                  /* rightx+ */
    PAD_RIGHTY_MINUS,                 /* righty- */
    PAD_RIGHTY_PLUS,                  /* righty+ */
    PAD_LEFT_TRIGGER,                 /* lefttrigger */
    PAD_RIGHT_TRIGGER,                /* righttrigger */
    PAD_AXIS_END
};
/* The ini's name for an input: SDL's button names ("a", "dpup", "start"...), "leftx-" ...
   "righty+", "lefttrigger", "righttrigger", "none" ("none" for anything else too). */
const char* settings_pad_input_name(pad_input in);
/* The input a name gives (any case); false when unknown. */
bool settings_pad_input_parse(const char* name, pad_input* out);

/* [players] controller1 ... controller4: "auto", "none", or "<SDL GUID string> <name>". */
#define SETTINGS_CONTROLLER_NAME_MAX 96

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
    char slang_preset[512]; /* [game] slang_preset: a RetroArch shader preset (.slangp) drawn over the picture by librashader (slang_present.h); empty: off */
    int speed_units;     /* [game] speed_units: speed_units.h's SPEED_UNITS_* (game, kph, mph) */
    bool race_3d;        /* [video] race_3d: EXPERIMENTAL, the one-player race drawn as a 3D scene (gpu_race3d.h); on|off */
    int race_3d_camera;  /* [video] race_3d_camera: gpu_race3d.h's RACE3D_CAMERA_* (chase, low, high, game) */
    int music_volume;    /* [sound] music: 0 to 100 (%), the songs */
    int effects_volume;  /* [sound] effects: 0 to 100 (%), the sound effects and the race's engine */
    bool mute_unfocused; /* [sound] mute_unfocused: silent while the window is not in front */
    bool very_hard_mod;  /* [game] very_hard_mod: a MOD: Very Hard, a fourth DIFFICULTY in the game's OPTIONS (very_hard_mod.h) */
    bool whiteout_mod;   /* [game] whiteout_mod: a MOD, not the original game: the unfinished item White out, sold and working (whiteout_mod.h) */
    bool race_top5;      /* [game] race_top5: the first five cars' names on the race's picture (race_info.h) */
    bool race_map5;      /* [game] race_map5: the first five cars on the race's map (race_info.h) */
    int menu_language;   /* [game] menu_language: menu_text.h's MENU_LANGUAGE_* (auto, en, pt): the menu's and the notices' texts */
    bool race_percent;   /* [game] race_percent: fuel and protection as percentages there */
    bool cheat_shop_unlock; /* [cheats] shop_unlock, as --cheat-shop-unlock: every shop list and item any championship offers, at its price (cheats.h) */
    SDL_Scancode keys[SETTINGS_BUTTONS];     /* [keys], by settings_buttons' order (player 1) */
    /* The controller bindings, by settings_buttons' order; a SNES button is held when its main
       or its alternate input is. */
    pad_input pad[SETTINGS_PLAYERS][SETTINGS_BUTTONS];     /* [pad] player 1, [pad2] ... [pad4]: the main binding */
    pad_input pad_alt[SETTINGS_PLAYERS][SETTINGS_BUTTONS]; /* [pad_alt], [pad2_alt] ... [pad4_alt]: the alternate binding */
    /* [players] controller1 ... controller4: "auto" (the first connected controller no other
       player has), "none", or a device: "<SDL GUID string> <name>" (input.c). A file without
       [pad3]/[pad4] (or their _alt) gives those players [pad]/[pad_alt], as one without [pad2]. */
    char controller[SETTINGS_PLAYERS][SETTINGS_CONTROLLER_NAME_MAX];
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
/* Tests: s written to `path` as tg3000.ini would be, then read back into out (from the defaults);
   the program's own tg3000.ini is not touched. False when the file cannot be written or read. */
bool settings_round_trip(const char* path, const port_settings* s, port_settings* out);

#endif
