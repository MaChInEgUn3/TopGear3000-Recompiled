// SPDX-License-Identifier: GPL-3.0-or-later

/* Cheats (QoL): the game's own switches, the ones its secret codes set (game_codes.h), and money,
   from the in-game menu's sync point (overlay_sync, between two refreshes; never in tests or
   replays, where the menu does not run; session only). And the shop unlock ([cheats] shop_unlock
   in tg3000.ini, the menu's Cheats section, --cheat-shop-unlock), which frame.c calls where the
   game starts and ends its two tasks, in tests and replays too (docs/DECISIONS.md, "The shop
   unlock cheat"). */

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

/* The shop unlock. The shop offers a list while its count byte at $036E + list is not 0, and
   that many of its items (decomp shop.c: shop_list_label, shop_item_down, shop_level_marks);
   result_tally (menus.c) raises those counts after certain tracks, and nothing else reads them.
   cheats_shop_split, at platform_task_split: when the split is the shop's (split_screen_setup
   left its task's return $8C21 at $1D9A) and settings_current()->cheat_shop_unlock is on, lists
   1-10's counts ($036F-$0378) are raised to the most any championship reaches (the ROM's own
   tables walked for every difficulty), the real ones kept here. cheats_shop_join, when the two
   tasks end (or a load or a quit ends them): the real ones written back. The game never writes
   those bytes while the shop's tasks run, so nothing outside the shop sees the raised counts. A
   save state taken in the shop holds them, and the real ones kept here with them (cheats.c is a
   saved module). */
void cheats_shop_split(unsigned long frame);
void cheats_shop_join(unsigned long frame);
/* Test only (--cheat-trace): a line at each shop the unlock raises and at each it gives back. */
void cheats_set_trace(bool on);

#ifdef __cplusplus
}
#endif

#endif
