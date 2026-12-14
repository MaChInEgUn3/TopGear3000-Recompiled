// SPDX-License-Identifier: GPL-3.0-or-later

/* White out, a mod: see whiteout_mod.h. A saved module (port/platform/savestate_*.ld): an effect
   under way comes back with a save state; whether the mod is on does not (PORT_UNSAVED). */

#include "whiteout_mod.h"

#include <stdio.h>

#include "bonus_helper.h"
#include "port.h"
#include "race.h"
#include "savestate.h"
#include "tg3000.h"

enum {
    CARS = 20,
    CAR_SIZE = 0x35,
    ITEM = 4,             /* the race's item 4 */
    DAZZLE = 150,         /* refreshes: two and a half seconds */
    REACH = 48,           /* road segments ahead */
    SWERVE = 0x0400,      /* sideways speed: twice the most the game itself gives (race_grid_setup) */
    BLIND_HOLD = 40,      /* refreshes the rival's view stays white, then clears */
    BLIND = 130,
    FLASH = 16,           /* the player's own short flash */
};

static bool s_on PORT_UNSAVED = false;

static bool s_held[2];      /* the item button, at the last refresh */
static int s_left[2];       /* the dazzle's refreshes left, each player's */
static int s_blind[2];      /* this player's view is white: refreshes left */
static int s_flash[2];
static bool s_hit[CARS];    /* dazzled now */
static int16_t s_drift[CARS];  /* ... and the sideways speed it had */
static int16_t s_pull[CARS];

typedef struct {
    uint16_t car;    /* the record */
    uint16_t pad;    /* the buttons held */
    uint16_t key;    /* the item button's mask */
    uint16_t item;   /* the item chosen */
    uint16_t owned;  /* White out's shop byte (the race's item list, entry 4) */
    uint16_t count;  /* its charges */
    uint16_t sound;  /* the sound request's side */
} Player;
/* player_controls' words (decomp src/misc_internal.h, PlayerKeys) */
static const Player k_player[2] = {
    {0x0200, 0x000C, 0x03A1, 0x014C, 0x039B, 0x0252, 0x8000},
    {0x02B3, 0x0010, 0x03D0, 0x014E, 0x03CA, 0x0305, 0x2000},
};

void whiteout_mod_set(bool on) {
    s_on = on;
}

bool whiteout_mod_on(void) {
    return s_on;
}

bool whiteout_mod_dazzled(int car) {
    return car >= 0 && car < CARS && s_hit[car];
}

static uint32_t drift_at(int car) {
    return 0xFADBu + (uint32_t)car * CAR_SIZE;
}

/* The dazzled cars' own sideways speeds back (the way the road's edge last turned them). */
static void release_cars(void) {
    for (int c = 0; c < CARS; ++c) {
        if (s_hit[c]) {
            wr16(drift_at(c), (uint16_t)s_drift[c]);
            s_hit[c] = false;
        }
    }
}

static void clear_all(void) {
    for (int p = 0; p < 2; ++p) {
        s_held[p] = false;
        s_left[p] = s_blind[p] = s_flash[p] = 0;
    }
    for (int c = 0; c < CARS; ++c) {
        s_hit[c] = false;  /* the race is over: its cars are gone */
    }
}

/* The computer's cars within reach ahead of player p: pushed to the side of p they are on. */
static int dazzle(int p, int players) {
    const uint16_t lap = rd16(0x019A);
    const uint32_t me = (uint32_t)p * CAR_SIZE;
    const uint16_t at = rd16(0xFAB6u + me);
    const int16_t side = (int16_t)rd16(0xFABBu + me);
    int n = 0;
    if (lap == 0) {
        return 0;
    }
    for (int c = players; c < CARS; ++c) {
        const uint32_t car = (uint32_t)c * CAR_SIZE;
        if (s_hit[c]) {
            continue;
        }
        const uint16_t there = rd16(0xFAB6u + car);
        if (there >= lap || at >= lap) {
            continue;
        }
        const unsigned ahead = ((unsigned)there + lap - at) % lap;
        if (ahead > REACH) {
            continue;
        }
        s_drift[c] = (int16_t)rd16(drift_at(c));
        s_pull[c] = (int16_t)rd16(0xFABBu + car) >= side ? SWERVE : -SWERVE;
        s_hit[c] = true;
        wr16(drift_at(c), (uint16_t)s_pull[c]);
        ++n;
    }
    return n;
}

/* A dazzled car that met the road's edge (the game turned its drift) stays there. */
static void hold_cars(void) {
    for (int c = 0; c < CARS; ++c) {
        if (!s_hit[c]) {
            continue;
        }
        const int16_t now = (int16_t)rd16(drift_at(c));
        if (now != s_pull[c] && now != 0) {
            wr16(drift_at(c), 0);
            s_pull[c] = 0;
            s_drift[c] = (int16_t)((now < 0) == (s_drift[c] < 0) ? s_drift[c] : -s_drift[c]);  /* back inwards */
        }
    }
}

void whiteout_mod_sync(unsigned long frame) {
    BonusStatus b;
    if (!bonus_helper_read(&b)) {
        clear_all();
        return;
    }
    if (!s_on) {
        release_cars();
        clear_all();
        return;
    }
    const bool paused = (rd16(0x0026) & 0x0010) != 0;  /* race_pause */
    bool any = false;
    for (int p = 0; p < b.players; ++p) {
        const Player* k = &k_player[p];
        const bool held = (rd16(k->pad) & rd16(k->key)) != 0;
        const bool pressed = held && !s_held[p];
        s_held[p] = held;
        if (paused) {
            continue;
        }
        if (s_left[p] > 0) {
            --s_left[p];
        }
        if (s_blind[p] > 0) {
            --s_blind[p];
        }
        if (s_flash[p] > 0) {
            --s_flash[p];
        }
        /* +$44 bit 0: held before the start, or finished */
        if (pressed && s_left[p] == 0 && !b.car[p].finished && rd16(k->item) == ITEM && rd8(k->owned) != 0) {
            const int n = rd8(k->count) != 0 ? dazzle(p, b.players) : 0;
            if (rd8(k->count) == 0 || (n == 0 && b.players == 1)) {
                sound_request(0xFF1C, k->sound);  /* the empty boost's: nobody to dazzle costs nothing */
                continue;
            }
            wr8(k->count, (uint8_t)(rd8(k->count) - 1u));
            s_left[p] = DAZZLE;
            s_flash[p] = FLASH;
            if (b.players == 2) {
                s_blind[1 - p] = BLIND;
            }
            sound_request(0xFF29, k->sound);  /* the warp's, the nearest the cartridge has */
            char note[96];
            snprintf(note, sizeof note, "white out mod: player %d, %d cars dazzled, %u charges left", p + 1, n,
                     (unsigned)rd8(k->count));
            printf("%s at frame %lu\n", note, frame);
            fflush(stdout);
            port_report_note(frame, note);
        }
    }
    for (int p = 0; p < b.players; ++p) {
        any = any || s_left[p] > 0;
    }
    if (paused) {
        return;
    }
    if (any) {
        hold_cars();
    } else {
        release_cars();
    }
}

float whiteout_mod_glare(int player) {
    if (player < 0 || player > 1) {
        return 0.0f;
    }
    float g = 0.0f;
    if (s_blind[player] > 0) {
        const int age = BLIND - s_blind[player];
        g = age < BLIND_HOLD ? 1.0f : (float)s_blind[player] / (float)(BLIND - BLIND_HOLD);
    }
    const float own = 0.45f * (float)s_flash[player] / (float)FLASH;
    return g > own ? g : own;
}
