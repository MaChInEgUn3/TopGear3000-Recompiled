// SPDX-License-Identifier: GPL-3.0-or-later

/* See very_hard_rivals.h. A saved module (port/platform/savestate_*.ld). */

#include "very_hard_rivals.h"

#include <stdio.h>
#include <string.h>

#include "bonus_helper.h"
#include "savestate.h"
#include "tg3000.h"
#include "very_hard_shop.h"
#include "whiteout_mod.h"

enum {
    CAR_SIZE = 0x35,
    PLAYERS_FUEL = 0x28,
    LANES = 24,
    NITROS = 4,               /* a race's, the player's own count */
    REACT = 14,               /* road segments ahead it looks for a slower car */
    SEES = 24,                /* ... and for an object on the road */
    ROOM = 0x50,              /* two cars side by side (car_pair_contact: $40) */
    /* The least a race pays, to all twenty cars alike. With the cartridge's prizes alone the field
       splits in two, most rivals ending the 47 tracks with nearly their first car; 10,000 is not
       enough, 30,000 is (--very-hard-season). Only the eighth place on is paid more than before. */
    LEAST = 30000,
    HELP = 2,                 /* the ten last of a system get the gap to the tenth's winnings divided by this */
    MISTAKE = 5000,           /* refreshes in bends for one bend judged too late */
    HALF = 0x8000,            /* half the shield gone (D+$5A) */
    LANE_FUEL = 0x2000,       /* the fuel a refresh of a fuel lane gives (race.c, D+$53 = 1) */
    LANE_REPAIR = 0x0200,     /* the shield a refresh of a repair lane gives, and half of it past half
                                (race.c, D+$53 = 2) */
    FIFTH = 0x3334,           /* a fifth of it */
    BLEED = 0x2000,           /* 16.16, the speed lost a refresh by a car over what its shield allows */
    FAR_OUT = 0x280,          /* the farthest from the road's middle a car goes (player_car_frame, F35C) */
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
    uint32_t top;       /* 16.16, the parts' best speed with the shield whole */
    bool dead;          /* its items fail: the shield at half or less */
    uint8_t bonus;      /* the secret bonuses still its own, the player's bits (+$7C) */
    int32_t across;     /* 16.16, the place across the road, D+$04/$06 */
    int16_t placed;     /* the place last written ($FABB) */
    int16_t knock;      /* D+$1C: thrown aside by an object */
    uint16_t seg;       /* the segment at the last step */
    uint16_t fast;      /* the step's own limit in a bend: how fast the road's width lets it go */
    uint8_t late;       /* refreshes a bend goes unseen: no wheel, too fast */
    bool own;           /* the place across is this module's this step */
    bool off;           /* on the grass */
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
    uint8_t wish;            /* the items it wants: bit 0 the Jump, bit 1 the Warp, bit 2 White out */
    uint8_t nitro;
    uint8_t start;           /* the revs it has at the green light, 1/8: 2 refreshes of wait each */
    int8_t line;             /* the line it likes, 1/16 of the road's units */
} Style;

static const Style k_style[VH_CARS] = {
    {{16, 7, 8, 5, 8}, 20, 4, AT_START, 4, -6},   /* engine first, spends it all, White out, off the line with a nitro */
    {{13, 14, 11, 4, 3}, 160, 1, EVEN, 2, 4},     /* the saver: tires and engine, the Jump */
    {{10, 9, 8, 3, 1}, 20, 0, LATE, 2, 0},         /* a little of each, spends at once, strikes late */
    {{9, 11, 13, 8, 1}, 120, 4, EVEN, 2, 8},     /* gearbox, then engine and armor, White out, patient */
    {{14, 12, 13, 3, 9}, 130, 1, FIGHT, 2, -3},   /* engine and boost, the Jump, fights */
    {{10, 16, 13, 7, 2}, 90, 4, LATE, 2, 6},     /* tires and gearbox, White out, strikes late */
    {{17, 12, 10, 5, 2}, 150, 6, EARLY, 2, -8},   /* engine, the Warp and White out, leads from the front */
    {{9, 14, 20, 4, 6}, 80, 1, FIGHT, 2, 2},      /* gearbox above all, the Jump, fights */
    {{16, 17, 12, 1, 6}, 90, 2, LATE, 2, -2},     /* tires above all, the Warp, strikes late */
    {{15, 12, 16, 6, 2}, 15, 4, EVEN, 2, 9},      /* engine and gearbox, White out, never saves */
    {{11, 14, 10, 3, 4}, 150, 1, EARLY, 2, -5},   /* tires, a bit of all, the Jump, early */
    {{19, 10, 15, 5, 2}, 100, 4, LATE, 2, 1},     /* the big engine and its gearbox, White out, strikes late */
    {{11, 12, 11, 2, 7}, 120, 3, AT_START, 4, 5}, /* even, boost and both items, off the line with a nitro */
    {{13, 15, 14, 8, 3}, 50, 4, FIGHT, 2, -7},   /* grip first, some armor, White out, fights */
    {{18, 15, 13, 3, 3}, 80, 0, EARLY, 2, 7},     /* engine above all, early */
    {{11, 15, 9, 5, 1}, 120, 2, EVEN, 2, -1},    /* engine and tires, the Warp */
    {{12, 18, 10, 2, 3}, 100, 1, AT_START, 4, -9},/* tires, the Jump, first away */
    {{9, 9, 17, 4, 7}, 210, 3, FIGHT, 2, 3},      /* gearbox above all, saves, both items, fights */
    {{15, 11, 12, 4, 4}, 180, 1, LATE, 2, -4},    /* engine, saves long, the Jump, strikes late */
    {{12, 12, 12, 4, 4}, 128, 0, EVEN, 2, 0},     /* nobody's: the season simulated */
};

static bool s_trace PORT_UNSAVED = false;
static int s_test_parts PORT_UNSAVED = -1;  /* --very-hard-parts: five digits, every rival's */

static unsigned s_seed PORT_UNSAVED = 0;    /* --very-hard-seed */

static VhField s_field;
static RaceCar s_car[VH_CARS];
static Lane s_lane[LANES];
/* A player's car between two steps (the shield's rules, players_step). */
typedef struct {
    uint32_t speed, top;
    uint32_t money;  /* ($038E, player 2's $03BD) */
    uint32_t fuel;   /* D+$56/$58, 16.16 */
    uint16_t damage;
    bool dead;
} PlayerCar;
static PlayerCar s_player[2];
static int s_lanes;
static bool s_racing;

static int bend_push(unsigned seg);
static bool straight_ahead(unsigned seg, unsigned lap);
static int road_half(unsigned seg);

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
   Jump, 8 the Warp, 10 White out (its row at $81:A892 + 2 * 10, the cartridge's 180,000). */
static uint32_t price(int list, int level) {
    const uint16_t entry = (uint16_t)(level * 16 + bus_rd16(0x81A892u + 2u * (unsigned)list));
    const uint16_t p = bus_rd16(0x81A89Bu + entry);
    return bcd(bus_rd16(0x81A88Eu + p)) * 10000u + bcd(bus_rd16(0x81A890u + p));
}

/* What an upgrade costs a car that owns level `owned` of a part: half of the old part's price is taken off
   (the cartridge takes it back for nothing, but for a part bought in the same visit). */
static uint32_t upgrade_price(int list, int owned, int level) {
    const uint32_t full = price(list, level), old = price(list, owned) / 2u;
    return full > old ? full - old : 0;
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

/* What a car won in the system running; a first save's bytes there mean nothing (a race pays 260,000 at most,
   a system has seven races at most). */
static uint32_t earned(const VhRival* r) {
    uint32_t v;
    memcpy(&v, r->earned, sizeof v);
    return v < 2000000u ? v : 0;
}

static void earned_set(VhRival* r, uint32_t v) {
    memcpy(r->earned, &v, sizeof v);
}

void vh_rivals_system_end(void) {
    int order[VH_CARS];
    for (int i = 0; i < VH_CARS; ++i) {  /* by points, then by what they won */
        int at_i = i;
        for (; at_i > 0; --at_i) {
            const int o = order[at_i - 1];
            const unsigned a = rd16(0x041Cu + 2u * (unsigned)i), b = rd16(0x041Cu + 2u * (unsigned)o);
            if (a < b || (a == b && earned(&s_field.car[i]) <= earned(&s_field.car[o]))) {
                break;
            }
            order[at_i] = o;
        }
        order[at_i] = i;
    }
    uint32_t tenth = 0;  /* the tenth's; a player there has no count of his own: the next rival's */
    for (int p = 9; p >= 0 && tenth == 0; --p) {
        tenth = earned(&s_field.car[order[p]]);
    }
    for (int p = 10; p < VH_CARS; ++p) {
        VhRival* r = &s_field.car[order[p]];
        if (order[p] < (s_sim ? 0 : players())) {
            continue;
        }
        const uint32_t won = earned(r), help = won < tenth ? (tenth - won) / HELP / 1000u * 1000u : 0;
        r->credits += help;
        if (s_trace && !s_sim) {
            printf("very hard mod: driver %d, %d in the system, won %lu, helped with %lu\n", order[p], p + 1,
                   (unsigned long)won, (unsigned long)help);
        }
    }
    for (int c = 0; c < VH_CARS; ++c) {
        earned_set(&s_field.car[c], 0);
    }
}

/* (the season simulated: each bonus as often as in races run by the test driver) */
static unsigned sim_bonus(int c) {
    unsigned bits = 0;
    (void)c;
    bits |= rnd(100) < 35 ? 1u << BONUS_NITRO : 0;
    bits |= rnd(100) < 18 ? 1u << BONUS_NO_RAM : 0;
    bits |= rnd(100) < 47 ? 1u << BONUS_NO_OBJECT : 0;
    bits |= rnd(100) < 20 ? 1u << BONUS_ON_ROAD : 0;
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
        earned_set(&s_field.car[c], earned(&s_field.car[c]) + prize);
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
        for (int i = 0; i < 3; ++i) {  /* the items it wants, once the shop has them */
            static const int k_list[3] = {6, 8, 10};  /* the Jump, the Warp, White out */
            const int list = k_list[i];
            /* the simulated season opens lists as the cartridge does; in Very Hard White out opens with the Jump */
            const unsigned open = s_sim ? (list == 10 ? 6u : (unsigned)list) : very_hard_shop_line((unsigned)list);
            if ((st->wish & ~r->items & (1u << i)) == 0 || rd8(0x036Eu + open) == 0) {
                continue;
            }
            const uint32_t pr = price(list, 0);
            /* White out last, and only with money to spare: its parts matter more than its
               extra fuel (two races' least prize set aside) */
            const bool keeps = i < 2 || r->credits >= pr + 2u * LEAST;
            if (pr <= r->credits && keeps) {
                r->credits -= pr;
                r->items |= (uint8_t)(1u << i);
            } else if (pr > r->credits && pr <= r->credits + 2u * LEAST) {
                saving = true;  /* two races away: it waits */
            }
        }
        for (int buys = 0; buys < 8 && !saving; ++buys) {
            int part = -1, level = 0;
            uint32_t best = 0, cost = 0;
            for (int p = 0; p < VH_PARTS; ++p) {
                const int open = rd8(0x036Fu + (unsigned)p);
                for (int l = r->part[p] + 1; l < open && l < 6; ++l) {
                    const uint32_t pr = upgrade_price(p + 1, r->part[p], l);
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

/* track_object_hit's reach: the object's kind has its two ends in the table at $83:80CC. */
static bool reaches(int x, int side, unsigned kind) {
    if ((int16_t)bus_rd16(0x83826Eu + 4u * kind) <= 0) {
        return false;  /* its height: over a car on the ground */
    }
    const int d = x - side;
    return d >= 0 ? d < (int16_t)bus_rd16(0x8380CEu + 4u * kind) : d >= (int16_t)bus_rd16(0x8380CCu + 4u * kind);
}

/* A solid object of segment `seg` at the place `side`: 0 none, else the side it stands on. The handlers of
   track_object_run that hit: track_object_test and track_object_test_sides, with the same four places. */
static int object_at(unsigned seg, int side) {
    const uint32_t e = 0x8CB3u + 4u * seg;
    const uint8_t kind = rd8(e + 1u);
    if (kind == 0) {
        return 0;
    }
    const uint16_t run = code_us(0x83, bus_rd16((tg3000_rom(0x838000) - 2u) + 2u * kind));
    const unsigned form = (rd8(e + 2u) & 0x30u) >> 4;
    const int x = (int8_t)rd8(e) * 16;
    const int place[4] = {x, -x, -x - 0x80, x + 0x80};
    int n = 0;
    if (run == 0xFA34) {
        n = form == 0 ? 1 : 0;
    } else if (run == 0xFC65) {
        n = form == 2 ? 0 : (form == 1 ? 2 : 4);
    }
    for (int i = 0; i < n; ++i) {
        if (reaches(place[i], side, kind)) {
            return place[i] < 0 ? -1 : 1;
        }
    }
    return 0;
}

static void choose_line(int c, RaceCar* k, unsigned seg, unsigned lap) {
    if (k->hold != 0) {
        --k->hold;
        return;
    }
    k->hold = 8;
    int wish = k->line * 16;
    int bend = 0;  /* a bend coming: its inside, to have the road's width for the push */
    for (unsigned s = 6; s <= 22; ++s) {
        bend += bend_push((seg + s) % lap);
    }
    if (bend > 120 || bend < -120) {
        wish = bend > 0 ? -0x90 : 0x90;
    }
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
        for (unsigned s = 1; s <= SEES; ++s) {  /* what stands on the road itself */
            if (object_at((seg + s) % lap, line) != 0) {
                cost += 700 + 20 * (int)(SEES - s);
                break;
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
static void engine_step(const VhRival* r, RaceCar* k, bool throttle, bool brake) {  /* k->off: the grass, F05B */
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
        slow += (k->fuel == 0 ? 0x80u : 0) + (k->off ? 0x80u : 0) + (uint32_t)((k->damage < HALF ? k->damage : HALF) >> 10);
    }
    const uint32_t loss = slow * gear_word(0x86DB47, r, k->gear);
    k->rev = k->rev > loss ? k->rev - loss : 0;
}

/* ---- the shield's rules (the owner's, docs/DECISIONS.md), alike for the players' cars and the rivals' ----

   Every fifth of the shield lost takes a tenth of the speed and of the acceleration; at half of it the
   items fail and nothing more is lost (a quarter in all). In a bump the car with the worse shield is hurt
   more. The repair lane gives half as fast while more than half is gone. */

static unsigned shield_loss(uint16_t damage) {  /* hundredths */
    return damage >= HALF ? 25u : 10u * (damage / FIFTH);
}

/* The speed a car may have after a step of `steps` refreshes that took it from `before` to `now`. */
static uint32_t shield_speed(uint32_t before, uint32_t now, uint32_t top, uint16_t damage, bool nitro, unsigned steps) {
    const unsigned left = 100u - shield_loss(damage);
    if (left == 100u) {
        return now;
    }
    if (now > before) {
        now = before + (uint32_t)((uint64_t)(now - before) * left / 100u);
    }
    const uint32_t most = (uint32_t)((uint64_t)top * left / 100u);
    if (!nitro && now > most) {
        const uint32_t less = (now < before ? now : before) - BLEED * steps;
        now = less > most && less < now ? less : most;
    }
    return now;
}

static uint32_t top_speed(const uint8_t part[VH_PARTS]) {
    static uint32_t s_known[6][6] PORT_UNSAVED = {{0}};  /* by engine and gearbox: nothing else counts */
    uint32_t* known = &s_known[part[VH_ENGINE] % 6u][part[VH_GEARBOX] % 6u];
    if (*known != 0) {
        return *known;
    }
    VhRival r;
    RaceCar k;
    memset(&r, 0, sizeof r);
    memset(&k, 0, sizeof k);
    memcpy(r.part, part, VH_PARTS);
    k.fuel = 0x7FFFFFFFu;
    k.clutch = true;
    for (int i = 0; i < 3600; ++i) {
        engine_step(&r, &k, true, false);
    }
    *known = k.speed;
    return k.speed;
}

static uint32_t player_at(int p, uint32_t field) {  /* a player's record */
    return (p == 0 ? 0x0200u : 0x02B3u) + field;
}

static uint32_t player_money(int p) {
    const uint32_t m = p == 0 ? 0x038Eu : 0x03BDu;
    return bcd(rd16(m + 2u)) * 10000u + bcd(rd16(m));
}

static uint32_t player_part(int p, int part) {
    return (p == 0 ? 0x0393u : 0x03C2u) + (unsigned)part;
}

/* White out's byte of a player's car: list 10, $039B ($0393 + 8, player 2's $03CA). Not player_part(p, 9):
   that is $039C, the Infra-red. */
static uint32_t player_whiteout(int p) {
    return (p == 0 ? 0x0393u : 0x03C2u) + 8u;
}

bool vh_shield_dead(int c) {
    return s_racing && c >= 0 && c < VH_CARS && (c < players() ? s_player[c].dead : s_car[c].dead);
}

/* How a car's shield stands in a bump: its armor's level and what is left of it. */
static unsigned shield_force(int c) {
    const bool player = c < players();
    const unsigned armor = player ? rd8(player_part(c, VH_ARMOR)) : s_field.car[c].part[VH_ARMOR];
    const unsigned damage = player ? rd16(player_at(c, 0x5Au)) : s_car[c].damage;
    return (armor + 1u) * (0x10000u - damage) / 256u + 1u;
}

/* The players' cars after their own step (player_car_frame), once a step of the game. */
static void players_step(unsigned steps) {
    for (int p = 0; p < players(); ++p) {
        PlayerCar* q = &s_player[p];
        VhRival r;
        memset(&r, 0, sizeof r);
        for (int i = 0; i < VH_PARTS; ++i) {
            r.part[i] = rd8(player_part(p, i));
        }
        /* the money found on the road: what a player picks up, every rival is paid too (the owner's catch) */
        const uint32_t money = player_money(p);
        if (money > q->money) {
            for (int c = players(); c < VH_CARS; ++c) {
                s_field.car[c].credits += money - q->money;
            }
            if (s_trace) {
                printf("very hard mod: player %d found %lu, the rivals too\n", p + 1, (unsigned long)(money - q->money));
            }
        }
        q->money = money;
        /* White out's owner (the owner's rule), while its items work: twice the fuel from a fuel
           lane, half the shield from a repair lane. Dead, the lanes give as they do anybody: the
           repair half while more than half is gone. */
        const bool whiteout = rd8(player_whiteout(p)) != 0 && !q->dead;
        uint32_t fuel = rd16(player_at(p, 0x56u)) | (uint32_t)rd16(player_at(p, 0x58u)) << 16;
        uint16_t damage = rd16(player_at(p, 0x5Au));
        bool halved = false;
        if (damage < q->damage && q->damage > HALF && damage != 0) {  /* on a repair lane: half of it taken back */
            damage = (uint16_t)(q->damage - (q->damage - damage) / 2u);
            wr16(player_at(p, 0x5Au), damage);
            halved = true;
        }
        if (whiteout) {
            if (damage < q->damage && damage != 0) {  /* on a repair lane: the other half of it */
                if (!halved) {
                    damage = (uint16_t)(q->damage - (q->damage - damage) / 2u);
                    wr16(player_at(p, 0x5Au), damage);
                }
            }
            if (fuel > q->fuel) {  /* on a fuel lane: twice the fuel the cartridge just gave */
                const uint32_t full = (PLAYERS_FUEL + 1u) * 65536u - 1u;
                const uint32_t more = fuel + (fuel - q->fuel);
                fuel = more < full ? more : full;  /* kept as written: the next rise is the cartridge's alone */
                wr16(player_at(p, 0x56u), (uint16_t)fuel);
                wr16(player_at(p, 0x58u), (uint16_t)(fuel >> 16));
            }
        }
        q->fuel = fuel;
        q->damage = damage;
        const bool dead = damage >= HALF;
        if (dead != q->dead && s_trace) {
            printf("very hard mod: player %d's items %s\n", p + 1, dead ? "fail" : "work again");
        }
        q->dead = dead;
        if (dead) {
            wr16(player_at(p, 0x31u), 0);  /* a nitro burning goes out */
        }
        const unsigned gear = rd16(player_at(p, 0x1Fu));
        const uint32_t now = rd16(player_at(p, 0x0Eu)) | (uint32_t)rd16(player_at(p, 0x10u)) << 16;
        uint32_t rev = rd16(player_at(p, 0x16u)) | (uint32_t)rd16(player_at(p, 0x18u)) << 16;
        const bool warps = (rd16(player_at(p, 0x44u)) & 0x0020) != 0;
        if (damage > HALF && now >= (16u << 16)) {  /* the cartridge's own loss stops at the half too */
            rev += ((uint32_t)(damage >> 10) - (HALF >> 10)) * gear_word(0x86DB47, &r, gear) * steps;
        }
        const uint32_t may = shield_speed(q->speed, now, q->top, damage, rd16(player_at(p, 0x31u)) != 0 || warps, steps);
        if (may != now) {
            const uint32_t less = rev_of(now - may, gear_word(0x86DAF5, &r, gear));
            rev = rev > less ? rev - less : 0;
        }
        wr16(player_at(p, 0x16u), (uint16_t)rev);
        wr16(player_at(p, 0x18u), (uint16_t)(rev >> 16));
        q->speed = may;
    }
}

static void race_start(int first) {
    lanes_read();
    for (int c = 1; c < VH_CARS && s_test_parts >= 0; ++c) {
        s_field.car[c].items = 7;  /* every item: the Jump, the Warp, White out */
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
    memset(s_player, 0, sizeof s_player);
    for (int p = 0; p < first; ++p) {
        uint8_t part[VH_PARTS];
        for (int i = 0; i < VH_PARTS; ++i) {
            part[i] = rd8(player_part(p, i));
        }
        s_player[p].top = top_speed(part);
        s_player[p].money = player_money(p);
        s_player[p].fuel = rd16(player_at(p, 0x56u)) | (uint32_t)rd16(player_at(p, 0x58u)) << 16;
        s_player[p].damage = rd16(player_at(p, 0x5Au));
    }
    for (int c = first; c < VH_CARS; ++c) {
        RaceCar* k = &s_car[c];
        k->top = top_speed(s_field.car[c].part);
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
        k->across = (int32_t)k->want * 65536;
        k->placed = k->want;
        k->seg = rd16(at(c, 0xFAB6));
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
    /* the first one at each driver's own moment of the first lap (but those who start with it): lit all together,
       they gain nobody anything */
    const bool first = st->nitro == AT_START || done > 0 || (done == 0 && seg >= (unsigned)k->luck * lap / 160u);
    int now = (first ? 1 : 0) + (4 * way + k->luck) / 256;
    if (st->nitro == EARLY) {
        now = (8 * way + 128 + 2 * k->luck) / 256;
    } else if (st->nitro == LATE) {
        now = way < 60 + k->luck ? (first ? 1 : 0) : 2 + (way - 60 - k->luck) / 40;
    }
    return now < most ? now : most;
}

static bool wants_nitro(const Style* st, const RaceCar* k, int c, unsigned limit, unsigned speed, unsigned seg, unsigned lap) {
    if (k->nitros == 0 || k->nitro != 0 || k->dead) {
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
    return straight_ahead(seg, lap) ? rnd(30) == 0 : rnd(600) == 0;  /* on a long straight */
}

/* What the Jump is for: a slower car close ahead on its own line, or an object on the road there. */
static bool blocked(int c, unsigned seg, unsigned lap) {
    const int side = (int16_t)rd16(at(c, 0xFABB));
    const int mine = (int16_t)rd16(at(c, 0xFACB));
    for (int o = 0; o < VH_CARS; ++o) {
        const unsigned ahead = ((unsigned)rd16(at(o, 0xFAB6)) + lap - seg) % lap;
        const int gap = (int16_t)rd16(at(o, 0xFABB)) - side;
        if (o != c && ahead >= 1 && ahead <= 6 && gap < 0x50 && gap > -0x50 && (int16_t)rd16(at(o, 0xFACB)) < mine) {
            return true;
        }
    }
    for (unsigned s = 2; s <= 7; ++s) {
        if (object_at((seg + s) % lap, side) != 0) {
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
        if ((r->items & 1u) == 0 || k->dead || k->speed < (60u << 16) || k->warp != 0 || !blocked(c, seg, lap) || rnd(10) != 0) {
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
        if ((r->items & 2u) == 0 || k->dead || k->speed < (60u << 16) || k->air != 0 || spare(k->warps, c) <= 0 || rnd(400) != 0) {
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
    /* the better shield hurts: the worse one takes up to as much again */
    const unsigned fb = shield_force(behind), fa = shield_force(ahead);
    hurt(fb < fa ? behind : ahead, (fb < fa ? hit : hit / 2u) * (fb < fa ? fa - fb : fb - fa) / (fb < fa ? fa : fb));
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

/* ---- across the road ---- */

/* Where the grass begins, from the road's middle ($1F28, $1F2A by the stretch's kind, as track_rows_build). */
static int road_half(unsigned seg) {
    const uint16_t entry = (uint16_t)(((uint16_t)(seg << 2) >> 8) * 10u + bus_rd16(0x84A590u + 4u * rd16(0x047B)));
    return (int16_t)rd16(0x1F28u + (bus_rd16(0x840004u + entry) == tg3000_rom16(0x85F8F3) ? 2u : 0u));
}

/* The bend's push on a car, in the steering's units ($80 the most a wheel gives). */
static int bend_push(unsigned seg) {
    return vh_bend(seg) / 64;
}

static void hit_object(const VhRival* r, RaceCar* k, int c, int where, unsigned seg, unsigned lap) {
    const unsigned speed = k->speed >> 16;
    const unsigned sum = k->damage + speed * 128u * part_word(0x86DD4D, r->part[VH_ARMOR]) / 32768u;
    k->damage = (uint16_t)(sum > 0xFFFF ? 0xFFFF : sum);
    k->bonus &= (uint8_t)~(1u << BONUS_NO_OBJECT);
    k->rev /= 2;
    k->speed /= 2;
    k->knock = where < 0 ? 0x1000 : -0x1000;
    k->late = 0;
    trace_item(c, "hits an object", seg, lap);
}

/* The car's place across for a step of `steps` refreshes: the wheel towards the line wanted, at most what the
   tires leave at this speed, and the bend's push whatever the wheel does ($83:F250-$83:F2EF). */
static void move_across(const VhRival* r, RaceCar* k, int c, unsigned seg, unsigned lap, int steps) {
    const int speed = k->warp != 0 ? (int)k->warp : (int)(k->speed >> 16);
    const int side = (int)(k->across >> 16);
    int most = 128 - speed * part_word(0x86DD41, r->part[VH_TIRES]) / 256;
    most = most < 0 ? 0 : most;
    const int push = bend_push(seg);
    const int room = road_half(seg) - 0x30;  /* its line, where the road is wide enough for it */
    const int want = k->off ? 0 : (k->want > room ? room : (k->want < -room ? -room : k->want));
    int wheel = (want - side) * 5 / 8 - push;
    wheel = wheel > most ? most : (wheel < -most ? -most : wheel);
    if (k->late != 0) {
        wheel = 0;  /* the bend seen too late: it goes where the push takes it */
    }
    k->across += (wheel + push) * speed * steps * 64;
    for (int n = steps; n > 0 && k->knock != 0; --n) {
        k->across += (int32_t)k->knock * 256;
        k->knock = (int16_t)(k->knock > 0 ? (k->knock > 0xA0 ? k->knock - 0xA0 : 0) : (k->knock < -0xA0 ? k->knock + 0xA0 : 0));
    }
    const int32_t far = (int32_t)FAR_OUT << 16;
    k->across = k->across > far ? far : (k->across < -far ? -far : k->across);
    const int now = (int)(k->across >> 16);
    const bool off = (now < 0 ? -now : now) >= road_half(seg);
    if (off && !k->off) {
        trace_item(c, "leaves the road", seg, lap);
        k->bonus &= (uint8_t)~(1u << BONUS_ON_ROAD);
    }
    k->off = off;
    /* every segment passed since the last step (car_segments: one hit at most) */
    const unsigned passed = (seg + lap - k->seg) % lap;
    for (unsigned i = 1; i <= passed && i <= 8 && k->air == 0 && k->warp == 0; ++i) {
        const int where = object_at((k->seg + i) % lap, now);
        if (where != 0) {
            hit_object(r, k, c, where, seg, lap);
            break;
        }
    }
}

/* How fast a car may take the bends ahead using the road's width (a good player's way): the push it cannot
   answer at speed `v` carries it out by (push - wheel) / 4 a segment; while that stays inside the road it keeps
   its foot down. Its line before a bend is the inside (choose_line), so the room is the road's width. */
static unsigned room_speed(const VhRival* r, unsigned seg, unsigned lap, int side) {
    const unsigned tires = part_word(0x86DD41, r->part[VH_TIRES]);
    unsigned lo = vh_bend_speed(r->part[VH_TIRES], seg, lap), hi = 320;
    while (lo + 2 < hi) {
        const unsigned v = (lo + hi) / 2;
        int most = 128 - (int)(v * tires / 256u);
        most = most < 0 ? 0 : most;
        int out = 0, dir = 0;
        bool ok = true;
        for (unsigned s = 1; s <= 24 && ok; ++s) {
            const int p = bend_push((seg + s) % lap);
            const int d = p > 0 ? 1 : (p < 0 ? -1 : 0);
            const int over = (p < 0 ? -p : p) - most;
            if (d != dir && d != 0) {
                dir = d;
                out = 0;
            }
            out += over > 0 ? over / 4 : over / 8;  /* (what the wheel has left brings it back, slower) */
            out = out < 0 ? 0 : out;
            ok = out < road_half((seg + s) % lap) - 0x18 - side * dir;
        }
        if (ok) {
            lo = v;
        } else {
            hi = v;
        }
    }
    return lo;
}

/* A long clear road ahead: where a nitro is worth most. */
static bool straight_ahead(unsigned seg, unsigned lap) {
    for (unsigned s = 1; s <= 40; ++s) {
        const int p = bend_push((seg + s) % lap);
        if (p > 10 || p < -10) {
            return false;
        }
    }
    return true;
}

/* White out's owner, its items working: the lanes give it twice the fuel and half the shield. */
static bool whiteout_works(const VhRival* r, const RaceCar* k) {
    return (r->items & 4u) != 0 && !k->dead;  /* bit 2 of items */
}

/* One refresh's worth of a rival. */
static void rival_step(const VhRival* r, RaceCar* k, int c, unsigned seg, unsigned lap) {
    const Style* st = style_of(c);
    const unsigned speed = k->speed >> 16;
    unsigned limit = k->fast != 0 ? k->fast : bend_speed(r, seg, lap);
    const Lane* under = k->air == 0 ? lane_under(c, seg) : NULL;
    /* what a refresh on a lane gives this car: White out doubles the fuel and halves the repair
       while its items work (dead, the shield already gives half past half damage) */
    const bool whiteout = whiteout_works(r, k);
    const uint32_t lane_fuel = whiteout ? 2u * LANE_FUEL : LANE_FUEL;
    const uint32_t lane_repair = whiteout ? LANE_REPAIR / 2u : LANE_REPAIR;
    if (under != NULL && speed > 0) {
        /* the lane gives by the time on it: the foot off only if what is left of it, at this speed, is too little */
        const uint32_t time = (uint32_t)(under->to - seg) * 256u / speed;
        if (under->kind == 1 ? k->fuel + time * lane_fuel < fuel_wanted(c, k, seg, lap)
                             : k->damage > 0x5000u + time * lane_repair) {
            limit = limit < STRIP ? limit : STRIP;
        }
    }
    /* pushed out in a bend, the foot comes off before the grass does it */
    const int push = bend_push(seg);
    const int out = (int)(k->across >> 16) * (push > 0 ? 1 : -1) - 0x80;
    if ((push > 8 || push < -8) && out > 0) {
        limit -= limit * (unsigned)(out < 0x40 ? out : 0x40) / 640u;
    }
    if (k->late != 0) {
        --k->late;
        limit += limit / 3;
    }
    if (!k->off && wants_nitro(st, k, c, limit, speed, seg, lap)) {
        --k->nitros;
        k->nitro = part_word(0x86DD35, r->part[VH_BOOST]);
        trace_item(c, "burns a nitro", seg, lap);
    }
    if ((push > 12 || push < -12) && speed > 60 && k->fuel != 0 && k->late == 0 && rnd(MISTAKE) == 0) {
        k->late = (uint8_t)(30 + rnd(60));  /* a bend misjudged, as anybody does: what comes of it is the road's */
    }
    if ((k->damage >= HALF) != k->dead) {
        k->dead = !k->dead;
        trace_item(c, k->dead ? "has its items fail" : "has its items work again", seg, lap);
    }
    if (k->dead) {
        k->nitro = 0;
    }
    const uint32_t before = k->speed;
    engine_step(r, k, speed <= limit, speed > limit + 8);
    const uint32_t may = shield_speed(before, k->speed, k->top, k->damage, k->nitro != 0, 1);
    if (may != k->speed) {
        k->speed = may;
        k->rev = rev_of(may, gear_word(0x86DAF5, r, k->gear));
    }
    if (k->nitro != 0) {
        --k->nitro;
    }
    jump_step(r, k, c, seg, lap);
    warp_step(r, k, c);
    if (under != NULL && k->air == 0) {
        if (under->kind == 1) {
            const uint32_t full = (PLAYERS_FUEL + 1u) * 65536u - 1u;
            k->fuel = k->fuel + lane_fuel < full ? k->fuel + lane_fuel : full;
        } else {
            const unsigned gives = k->damage > HALF ? lane_repair / 2u : lane_repair;
            k->damage = k->damage > gives ? (uint16_t)(k->damage - gives) : 0;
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
        players_step(rd16(0x1E9E) < 8 ? rd16(0x1E9E) : 8);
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
    k->fast = (uint16_t)room_speed(r, seg, lap, (int)(k->across >> 16));
    /* as many refreshes as this step of the game stands for, as the player's car ($1E9E) */
    for (unsigned n = rd16(0x1E9E) < 8 ? rd16(0x1E9E) : 8; n != 0; --n) {
        rival_step(r, k, c, seg, lap);
    }
    /* the steering. On a branch road (its middle is elsewhere) and while dazzled the game's own step moves the
       car, between the road's edges; else move_across. */
    const int16_t side_now = (int16_t)rd16(at(c, 0xFABB));
    if (side_now != k->placed) {
        k->across = (int32_t)side_now * 65536;  /* a contact put it beside another car, or the game moved it */
    }
    k->own = !whiteout_mod_dazzled(c) && (rd16(at(c, 0xFADE)) & 0x0022) != 0x0020;
    if (k->own) {
        move_across(r, k, c, seg, lap, rd16(0x1E9E) < 8 ? rd16(0x1E9E) : 8);
        wr16(at(c, 0xFADB), 0);
    } else if (!whiteout_mod_dazzled(c)) {
        k->off = false;
        const int grip = 64 * (128 - (int)((k->speed >> 16) * part_word(0x86DD41, r->part[VH_TIRES]) / 256u));
        const int most = grip < 0x300 ? 0x300 : (grip > 0x0E00 ? 0x0E00 : grip);
        const int turn = (k->want - (int16_t)rd16(at(c, 0xFABB))) * 40;
        wr16(at(c, 0xFADB), (uint16_t)(int16_t)(turn > most ? most : (turn < -most ? -most : turn)));
    }
    k->seg = (uint16_t)seg;
    k->written = k->warp != 0 ? k->warp : (uint16_t)(k->speed >> 16);
    wr16(at(c, 0xFACB), k->written);
    wr16(at(c, 0xFAC9), (uint16_t)k->speed);
    wr16(at(c, 0xFAD7), k->written);  /* car_road_step tends to this: nothing left for it to add */
    wr16(at(c, 0xFAD9), 0);
    wr16(at(c, 0xFAE6), 0);
    wr16(at(c, 0xFAE8), 0);
}

void vh_rivals_car_after(uint16_t record) {
    const int c = record / CAR_SIZE;
    if (!s_racing || c < players() || c >= VH_CARS) {
        return;
    }
    RaceCar* k = &s_car[c];
    if (k->own) {
        wr16(at(c, 0xFAB9), (uint16_t)k->across);
        wr16(at(c, 0xFABB), (uint16_t)(k->across >> 16));
        k->own = false;
    }
    k->placed = (int16_t)rd16(at(c, 0xFABB));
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
    for (int p = 0; p < players(); ++p) {  /* the players' fuel and shield, as written for the rivals */
        printf(" p%d:%u/%u", p, (unsigned)rd16(player_at(p, 0x58u)), (unsigned)(rd16(player_at(p, 0x5Au)) >> 8));
    }
    printf("\n");
}

void vh_rivals_race_over(void) {
    s_racing = false;
}

/* ---- the balance, simulated (--very-hard-season SEEDS PACE): developers ---- */

/* Segments a car covers alone in `time` refreshes of the track in $047B. No lanes here: the fuel is held at
   30 units and the shield only grows, so White out (which changes what lanes give) changes nothing. */
static unsigned long solo(const VhRival* r, unsigned pace, unsigned time) {
    RaceCar k;
    memset(&k, 0, sizeof k);
    k.fuel = 30u << 16;
    k.clutch = true;
    const uint32_t top = top_speed(r->part);
    uint64_t way = 0;
    for (unsigned t = 0; t < time; ++t) {
        const unsigned limit = bend_speed(r, (unsigned)(way >> 24) % 600u, 600u);
        const unsigned speed = k.speed >> 16;
        k.fuel = 30u << 16;
        /* a race's usual shield and its rules: the armor is worth speed */
        k.damage = (uint16_t)((0x0800u + 0x5000u * part_word(0x86DD4D, r->part[VH_ARMOR]) / 32768u) * t / time);
        const uint32_t before = k.speed;
        /* the four nitros' share of a race of some 11,000 refreshes */
        k.nitro = t > time / 3 && t < time / 3 + time * 4u * part_word(0x86DD35, r->part[VH_BOOST]) / 11000u;
        engine_step(r, &k, speed <= limit, speed > limit + 8);
        k.speed = shield_speed(before, k.speed, top, k.damage, k.nitro != 0, 1);
        k.rev = rev_of(k.speed, gear_word(0x86DAF5, r, k.gear));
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
                for (int c = 0; c < VH_CARS; ++c) {
                    wr16(0x041Cu + 2u * (unsigned)c, (uint16_t)points[c]);
                }
                vh_rivals_system_end();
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
