// SPDX-License-Identifier: GPL-3.0-or-later

/* See auto_drive.h. A saved module (savestate_*.ld): a race goes on alike after a state is loaded. */

#include "auto_drive.h"

#include <stdint.h>
#include <stdio.h>

#include "bonus_helper.h"
#include "port.h"
#include "tg3000.h"
#include "very_hard_rivals.h"

enum {
    CARS = 20,
    CAR_SIZE = 0x35,
    ME = 0x0200,          /* player 1's record */
    LEFT = 0x0200,
    RIGHT = 0x0100,
    LOOK = 14,            /* road segments ahead where a slower car is steered around */
    WIDE = 0x58,          /* sideways room two cars need (car_pair_contact: $40) */
    EDGE = 0x110,         /* about the road's own edge */
    REACT = 15,           /* refreshes from the green light to the throttle */
    ROAD = 0xB0,          /* the farthest line from the middle it chooses */
};

static bool s_on;
static bool s_nitro;
static unsigned long s_from;
static bool s_racing;
static uint16_t s_laps;
static unsigned long s_start, s_lap_at;
static uint16_t s_top;
static unsigned long s_green;
static bool s_done;
static int s_side;         /* the car's place across the road at the last refresh */

void auto_drive_start(unsigned long frame, bool nitro) {
    s_on = true;
    s_nitro = nitro;
    s_from = frame;
}

static uint32_t car(int c, uint32_t field) {
    return field + (uint32_t)c * CAR_SIZE;
}

/* The car's place across the road it is on: where the road forks, the branch's middle is D+$9E. */
static int place_across(void) {
    const int side = (int16_t)rd16(ME + 0x06u);
    const int branch = side - (int16_t)rd16(ME + 0x9Eu);
    const bool on_branch = (rd16(0x1F2C) & 0x8001) != 0 && (branch < 0 ? -branch : branch) < (side < 0 ? -side : side);
    return on_branch ? branch : side;
}

/* The line to take: the one nearest to the car's own that no slower car ahead is on. */
static int free_line(void) {
    const uint16_t lap = rd16(0x019A);
    const int side = place_across();
    const uint16_t at = rd16(car(0, 0xFAB6));
    const uint16_t speed = rd16(car(0, 0xFACB));
    static const int k_line[] = {0, -0x40, 0x40, -0x80, 0x80, -ROAD, ROAD};
    int best = 0;
    int best_cost = 1 << 30;
    int push = 0;  /* the bends ahead: taken from the inside */
    for (unsigned s = 2; s < 14 && lap != 0; ++s) {
        push += vh_bend((at + s) % lap);
    }
    int inner = push > 12000 ? -0x90 : (push < -12000 ? 0x90 : 0);
    int weight = 2;
    int lane = 0;  /* Very Hard's lanes, as anybody uses them */
    if ((rd16(ME + 0x58u) < 20 && vh_lane_ahead(1, at, 40, &lane)) || (rd16(ME + 0x5Au) > 0x2800 && vh_lane_ahead(2, at, 40, &lane))) {
        inner = lane;
        weight = 6;
    }
    for (unsigned i = 0; i < sizeof k_line / sizeof k_line[0]; ++i) {
        const int line = k_line[i];
        int cost = (line > inner ? line - inner : inner - line) * weight + 2 * (line > side ? line - side : side - line);
        for (int c = 1; c < CARS && lap != 0 && (rd16(car(0, 0xFADE)) & 0x0008) == 0; ++c) {  /* (bit 3: no contacts) */
            const unsigned ahead = ((unsigned)rd16(car(c, 0xFAB6)) + lap - at) % lap;
            const int gap = (int16_t)rd16(car(c, 0xFABB)) - line;
            if (ahead <= LOOK && rd16(car(c, 0xFACB)) < speed && (gap < 0 ? -gap : gap) < WIDE) {
                cost += 600 + 40 * (LOOK - (int)ahead);
            }
        }
        if (cost < best_cost) {
            best_cost = cost;
            best = line;
        }
    }
    return best;
}

static uint16_t drive(unsigned long frame) {
    uint16_t pad = rd16(0x039D);  /* the throttle's button, as the player set it */
    if (rd16(0x1ECE) != 0) {
        s_green = frame;
        pad = 0;  /* the red light: revs held now only keep the car standing after it */
    } else if (frame - s_green < REACT) {
        pad = 0;
    }
    const int side = place_across();
    const int pull = (int16_t)rd16(ME + 0x21u);  /* the steering's own sideways speed, at most $80 */
    const int want = free_line() - side;
    const int aim = want > 0x60 ? 0x60 : (want < -0x60 ? -0x60 : want);
    const int moved = side - s_side;  /* a bend's push included */
    const int steer = aim - pull / 2 - 12 * (moved > 24 || moved < -24 ? 0 : moved);
    s_side = side;
    if (steer > 6) {
        pad |= RIGHT;
    } else if (steer < -6) {
        pad |= LEFT;
    }
    const uint16_t lap = rd16(0x019A);
    if (lap != 0 && rd16(car(0, 0xFACB)) > vh_bend_speed(rd8(0x0394), rd16(car(0, 0xFAB6)) % lap, lap)) {
        pad &= (uint16_t)~rd16(0x039D);
    }
    /* off the line it wants and still going out: the throttle let go, as a person would */
    const int out = side + 20 * moved;
    if (moved <= 24 && moved >= -24 && (out > EDGE || out < -EDGE) && moved != 0 && (side > 0) == (moved > 0)) {
        pad &= (uint16_t)~rd16(0x039D);
    }
    if (s_nitro && frame % 16 < 4 && rd16(0x014C) == 0 && rd8(ME + 0x4Eu) != 0 && rd16(ME + 0x31u) == 0
        && rd16(car(0, 0xFACB)) > 60) {
        pad |= rd16(0x03A1);  /* a press, not held */
    }
    return pad;
}

static int place(void) {
    int n = 1;
    const int lap = rd16(0x019A);
    const long me = (long)(int16_t)rd16(car(0, 0xFAD3)) * lap + rd16(car(0, 0xFAB6));
    for (int c = 1; c < CARS; ++c) {
        n += (long)(int16_t)rd16(car(c, 0xFAD3)) * lap + rd16(car(c, 0xFAB6)) > me;
    }
    return n;
}

void auto_drive_frame(unsigned long frame) {
    if (!s_on || frame < s_from) {
        return;
    }
    BonusStatus b;
    if (!bonus_helper_read(&b)) {
        s_racing = false;
        port_input_set_typer(true, s_done && frame % 60 < 6 ? 0x0080u : 0u);  /* after a race: A through the screens */
        return;
    }
    if (!s_racing) {
        s_racing = true;
        s_done = false;
        s_laps = 0xFFFF;
        s_top = 0;
        s_start = s_lap_at = frame;
        printf("drive: race frame %lu track %u length %u laps %u parts %u %u %u %u %u\n", frame,
               (unsigned)rd16(0x047B), (unsigned)rd16(0x019A), (unsigned)b.car[0].laps_total, rd8(0x0393),
               rd8(0x0394), rd8(0x0395), rd8(0x0396), rd8(0x0397));
    }
    port_input_set_typer(true, drive(frame));
    const uint16_t speed = rd16(car(0, 0xFACB));
    if (speed > s_top && speed < 0x8000) {
        s_top = speed;
    }
    if (frame % 30 == 0) {
        printf("drive: at %lu speed %u side %d fuel %u.%03u damage %u nitro %u/%u\n", frame - s_start, speed,
               (int16_t)rd16(ME + 0x06u), rd16(ME + 0x58u), rd16(ME + 0x56u) * 1000u / 65536u, rd16(ME + 0x5Au),
               rd8(ME + 0x4Eu), rd16(ME + 0x31u));
    }
    if (frame % 30 == 0) {  /* every car: lap+segment/speed */
        printf("drive: field %lu", frame - s_start);
        for (int c = 0; c < CARS; ++c) {
            printf(" %d:%d+%u/%u", c, (int)(int16_t)rd16(car(c, 0xFAD3)), (unsigned)rd16(car(c, 0xFAB6)),
                   (unsigned)rd16(car(c, 0xFACB)));
        }
        printf("\n");
    }
    const uint16_t laps = rd16(ME + 0x35u);
    if (laps != s_laps && !s_done) {
        printf("drive: lap %d frame %lu took %lu place %d top %u fuel %u damage %u\n", (int)(int16_t)laps, frame,
               frame - s_lap_at, place(), s_top, rd16(ME + 0x58u), rd8(ME + 0x5Bu));
        s_laps = laps;
        s_lap_at = frame;
        s_top = 0;
        if (laps == b.car[0].laps_total) {
            s_done = true;
            printf("drive: finished frame %lu in %lu place %d\n", frame, frame - s_start, place());
            for (int c = 0; c < CARS; ++c) {
                printf("%s%d:%d+%u/%u", c ? " " : "drive: cars ", c, (int)(int16_t)rd16(car(c, 0xFAD3)),
                       (unsigned)rd16(car(c, 0xFAB6)), (unsigned)rd16(car(c, 0xFAD7)));
            }
            printf("\n");
        }
        fflush(stdout);
    }
}
