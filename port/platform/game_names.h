// SPDX-License-Identifier: GPL-3.0-or-later

/* The championship's track and system names, read from the player's cartridge at run time (never
   stored in the port), as the race's pre-start screen prints them (hud.c, race_hud_sprites):
   - the system of track t: the byte at $84:A240 + t (race.c: $0368 is set from it at a race's start);
   - system s's name: the zero-ended string at $86:xxxx, xxxx the word at $86:CEA7 + 2s;
   - track t's name: the same through $86:CEBF + 2t.
   12 systems (0..11) and 47 tracks (0..46); an index past them gives "". Used by the password
   vault and the track records (menu and files only). */

#ifndef TG3000_GAME_NAMES_H
#define TG3000_GAME_NAMES_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { GAME_TRACKS = 47, GAME_SYSTEMS = 12 };

/* Track t's system (0..11), or -1 past the table. */
int game_track_system(unsigned track);
/* The names into buf (at most n bytes with the 0); "" past the tables. */
void game_track_name(unsigned track, char* buf, size_t n);
void game_system_name(unsigned system, char* buf, size_t n);
/* The difficulty, $03DC bits 8-9 (0 easy, 1 medium, 2 hard: the OPTIONS screen's words). */
const char* game_difficulty_name(unsigned difficulty);

#ifdef __cplusplus
}
#endif

#endif
