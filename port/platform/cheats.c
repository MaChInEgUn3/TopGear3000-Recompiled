// SPDX-License-Identifier: GPL-3.0-or-later

/* Cheats: see cheats.h. */

#include "cheats.h"

#include <stdio.h>
#include <string.h>

#include "savestate.h"
#include "settings.h"
#include "tg3000.h"
#include "rom_release.h"
#include "whiteout_mod.h"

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

/* ---- the shop unlock ---- */

#define SHOP_LISTS 10u           /* lists 1-10, their counts at $036F-$0378 */
#define SHOP_COUNTS 0x036Fu
#define SHOP_WHITEOUT 9u         /* list 10, White out: opened by its mod only (whiteout_mod.h) */
#define SHOP_SPLIT_RET 0x8C21u   /* split_screen_setup's task return for the shop ($80:8C21) */

/* Saved with a save state (cheats.c is a saved module, savestate_pe.ld / savestate_elf.ld): a
   state taken in the shop holds the raised counts in the game's memory and these with them. */
static bool g_shop_raised;                  /* between a raising split and its join */
static uint8_t g_shop_real[SHOP_LISTS];     /* the game's counts at the split */
static uint8_t g_shop_shown[SHOP_LISTS];    /* what the shop was given */
static bool g_shop_trace PORT_UNSAVED;     /* --cheat-trace, a test setting */
static bool g_shop_seen;                    /* the trace only: a shop entered with the unlock off */

void cheats_set_trace(bool on) {
    g_shop_trace = on;
}

/* The most each list's count reaches in any championship: the game's own walk, read from the
   ROM. results_init ($84:A4ED) sets the counts from $83:85AB (+6: $036E); the championship then
   goes from track 0 along the difficulty's track order (track_next, $84:A41B: $8A:CAC4, $CADE,
   $CB01, to $FF) and before each track's shop result_tally ($84:A34B) counts up list
   $85:D590[offset + slot] when the difficulty's results byte for the track ($85:D501, $D530,
   $D55F) is set, result_slot_step then moving the slot on by 4 (offsets 0, $1C, $44). The
   largest of the three difficulties' last counts, list by list. */
static void shop_totals(uint8_t out[SHOP_LISTS]) {
    static const uint32_t k_results[3] = {0x85D501u, 0x85D530u, 0x85D55Fu};
    static const uint16_t k_offsets[3] = {0x0000u, 0x001Cu, 0x0044u};
    /* the track orders through tg3000_rom, as track_next reads them (the loaded release's place;
       the other tables as the decomp reads them, at their USA addresses) */
    const uint32_t k_orders[3] = {tg3000_rom(0x8ACAC4u), tg3000_rom(0x8ACADEu), tg3000_rom(0x8ACB01u)};
    memset(out, 0, SHOP_LISTS);
    for (int v = 0; v < 3; ++v) {
        uint8_t n[16];
        for (uint32_t i = 0; i < 16u; ++i) {
            n[i] = bus_rd8(0x8385B1u + i);
        }
        uint16_t slot = 0;
        for (uint32_t k = 0; k < 0x40u; ++k) {
            const uint8_t track = bus_rd8(k_orders[v] + k);
            if (track == 0xFFu) {
                break;
            }
            if (bus_rd8(k_results[v] + track) != 0u) {
                const uint16_t list = bus_rd16(0x85D590u + (uint16_t)(k_offsets[v] + slot));
                if (list < 16u) {
                    n[list]++;
                }
                slot = (uint16_t)(slot + 4u);
            }
        }
        for (unsigned i = 0; i < SHOP_LISTS; ++i) {
            if (n[i + 1u] > out[i]) {
                out[i] = n[i + 1u];
            }
        }
    }
}

static void shop_trace_line(const char* what, unsigned long frame, const uint8_t* a, const uint8_t* b) {
    printf("cheat: shop %s frame %lu lists", what, frame);
    for (unsigned i = 0; i < SHOP_LISTS; ++i) {
        printf(" %u", (unsigned)a[i]);
    }
    if (b != NULL) {
        printf(" ->");
        for (unsigned i = 0; i < SHOP_LISTS; ++i) {
            printf(" %u", (unsigned)b[i]);
        }
    }
    /* the progress the unlock must leave alone: the track, the results slot, the difficulty
       bits, player 1's money (BCD) and the five upgrade bytes (lists 6-10, $0398-$039C) */
    printf(" | track %u slot %u mode %04X money %04X%04X upgrades %02X %02X %02X %02X %02X\n",
           (unsigned)rd16(0x0444), (unsigned)rd16(0x036C), (unsigned)rd16(0x03DC), (unsigned)rd16(0x0390),
           (unsigned)rd16(0x038E), (unsigned)rd8(0x0398), (unsigned)rd8(0x0399), (unsigned)rd8(0x039A),
           (unsigned)rd8(0x039B), (unsigned)rd8(0x039C));
    fflush(stdout);
}

/* The USA's and Europe's cartridges only: shop_totals reads the start counts ($83:85B1), the
   three results tables and the list table ($85:D501-$85:D620) at their USA addresses, as the
   decomp does; on Europe they must be the USA's bytes where the map puts them. The Japanese shop
   is not checked. */
static bool shop_release_ok(void) {
    if (rom_release_current() == TG3000_JAPAN) {
        rom_release_note_off("the shop unlock cheat (the Japanese shop is not checked)");
        return false;
    }
    return rom_release_same_or_off(0x8385B1u, 16u, "the shop unlock cheat (the shop's start counts)")
           && rom_release_same_or_off(0x85D501u, 0x120u, "the shop unlock cheat (the shop's results tables)");
}

void cheats_shop_split(unsigned long frame) {
    g_shop_raised = false;
    /* a code address read back: compared as the USA's (code_us, decomp src/tg3000.h) */
    if (code_us(0x80, rd16(0x1D9A)) != SHOP_SPLIT_RET) {
        return;  /* the championship's or the ticker's split */
    }
    const bool unlock = settings_current()->cheat_shop_unlock;
    const bool whiteout = whiteout_mod_on();
    if ((unlock || whiteout) && !shop_release_ok()) {
        return;
    }
    if (!unlock && !whiteout) {
        if (g_shop_trace) {
            uint8_t real[SHOP_LISTS];
            for (unsigned i = 0; i < SHOP_LISTS; ++i) {
                real[i] = rd8(SHOP_COUNTS + i);
            }
            shop_trace_line("entered (unlock off)", frame, real, NULL);
            g_shop_seen = true;
        }
        return;
    }
    uint8_t total[SHOP_LISTS] = {0};
    if (unlock) {
        shop_totals(total);
    }
    if (whiteout) {
        /* the shop stops at its first list with nothing in it, so White out shows once the game
           (or the unlock) has opened the nine before it */
        total[SHOP_WHITEOUT] = 1;
    }
    for (unsigned i = 0; i < SHOP_LISTS; ++i) {
        g_shop_real[i] = rd8(SHOP_COUNTS + i);
        g_shop_shown[i] = total[i] > g_shop_real[i] ? total[i] : g_shop_real[i];
        wr8(SHOP_COUNTS + i, g_shop_shown[i]);
    }
    g_shop_raised = true;
    if (g_shop_trace) {
        shop_trace_line("unlocked", frame, g_shop_real, g_shop_shown);
    }
}

void cheats_shop_join(unsigned long frame) {
    if (!g_shop_raised) {
        if (g_shop_seen) {
            g_shop_seen = false;
            uint8_t now[SHOP_LISTS];
            for (unsigned i = 0; i < SHOP_LISTS; ++i) {
                now[i] = rd8(SHOP_COUNTS + i);
            }
            shop_trace_line("left (unlock off)", frame, now, NULL);
        }
        return;
    }
    g_shop_raised = false;
    /* written back only if the counts are still the ones given (nothing in the shop writes them;
       a check, not a path the game takes) */
    bool same = true;
    for (unsigned i = 0; i < SHOP_LISTS; ++i) {
        same = same && rd8(SHOP_COUNTS + i) == g_shop_shown[i];
    }
    if (same) {
        for (unsigned i = 0; i < SHOP_LISTS; ++i) {
            wr8(SHOP_COUNTS + i, g_shop_real[i]);
        }
    }
    if (g_shop_trace) {
        uint8_t now[SHOP_LISTS];
        for (unsigned i = 0; i < SHOP_LISTS; ++i) {
            now[i] = rd8(SHOP_COUNTS + i);
        }
        shop_trace_line(same ? "given back" : "changed by the game, left", frame, now, NULL);
    }
}
