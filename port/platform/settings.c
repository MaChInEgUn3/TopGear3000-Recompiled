// SPDX-License-Identifier: GPL-3.0-or-later

/* The settings file, tg3000.ini next to the program (settings.h). A small INI reader:
   - "[section]" lines, "key = value" lines (split at the first '='), whole-line comments
     starting with ';' or '#', blank lines; spaces around keys and values are dropped;
   - key names in [keys] are SDL's key names, which may hold spaces ("Right Shift") or
     punctuation, so a value is everything after the '=' (no comments after a value).
   A line it does not understand is reported (file name and line number) and changes nothing. */

#include "file_utf8.h"
#include "settings.h"
#include "gpu_present.h"
#include "present_filter.h"
#include "speed_units.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SETTINGS_FILE "tg3000.ini"

const settings_button settings_buttons[SETTINGS_BUTTONS] = {
    {"up", 0x0800u},   {"down", 0x0400u}, {"left", 0x0200u},  {"right", 0x0100u},
    {"a", 0x0080u},    {"b", 0x8000u},    {"x", 0x0040u},     {"y", 0x4000u},
    {"l", 0x0020u},    {"r", 0x0010u},    {"start", 0x1000u}, {"select", 0x2000u},
};

/* The mapping the port always had (by settings_buttons' order). */
static const SDL_Scancode k_default_keys[SETTINGS_BUTTONS] = {
    SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT,
    SDL_SCANCODE_X,  SDL_SCANCODE_Z,    SDL_SCANCODE_S,    SDL_SCANCODE_A,
    SDL_SCANCODE_Q,  SDL_SCANCODE_W,    SDL_SCANCODE_RETURN, SDL_SCANCODE_RSHIFT,
};
static const SDL_GamepadButton k_default_pad[SETTINGS_BUTTONS] = {
    SDL_GAMEPAD_BUTTON_DPAD_UP,       SDL_GAMEPAD_BUTTON_DPAD_DOWN,
    SDL_GAMEPAD_BUTTON_DPAD_LEFT,     SDL_GAMEPAD_BUTTON_DPAD_RIGHT,
    SDL_GAMEPAD_BUTTON_EAST,          SDL_GAMEPAD_BUTTON_SOUTH,
    SDL_GAMEPAD_BUTTON_NORTH,         SDL_GAMEPAD_BUTTON_WEST,
    SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER,
    SDL_GAMEPAD_BUTTON_START,         SDL_GAMEPAD_BUTTON_BACK,
};

void settings_defaults(port_settings* s) {
    s->split_smooth = false;
    s->race_refreshes = 2;
    s->race_60 = false;
    s->window_scale = 3;
    s->fullscreen = false;
    s->show_menu = true;
    s->bonus_helper = true;
    s->bonus_b_mod = false;
    s->picture_filter = PICTURE_SHARP;
    s->crt_curvature = false;
    s->renderer = RENDERER_AUTO;
    s->internal_scale = 1;
    s->speed_units = SPEED_UNITS_GAME;
    s->music_volume = 100;
    s->effects_volume = 100;
    s->mute_unfocused = false;
    s->cheat_shop_unlock = false;
    s->rom_path[0] = '\0';
    for (int i = 0; i < SETTINGS_BUTTONS; ++i) {
        s->keys[i] = k_default_keys[i];
        s->pad[i] = k_default_pad[i];
    }
}

port_settings* settings_current(void) {
    static port_settings current;
    static bool ready = false;
    if (!ready) {
        settings_defaults(&current);
        ready = true;
    }
    return &current;
}

static port_settings* file_copy(void) {
    static port_settings copy;
    static bool ready = false;
    if (!ready) {
        settings_defaults(&copy);
        ready = true;
    }
    return &copy;
}

port_settings* settings_file(void) {
    return file_copy();
}

static void file_path(char* path, size_t size) {
    const char* base = SDL_GetBasePath();
    snprintf(path, size, "%s%s", base != NULL ? base : "", SETTINGS_FILE);
}

/* The whole file for s (the defaults' file when s holds the defaults). */
static bool write_file(const char* path, const port_settings* s) {
    FILE* f = fopen_utf8(path, "w");
    if (f == NULL) {
        fprintf(stderr, "%s: cannot write the settings (%s)\n", SETTINGS_FILE, path);
        return false;
    }
    fprintf(f,
            "; Top Gear 3000 port settings. Written with the defaults when missing: delete this\n"
            "; file to get them back. Command-line options override it. Runs with --frames or\n"
            "; --movie (tests, replays) do not read it. The in-game menu (F10) rewrites it.\n"
            "\n"
            "[game]\n"
            "; true: the split race's halves are redrawn more often (as --split-smooth)\n"
            "split_smooth=%s\n"
            "; screen refreshes per race step, 2 or 3 (as --race-refreshes)\n"
            "race_refreshes=%d\n"
            "; EXPERIMENTAL: true runs the race one refresh a step, 60 pictures a second (as\n"
            "; --race-60; over race_refreshes; the split race as split_smooth)\n"
            "race_60=%s\n"
            "; the window is 256x224 times this (1 to %d)\n"
            "window_scale=%d\n"
            "fullscreen=%s\n"
            "; true: the menu bar above the picture (F10 hides and shows it)\n"
            "show_menu=%s\n"
            "; true: in a race, the menu bar shows the secret bonuses still to win\n"
            "bonus_helper=%s\n"
            "; true: a MOD (not in the original game): the unused secret bonus B (50000) paid\n"
            "; when the last lap's line is crossed with a JUMP or a WARP active\n"
            "bonus_b_mod=%s\n"
            "; how the picture is shown with the menu running: sharp (the original), smooth,\n"
            "; scanlines or crt\n"
            "picture_filter=%s\n"
            "; true: the crt filter's glass bent like a tube (with the GPU renderer)\n"
            "crt_curvature=%s\n"
            "; what draws the window: auto (SDL's GPU renderer if it starts, else classic),\n"
            "; gpu (the same, asked outright) or classic (SDL's default renderer); as\n"
            "; --renderer, at the next start\n"
            "renderer=%s\n"
            "; 1 (the original) to 8: the race's road and the Mode 7 screens (title,\n"
            "; intro, ticker) drawn at that many times the lines (up to the window's own scale)\n"
            "internal_scale=%d\n"
            "; the speed in a race, both players: game (each player's own SPEED choice, the\n"
            "; original), kph or mph\n"
            "speed_units=%s\n"
            "; the cartridge file chosen at the first start (empty: input/TG3000.sfc or TG3000.sfc)\n"
            "rom=%s\n"
            "\n"
            "[sound]\n"
            "; the music's and the sound effects' volume, 0 to 100 (%%); effects include the engine\n"
            "music=%d\n"
            "effects=%d\n"
            "; true: no sound while the window is not in front\n"
            "mute_unfocused=%s\n"
            "\n"
            "[cheats]\n"
            "; true: the shop offers from the start every part and upgrade a championship\n"
            "; ever opens, at their prices (as --cheat-shop-unlock); your progress is unchanged\n"
            "shop_unlock=%s\n"
            "\n"
            "[keys]\n"
            "; the keyboard key for each SNES button, by SDL's key name\n",
            s->split_smooth ? "true" : "false", s->race_refreshes, s->race_60 ? "true" : "false",
            SETTINGS_WINDOW_SCALE_MAX,
            s->window_scale, s->fullscreen ? "true" : "false", s->show_menu ? "true" : "false",
            s->bonus_helper ? "true" : "false", s->bonus_b_mod ? "true" : "false",
            present_filter_names[s->picture_filter],
            s->crt_curvature ? "true" : "false", gpu_present_renderer_names[s->renderer], s->internal_scale,
            speed_units_names[s->speed_units], s->rom_path, s->music_volume, s->effects_volume,
            s->mute_unfocused ? "true" : "false", s->cheat_shop_unlock ? "true" : "false");
    for (int i = 0; i < SETTINGS_BUTTONS; ++i) {
        fprintf(f, "%s=%s\n", settings_buttons[i].name, SDL_GetScancodeName(s->keys[i]));
    }
    fprintf(f,
            "\n"
            "[pad]\n"
            "; the controller button for each SNES button, by SDL's button name. SDL names the\n"
            "; face buttons by their place on an Xbox controller: a = bottom, b = right,\n"
            "; x = left, y = top. The SNES B is the bottom one, so the default is b=a.\n"
            "; The left stick always works as the d-pad too.\n");
    for (int i = 0; i < SETTINGS_BUTTONS; ++i) {
        fprintf(f, "%s=%s\n", settings_buttons[i].name, SDL_GetGamepadStringForButton(s->pad[i]));
    }
    const bool ok = ferror(f) == 0;
    return fclose(f) == 0 && ok;
}

bool settings_save_file(const port_settings* s) {
    char path[1024];
    file_path(path, sizeof path);
    return write_file(path, s);
}

static char* trim(char* s) {
    while (*s == ' ' || *s == '\t') {
        ++s;
    }
    char* end = s + strlen(s);
    while (end > s && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r' || end[-1] == '\n')) {
        --end;
    }
    *end = '\0';
    return s;
}

static bool parse_bool(const char* v, bool* out) {
    if (SDL_strcasecmp(v, "true") == 0 || strcmp(v, "1") == 0) {
        *out = true;
        return true;
    }
    if (SDL_strcasecmp(v, "false") == 0 || strcmp(v, "0") == 0) {
        *out = false;
        return true;
    }
    return false;
}

static bool parse_int(const char* v, int lo, int hi, int* out) {
    char* end = NULL;
    const long n = strtol(v, &end, 10);
    if (end == v || *end != '\0' || n < lo || n > hi) {
        return false;
    }
    *out = (int)n;
    return true;
}

static int button_index(const char* key) {
    for (int i = 0; i < SETTINGS_BUTTONS; ++i) {
        if (SDL_strcasecmp(key, settings_buttons[i].name) == 0) {
            return i;
        }
    }
    return -1;
}

enum section { SECTION_NONE, SECTION_GAME, SECTION_SOUND, SECTION_CHEATS, SECTION_KEYS, SECTION_PAD, SECTION_UNKNOWN };

static void warn(int line, const char* what, const char* key, const char* value) {
    fprintf(stderr, "%s line %d: %s \"%s\"", SETTINGS_FILE, line, what, key);
    if (value != NULL) {
        fprintf(stderr, " = \"%s\"; the default is kept\n", value);
    } else {
        fprintf(stderr, ", ignored\n");
    }
}

static void read_game(port_settings* s, int line, const char* key, const char* value) {
    bool ok;
    if (strcmp(key, "split_smooth") == 0) {
        ok = parse_bool(value, &s->split_smooth);
    } else if (strcmp(key, "race_60") == 0) {
        ok = parse_bool(value, &s->race_60);
    } else if (strcmp(key, "fullscreen") == 0) {
        ok = parse_bool(value, &s->fullscreen);
    } else if (strcmp(key, "show_menu") == 0) {
        ok = parse_bool(value, &s->show_menu);
    } else if (strcmp(key, "bonus_helper") == 0) {
        ok = parse_bool(value, &s->bonus_helper);
    } else if (strcmp(key, "bonus_b_mod") == 0) {
        ok = parse_bool(value, &s->bonus_b_mod);
    } else if (strcmp(key, "rom") == 0) {
        SDL_strlcpy(s->rom_path, value, sizeof s->rom_path);
        ok = true;
    } else if (strcmp(key, "internal_scale") == 0) {
        ok = parse_int(value, 1, 8, &s->internal_scale);
    } else if (strcmp(key, "picture_filter") == 0) {
        ok = false;
        for (int i = 0; i < PICTURE_FILTER_COUNT; ++i) {
            if (strcmp(value, present_filter_names[i]) == 0) {
                s->picture_filter = i;
                ok = true;
            }
        }
    } else if (strcmp(key, "crt_curvature") == 0) {
        ok = parse_bool(value, &s->crt_curvature);
    } else if (strcmp(key, "renderer") == 0) {
        ok = false;
        for (int i = 0; i < RENDERER_SETTING_COUNT; ++i) {
            if (strcmp(value, gpu_present_renderer_names[i]) == 0) {
                s->renderer = i;
                ok = true;
            }
        }
    } else if (strcmp(key, "speed_units") == 0) {
        ok = false;
        for (int i = 0; i < SPEED_UNITS_COUNT; ++i) {
            if (SDL_strcasecmp(value, speed_units_names[i]) == 0) {
                s->speed_units = i;
                ok = true;
            }
        }
    } else if (strcmp(key, "race_refreshes") == 0) {
        ok = parse_int(value, 2, 3, &s->race_refreshes);
    } else if (strcmp(key, "window_scale") == 0) {
        ok = parse_int(value, 1, SETTINGS_WINDOW_SCALE_MAX, &s->window_scale);
    } else {
        warn(line, "unknown setting", key, NULL);
        return;
    }
    if (!ok) {
        warn(line, "bad value for", key, value);
    }
}

static void read_sound(port_settings* s, int line, const char* key, const char* value) {
    bool ok;
    if (strcmp(key, "music") == 0) {
        ok = parse_int(value, 0, 100, &s->music_volume);
    } else if (strcmp(key, "effects") == 0) {
        ok = parse_int(value, 0, 100, &s->effects_volume);
    } else if (strcmp(key, "mute_unfocused") == 0) {
        ok = parse_bool(value, &s->mute_unfocused);
    } else {
        warn(line, "unknown setting", key, NULL);
        return;
    }
    if (!ok) {
        warn(line, "bad value for", key, value);
    }
}

static void read_cheats(port_settings* s, int line, const char* key, const char* value) {
    if (strcmp(key, "shop_unlock") != 0) {
        warn(line, "unknown setting", key, NULL);
        return;
    }
    if (!parse_bool(value, &s->cheat_shop_unlock)) {
        warn(line, "bad value for", key, value);
    }
}

void settings_load_file(port_settings* s) {
    char path[1024];
    file_path(path, sizeof path);

    FILE* f = fopen_utf8(path, "r");
    if (f == NULL) {
        port_settings d;
        settings_defaults(&d);
        write_file(path, &d);
        *file_copy() = *s;
        return;
    }
    enum section section = SECTION_NONE;
    char buf[512];
    int line = 0;
    while (fgets(buf, sizeof buf, f) != NULL) {
        ++line;
        if (strchr(buf, '\n') == NULL && !feof(f)) {  /* longer than buf: skip the rest */
            int c;
            while ((c = fgetc(f)) != EOF && c != '\n') {
            }
            fprintf(stderr, "%s line %d: line too long, ignored\n", SETTINGS_FILE, line);
            continue;
        }
        char* text = buf;
        if (line == 1 && (unsigned char)text[0] == 0xEF && (unsigned char)text[1] == 0xBB &&
            (unsigned char)text[2] == 0xBF) {
            text += 3;  /* a UTF-8 mark some editors add */
        }
        text = trim(text);
        if (text[0] == '\0' || text[0] == ';' || text[0] == '#') {
            continue;
        }
        if (text[0] == '[') {
            char* close = strchr(text, ']');
            if (close != NULL) {
                *close = '\0';
            }
            const char* name = trim(text + 1);
            section = SDL_strcasecmp(name, "game") == 0    ? SECTION_GAME
                      : SDL_strcasecmp(name, "sound") == 0 ? SECTION_SOUND
                      : SDL_strcasecmp(name, "cheats") == 0 ? SECTION_CHEATS
                      : SDL_strcasecmp(name, "keys") == 0  ? SECTION_KEYS
                      : SDL_strcasecmp(name, "pad") == 0  ? SECTION_PAD
                                                          : SECTION_UNKNOWN;
            if (close == NULL) {
                fprintf(stderr, "%s line %d: no ']' after \"[%s\", the lines below it are ignored\n",
                        SETTINGS_FILE, line, name);
                section = SECTION_UNKNOWN;
            } else if (section == SECTION_UNKNOWN) {
                fprintf(stderr, "%s line %d: unknown section [%s], its lines are ignored\n",
                        SETTINGS_FILE, line, name);
            }
            continue;
        }
        char* eq = strchr(text, '=');
        if (eq == NULL) {
            fprintf(stderr, "%s line %d: not \"key = value\", ignored\n", SETTINGS_FILE, line);
            continue;
        }
        *eq = '\0';
        const char* key = trim(text);
        const char* value = trim(eq + 1);
        if (section == SECTION_UNKNOWN) {
            continue;
        }
        if (section == SECTION_NONE) {
            fprintf(stderr, "%s line %d: \"%s\" is outside a [section], ignored\n",
                    SETTINGS_FILE, line, key);
            continue;
        }
        if (section == SECTION_GAME) {
            read_game(s, line, key, value);
            continue;
        }
        if (section == SECTION_SOUND) {
            read_sound(s, line, key, value);
            continue;
        }
        if (section == SECTION_CHEATS) {
            read_cheats(s, line, key, value);
            continue;
        }
        const int i = button_index(key);
        if (i < 0) {
            warn(line, "unknown button", key, NULL);
            continue;
        }
        if (section == SECTION_KEYS) {
            const SDL_Scancode sc = value[0] != '\0' ? SDL_GetScancodeFromName(value)
                                                     : SDL_SCANCODE_UNKNOWN;
            if (sc == SDL_SCANCODE_UNKNOWN) {
                warn(line, "unknown key name for", key, value);
            } else {
                s->keys[i] = sc;
            }
        } else {
            const SDL_GamepadButton b = SDL_GetGamepadButtonFromString(value);
            if (b == SDL_GAMEPAD_BUTTON_INVALID) {
                warn(line, "unknown controller button for", key, value);
            } else {
                s->pad[i] = b;
            }
        }
    }
    fclose(f);
    *file_copy() = *s;
}
