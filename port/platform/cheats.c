// SPDX-License-Identifier: GPL-3.0-or-later

/* Cheats from the in-game menu: see cheats.h. */

#include "cheats.h"

#include "tg3000.h"

void cheats_apply(bool track_select, bool never_fail) {
    uint16_t want = 0;
    if (track_select) {
        want |= 0x0004u;  /* password_code_infodata */
    }
    if (never_fail) {
        want |= 0x0001u;  /* password_code_mick4claudia */
    }
    if (want != 0u && (rd16(0x03E2) & want) != want) {
        wr16(0x03E2, (uint16_t)(rd16(0x03E2) | want));
    }
}

static uint32_t bcd_to_bin(uint16_t lo, uint16_t hi) {
    uint32_t v = 0;
    for (int i = 3; i >= 0; --i) {
        v = v * 10u + ((hi >> (4 * i)) & 0xFu);
    }
    for (int i = 3; i >= 0; --i) {
        v = v * 10u + ((lo >> (4 * i)) & 0xFu);
    }
    return v;
}

static void bin_to_bcd(uint32_t v, uint16_t* lo, uint16_t* hi) {
    uint16_t l = 0, h = 0;
    for (int i = 0; i < 4; ++i) {
        l = (uint16_t)(l | ((v % 10u) << (4 * i)));
        v /= 10u;
    }
    for (int i = 0; i < 4; ++i) {
        h = (uint16_t)(h | ((v % 10u) << (4 * i)));
        v /= 10u;
    }
    *lo = l;
    *hi = h;
}

void cheats_add_money(uint32_t credits) {
    static const uint16_t k_money[2] = {0x038E, 0x03BD};  /* each player's: low 4 digits, high 4 */
    for (int p = 0; p < 2; ++p) {
        uint32_t v = bcd_to_bin(rd16(k_money[p]), rd16((uint32_t)k_money[p] + 2u)) + credits;
        if (v > 99999999u) {
            v = 99999999u;
        }
        uint16_t lo, hi;
        bin_to_bcd(v, &lo, &hi);
        wr16(k_money[p], lo);
        wr16((uint32_t)k_money[p] + 2u, hi);
    }
}
