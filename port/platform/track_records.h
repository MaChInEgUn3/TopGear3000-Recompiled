// SPDX-License-Identifier: GPL-3.0-or-later

/* Track records (QoL; docs/DECISIONS.md, "Track records"): player 1's best lap and best race per
   track, timed by the game's own race clock, read from its memory (read only).

   - The clock: $5A hundredths and $5B seconds (decimal bytes), $5C minutes (a plain byte; its
     word overlaps player 2's clock at $5D). The race's NMI adds 2, 2, 1 hundredths over three
     refreshes while the car's flags $0244 bit 3 is set and the race is not paused ($0026 bit 4);
     race_track_build clears it, car_lap_check clears bit 3 at the finish, so it stops on the
     race's time. The HUD prints it (race_hud_draw).
   - The laps: the car's +$35 ($0235, $FFFF before the start line; car_lap_check adds one at
     each line), the race's laps $1F06 (from $83:9515 by track), finished at +$44 bit 0. The game
     keeps no lap times: a lap's time is the clock when +$35 reaches n less the clock when it
     reached n - 1 (the first from the start line's crossing, +$35 = 0), taken at the refresh
     the count changes.
   - The track: $047B (top_race_prep: the race's track, track_settings_load's index).
   Only championship races (one player or the split screen; not VS, not the title's demo, $03DC
   bit 13). Records are kept per pacing too (2 or 3 refreshes a step, 60 pictures a second, the
   split race plain or smoother): the clock is the game's, but how a lap feels and ends up can
   differ a little between them (docs/DECISIONS.md, "Experimental: 60 pictures a second").

   A player's session keeps records.txt next to the program (rewritten at each new record); tests
   and replays never touch it (--records-trace prints instead). */

#ifndef TG3000_TRACK_RECORDS_H
#define TG3000_TRACK_RECORDS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { RECORD_PACINGS = 10, RECORD_LAPS_MAX = 16 };

typedef struct {
    uint32_t lap_cs;     /* the best lap in hundredths, 0: none */
    uint32_t race_cs;    /* the best race */
    char lap_when[24];
    char race_when[24];
} track_record;

typedef struct {
    bool in_race;
    unsigned track;
    int pacing;
    unsigned laps_total;
    int laps_timed;                    /* laps finished and timed */
    uint32_t lap_cs[RECORD_LAPS_MAX];  /* their times */
    uint32_t clock_cs;                 /* the race clock now */
    bool finished;
    uint32_t race_cs;
} track_race_now;

/* A player's session: read records.txt next to the program and keep it from now on. */
void track_records_use_file(void);
/* Tests: --records-trace (each lap and race printed, no file). */
void track_records_set_trace(bool on);
/* Once a refresh, before the game's frame code (frame.c); nothing unless one of the above ran. */
void track_records_frame(unsigned long frame);
/* A save state was loaded (frame.c): the race running then is no longer timed, so no lap or race
   time made across a load becomes a record. The records themselves are not part of a state. */
void track_records_note_load(void);

/* The pacing now in effect (settings_current), and each pacing's name. */
int track_records_pacing_now(void);
const char* track_records_pacing_name(int pacing);
/* The records of a track at a pacing (zeros: none). */
const track_record* track_records_get(unsigned track, int pacing);
/* The race running now; false when none is timed. */
bool track_records_race(track_race_now* out);
/* Hundredths as M:SS.hh. */
void track_records_time_text(uint32_t cs, char* buf, size_t n);

#ifdef __cplusplus
}
#endif

#endif
