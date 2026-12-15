// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef TG3000_VERY_HARD_ITEMS_H
#define TG3000_VERY_HARD_ITEMS_H

/* Very Hard (very_hard_mod.h): the cartridge's unfinished item is the Fuel pump there, and it works by
   itself on the lanes (very_hard_rivals.c). So the race does not offer it: its 'P' marker stays blank
   and the item buttons step over it, as over any item not carried. The shop still sells it and its
   owned byte ($039B, player 2's $03CA) keeps its value; only the race's reads of it see 0.

   CMakeLists.txt puts this header before the decomp's race.c (TG3000_VERY_HARD_ITEMS). The race reads
   the carried items a byte at a time through rd8: player_controls (the item buttons, k->items + i) and
   hud_markers_at (the HUD's four markers, $0398-$039B and $03C7-$03CA). So the hook is rd8, in that file
   only, and it acts on those two addresses only, only in Very Hard, and not when the White out mod is on
   (whiteout_mod.h: then the item is pressed like the others).

   Not a saved module: it keeps nothing. */

#include <stdint.h>

/* The race's view of the Fuel pump's owned byte `at`: 0 in Very Hard (no White out mod), else `at`. */
uint8_t port_vh_race_item_byte(uint8_t at);

#ifdef TG3000_VERY_HARD_ITEMS  /* only in race.c */
#include "tg3000.h"

/* rd8 itself, wrapped: written before the rename, so the rd8 inside it is tg3000.h's own (the same way
   very_hard_text.h renames bus_rd8). rd16 and the rest keep tg3000.h's rd8. */
static inline uint8_t port_vh_race_rd8(uint32_t adr) {
    const uint8_t at = rd8(adr);
    return (adr == 0x039Bu || adr == 0x03CAu) ? port_vh_race_item_byte(at) : at;
}
#define rd8 port_vh_race_rd8
#endif

#endif
