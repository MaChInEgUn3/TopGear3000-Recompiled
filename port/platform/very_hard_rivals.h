// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef TG3000_VERY_HARD_RIVALS_H
#define TG3000_VERY_HARD_RIVALS_H

/* Very Hard's rivals (very_hard_mod.h; docs/proposals/very-hard.md): nineteen cars with the player's
   own rules. The cartridge's rivals only tend to a top speed drawn at the start of each race
   (race_grid_setup, car_road_step). Here each has parts, credits and a way of choosing, and in a race
   its speed comes from the same sums as the player's (player_car_frame, $83:EAC6): engine, gears,
   drag, nitro, fuel and damage, with the cartridge's tables, read from the player's ROM.

   The game still moves the cars, sorts them, makes them touch and draws them; this module writes,
   before the game's step of each car, its speed ($FACB, $FAC9), the target it tends to ($FAD7) and
   its sideways speed ($FADB). */

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { VH_CARS = 20, VH_PARTS = 5 };
enum { VH_ENGINE, VH_TIRES, VH_GEARBOX, VH_ARMOR, VH_BOOST };  /* the shop's lists 1-5 */

/* What a rival keeps between races: the save file holds it. Car 0 is the player's and unused. */
typedef struct {
    uint32_t credits;
    uint8_t part[VH_PARTS];  /* levels 0-5, as $0393-$0397 */
    uint8_t earned[4];       /* won in this system so far (the first saves had a style here) */
    uint8_t items;           /* the items it owns: bit 0 the Jump, bit 1 the Warp, bit 2 White out */
} VhRival;

typedef struct {
    VhRival car[VH_CARS];
    uint32_t rng;
} VhField;

VhField* vh_rivals_field(void);
void vh_rivals_trace(bool on);
void vh_rivals_seed(unsigned seed);     /* --very-hard-seed N, tests: other luck */
void vh_rivals_test_parts(int digits);  /* --very-hard-parts ETGAB, tests */
/* Developers: whole seasons of the 47 tracks simulated, car 0 a player at `pace` 256ths; another least
   prize to try for all twenty, negative: for the tenth on only, 0: the mod's own. */
void vh_rivals_season(int seeds, int pace, int least);
/* A new championship's rivals, alike; `skipped` races already passed (a star's name) pay them what
   they pay the player. */
void vh_rivals_new(unsigned skipped);
/* Whether a car that is not a player's burns a nitro now (rival_flame.c draws it). */
bool vh_rivals_burning(int c);
/* The prizes of the race just run: the order at $0446. */
void vh_rivals_prizes(void);
/* A system's end, the points ($041C) still there: the ten last get a part of what they earned less than the
   tenth (the owner's rule), so that nobody is left behind for good and nobody gains by being last. */
void vh_rivals_system_end(void);
/* The least a race pays any of the twenty cars, the players' too (a player past the tenth is out). */
uint32_t vh_rivals_least_prize(void);
/* Their visit to the shop: the rows open to the player ($036F-$0373), at the player's prices. */
void vh_rivals_shop(void);
/* Before the game's own step of a car in a race (car_road_step, $81:F887; the record's offset): the
   rival's sums for the refreshes that step stands for ($1E9E, as the player's car). */
void vh_rivals_car_step(uint16_t record);
/* After the game's step of the same car: its place across the road is this module's (a bend pushes it, the
   grass slows it, an object stops it, as the player's car; the game's own keeps rivals on the road). */
void vh_rivals_car_after(uint16_t record);
void vh_rivals_race_trace(unsigned long frame);
/* In a Very Hard race: whether car `c`'s items are dead, its shield at half or less (a player's: 0 and 1). */
bool vh_shield_dead(int c);
/* In a Very Hard race: a fuel (1) or repair (2) lane within `reach` segments, and its place across. */
bool vh_lane_ahead(int kind, unsigned seg, unsigned reach, int* side);
/* The road's bend at a segment (its push to the right when positive), and the speed tires of a level
   hold from there on. */
int vh_bend(unsigned seg);
unsigned vh_bend_speed(unsigned tire_level, unsigned seg, unsigned lap);
void vh_rivals_race_over(void);
/* Two cars touched (car_pair_contact): `x` ran into `y` (record offsets). */
void vh_rivals_contact(uint16_t x, uint16_t y);

#ifdef __cplusplus
}
#endif

#endif
