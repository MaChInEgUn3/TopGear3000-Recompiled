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

/* The game's ending's two pictures (ending_run, $8A:D017, NMI $80:FCAD; ending_scene1, $8A:D186,
   NMI $80:FCCB), drawn from the pieces assets.c keeps (assets_ending; docs/DECISIONS.md, "The
   ending drawn"). The screen as the table $8A:DBA7 and the scenes set it:
   - BG mode 1 with BG3 in front ($19; the second picture $39: BG1 and BG2 16x16 tiles; the first:
     BG1 16x16 only); BG1's map at $2000, BG2's at $2800, BG3's at $3000; BG1's and BG2's tiles at
     $4000 (the beam's from tile $200), BG3's at 0 (2bpp: the font at tile $100); sprites 8x8 and
     16x16, their tiles at 0 and $1000;
   - BG1 scrolled horizontally by the latched $013E >> 4, vertically -1; BG2 -1 and -1; BG3 0, 0;
   - the first picture: BG1, BG2, BG3 and sprites on the main screen; colour maths only for sprites
     of palettes 4-7 (none: a stop);
   - the second: BG1, BG3 and sprites on the main screen, BG2 on the sub screen; the backdrop and
     sprites of palettes 4-7 have the sub screen added (BG2, or the fixed colour where BG2 is
     clear: the latched $015E in all three colours);
   - colours as loaded (0-31, $80-$BF, $F0-$FF) and $20-$2F as sent from $0D00 each frame; the
     brightness $019B. */

#define RANK_BG3_HI 11
#define RANK_OBJ3 10
#define RANK_BG1_HI 9
#define RANK_BG2_HI 8
#define RANK_OBJ2 7
#define RANK_BG1_LO 6
#define RANK_BG2_LO 5
#define RANK_OBJ1 4
#define RANK_OBJ0 2
#define RANK_BG3_LO 1

static uint8_t g_tiles_a[512u * 64u], g_tiles_b[512u * 64u], g_beam[128u * 64u], g_obj_b[128u * 64u];
static size_t g_na, g_nb, g_nbeam, g_nobj_b;
static uint8_t g_ship_bg[1024u * 64u], g_ship_obj[256u * 64u];
static size_t g_nship_bg, g_nship_obj;
static bool g_built3;
static uint8_t g_font2[64u * 64u];    /* BG3 tiles $100.. (2bpp) */
static size_t g_nfont;
static uint8_t g_low[16u * 64u];      /* BG3 tiles 0..10 and the sprites' first tiles: VRAM 0..80 */
static bool g_built;

bool ending_screen_active(void) {
    const ending_pieces* e = assets_ending();
    const uint16_t sub = port_nmi_hook();
    return e->scene != 0 && e->has_text && e->has_colours && e->has_oam && e->latched
        && rd8(0x0000u) == 0x5Cu && rd8(0x0003u) == 0x80u && rd16(0x0001u) == 0x8807u
        && ((e->scene == 1 && sub == 0xFCADu) || (e->scene == 2 && sub == 0xFCCBu)
            || (e->scene == 3 && sub == 0xFCE9u));
}

static void conv4(int id, uint8_t* out, size_t* n, size_t max) {
    size_t sz = 0;
    const uint8_t* d = asset_bytes(id, &sz);
    *n = sz / 32u;
    if (d == NULL || *n == 0u || *n > max) {
        port_fatal("ending: a block's tiles not as measured");
    }
    convert_tiles_4bpp(d, *n, out);
}

static void ending_build(void) {
    if (g_built) {
        return;
    }
    conv4(ASSET_ENDING_TILES_A, g_tiles_a, &g_na, 512u);
    conv4(ASSET_ENDING_TILES_B, g_tiles_b, &g_nb, 512u);
    conv4(ASSET_ENDING_BEAM, g_beam, &g_nbeam, 128u);
    conv4(ASSET_ENDING_OBJ_B, g_obj_b, &g_nobj_b, 128u);
    /* BG3's font: $88:FEC3's first 16 bytes of every 32 (two planes) */
    size_t sz = 0;
    const uint8_t* f = asset_bytes(ASSET_MENU_TEXT_A, &sz);
    g_nfont = 30u;
    if (f == NULL || sz < g_nfont * 32u) {
        port_fatal("ending: BG3's font not as measured");
    }
    uint8_t raw[30u * 16u];
    for (size_t t = 0; t < g_nfont; ++t) {
        memcpy(&raw[t * 16u], &f[t * 32u], 16u);
    }
    convert_tiles_2bpp(raw, g_nfont, g_font2);
    /* VRAM words 0..80 ($8A:DB47), the rest of those tiles cleared: as 2bpp (BG3) the first 10
       tiles and a word, as 4bpp (sprites) tiles 0..5 */
    uint8_t low[16u * 32u];
    memset(low, 0, sizeof(low));
    for (unsigned w = 0; w < 81u; ++w) {
        const uint16_t v = bus_rd16(tg3000_rom(0x8ADB47u) + 2u * w);
        low[2u * w] = (uint8_t)(v & 0xFFu);
        low[2u * w + 1u] = (uint8_t)(v >> 8);
    }
    convert_tiles_4bpp(low, 16u, g_low);
    g_built = true;
}

static void ending_build3(void) {
    if (g_built3) {
        return;
    }
    conv4(ASSET_ENDING_SHIP_BG, g_ship_bg, &g_nship_bg, 1024u);
    conv4(ASSET_ENDING_SHIP_OBJ, g_ship_obj, &g_nship_obj, 256u);
    g_built3 = true;
}

static uint8_t g_low2[32u * 64u];
static bool g_low2_built;

/* BG3's 2bpp tile t: 0..20 from VRAM words 0..167 (the sprites' 81 words, then cleared), 21..$FF
   cleared, $100.. from the font; any other stops. */
static uint8_t bg3_pixel(unsigned t, int px, int py) {
    if (!g_low2_built) {
        uint8_t low[21u * 16u];
        memset(low, 0, sizeof(low));
        for (unsigned w = 0; w < 81u; ++w) {
            const uint16_t v = bus_rd16(tg3000_rom(0x8ADB47u) + 2u * w);
            low[2u * w] = (uint8_t)(v & 0xFFu);
            low[2u * w + 1u] = (uint8_t)(v >> 8);
        }
        convert_tiles_2bpp(low, 21u, g_low2);
        g_low2_built = true;
    }
    if (t < 21u) {
        return g_low2[t * 64u + (unsigned)py * 8u + (unsigned)px];
    }
    if (t < 0x100u) {
        return 0; /* VRAM words 168..$7FF: the 64 KB clear's, nothing else written there */
    }
    if (t < 0x100u + g_nfont) {
        return g_font2[(t - 0x100u) * 64u + (unsigned)py * 8u + (unsigned)px];
    }
    if (t < 0x200u) {
        return 0; /* VRAM words past the font's 240 up to $0FFF: cleared */
    }
    char msg[64];
    snprintf(msg, sizeof(msg), "ending: a BG3 tile not measured (%u)", t);
    port_fatal(msg);
    return 0;
}

/* A BG1/BG2 4bpp tile t (tiles at $4000): the picture's block, the beam's from $200; the rest of
   the tiles the 64 KB clear left blank; tiles the first picture's block left in the second stop. */
static uint8_t bg_pixel(int scene, unsigned t, int px, int py) {
    const unsigned o = (unsigned)py * 8u + (unsigned)px;
    if (t >= 0x200u) {
        if (t - 0x200u < g_nbeam) {
            return g_beam[(t - 0x200u) * 64u + o];
        }
        return 0;
    }
    if (scene == 3) {
        if (t < g_nship_bg) {
            return g_ship_bg[t * 64u + o];
        }
        if (t >= g_na && t >= g_nb) {
            return 0; /* past every block sent there: the 64 KB clear's (the map's fill, $180) */
        }
        char msg[80];
        snprintf(msg, sizeof(msg), "ending: a third-picture BG1 tile an earlier picture left (%u)", t);
        port_fatal(msg);
    }
    if (scene == 1) {
        return t < g_na ? g_tiles_a[t * 64u + o] : 0;
    }
    if (t < g_nb) {
        return g_tiles_b[t * 64u + o];
    }
    if (t < g_na) {
        char msg[80];
        snprintf(msg, sizeof(msg), "ending: a tile the first picture left, in the second (%u)", t);
        port_fatal(msg);
    }
    return 0;
}

/* A map pixel: c (0 clear) and its palette, priority. 16x16 tiles: t, t+1, t+16, t+17. */
static uint8_t map_pixel(int scene, const uint16_t* map, bool big, int mx, int my, unsigned* pal, bool* hi) {
    const int cell = big ? 16 : 8;
    const int col = (mx / cell) & 31, row = (my / cell) & 31;
    const uint16_t w = map[row * 32 + col];
    int px = mx % cell, py = my % cell;
    if (w & 0x4000u) {
        px = cell - 1 - px;
    }
    if (w & 0x8000u) {
        py = cell - 1 - py;
    }
    unsigned t = w & 0x3FFu;
    if (big) {
        t = (t + (unsigned)(px >> 3) + 16u * (unsigned)(py >> 3)) & 0x3FFu;
    }
    *pal = (w >> 10) & 7u;
    *hi = (w & 0x2000u) != 0u;
    return bg_pixel(scene, t, px & 7, py & 7);
}

static uint16_t colour15(const ending_pieces* e, unsigned i) {
    if (i >= 0x20u && i < 0x30u) {
        return (uint16_t)(e->colours20[2u * (i - 0x20u)] | (e->colours20[2u * (i - 0x20u) + 1u] << 8));
    }
    if (palette_source_of((uint8_t)i) != PAL_SRC_ENDING) {
        char msg[64];
        snprintf(msg, sizeof(msg), "ending: colour %u not from the ending's colours", i);
        port_fatal(msg);
    }
    return palette_get((uint8_t)i);
}

typedef struct {
    uint8_t colour; /* 0: none */
    uint8_t prio;
} obj_px;

static void obj_line(const ending_pieces* e, int y, obj_px line[SCREEN_WIDTH]) {
    memset(line, 0, sizeof(obj_px) * SCREEN_WIDTH);
    int count = 0;
    for (int k = 0; k < 128; ++k) {
        const uint8_t* b = &e->oam[k * 4];
        const uint8_t hi = (uint8_t)((e->oam[0x200 + (k >> 2)] >> ((k & 3) * 2)) & 3u);
        const int dim = (hi & 2u) ? 16 : 8;
        const int row = (y - b[1]) & 0xFF;
        if (row >= dim) {
            continue;
        }
        int x = b[0] | ((hi & 1u) << 8);
        if (x >= 256) {
            x -= 512;
        }
        if (x + dim <= 0) {
            continue;
        }
        if (++count > 32) {
            port_fatal("ending: more than 32 sprites on a line (not measured)");
        }
        const uint8_t attr = b[3];
        const unsigned pal = (attr >> 1) & 7u, prio = (attr >> 4) & 3u;
        const bool hf = (attr & 0x40u) != 0u, vf = (attr & 0x80u) != 0u;
        const bool second = (attr & 1u) != 0u;
        const int ry = vf ? dim - 1 - row : row;
        for (int c = 0; c < dim; ++c) {
            const int sx = x + c;
            if (sx < 0 || sx >= SCREEN_WIDTH || line[sx].colour != 0u) {
                continue;
            }
            const int rx = hf ? dim - 1 - c : c;
            const unsigned t = ((unsigned)b[2] + (unsigned)(rx >> 3) + 16u * (unsigned)(ry >> 3)) & 0xFFu;
            uint8_t v = 0;
            if (!second && e->scene == 3 && t >= 4u) {
                /* the third picture: $8A:F3F0 at VRAM word $0040 (tile 4 on) */
                if (t - 4u >= g_nship_obj) {
                    char msg[64];
                    snprintf(msg, sizeof(msg), "ending: a third-picture sprite tile not measured (%u)", t);
                    port_fatal(msg);
                }
                v = g_ship_obj[(t - 4u) * 64u + (unsigned)(ry & 7) * 8u + (unsigned)(rx & 7)];
            } else if (!second) {
                if (t >= 16u) { /* the 81 words cover tiles 0-5; 6-15 cleared */
                    char msg[64];
                    snprintf(msg, sizeof(msg), "ending: a sprite tile not measured (%u)", t);
                    port_fatal(msg);
                }
                v = g_low[t * 64u + (unsigned)(ry & 7) * 8u + (unsigned)(rx & 7)];
            } else {
                if (e->scene != 2 || t >= g_nobj_b) {
                    char msg[64];
                    snprintf(msg, sizeof(msg), "ending: a second-table sprite tile not measured (%u)", t);
                    port_fatal(msg);
                }
                v = g_obj_b[t * 64u + (unsigned)(ry & 7) * 8u + (unsigned)(rx & 7)];
            }
            if (v != 0u) {
                line[sx].colour = (uint8_t)(0x80u + pal * 16u + v);
                line[sx].prio = (uint8_t)prio;
            }
        }
    }
}

static uint32_t rgb15(uint16_t c) {
    return convert_color(c);
}

static uint16_t add15(uint16_t a, uint16_t b) {
    unsigned r = (a & 31u) + (b & 31u), g = ((a >> 5) & 31u) + ((b >> 5) & 31u),
             bl = ((a >> 10) & 31u) + ((b >> 10) & 31u);
    if (r > 31u) r = 31u;
    if (g > 31u) g = 31u;
    if (bl > 31u) bl = 31u;
    return (uint16_t)(r | (g << 5) | (bl << 10));
}

void ending_screen_draw(uint32_t* fb) {
    const uint8_t b = screen_decode_brightness("ending", rd8(0x019Bu));
    if (b == 0u) {
        screen_apply_brightness(fb, 0u);
        return;
    }
    ending_build();
    const ending_pieces* e = assets_ending();
    const int scene = e->scene;
    if (scene == 3) {
        ending_build3();
    }
    const bool bg2_big = scene == 2;
    const uint16_t fixed = (uint16_t)(e->fixed | (e->fixed << 5) | (e->fixed << 10));
    static obj_px line[SCREEN_WIDTH];
    for (int y = 0; y < SCREEN_HEIGHT; ++y) {
        obj_line(e, y, line);
        for (int x = 0; x < SCREEN_WIDTH; ++x) {
            int rank = 0;
            uint16_t col = colour15(e, 0u);
            bool math = scene == 2; /* the backdrop: added to in the second picture */
            unsigned pal = 0;
            bool hi = false;
            /* BG1: 16x16, scrolled */
            const int y1 = y;
            if (scene == 2 && ((y1 / 16) & 31) >= 16) {
                port_fatal("ending: BG1's map past its fill (not measured)");
            }
            const bool big1 = scene != 3; /* the third picture: BG mode $09, 8x8 tiles */
            const uint8_t c1 = map_pixel(scene, e->bg1_map, big1, (x + e->bg1_hofs) & (big1 ? 511 : 255),
                                         y1 & (big1 ? 511 : 255), &pal, &hi);
            if (c1 != 0u) {
                const int r = hi ? RANK_BG1_HI : RANK_BG1_LO;
                if (r > rank) {
                    rank = r;
                    col = colour15(e, pal * 16u + c1);
                    math = scene == 3; /* the third picture adds the fixed colour to BG1 only */
                }
            }
            /* BG2 (the beam): main screen in the first picture, sub screen in the second */
            unsigned pal2 = 0;
            bool hi2 = false;
            const uint8_t c2 = scene == 3 ? 0u
                             : map_pixel(scene, e->bg2_map, bg2_big, (x - 1) & (bg2_big ? 511 : 255),
                                         y & (bg2_big ? 511 : 255), &pal2, &hi2);
            if (scene == 1 && c2 != 0u) {
                const int r = hi2 ? RANK_BG2_HI : RANK_BG2_LO;
                if (r > rank) {
                    rank = r;
                    col = colour15(e, pal2 * 16u + c2);
                    math = false;
                }
            }
            /* BG3: the text, 2bpp, vertical 0 (line y + 1) */
            const int y3 = (y + 1) & 255;
            const uint16_t w3 = e->text_map[(y3 >> 3) * 32 + (x >> 3)];
            int px3 = x & 7, py3 = y3 & 7;
            if (w3 & 0x4000u) px3 = 7 - px3;
            if (w3 & 0x8000u) py3 = 7 - py3;
            const uint8_t c3 = bg3_pixel(w3 & 0x3FFu, px3, py3);
            if (c3 != 0u) {
                const int r = (w3 & 0x2000u) ? RANK_BG3_HI : RANK_BG3_LO;
                if (r > rank) {
                    rank = r;
                    col = colour15(e, ((w3 >> 10) & 7u) * 4u + c3);
                    math = false;
                }
            }
            /* sprites */
            if (line[x].colour != 0u) {
                static const int ranks[4] = {RANK_OBJ0, RANK_OBJ1, RANK_OBJ2, RANK_OBJ3};
                const int r = ranks[line[x].prio];
                if (r > rank) {
                    rank = r;
                    col = colour15(e, line[x].colour);
                    const bool hipal = line[x].colour >= 0xC0u;
                    if (hipal && scene == 1) {
                        port_fatal("ending: a sprite of palettes 4-7 in the first picture (colour maths not measured)");
                    }
                    if (hipal && scene == 3) {
                        port_fatal("ending: a sprite of palettes 4-7 in the third picture (not measured)");
                    }
                    math = scene == 2 && hipal;
                }
            }
            if (math) {
                /* the second picture: the sub screen (BG2, or the fixed colour where it is clear); the
                   third: the fixed colour (CGWSEL $00) */
                const uint16_t subc = c2 != 0u ? colour15(e, pal2 * 16u + c2) : fixed;
                col = add15(col, subc);
            }
            fb[y * SCREEN_WIDTH + x] = rgb15(col);
        }
    }
    screen_apply_brightness(fb, b);
}
