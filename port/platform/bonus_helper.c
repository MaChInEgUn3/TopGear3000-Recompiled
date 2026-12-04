// SPDX-License-Identifier: GPL-3.0-or-later

/* The secret-bonus helper: see bonus_helper.h. Reads the game's memory and the player's ROM only. */

#include "bonus_helper.h"

#include <stdio.h>
#include <string.h>

#include "assets.h"
#include "screens.h"
#include "tg3000.h"

/* The two human cars' records (the race's D for each: +$7C is $027C and $032F). */
static const uint16_t k_car[2] = {0x0200, 0x02B3};

static uint32_t bcd16(uint16_t v) {
    return (uint32_t)((v >> 12) & 15) * 1000u + ((v >> 8) & 15) * 100u + ((v >> 4) & 15) * 10u
         + (v & 15);
}

/* A decimal number as the game keeps it: low word (4 digits) then high word. */
static uint32_t bcd32(uint16_t lo, uint16_t hi) { return bcd16(hi) * 10000u + bcd16(lo); }

uint32_t bonus_helper_value(int bit) {
    if (bit < 0 || bit >= 16) return 0;
    const uint32_t at = 0x84A2DBu + (uint32_t)bit * 4u;
    return bcd32(bus_rd16(at), bus_rd16(at + 2u));
}

uint32_t bonus_helper_place_prize(uint16_t p) {
    if (p & 0x8000) return 0;
    const uint32_t at = 0x84A2B3u + (uint32_t)(uint16_t)(p << 2);
    return bcd32(bus_rd16(at), bus_rd16(at + 2u));
}

/* money_skip_bonus ($8A:C355): ADC #$5000 at $8A:C362, ADC #$0007 at $8A:C36E. */
uint32_t bonus_helper_skip_value(void) { return bcd32(bus_rd16(0x8AC363u), bus_rd16(0x8AC36Fu)); }

uint16_t bonus_helper_laps_left(const BonusCar* c) {
    if (c->laps_done == 0xFFFF) return c->laps_total;
    return c->laps_done >= c->laps_total ? 0 : (uint16_t)(c->laps_total - c->laps_done);
}

bool bonus_helper_read(BonusStatus* s) {
    memset(s, 0, sizeof *s);
    if (!race_screen_active() || assets_race_vs()) return false;
    if (rd16(0x03DC) & 0x2000) return false;  /* the title's demo race (timer_0d7e_tick sets bit 13) */
    s->in_race = true;
    s->players = (rd16(0x03DC) & 0x0003) != 0 ? 2 : 1;  /* contact_slot's test: both cars race */
    for (int i = 0; i < 2; i++) {
        const uint16_t d = k_car[i];
        BonusCar* c = &s->car[i];
        c->bits = rd16(d + 0x7Cu);
        c->laps_done = rd16(d + 0x35u);
        c->laps_total = rd16(0x1F06);
        c->nitro_timer = rd16(d + 0x31u);
        c->nitro_left = rd8(d + 0x4Eu);
        c->finished = (rd16(d + 0x44u) & 0x0001) != 0;
        c->jump = (rd16(d + 0x1Au) & 0x7FFF) == 0x0001;
        c->warp = (rd16(d + 0x44u) & 0x0020) != 0;
    }
    return true;
}

static uint32_t bits_value(uint16_t bits) {
    uint32_t v = 0;
    for (int b = 0; b < 16; b++)
        if (bits & (1u << b)) v += bonus_helper_value(b);
    return v;
}

void bonus_helper_trace(unsigned long frame) {
    static bool was_in_race, have_end[2], started, was_finished[2];
    static uint16_t end_bits[2];
    static uint32_t money[2];
    static const uint16_t k_money[2] = {0x038E, 0x03BD};
    static const uint16_t k_place[2] = {0x03A8, 0x03D7};
    BonusStatus s;
    const bool in_race = bonus_helper_read(&s);
    if (in_race) {
        if (!was_in_race) {
            printf("bonus: race start frame %lu players %d mode %04X\n", frame, s.players,
                   rd16(0x03DC));
            fflush(stdout);
        }
        for (int i = 0; i < 2; i++) {
            /* the line of the last lap: the JUMP and WARP items' state then (bonus B, a mod) */
            const bool at_line = s.car[i].finished && bonus_helper_laps_left(&s.car[i]) == 0;
            if (i < s.players && at_line && (!was_in_race || !was_finished[i])) {
                printf("bonus: line frame %lu player %d jump %d warp %d (+$1A %04X +$44 %04X)\n", frame, i + 1,
                       s.car[i].jump ? 1 : 0, s.car[i].warp ? 1 : 0, rd16(k_car[i] + 0x1Au),
                       rd16(k_car[i] + 0x44u));
                fflush(stdout);
            }
            was_finished[i] = at_line;
            /* the frame each bonus is lost (or won), to see on a picture what took it */
            if (was_in_race && s.car[i].bits != end_bits[i]) {
                printf("bonus: change frame %lu player %d bits %04X -> %04X\n", frame, i + 1, end_bits[i],
                       s.car[i].bits);
                fflush(stdout);
            }
            end_bits[i] = s.car[i].bits;
        }
    } else if (was_in_race) {
        printf("bonus: race end frame %lu player 1 bits %04X player 2 bits %04X\n", frame,
               end_bits[0], end_bits[1]);
        fflush(stdout);
        have_end[0] = have_end[1] = true;
    }
    was_in_race = in_race;
    for (int i = 0; i < 2; i++) {
        const uint32_t m = bcd32(rd16(k_money[i]), rd16(k_money[i] + 2u));
        if (started && m > money[i]) {
            if (have_end[i]) {
                /* the bits as the race left them (race_wrapper_tail copies them to $03AB/$03DA;
                   the words themselves are cleared before the prize: measured) */
                const uint16_t bits = end_bits[i], place = rd16(k_place[i]);
                printf("bonus: paid frame %lu player %d place %u bits %04X predicted %lu paid %lu\n",
                       frame, i + 1, (unsigned)(place & 0x8000 ? 0 : place + 1), bits,
                       (unsigned long)(bonus_helper_place_prize(place) + bits_value(bits)),
                       (unsigned long)(m - money[i]));
                have_end[i] = false;
            } else {
                printf("bonus: money frame %lu player %d +%lu\n", frame, i + 1,
                       (unsigned long)(m - money[i]));
            }
            fflush(stdout);
        }
        money[i] = m;
    }
    started = true;
}
