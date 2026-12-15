/* SPDX-License-Identifier: GPL-3.0-or-later */

/* See rival_flame.h. */

#include "rival_flame.h"

#include <stdbool.h>

#include "dsp4.h"
#include "savestate.h"
#include "tg3000.h"
#include "very_hard_rivals.h"

uint16_t port_tap_car(const uint16_t head[9]);
unsigned port_tap_part(uint16_t w, uint16_t a, uint16_t b, uint16_t out[2][2]);

enum {
    CAR_SIZE = 0x35,
    OWN = 0x69BC,       /* the scale the player's car is drawn at: what the fire's drawings are made for */
    NEAR = OWN * 9 / 20,  /* from here up the steady fire, 12 x 10 points at least, is not too big */
    FAR = OWN / 8,      /* a car of some 10 points: nothing to see farther */
    MIDDLE = 14,        /* the fire's middle above the car's own point, in the lists */
    SPARK = 0x0000,     /* the fire's first step: a streak of 12 x 4 points */
    STEADY = 0x0098,    /* its three steady steps, 8 apart */
    ROOM = 0x80,        /* bytes of the sprite table left for the cars still to come */
};

static bool s_drawing PORT_UNSAVED;
static bool s_drawn[2] PORT_UNSAVED;  /* by view */
static bool s_second PORT_UNSAVED;   /* the stream is the split screen's lower view */
static uint16_t s_phase PORT_UNSAVED;  /* the one tile set the picture has for all its fires */

static uint32_t phase_at(void) {
    return s_second ? 0x1F26u : 0x1F24u;
}

/* The fire's step the player of this view shows, negative when none: shake_step_for's. */
static uint16_t players_phase(void) {
    return rd16(s_second ? 0x1F1Au : 0x1F18u);
}

void rival_flame_begin(const uint16_t pre[7]) {
    s_second = (rd16(0x03DC) & 0x0003) != 0 && pre[1] > 0x0070;
    if (s_drawn[s_second] && (players_phase() & 0x8000)) {
        wr16(phase_at(), 0xFFFF);  /* no tiles to send unless one burns in this picture too */
    }
    s_drawn[s_second] = false;
    const uint16_t own = players_phase();  /* the player's own, while theirs burns: the table has one entry in eight */
    s_phase = (own & 0x8000) ? 0xFFFF : (uint16_t)(own & 0xFFF8);
}

void rival_flame_car(const uint16_t head[9]) {
    if (s_drawing) {
        return;
    }
    int c = 0;
    for (c = 1; c < VH_CARS; ++c) {
        const uint32_t car = (uint32_t)c * CAR_SIZE;
        if (vh_rivals_burning(c) && head[2] == rd16(0xFAB4u + car) && head[8] == rd16(0xFABBu + car)) {
            break;
        }
    }
    const uint16_t room = (uint16_t)(rd16(DP + 0x1A) - rd16(DP + 0x84));
    if (c >= VH_CARS || room < ROOM || room >= 0x8000 || head[7] < FAR) {
        return;
    }
    const uint16_t beat = (uint16_t)(rd16(0x0024) >> 2);
    if (s_phase & 0x8000) {  /* the nearest rival with a fire, the first one sent, says which */
        s_phase = (uint16_t)(head[7] >= NEAR ? STEADY + 8u * (beat * 5u % 3u) : SPARK);
    }
    const bool small = head[7] < NEAR;
    if (small && s_phase != SPARK && s_phase < STEADY) {
        return;  /* the player's fire starting: its rings are too big for a car that far */
    }
    if (small && s_phase == SPARK && beat % 8u == 7u) {
        return;  /* (the streak flickers) */
    }
    const unsigned scale = head[7] < OWN ? head[7] : OWN;
    const unsigned down = MIDDLE - MIDDLE * scale / OWN;
    s_drawing = true;
    (void)port_tap_car(head);
    dsp4_objects_car_tail(rd16(0xFABFu + (uint32_t)c * CAR_SIZE), (uint16_t)(rd16(DP + 0x3C) + rd16(0x1F34) + 0x0138));
    uint32_t at = 0x860000u + bus_rd16(0x86C8B2u + s_phase);
    uint16_t y = rd16(DP + 0x84);
    for (int list = 0; list < 2; ++list, at += 2) {
        for (uint16_t w; (w = bus_rd16(at)) != 0 && (uint16_t)(rd16(DP + 0x1A) - y) > 8u; at += 6) {
            uint16_t out[2][2];
            if (small && s_phase != SPARK && (int16_t)bus_rd16(at + 2u) > -16) {
                continue;  /* the steady ball's upper half: some 12 x 5 points */
            }
            const unsigned n = port_tap_part(w, (uint16_t)(bus_rd16(at + 2u) + down), bus_rd16(at + 4u), out);
            for (unsigned i = 0; i < n; ++i) {
                wr16(0x1576u + y, out[i][0]);
                wr16(0x1578u + y, out[i][1]);
                y = (uint16_t)(y + 4);
            }
        }
        dsp4_objects_list_end();
    }
    wr16(DP + 0x84, y);
    s_drawing = false;
    s_drawn[s_second] = true;
}

void rival_flame_end(void) {
    if (s_drawn[s_second] && (players_phase() & 0x8000)) {
        wr16(phase_at(), s_phase);  /* race_frame.c sends these tiles with the picture */
    }
}
