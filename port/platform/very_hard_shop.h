// SPDX-License-Identifier: GPL-3.0-or-later

/* Very Hard (very_hard_mod.h): the old part traded in. The cartridge's shop takes a part back at its full price
   when it was bought in the same visit, and for nothing on any later one. In Very Hard half of its price comes
   off the new part's, for the player as for the rivals (very_hard_rivals.c).

   CMakeLists.txt puts this header before the decomp's shop.c: every price the shop shows, takes or gives back
   is read with rom16, so the discount is made there and the shop's own code draws and counts it. */

#ifndef TG3000_VERY_HARD_SHOP_H
#define TG3000_VERY_HARD_SHOP_H

#include "tg3000.h"

uint16_t port_vh_shop_rom16(uint32_t bus);
uint16_t port_vh_shop_rd16(uint32_t at);

/* Once a frame. The Jump opens before the seventh track, the first of the six night ones; the Infra-red, which
   only serves there, opened before the 35th, four of them gone: here it opens with the Jump, at 40,000, on the
   menu's line after it (the menu ends at the first list closed). White out (the cartridge's unfinished item)
   follows it there, at the cartridge's own price. Attractor and Warp open when they did. */
void very_hard_shop_sync(void);

/* The menu's line a list of the cartridge's is on, so where its open rows are counted ($036E). */
unsigned very_hard_shop_line(unsigned list);

#ifdef TG3000_SHOP_PRICES  /* only in shop.c */
#define rom16 port_vh_shop_rom16
#define rd16 port_vh_shop_rd16
#endif

#endif
