// SPDX-License-Identifier: GPL-3.0-or-later

/* See very_hard_rivals.h. A saved module (port/platform/savestate_*.ld). */

#include "very_hard_rivals.h"

#include <stdio.h>
#include <string.h>

#include "bonus_helper.h"
#include "savestate.h"
#include "tg3000.h"
#include "whiteout_mod.h"

enum {
    CAR_SIZE = 0x35,
    PLAYERS_FUEL = 0x28,
    LANES = 24,
    NITROS = 4,               /* a race's, the player's own count */
    REACT = 10,               /* road segments ahead it looks for a slower car */
    ROOM = 0x50,              /* two cars side by side (car_pair_contact: $40) */
    /* The least a race pays, to all twenty cars alike. With the cartridge's prizes alone the field
       splits in two, most rivals ending the 47 tracks with nearly their first car; 10,000 is not
       enough, 30,000 is (--very-hard-season). Only the eighth place on is paid more than before. */
    LEAST = 30000,
    MISTAKE = 9000,           /* refreshes in bends for one mistake */
    STRIP = 55,               /* the speed on a lane it needs to fill from */
    SKIPPED = 75000,          /* a race a star's name skips (money_skip_bonus) */
};

typedef struct {
    uint32_t rev;       /* 16.16, D+$16/$18 */
    uint32_t speed;     /* 16.16, D+$0E/$10: before the rival's own skill */
    uint32_t idle;      /* 16.16, D+$12/$14 until the clutch is in: the revs held at the line */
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
    uint8_t bonus;      /* the secret bonuses still its own, the player's bits (+$7C) */
    bool home;          /* over the line of the last lap */
    uint8_t luck;       /* the race's own: when its nitros come, 0-63 */
    uint16_t care;      /* the fuel it counts for a segment, 1/65536 of a unit */
} RaceCar;

typedef struct {
    uint16_t from, to;  /* segments */
    int16_t side;
    uint16_t half;
    uint8_t kind;       /* 1 fuel, 2 repair (D+$53) */
} Lane;

/* ---- the drivers ----

   One style for each of the cartridge's nineteen names, in their order ($8A:9DEE), the same in every
   championship: how a driver shops and races, never how fast its car is (one unit of speed more in the
   bends put five names in front of the rest: 96 races). All have the player's engine
   and begin with the same car, so who grows is up to the races. */

enum { AT_START, EARLY, EVEN, LATE, FIGHT };  /* when the nitros are spent */

typedef struct {
    uint8_t like[VH_PARTS];  /* engine, tires, gearbox, armor, boost: what it wants most in the shop */
    uint8_t thrift;          /* how long it saves for a better part, 0-255 */
    uint8_t wish;            /* the items it wants: bit 0 the Jump, bit 1 the Warp */
    uint8_t nitro;
    uint8_t start;           /* the revs it has at the green light, 1/8: 2 refreshes of wait each */
    int8_t line;             /* the line it likes, 1/16 of the road's units */
} Style;

static const Style k_style[VH_CARS] = {
    {{16, 8, 9, 3, 7}, 20, 0, AT_START, 4, -6},   /* engine first, spends it all, off the line with a nitro */
    {{13, 14, 10, 5, 4}, 200, 1, EVEN, 2, 4},     /* the saver: tires and engine, the Jump */
    {{9, 7, 8, 5, 1}, 20, 0, LATE, 2, 0},         /* a little of each, spends at once, strikes late */
    {{12, 10, 13, 8, 2}, 120, 0, EVEN, 2, 8},     /* gearbox, then engine and armor, patient */
    {{14, 10, 11, 2, 8}, 130, 1, FIGHT, 2, -3},   /* engine and boost, the Jump, fights */
    {{12, 16, 14, 5, 4}, 100, 0, LATE, 2, 6},     /* tires and gearbox, strikes late */
    {{17, 12, 10, 5, 2}, 120, 2, EARLY, 2, -8},   /* engine, leads from the front */
    {{9, 13, 20, 4, 7}, 90, 1, FIGHT, 2, 2},      /* gearbox above all, the Jump, fights */
    {{14, 18, 11, 1, 8}, 70, 2, LATE, 2, -2},     /* tires above all, the Warp, strikes late */
    {{14, 12, 14, 6, 2}, 15, 0, EVEN, 2, 9},      /* engine and gearbox, never saves */
    {{11, 13, 11, 5, 6}, 110, 1, EARLY, 2, -5},   /* tires, a bit of all, the Jump, early */
    {{20, 10, 16, 5, 1}, 140, 0, LATE, 2, 1},     /* the big engine and its gearbox, strikes late */
    {{11, 12, 11, 2, 7}, 120, 3, AT_START, 4, 5}, /* even, boost and both items, off the line with a nitro */
    {{13, 15, 13, 7, 3}, 110, 0, FIGHT, 2, -7},   /* grip first, some armor, fights */
    {{19, 11, 11, 4, 3}, 80, 0, EARLY, 2, 7},     /* engine above all, early */
    {{13, 13, 10, 5, 1}, 110, 2, EVEN, 2, -1},    /* engine and tires, the Warp */
    {{13, 18, 11, 4, 3}, 100, 1, AT_START, 4, -9},/* tires, the Jump, first away */
    {{7, 9, 17, 4, 5}, 190, 3, FIGHT, 2, 3},      /* gearbox above all, saves, both items, fights */
    {{16, 12, 14, 1, 3}, 180, 1, LATE, 2, -4},    /* engine, saves long, the Jump, strikes late */
    {{12, 12, 12, 4, 4}, 128, 0, EVEN, 2, 0},     /* nobody's: the season simulated */
};

static bool s_trace PORT_UNSAVED = false;
static int s_test_parts PORT_UNSAVED = -1;  /* --very-hard-parts: five digits, every rival's */

static unsigned s_seed PORT_UNSAVED = 0;    /* --very-hard-seed */

static VhField s_field;
static RaceCar s_car[VH_CARS];
static Lane s_lane[LANES];
static int s_lanes;
static bool s_racing;

VhField* vh_rivals_field(void) {
    return &s_field;
}

void vh_rivals_test_parts(int digits) {
    s_test_parts = digits;
}

void vh_rivals_seed(unsigned seed) {
    s_seed = seed;
}

void vh_rivals_trace(bool on) {
    s_trace = on;
}

/* The cars with a player's record: one, or two with the screen split (contact_slot's test). */
static int players(void) {
    return (rd16(0x03DC) & 0x0003) != 0 ? 2 : 1;
}

/* (the season simulated for the balance has car 0 shop and earn too) */
static bool s_sim PORT_UNSAVED = false;

/* A car's style, by the name the results give it: the cartridge's names begin after the players'.
   1 PLAYER SPLIT's second car has no name of theirs: the last style, which no other car has then. */
static const Style* style_of(int c) {
    const int name = s_sim ? (c == 0 ? VH_CARS - 1 : c - 1) : c - players();
    return &k_style[name >= 0 ? name : VH_CARS - 2];
}

bool vh_rivals_burning(int c) {
    return s_racing && c >= players() && c < VH_CARS && s_car[c].nitro != 0;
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
    s_field.rng = 0x3000u + (s_seed != 0 ? s_seed * 7919u : rd16(0x0024)) * 65537u;
    for (int c = 0; c < VH_CARS; ++c) {
        VhRival* r = &s_field.car[c];
        r->credits = skipped * SKIPPED;
    }
    /* The first race's grid: the cartridge always has the same one ($0446, the last place first), and
       among equal cars the front is worth much. The rivals draw lots; the players still start last. */
    unsigned place[VH_CARS];
    unsigned n = 0;
    for (unsigned i = 0; i < VH_CARS; ++i) {
        const uint8_t car = rd8(0x0446u + i);
        if (car >= players() && car < VH_CARS) {
            place[n++] = 0x0446u + i;
        }
    }
    for (; n > 1; --n) {
        const unsigned o = place[rnd(n)], i = place[n - 1];
        const uint8_t a = rd8(i);
        wr8(i, rd8(o));
        wr8(o, a);
    }
}

static int s_try PORT_UNSAVED = 0;  /* the season's: a least prize for all, or (negative) from the tenth on */

/* (the season simulated: each bonus as often as in races run by the test driver) */
static unsigned sim_bonus(int c) {
    unsigned bits = 0;
    (void)c;
    bits |= rnd(100) < 39 ? 1u << BONUS_NITRO : 0;
    bits |= rnd(100) < 15 ? 1u << BONUS_NO_RAM : 0;
    bits |= rnd(100) < 24 ? (1u << BONUS_NO_OBJECT) | (1u << BONUS_ON_ROAD) : 0;
    return bits;
}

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
        /* the secret bonuses, as the player's: whatever the place */
        unsigned bonus = s_sim ? sim_bonus(c) : s_car[c].bonus;
        if (!s_sim && !s_car[c].home && s_car[c].nitros + s_car[c].nitro != 0) {
            bonus |= 1u << BONUS_NITRO;  /* the race ends with the players': it had one for the line still */
        }
        for (int i = 0; i < BONUS_COUNT && (c != 0 || s_sim); ++i) {
            prize += (bonus & (1u << i)) != 0 ? bonus_helper_value(i) : 0;
        }
        s_field.car[c].credits += prize;
        if (s_trace && !s_sim) {
            printf("very hard mod: driver %d place %d bonuses %02X paid %lu\n", c, p + 1, bonus, (unsigned long)prize);
        }
    }
}

void vh_rivals_shop(void) {
    for (int c = s_sim ? 0 : 1; c < VH_CARS; ++c) {
        VhRival* r = &s_field.car[c];
        const Style* st = style_of(c);
        bool saving = false;
        for (int i = 0; i < 2; ++i) {  /* the items it wants, once the shop has them */
            const int list = i == 0 ? 6 : 8;
            if ((st->wish & ~r->items & (1u << i)) == 0 || rd8(0x036Eu + (unsigned)list) == 0) {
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
                    const int need = 12 - 2 * lead;
                    uint32_t like = (uint32_t)st->like[p] * (uint32_t)(need > 1 ? need : 1);
                    like = like * (75u + rnd(51));  /* a leaning, not a script */
                    const uint32_t worth = like * (uint32_t)(l - r->part[p]) * 100u / (pr / 100u + 1000u);
                    const bool saves = pr > r->credits && pr <= r->credits + st->thrift * 200u;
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

bool vh_lane_ahead(int kind, unsigned seg, unsigned reach, int* side) {
    const Lane* l = s_racing ? lane_ahead(kind, seg, reach) : NULL;
    if (l != NULL) {
        *side = l->side;
    }
    return l != NULL;
}

/* The fuel a rival wants now: to the end of the race, or to the next lane's far end if that is nearer.
   `seg` on a lane looks past it. */
static uint32_t fuel_wanted(int c, const RaceCar* k, unsigned seg, unsigned lap) {
    const int left = (int)rd16(0x1F06) - 1 - (int16_t)rd16(at(c, 0xFAD3));
    uint32_t way = (uint32_t)(left > 0 ? left : 0) * lap + (lap - seg);
    for (int i = 0; i < s_lanes; ++i) {
        const Lane* l = &s_lane[i];
        if (l->kind != 1) {
            continue;
        }
        const bool here = seg >= l->from && seg < l->to;
        const uint32_t to = l->to + (here || seg >= l->to ? lap : 0u) - seg;
        way = to < way ? to : way;
    }
    const uint32_t need = way < 2600u ? way * k->care : 2600u * k->care;
    return need < (39u << 16) ? need : 39u << 16;
}

static const Lane* lane_under(int c, unsigned seg) {
    const int side = (int16_t)rd16(at(c, 0xFABB));
    for (int i = 0; i < s_lanes; ++i) {
        const Lane* l = &s_lane[i];
        const int off = side - l->side;
        if (seg >= l->from && seg < l->to && off < l->half && off > -(int)l->half) {
            return l;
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
    const Lane* lane = k->fuel < fuel_wanted(c, k, seg, lap) ? lane_ahead(1, seg, 40) : NULL;
    if (lane == NULL && k->damage > 0x2800) {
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

static void race_start(int first) {
    lanes_read();
    for (int c = 1; c < VH_CARS && s_test_parts >= 0; ++c) {
        s_field.car[c].items = 3;
        for (int p = VH_PARTS - 1, v = s_test_parts; p >= 0; --p, v /= 10) {
            s_field.car[c].part[p] = (uint8_t)(v % 10 > 5 ? 5 : v % 10);
        }
    }
    memset(s_car, 0, sizeof s_car);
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
        /* The throttle held while the light is red costs a player up to 144 refreshes: the car stands
           until the revs held, 9 at most, have run down (player_car_frame). These know it. */
        k->idle = ((uint32_t)style_of(c)->start * 2u + rnd(12)) << 13;
        k->nitros = NITROS;
        k->bonus = (1u << BONUS_NO_RAM) | (1u << BONUS_NO_OBJECT) | (1u << BONUS_ON_ROAD);  /* race_state_reset's $001C */
        k->warps = NITROS;
        k->line = (int8_t)(style_of(c)->line + (int)rnd(5) - 2);
        k->luck = (uint8_t)rnd(64);
        k->care = (uint16_t)(1050 + rnd(400));
        k->want = (int16_t)rd16(at(c, 0xFABB));
    }
    if (s_trace) {
        printf("very hard mod: grid, the last first:");
        for (unsigned i = 0; i < VH_CARS; ++i) {
            printf(" %u", rd16(0x1E6Au + 2u * i) / CAR_SIZE);
        }
        printf("\n");
        printf("very hard mod: race track %u laps %u lanes", rd16(0x047B), rd16(0x1F06));
        for (int i = 0; i < s_lanes; ++i) {
            printf(" %s %u-%u", s_lane[i].kind == 1 ? "fuel" : "repair", s_lane[i].from, s_lane[i].to);
        }
        printf("\n");
        fflush(stdout);
    }
}

/* A nitro is worth most on a clear straight; the last ones are not taken home. */
static int spare(int left, int c) {
    const int laps = rd16(0x1F06);
    const int done = (int16_t)rd16(at(c, 0xFAD3));
    return left - (laps > 0 ? NITROS * (laps - 1 - done) / laps : 0);  /* less those for the laps to come */
}

/* The nearest car ahead, in segments. */
static unsigned next_ahead(int c, unsigned seg, unsigned lap) {
    unsigned least = lap;
    for (int o = 0; o < VH_CARS; ++o) {
        const unsigned ahead = ((unsigned)rd16(at(o, 0xFAB6)) + lap - seg) % lap;
        if (o != c && ahead != 0 && ahead < least) {
            least = ahead;
        }
    }
    return least;
}

/* How many of the four its style lets it have spent by now. All burn one early, off the line or in the
   first lap: one who does not is shut in behind the others for the rest of the race. */
static int nitros_by_now(const Style* st, const RaceCar* k, int c, unsigned seg, unsigned lap) {
    const int laps = rd16(0x1F06);
    const int done = (int16_t)rd16(at(c, 0xFAD3));
    /* the patient know what a nitro still burning at the line pays, and keep one for it */
    const bool waits = st->nitro == LATE || st->nitro == EVEN;
    const int most = waits && (done < laps - 1 || (lap - seg > 150 && lap > 200)) ? NITROS - 1 : NITROS;
    if (laps <= 0 || done >= laps - 1) {
        return most;  /* the last lap: none is taken home */
    }
    const int way = done < 0 ? 0 : (int)(256u * ((unsigned)done * lap + seg) / ((unsigned)laps * lap));
    int now = 1 + (4 * way + k->luck) / 256;
    if (st->nitro == EARLY) {
        now = (8 * way + 128 + 2 * k->luck) / 256;
    } else if (st->nitro == LATE) {
        now = way < 60 + k->luck ? 1 : 2 + (way - 60 - k->luck) / 40;
    }
    return now < most ? now : most;
}

static bool wants_nitro(const Style* st, const RaceCar* k, int c, unsigned limit, unsigned speed, unsigned seg, unsigned lap) {
    if (k->nitros == 0 || k->nitro != 0) {
        return false;
    }
    if (k->fuel == 0 && speed < 45) {
        return rnd(60) == 0;  /* an empty tank holds a slow car at a crawl: the nitro gets it away */
    }
    const bool start = st->nitro == AT_START && k->nitros == NITROS && speed > 8;  /* off the line with it */
    if ((speed < 60 && !start) || limit < speed + 25 || NITROS - k->nitros >= nitros_by_now(st, k, c, seg, lap)) {
        return false;
    }
    if (st->nitro == FIGHT && next_ahead(c, seg, lap) > 12) {
        return rnd(1200) == 0;
    }
    return rnd(90) == 0;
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
    s_car[behind].bonus &= (uint8_t)~(1u << BONUS_NO_RAM);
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
    const Style* st = style_of(c);
    const unsigned speed = k->speed >> 16;
    unsigned limit = bend_speed(r, seg, lap);
    const Lane* under = k->air == 0 ? lane_under(c, seg) : NULL;
    if (under != NULL && speed > 0) {
        /* the lane gives by the time on it: the foot off only if what is left of it, at this speed, is too little */
        const uint32_t time = (uint32_t)(under->to - seg) * 256u / speed;
        if (under->kind == 1 ? k->fuel + time * 0x2000u < fuel_wanted(c, k, seg, lap) : k->damage > 0x5000u + time * 0x0200u) {
            limit = limit < STRIP ? limit : STRIP;
        }
    }
    if (wants_nitro(st, k, c, limit, speed, seg, lap)) {
        --k->nitros;
        k->nitro = part_word(0x86DD35, r->part[VH_BOOST]);
        trace_item(c, "burns a nitro", seg, lap);
    }
    /* it meets the roadside, as a player does; not with an empty tank: the car would not pull away again */
    if (limit < 2 * speed && speed > 60 && k->fuel != 0 && rnd(MISTAKE) == 0) {
        const unsigned armor = part_word(0x86DD4D, r->part[VH_ARMOR]);
        const unsigned sum = k->damage + speed * 128u * armor / 32768u;  /* track_object_hit: damage, half the speed */
        k->damage = (uint16_t)(sum > 0xFFFF ? 0xFFFF : sum);
        k->bonus &= (uint8_t)~((1u << BONUS_NO_OBJECT) | (1u << BONUS_ON_ROAD));
        k->rev /= 2;
        k->speed /= 2;
    }
    engine_step(r, k, speed <= limit, speed > limit + 8);
    if (k->nitro != 0) {
        --k->nitro;
    }
    jump_step(r, k, c, seg, lap);
    warp_step(r, k, c);
    if (under != NULL && k->air == 0) {
        if (under->kind == 1) {
            const uint32_t full = (PLAYERS_FUEL + 1u) * 65536u - 1u;
            k->fuel = k->fuel + 0x2000u < full ? k->fuel + 0x2000u : full;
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
        rivals_bumped(first);  /* the game steps the cars in their order: this is the step's first rival */
    }
    if (seg >= lap) {
        if ((int16_t)rd16(at(c, 0xFAD3)) + 1 == (int16_t)rd16(0x1F06) && !s_car[c].home) {
            s_car[c].home = true;
            s_car[c].bonus |= s_car[c].nitro != 0 ? 1u << BONUS_NITRO : 0;  /* (car_lap_check) */
        }
        return;  /* passing the line: the game turns it into a lap this step */
    }
    const VhRival* r = &s_field.car[c];
    RaceCar* k = &s_car[c];
    const uint16_t now = rd16(at(c, 0xFACB));
    if (now != k->written && now < 0x8000) {  /* a contact gave it another car's speed, or the Attractor less */
        k->speed = (uint32_t)now << 16;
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
    k->written = k->warp != 0 ? k->warp : (uint16_t)(k->speed >> 16);
    wr16(at(c, 0xFACB), k->written);
    wr16(at(c, 0xFAC9), (uint16_t)k->speed);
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
static unsigned long solo(const VhRival* r, unsigned pace, unsigned time) {
    RaceCar k;
    memset(&k, 0, sizeof k);
    k.fuel = 30u << 16;
    k.clutch = true;
    uint64_t way = 0;
    for (unsigned t = 0; t < time; ++t) {
        const unsigned limit = bend_speed(r, (unsigned)(way >> 24) % 600u, 600u);
        const unsigned speed = k.speed >> 16;
        k.fuel = 30u << 16;
        k.damage = (uint16_t)(0x3000u * part_word(0x86DD4D, r->part[VH_ARMOR]) / 32768u);  /* a race's usual */
        /* the four nitros' share of a race of some 11,000 refreshes */
        k.nitro = t > time / 3 && t < time / 3 + time * 4u * part_word(0x86DD35, r->part[VH_BOOST]) / 11000u;
        engine_step(r, &k, speed <= limit, speed > limit + 8);
        way += (uint64_t)k.speed * pace >> 8;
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
                way[c] = solo(&s_field.car[c], c == 0 ? (unsigned)pace : 256u, 2400) * (985u + rnd(31)) / 1000u;  /* the day's luck */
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
        for (int c = 1; c < VH_CARS && s_trace; ++c) {
            const VhRival* r = &s_field.car[c];
            printf("season: seed %d driver %d won %d parts %d%d%d%d%d items %d credits %lu\n", seed, c, won[c], r->part[0], r->part[1],
                   r->part[2], r->part[3], r->part[4], r->items, (unsigned long)r->credits);
        }
        printf("season: seed %d pace %d player won %d, out of the first ten %d, systems failed %u of 12; best rival won %d\n",
               seed, pace, won[0], outs, failed, won[best]);
    }
    s_sim = false;
}
