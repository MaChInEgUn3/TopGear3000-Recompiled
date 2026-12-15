// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef TG3000_VERY_HARD_TEXT_H
#define TG3000_VERY_HARD_TEXT_H

/* Very Hard (very_hard_mod.h): the cartridge's unfinished item is called "Fuel pump" there (the owner
   asked for the new name; its 'P' icon fits it, so the picture stays). Only the shop's texts change, and
   only their letters: the strings are the cartridge's own, printed by its own routines.

   CMakeLists.txt puts this header before the decomp's text.c and shop.c (TG3000_VERY_HARD_TEXT). Their
   prints of these strings read them a byte at a time through bus_rd8: sprite_text_at for the list's
   label, type_byte for the item panel (typed from bank $81, shop_item_picture) and the NEW DEVELOPMENT
   lines (bank $85). So the hook is bus_rd8, in those two
   files only, and it acts only on the ten fields below, only in Very Hard, and only on the USA release
   (the European and Japanese ROMs keep these texts elsewhere, and keep "White out").

   Not a saved module (savestate_pe.ld, savestate_elf.ld): it keeps nothing between refreshes. */

#include <stdint.h>

/* A byte `at` of the ROM, read at bus address `bus`: the field's own letter there, else `at`. */
uint8_t port_vh_text_byte(uint32_t bus, uint8_t at);

#ifdef TG3000_VERY_HARD_TEXT  /* only in text.c and shop.c */
#include "tg3000.h"

/* bus_rd8 itself, wrapped: these files' reads go through the hook. The wrapper is written before the
   rename, so the bus_rd8 inside it is tg3000.h's own (the same way very_hard_shop.h renames rom16). */
static inline uint8_t port_vh_bus_rd8(uint32_t bus) {
    return port_vh_text_byte(bus, bus_rd8(bus));
}
#define bus_rd8 port_vh_bus_rd8
#endif

#endif
