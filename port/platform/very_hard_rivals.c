// SPDX-License-Identifier: GPL-3.0-or-later

/* See very_hard_rivals.h. A saved module (port/platform/savestate_*.ld). */

#include "very_hard_rivals.h"

#include <stdio.h>
#include <string.h>

#include "savestate.h"
#include "tg3000.h"
#include "whiteout_mod.h"

enum {
    CAR_SIZE = 0x35,
    PLAYERS_FUEL = 0x28,
    LANES = 24,
    NITROS = 4,               /* a race's, the player's own count */
    IDLE = 9 << 16,           /* the revs held at the line ($83:EAC6, the wait's branch) */
    REACT = 10,               /* road segments ahead it looks for a slower car */
    ROOM = 0x50,              /* two cars side by side (car_pair_contact: $40) */
    MISTAKE = 9000,           /* refreshes in bends for one mistake: about one in fifteen laps */
    /* The least a race pays, to all twenty cars alike. With the cartridge's prizes alone the field
       splits in two, most rivals ending the 47 tracks with nearly their first car; 10,000 is not
       enough, 30,000 is (--very-hard-season). Only the eighth place on is paid more than before. */
    LEAST = 30000,
    SLOWEST = 224,            /* the drivers' skills (VhRival.skill): nearly alike, the owner's rule */
    BEST = 229,
    SKIPPED = 75000,          /* a race a star's name skips (money_skip_bonus) */
};

typedef struct {
    uint32_t rev;       /* 16.16, D+$16/$18 */
    uint32_t speed;     /* 16.16, D+$0E/$10: before the rival's own skill */
    uint32_t idle;      /* 16.16, D+$12/$14 until the clutch is in */
    uint32_t fuel;      /* 16.16, D+$56/$58 */
    uint16_t damage;    /* D+$5A */
    uint16_t written;   /* the speed word last written: another value is a contact's */
    uint16_t nitro;     /* refreshes left, D+$31 */
    uint8_t nitros;     /* D+$4E */
    uint8_t gear;       /* D+$1F */
    bool clutch;        /* D+$44 bit 4 */
    uint16_t air;       /* the Jump: D+$3A, its step of the height table; 0 on the road */
    uint16_t warp;      /* the Warp: the speed it gives (D+$70), 0 when none */
    uint8_t warp_left;  /* ... refreshes it still rises (D+$5E) */
    uint8_t warps;      /* D+$51 */
    int8_t line;        /* the line it likes, 1/16 of the road's units */
    uint8_t hold;       /* refreshes it keeps the line chosen */
    int16_t want;       /* the line chosen */
    uint16_t care;      /* the fuel it counts for a segment, 1/65536 of a unit */
} RaceCar;

typedef struct {
    uint16_t from, to;  /* segments */
    int16_t side;
    uint16_t half;
    uint8_t kind;       /* 1 fuel, 2 repair (D+$53) */
} Lane;

static bool s_trace PORT_UNSAVED = false;
static int s_test_parts PORT_UNSAVED = -1;  /* --very-hard-parts: five digits, every rival's */

static VhField s_field;
static RaceCar s_car[VH_CARS];
static Lane s_lane[LANES];
static int s_lanes;
static uint32_t s_fill;       /* what a fuel lane gives in a refresh: the game's $2000, or more (fuel_fill) */
static uint32_t s_tank[2];    /* the players' fuel at the last step */
static bool s_racing;

VhField* vh_rivals_field(void) {
    return &s_field;
}

void vh_rivals_test_parts(int digits) {
    s_test_parts = digits;
}

void vh_rivals_trace(bool on) {
    s_trace = on;
}

/* Our own random numbers (xorshift): the game's generator is left as it was. */
static uint32_t rnd(uint32_t below) {
    uint32_t x = s_field.rng != 0 ? s_field.rng : 0x1994u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    s_field.rng = x;
    return (x >> 8) % below;
}

static uint32_t at(int c, uint32_t field) {
    return field + (uint32_t)c * CAR_SIZE;
}

/* ---- between races ---- */

uint32_t vh_rivals_least_prize(void) {
    return LEAST;
}

static uint32_t bcd(uint16_t v) {
    return (uint32_t)(v >> 12) * 1000u + ((v >> 8) & 15u) * 100u + ((v >> 4) & 15u) * 10u + (v & 15u);
}

/* A price, as the shop reads it (shop_item_entry, shop_money_after_price): list 1-5 the parts, 6 the
   Jump, 8 the Warp. */
static uint32_t price(int list, int level) {
    const uint16_t entry = (uint16_t)(level * 16 + bus_rd16(0x81A892u + 2u * (unsigned)list));
    const uint16_t p = bus_rd16(0x81A89Bu + entry);
    return bcd(bus_rd16(0x81A88Eu + p)) * 10000u + bcd(bus_rd16(0x81A890u + p));
}

void vh_rivals_new(unsigned skipped) {
    memset(&s_field, 0, sizeof s_field);
    s_field.rng = 0x3000u + rd16(0x0024) * 65537u;
    for (int c = 0; c < VH_CARS; ++c) {
        VhRival* r = &s_field.car[c];
        r->taste = (uint8_t)rnd(5);
        /* Measured with --auto-drive, the same parts on both sides, from none to the best: at 246 a
           rival laps 1% to 4% faster than a clean driver (it never misses a bend, and has its nitro).
           So the best of these is at 95% of the player's pace, the last at 93%. */
        r->skill = (uint8_t)(SLOWEST + rnd(BEST - SLOWEST + 1u));
        r->thrift = (uint8_t)rnd(256);
        r->wish = (uint8_t)(rnd(4) & (rnd(4) | 1u));  /* the Jump one in two, the Warp one in four */
        r->credits = skipped * SKIPPED;
    }
}

/* (the season simulated for the balance has car 0 shop and earn too) */
static bool s_sim PORT_UNSAVED = false;
static int s_try PORT_UNSAVED = 0;  /* the season's: a least prize for all, or (negative) from the tenth on */

void vh_rivals_prizes(void) {
    for (int p = 0; p < VH_CARS; ++p) {
        const unsigned c = rd8(0x0446u + (unsigned)p);
        if ((c == 0 && !s_sim) || c >= VH_CARS) {
            continue;
        }
        const uint32_t q = 0x84A2B3u + 4u * (unsigned)p;  /* prize_one's table, places 0-8 */
        uint32_t prize = p < 9 ? bcd(bus_rd16(q + 2u)) * 10000u + bcd(bus_rd16(q)) : 0;
        const uint32_t least = s_try > 0 ? (uint32_t)s_try : (s_try < 0 ? (p >= 9 ? (uint32_t)-s_try : 0) : LEAST);
        if (prize < least && (c != 0 || p < 10)) {
            prize = least;
        }
        s_field.car[c].credits += prize;
    }
}

/* How much each taste likes a step of each part: engine, tires, gearbox, armor, boost. */
static const uint8_t k_taste[5][VH_PARTS] = {
    {10, 10, 10, 4, 4},   /* even */
    {15, 9, 11, 2, 4},    /* engine first */
    {9, 15, 9, 4, 3},     /* tires first */
    {10, 9, 15, 3, 3},    /* gearbox first */
    {10, 10, 9, 7, 7},    /* armor and boost too */
};

void vh_rivals_shop(void) {
    for (int c = s_sim ? 0 : 1; c < VH_CARS; ++c) {
        VhRival* r = &s_field.car[c];
        bool saving = false;
        for (int i = 0; i < 2; ++i) {  /* the items it wants, once the shop has them */
            const int list = i == 0 ? 6 : 8;
            if ((r->wish & ~r->items & (1u << i)) == 0 || rd8(0x036Eu + (unsigned)list) == 0) {
                continue;
            }
            const uint32_t pr = price(list, 0);
            if (pr <= r->credits) {
                r->credits -= pr;
                r->items |= (uint8_t)(1u << i);
            } else {
                saving = saving || pr <= r->credits + 2u * LEAST;  /* two races away: it waits */
            }
        }
        for (int buys = 0; buys < 8 && !saving; ++buys) {
            int part = -1, level = 0;
            uint32_t best = 0, cost = 0;
            for (int p = 0; p < VH_PARTS; ++p) {
                const int open = rd8(0x036Fu + (unsigned)p);
                for (int l = r->part[p] + 1; l < open && l < 6; ++l) {
                    const uint32_t pr = price(p + 1, l);
                    /* how far behind its other parts this one is counts as much as the taste */
                    int lead = 0;
                    for (int o = VH_ENGINE; o <= VH_GEARBOX; ++o) {
                        lead += r->part[p] - r->part[o];
                    }
                    const int need = 12 - 3 * lead;
                    const uint32_t like = (uint32_t)k_taste[r->taste % 5][p] * (uint32_t)(need > 1 ? need : 1);
                    const uint32_t worth = like * (uint32_t)(l - r->part[p]) * 10000u / (pr / 100u + 1000u);
                    const bool saves = pr > r->credits && pr <= r->credits + r->thrift * 200u;
                    if ((pr <= r->credits || saves) && worth > best) {
                        best = worth;
                        part = p;
                        level = l;
                        cost = pr;
                    }
                }
            }
            if (part < 0 || cost > r->credits) {
                break;  /* nothing to buy, or saving for it */
            }
            r->credits -= cost;
            r->part[part] = (uint8_t)level;
        }
        if (s_trace) {
            printf("very hard mod: rival %d parts %u%u%u%u%u items %u credits %lu\n", c, r->part[0], r->part[1], r->part[2],
                   r->part[3], r->part[4], r->items, (unsigned long)r->credits);
        }
    }
    fflush(stdout);
}

/* ---- the race ---- */

/* The track's lanes, from its objects ($7E:8CB3, four bytes a segment: side, kind, size, size): a
   start's handler is car_set_53 (1 fuel, 2 repair), the end's car_clear_53 (track_object_run). */
static void lanes_read(void) {
    const unsigned lap = rd16(0x019A);
    Lane* open = NULL;
    s_lanes = 0;
    for (unsigned s = 0; s < lap && s < 0x1000u; ++s) {
        const uint32_t e = 0x8CB3u + 4u * s;
        const uint8_t kind = rd8(e + 1u);
        if (kind == 0) {
            continue;
        }
        const uint16_t run = code_us(0x83, bus_rd16((tg3000_rom(0x838000) - 2u) + 2u * kind));
        const int what = run == 0xFD26 ? 1 : (run == 0xFD31 ? 2 : 0);
        if (what == 0 && run != 0xFD3C && run != 0xFD68 && run != 0xFD5D) {
            continue;
        }
        if (open != NULL) {
            open->to = (uint16_t)s;
            open = NULL;
        }
        if (what != 0 && s_lanes < LANES) {
            open = &s_lane[s_lanes++];
            open->from = (uint16_t)s;
            open->to = (uint16_t)lap;
            open->side = (int16_t)((int8_t)rd8(e) * 16);
            open->half = (uint16_t)(rd8(e + 2u) + 0x20u);
            open->kind = (uint8_t)what;
        }
    }
}

/* Twice the laps with the cartridge's fuel lanes would have the long tracks run mostly on an empty tank.
   The lanes give as much more, to all twenty cars, as keeps the fuel of the longer race as tight as the
   original's: with N laps the car has its tank and N - 1 visits; with M it needs M / N times that. */
static uint32_t fuel_fill(void) {
    const unsigned laps = rd16(0x1F06);
    const unsigned was = bus_rd16(0x839515u + 2u * rd16(0x047B));  /* track_settings_load */
    unsigned length = 0;
    for (int i = 0; i < s_lanes; ++i) {
        length += s_lane[i].kind == 1 ? (unsigned)(s_lane[i].to - s_lane[i].from) : 0u;
    }
    const unsigned visit = length * 0x2000u / 130u * 256u;  /* a visit at a middling speed, 16.16 */
    if (laps <= was || was == 0 || visit == 0) {
        return 0x2000u;
    }
    const uint64_t tank = PLAYERS_FUEL + 1u;
    const uint64_t need = ((tank << 16) + (uint64_t)(was - 1u) * visit) * laps / was;
    const uint64_t each = (need - (tank << 16)) / (laps - 1u);
    const uint64_t fill = each * 0x2000u / visit;
    return fill < 0x2000u ? 0x2000u : (fill > 0x6000u ? 0x6000u : (uint32_t)fill);
}

/* The players' cars: the game gives them its own amount on a lane; the rest is added here. */
static void players_fuel(int first) {
    static const uint16_t k_record[2] = {0x0200, 0x02B3};
    for (int p = 0; p < first; ++p) {
        const uint32_t where = k_record[p] + 0x56u;
        uint32_t fuel = rd16(where) | (uint32_t)rd16(where + 2u) << 16;
        if (fuel > s_tank[p] && s_fill > 0x2000u) {
            const uint32_t full = (PLAYERS_FUEL + 1u) * 65536u - 1u;
            const uint64_t more = (uint64_t)(fuel - s_tank[p]) * (s_fill - 0x2000u) / 0x2000u;
            fuel = fuel + more < full ? (uint32_t)(fuel + more) : full;
            wr16(where, (uint16_t)fuel);
            wr16(where + 2u, (uint16_t)(fuel >> 16));
        }
        s_tank[p] = fuel;
    }
}

/* A part's word in one of the car's tables ($86:DCE1 engine power, ...). */
static uint16_t part_word(uint32_t table, unsigned level) {
    return bus_rd16(tg3000_rom(table) + 2u * level);
}

/* car_handling_load ($83:EA9B)'s words for a gearbox and a gear. */
static uint16_t gear_word(uint32_t table, const VhRival* r, unsigned gear) {
    const uint16_t i = (uint16_t)(2u * gear + part_word(0x86DAD9, r->part[VH_GEARBOX]));
    return bus_rd16(tg3000_rom(table) + i);
}

static uint32_t speed_of(uint32_t rev, uint16_t ratio) {
    return ((rev >> 8) & 0xFFFFu) * (uint32_t)(ratio >> 1) * 2u;
}

static uint32_t rev_of(uint32_t speed, uint16_t ratio) {
    return ratio != 0 ? (uint32_t)(((uint64_t)speed << 8) / ratio) : 0;
}

/* The road's bend at a segment (road_rows_build's word for $3AEC). */
int vh_bend(unsigned seg) {
    const uint16_t entry = (uint16_t)(((uint16_t)(seg << 2) >> 8) * 10u + bus_rd16(0x84A590u + 4u * rd16(0x047B)));
    const uint16_t w = bus_rd16(0x850000u + (uint16_t)((seg & 0x3Eu) + bus_rd16(0x840000u + entry)));
    return (int16_t)w;
}

/* The speed the tires hold on a bend: where the steering's most ($80 less speed x tires / 256,
   $83:F250) only answers the bend's push ($0229). A tenth more: the road's own width. */
unsigned vh_bend_speed(unsigned tire_level, unsigned seg, unsigned lap) {
    int most = 0;
    for (unsigned k = 1; k <= 5; ++k) {
        const int w = vh_bend((seg + k) % lap);
        const int b = w < 0 ? -w : w;
        most = b > most ? b : most;
    }
    const int left = 128 - most / 64;
    const unsigned tires = part_word(0x86DD41, tire_level);
    return left <= 8 ? 40u : (unsigned)(282 * left) / (tires != 0 ? tires : 64u);
}

static unsigned bend_speed(const VhRival* r, unsigned seg, unsigned lap) {
    return vh_bend_speed(r->part[VH_TIRES], seg, lap);
}

static const Lane* lane_ahead(int kind, unsigned seg, unsigned reach) {
    for (int i = 0; i < s_lanes; ++i) {
        if (s_lane[i].kind == kind && seg < s_lane[i].to && seg + reach >= s_lane[i].from) {
            return &s_lane[i];
        }
    }
    return NULL;
}

static void choose_line(int c, RaceCar* k, unsigned seg, unsigned lap) {
    if (k->hold != 0) {
        --k->hold;
        return;
    }
    k->hold = 8;
    int wish = k->line * 16;
    int pull = 1;
    /* a segment burns about 1/64 of a unit: does the tank last to the end of the race? */
    const int left = (int)rd16(0x1F06) - 1 - (int16_t)rd16(at(c, 0xFAD3));
    const uint32_t way = (uint32_t)(left > 0 ? left : 0) * lap + (lap - seg);
    const uint32_t need = way < 2600u ? way * k->care : 2600u * k->care;
    const Lane* lane = k->fuel < (need < (36u << 16) ? need : (36u << 16)) ? lane_ahead(1, seg, 40) : NULL;
    if (lane == NULL && k->damage > 0x5000) {
        lane = lane_ahead(2, seg, 40);
    }
    if (lane != NULL) {
        wish = lane->side;
        pull = 6;
    }
    const int side = (int16_t)rd16(at(c, 0xFABB));
    const int mine = (int16_t)rd16(at(c, 0xFACB));
    int best = wish, least = 1 << 30;
    for (int i = -3; i <= 4; ++i) {
        const int line = i == 4 ? wish : i * 0x40;
        int cost = pull * (line > wish ? line - wish : wish - line) + 2 * (line > side ? line - side : side - line);
        for (int o = 0; o < VH_CARS; ++o) {
            if (o == c) {
                continue;
            }
            const unsigned ahead = ((unsigned)rd16(at(o, 0xFAB6)) + lap - seg) % lap;
            const int gap = (int16_t)rd16(at(o, 0xFABB)) - line;
            if (ahead <= REACT && (int16_t)rd16(at(o, 0xFACB)) < mine + 2 && gap < ROOM && gap > -ROOM) {
                cost += 400 + 30 * (REACT - (int)ahead);
            }
        }
        if (cost < least) {
            least = cost;
            best = line;
        }
    }
    k->want = (int16_t)best;
}

/* One refresh of the car's engine: player_car_frame's sums ($83:ECF6-$83:F115). */
static void engine_step(const VhRival* r, RaceCar* k, bool throttle, bool brake) {
    const uint16_t drag = (uint16_t)(gear_word(0x86DB99, r, k->gear) - part_word(0x86DCED, r->part[VH_ENGINE]));
    if (k->fuel != 0) {
        const uint32_t burn = (((k->rev >> 8) & 0xFFFFu) * 0x3000u) >> 16;
        k->fuel = k->fuel > burn ? k->fuel - burn : 0;
    }
    if (throttle) {
        uint32_t power = part_word(0x86DCE1, r->part[VH_ENGINE]);
        if (k->nitro != 0) {
            power += part_word(0x86DD29, r->part[VH_BOOST]);
        }
        if (!k->clutch) {
            power >>= 1;
        }
        const uint32_t push = (power * gear_word(0x86DBEB, r, k->gear)) >> 8;
        k->rev += push < 0x7FFFu ? push : 0x7FFFu;
    }
    const uint64_t w = (k->rev >> 8) & 0xFFFFu;
    const uint32_t air = (uint32_t)((w * w * drag) >> 24) + drag;
    k->rev = k->rev > air ? k->rev - air : 0;
    if (!k->clutch) {
        k->idle = k->idle > 4096u ? k->idle - 4096u : 0;
        k->clutch = k->idle <= k->rev;
    }
    const uint16_t ratio = gear_word(0x86DAF5, r, k->gear);
    k->speed = speed_of(k->rev, ratio);
    const uint32_t revs = (k->rev >> 8) & 0xFFFFu;
    const int shift = revs >= gear_word(0x86DC3D, r, k->gear) ? 1 : (revs < gear_word(0x86DC8F, r, k->gear) ? -1 : 0);
    if (shift > 0 || (shift < 0 && k->gear != 0)) {
        k->gear = (uint8_t)(k->gear + shift);
        k->rev = rev_of(k->speed, gear_word(0x86DAF5, r, k->gear));
    }
    uint32_t slow = brake ? 0x100u : 0;
    if (k->speed >= (16u << 16)) {
        slow += (k->fuel == 0 ? 0x80u : 0) + (uint32_t)(k->damage >> 10);
    }
    const uint32_t loss = slow * gear_word(0x86DB47, r, k->gear);
    k->rev = k->rev > loss ? k->rev - loss : 0;
}

/* The cars with a player's record: one, or two with the screen split (contact_slot's test). */
static int players(void) {
    return (rd16(0x03DC) & 0x0003) != 0 ? 2 : 1;
}

static void race_start(int first) {
    lanes_read();
    for (int c = 1; c < VH_CARS && s_test_parts >= 0; ++c) {
        s_field.car[c].items = 3;
        for (int p = VH_PARTS - 1, v = s_test_parts; p >= 0; --p, v /= 10) {
            s_field.car[c].part[p] = (uint8_t)(v % 10 > 5 ? 5 : v % 10);
        }
    }
    memset(s_car, 0, sizeof s_car);
    s_fill = fuel_fill();
    s_tank[0] = s_tank[1] = UINT32_MAX;  /* (the first step only looks) */
    if (first == 2 && (rd16(0x03DC) & 0x0030) != 0x0030) {
        /* 1 PLAYER SPLIT: the second car has a player's record and the computer's hands. The game gives
           it the player's parts and the next engine (race_state_reset); here it has rival 1's own. */
        for (int p = 0; p < VH_PARTS; ++p) {
            wr8(0x03C2u + (unsigned)p, s_field.car[1].part[p]);
        }
    }
    for (int c = first; c < VH_CARS; ++c) {
        RaceCar* k = &s_car[c];
        k->fuel = (PLAYERS_FUEL + 1u) * 65536u - 1u;
        k->idle = IDLE;
        k->nitros = NITROS;
        k->warps = NITROS;
        k->line = (int8_t)((int)rnd(21) - 10);
        k->care = (uint16_t)(1050 + rnd(400));
        k->want = (int16_t)rd16(at(c, 0xFABB));
    }
    if (s_trace) {
        printf("very hard mod: race track %u laps %u lanes", rd16(0x047B), rd16(0x1F06));
        for (int i = 0; i < s_lanes; ++i) {
            printf(" %s %u-%u", s_lane[i].kind == 1 ? "fuel" : "repair", s_lane[i].from, s_lane[i].to);
        }
        printf(" fill %u\n", (unsigned)s_fill);
        fflush(stdout);
    }
}

/* A nitro is worth most on a clear straight; the last ones are not taken home. */
static int spare(int left, int c) {
    const int laps = rd16(0x1F06);
    const int done = (int16_t)rd16(at(c, 0xFAD3));
    return left - (laps > 0 ? NITROS * (laps - 1 - done) / laps : 0);  /* less those for the laps to come */
}

static bool wants_nitro(const RaceCar* k, int c, unsigned limit, unsigned speed) {
    if (k->nitros == 0 || k->nitro != 0) {
        return false;
    }
    if (k->fuel == 0 && speed < 45) {
        return rnd(60) == 0;  /* an empty tank holds a slow car at a crawl: the nitro gets it away */
    }
    if (speed < 60 || limit < speed + 25) {
        return false;
    }
    return spare(k->nitros, c) > 0 && rnd(120) == 0;
}

/* A slower car right ahead, on its own line: what the Jump is for. */
static bool blocked(int c, unsigned seg, unsigned lap) {
    const int side = (int16_t)rd16(at(c, 0xFABB));
    const int mine = (int16_t)rd16(at(c, 0xFACB));
    for (int o = 0; o < VH_CARS; ++o) {
        const unsigned ahead = ((unsigned)rd16(at(o, 0xFAB6)) + lap - seg) % lap;
        const int gap = (int16_t)rd16(at(o, 0xFABB)) - side;
        if (o != c && ahead >= 1 && ahead <= 4 && gap < 0x40 && gap > -0x40 && (int16_t)rd16(at(o, 0xFACB)) + 3 < mine) {
            return true;
        }
    }
    return false;
}

static void trace_item(int c, const char* what, unsigned seg, unsigned lap) {
    if (s_trace) {
        printf("very hard mod: rival %d %s, %u segments ahead of player 1\n", c, what,
               (seg + lap - rd16(at(0, 0xFAB6))) % lap);
    }
}

/* The Jump, the player's own ($83:F423): the height table $86:CB54 walked from $86:DCF7's step to
   $86:DD03's at $86:DD1B's rate. The game draws the car at that height, and two cars at different
   heights do not touch (car_pair_contact). */
static void jump_step(const VhRival* r, RaceCar* k, int c, unsigned seg, unsigned lap) {
    if (k->air == 0) {
        if ((r->items & 1u) == 0 || k->speed < (60u << 16) || k->warp != 0 || !blocked(c, seg, lap) || rnd(10) != 0) {
            return;
        }
        k->air = part_word(0x86DCF7, 1);
        trace_item(c, "jumps", seg, lap);
    } else {
        k->air = (uint16_t)(k->air + part_word(0x86DD1B, 1));
        if (k->air >= part_word(0x86DD03, 1)) {
            k->air = 0;
        }
    }
    wr16(at(c, 0xFABF), k->air != 0 ? bus_rd16(0x86CB54u + 2u * (k->air >> 8)) : 0);
}

/* The Warp, the player's own ($83:EB6E, car_track_step): the speed rises by 4 a refresh to at most 256
   for $20 refreshes and falls back to the car's; no car touches it meanwhile ($FADE bit 3). */
static void warp_step(const VhRival* r, RaceCar* k, int c) {
    if (k->warp == 0) {
        if ((r->items & 2u) == 0 || k->speed < (60u << 16) || k->air != 0 || spare(k->warps, c) <= 0 || rnd(400) != 0) {
            return;
        }
        --k->warps;
        k->warp = (uint16_t)(k->speed >> 16);
        k->warp_left = 0x20;
        trace_item(c, "warps", rd16(at(c, 0xFAB6)), rd16(0x019A));
        wr16(at(c, 0xFADE), (uint16_t)(rd16(at(c, 0xFADE)) | 0x0008));
        return;
    }
    if (k->warp_left != 0) {
        --k->warp_left;
        k->warp = (uint16_t)(k->warp + 4u < 0x0100u ? k->warp + 4u : 0x0100u);
    } else {
        k->warp = (uint16_t)(k->warp - 4u);
        if (k->warp <= (k->speed >> 16)) {
            k->warp = 0;
            wr16(at(c, 0xFADE), (uint16_t)(rd16(at(c, 0xFADE)) & ~0x0008));
        }
    }
}

static void hurt(int c, unsigned amount) {
    static const uint16_t k_damage[2] = {0x025A, 0x030D};
    const bool two = (rd16(0x03DC) & 0x0003) != 0;
    if (c == 0 || (c == 1 && two)) {  /* a player's record: its own armor */
        const unsigned armor = part_word(0x86DD4D, rd8(c == 0 ? 0x0396 : 0x03C5));
        const unsigned sum = rd16(k_damage[c]) + amount * armor / 32768u;
        wr16(k_damage[c], (uint16_t)(sum > 0xFFFF ? 0xFFFF : sum));
    } else {
        const unsigned sum = s_car[c].damage + amount * part_word(0x86DD4D, s_field.car[c].part[VH_ARMOR]) / 32768u;
        s_car[c].damage = (uint16_t)(sum > 0xFFFF ? 0xFFFF : sum);
    }
}

/* What a bump costs: the one that ran into the other more, and more the faster it came. */
static void bump(int behind, int ahead, int gap) {
    const unsigned hit = 0x0600u + 0x0080u * (unsigned)(gap > 0 ? gap : 0);
    hurt(behind, hit);
    hurt(ahead, hit / 2u);
    if (s_trace) {
        printf("very hard mod: car %d ran into car %d, %d faster\n", behind, ahead, gap);
    }
}

void vh_rivals_contact(uint16_t x, uint16_t y) {
    const int a = x / CAR_SIZE, b = y / CAR_SIZE;
    const int n = players();
    if (!s_racing || a >= VH_CARS || b >= VH_CARS || a == b || (a >= n && b >= n)) {
        return;  /* two rivals: rivals_bumped */
    }
    /* the speeds were just swapped: the one behind now has the slower */
    bump(a, b, (int16_t)rd16(at(b, 0xFACB)) - (int16_t)rd16(at(a, 0xFACB)));
}

/* Two rivals that touched since the last step: the game swaps their speeds and tells nobody (its sound
   is for the players' cars). Each then has the speed last written for the other. */
static void rivals_bumped(int first) {
    for (int a = first; a < VH_CARS; ++a) {
        const uint16_t now = rd16(at(a, 0xFACB));
        if (now == s_car[a].written) {
            continue;
        }
        for (int b = a + 1; b < VH_CARS; ++b) {
            if (now == s_car[b].written && rd16(at(b, 0xFACB)) == s_car[a].written) {
                const int gap = (int)s_car[a].written - (int)now;  /* a was the faster: it was behind */
                bump(gap > 0 ? a : b, gap > 0 ? b : a, gap > 0 ? gap : -gap);
                break;
            }
        }
    }
}

/* One refresh's worth of a rival. */
static void rival_step(const VhRival* r, RaceCar* k, int c, unsigned seg, unsigned lap) {
    const unsigned speed = k->speed >> 16;
    const unsigned limit = bend_speed(r, seg, lap);
    if (wants_nitro(k, c, limit, speed)) {
        --k->nitros;
        k->nitro = part_word(0x86DD35, r->part[VH_BOOST]);
    }
    /* it meets the roadside, as a player does; not with an empty tank: the car would not pull away again */
    if (limit < 2 * speed && speed > 60 && k->fuel != 0 && rnd(MISTAKE) == 0) {
        const unsigned armor = part_word(0x86DD4D, r->part[VH_ARMOR]);
        const unsigned sum = k->damage + speed * 128u * armor / 32768u;  /* track_object_hit: damage, half the speed */
        k->damage = (uint16_t)(sum > 0xFFFF ? 0xFFFF : sum);
        k->rev /= 2;
        k->speed /= 2;
    }
    engine_step(r, k, speed <= limit, speed > limit + 8);
    if (k->nitro != 0) {
        --k->nitro;
    }
    jump_step(r, k, c, seg, lap);
    warp_step(r, k, c);
    const int side = (int16_t)rd16(at(c, 0xFABB));
    for (int i = 0; i < s_lanes && k->air == 0; ++i) {
        const Lane* l = &s_lane[i];
        const int off = side - l->side;
        if (seg < l->from || seg >= l->to || off >= l->half || off <= -(int)l->half) {
            continue;
        }
        if (l->kind == 1) {
            const uint32_t full = (PLAYERS_FUEL + 1u) * 65536u - 1u;
            k->fuel = k->fuel + s_fill < full ? k->fuel + s_fill : full;
        } else {
            k->damage = k->damage > 0x0200 ? (uint16_t)(k->damage - 0x0200) : 0;
        }
    }
    choose_line(c, k, seg, lap);
}

void vh_rivals_car_step(uint16_t record) {
    const int c = record / CAR_SIZE, first = players();
    if (c < first || c >= VH_CARS) {
        return;
    }
    if (!s_racing) {
        s_racing = true;
        race_start(first);
    }
    const unsigned lap = rd16(0x019A);
    const unsigned seg = rd16(at(c, 0xFAB6));
    if (rd16(0x1ECE) != 0 || lap == 0) {  /* the countdown */
        return;
    }
    if (c == first) {
        players_fuel(first);
        rivals_bumped(first);  /* the game steps the cars in their order: this is the step's first rival */
    }
    if (seg >= lap) {
        return;  /* passing the line: the game turns it into a lap this step */
    }
    const VhRival* r = &s_field.car[c];
    RaceCar* k = &s_car[c];
    const uint16_t now = rd16(at(c, 0xFACB));
    if (now != k->written && now < 0x8000) {  /* a contact gave it another car's speed, or the Attractor less */
        k->speed = (uint32_t)(((uint64_t)now << 24) / r->skill);
        k->rev = rev_of(k->speed, gear_word(0x86DAF5, r, k->gear));
    }
    /* as many refreshes as this step of the game stands for, as the player's car ($1E9E) */
    for (unsigned n = rd16(0x1E9E) < 8 ? rd16(0x1E9E) : 8; n != 0; --n) {
        rival_step(r, k, c, seg, lap);
    }
    /* the steering: towards the line, at most what the player's own wheel gives at this speed */
    if (!whiteout_mod_dazzled(c)) {
        const int grip = 64 * (128 - (int)((k->speed >> 16) * part_word(0x86DD41, r->part[VH_TIRES]) / 256u));
        const int most = grip < 0x300 ? 0x300 : (grip > 0x0E00 ? 0x0E00 : grip);
        const int turn = (k->want - (int16_t)rd16(at(c, 0xFABB))) * 40;
        wr16(at(c, 0xFADB), (uint16_t)(int16_t)(turn > most ? most : (turn < -most ? -most : turn)));
    }
    const uint32_t out = (uint32_t)(((uint64_t)k->speed * r->skill) >> 8);
    k->written = k->warp != 0 ? k->warp : (uint16_t)(out >> 16);
    wr16(at(c, 0xFACB), k->written);
    wr16(at(c, 0xFAC9), (uint16_t)out);
    wr16(at(c, 0xFAD7), k->written);  /* car_road_step tends to this: nothing left for it to add */
    wr16(at(c, 0xFAD9), 0);
    wr16(at(c, 0xFAE6), 0);
    wr16(at(c, 0xFAE8), 0);
}

void vh_rivals_race_trace(unsigned long frame) {
    if (!s_trace || !s_racing || frame % 60 != 0) {
        return;
    }
    printf("very hard mod: at %lu", frame);
    for (int c = players(); c < VH_CARS; ++c) {
        const RaceCar* k = &s_car[c];
        printf(" %d:%d+%u/%u/%u/%u/%u/%d", c, (int)(int16_t)rd16(at(c, 0xFAD3)), (unsigned)rd16(at(c, 0xFAB6)),
               (unsigned)k->written, (unsigned)(k->fuel >> 16), (unsigned)(k->damage >> 8), (unsigned)k->nitros,
               (int)(int16_t)rd16(at(c, 0xFABB)));
    }
    printf("\n");
}

void vh_rivals_race_over(void) {
    s_racing = false;
}

/* ---- the balance, simulated (--very-hard-season SEEDS PACE): developers ---- */

/* Segments a car covers alone in `time` refreshes of the track in $047B. */
static unsigned long solo(const VhRival* r, unsigned time) {
    RaceCar k;
    memset(&k, 0, sizeof k);
    k.fuel = 30u << 16;
    k.clutch = true;
    uint64_t way = 0;
    for (unsigned t = 0; t < time; ++t) {
        const unsigned limit = bend_speed(r, (unsigned)(way >> 24) % 600u, 600u);
        const unsigned speed = k.speed >> 16;
        k.fuel = 30u << 16;
        engine_step(r, &k, speed <= limit, speed > limit + 8);
        way += (uint64_t)k.speed * r->skill >> 8;
    }
    return (unsigned long)(way >> 16);
}

void vh_rivals_season(int seeds, int pace, int least) {
    s_sim = true;
    s_try = least;
    for (int seed = 1; seed <= seeds; ++seed) {
        for (unsigned i = 0; i < 0x16; ++i) {
            wr8(0x0368u + i, bus_rd8(0x8385ABu + i));  /* results_init's counts */
        }
        wr16(0x036C, 0);
        wr16(0x03DC, 0x0210);
        wr16(0x0024, (uint16_t)(seed * 977));
        vh_rivals_new(0);
        s_field.car[0].skill = (uint8_t)pace;
        s_field.car[0].taste = 0;
        s_field.car[0].thrift = 128;
        int won[VH_CARS] = {0}, outs = 0;
        unsigned points[VH_CARS] = {0}, failed = 0;
        for (uint16_t track = 0; track < 47; ++track) {
            wr16(0x0444, track);
            wr16(0x047B, track);
            if (bus_rd8(0x85D55Fu + track) != 0) {  /* result_tally, result_slot_step at hard */
                const uint16_t list = bus_rd16(0x85D590u + 0x44u + rd16(0x036C));
                wr8(0x036Eu + list, (uint8_t)(rd8(0x036Eu + list) + 1u));
                wr16(0x036C, (uint16_t)(rd16(0x036C) + 4u));
            }
            vh_rivals_shop();
            int tries = 0;
        again:;
            unsigned long way[VH_CARS];
            unsigned keep[VH_CARS];
            memcpy(keep, points, sizeof keep);
            for (int c = 0; c < VH_CARS; ++c) {
                way[c] = solo(&s_field.car[c], 2400) * (985u + rnd(31)) / 1000u;  /* the day's luck */
            }
            unsigned long most = 0, low = ~0ul;
            bool out_now = false;
            for (int p = 0; p < VH_CARS; ++p) {
                int b = -1;
                for (int c = 0; c < VH_CARS; ++c) {
                    if (way[c] != ~0ul && (b < 0 || way[c] > way[b])) {
                        b = c;
                    }
                }
                wr8(0x0446u + (unsigned)p, (uint8_t)b);
                if (b == 0) {
                    const VhRival* r = &s_field.car[0];
                    if (seed == 1 && p < 10) {
                        printf("season: track %2u place %2d way %lu", track, p + 1, way[0]);
                        printf(" parts %d%d%d%d%d credits %lu", r->part[0], r->part[1], r->part[2], r->part[3],
                               r->part[4], (unsigned long)r->credits);
                    }
                    outs += p >= 10;
                    out_now = p >= 10;
                } else {
                    most = way[b] > most ? way[b] : most;
                    low = way[b] < low ? way[b] : low;
                }
                static const uint8_t k_points[8] = {10, 8, 6, 5, 4, 3, 2, 1};
                points[b] += p < 8 ? k_points[p] : 0u;
                won[b] += p == 0;
                way[b] = ~0ul;
            }
            if (seed == 1 && !out_now) {
                unsigned sum[3] = {0};
                for (int c = 1; c < VH_CARS; ++c) {
                    for (int i = 0; i < 3; ++i) {
                        sum[i] += s_field.car[c].part[i];
                    }
                }
                printf(" | rivals way %lu..%lu engine %.1f tires %.1f gearbox %.1f\n", low, most, sum[0] / 19.0,
                       sum[1] / 19.0, sum[2] / 19.0);
            }
            if (out_now && ++tries < 6) {  /* the championship over: taken up again from the save */
                memcpy(points, keep, sizeof points);
                goto again;
            }
            vh_rivals_prizes();
            if (track == 46 || bus_rd8(0x84A241u + track) != bus_rd8(0x84A240u + track)) {
                int before = 0;
                for (int c = 1; c < VH_CARS; ++c) {
                    before += points[c] > points[0];
                }
                failed += before >= 5;
                memset(points, 0, sizeof points);
            }
        }
        int best = 1;
        for (int c = 1; c < VH_CARS; ++c) {
            best = won[c] > won[best] ? c : best;
        }
        printf("season: seed %d pace %d player won %d, out of the first ten %d, systems failed %u of 12; best rival won %d\n",
               seed, pace, won[0], outs, failed, won[best]);
    }
    s_sim = false;
}
