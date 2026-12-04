// SPDX-License-Identifier: GPL-3.0-or-later

/* Bonus B, a mod: see bonus_mod.h. A saved module (port/platform/savestate_*.ld): the line's
   watch comes back with a save state; whether the mod is on does not (PORT_UNSAVED). */

#include "bonus_mod.h"

#include <stdio.h>

#include "bonus_helper.h"
#include "port.h"
#include "savestate.h"
#include "tg3000.h"

static bool s_on PORT_UNSAVED = false;

/* The race being watched: each car's finished flag and jump / warp at the last refresh. */
static bool s_in_race;
static bool s_finished[2];
static bool s_jump[2];
static bool s_warp[2];

static const uint16_t k_car[2] = {0x0200, 0x02B3};  /* the human cars' records (+$7C: $027C, $032F) */

void bonus_mod_set(bool on) {
    s_on = on;
}

bool bonus_mod_on(void) {
    return s_on;
}

void bonus_mod_sync(unsigned long frame) {
    BonusStatus b;
    if (!s_on || !bonus_helper_read(&b)) {
        s_in_race = false;
        return;
    }
    if (!s_in_race) {
        s_in_race = true;
        for (int i = 0; i < 2; ++i) {
            s_finished[i] = b.car[i].finished && bonus_helper_laps_left(&b.car[i]) == 0;
            s_jump[i] = s_warp[i] = false;
        }
    }
    for (int i = 0; i < b.players; ++i) {
        const BonusCar* c = &b.car[i];
        /* +$44 bit 0 is also set before the start (the car held): the line is bit 0 with every lap
           run */
        const bool at_line = c->finished && bonus_helper_laps_left(c) == 0;
        const bool jump = c->jump || s_jump[i];
        const bool warp = c->warp || s_warp[i];
        /* The last lap counted since the last refresh. car_lap_check runs inside a race step and
           this looks once a refresh: a warp that ends in the step that counts the lap is cleared
           before the count (car_track_step), so the last refresh's look counts too. */
        if (at_line && !s_finished[i] && (jump || warp)) {
            const uint32_t at = (uint32_t)k_car[i] + 0x7Cu;
            if ((rd16(at) & 0x0002u) == 0u) {
                wr16(at, (uint16_t)(rd16(at) | 0x0002u));
                char note[96];
                snprintf(note, sizeof note, "bonus B mod: player %d crossed the line with a %s active", i + 1,
                         warp ? "warp" : "jump");
                printf("%s at frame %lu\n", note, frame);
                fflush(stdout);
                port_report_note(frame, note);
            }
        }
        s_finished[i] = at_line;
        s_jump[i] = c->jump;
        s_warp[i] = c->warp;
    }
}
