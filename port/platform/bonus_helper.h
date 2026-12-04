// SPDX-License-Identifier: GPL-3.0-or-later

/* The secret-bonus helper (QoL): what the race's hidden prizes stand at, read from the game's own
   memory (read only: it never changes what the game does). The rules, from the decomp
   (docs/DECISIONS.md, "The secret bonuses"):

   - each human car's word +$7C ($027C, player 2 $032F) is set to $001C at the race's start
     (race_state_reset), its bits lost or won during the race, then copied for the prize
     (race_wrapper_tail: $03AB/$03DA);
   - prize_money_award pays the place prize ($84:A2B3 + place * 4, decimal) and, for each bit i
     still set, $84:A2DB + i * 4 (decimal), whatever the place:
       bit 0  nitro still burning when the last lap is counted (car_lap_check: +$31 != 0), won;
       bit 1  never set anywhere in the original (no write turns it on): never paid (the optional
              MOD in bonus_mod.h sets it for a jump or a warp active at the line);
       bit 2  lost when this car runs into another one from behind (car_pair_contact);
       bit 3  lost on hitting a track object (track_object_hit);
       bit 4  lost when off the road (the race's step, F05B);
   - a star-name code pays 75000 to both players for each race skipped (each track of the
     difficulty's list before the star's: KRAZ on normal, 31), when the championship
     starts (track_snap / money_skip_bonus); shown as a fixed rule, it is not a race state.

   Values are read from the player's ROM, never written in this code. VS races (4 cars) clear
   both words and pay no prize, and the title's demo races ($03DC bit 13) pay nothing: the helper
   reports no race there. Money picked up on the track during a race (track_object_money, +4000;
   road.c's item pay-outs) is not a prize and not predicted. */

#ifndef TG3000_BONUS_HELPER_H
#define TG3000_BONUS_HELPER_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { BONUS_NITRO = 0, BONUS_UNUSED = 1, BONUS_NO_RAM = 2, BONUS_NO_OBJECT = 3, BONUS_ON_ROAD = 4,
       BONUS_COUNT = 5 };

typedef struct {
    uint16_t bits;        /* the car's +$7C */
    uint16_t laps_done;   /* +$35 ($FFFF before the start line) */
    uint16_t laps_total;  /* $1F06 */
    uint16_t nitro_timer; /* +$31: non-zero while a nitro burns */
    uint8_t nitro_left;   /* +$4E */
    bool finished;        /* +$44 bit 0 */
    /* the JUMP and WARP items' state (docs/DECISIONS.md, "Bonus B, a mod"): */
    bool jump;            /* +$1A (the car's pose state) 1: the JUMP item's jump, in the air */
    bool warp;            /* +$44 bit 5: a warp (the WARP item's, bit 8 too, or the track's) */
} BonusCar;

typedef struct {
    bool in_race;         /* a championship or two-player race is running (not VS) */
    int players;          /* 1, or 2 when the screen is split ($03DC & 3 != 0: both cars have records) */
    BonusCar car[2];
} BonusStatus;

/* The race's bonus state now. False (and *s cleared) when no race runs. */
bool bonus_helper_read(BonusStatus* s);
/* Bonus bit i's prize, in credits, from the ROM's table. */
uint32_t bonus_helper_value(int bit);
/* The place prize for place index p (0 = 1st), in credits. */
uint32_t bonus_helper_place_prize(uint16_t p);
/* The star-name code's prize per race skipped, in credits. */
uint32_t bonus_helper_skip_value(void);
/* Laps still to run (0 once the last one is counted). */
uint16_t bonus_helper_laps_left(const BonusCar* c);

/* Tests: --bonus-trace. Called once a frame; prints each race's end state, and each prize paid
   after it, with the payment the helper predicted from that state. */
void bonus_helper_trace(unsigned long frame);

#ifdef __cplusplus
}
#endif

#endif
