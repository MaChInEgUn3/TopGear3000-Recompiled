// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef TG3000_WHITEOUT_MOD_H
#define TG3000_WHITEOUT_MOD_H

/* White out, a MOD (docs/DECISIONS.md, "White out, a mod"). The cartridge holds an item its makers
   left unfinished: the shop's list 10 (name, texts, price 180000, buying) and the race's item 4
   ("P", four charges, chosen and pressed like the others). The shop never opens the list and
   nothing in the game acts on the item's button.

   The cartridge's: all of the above. THIS PORT'S: opening the list and what the item does:
   - a charge is spent and, for two and a half seconds, the computer's cars a short way ahead are
     dazzled: each pulls over to the side it is on, out of the player's way. Their speed is left
     alone;
   - the other human player's view goes white and clears again (the shop's text: used against the
     opponents' sight, "disable infra-red").

   Like the other mod (bonus_mod.h) it acts only at the refresh's sync point, the game waiting, and
   writes only: the item's charge count, the dazzled cars' sideways speed ($FADB + car) and the
   game's own sound request. Off unless [game] whiteout_mod=true or --whiteout-mod. */

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

void whiteout_mod_set(bool on);
bool whiteout_mod_on(void);
/* A rival's car is being pulled aside now: Very Hard's leaves its wheel alone. */
bool whiteout_mod_dazzled(int car);
/* Once a refresh, at the sync point. */
void whiteout_mod_sync(unsigned long frame);
/* How white player p's view (0, 1) is now, 0 to 1: the other player's White out, or the short
   flash of the player's own. */
float whiteout_mod_glare(int player);

#ifdef __cplusplus
}
#endif

#endif
