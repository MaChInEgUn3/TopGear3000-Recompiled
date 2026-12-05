// SPDX-License-Identifier: GPL-3.0-or-later

#include <SDL3/SDL.h>

#include <string.h>

#include "platform.h"
#include "port.h"
#include "settings.h"

/* The controllers: every one that is connected is open, in connection order (up to PADS_MAX;
   more are not opened). Which of them plays as player 1 and 2 follows [players] (settings.h):
   a player keeps the controller it has while it stays connected and still fits its setting;
   explicit device choices are resolved first, then "auto" (the first connected controller no
   player has, players in order). With the defaults that is the port's first behaviour: player 1
   the first controller (and the keyboard), player 2 the second. */
#define PADS_MAX 8

typedef struct {
    SDL_Gamepad* gp;
    SDL_JoystickID id;
    char guid[33];  /* SDL_GUIDToString's 32 hex digits */
} pad_slot;

static pad_slot g_pads[PADS_MAX];
static int g_pad_count = 0;
static SDL_JoystickID g_player_id[SETTINGS_PLAYERS];  /* 0: no controller */
/* The stick directions' and triggers' state per player (the hysteresis), from PAD_AXIS_FIRST. */
static bool g_axis_on[SETTINGS_PLAYERS][PAD_AXIS_END - PAD_AXIS_FIRST];

static uint16_t g_test_mask = 0;
static uint16_t g_test_mask2 = 0;       /* controller 2's buttons from a test movie */
static bool g_pad2_force_present = false;
/* The in-game menu (overlay.cpp): while it is open the game sees no button of the keyboard or
   the controllers; after it closes, the buttons still held then stay hidden from the game until
   they are released (the Return that chose a menu item is not a Start); after Alt+Enter, the
   buttons bound to that Return. */
static bool g_blocked = false;
static uint16_t g_hide1 = 0;
static uint16_t g_hide2 = 0;
/* Typing a password in (password_typer.c): while it types, controller 1 is its buttons alone and
   the player's are hidden from the game; after it, the buttons still held stay hidden until they
   are released, as after the menu. */
static bool g_typer = false;
static uint16_t g_typer_mask = 0;

void port_input_set_test_mask2(uint16_t mask) {
    g_test_mask2 = mask;
}

void port_input_set_test_mask(uint16_t mask) {
    g_test_mask = mask;
}

void port_input_set_pad2_present(bool present) {
    g_pad2_force_present = present;
}

static int find_pad(SDL_JoystickID id) {
    if (id == 0) {
        return -1;
    }
    for (int i = 0; i < g_pad_count; ++i) {
        if (g_pads[i].id == id) {
            return i;
        }
    }
    return -1;
}

void port_input_event(const SDL_Event* event) {
    if (event->type == SDL_EVENT_GAMEPAD_ADDED) {
        const SDL_JoystickID id = event->gdevice.which;
        if (find_pad(id) >= 0 || g_pad_count == PADS_MAX) {
            return;
        }
        SDL_Gamepad* gp = SDL_OpenGamepad(id);
        if (gp == NULL) {
            return;
        }
        pad_slot* slot = &g_pads[g_pad_count++];
        slot->gp = gp;
        slot->id = id;
        SDL_GUIDToString(SDL_GetGamepadGUIDForID(id), slot->guid, (int)sizeof slot->guid);
    } else if (event->type == SDL_EVENT_GAMEPAD_REMOVED) {
        const int i = find_pad(event->gdevice.which);
        if (i < 0) {
            return;
        }
        SDL_CloseGamepad(g_pads[i].gp);
        memmove(&g_pads[i], &g_pads[i + 1], (size_t)(g_pad_count - i - 1) * sizeof g_pads[0]);
        --g_pad_count;
    }
}

enum choice { CHOICE_AUTO, CHOICE_NONE, CHOICE_DEVICE };

static enum choice choice_of(const char* c) {
    if (SDL_strcasecmp(c, "none") == 0) {
        return CHOICE_NONE;
    }
    if (c[0] == '\0' || SDL_strcasecmp(c, "auto") == 0) {
        return CHOICE_AUTO;
    }
    return CHOICE_DEVICE;
}

/* A device choice ("<GUID> <name>") names this controller: its first word is the GUID. */
static bool guid_matches(const char* choice, const char* guid) {
    const size_t n = strlen(guid);
    return n > 0 && SDL_strncasecmp(choice, guid, n) == 0 && (choice[n] == '\0' || choice[n] == ' ');
}

static bool held_by_other(int p, SDL_JoystickID id) {
    for (int q = 0; q < SETTINGS_PLAYERS; ++q) {
        if (q != p && g_player_id[q] == id) {
            return true;
        }
    }
    return false;
}

/* Which controller each player has now (cheap: done on every read). With no controller
   connected it changes nothing. */
static void resolve_players(void) {
    const port_settings* cfg = settings_current();
    enum choice choice[SETTINGS_PLAYERS];
    SDL_JoystickID before[SETTINGS_PLAYERS];
    for (int p = 0; p < SETTINGS_PLAYERS; ++p) {
        before[p] = g_player_id[p];
        choice[p] = choice_of(cfg->controller[p]);
        const int i = find_pad(g_player_id[p]);
        if (g_player_id[p] != 0 &&
            (i < 0 || choice[p] == CHOICE_NONE ||
             (choice[p] == CHOICE_DEVICE && !guid_matches(cfg->controller[p], g_pads[i].guid)))) {
            g_player_id[p] = 0;  /* gone, or no longer the one chosen */
        }
    }
    /* The device choices: the first matching controller the other player does not hold, else
       one an "auto" player holds (it picks again below). */
    for (int p = 0; p < SETTINGS_PLAYERS; ++p) {
        if (choice[p] != CHOICE_DEVICE || g_player_id[p] != 0) {
            continue;
        }
        int taken = -1;
        for (int i = 0; i < g_pad_count && g_player_id[p] == 0; ++i) {
            if (!guid_matches(cfg->controller[p], g_pads[i].guid)) {
                continue;
            }
            if (!held_by_other(p, g_pads[i].id)) {
                g_player_id[p] = g_pads[i].id;
            } else if (taken < 0) {
                taken = i;
            }
        }
        if (g_player_id[p] == 0 && taken >= 0) {
            for (int q = 0; q < SETTINGS_PLAYERS; ++q) {
                if (q != p && g_player_id[q] == g_pads[taken].id && choice[q] == CHOICE_AUTO) {
                    g_player_id[q] = 0;
                    g_player_id[p] = g_pads[taken].id;
                }
            }
        }
    }
    /* "auto": the first connected controller no player has. */
    for (int p = 0; p < SETTINGS_PLAYERS; ++p) {
        if (choice[p] != CHOICE_AUTO || g_player_id[p] != 0) {
            continue;
        }
        for (int i = 0; i < g_pad_count; ++i) {
            if (!held_by_other(p, g_pads[i].id)) {
                g_player_id[p] = g_pads[i].id;
                break;
            }
        }
    }
    for (int p = 0; p < SETTINGS_PLAYERS; ++p) {
        if (g_player_id[p] != before[p]) {
            memset(g_axis_on[p], 0, sizeof g_axis_on[p]);
        }
    }
}

static SDL_Gamepad* player_gamepad(int p) {
    resolve_players();
    const int i = find_pad(g_player_id[p]);
    return i >= 0 ? g_pads[i].gp : NULL;
}

/* The PAD_* inputs: the axis, which way (+1, -1) and the 'on' threshold: half the stick's
   travel (the port's first dead zone), a third of the trigger's. */
static const struct {
    SDL_GamepadAxis axis;
    int sign;
    int on;
} k_axis_inputs[PAD_AXIS_END - PAD_AXIS_FIRST] = {
    {SDL_GAMEPAD_AXIS_LEFTX, -1, 16384},        {SDL_GAMEPAD_AXIS_LEFTX, 1, 16384},
    {SDL_GAMEPAD_AXIS_LEFTY, -1, 16384},        {SDL_GAMEPAD_AXIS_LEFTY, 1, 16384},
    {SDL_GAMEPAD_AXIS_RIGHTX, -1, 16384},       {SDL_GAMEPAD_AXIS_RIGHTX, 1, 16384},
    {SDL_GAMEPAD_AXIS_RIGHTY, -1, 16384},       {SDL_GAMEPAD_AXIS_RIGHTY, 1, 16384},
    {SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 1, 10923},  {SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 1, 10923},
};

/* Whether an input is held. A stick direction or a trigger is on past its threshold; with `on`
   (the player's state for it) it stays on until below 80% of that, so a stick resting near the
   edge does not flicker. */
static bool input_held(SDL_Gamepad* gp, pad_input in, bool* on) {
    if (in >= 0 && in < SDL_GAMEPAD_BUTTON_COUNT) {
        return SDL_GetGamepadButton(gp, (SDL_GamepadButton)in);
    }
    if (in < PAD_AXIS_FIRST || in >= PAD_AXIS_END) {
        return false;
    }
    const int k = in - PAD_AXIS_FIRST;
    const int value = k_axis_inputs[k].sign * (int)SDL_GetGamepadAxis(gp, k_axis_inputs[k].axis);
    const int threshold = k_axis_inputs[k].on;
    if (on == NULL) {
        return value > threshold;
    }
    on[k] = value > threshold || (on[k] && value * 5 >= threshold * 4);
    return on[k];
}

/* A player's buttons from its controller, as the settings map them (settings.c: the defaults
   are the port's first mapping, the left stick as the d-pad in the alternate one). */
static uint16_t read_player_gamepad(int p) {
    SDL_Gamepad* gp = player_gamepad(p);
    if (gp == NULL) {
        return 0;
    }
    const port_settings* cfg = settings_current();
    uint16_t bits = 0;
    for (int i = 0; i < SETTINGS_BUTTONS; ++i) {
        /* both read, so every stick direction's state stays current */
        const bool main_held = input_held(gp, cfg->pad[p][i], g_axis_on[p]);
        const bool alt_held = input_held(gp, cfg->pad_alt[p][i], g_axis_on[p]);
        if (main_held || alt_held) {
            bits |= settings_buttons[i].bit;
        }
    }
    return bits;
}

/* Controller 1's buttons from the keyboard and player 1's controller (no test buttons). */
static uint16_t player_pad1(void) {
    uint16_t bits = 0;

    int numkeys = 0;
    const bool* keys = SDL_GetKeyboardState(&numkeys);
    if (keys != NULL) {
        const port_settings* cfg = settings_current();
        for (int i = 0; i < SETTINGS_BUTTONS; ++i) {
            if ((int)cfg->keys[i] < numkeys && keys[cfg->keys[i]]) {
                bits |= settings_buttons[i].bit;
            }
        }
    }

    bits |= read_player_gamepad(0);

    return bits;
}

/* The player's buttons as the game may see them: none while blocked; the hidden ones until they
   are released. */
static uint16_t gate(uint16_t bits, uint16_t* hide) {
    if (g_blocked || g_typer) {
        return 0;
    }
    *hide &= bits;
    return (uint16_t)(bits & ~*hide);
}

void port_input_set_blocked(bool blocked) {
    if (g_blocked && !blocked) {  /* closing: what is held now stays hidden until released */
        g_hide1 = player_pad1();
        g_hide2 = read_player_gamepad(1);
    }
    g_blocked = blocked;
}

void port_input_hide_key(SDL_Scancode key) {
    int numkeys = 0;
    const bool* keys = SDL_GetKeyboardState(&numkeys);
    if (keys == NULL || (int)key < 0 || (int)key >= numkeys || !keys[key]) {
        return;
    }
    const port_settings* cfg = settings_current();
    for (int i = 0; i < SETTINGS_BUTTONS; ++i) {
        if (cfg->keys[i] == key) {
            g_hide1 |= settings_buttons[i].bit;
        }
    }
}

void port_input_set_typer(bool active, uint16_t mask) {
    if (g_typer && !active) {  /* done: what is held now stays hidden until released */
        g_hide1 = player_pad1();
        g_hide2 = read_sdl_gamepad(g_gamepad2);
    }
    g_typer = active;
    g_typer_mask = active ? mask : 0u;
}

uint16_t input_pad1(void) {
    if (g_typer) {
        return g_typer_mask;
    }
    return (uint16_t)(g_test_mask | gate(player_pad1(), &g_hide1));
}

static uint16_t player_pad2(void) {
    return gate(read_player_gamepad(1), &g_hide2);
}

/* Player 2 is plugged in: it has a controller (or a test says so). */
static bool pad2_present(void) {
    return player_gamepad(1) != NULL || g_pad2_force_present;
}

uint16_t port_input_pad2_now(bool* present) {
    *present = pad2_present();
    return *present ? (uint16_t)(player_pad2() | g_test_mask2) : 0u;
}

bool input_port1_data(void) {
    return true;
}

void input_multitap_pair(int pair, uint16_t* d0, uint16_t* d1, uint8_t* tail) {
    if (!pad2_present()) {
        *d0 = 0;
        *d1 = 0;
        *tail = 0;
        return;
    }
    if (pair == 0) {
        *d0 = (uint16_t)(player_pad2() | g_test_mask2);
        *d1 = 0;
        *tail = 1;
    } else {
        *d0 = 0xFFFFu;
        *d1 = 0;
        *tail = 0;
    }
}

int port_input_pad_count(void) {
    return g_pad_count;
}

SDL_JoystickID port_input_pad_id(int i) {
    return i >= 0 && i < g_pad_count ? g_pads[i].id : 0;
}

const char* port_input_pad_name(int i) {
    if (i < 0 || i >= g_pad_count) {
        return "";
    }
    const char* name = SDL_GetGamepadName(g_pads[i].gp);
    return name != NULL ? name : "";
}

void port_input_pad_guid(int i, char* out, size_t n) {
    if (n == 0) {
        return;
    }
    SDL_strlcpy(out, i >= 0 && i < g_pad_count ? g_pads[i].guid : "", n);
}

int port_input_player_pad_index(int player) {
    if (player < 0 || player >= SETTINGS_PLAYERS) {
        return -1;
    }
    resolve_players();
    return find_pad(g_player_id[player]);
}

bool port_input_pad_input_down(int i, pad_input in) {
    if (i < 0 || i >= g_pad_count) {
        return false;
    }
    return input_held(g_pads[i].gp, in, NULL);
}
