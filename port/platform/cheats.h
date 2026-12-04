// SPDX-License-Identifier: GPL-3.0-or-later

/* Cheats from the in-game menu (QoL): the game's own switches, the ones its secret codes set
   (game_codes.h), and money. Only ever called from the menu's sync point (overlay_sync, between
   two refreshes); never in tests or replays, where the menu does not run. Session only. */

#ifndef TG3000_CHEATS_H
#define TG3000_CHEATS_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Once a sync: keep $03E2 bit 2 (the race's track select, Select in a race; the INFODATA code's)
   and bit 0 (failing to qualify never ends the championship) set while chosen. The game clears
   $03E2 when a new game starts, so they are set again each time. */
void cheats_apply(bool track_select, bool never_fail);
/* Add `credits` to both players' money (decimal, as the game keeps it; at most 99,999,999). */
void cheats_add_money(uint32_t credits);

#ifdef __cplusplus
}
#endif

#endif
