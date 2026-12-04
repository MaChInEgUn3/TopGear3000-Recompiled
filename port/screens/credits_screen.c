// SPDX-License-Identifier: GPL-3.0-or-later

#include "screens.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "assets.h"
#include "convert.h"
#include "palette.h"
#include "port.h"
#include "tg3000.h"

/* The credits (ending_credits, $8A:D8C5; the DISPLAY CREDITS code, credits.txt, and the ending's
   end), drawn from what the game loads and keeps (docs/DECISIONS.md, "The credits drawn"):
   - the screen as ending_screen_setup sets it: BG mode 3, BG1 (the galaxy, 8bpp tiles at VRAM
     $2000, its 32x28 map at $1000: the screen's 224 lines) and BG2 (the text, the font's 4bpp tiles at 0, its 32x32 map
     at $1800) on the main screen, nothing on the sub screen, no colour math, no sprites;
   - BG1 not scrolled ($8A:DBA7's table: horizontal 0, vertical -1, never changed here);
   - BG2's vertical scroll from the scroll counter D+$78 ($0178): the loop writes the counter - 2
     and then steps it, so the scroll is $0178 - 3 once the loop ran, -1 (the table's) before;
   - BG2's horizontal scroll per line from the row table at $0D00 (HDMA channel 7, mode 2, into
     BG2's horizontal scroll: entries of a line count and a word, in order from line 0, a count of
     0 ends it; the rows' half-column centring, ending_text_line's $0D2E);
   - the colours as the game loaded them ($8A:F926, colours 0-127); the brightness $019B. */

#define CREDITS_SUB 0x8934u      /* $0008 under ending_credits (nmi_tail) */
#define DP_SCROLL 0x0178u        /* D+$78, D = $0100 */
#define ROW_TABLE 0x0D00u

static uint8_t g_bg1_tiles[1024u * 64u];
static size_t g_bg1_ntiles;
static uint8_t g_font_tiles[1024u * 64u];
static size_t g_font_ntiles;
static bool g_built;

bool credits_screen_active(void) {
    const credits_pieces* c = assets_credits();
    return c->map_ready && port_nmi_hook() == CREDITS_SUB && rd8(0x0000u) == 0x5Cu
        && rd8(0x0003u) == 0x80u && rd16(0x0001u) == 0x8807u;
}

static void credits_build(void) {
    if (g_built) {
        return;
    }
    size_t sz = 0;
    const uint8_t* t = asset_bytes(ASSET_CREDITS_BG1_TILES, &sz);
    g_bg1_ntiles = sz / 64u;
    if (t == NULL || g_bg1_ntiles == 0u || g_bg1_ntiles > 1024u) {
        port_fatal("credits: the galaxy's tiles not as measured");
    }
    convert_tiles_8bpp(t, g_bg1_ntiles, g_bg1_tiles);
    const uint8_t* f = asset_bytes(ASSET_PASSWORD_TEXT_DRAWINGS, &sz);
    g_font_ntiles = sz / 32u;
    if (f == NULL || g_font_ntiles < 2u || g_font_ntiles > 1024u) {
        port_fatal("credits: the font's tiles not as measured");
    }
    convert_tiles_4bpp(f, g_font_ntiles, g_font_tiles);
    /* tiles 0 and 1: the 32 zero words written after the font's upload */
    memset(g_font_tiles, 0, 2u * 64u);
    g_built = true;
}

/* BG2's horizontal scroll per line from the row table (non-repeat entries only: measured). */
static void credits_rows(uint16_t hofs[SCREEN_HEIGHT]) {
    unsigned at = ROW_TABLE;
    int y = 0;
    while (y < SCREEN_HEIGHT) {
        const uint8_t count = rd8(at);
        if (count == 0u) {
            break;
        }
        if ((count & 0x80u) != 0u) {
            port_fatal("credits: a row table entry in repeat mode (not measured)");
        }
        const uint16_t v = rd16((uint16_t)(at + 1u));
        for (unsigned k = 0; k < count && y < SCREEN_HEIGHT; ++k) {
            hofs[y++] = v;
        }
        at += 3u;
        if (at >= ROW_TABLE + 0x40u) {
            port_fatal("credits: the row table longer than measured");
        }
    }
    if (y < SCREEN_HEIGHT) {
        port_fatal("credits: the row table ends before the screen's last line (not measured)");
    }
}

static uint32_t credits_colour(unsigned index) {
    if (palette_source_of((uint8_t)index) != PAL_SRC_CREDITS) {
        char msg[80];
        snprintf(msg, sizeof(msg), "credits: colour %u not from the credits' colours", index);
        port_fatal(msg);
    }
    return convert_color(palette_get((uint8_t)index));
}

void credits_screen_draw(uint32_t* fb) {
    const uint8_t b = screen_decode_brightness("credits", rd8(0x019Bu));
    if (b == 0u) {
        screen_apply_brightness(fb, 0u);
        return;
    }
    credits_build();
    const credits_pieces* cp = assets_credits();
    size_t msz = 0;
    const uint8_t* map1 = asset_bytes(ASSET_CREDITS_BG1_MAP, &msz);
    if (map1 == NULL || msz != 32u * 28u * 2u) { /* 28 rows: the screen's 224 lines, not scrolled */
        char msg[80];
        snprintf(msg, sizeof(msg), "credits: the galaxy's map not as measured (%u bytes)", (unsigned)msz);
        port_fatal(msg);
    }
    if (rd16(0x0184u) != 0u) {
        port_fatal("credits: the text's pause (\"!\", D+$84) never measured");
    }
    uint16_t hofs[SCREEN_HEIGHT];
    credits_rows(hofs);
    const uint16_t counter = rd16(DP_SCROLL);
    const uint16_t vofs2 = counter == 0u ? 0xFFFFu : (uint16_t)(counter - 3u);
    const uint32_t back = credits_colour(0u);

    for (int y = 0; y < SCREEN_HEIGHT; ++y) {
        const int y2 = (y + vofs2 + 1) & 255;
        for (int x = 0; x < SCREEN_WIDTH; ++x) {
            /* BG1: the galaxy (8bpp, colours direct), no scroll */
            const uint16_t w1 = (uint16_t)(map1[2u * (unsigned)((y >> 3) * 32 + (x >> 3))]
                                           | (map1[2u * (unsigned)((y >> 3) * 32 + (x >> 3)) + 1u] << 8));
            const unsigned t1 = w1 & 0x3FFu;
            if (t1 >= g_bg1_ntiles) {
                port_fatal("credits: a galaxy tile past its block");
            }
            const int px1 = (w1 & 0x4000u) ? 7 - (x & 7) : (x & 7);
            const int py1 = (w1 & 0x8000u) ? 7 - (y & 7) : (y & 7);
            const uint8_t c1 = g_bg1_tiles[t1 * 64u + (unsigned)py1 * 8u + (unsigned)px1];
            const bool p1 = (w1 & 0x2000u) != 0u;
            /* BG2: the text */
            const int x2 = (x + hofs[y]) & 255;
            const uint16_t w2 = cp->text_map[(y2 >> 3) * 32 + (x2 >> 3)];
            const unsigned t2 = w2 & 0x3FFu;
            if (t2 >= g_font_ntiles) {
                port_fatal("credits: a text tile past the font");
            }
            const int px2 = (w2 & 0x4000u) ? 7 - (x2 & 7) : (x2 & 7);
            const int py2 = (w2 & 0x8000u) ? 7 - (y2 & 7) : (y2 & 7);
            const uint8_t c2 = g_font_tiles[t2 * 64u + (unsigned)py2 * 8u + (unsigned)px2];
            const bool p2 = (w2 & 0x2000u) != 0u;
            /* mode 3, front to back: BG1 priority 1, BG2 priority 1, BG1 priority 0, BG2 0 */
            uint32_t out = back;
            if (c1 != 0u && p1) {
                out = credits_colour(c1);
            } else if (c2 != 0u && p2) {
                out = credits_colour(((w2 >> 10) & 7u) * 16u + c2);
            } else if (c1 != 0u) {
                out = credits_colour(c1);
            } else if (c2 != 0u) {
                out = credits_colour(((w2 >> 10) & 7u) * 16u + c2);
            }
            fb[y * SCREEN_WIDTH + x] = out;
        }
    }
    screen_apply_brightness(fb, b);
}
