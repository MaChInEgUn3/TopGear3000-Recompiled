// SPDX-License-Identifier: GPL-3.0-or-later

/* The game's own secret codes (QoL: the in-game menu's Codes tab). Read from the player's ROM at
   run time, never stored in this code: the password screen's code table at $8A:CDAB (a handler's
   address, then the code's letters each XOR $9A, then 0; a handler of 0 ends it: password_code_find).
   Each code is typed on the PASSWORD screen as the game always allowed; this module only lists
   them and says what each handler does (from the decomp, docs/DECISIONS.md "The game's codes"). */

#ifndef TG3000_GAME_CODES_H
#define TG3000_GAME_CODES_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    GAME_CODE_STAR,          /* password_code_track: straight to a star's system */
    GAME_CODE_CREDITS,       /* password_code_credits ($8A:C004): the ending's credits */
    GAME_CODE_NO_FAIL,       /* $03E2 bit 0 ($8A:C01D): a system never ends the championship */
    GAME_CODE_PARTS,         /* $03E2 bit 1 ($8A:C018): four more shop parts at level 1 */
    GAME_CODE_TRACK_SELECT,  /* $03E2 bit 2 ($8A:C013): Select in a race opens the track select */
    GAME_CODE_RELAX,         /* $8A:BD9D: a mosaic and the menu's music */
    GAME_CODE_OTHER
} game_code_kind;

typedef struct {
    char text[24];        /* the code, as typed */
    game_code_kind kind;
    uint16_t track;       /* GAME_CODE_STAR: the track it starts at ($0444) */
    int system;           /* GAME_CODE_STAR: 1 for the first star code's system, and so on */
} game_code;

/* The ROM's codes, in the table's order; returns how many (at most `max`). */
int game_codes_read(game_code* out, int max);

#ifdef __cplusplus
}
#endif

#endif
