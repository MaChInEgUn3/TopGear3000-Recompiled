// SPDX-License-Identifier: GPL-3.0-or-later

/* The speed's units for both players (QoL; docs/DECISIONS.md, "Speed units for both players").

   The game keeps one byte per player: $03A7 for player 1, $03D6 for player 2 ($03A7 + the player's
   $2F, D+$94). The championship menu's SPEED choice writes it (menus.c, menu_gears_frame: down 1,
   up 0); the race reads it for the speedometer's scale (race_hud_digits, mode1_hud_digits: KPH
   $4D3B against MPH $3000) and for the KPH badge drawn with the HUD's markers at the race's start
   (hud_markers_put, mode1_hud_markers). Not part of the password (the fields of $8A:CF61). In the
   split race the second view is player 2's record, which nobody chooses in 1 PLAYER SPLIT, so it
   stays in MPH beside player 1's KPH.

   [game] speed_units: game (the default: nothing is written), kph or mph. Applied only from the
   in-game menu's sync point (overlay_sync, between two refreshes), never in tests or replays, and
   only outside a race and the championship menu, so a race never changes units half way (its
   badge is drawn at the start) and the menu's own SPEED panel shows the player's choice. Written
   again at each sync while chosen (a new game, a password or a reset rewrites the bytes). */

#ifndef TG3000_SPEED_UNITS_H
#define TG3000_SPEED_UNITS_H

#ifdef __cplusplus
extern "C" {
#endif

enum { SPEED_UNITS_GAME = 0, SPEED_UNITS_KPH = 1, SPEED_UNITS_MPH = 2, SPEED_UNITS_COUNT = 3 };

/* The names tg3000.ini and --speed-units take. */
extern const char* const speed_units_names[SPEED_UNITS_COUNT];

/* overlay_sync only. */
void speed_units_apply(int mode);

#ifdef __cplusplus
}
#endif

#endif
