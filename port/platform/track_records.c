// SPDX-License-Identifier: GPL-3.0-or-later

/* Track records: see track_records.h. Reads the game's memory and the player's ROM only. */

#include "track_records.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "assets.h"
#include "file_utf8.h"
#include "game_names.h"
#include "screens.h"
#include "settings.h"
#include "tg3000.h"
#include "very_hard_mod.h"

#define RECORDS_FILE "records.txt"

/* The pacings, as records.txt names them. */
static const char* const k_pacing_tag[RECORD_PACINGS] = {
    "2", "3", "60", "split", "split-smooth", "vh-2", "vh-3", "vh-60", "vh-split", "vh-split-smooth"};
static const char* const k_pacing_name[RECORD_PACINGS] = {
    "2 refreshes a step", "3 refreshes a step", "60 pictures a second", "split race", "split race, smoother",
    "Very Hard, 2 refreshes a step", "Very Hard, 3 refreshes a step", "Very Hard, 60 pictures a second",
    "Very Hard, split race", "Very Hard, split race, smoother"};

static bool g_trace = false;
static bool g_file = false;
static track_record g_rec[GAME_TRACKS][RECORD_PACINGS];

/* the race being timed */
static bool g_in_race = false;
static track_race_now g_now;
static uint16_t g_prev_laps;
static uint32_t g_line_cs;     /* the clock at the last line crossed */
static bool g_line_seen;       /* the start line crossed ($0235 = 0 seen) */

static void file_path(char* path, size_t size) {
    const char* base = SDL_GetBasePath();
    snprintf(path, size, "%s%s", base != NULL ? base : "", RECORDS_FILE);
}

void track_records_time_text(uint32_t cs, char* buf, size_t n) {
    snprintf(buf, n, "%lu:%02lu.%02lu", (unsigned long)(cs / 6000u), (unsigned long)(cs / 100u % 60u),
             (unsigned long)(cs % 100u));
}

static bool parse_time(const char* s, uint32_t* cs, const char** rest) {
    unsigned long m = 0, sec = 0, h = 0;
    int used = 0;
    if (sscanf(s, "%lu:%2lu.%2lu%n", &m, &sec, &h, &used) != 3 || sec >= 60 || h >= 100) {
        return false;
    }
    *cs = (uint32_t)(m * 6000u + sec * 100u + h);
    *rest = s + used;
    return *cs != 0;
}

static int pacing_index(const char* tag) {
    for (int p = 0; p < RECORD_PACINGS; ++p) {
        if (strcmp(tag, k_pacing_tag[p]) == 0) {
            return p;
        }
    }
    return -1;
}

static void save_file(void) {
    char path[1024];
    file_path(path, sizeof path);
    FILE* f = fopen_utf8(path, "w");
    if (f == NULL) {
        fprintf(stderr, "%s: cannot write the records (%s)\n", RECORDS_FILE, path);
        return;
    }
    fprintf(f, "; Top Gear 3000 Recompiled: player 1's best lap and best race per track, by the game's own\n"
               "; race clock. Written by the port at each new record (the in-game menu's Records section\n"
               "; shows them); delete this file to start again. Kept per pacing: 2 or 3 refreshes a\n"
               "; step, 60 (60 pictures a second), split, split-smooth; vh-...: the Very Hard mod's.\n"
               "; lap.<pacing> / race.<pacing> = time (minutes:seconds.hundredths), when\n");
    for (unsigned t = 0; t < GAME_TRACKS; ++t) {
        bool any = false;
        for (int p = 0; p < RECORD_PACINGS; ++p) {
            any = any || g_rec[t][p].lap_cs != 0 || g_rec[t][p].race_cs != 0;
        }
        if (!any) {
            continue;
        }
        char name[40];
        char system[40];
        game_track_name(t, name, sizeof name);
        const int s = game_track_system(t);
        game_system_name(s < 0 ? 0xFFu : (unsigned)s, system, sizeof system);
        fprintf(f, "\n[track %u]\n; %s (%s)\n", t, name, system);
        for (int p = 0; p < RECORD_PACINGS; ++p) {
            char tm[24];
            if (g_rec[t][p].lap_cs != 0) {
                track_records_time_text(g_rec[t][p].lap_cs, tm, sizeof tm);
                fprintf(f, "lap.%s=%s %s\n", k_pacing_tag[p], tm, g_rec[t][p].lap_when);
            }
            if (g_rec[t][p].race_cs != 0) {
                track_records_time_text(g_rec[t][p].race_cs, tm, sizeof tm);
                fprintf(f, "race.%s=%s %s\n", k_pacing_tag[p], tm, g_rec[t][p].race_when);
            }
        }
    }
    fclose(f);
}

static char* trim(char* s) {
    while (*s == ' ' || *s == '\t') {
        ++s;
    }
    char* end = s + strlen(s);
    while (end > s && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r' || end[-1] == '\n')) {
        --end;
    }
    *end = '\0';
    return s;
}

void track_records_use_file(void) {
    g_file = true;
    char path[1024];
    file_path(path, sizeof path);
    FILE* f = fopen_utf8(path, "r");
    if (f == NULL) {
        return;
    }
    char buf[256];
    long track = -1;
    while (fgets(buf, sizeof buf, f) != NULL) {
        char* line = trim(buf);
        if (line[0] == '\0' || line[0] == ';' || line[0] == '#') {
            continue;
        }
        if (line[0] == '[') {
            char* end = NULL;
            track = strncmp(line, "[track ", 7) == 0 ? strtol(line + 7, &end, 10) : -1;
            if (end == NULL || *end != ']' || track < 0 || track >= GAME_TRACKS) {
                track = -1;
            }
            continue;
        }
        char* eq = strchr(line, '=');
        if (track < 0 || eq == NULL) {
            continue;
        }
        *eq = '\0';
        const char* key = trim(line);
        const bool lap = strncmp(key, "lap.", 4) == 0;
        if (!lap && strncmp(key, "race.", 5) != 0) {
            continue;
        }
        const int p = pacing_index(key + (lap ? 4 : 5));
        uint32_t cs = 0;
        const char* rest = NULL;
        if (p < 0 || !parse_time(trim(eq + 1), &cs, &rest)) {
            continue;
        }
        track_record* r = &g_rec[track][p];
        while (*rest == ' ') {
            ++rest;
        }
        if (lap) {
            r->lap_cs = cs;
            snprintf(r->lap_when, sizeof r->lap_when, "%s", rest);
        } else {
            r->race_cs = cs;
            snprintf(r->race_when, sizeof r->race_when, "%s", rest);
        }
    }
    fclose(f);
}

void track_records_set_trace(bool on) { g_trace = on; }

int track_records_pacing_now(void) {
    const port_settings* s = settings_current();
    const int very = very_hard_active() ? 5 : 0;  /* twice the laps and another field: its own times */
    if ((rd16(0x03DC) & 0x0003) != 0) {  /* the split screen (bonus_helper.c's test) */
        return very + ((s->split_smooth || s->race_60) ? 4 : 3);
    }
    return very + (s->race_60 ? 2 : (s->race_refreshes == 3 ? 1 : 0));
}

const char* track_records_pacing_name(int pacing) {
    return pacing >= 0 && pacing < RECORD_PACINGS ? k_pacing_name[pacing] : "?";
}

const track_record* track_records_get(unsigned track, int pacing) {
    static const track_record none;
    if (track >= GAME_TRACKS || pacing < 0 || pacing >= RECORD_PACINGS) {
        return &none;
    }
    return &g_rec[track][pacing];
}

bool track_records_race(track_race_now* out) {
    if (!g_in_race) {
        return false;
    }
    *out = g_now;
    return true;
}

static uint32_t bcd8(uint8_t v) { return (uint32_t)(v >> 4) * 10u + (v & 15u); }

/* The race clock in hundredths ($5C minutes, $5B seconds, $5A hundredths). */
static uint32_t clock_cs(void) {
    return (uint32_t)rd8(0x005C) * 6000u + bcd8(rd8(0x005B)) * 100u + bcd8(rd8(0x005A));
}

static void now_text(char* buf, size_t n) {
    buf[0] = '\0';
    const time_t now = time(NULL);
    const struct tm* t = localtime(&now);
    if (t != NULL) {
        strftime(buf, n, "%Y-%m-%d %H:%M", t);
    }
}

/* A time for the record table: true when it is a new best (then kept, and the file rewritten). */
static bool offer(bool lap, uint32_t cs) {
    if (g_now.track >= GAME_TRACKS || cs == 0) {
        return false;
    }
    track_record* r = &g_rec[g_now.track][g_now.pacing];
    uint32_t* best = lap ? &r->lap_cs : &r->race_cs;
    if (*best != 0 && cs >= *best) {
        return false;
    }
    *best = cs;
    if (g_file) {
        now_text(lap ? r->lap_when : r->race_when, sizeof r->lap_when);
        save_file();
    }
    return true;
}

static bool championship_race(void) {
    return race_screen_active() && !assets_race_vs() && (rd16(0x03DC) & 0x2000) == 0;
}

static bool g_untimed;  /* a load since: the race met next is timed only from its start line */

void track_records_note_load(void) {
    g_in_race = false;  /* the race is taken again from the loaded state at the next refresh */
    g_untimed = true;
}

void track_records_frame(unsigned long frame) {
    if (!g_trace && !g_file) {
        return;
    }
    if (!championship_race()) {
        g_in_race = false;
        return;
    }
    const uint32_t clock = clock_cs();
    const uint16_t laps = rd16(0x0235);
    if (!g_in_race) {
        g_in_race = true;
        memset(&g_now, 0, sizeof g_now);
        g_now.in_race = true;
        g_now.track = rd16(0x047B);
        g_now.pacing = track_records_pacing_now();
        g_now.laps_total = rd16(0x1F06);
        g_prev_laps = laps;
        g_line_cs = 0;
        g_line_seen = laps != 0xFFFF && !g_untimed;
        g_untimed = false;
        if (g_trace) {
            printf("records: race start frame %lu track %u laps %u pacing %s\n", frame, g_now.track,
                   g_now.laps_total, k_pacing_tag[g_now.pacing]);
            fflush(stdout);
        }
    }
    g_now.clock_cs = clock;
    if (laps != g_prev_laps) {
        if (laps == 0) {
            /* the start line: the first lap is timed from here */
            g_line_cs = clock;
            g_line_seen = true;
            if (g_trace) {
                char t[24];
                track_records_time_text(clock, t, sizeof t);
                printf("records: start line frame %lu clock %s\n", frame, t);
                fflush(stdout);
            }
        } else if (g_line_seen && laps != 0xFFFF && laps == (uint16_t)(g_prev_laps + 1u) && clock >= g_line_cs
                   && laps <= g_now.laps_total) {
            const uint32_t lap_cs = clock - g_line_cs;
            g_line_cs = clock;
            if (g_now.laps_timed < RECORD_LAPS_MAX) {
                g_now.lap_cs[g_now.laps_timed] = lap_cs;
            }
            ++g_now.laps_timed;
            const bool best = offer(true, lap_cs);
            if (g_trace) {
                char t[24];
                track_records_time_text(lap_cs, t, sizeof t);
                printf("records: lap frame %lu lap %u time %s%s\n", frame, (unsigned)laps, t, best ? " best" : "");
                fflush(stdout);
            }
        } else {
            g_line_seen = false;  /* a count that did not step by one (a track select): stop timing */
        }
        g_prev_laps = laps;
    }
    if (!g_now.finished && laps == g_now.laps_total && (rd16(0x0244) & 0x0001) != 0) {
        g_now.finished = true;
        g_now.race_cs = clock;
        const bool timed = g_line_seen && g_now.laps_timed == (int)g_now.laps_total;
        const bool best = timed && offer(false, clock);
        if (g_trace) {
            char t[24];
            track_records_time_text(clock, t, sizeof t);
            printf("records: finish frame %lu race %s%s%s\n", frame, t, best ? " best" : "",
                   timed ? "" : " (not every lap timed)");
            fflush(stdout);
        }
    }
}
