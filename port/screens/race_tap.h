/* SPDX-License-Identifier: GPL-3.0-or-later */

/* 3D mode: the race's own sprite stream, noted while the game sends it (docs/DECISIONS.md, "3D: the
   flick found and the road further").

   The game draws its race objects one by one (object_sprites_stream_at, mode1_view2_sprites,
   vs_sprites): for each track object or car a header (its scale, its place), then its parts (a tile
   word and an offset). These notes keep, for each, its scale (so its depth) and its parts with their
   places, so the 3D picture knows whose every sprite is. Before, it was worked out from where the
   sprites stood on the screen, and neighbouring posts took each other's sprites for a picture now
   and then. A part the 2D picture leaves out (its line already full, cut by a crest, past the
   screen's side) is noted too: in the 3D scene the hills hide what they hide.

   Only notes: every call goes on to the decomp's function unchanged, nothing of the game's memory is
   written, and nothing here is saved (after a state load the 3D picture works from the screen as
   before until the game sends its next stream). */

#ifndef PORT_SCREENS_RACE_TAP_H
#define PORT_SCREENS_RACE_TAP_H

#include <stdbool.h>
#include <stdint.h>

#define RACE_TAP_OBJECTS 192
#define RACE_TAP_PARTS 1024
#define RACE_TAP_SENT 136

typedef struct {
    int16_t x, y;       /* its top left on the game's screen */
    uint16_t word;      /* its tile and attribute word */
    uint8_t size;       /* 16 or 8 */
} race_tap_part;

typedef struct {
    bool car;           /* a car's header ($9000), else a track object's */
    uint16_t h;         /* its scale: its depth is 152 x 32768 / h */
    int16_t x, y;       /* its own point on the game's screen */
    int16_t place;      /* a track object: across the road from its centre, world units */
    int16_t height;     /* a track object: below the road's surface there (negative: above), world units */
    bool second;        /* a track object: from the second road's centre */
    uint8_t kind;       /* a track object: its kind ($8CB4's low seven bits) */
    uint16_t entry;     /* a track object: its entry's offset in the table at $8CB3 */
    int first, parts;   /* its parts in race_tap_stream.part */
} race_tap_object;

typedef struct {
    bool done;                              /* the whole stream seen */
    bool overflow;                          /* more than the arrays hold: not used */
    int16_t cx, cy;                         /* the stream's centre: its view */
    int objects, parts, sent;
    race_tap_object object[RACE_TAP_OBJECTS];
    race_tap_part part[RACE_TAP_PARTS];
    uint16_t out[RACE_TAP_SENT][2];         /* the sprite table's entries it gave, in order */
} race_tap_stream;

void race_tap_on(bool on);
/* The newest whole stream of the view centred at (cx, cy) whose entries stand, in order and
   together, in the sprite table `oam` (512 + 32 bytes), or NULL. */
const race_tap_stream* race_tap_find(int cx, int cy, const uint8_t* oam);

#endif
