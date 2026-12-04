// SPDX-License-Identifier: GPL-3.0-or-later

/* The speed's units for both players: see speed_units.h. */

#include "speed_units.h"

#include "screens.h"
#include "tg3000.h"

const char* const speed_units_names[SPEED_UNITS_COUNT] = {"game", "kph", "mph"};

void speed_units_apply(int mode) {
    if (mode != SPEED_UNITS_KPH && mode != SPEED_UNITS_MPH) {
        return;
    }
    if (race_screen_active() || champ_screen_active()) {
        return;
    }
    const uint8_t want = mode == SPEED_UNITS_KPH ? 0x01u : 0x00u;  /* menu_gears_frame's values */
    static const uint32_t k_unit[2] = {0x03A7u, 0x03D6u};          /* bytes: $03A8 is the place word */
    for (int p = 0; p < 2; ++p) {
        if ((rd8(k_unit[p]) != 0) != (want != 0)) {
            wr8(k_unit[p], want);
        }
    }
}
