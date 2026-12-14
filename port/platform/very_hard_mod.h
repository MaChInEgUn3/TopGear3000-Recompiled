// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef TG3000_VERY_HARD_MOD_H
#define TG3000_VERY_HARD_MOD_H

/* Very Hard, a MOD (docs/proposals/very-hard.md): the fair mode, a fourth DIFFICULTY after HARD in the
   game's own OPTIONS. [game] very_hard_mod=true or --very-hard-mod makes it available; without it
   nothing here acts and OPTIONS has the cartridge's three.

   The game itself always runs at hard ($03DC bits 8-9 = 2): its own code goes wrong at 3 (the easy
   track order, an ending without its text, the step to the next difficulty carried into the music's
   bit). A flag kept here, in a saved module, says Very Hard.

   The championship is continued from a save file, saves/very_hard.sav, not from a password: the
   rivals (very_hard_rivals.h) have careers of their own, which no password holds. It is written by
   itself after each race; with DIFFICULTY at VERY HARD the menu's PASSWORD line is CONTINUE.

   CMakeLists.txt compiles four of the decomp's files with the names of some functions turned into the
   port_vh_ ones below; each calls the decomp's own. */

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void very_hard_mod_set(bool on);
void very_hard_mod_trace(bool on);  /* --very-hard-trace: prints for the tests */
void very_hard_mod_start(void);     /* --very-hard-start, tests: the flag on from the first refresh */
/* The championship is Very Hard (chosen in OPTIONS or taken from its password). */
bool very_hard_active(void);
/* The difficulty as the player knows it: 0 easy, 1 medium, 2 hard, 3 Very Hard. */
unsigned very_hard_difficulty(void);
/* Once a refresh, at the sync point. */
void very_hard_mod_sync(unsigned long frame);

/* Where the save file is kept (a player's run, or --save-dir); NULL: in memory only. */
void very_hard_mod_use_dir(const char* dir);

/* menus.c: OPTIONS' fourth DIFFICULTY, CONTINUE for PASSWORD, the notice for the password's screen. */
void port_vh_text_print_centered(uint32_t str);
void port_vh_password_screen_open(void);
bool port_vh_password_entry(bool* carry);
void port_vh_password_show(void);
/* boot.c: the championship's start, each turn of its loop (before the shop), each race's prizes. */
void port_vh_champ_screen(bool first);
bool port_vh_player_in_top5(void);
uint16_t port_vh_track_snap(bool* overflow);
void port_vh_result_tally(void);
bool port_vh_prize_money_award(bool carry, bool* overflow);
/* race.c, mode1.c: the track's laps, twice as many; two cars' contact, told by its sound; each
   computer's car, a step. */
void port_vh_car_road_step(uint16_t car);
void port_vh_track_settings_load(void);
bool port_vh_sound_request_cooldown(uint16_t dp, uint16_t a, uint16_t x, uint16_t y);

#ifdef __cplusplus
}
#endif

#endif
