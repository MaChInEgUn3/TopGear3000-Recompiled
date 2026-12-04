// SPDX-License-Identifier: GPL-3.0-or-later

#include <SDL3/SDL.h>

#include "platform.h"
#include "port.h"
#include "settings.h"

static SDL_Gamepad* g_gamepad1 = NULL;
static SDL_Gamepad* g_gamepad2 = NULL;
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

void port_input_event(const SDL_Event* event) {
    if (event->type == SDL_EVENT_GAMEPAD_ADDED) {
        if (g_gamepad1 == NULL) {
            g_gamepad1 = SDL_OpenGamepad(event->gdevice.which);
        } else if (g_gamepad2 == NULL) {
            g_gamepad2 = SDL_OpenGamepad(event->gdevice.which);
        }
    } else if (event->type == SDL_EVENT_GAMEPAD_REMOVED) {
        if (g_gamepad1 != NULL && SDL_GetGamepadID(g_gamepad1) == event->gdevice.which) {
            SDL_CloseGamepad(g_gamepad1);
            g_gamepad1 = NULL;
        } else if (g_gamepad2 != NULL && SDL_GetGamepadID(g_gamepad2) == event->gdevice.which) {
            SDL_CloseGamepad(g_gamepad2);
            g_gamepad2 = NULL;
        }
    }
}

static uint16_t read_sdl_gamepad(SDL_Gamepad* gp) {
    if (gp == NULL) {
        return 0;
    }
    /* The buttons as the settings map them (settings.c; the defaults are the port's first
       mapping); the left stick is always the d-pad too. */
    const port_settings* cfg = settings_current();
    uint16_t bits = 0;
    for (int i = 0; i < SETTINGS_BUTTONS; ++i) {
        if (SDL_GetGamepadButton(gp, cfg->pad[i])) {
            bits |= settings_buttons[i].bit;
        }
    }

    const Sint16 deadzone = 16384;
    Sint16 lx = SDL_GetGamepadAxis(gp, SDL_GAMEPAD_AXIS_LEFTX);
    Sint16 ly = SDL_GetGamepadAxis(gp, SDL_GAMEPAD_AXIS_LEFTY);
    if (lx < -deadzone) bits |= 0x0200u;
    if (lx > deadzone) bits |= 0x0100u;
    if (ly < -deadzone) bits |= 0x0800u;
    if (ly > deadzone) bits |= 0x0400u;
    return bits;
}

/* Controller 1's buttons from the keyboard and the first controller (no test buttons). */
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

    bits |= read_sdl_gamepad(g_gamepad1);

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
        g_hide2 = read_sdl_gamepad(g_gamepad2);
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
    return gate(read_sdl_gamepad(g_gamepad2), &g_hide2);
}

uint16_t port_input_pad2_now(bool* present) {
    *present = (g_gamepad2 != NULL) || g_pad2_force_present;
    return *present ? (uint16_t)(player_pad2() | g_test_mask2) : 0u;
}

bool input_port1_data(void) {
    return true;
}

void input_multitap_pair(int pair, uint16_t* d0, uint16_t* d1, uint8_t* tail) {
    bool pad2_present = (g_gamepad2 != NULL) || g_pad2_force_present;
    if (!pad2_present) {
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
