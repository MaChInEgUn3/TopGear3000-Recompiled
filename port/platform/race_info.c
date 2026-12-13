// SPDX-License-Identifier: GPL-3.0-or-later

/* The top five and the percentages: see race_info.h. Reads the game's memory and the ROM only. */

#include "race_info.h"

#include <stdio.h>
#include <string.h>

#include "bonus_helper.h"
#include "settings.h"
#include "tg3000.h"

enum { CARS = 20, CAR_SIZE = 0x35, FUEL_FULL = 0x28, PLAYER_NAME_BYTES = 13 };

static const uint16_t k_car[2] = {0x0200, 0x02B3};          /* the human cars' records */
static const uint16_t k_player_name[2] = {0x037E, 0x03AD};  /* player_names_put's lines */

/* A name as plain letters, its padding off; false when it holds none. */
static bool name_clean(const uint8_t* s, size_t n, char out[RACE_NAME_MAX]) {
    size_t len = 0;
    for (size_t i = 0; i < n && len + 1 < RACE_NAME_MAX && s[i] >= 0x20u && s[i] < 0x7Fu; ++i) {
        out[len++] = (char)s[i];
    }
    while (len > 0 && out[len - 1] == ' ') {
        --len;
    }
    out[len] = '\0';
    return len > 0;
}

/* The results screen's line for a driver number: the human players' lines come first, as many as
   player_names_put ($8A:9AF1) writes, then the cartridge's names in turn ($8A:9DEE). */
static void driver_name(unsigned driver, RaceDriver* d) {
    const uint16_t mode = rd16(0x03DC);
    int line[2];
    unsigned lines = 0;
    if ((mode & 0x000F) == 0) {
        line[lines++] = 0;
    } else if ((mode & 0x0030) == 0x0010) {
        line[lines++] = 0;
        line[lines++] = 1;  /* (the game's line is the fixed text PLAYER2) */
    } else {
        if (mode & 0x0010) {
            line[lines++] = 0;
        }
        if (mode & 0x0020) {
            line[lines++] = 1;
        }
    }
    memset(d, 0, sizeof *d);
    if (driver < lines) {
        uint8_t raw[PLAYER_NAME_BYTES];
        d->player = line[driver] + 1;
        for (uint32_t i = 0; i < sizeof raw; ++i) {
            raw[i] = rd8((uint32_t)k_player_name[line[driver]] + i);
        }
        const bool fixed = line[driver] == 1 && (mode & 0x0030) == 0x0010;
        if (fixed || !name_clean(raw, sizeof raw, d->name)) {
            snprintf(d->name, sizeof d->name, "PLAYER%d", d->player);
        }
        return;
    }
    uint32_t at = tg3000_rom(0x8A9DEEu);
    for (unsigned skip = driver - lines; skip > 0; --skip) {
        for (int i = 0; i < 32 && bus_rd8(at) != 0; ++i) {
            ++at;
        }
        ++at;
    }
    uint8_t raw[PLAYER_NAME_BYTES];
    for (uint32_t i = 0; i < sizeof raw; ++i) {
        raw[i] = bus_rd8(at + i);
    }
    if (!name_clean(raw, sizeof raw, d->name)) {
        snprintf(d->name, sizeof d->name, "CAR %u", driver + 1);
    }
}

static int fuel_percent(uint16_t car) {
    const uint32_t units = rd16((uint32_t)car + 0x58u);
    if (units == 0) {
        return 0;  /* the game's own test for an empty tank */
    }
    const uint32_t v = (units << 8) | (rd16((uint32_t)car + 0x56u) >> 8);
    const uint32_t pct = v * 100u / ((uint32_t)FUEL_FULL << 8);
    return pct > 100u ? 100 : (int)(pct == 0 ? 1 : pct);
}

static int protection_percent(uint16_t car) {
    const uint32_t damage = rd16((uint32_t)car + 0x5Au);
    const uint32_t left = (0xFFFFu - damage) * 100u / 0xFFFFu;
    return (int)(left == 100u && damage != 0 ? 99u : left);
}

/* How far a car has come, as race_positions_update ($82:AD2C) compares the cars for the POS on the
   screen: the laps ($FAD3, $FFFF before the first line) over the place in the lap. */
static int64_t progress(uint32_t car) {
    return (int64_t)(int16_t)rd16(0xFAD3u + car) * ((int64_t)1 << 32)
           + (int64_t)(((uint32_t)rd16(0xFAB7u + car) << 16) | rd16(0xFAB5u + car));
}

bool race_info_read(RaceInfo* r) {
    BonusStatus b;
    memset(r, 0, sizeof *r);
    if (!bonus_helper_read(&b)) {
        return false;
    }
    r->players = b.players;
    for (int i = 0; i < 2; ++i) {
        r->fuel[i] = fuel_percent(k_car[i]);
        r->protection[i] = protection_percent(k_car[i]);
    }
    unsigned order[CARS];
    bool seen[CARS] = {false};
    unsigned n = 0;
    const unsigned done = rd16(0x1F08);
    for (unsigned i = 0; i < done && i < CARS; ++i) {
        const unsigned driver = rd8(0x0446u + i);
        if (driver < CARS && !seen[driver]) {
            seen[driver] = true;
            order[n++] = driver;
        }
    }
    while (n < CARS) {
        int best = -1;
        int64_t far = 0;
        for (unsigned c = 0; c < CARS; ++c) {
            const unsigned driver = rd8(0xFADDu + c * CAR_SIZE);
            if (driver >= CARS) {
                memset(r, 0, sizeof *r);
                return false;  /* the race is being set up: no cars yet */
            }
            const int64_t v = progress(c * CAR_SIZE);
            if (!seen[driver] && (best < 0 || v > far)) {
                best = (int)driver;
                far = v;
            }
        }
        if (best < 0) {
            memset(r, 0, sizeof *r);
            return false;
        }
        seen[best] = true;
        order[n++] = (unsigned)best;
    }
    for (int i = 0; i < RACE_TOP; ++i) {
        driver_name(order[i], &r->top[i]);
    }
    return true;
}

/* The panel's cell for a letter (tiles of the race's letters, $8F:85F5; the same numbers in the three
   releases), 0 for none. */
static uint16_t letter_cell(char c) {
    static const uint16_t k_letters[26] = {
        0x16B, 0x18E, 0x18F, 0x190, 0x191, 0x192, 0x193, 0x185, 0x194, 0x195, 0x196, 0x16A, 0x158,
        0x197, 0x168, 0x167, 0x198, 0x199, 0x169, 0x19A, 0x19B, 0x19C, 0x19D, 0x19E, 0x19F, 0x1A0};
    if (c >= 'a' && c <= 'z') {
        c = (char)(c - 'a' + 'A');
    }
    if (c >= 'A' && c <= 'Z') {
        return k_letters[c - 'A'];
    }
    if (c >= '0' && c <= '9') {
        /* the game's own table of figures (race_hud_draw: the POS and the LAP) */
        return (uint16_t)(bus_rd16(tg3000_rom(0x83A484u) + 2u * (uint32_t)(c - '0')) & 0xC3FFu);
    }
    return 0;
}

enum { PANEL_FRONT = 0x2000, PANEL_YELLOW = 0 << 10, PANEL_GREEN = 1 << 10 };

static void put_text(uint16_t* map, int row, int col, const char* s, uint16_t colour) {
    for (; *s != '\0' && col < 31; ++s, ++col) {
        const uint16_t t = *s == '%' ? (uint16_t)RACE_TILE_PERCENT : letter_cell(*s);
        if (t != 0) {
            map[row * 32 + col] = (uint16_t)(t | colour | PANEL_FRONT);
        }
    }
}

static void put_percent(uint16_t* map, int row, int col, int pct) {
    char t[8];
    snprintf(t, sizeof t, "%3d%%", pct);
    put_text(map, row, col, t, PANEL_YELLOW);
}

void race_info_hud(uint16_t map[32 * 28]) {
    const port_settings* s = settings_current();
    RaceInfo r;
    if ((!s->race_top5 && !s->race_percent) || !race_info_read(&r)) {
        return;
    }
    if (s->race_percent) {
        for (int p = 0; p < r.players; ++p) {
            const int view = 14 * p;  /* a split's second panel is 14 rows down */
            put_percent(map, view + 7, 2, r.protection[p]);               /* under the car's outline */
            put_percent(map, view + (r.players == 2 ? 8 : 22), 26, r.fuel[p]);  /* left of the fuel's bar */
        }
    }
    if (s->race_top5 && r.players == 1) {
        for (int i = 0; i < RACE_TOP; ++i) {
            const char place[2] = {(char)('1' + i), '\0'};
            put_text(map, 4 + i, 9, place, PANEL_YELLOW);
            put_text(map, 4 + i, 11, r.top[i].name, r.top[i].player != 0 ? PANEL_YELLOW : PANEL_GREEN);
        }
    }
}

const uint8_t* race_info_percent_tile(void) {
    static const char k_shape[8][9] = {
        "111  111",
        "12211221",
        "12211221",
        "11112211",
        " 1122111",
        "11331331",
        "13311331",
        "111  111",
    };
    static uint8_t tile[64];
    if (tile[0] == 0) {
        for (int y = 0; y < 8; ++y) {
            for (int x = 0; x < 8; ++x) {
                tile[y * 8 + x] = k_shape[y][x] == ' ' ? 0u : (uint8_t)(k_shape[y][x] - '0');
            }
        }
    }
    return tile;
}

bool race_info_split(void) {
    return (rd16(0x03DC) & 0x0003) != 0;
}

void race_info_trace(unsigned long frame) {
    static char last[160];
    char now[160];
    RaceInfo r;
    if (race_info_read(&r)) {
        /* the game's own place for player 1 (the POS on the screen) beside it */
        int at = 0;
        for (int i = 0; i < RACE_TOP; ++i) {
            if (r.top[i].player == 1) {
                at = i + 1;
            }
        }
        snprintf(now, sizeof now, "top %s, %s, %s, %s, %s | p1 in top %d game place %u", r.top[0].name, r.top[1].name,
                 r.top[2].name, r.top[3].name, r.top[4].name, at, (unsigned)rd16(0x0142));
    } else {
        snprintf(now, sizeof now, "none");
    }
    if (strcmp(now, last) != 0) {
        memcpy(last, now, sizeof last);
        if (race_info_read(&r)) {
            printf("race info: frame %lu fuel %d protection %d %s\n", frame, r.fuel[0], r.protection[0], now);
        } else {
            printf("race info: frame %lu none\n", frame);
        }
        fflush(stdout);
    }
}
