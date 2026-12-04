// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef TG3000_BONUS_MOD_H
#define TG3000_BONUS_MOD_H

/* Bonus B, a MOD (not in the original game; docs/DECISIONS.md, "Bonus B, a mod"). The game's
   prize table has a bonus B (bit 1 of each human car's bonus word +$7C, 50000 credits) that no
   code of the game ever sets. This optional mod, as the owner designed it, sets it like bonus A
   (the nitro): when the car's last lap is counted (car_lap_check, $83:F9D1) with a JUMP or a WARP
   active (bonus_helper.h: +$1A 1, or +$44 bit 5). The game's own prize_money_award then pays it.

   It reads the game's memory each refresh and writes only that one bit, only at the refresh's
   sync point (poll_events, beside overlay_sync), the game waiting: as the cheats do. Off unless
   [game] bonus_b_mod=true (the menu: Bonus section) or, for tests, --bonus-b-mod; tests and
   replays never read the settings file, so it is never on there unless asked. */

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

void bonus_mod_set(bool on);
bool bonus_mod_on(void);
/* Once a refresh, at the sync point. */
void bonus_mod_sync(unsigned long frame);

#ifdef __cplusplus
}
#endif

#endif
