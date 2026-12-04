// SPDX-License-Identifier: GPL-3.0-or-later

#include "screens.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "assets.h"
#include "convert.h"
#include "port.h"
#include "tg3000.h"

/* The ticker ($80:E4E6, ticker_screen), measured facts (notes/probe/TICKER.md):
   - Active when: $0008 == $B97B, the two-task split is on, and the ticker's load was seen in
     its order (assets.c): the font $88:8601 noted and sent, the Mode 7 drawings (unpacked
     $88:8C7D) streamed, the map cleared with the fixed byte 0, the map's 7 rows of 17 tiles
     (unpacked $95:8000) streamed; then the top half's sprite table and colours as the NMI sent
     them.
   - The top half (task 1, screen lines 0..107) is the ticker; the bottom half (task 2) takes the
     early leave in one-player games and stays dark ($029B = 0): lines 108..223 are black. In
     two-player games (two_race.txt, the decomp's check movie, after the race) it is player 2's
     ticker: its block $029C..$02C1 the top's own, lines 108..116 black, the half on lines
     117..223 with its own brightness ($029B), sprite table ($81:1100/$1500) and colours
     ($81:0700) as irq_menu_frame sends them. The line tables ($81:CBF9..) hand the picture
     task 1's view block ($012E..) for lines 0..115, then task 2's ($022E..) from line 116: its
     offsets measured fixed ($FF96, $FF5E: the top's moved 116 lines), its matrix and centre
     the top's fixed ones. The same Mode 7 map and drawings for both halves.
   - The top half's shadow block ($019C..$01C1) is one fixed block for the whole run: Mode 7
     (BG1 + objects on the main screen), objects 8x8/16x16 with their drawings at the font
     (OBJSEL $02), no windows, no colour maths.
   - The Mode 7 picture: a 128x128 map, tile 0 everywhere but its top-left 17x7 tiles
     ($95:8000), drawings the 101 8bpp tiles of $88:8C7D; colour 0 see-through; wraps around.
     Its view is the game's own block at $012E..$013D (ticker_scene_step, DP $0100: horizontal
     and vertical offset, the matrix, the centre), which the screen's line tables ($81:CBF9..)
     hand to the picture from its first line to past the split. In the pass ($03A8 = 5) the
     matrix is the identity and the centre (64, 28). After a race won ($03A8 = 0, race_win.txt)
     the zoom-in turns the picture (a rotation, no scaling) while the centre's X walks from $40
     to $66: drawn with the console's arithmetic, 0 px over the whole screen; any other matrix
     stops.
   - Objects: the sprite table as sent; drawings 0..185 the font $88:8601 (name table bit 0);
     palettes 0..7, priorities 0, 1 and 3 seen (2 never: it stops), 8x8 and 16x16, any flip;
     1 and 3 in front of the picture's opaque pixels, 0 behind them (the zoom-in has them, as
     the title). At most 34 8-pixel columns of objects a line (draw_objects; the zoom-in's
     turning car goes past it); more than 32 objects on a line stops. Colour 0 (the backdrop)
     shows through the picture's see-through pixels and the objects'. */

#define TICKER_TOP_END_LINE 108
#define TICKER_BOT_START_LINE 117 /* measured: line 116 stays black here (the shop starts at 116) */
#define TICKER_HALF_COUNT 2

#define TICKER_M7_TILE_COUNT 101u
#define TICKER_M7_MAP_DIM 128u
#define TICKER_FONT_TILES 186u
#define TICKER_SPRITES 128

/* The top half's shadow block $019C..$01C1 (autopilot_60k.txt, every ticker frame). */
static const uint8_t k_top_block[0x26] = {
    0x00, 0x00, 0xFF, 0xFF, 0x00, 0x00, 0xFF, 0xFF, 0x00, 0x00, 0xFF, 0xFF, 0x07,
    0x00, 0x20, 0x40, 0x80, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x34, 0x30,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x11, 0x00, 0x00, 0x00, 0x00, 0x00,
};

/* The view block ($012E..$013D, 8 words): horizontal and vertical offset, then the matrix
   (A, B, C, D) and the centre (X, Y), whose measured values are fixed. */
#define TICKER_VIEW_ADDR 0x012Eu
#define TICKER_VIEW2_ADDR 0x022Eu
#define TICKER_VIEW_WORDS 8u
static const uint16_t k_view_fixed[6] = {0x0100u, 0x0000u, 0x0000u, 0x0100u, 0x0040u, 0x001Cu};
/* The bottom half's offsets ($022E, $0230), fixed through the one measured run (two_race.txt):
   when task 2 writes them against the line table's read at line 116 was never seen, so any
   other value stops. */
static const uint16_t k_view2_offsets[2] = {0xFF96u, 0xFF5Eu};

/* The view the picture shows: the block as it is when the NMI runs. Task 1 writes the next
   step's block after the NMI, while the picture is being drawn; the screen's line tables take
   the block at the picture's first line, before that write (measured: the bench's picture
   after the NMI of step N shows step N-1's block, with the sprite table that NMI sent). */
static uint16_t g_view[TICKER_HALF_COUNT][TICKER_VIEW_WORDS];
static bool g_has_view = false;

static bool g_built = false;
static uint32_t g_gens[3];
static uint8_t g_m7_tiles[TICKER_M7_TILE_COUNT * 64u];
static uint8_t g_m7_map[TICKER_M7_MAP_DIM * TICKER_M7_MAP_DIM];
static uint8_t g_font[TICKER_FONT_TILES * 64u];

/* The internal resolution (ticker_screen_draw_hd): each lit half's view, colours and brightness
   as the last picture took them, and per pixel the colour under the picture (the backdrop or a
   priority-0 object) and whether an object is in front of it. Kept beside the picture; the
   picture itself is drawn as before. */
typedef struct {
    bool lit;
    uint8_t b;
    int y0, y1;
    int ma, mb, mc, md, cx, cy, hx, vy;
    uint32_t rgb[256];
} ticker_hd_half;
static bool g_hd_ok;
static ticker_hd_half g_hd_half[TICKER_HALF_COUNT];
static uint8_t g_hd_under[SCREEN_HEIGHT * SCREEN_WIDTH];
static uint8_t g_hd_front[SCREEN_HEIGHT * SCREEN_WIDTH];

static void ticker_fatal(const char* what, unsigned v) {
    char msg[160];
    snprintf(msg, sizeof(msg), "ticker: %s (0x%X)", what, v);
    port_fatal(msg);
}

static void ticker_build(void) {
    static const int ids[3] = {ASSET_TICKER_M7_TILES, ASSET_TICKER_M7_MAP,
                               ASSET_PASSWORD_TEXT_DRAWINGS};
    bool same = g_built;
    for (int i = 0; i < 3; ++i) {
        if (asset_generation(ids[i]) != g_gens[i]) {
            same = false;
        }
    }
    if (same) {
        return;
    }
    size_t sz = 0;
    const uint8_t* t = asset_bytes(ASSET_TICKER_M7_TILES, &sz);
    if (t == NULL || sz != sizeof(g_m7_tiles)) {
        ticker_fatal("unexpected size of $88:8C7D", (unsigned)sz);
    }
    memcpy(g_m7_tiles, t, sizeof(g_m7_tiles)); /* 8bpp: one byte a pixel, 64 a tile */

    const uint8_t* m = asset_bytes(ASSET_TICKER_M7_MAP, &sz);
    if (m == NULL || sz < TICKER_MAP_ROWS * TICKER_MAP_COLS) {
        ticker_fatal("unexpected size of $95:8000", (unsigned)sz);
    }
    memset(g_m7_map, 0, sizeof(g_m7_map));
    for (unsigned r = 0; r < TICKER_MAP_ROWS; ++r) {
        for (unsigned c = 0; c < TICKER_MAP_COLS; ++c) {
            uint8_t tile = m[r * TICKER_MAP_COLS + c];
            if (tile >= TICKER_M7_TILE_COUNT) {
                ticker_fatal("Mode 7 map tile out of range", tile);
            }
            g_m7_map[r * TICKER_M7_MAP_DIM + c] = tile;
        }
    }

    const uint8_t* f = asset_bytes(ASSET_PASSWORD_TEXT_DRAWINGS, &sz);
    if (f == NULL || sz != TICKER_FONT_TILES * 32u) {
        ticker_fatal("unexpected size of $88:8601", (unsigned)sz);
    }
    convert_tiles_4bpp(f, TICKER_FONT_TILES, g_font);

    for (int i = 0; i < 3; ++i) {
        g_gens[i] = asset_generation(ids[i]);
    }
    g_built = true;
}

static void validate_registers(int half) {
    uint16_t base = (half == 0) ? 0x019Cu : 0x029Cu;
    for (unsigned i = 0; i < sizeof(k_top_block); ++i) {
        if (rd8((uint16_t)(base + i)) != k_top_block[i]) {
            ticker_fatal(half == 0 ? "unexpected top shadow block byte at $019C +"
                                   : "unexpected bottom shadow block byte at $029C +", i);
        }
    }
    if (rd8((uint16_t)(base + 0x26u)) != 0u || rd8((uint16_t)(base + 0x28u)) != 0u) {
        ticker_fatal("unexpected $01C2/$01C4 (or $02C2/$02C4)", rd16((uint16_t)(base + 0x26u)));
    }
    if (half == 1 && (g_view[1][0] != k_view2_offsets[0] || g_view[1][1] != k_view2_offsets[1])) {
        ticker_fatal("the bottom half's Mode 7 offsets moved: not measured", g_view[1][0]);
    }
    /* The 1st place's zoom-in (race_win.txt, bench steps 12109-12146 and after): the top
       half's matrix turns the picture without scaling it (A = D, B = -C, A^2 + B^2 within 1/64
       of 1.0) while the centre's X walks from $40 to $66, its Y $1C. Only that shape passes. */
    if (half == 0) {
        const int a = (int16_t)g_view[0][2], b = (int16_t)g_view[0][3];
        const int c = (int16_t)g_view[0][4], d = (int16_t)g_view[0][5];
        const int len2 = a * a + b * b;
        if (a == d && b == -c && len2 >= 0x10000 - 0x400 && len2 <= 0x10000 + 0x400
            && g_view[0][6] >= 0x0040u && g_view[0][6] <= 0x0066u && g_view[0][7] == 0x001Cu) {
            return;
        }
    }
    for (unsigned i = 0; i < 6u; ++i) {
        if (g_view[half][2u + i] != k_view_fixed[i]) {
            ticker_fatal(half == 0
                             ? "a turned or moved Mode 7 view (the zoom-in?) not measured: $0132 +"
                             : "a turned or moved bottom Mode 7 view not measured: $0232 +",
                         2u * i);
        }
    }
}

/* A Mode 7 offset: 13 bits, signed. */
static int offset_13(uint16_t v) {
    uint16_t m = v & 0x1FFFu;
    return (m & 0x1000u) ? (int)m - 0x2000 : (int)m;
}

/* An offset less the centre as the picture's arithmetic takes it: 10 bits, or negative when
   bit 13 is set. */
static int m7_clip(int n) {
    return (n & 0x2000) ? (n | ~1023) : (n & 1023);
}

/* Whole pixels of a 1/256-pixel position, rounding down (also below 0). */
static int asr8(int v) {
    return (v >= 0) ? (v >> 8) : -((-v + 255) >> 8);
}

typedef struct {
    uint8_t colour;
    int8_t prio; /* -1: none */
} obj_px;

/* The objects (the sprite table as sent, 8x8 and 16x16): the front object pixel of each point
   (the lowest number wins), with its priority. */
static void draw_objects(const uint8_t* oam, int y0, int y1,
                         obj_px L[SCREEN_HEIGHT][SCREEN_WIDTH]) {
    for (int y = y0; y < y1; ++y) {
        for (int x = 0; x < SCREEN_WIDTH; ++x) {
            L[y][x].prio = -1;
        }
    }
    /* Each line shows at most 34 slivers (8-pixel columns of objects): the line's objects are
       taken from the highest number down, each one's columns left to right, and what comes
       after the 34th is not shown (the zoom-in's turning car: race_win.txt, bench steps
       12133-12160, 0 px with this rule). More than 32 objects on a line was never seen: it
       stops. Columns wholly off the screen are not counted. */
    static int16_t allowed[SCREEN_HEIGHT][TICKER_SPRITES];  /* columns shown, -1: none */
    for (int y = y0; y < y1; ++y) {
        int in_range = 0;
        int taken = 0;
        for (int i = TICKER_SPRITES - 1; i >= 0; --i) {
            allowed[y][i] = 0;
        }
        for (int i = 0; i < TICKER_SPRITES; ++i) {
            const uint8_t* lo = &oam[(size_t)i * 4u];
            uint8_t hi = (uint8_t)((oam[0x200u + ((unsigned)i >> 2)] >> (((unsigned)i & 3u) * 2u)) & 3u);
            int dim = (hi & 2u) ? 16 : 8;
            int x9 = (int)(lo[0] | ((unsigned)(hi & 1u) << 8));
            if (((y - lo[1]) & 255) >= dim || (x9 > 256 && x9 + dim - 1 < 512)) {
                continue;
            }
            if (++in_range > 32) {
                ticker_fatal("more than 32 objects on a line: not measured", (unsigned)y);
            }
            allowed[y][i] = -1;  /* in range: its columns decided below */
        }
        for (int i = TICKER_SPRITES - 1; i >= 0; --i) {
            if (allowed[y][i] != -1) {
                continue;
            }
            const uint8_t* lo = &oam[(size_t)i * 4u];
            uint8_t hi = (uint8_t)((oam[0x200u + ((unsigned)i >> 2)] >> (((unsigned)i & 3u) * 2u)) & 3u);
            int dim = (hi & 2u) ? 16 : 8;
            int x9 = (int)(lo[0] | ((unsigned)(hi & 1u) << 8));
            int16_t cols = 0;  /* bit t: column t shown */
            for (int t = 0; t < dim / 8; ++t) {
                int tx = (x9 + 8 * t) & 511;
                if (tx >= 256 && tx + 7 < 512) {
                    continue;
                }
                if (taken < 34) {
                    cols = (int16_t)(cols | (1 << t));
                }
                ++taken;
            }
            allowed[y][i] = cols;
        }
    }
    for (int i = TICKER_SPRITES - 1; i >= 0; --i) {
        const uint8_t* lo = &oam[(size_t)i * 4u];
        uint8_t hi = (uint8_t)((oam[0x200u + ((unsigned)i >> 2)] >> (((unsigned)i & 3u) * 2u)) & 3u);
        uint8_t attr = lo[3];
        uint16_t tile = (uint16_t)(lo[2] | ((uint16_t)(attr & 1u) << 8));
        uint8_t pal = (uint8_t)((attr >> 1) & 7u);
        uint8_t prio = (uint8_t)((attr >> 4) & 3u);
        bool hf = (attr & 0x40u) != 0u;
        bool vf = (attr & 0x80u) != 0u;
        int dim = (hi & 2u) ? 16 : 8;
        int x9 = (int)(lo[0] | ((unsigned)(hi & 1u) << 8));
        int ox = (x9 >= 256) ? x9 - 512 : x9;
        int oy = lo[1];
        bool on_screen = false;
        for (int py = 0; py < dim; ++py) {
            int ly = (oy + py) & 255;
            if (ly >= y0 && ly < y1 && ox > -dim && ox < SCREEN_WIDTH) {
                on_screen = true;
            }
        }
        if (!on_screen) {
            continue;
        }
        bool ok = tile < TICKER_FONT_TILES && prio != 2u;
        if (dim == 16) {
            ok = ok && (tile & 0x0Fu) != 0x0Fu && tile + 17u < TICKER_FONT_TILES;
        }
        if (!ok) {
            char msg[128];
            snprintf(msg, sizeof(msg),
                     "ticker: unexpected object %d (tile %u, palette %u, priority %u, size %d)", i,
                     (unsigned)tile, (unsigned)pal, (unsigned)prio, dim);
            port_fatal(msg);
        }
        for (int py = 0; py < dim; ++py) {
            int sy = (oy + py) & 255;
            if (sy < y0 || sy >= y1) {
                continue;
            }
            int fy = vf ? dim - 1 - py : py;
            for (int px = 0; px < dim; ++px) {
                int sx = ox + px;
                if (sx < 0 || sx >= SCREEN_WIDTH || allowed[sy][i] <= 0
                    || (allowed[sy][i] & (1 << (px >> 3))) == 0) {
                    continue;
                }
                int fx = hf ? dim - 1 - px : px;
                const uint8_t* t = &g_font[(size_t)(tile + (fy >> 3) * 16 + (fx >> 3)) * 64u];
                uint8_t p = t[(fy & 7) * 8 + (fx & 7)];
                if (p != 0u) {
                    L[sy][sx].colour = (uint8_t)(128u + pal * 16u + p);
                    L[sy][sx].prio = (int8_t)prio;
                }
            }
        }
    }
}

bool ticker_screen_active(void) {
    return port_nmi_hook() == 0xB97Bu && port_split_active() && assets_ticker_loaded()
        && g_has_view;
}

void ticker_screen_note_nmi(void) {
    if (port_nmi_hook() != 0xB97Bu || !assets_ticker_loaded()) {
        g_has_view = false;
        return;
    }
    for (unsigned i = 0; i < TICKER_VIEW_WORDS; ++i) {
        g_view[0][i] = rd16(TICKER_VIEW_ADDR + 2u * i);
        g_view[1][i] = rd16(TICKER_VIEW2_ADDR + 2u * i);
    }
    g_has_view = true;
}

/* One half: lines y0..y1-1 of the picture with that half's view, sprite table and colours.
   The picture's line is the screen's own (Mode 7 counts the screen's lines; the bottom's
   offsets carry the 116 lines). */
static void draw_half(uint32_t* fb, int half, int y0, int y1) {
    const ticker_pieces* tp = assets_ticker();
    if (half == 1 && (!tp->has_oam2 || !tp->has_colours2)) {
        ticker_fatal("a lit bottom half whose sprite table or colours were not sent", 0u);
    }
    validate_registers(half);
    const uint8_t* cols = (half == 0) ? tp->colours : tp->colours2;
    uint32_t rgb[256];
    for (unsigned i = 0; i < 256u; ++i) {
        rgb[i] = convert_color((uint16_t)(cols[i * 2u] | (cols[i * 2u + 1u] << 8)));
    }

    static obj_px objs[SCREEN_HEIGHT][SCREEN_WIDTH];
    draw_objects((half == 0) ? tp->oam : tp->oam2, y0, y1, objs);

    /* The picture: the map through the half's view (screen line y is the picture's line
       y + 1). The view is the identity, or the zoom-in's turn (validate_registers): a point of
       the screen goes to the map as the console's arithmetic takes it, in 1/256 pixels, each
       line's start rounded down to 1/4 pixel per product, then A and C added per column. */
    const int hofs = offset_13(g_view[half][0]);
    const int vofs = offset_13(g_view[half][1]);
    const int ma = (int16_t)g_view[half][2], mb = (int16_t)g_view[half][3];
    const int mc = (int16_t)g_view[half][4], md = (int16_t)g_view[half][5];
    const int cx = offset_13(g_view[half][6]), cy = offset_13(g_view[half][7]);
    const int hx = m7_clip(hofs - cx), vy = m7_clip(vofs - cy);
    for (int y = y0; y < y1; ++y) {
        const int line = y + 1;
        int px = ((ma * hx) & ~63) + ((mb * vy) & ~63) + ((mb * line) & ~63) + (cx * 256);
        int py = ((mc * hx) & ~63) + ((md * vy) & ~63) + ((md * line) & ~63) + (cy * 256);
        for (int x = 0; x < SCREEN_WIDTH; ++x, px += ma, py += mc) {
            const int mx = asr8(px) & 1023, my = asr8(py) & 1023;
            uint8_t tile = g_m7_map[(size_t)(my >> 3) * TICKER_M7_MAP_DIM + (size_t)(mx >> 3)];
            uint8_t c = g_m7_tiles[(size_t)tile * 64u + (size_t)(my & 7) * 8u + (size_t)(mx & 7)];
            /* back to front: backdrop (colour 0), objects 0, the picture, objects 1 and 3. A
               priority-0 object is behind the picture's opaque pixels (as on the title; the
               zoom-in's ticker has them: race_win.txt, checked against the bench). */
            uint8_t colour = 0u;
            const obj_px* o = &objs[y][x];
            if (o->prio == 0) {
                colour = o->colour;
            }
            g_hd_under[y * SCREEN_WIDTH + x] = colour;
            g_hd_front[y * SCREEN_WIDTH + x] = (uint8_t)(o->prio > 0);
            if (c != 0u) {
                colour = c;
            }
            if (o->prio > 0) {
                colour = o->colour;
            }
            fb[y * SCREEN_WIDTH + x] = rgb[colour];
        }
    }
    ticker_hd_half* h = &g_hd_half[half];
    h->lit = true;
    h->y0 = y0;
    h->y1 = y1;
    h->ma = ma;
    h->mb = mb;
    h->mc = mc;
    h->md = md;
    h->cx = cx;
    h->cy = cy;
    h->hx = hx;
    h->vy = vy;
    memcpy(h->rgb, rgb, sizeof(h->rgb));
}

void ticker_screen_draw(uint32_t* fb) {
    g_hd_ok = false;
    g_hd_half[0].lit = false;
    g_hd_half[1].lit = false;
    for (int i = 0; i < SCREEN_WIDTH * SCREEN_HEIGHT; ++i) {
        fb[i] = 0xFF000000u;
    }
    uint8_t bt = screen_decode_brightness("ticker", rd8(0x019Bu));
    uint8_t bb = screen_decode_brightness("ticker", rd8(0x029Bu));
    if (bt == 0u && bb == 0u) {
        return;
    }
    ticker_build();
    if (bt != 0u) {
        draw_half(fb, 0, 0, TICKER_TOP_END_LINE);
        screen_apply_brightness_lines(fb, 0, TICKER_TOP_END_LINE, bt);
        g_hd_half[0].b = bt;
    }
    if (bb != 0u) {
        draw_half(fb, 1, TICKER_BOT_START_LINE, SCREEN_HEIGHT);
        screen_apply_brightness_lines(fb, TICKER_BOT_START_LINE, SCREEN_HEIGHT, bb);
        g_hd_half[1].b = bb;
    }
    g_hd_ok = true;
}

/* A half's line start as the picture takes it (draw_half): in 1/256 pixels, the products
   rounded down to 1/4 pixel. */
static int64_t ticker_hd_start(const ticker_hd_half* h, int which, int line) {
    const int a = which == 0 ? h->ma : h->mc;
    const int b = which == 0 ? h->mb : h->md;
    const int c = which == 0 ? h->cx : h->cy;
    return (int64_t)(((a * h->hx) & ~63) + ((b * h->vy) & ~63) + ((b * line) & ~63) + (c * 256));
}

/* The ticker at k (QoL, docs/DECISIONS.md, "Internal resolution"): each lit half's Mode 7
   picture at screen position (X / k, Y / k), its line's start taken between lines y and y + 1
   (one view per half and picture: the pass's identity, the zoom-in's turn), in 1/(256 k)
   pixels; where it is see-through, what is under it on that pixel (the backdrop or a
   priority-0 object). The objects in front, the black lines between the halves and an unlit
   half are the picture's, repeated. */
bool ticker_screen_draw_hd(const uint32_t* fb, uint32_t* hd, int k) {
    if (!g_hd_ok || k < 2) {
        return false;
    }
    const int W = SCREEN_WIDTH * k;
    const int64_t D = 256 * (int64_t)k;
    static uint32_t rgb[TICKER_HALF_COUNT][256];  /* each half's colours at its brightness */
    for (int i = 0; i < TICKER_HALF_COUNT; ++i) {
        for (int c = 0; c < 256 && g_hd_half[i].lit; ++c) {
            rgb[i][c] = screen_brightness_px(g_hd_half[i].rgb[c], g_hd_half[i].b);
        }
    }
    for (int Y = 0; Y < SCREEN_HEIGHT * k; ++Y) {
        const int y = Y / k;
        const int s = Y % k;
        uint32_t* out = &hd[(size_t)Y * (size_t)W];
        const uint32_t* src = &fb[y * SCREEN_WIDTH];
        const ticker_hd_half* h = NULL;
        for (int i = 0; i < TICKER_HALF_COUNT; ++i) {
            if (g_hd_half[i].lit && y >= g_hd_half[i].y0 && y < g_hd_half[i].y1) {
                h = &g_hd_half[i];
            }
        }
        if (h == NULL) {
            for (int X = 0; X < W; ++X) {
                out[X] = src[X / k];
            }
            continue;
        }
        const int line = y + 1;
        screen_hd_step px, py;
        screen_hd_step_init(&px, ticker_hd_start(h, 0, line) * (k - s) + ticker_hd_start(h, 0, line + 1) * s, h->ma, D);
        screen_hd_step_init(&py, ticker_hd_start(h, 1, line) * (k - s) + ticker_hd_start(h, 1, line + 1) * s, h->mc, D);
        const uint8_t* front = &g_hd_front[y * SCREEN_WIDTH];
        const uint8_t* under = &g_hd_under[y * SCREEN_WIDTH];
        const uint32_t* hrgb = rgb[h - g_hd_half];
        for (int x = 0; x < SCREEN_WIDTH; ++x) {
            if (front[x]) {
                for (int j = 0; j < k; ++j) {
                    *out++ = src[x];
                    screen_hd_step_next(&px);
                    screen_hd_step_next(&py);
                }
                continue;
            }
            for (int j = 0; j < k; ++j) {
                const int mx = (int)(px.q & 1023), my = (int)(py.q & 1023);
                const uint8_t tile = g_m7_map[(size_t)(my >> 3) * TICKER_M7_MAP_DIM + (size_t)(mx >> 3)];
                const uint8_t c = g_m7_tiles[(size_t)tile * 64u + (size_t)(my & 7) * 8u + (size_t)(mx & 7)];
                *out++ = hrgb[c != 0u ? c : under[x]];
                screen_hd_step_next(&px);
                screen_hd_step_next(&py);
            }
        }
    }
    return true;
}
