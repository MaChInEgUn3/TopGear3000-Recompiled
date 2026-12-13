// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef TG3000_RACE_INFO_H
#define TG3000_RACE_INFO_H

/* What a race stands at, for the picture's extras (QoL, off by default; docs/DECISIONS.md, "The
   top five and the percentages"): the first five cars with their drivers' names, and each human
   car's fuel and protection as percentages. Read from the game's own memory and the player's ROM;
   nothing is written, so a race runs the same with them shown or not.

   - Order: the cars' progress as the game compares it for the POS on the screen
     (race_positions_update: $FAB5-$FAB7 and the laps $FAD3); the cars that have finished keep the
     places the game gave them ($0446, $1F08 of them).
   - Names: a car's driver number ($FADD + car) in the order of the results screen's names
     (player_names_put, text_lines_copy): the human players', then the cartridge's list.
   - Fuel: +$58 (and its fraction +$56), full at $28 (the pump's cap, $83:F555).
   - Protection: what is left of +$5A, the damage (0 none, $FFFF the most, track_object_hit). */

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { RACE_TOP = 5, RACE_NAME_MAX = 14 };

typedef struct {
    char name[RACE_NAME_MAX];
    int player;  /* 1 or 2: a human player's car; 0: the computer's */
} RaceDriver;

typedef struct {
    int players;             /* 1, or 2 when the screen is split */
    int fuel[2];             /* percent, 0 only when the tank is empty for the game */
    int protection[2];       /* percent */
    RaceDriver top[RACE_TOP];
    int car[RACE_TOP];       /* their cars' numbers in the game's table (0..19; 0 and 1 the players') */
} RaceInfo;

/* False (and *r cleared) when no championship or two-player race runs (bonus_helper_read). */
bool race_info_read(RaceInfo* r);

/* The race's screen is split in two halves. */
bool race_info_split(void);

/* The same written into the race panel's own words (race_screen.c: BG3's map, 32 x 28 cells), in the
   cartridge's own letters and colours (the green of POS and LAP, the yellow of the figures), as the
   settings race_top5 and race_percent ask; so every way of drawing the race shows them. */
void race_info_hud(uint16_t map[32 * 28]);
/* The first five cars on a view's map (the setting race_map5): 40 x 40 pixels over its 5 x 5 tiles,
   each 0 (the game's own picture) or a colour of the panel's. Each car is the game's own mark, 3 x 3
   pixels with a black edge; the leader's yellow, the others' white. The human players' stay the game's,
   in their cars' colours, over the others: the first entries of the view's sprite table, `oam`.
   False: nothing. */
enum { RACE_MAP_SIDE = 40, RACE_MAP_X = 192, RACE_MAP_Y = 32, RACE_MAP_VIEW2 = 112 };
bool race_info_map(int view, const uint8_t* oam, uint8_t px[RACE_MAP_SIDE * RACE_MAP_SIDE]);

/* The one sign the panel's letters lack, drawn for this port in their style: its cell's tile number
   and its 64 pixels (0 see-through, 1 the outline, 2 and 3 the figures' two shades). */
#define RACE_TILE_PERCENT 0x3FEu
const uint8_t* race_info_percent_tile(void);

/* Tests: --race-info-trace, once a frame: a line whenever what would be shown changes. */
void race_info_trace(unsigned long frame);

#ifdef __cplusplus
}
#endif

#endif
