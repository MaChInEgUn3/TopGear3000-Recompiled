// SPDX-License-Identifier: GPL-3.0-or-later

#include "screens.h"

#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assets.h"
#include "convert.h"
#include "palette.h"
#include "port.h"
#include "race_info.h"
#include "race_tap.h"
#include "savestate.h"
#include "tg3000.h"

/* The one-player race: the sky, the horizon and the HUD (first slice), and the road (second
   slice) (notes/probe/RACE.md §12-24; docs/DECISIONS.md, "The race's sky and HUD drawn" and
   "The race's road drawn") and the objects (third slice: the cars, the roadside objects, the
   minimap dots; DECISIONS "The race's objects drawn"). Pixels this function cannot know (BG3
   cells never sent) are left black and marked not drawn (race_screen_drawn_mask), so a test
   compares only what it draws. Measured facts:
   - Active while the race NMI is the vector ($85:8377) and the race's pieces are in (assets.c).
     Drawn after the NMI. A lit picture needs the frame taken at least once in this race (the
     scroll tables are named by the taking NMI) and the full NMI ($83CE) last run; both stop.
     The pause ($0026 bit 4, race_pause) draws as any race picture: its "PAUSE" line is the
     HUD's text line, and the quit's fade (L and R held) is $014B; measured on race_quit.txt
     (bench steps 8310, 8340, 8370 paused, 8402 and 8410 fading): render_check.py 0 pixels off.
   - Brightness: $014B as nmi_race_tail sends it (0 or bit 7: forced blank).
   - Static for the race (the load's screen image, ROM $83:96DD): mode 1 with BG3 in front, BG1
     and BG2 tiles at BG tile 0 = $3000 (the road's from $080, the track's from $2FE), maps
     64x32; BG3 tiles $5000, map 32x32, scroll (0, -1): screen cell = map cell; objects
     8x8/16x16; windows on BG1, BG2 and objects; colour maths (subtract) on BG1 and the backdrop,
     prevented inside the colour window. Per NMI from WRAM: $01B0 (W12SEL) $C2, $01B1 (WOBJSEL)
     $B0, $01B2 (CGADSUB) $A1, checked.
   - Rows 0-3 and 220-223: the HUD's opaque frame (BG3) covers them (checked: every pixel).
   - BG1, rows 4-219: the game's scroll table for HDMA 5 at $83:(1E46), in the layout
     scroll_tables_build writes, only the entries the measured frames showed, in their order: 4
     rows (the pointer's high byte left over: unchecked, under the frame), the sky (repeat, ROM
     $83:A5DC, past 127 rows continued from $83:A7D8: every row shows BG pixel line 192), the
     horizon if any (one entry from WRAM $1536 or $153A: H, V), rows from ROM $83:A968.. if any
     (repeat: H $FFF0, one fixed line of the road's map rows), the road (repeat, rows the
     body wrote in low WRAM), the end; 216 rows after the first 4. Any other layout stops. BG2's table
     ($1E48) must give the same sky and horizon rows ($1556/$155A) and BG2 the same map rows:
     then BG2 is a copy behind BG1 where BG1 can be see-through (mode $09, 8x8 tiles: request M;
     guard below). Everywhere else BG1 is opaque (the road's tiles use colours 1-4 only).
   - The band list ($0486 + $00BE, masks $0596 + $00BE; bands_merge's layout): from a band's
     line on (the line it starts on is the first screen row it applies to) the band interrupt
     sends 4 colours to $21-$24 (8 bytes a band from $7E:(00C8), mask bit 1) and 4 to $31-$34
     (from $7E:(00CC), bits 2-3: BG2's, the second road), the first band also the BG mode byte
     ($7E:047E or $0480 by $00B4, bit 7): $39, BG1 and BG2 16x16 from the first band down. Masks
     seen: $8E for the first band, $0E for the rest; any other stops. Above the first band BG1
     has 8x8 tiles (both $09 and $29: request M only touches BG2), colour $21 is $003A (set by
     the NMI) and $22-$24 still hold the last picture's last band: a pixel needing them stops.
   - BG1's map: rows 0-23 the road's (track_backdrop_load's two slices of $98:9FEB, palette 2,
     tiles from $080), rows 24-31 the horizon's (the track's tile set's slices, palette 7, tiles
     from $2FE, colours $71-$7F from $7E:6A35 each NMI). Measured per row kind: above the first
     band, the sky and horizon rows show map rows 24-31 (8x8), the $A968 rows map rows 0-23
     (8x8); from the first band (16x16), the road entry's rows show map rows 0-23. Any other
     row, line, tile or palette stops.
   - Windows: HDMA 4's table at $7E:4CCC (04 $7E:8AB7, 108 rows twice from $7E:(1E4E)). Above the
     first band window 1 must be empty (it masks BG1). From the first band on, a row's window 1
     may cover a span, always with window 2 the same span (seen over a whole race on the bench):
     BG1 is masked there and BG2 shows (BG2 is masked outside window 2), the second road ($07):
     BG2's own scroll table row ($1E48, the same layout), its map rows 0-23 as sent (BG1's words,
     priority 0, palette 3), colours $31-$34 from the bands. The colour window ((not W1) or W2)
     is then the whole line: no colour maths. Any other window stops.
   - M guard: the band list's first line ($0486 + $00BE) within 1..219, where the rows above
     it take BG mode $09 (the race NMI's raster test: the band IRQ and mode $09 while its top,
     the first line - 4, is above $D8, else mode $29 and no IRQ; decomp src/race_frame.c); the twelve star-name tracks' races showed 105..191
     lit, both ends redrawn by render_check.py at 0 pixels (DECISIONS "The star-name track
     census"); outside it the BG mode above the first band was
     never seen lit (the register-only $29 would give BG2 16x16 tiles).
   - BG3 (the HUD): the load's map as sent, then the markers' words (a clear marker $0157, a set
     one the load's word; the badge's 4 at $7F45 when set: read at hud_markers_put's note), the 52 words of the last
     HUD draw (race_hud_draw's fixed order, request T) and its two strips (rows 15-16, columns
     9-21). Tiles: the font $8F:85F5 ($158..$1EF; $15C is the 8 words each HUD draw sends), the
     minimap as the taking NMI sent it ($7E:230C, $0F4..$10C). Tile $157 was never sent in the
     race (left-over video memory): its cells are not drawn. Priority 1 everywhere (checked): in front of every other layer, colour
     maths never on it. Colours 0-31: the cartridge's race colours, colour 7 from $00A0.
   - Objects: the sprite table as the NMI last sent it ($81:1576 or $1796), 8x8 and 16x16
     (OBSEL $00, a constant in the race NMIs: tiles from video word $0000, the second table at
     $1000), their drawings as recognised uploads filled them (assets.c, assets_note_upload_at;
     a drawing never sent stops). Per line, the first 32 sprites in table order show (more is
     common in the race; the rest do not: measured), and the lowest-numbered one's opaque pixel
     wins; more than 34 eight-pixel slivers among them was never seen and stops. Order,
     front to back: BG3 (priority 1), objects of priority 3, BG1/BG2 of priority 1, objects of
     priority 2, BG1/BG2 of priority 0, objects of priority 1 and 0, the backdrop. No window
     masks them (WOBJSEL $B0 enables none) and no colour maths touches them (CGADSUB $A1).
     Colours $80-$EF from $7E:6A35 as sent, $F1-$FF (the player's car) from $7E:($024A).
     Measured: render_check.py redrew 6 busy bench pictures (124 of 126 sprites on screen) with
     these rules, 0 pixels off (notes/race/OBJECTS.md). */

#define RACE_BG1_FIRST_TILE 0x2FEu
#define RACE_FONT_FIRST_TILE 0x158u
/* The race HUD font $8F:85F5 as its stream unpacks it, per release (measured, DECISIONS "The
   Japanese race drawn"): 152 2bpp tiles ($158..$1EF) on the USA and European cartridges, 156
   ($158..$1F3, $9C0 bytes) on the Japanese one; race_load / mode1_load send it whole. */
#define RACE_FONT_TILES_US 152u
#define RACE_FONT_TILES_JP 156u
#define RACE_FONT_TILES RACE_FONT_TILES_JP /* the buffer: the largest */
#define RACE_MINIMAP_FIRST_TILE 0x0F4u
#define RACE_MINIMAP_TILES 25u
#define RACE_TILE_15C 0x15Cu
#define RACE_TILE_LEFT_OVER 0x157u
#define RACE_TABLE_ROWS_END 220
#define RACE_MAX_BG1_TILES 256u
#define RACE_MAX_ROAD_TILES 0x200u
#define RACE_MAX_BANDS 64
#define RACE_BAND_MODE 0x39u

/* race_hud_draw's 52 words in its order (decomp race_frame.c, race_hud_draw): the BG3 map cell
   (row * 32 + column) each goes to; -1: the 8 words to BG3 tile $15C. */
static const int16_t k_hud_cells[RACE_HUD_WORDS] = {
    527,                                  /* $7E0F: $1E94 */
    98, 99, 100, 101, 102, 103, 104,      /* $7C62..: the bar */
    801, 802, 803, 804, 833, 834, 835, 836, /* $7F21.., $7F41..: the speed */
    77, 79, 80, 82, 83,                   /* $7C4D, $7C4F-50, $7C52-53: the clock */
    34, 35,                               /* $7C22-23: the position */
    58,                                   /* $7C3A: the lap */
    734, 766, 798, 830, 862,              /* $7EDE + 32k: a column */
    -1, -1, -1, -1, -1, -1, -1, -1,       /* BG3 tile $15C ($5AE0) */
    828, 829, 860, 861,                   /* $7F3C-3D, $7F5C-5D */
    827, 855, 856, 857, 858, 859,         /* $7F3B, $7F57-5B: the gauge */
    118, 119, 120, 121, 122,              /* $7C76-7A: the five lights */
};
static const int k_badge_cell = 0x345;   /* $7F45..$7F48: the badge's 4 words (hud_markers_at) */
static const int k_marker_cell = 87;      /* $7C57..$7C5A: hud_markers_put's 4 words */
static const int k_strip_cell[2] = {489, 521}; /* $7DE9, $7E09: 13 words each */

static uint8_t g_drawn[SCREEN_HEIGHT * SCREEN_WIDTH];
static uint32_t g_gen;          /* the race load the notes below belong to */
static bool g_taken;            /* a frame taken by the NMI in this race */
static uint16_t g_last_target;  /* the race NMI's last target */

static uint32_t g_built_gen;
static uint8_t g_bg1_tiles[RACE_MAX_BG1_TILES * 64u];
static uint8_t g_road_tiles[RACE_MAX_ROAD_TILES * 64u];
static uint8_t g_font[RACE_FONT_TILES * 64u];
static unsigned g_font_tiles = 0u; /* the loaded release's font tiles (race_build) */

static void race_stop(const char* what, unsigned v) {
    char msg[192];
    snprintf(msg, sizeof(msg), "race: %s (0x%X)", what, v);
    port_fatal(msg);
}

bool race_screen_active(void) {
    return (assets_race_vector() || assets_race_two_view() || assets_race_vs())
        && assets_race_loaded();
}

/* The VS race: BG1's and BG2's scroll tables as the taking NMI loads them ($00D0, $00D2 at its
   entry; the game builds the next frame's in the other buffer meanwhile: measured, bench step
   19651's $00D2 table half built). 0: none yet in this race. */
static uint16_t g_vs_t1, g_vs_t2;

/* Mode 1: each view's scroll-table pair (1: the top's $1E46/$1E48, 2: the bottom's $1E4A/$1E4C),
   from the game's request word $00B8 at nmi_mode1_full's entry (not from any register). One view
   requested: both views use its pair (the console's case, measured: render_mode1.py, 7 states).
   Both requested: each view its own. On the console the later (the bottom's) would serve the
   whole picture, the top's part of it one step old; but both requested at once is the port's
   pacing (its loop reaches the wait with both views pending: "Race pacing"), not the console's
   steady state, so each view is drawn from the tables of the step it shows (listed for veto).
   Neither requested: the last. 0: none yet in this race. */
static int g_m1_pair_top, g_m1_pair_bottom;

static void race_3d_snap(int view);         /* 3D mode, phase 3: the split views' memory copies */
static void race_3d_snap_drop(int view);
static void race_3d_snap_forget(void);

void race_screen_note_nmi(uint16_t target) {
    const race_pieces* rp = assets_race();
    if (rp->generation != g_gen) {
        g_gen = rp->generation;
        g_taken = false;
        g_m1_pair_top = g_m1_pair_bottom = 0;
        g_vs_t1 = g_vs_t2 = 0;
        race_3d_snap_forget();
    }
    if (target == 0x9777u) {
        /* nmi_vs_full takes the frame for all four views when requested ($00B8 bit 0) */
        g_last_target = target;
        if ((rd16(0x00B8u) & 0x0001u) != 0u) {
            g_taken = true;
            g_vs_t1 = rd16(0x00D0u);
            g_vs_t2 = rd16(0x00D2u);
            /* 3D mode, phase 4: the memory as the game left it for the four views this NMI takes
               (vs_race_frame_body built, projected and streamed all four, then flagged; presentation
               only: a copy, nothing written) */
            race_3d_snap(0);
        }
        return;
    }
    g_last_target = target;
    const uint16_t req = rd16(0x00B8u);
    /* nmi_race_full (and nmi_mode1_full, the top view) takes the frame when it is requested
       ($00B8 bit 0 at its entry). */
    if ((target == 0x83CEu || target == 0x8B49u) && (req & 0x0001u) != 0u) {
        g_taken = true;
    }
    if (target == 0x8B49u) {
        /* 3D mode: the memory as the game left it for the view(s) this NMI takes (presentation
           only: a copy, nothing written) */
        if ((req & 0x0003u) == 0x0003u) {
            /* both views at once (never met: the port takes a refresh after each view is flagged):
               the bottom was drawn after the loop's head, but the top may have been drawn before it
               (its NMI still pending at the first wait), so this memory may not be the top's; the
               top waits for its own NMI (shown in 2D meanwhile) */
            race_3d_snap(1);
            race_3d_snap_drop(0);
        } else if ((req & 0x0003u) != 0u) {
            race_3d_snap((req & 0x0001u) != 0u ? 0 : 1);
        }
        const uint16_t both = req & 0x0003u;
        if (both == 0x0003u) {
            g_m1_pair_top = 1;
            g_m1_pair_bottom = 2;
        } else if (both != 0u) {
            g_m1_pair_top = g_m1_pair_bottom = both == 0x0001u ? 1 : 2;
        }
    }
}

const uint8_t* race_screen_drawn_mask(void) {
    return g_drawn;
}

static void race_build(const race_pieces* rp) {
    if (g_built_gen == rp->generation) {
        return;
    }
    size_t sz = 0;
    const uint8_t* set = asset_bytes(rp->tile_set, &sz);
    if (set == NULL || rp->tile_count > RACE_MAX_BG1_TILES
        || (size_t)rp->tile_offset + (size_t)rp->tile_count * 32u > sz) {
        race_stop("the track's tiles lie outside its set", rp->tile_offset);
    }
    convert_tiles_4bpp_packed(&set[rp->tile_offset], rp->tile_count, g_bg1_tiles);
    const uint8_t* road = asset_bytes(ASSET_RACE_BACKDROP, &sz);
    if (road == NULL || rp->road_tile_count > RACE_MAX_ROAD_TILES
        || RACE_ROAD_FIRST_TILE + rp->road_tile_count > RACE_BG1_FIRST_TILE
        || (size_t)rp->road_tile_offset + (size_t)rp->road_tile_count * 32u > sz) {
        race_stop("the road's tiles lie outside $98:9FEB or reach the track's", rp->road_tile_offset);
    }
    convert_tiles_4bpp(&road[rp->road_tile_offset], rp->road_tile_count, g_road_tiles);
    const uint8_t* font = asset_bytes(ASSET_RACE_HUD_FONT, &sz);
    const unsigned font_tiles = g_release == TG3000_JAPAN ? RACE_FONT_TILES_JP : RACE_FONT_TILES_US;
    if (font == NULL || sz != font_tiles * 16u) {
        race_stop("unexpected size of $8F:85F5", (unsigned)sz);
    }
    convert_tiles_2bpp(font, font_tiles, g_font);
    g_font_tiles = font_tiles;
    g_built_gen = rp->generation;
}

/* The scroll table's entries, read in the layout scroll_tables_build writes (see the header):
   only the entries the measured frames showed, in their order. Rows from 4 on. */
typedef enum { ROWS_SKY, ROWS_HORIZON, ROWS_A968, ROWS_ROAD } race_row_kind;
typedef struct {
    race_row_kind kind;
    int first;           /* the first screen row */
    int count;
    uint16_t at;         /* bank $83: the data of the first row (one entry: of every row) */
    bool repeat;         /* a data entry per row */
} race_entry;
typedef struct {
    race_entry e[6];
    int n;
    int sky;             /* sky rows */
    int horizon;         /* horizon rows (0: none) */
    uint16_t horizon_at; /* its data (H, then V) */
    bool m1;             /* a mode 1 table (race_table_m1) */
} race_rows;

/* The tables' ROM rows in bank $83 (the sky $83:A5DC, its second part $83:A7D8, the rows from
   $83:A968), as scroll_tables_build names them: the loaded release's places (tg3000_rom16; the
   European ROM has them one byte on, the Japanese $11 back: the same bytes, decomp maps). */
#define SKY_AT tg3000_rom16(0x83A5DCu)
#define SKY2_AT tg3000_rom16(0x83A7D8u)
#define ROWS_AT tg3000_rom16(0x83A968u)

static void race_table_stop(const char* which, uint16_t at, const uint8_t* b, int n) {
    char msg[160];
    int len = snprintf(msg, sizeof(msg), "%s scroll table in a layout not measured:", which);
    for (int i = 0; i < n && len > 0 && len < (int)sizeof(msg) - 4; ++i) {
        len += snprintf(msg + len, sizeof(msg) - (size_t)len, " %02X", b[i]);
    }
    race_stop(msg, at);
}

static void race_rows_add(race_rows* r, race_row_kind kind, int count, uint16_t at, bool repeat) {
    int first = 4;
    if (r->n > 0) {
        first = r->e[r->n - 1].first + r->e[r->n - 1].count;
    }
    race_entry e = {kind, first, count, at, repeat};
    r->e[r->n++] = e;
}

static race_rows race_table(uint16_t at, uint16_t horizon_base, const char* which) {
    enum { MAX_BYTES = 22 };
    if (at > 0x2000u - MAX_BYTES) {
        race_stop("a scroll table outside low WRAM", at);
    }
    uint8_t b[MAX_BYTES];
    for (unsigned i = 0; i < (unsigned)MAX_BYTES; ++i) {
        b[i] = rd8((uint32_t)at + i);
    }
#define RACE_PTR(i) ((uint16_t)(b[(i) + 1] | (b[(i) + 2] << 8)))
    race_rows r;
    memset(&r, 0, sizeof(r));
    int i = 0;
    /* 4 rows (its pointer's high byte is left over in memory: not checked, under the frame) */
    if (b[0] != 0x04u || b[1] != 0x00u) {
        race_table_stop(which, at, b, 13);
    }
    i = 3;
    /* the sky: ROM $83:A5DC, repeat; at 127 rows the routine goes on from $83:A7D8 */
    if ((b[i] & 0x80u) == 0u || (b[i] & 0x7Fu) == 0u || RACE_PTR(i) != SKY_AT) {
        race_table_stop(which, at, b, 13);
    }
    r.sky = b[i] & 0x7F;
    i += 3;
    if (r.sky == 0x7F && (b[i] & 0x80u) != 0u && (b[i] & 0x7Fu) != 0u && RACE_PTR(i) == SKY2_AT) {
        r.sky += b[i] & 0x7F;
        i += 3;
    }
    race_rows_add(&r, ROWS_SKY, r.sky, SKY_AT, true);
    /* the horizon (may be absent): one entry from WRAM $1536/$153A (BG2: $1556/$155A) */
    if ((b[i] & 0x80u) == 0u && b[i] != 0u
        && (RACE_PTR(i) == horizon_base || RACE_PTR(i) == horizon_base + 4u)) {
        r.horizon = b[i];
        r.horizon_at = RACE_PTR(i);
        race_rows_add(&r, ROWS_HORIZON, r.horizon, r.horizon_at, false);
        i += 3;
    }
    /* rows from ROM $83:A968.. (may be absent) */
    int rest = 0;
    if ((b[i] & 0x80u) != 0u && RACE_PTR(i) >= ROWS_AT && RACE_PTR(i) < ROWS_AT + 4u * 0xD8u) {
        rest += b[i] & 0x7F;
        race_rows_add(&r, ROWS_A968, b[i] & 0x7F, RACE_PTR(i), true);
        i += 3;
    }
    /* the road: WRAM rows, repeat; then the end */
    if ((b[i] & 0x80u) == 0u || (b[i] & 0x7Fu) == 0u
        || RACE_PTR(i) + 4u * (unsigned)(b[i] & 0x7F) > 0x2000u || b[i + 3] != 0x00u) {
        race_table_stop(which, at, b, MAX_BYTES);
    }
    rest += b[i] & 0x7F;
    race_rows_add(&r, ROWS_ROAD, b[i] & 0x7F, RACE_PTR(i), true);
    if (r.sky + r.horizon + rest != RACE_TABLE_ROWS_END - 4) {
        race_table_stop(which, at, b, MAX_BYTES);
    }
#undef RACE_PTR
    return r;
}

/* Mode 1's scroll table (one table for both views, notes/race/MODE1.md, measured on two_race at
   the bench's step 12500): 4 rows; per view one plain entry from WRAM $1536-$157F (the sky and
   the horizon: H, V) and the road from the first band (repeat, low WRAM), 104 rows; 8 rows
   between the views (the divider, its pointer not checked); past row 220 (under the HUD's frame)
   not read. The rows of view `part` (0 the top, rows 4-107; 1 the bottom, rows 116-219). */
static race_rows race_table_split(uint16_t at, int part, const char* which, int bottom_rows);

static race_rows race_table_m1(uint16_t at, int part, const char* which) {
    return race_table_split(at, part, which, 104);
}

/* The VS race's two tables (BG1's at ($00D0), BG2's at ($00D2), the views' pairs: notes/race/
   VS.md) are in mode 1's layout, the bottom part 108 rows (116-223; measured on the bench, race1's
   VS demo: a plain entry from $1536-$157F, then the road). */
static race_rows race_table_vs(uint16_t at, int part, const char* which) {
    return race_table_split(at, part, which, 108);
}

static race_rows race_table_split(uint16_t at, int part, const char* which, int bottom_rows) {
    enum { MAX_BYTES = 30 };
    if (at > 0x2000u - MAX_BYTES) {
        race_stop("a scroll table outside low WRAM", at);
    }
    uint8_t b[MAX_BYTES];
    for (unsigned i = 0; i < (unsigned)MAX_BYTES; ++i) {
        b[i] = rd8((uint32_t)at + i);
    }
#define RACE_PTR(i) ((uint16_t)(b[(i) + 1] | (b[(i) + 2] << 8)))
    race_rows r;
    memset(&r, 0, sizeof(r));
    if (b[0] != 0x04u) {
        race_table_stop(which, at, b, MAX_BYTES);
    }
    int i = 3;
    for (int p = 0; p < 2; ++p) {
        /* the sky first when the view's camera is low (repeat, ROM $83:A5DC.., one player's
           table; it may start at a later row of it: each row is still checked to show the
           horizon's map lines, race_row_scroll) */
        int ns = 0;
        uint16_t ps = 0;
        if ((b[i] & 0x80u) != 0u && RACE_PTR(i) >= SKY_AT && RACE_PTR(i) < ROWS_AT
            && ((RACE_PTR(i) - SKY_AT) & 3u) == 0u) {
            ns = b[i] & 0x7F;
            ps = RACE_PTR(i);
            if (ns == 0 || i + 5 >= MAX_BYTES) {
                race_table_stop(which, at, b, MAX_BYTES);
            }
            i += 3;
        }
        /* the horizon (may be absent, as one player's): one plain entry from $1536-$157F */
        int na = 0;
        uint16_t pa = 0;
        if ((b[i] & 0x80u) == 0u) {
            na = b[i];
            pa = RACE_PTR(i);
            if (na == 0 || pa < 0x1536u || pa >= 0x1580u || ((pa - 0x1536u) & 3u) != 0u) {
                race_table_stop(which, at, b, MAX_BYTES);
            }
            i += 3;
        }
        /* rows from ROM $83:A968.. (may be absent, as one player's: repeat) */
        int nr = 0;
        uint16_t pr = 0;
        if (i + 2 < MAX_BYTES && (b[i] & 0x80u) != 0u && RACE_PTR(i) >= ROWS_AT
            && RACE_PTR(i) < ROWS_AT + 4u * 0xD8u) {
            nr = b[i] & 0x7F;
            pr = RACE_PTR(i);
            i += 3;
        }
        if (i + 2 >= MAX_BYTES) {
            race_table_stop(which, at, b, MAX_BYTES);
        }
        const int nb = b[i] & 0x7F;
        const uint16_t pb = RACE_PTR(i);
        if ((b[i] & 0x80u) == 0u || nb == 0 || pb + 4u * (unsigned)nb > 0x2000u
            || ns + na + nr + nb != (p == 0 ? 104 : bottom_rows)) {
            race_table_stop(which, at, b, MAX_BYTES);
        }
        if (p == part) {
            const int first = p == 0 ? 4 : 116;
            r.n = 0;
            if (ns > 0) {
                race_entry es = {ROWS_SKY, first, ns, ps, true};
                r.e[r.n++] = es;
                r.sky = ns;
            }
            if (na > 0) {
                race_entry e0 = {ROWS_HORIZON, first + ns, na, pa, false};
                r.e[r.n++] = e0;
            }
            if (nr > 0) {
                race_entry er = {ROWS_A968, first + ns + na, nr, pr, true};
                r.e[r.n++] = er;
            }
            race_entry e1 = {ROWS_ROAD, first + ns + na + nr, nb, pb, true};
            r.e[r.n++] = e1;
            r.horizon = na;
            r.horizon_at = pa;
            r.m1 = true;
        }
        i += 3;  /* past the road's entry */
        if (p == 0) {
            if (b[i] != 0x08u) {  /* the divider */
                race_table_stop(which, at, b, MAX_BYTES);
            }
            i += 3;
        }
    }
#undef RACE_PTR
    return r;
}

/* The decoded HUD map: the load's words, the markers', the last HUD draw's, its strips. */
static void race_hud_words(const race_pieces* rp, uint16_t map[32 * 28]) {
    for (unsigned i = 0; i < 32u * 28u; ++i) {
        map[i] = (uint16_t)(rp->hud_map[2u * i] | (rp->hud_map[2u * i + 1u] << 8));
    }
    for (unsigned k = 0; k < RACE_MARKER_WORDS; ++k) {
        if (rp->marker_set[k] == 0u) {
            map[k_marker_cell + (int)k] = 0x0157u;  /* a clear marker; a set one keeps the load's */
        }
    }
    if (rp->badge) {
        for (unsigned k = 0; k < 4u; ++k) {
            map[k_badge_cell + (int)k] = rp->badge_words[k];
        }
    }
    if (rp->has_hud) {
        for (unsigned k = 0; k < RACE_HUD_WORDS; ++k) {
            if (k_hud_cells[k] >= 0) {
                map[k_hud_cells[k]] = rp->hud[k];
            }
        }
    }
    if (rp->has_strips) {
        for (unsigned s = 0; s < 2u; ++s) {
            for (unsigned k = 0; k < RACE_STRIP_BYTES / 2u; ++k) {
                map[k_strip_cell[s] + (int)k] =
                    (uint16_t)(rp->strip[s][2u * k] | (rp->strip[s][2u * k + 1u] << 8));
            }
        }
    }
}

/* Mode 1's HUD (decomp race_frame.c, mode1_hud_draw and mode1_hud_player_draw; notes/race/
   MODE1.md): player 1's 52 words and player 2's 49 in their order, each the BG3 map cell it goes
   to (-1: the 8 words to tile $15C, player 2's to $15D). The lights come before the gauge here. */
static const int16_t k_m1_hud_cells1[RACE_HUD_WORDS] = {
    527,                                  /* $7E0F: $1E94 */
    98, 99, 100, 101, 102, 103, 104,      /* $7C62..: the bar */
    353, 354, 355, 356, 385, 386, 387, 388, /* $7D61.., $7D81..: the speed (a lead word each) */
    77, 79, 80, 82, 83,                   /* $7C4D, $7C4F-50, $7C52-53: the clock */
    34, 35,                               /* $7C22-23: the position */
    58,                                   /* $7C3A: the lap */
    286, 318, 350, 382, 414,              /* $7D1E + 32k: a column */
    -1, -1, -1, -1, -1, -1, -1, -1,       /* BG3 tile $15C ($5AE0) */
    380, 381, 412, 413,                   /* $7D7C-7D, $7D9C-9D */
    118, 119, 120, 121, 122,              /* $7C76-7A: the five lights */
    379, 407, 408, 409, 410, 411,         /* $7D7B, $7D97-9B: the gauge */
};
static const int16_t k_m1_hud_cells2[RACE_HUD2_WORDS] = {
    546, 547, 548, 549, 550, 551, 552,    /* $7E22..: the bar */
    802, 803, 804, 834, 835, 836,         /* $7F22.., $7F42..: the speed (no lead word) */
    525, 527, 528, 530, 531,              /* $7E0D, $7E0F-10, $7E12-13: the clock */
    482, 483,                             /* $7DE2-E3: the position */
    506,                                  /* $7DFA: the lap */
    734, 766, 798, 830, 862,              /* $7EDE + 32k: a column */
    -1, -1, -1, -1, -1, -1, -1, -1,       /* BG3 tile $15D ($5AE8) */
    828, 829, 860, 861,                   /* $7F3C-3D, $7F5C-5D */
    566, 567, 568, 569, 570,              /* $7E36-3A: the five lights */
    827, 855, 856, 857, 858, 859,         /* $7F3B, $7F57-5B: the gauge */
};
#define RACE_M1_LINE_WORD1 29u   /* player 1's 8 words to $15C start at word 29 of its run */
#define RACE_M1_LINE_WORD2 26u   /* player 2's to $15D at word 26 of its run */

static void race_hud_words_m1(const race_pieces* rp, uint16_t map[32 * 28]) {
    for (unsigned i = 0; i < 32u * 28u; ++i) {
        map[i] = (uint16_t)(rp->hud_map[2u * i] | (rp->hud_map[2u * i + 1u] << 8));
    }
    static const int marker_cell[2] = {87, 535};  /* $7C57, $7E17 */
    static const int badge_cell[2] = {389, 837};  /* $7D85, $7F45 */
    for (unsigned p = 0; p < 2u; ++p) {
        const uint8_t* set = p == 0u ? rp->marker_set : rp->marker_set2;
        for (unsigned k = 0; k < RACE_MARKER_WORDS; ++k) {
            if (set[k] == 0u) {
                map[marker_cell[p] + (int)k] = 0x0157u;
            }
        }
        if (p == 0u ? rp->badge : rp->badge2) {
            for (unsigned k = 0; k < 4u; ++k) {
                map[badge_cell[p] + (int)k] = rp->badge_words[k];
            }
        }
    }
    if (rp->has_hud) {
        for (unsigned k = 0; k < RACE_HUD_WORDS; ++k) {
            if (k_m1_hud_cells1[k] >= 0) {
                map[k_m1_hud_cells1[k]] = rp->hud[k];
            }
        }
    }
    if (rp->has_hud2) {  /* after player 1's: its clock writes $7E0F again */
        for (unsigned k = 0; k < RACE_HUD2_WORDS; ++k) {
            if (k_m1_hud_cells2[k] >= 0) {
                map[k_m1_hud_cells2[k]] = rp->hud2[k];
            }
        }
    }
    static const int strip_cell[2][2] = {{169, 201}, {617, 649}};  /* $7CA9/$7CC9, $7E69/$7E89 */
    for (unsigned p = 0; p < 2u; ++p) {
        if (!(p == 0u ? rp->has_strips : rp->has_strips2)) {
            continue;
        }
        for (unsigned s = 0; s < 2u; ++s) {
            const uint8_t* src = p == 0u ? rp->strip[s] : rp->strip2[s];
            for (unsigned k = 0; k < RACE_STRIP_BYTES / 2u; ++k) {
                map[strip_cell[p][s] + (int)k] = (uint16_t)(src[2u * k] | (src[2u * k + 1u] << 8));
            }
        }
    }
}

/* A BG3 pixel: its colour index (0 see-through), or -1 where the tile is left-over video
   memory (not drawn). */
/* BG3's drawings that change in the race: the minimap(s) and the HUD draw's tile(s). Mode 1 has
   the bottom view's minimap at $5930 (tiles $126-$13E) and player 2's 8 words at $5AE8 ($15D). */
typedef struct {
    const uint8_t* minimap;
    const uint8_t* minimap2;   /* NULL: the one-player race */
    const uint8_t* tile15c;
    const uint8_t* tile15d;    /* NULL: the font's */
    const uint8_t* cars[2];    /* each view's cars on its map (race_info_map), or NULL */
} race_bg3_src;
#define RACE_MINIMAP2_FIRST_TILE 0x126u

static int race_bg3_pixel(const uint16_t* map, const race_bg3_src* s, int x, int y) {
    if (x >= RACE_MAP_X && x < RACE_MAP_X + RACE_MAP_SIDE) {
        const int view = y >= RACE_MAP_Y + RACE_MAP_VIEW2 ? 1 : 0;
        const int my = y - RACE_MAP_Y - view * RACE_MAP_VIEW2;
        if (s->cars[view] != NULL && my >= 0 && my < RACE_MAP_SIDE) {
            const uint8_t c = s->cars[view][my * RACE_MAP_SIDE + (x - RACE_MAP_X)];
            if (c != 0u) {
                return c;
            }
        }
    }
    uint16_t w = map[(y >> 3) * 32 + (x >> 3)];
    unsigned tile = w & 0x3FFu;
    int px = (w & 0x4000u) ? 7 - (x & 7) : (x & 7);
    int py = (w & 0x8000u) ? 7 - (y & 7) : (y & 7);
    uint8_t c;
    if (tile == RACE_TILE_15C) {
        c = s->tile15c[py * 8 + px];
    } else if (tile == RACE_TILE_15C + 1u && s->tile15d != NULL) {
        c = s->tile15d[py * 8 + px];
    } else if (tile == RACE_TILE_PERCENT) {
        c = race_info_percent_tile()[py * 8 + px];
    } else if (tile >= RACE_FONT_FIRST_TILE && tile < RACE_FONT_FIRST_TILE + g_font_tiles) {
        c = g_font[(tile - RACE_FONT_FIRST_TILE) * 64u + (unsigned)(py * 8 + px)];
    } else if (tile >= RACE_MINIMAP_FIRST_TILE && tile < RACE_MINIMAP_FIRST_TILE + RACE_MINIMAP_TILES) {
        c = s->minimap[(tile - RACE_MINIMAP_FIRST_TILE) * 64u + (unsigned)(py * 8 + px)];
    } else if (s->minimap2 != NULL && tile >= RACE_MINIMAP2_FIRST_TILE
               && tile < RACE_MINIMAP2_FIRST_TILE + RACE_MINIMAP_TILES) {
        c = s->minimap2[(tile - RACE_MINIMAP2_FIRST_TILE) * 64u + (unsigned)(py * 8 + px)];
    } else if (tile == RACE_TILE_LEFT_OVER) {
        /* never sent in the race: what the game last wrote there (video_left_over_157), when
           known; otherwise not drawn */
        const uint8_t* lb = NULL;
        if (!video_left_over_157(&lb)) {
            return -1;
        }
        unsigned bit = 7u - (unsigned)px;
        c = (uint8_t)(((lb[py * 2] >> bit) & 1u) | (((lb[py * 2 + 1] >> bit) & 1u) << 1));
    } else {
        race_stop("a HUD tile never sent in the race", tile);
        return -1;
    }
    if (c != 0u && (w & 0x2000u) == 0u) {
        race_stop("a HUD tile of priority 0", w);
    }
    if (c == 0u) {
        return 0;
    }
    return (int)(((w >> 10) & 7u) * 4u + c);
}

static uint32_t race_colour(uint8_t index, bool has7, uint16_t colour7) {
    if (index == 7u && has7) {
        return convert_color(colour7);  /* mode 1: each view's colour 7 as its NMI or split sent it */
    }
    palette_source s = palette_source_of(index);
    if (s != PAL_SRC_RACE_COLOURS_0_31 && s != PAL_SRC_SINGLE_COLOR
        && s != PAL_SRC_VS_RACE_COLOURS_0_31) {
        race_stop("a HUD colour the race did not set", index);
    }
    return convert_color(palette_get(index));
}

/* Where one view's pieces come from: the one-player race has one view, the whole screen. The
   game's sources by name (its WRAM homes and the pieces assets.c captured); mode 1 (the two-view
   race) will give its bottom view its own (notes/race/MODE1.md). */
typedef struct {
    const uint8_t* oam;          /* the sprite table as sent */
    uint16_t obj_second;         /* video word of the second object table ($1000, OBSEL $00) */
    const uint8_t* colours;      /* colours $71-$EF as sent */
    const uint8_t* car_colours;  /* $F1-$FF, or NULL: never sent */
    bool vs_high;                /* the VS race: $C1-$FF from the cartridge's $85:A118 rows */
    uint16_t band_first_at;      /* the first band's offset ($00BE) */
    uint16_t band_lines;         /* the band list ($0486) */
    uint16_t band_masks;         /* its masks ($0596) */
    uint16_t stream1_at;         /* BG1's band colours' pointer ($00C8) */
    uint16_t stream3_at;         /* BG2's ($00CC) */
    uint16_t mode_at;            /* the first band's BG mode byte ($047E or $0480 by $00B4) */
    uint16_t c21_above;          /* colour $21 above the first band ($003A, set by the NMI) */
    uint16_t table1, table2;     /* BG1's and BG2's scroll tables ($83:(1E46), $83:(1E48)) */
    uint16_t horizon1, horizon2; /* BG1's and BG2's horizon entries ($1536, $1556) */
    uint16_t win_at;             /* the window table's first part ($7E:4CD0's word) */
    uint16_t win_b;              /* its second part, from row win_split on */
    int win_row0, win_split;     /* the screen row of win_at's first entry, of win_b's */
    int y0, y1;                  /* the view's rows [y0, y1) */
    int bg_y0, bg_y1;            /* its rows the scroll tables cover (the HUD's frame outside) */
    int m1_part;                 /* -1 the one-player race; mode 1: 0 the top view, 1 the bottom */
    bool pre1, pre3;             /* mode 1's bottom: the split sent a first chunk of stream 1 / 3 */
    bool has_c31_above;          /* the VS race: colour $31 above BG2's own first band known */
    uint16_t c31_above;          /* its value (nmi_vs_full / irq_vs_split: $0038, or the split's
                                    first chunk of stream 3) */
    uint16_t colour7;            /* the HUD's colour 7 for this view ($00A0, the bottom's $00A2) */
    bool has_colour7;            /* false: colour 7 as the palette holds it */
    uint32_t colours_n;          /* bytes of `colours` sent (0: all, $71-$EF) */
} race_view;

/* The road's bands, read in bands_merge's layout from the first band the taking NMI named
   ($00BE): each band's line, and the 4 colours $21-$24 it sends (its chunk of $7E:(00C8)). */
typedef struct {
    int n;
    uint8_t line[RACE_MAX_BANDS];
    uint16_t c21[RACE_MAX_BANDS][4];   /* BG1's road colours (stream 1) */
    uint16_t c31[RACE_MAX_BANDS][4];   /* BG2's (stream 3, after stream 2's fixed address $31) */
} race_bands;

static void race_bands_read(race_bands* bd, const race_view* v) {
    uint16_t first = rd16(v->band_first_at);
    uint16_t s1 = rd16(v->stream1_at);
    uint16_t s3 = rd16(v->stream3_at);
    /* mode 1's bottom: the split already sent the streams' first chunks (above its first band) */
    if (v->pre1) {
        s1 = (uint16_t)(s1 + 8u);
    }
    if (v->pre3) {
        s3 = (uint16_t)(s3 + 8u);
    }
    int n = 0;
    for (;;) {
        uint8_t line = rd8((uint32_t)v->band_lines + (uint32_t)first + (uint32_t)n);
        if (line == 0u) {
            break;
        }
        if (n >= RACE_MAX_BANDS) {
            race_stop("more road bands than the port keeps", (unsigned)n);
        }
        uint8_t mask = rd8((uint32_t)v->band_masks + (uint32_t)first + (uint32_t)n);
        if (mask != (n == 0 ? 0x8Eu : 0x0Eu)) {
            race_stop("a road band's streams not measured: mask", mask);
        }
        if (n > 0 && line <= bd->line[n - 1]) {
            race_stop("road bands not in line order", line);
        }
        bd->line[n] = line;
        for (unsigned k = 0; k < 4u; ++k) {
            bd->c21[n][k] = rd16((uint16_t)(s1 + 2u * k));
            bd->c31[n][k] = rd16((uint16_t)(s3 + 2u * k));
        }
        s1 = (uint16_t)(s1 + 8u);
        s3 = (uint16_t)(s3 + 8u);
        ++n;
    }
    bd->n = n;
    uint8_t mode = rd8(v->mode_at);
    if (mode != RACE_BAND_MODE) {
        race_stop("the first road band's BG mode byte not measured", mode);
    }
}

/* A road layer's pixel colour from its tile's colour index c (1..15) and palette, in a row
   whose last band is `band` (-1: above the first band). BG1's road tiles use palette 2 (colours
   $21-$24 from the bands), BG2's palette 3 ($31-$34), the horizon's palette 7. */
static uint32_t race_bg_colour(const race_view* v, const race_bands* bd, int band, int layer,
                               unsigned palette, uint8_t c, bool road_tile) {
    if (road_tile) {
        if (palette != (layer == 0 ? 2u : 3u) || c > 4u) {
            race_stop("a road tile's colour not measured: layer, palette, colour",
                      (unsigned)layer * 0x100u + palette * 16u + c);
        }
        if (band >= 0) {
            return convert_color(layer == 0 ? bd->c21[band][c - 1u] : bd->c31[band][c - 1u]);
        }
        if (c != 1u || (layer != 0 && !v->has_c31_above)) {
            race_stop("a road colour above the first band other than $21 (the last picture's)", c);
        }
        return convert_color(layer == 0 ? v->c21_above : v->c31_above);
    }
    if (palette != 7u) {  /* BG1's, or BG2's behind it above the first band: the same colours */
        race_stop("a horizon tile of a palette other than 7", palette);
    }
    unsigned k = (0x70u + c - 0x71u) * 2u;
    return convert_color((uint16_t)(v->colours[k] | (v->colours[k + 1u] << 8)));
}

/* A road layer's map word (layer 0 BG1, 1 BG2) at map column col (0..63) and row (0..31): rows
   0-23 the road's slices, 24-31 the horizon's (the track's tile set's), as each was sent. */
static uint16_t race_bg_word(const race_pieces* rp, int layer, int col, int row) {
    unsigned c = (unsigned)(col & 31);
    unsigned slice = (unsigned)(2 * layer + (col >= 32 ? 1 : 0));
    const uint8_t* m;
    unsigned cell;
    if (row < 24) {
        m = rp->road_map[slice];
        cell = (unsigned)row * 32u + c;
    } else {
        m = rp->map[slice];
        cell = (unsigned)(row - 24) * 32u + c;
    }
    return (uint16_t)(m[2u * cell] | (m[2u * cell + 1u] << 8));
}

/* A tile's colour index at (px, py) of its 8x8 drawing, and whether it is one of the road's. */
static uint8_t race_bg_tile_pixel(const race_pieces* rp, unsigned tile, int px, int py, bool* road) {
    if (tile >= RACE_ROAD_FIRST_TILE && tile < RACE_ROAD_FIRST_TILE + rp->road_tile_count) {
        *road = true;
        return g_road_tiles[(tile - RACE_ROAD_FIRST_TILE) * 64u + (unsigned)(py * 8 + px)];
    }
    if (tile >= RACE_BG1_FIRST_TILE && tile < RACE_BG1_FIRST_TILE + rp->tile_count) {
        *road = false;
        return g_bg1_tiles[(tile - RACE_BG1_FIRST_TILE) * 64u + (unsigned)(py * 8 + px)];
    }
    race_stop("a BG1/BG2 tile never sent in the race", tile);
    return 0;
}

/* A road layer's scroll on screen row y (4..219), from its table entry (H, V from bank $83),
   with its tile size: 16x16 from the first band on (the band's mode byte $39), 8x8 above it. */
typedef struct {
    int h;
    int line;   /* the BG pixel line: y + 1 + V */
    bool big;
} race_row;

/* The internal resolution (QoL; the player's window only, race_screen_draw_hd): what the
   one-player race's last picture took on each row, and which of its pixels are plain road (no
   HUD, no object over them), the ones the larger picture draws again. */
typedef struct {
    bool road;  /* a road row (from the first band on) */
    int view;   /* 0: the one-player race or the split's top, 1: the split's bottom */
    int band;
    /* the VS race: BG1 left of column 120, BG2 right of 136, each with its own bands */
    bool big1, big3;
    int band3;
    race_row r1, r2;
    int wl, wr;
} race_hd_row;
static race_hd_row g_hd_rows[SCREEN_HEIGHT];
static uint8_t g_hd_road[SCREEN_HEIGHT * SCREEN_WIDTH];
static bool g_hd_valid;
static race_view g_hd_views[2];
static const race_pieces* g_hd_rp;
static uint32_t g_hd_backs[2];
static uint8_t g_hd_bright;
static bool g_hd_vs;
static bool race_screen_draw_hd_vs(const uint32_t* fb, uint32_t* hd, int k);

/* 3D mode (experimental): what the one-player picture's pass leaves for race_screen_3d_facts,
   recorded only while frame.c asks (race_screen_3d_record). Presentation only: outside the saved
   state (the buffers allocated, their pointers PORT_UNSAVED). Per pixel its kind and, under an
   object, the background colour the object hid (unlit). */
enum { RACE_3D_PX_BACK, RACE_3D_PX_HUD, RACE_3D_PX_OBJECT, RACE_3D_PX_UNDRAWN };
static bool g_3d_rec PORT_UNSAVED;
static bool g_3d_valid PORT_UNSAVED;
static uint8_t* g_3d_kind PORT_UNSAVED;
static uint32_t* g_3d_back PORT_UNSAVED;
static int8_t* g_3d_bp PORT_UNSAVED;  /* the background's priority there (-1 none, or not drawn) */

/* A new picture: no row is a road row until a view's pass says so. */
static void race_hd_begin(void) {
    g_3d_valid = false;
    g_hd_valid = false;
    g_hd_vs = false;
    for (int y = 0; y < SCREEN_HEIGHT; ++y) {
        g_hd_rows[y].road = false;
    }
}

static race_row race_row_scroll(const race_rows* r, int y, bool big, const char* which) {
    int k = 0;
    while (y >= r->e[k].first + r->e[k].count) {
        ++k;
    }
    const race_entry* e = &r->e[k];
    uint32_t at = 0x830000u | (e->repeat ? (uint16_t)(e->at + 4u * (unsigned)(y - e->first)) : e->at);
    uint16_t hv = bus_rd16(at);
    uint16_t vv = bus_rd16(at + 2u);
    race_row row;
    row.big = big;
    if (big) {
        /* 16x16 tiles: the map is 1024x512 pixels; measured: the road entry's rows, on the
           road's map rows (0-23). (The road entry starts at the first band: scroll_tables_build
           and bands_merge read the same line list. A horizon or sky row from the first band on
           was never seen at the draw point, in four whole races: it stops.) */
        row.h = hv & 0x3FF;
        row.line = (y + 1 + vv) & 0x1FF;
        if (e->kind != ROWS_ROAD || row.line >= 24 * 16) {
            char msg[96];
            snprintf(msg, sizeof(msg), "%s: a row from the first band on not measured: kind, line", which);
            race_stop(msg, (unsigned)e->kind * 0x1000u + (unsigned)row.line);
        }
    } else {
        /* 8x8 tiles: the sky and horizon rows on the horizon's map rows (24-31), the $A968 rows
           on the road's */
        row.h = hv & 0x1FF;
        row.line = (y + 1 + vv) & 0xFF;
        if (e->kind == ROWS_ROAD || (e->kind == ROWS_A968 ? row.line >= 192 : row.line < 192)) {
            char msg[96];
            snprintf(msg, sizeof(msg), "%s: a row above the first band not measured: kind, line", which);
            race_stop(msg, (unsigned)e->kind * 0x1000u + (unsigned)row.line);
        }
    }
    return row;
}

/* A road layer's pixel (layer 0 BG1, 1 BG2) at x on a row. */
static uint32_t race_road_layer_pixel(const race_pieces* rp, const race_view* v,
                                      const race_bands* bd, int layer, const race_row* row,
                                      int band, int x, uint32_t back, int* prio) {
    uint16_t w;
    unsigned tile;
    int px, py;
    if (row->big) {
        int bx = (x + row->h) & 1023;
        w = race_bg_word(rp, layer, bx >> 4, row->line >> 4);
        px = (w & 0x4000u) ? 15 - (bx & 15) : (bx & 15);
        py = (w & 0x8000u) ? 15 - (row->line & 15) : (row->line & 15);
        tile = ((w & 0x3FFu) + (unsigned)(px >> 3) + ((unsigned)(py >> 3) << 4)) & 0x3FFu;
    } else {
        int bx = (x + row->h) & 511;
        w = race_bg_word(rp, layer, bx >> 3, row->line >> 3);
        px = (w & 0x4000u) ? 7 - (bx & 7) : (bx & 7);
        py = (w & 0x8000u) ? 7 - (row->line & 7) : (row->line & 7);
        tile = w & 0x3FFu;
    }
    bool road = false;
    uint8_t c = race_bg_tile_pixel(rp, tile, px & 7, py & 7, &road);
    if (c == 0u) {
        /* only the horizon's tiles are see-through: BG2 or the backdrop behind */
        if (road || row->big) {
            race_stop("a see-through pixel on a road row: not measured", tile);
        }
        *prio = -1;
        return back;
    }
    *prio = (w & 0x2000u) ? 1 : 0;
    return race_bg_colour(v, bd, band, layer, (w >> 10) & 7u, c, road);
}

/* One screen line of the objects: per x the winning sprite's colour index (0: none) and its
   priority. */
typedef struct {
    uint8_t colour;
    uint8_t prio;
} race_obj_px;

static void race_obj_line(const race_pieces* rp, const race_view* v, int y,
                          race_obj_px line[SCREEN_WIDTH]) {
    memset(line, 0, sizeof(race_obj_px) * SCREEN_WIDTH);
    int count = 0, slivers = 0;
    for (int k = 0; k < 128; ++k) {
        const uint8_t* b = &v->oam[k * 4];
        uint8_t hi = (uint8_t)((v->oam[0x200 + (k >> 2)] >> ((k & 3) * 2)) & 3u);
        int dim = (hi & 2u) ? 16 : 8;
        int row = (y - b[1]) & 0xFF;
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
        /* More than 32 on a line (common in the race): the first 32 in table order show, the
           rest do not (measured: bench steps 8157 and 8179, 0 pixels off; keeping the last 32
           gives 60 off, keeping all 6). */
        if (++count > 32) {
            break;
        }
        for (int c = 0; c < dim; c += 8) {
            if (x + c > -8 && x + c < SCREEN_WIDTH) {
                ++slivers;
            }
        }
        if (slivers > 34) {
            race_stop("more than 34 eight-pixel slivers on a line: not measured", (unsigned)y);
        }
        unsigned tile = b[2] | ((b[3] & 1u) << 8);
        unsigned pal = (b[3] >> 1) & 7u;
        uint8_t prio = (uint8_t)((b[3] >> 4) & 3u);
        bool hf = (b[3] & 0x40u) != 0u, vf = (b[3] & 0x80u) != 0u;
        int ry = vf ? dim - 1 - row : row;
        for (int px = 0; px < dim; ++px) {
            int sx = x + px;
            if (sx < 0 || sx >= SCREEN_WIDTH || line[sx].colour != 0u) {
                continue;
            }
            int rx = hf ? dim - 1 - px : px;
            unsigned t = (tile & 0x100u) | ((tile + (unsigned)(rx >> 3)) & 0x0Fu)
                       | ((tile + ((unsigned)(ry >> 3) << 4)) & 0xF0u);
            unsigned w0 = ((t & 0x100u) ? v->obj_second : 0x0000u) + (t & 0xFFu) * 16u + (unsigned)(ry & 7);
            unsigned w1 = w0 + 8u;
            if (!rp->obj_have[w0] || !rp->obj_have[w1]) {
                /* Left out, not a stop: the game itself asks for such tiles. When the view's player is
                   ahead of every car of the lap, its car loop ($82:CEFD, $82:D4EB) reads past the race
                   order's end ($1E92) and may draw a car that is not there for a picture (DECISIONS "The
                   ghost car"). The console shows what an earlier screen left in video memory there. */
                static unsigned said PORT_UNSAVED;
                if (said < 8u) {
                    ++said;
                    printf("race: an object's drawing never sent, left out: tile $%03X (frame %lu)\n", t, port_frame_number());
                    fflush(stdout);
                }
                continue;
            }
            const uint8_t* g = rp->obj_gfx;
            int bit = 7 - (rx & 7);
            unsigned c = ((g[2u * w0] >> bit) & 1u) | (((g[2u * w0 + 1u] >> bit) & 1u) << 1)
                       | (((g[2u * w1] >> bit) & 1u) << 2) | (((g[2u * w1 + 1u] >> bit) & 1u) << 3);
            if (c != 0u) {
                line[sx].colour = (uint8_t)(0x80u + pal * 16u + c);
                line[sx].prio = prio;
            }
        }
    }
}

static uint32_t race_obj_colour(const race_view* v, uint8_t index) {
    if (v->vs_high && index >= 0xC1u) {
        /* vs_race_reset: five rows of 15 colours from $85:A118 (30 bytes each), each row's 16th
           colour made of its last byte twice; nothing writes $C1-$FF after it in the VS race */
        const unsigned c = (unsigned)(index - 0xC1u), k = c & 15u;
        const uint32_t row = 0x85A118u + (c >> 4) * 30u;
        const uint16_t bgr = k < 15u ? bus_rd16(row + 2u * k)
                                     : (uint16_t)(bus_rd8(row + 29u) * 0x0101u);
        return convert_color(bgr);
    }
    if (index >= 0xF1u) {
        if (v->car_colours == NULL) {
            race_stop("the car's colours never sent", index);
        }
        unsigned k = (unsigned)(index - 0xF1u) * 2u;
        return convert_color((uint16_t)(v->car_colours[k] | (v->car_colours[k + 1u] << 8)));
    }
    unsigned k = (unsigned)(index - 0x71u) * 2u;
    if (index < 0x80u || index > 0xEFu || (v->colours_n != 0u && k + 2u > v->colours_n)) {
        race_stop("an object colour not measured", index);
    }
    return convert_color((uint16_t)(v->colours[k] | (v->colours[k + 1u] << 8)));
}

static void race_view_draw(uint32_t* fb, const race_pieces* rp, const race_view* v,
                           const uint16_t* map, const race_bg3_src* bg3, uint32_t back);

static void race_screen_draw_m1(uint32_t* fb);

static void race_screen_draw_vs(uint32_t* fb);

void race_screen_draw(uint32_t* fb) {
    if (assets_race_vs()) {
        race_screen_draw_vs(fb);
        return;
    }
    if (assets_race_two_view()) {
        race_screen_draw_m1(fb);
        return;
    }
    const race_pieces* rp = assets_race();
    race_hd_begin();
    uint8_t braw = rd8(0x014Bu);
    if (braw == 0u || (braw & 0x80u) != 0u) {
        /* forced blank: the picture is black, all of it as on the console */
        screen_apply_brightness(fb, 0u);
        memset(g_drawn, 1, sizeof(g_drawn));
        return;
    }
    if ((braw & 0x70u) != 0u) {
        race_stop("unexpected brightness byte $014B", braw);
    }
    uint8_t bright = braw & 0x0Fu;
    if (!g_taken) {
        race_stop("a lit picture before the NMI took a frame: not measured", braw);
    }
    if (g_last_target != 0x83CEu) {
        race_stop("a lit picture after a race NMI other than $83CE", g_last_target);
    }
    if (rd8(0x01B0u) != 0xC2u || rd8(0x01B1u) != 0xB0u || rd8(0x01B2u) != 0xA1u) {
        race_stop("window or colour-maths settings not measured: $01B0", rd16(0x01B0u));
    }
    if (!rp->has_oam || !rp->has_colours || !rp->has_minimap) {
        race_stop("the NMI's sprite table, colours or minimap missing", 0);
    }
    uint8_t first_band = rd8(0x0486u + rd16(0x00BEu));
    if (first_band < 1u || first_band > 219u) {
        race_stop("the road's first band line outside 1..219, where the rows above take mode $09 (request M)", first_band);
    }
    race_build(rp);

    /* The windows' table (HDMA 4). */
    static const uint8_t k_win_fixed[4] = {0x04u, 0xB7u, 0x8Au, 0xECu};
    for (unsigned i = 0; i < 4u; ++i) {
        if (rd8(0x4CCCu + i) != k_win_fixed[i]) {
            race_stop("the windows' table header not measured at $7E:4CCC +", i);
        }
    }
    uint16_t win_a = rd16(0x4CD0u);
    uint16_t win_b = rd16(0x4CD3u);
    if (rd8(0x4CD2u) != 0xECu || rd8(0x4CD5u) != 0x00u || win_b != (uint16_t)(win_a + 0x01B0u)
        || (win_a != 0x2E2Cu && win_a != 0x318Cu)) {
        race_stop("the windows' table not measured: $7E:4CD0", win_a);
    }
    race_view view = {
        .oam = rp->oam,
        .obj_second = 0x1000u,
        .colours = rp->colours,
        .car_colours = rp->has_car_colours ? rp->car_colours : NULL,
        .band_first_at = 0x00BEu,
        .band_lines = 0x0486u,
        .band_masks = 0x0596u,
        .stream1_at = 0x00C8u,
        .stream3_at = 0x00CCu,
        .mode_at = rd16(0x00B4u) ? 0x047Eu : 0x0480u,
        .c21_above = rd16(0x003Au),
        .table1 = rd16(0x1E46u),
        .table2 = rd16(0x1E48u),
        .horizon1 = 0x1536u,
        .horizon2 = 0x1556u,
        .win_at = win_a,
        .win_b = win_b,
        .win_row0 = 4,
        .win_split = 112,
        .y0 = 0,
        .y1 = SCREEN_HEIGHT,
        .bg_y0 = 4,
        .bg_y1 = RACE_TABLE_ROWS_END,
        .m1_part = -1,
    };

    uint16_t map[32 * 28];
    race_hud_words(rp, map);
    race_info_hud(map);  /* the port's own extras, only as the player asks (race_info.h) */
    uint8_t minimap[RACE_MINIMAP_TILES * 64u];
    convert_tiles_2bpp(rp->minimap, RACE_MINIMAP_TILES, minimap);
    /* BG3 tile $15C: the font's until the first HUD draw, then the 8 words each draw sends. */
    uint8_t tile15c[64];
    if (rp->has_hud) {
        uint8_t raw[16];
        for (unsigned k = 0; k < 8u; ++k) {
            raw[2u * k] = (uint8_t)(rp->hud[29u + k] & 0xFFu);
            raw[2u * k + 1u] = (uint8_t)(rp->hud[29u + k] >> 8);
        }
        convert_tiles_2bpp(raw, 1u, tile15c);
    } else {
        memcpy(tile15c, &g_font[(RACE_TILE_15C - RACE_FONT_FIRST_TILE) * 64u], 64u);
    }

    uint32_t back = convert_color(palette_get(0));
    if (palette_source_of(0) != PAL_SRC_SINGLE_COLOR) {
        race_stop("colour 0 not set by the NMI", 0);
    }
    uint8_t cars[RACE_MAP_SIDE * RACE_MAP_SIDE];
    race_bg3_src bg3 = {minimap, NULL, tile15c, NULL, {race_info_map(0, rp->oam, cars) ? cars : NULL, NULL}};
    race_view_draw(fb, rp, &view, map, &bg3, back);
    screen_apply_brightness(fb, bright);
    g_hd_views[0] = view;
    g_hd_rp = rp;
    g_hd_backs[0] = back;
    g_hd_bright = bright;
    g_hd_valid = true;
    g_3d_valid = g_3d_rec && g_3d_kind != NULL && g_3d_back != NULL;
}

/* A colour at the game's brightness 0..15 (screen_apply_brightness's rule, one pixel). */
static uint32_t race_hd_bright(uint32_t px, uint8_t b) {
    if (b >= 15u) {
        return px;
    }
    if (b == 0u) {
        return 0xFF000000u;
    }
    const uint32_t k = ((uint32_t)b << 16) / 15u;
    const uint32_t r = (((px >> 16) & 0xFFu) * k) >> 16;
    const uint32_t g = (((px >> 8) & 0xFFu) * k) >> 16;
    const uint32_t bl = ((px & 0xFFu) * k) >> 16;
    return 0xFF000000u | (r << 16) | (g << 8) | bl;
}

/* A road layer's scroll between game rows y and y + 1, at sub-row s of k: H in 1/k pixels
   (the shortest way round the 1024-pixel map), the picture line in whole lines. Sub-row 0 is
   row y itself. Rows that do not continue one another (not both road rows, a window change, the
   line going back or jumping) keep row y. */
static void race_hd_lerp(const race_row* a, const race_row* b, bool joined, int s, int k, int* H, int* line) {
    *H = a->h * k;
    *line = a->line;
    if (!joined || s == 0) {
        return;
    }
    const int dl = b->line - a->line;
    if (dl < 0 || dl > 8) {
        return;
    }
    const int dh = ((b->h - a->h + 512) & 1023) - 512;
    *H = a->h * k + dh * s;
    *line = a->line + (dl * s) / k;
}

bool race_screen_draw_hd(const uint32_t* fb, uint32_t* hd, int k) {
    if (!g_hd_valid || k < 2) {
        return false;
    }
    if (g_hd_vs) {
        return race_screen_draw_hd_vs(fb, hd, k);
    }
    /* the same game memory the last picture read: the same bands, per view */
    static race_bands bds[2];
    race_bands_read(&bds[0], &g_hd_views[0]);
    if (assets_race_two_view()) {
        race_bands_read(&bds[1], &g_hd_views[1]);
    }
    const int W = SCREEN_WIDTH * k;
    for (int Y = 0; Y < SCREEN_HEIGHT * k; ++Y) {
        const int y = Y / k;
        const int s = Y % k;
        const race_hd_row* r = &g_hd_rows[y];
        uint32_t* out = &hd[(size_t)Y * (size_t)W];
        const uint32_t* src = &fb[y * SCREEN_WIDTH];
        if (!r->road) {
            for (int X = 0; X < W; ++X) {
                out[X] = src[X / k];
            }
            continue;
        }
        const race_hd_row* n = y + 1 < SCREEN_HEIGHT ? &g_hd_rows[y + 1] : r;
        const bool joined = n != r && n->road && n->view == r->view && n->wl == r->wl && n->wr == r->wr;
        const race_view* v = &g_hd_views[r->view];
        const race_bands* bd = &bds[r->view];
        const uint32_t back = g_hd_backs[r->view];
        int H1, L1, H2, L2;
        race_hd_lerp(&r->r1, &n->r1, joined, s, k, &H1, &L1);
        race_hd_lerp(&r->r2, &n->r2, joined, s, k, &H2, &L2);
        const uint8_t* road = &g_hd_road[y * SCREEN_WIDTH];
        int last_bx = -1;
        int last_layer = -1;
        uint32_t last_c = 0;
        for (int X = 0; X < W; ++X) {
            const int x = X / k;
            if (!road[x]) {
                out[X] = src[x];
                continue;
            }
            const int layer = (x >= r->wl && x <= r->wr) ? 1 : 0;
            const int bx = (X + (layer ? H2 : H1)) / k;
            if (bx != last_bx || layer != last_layer) {
                /* a new road-picture pixel (about one in k columns): look it up */
                const race_row row = {0, layer ? L2 : L1, true};
                int bp = -1;
                last_c = race_hd_bright(
                    race_road_layer_pixel(g_hd_rp, v, bd, layer, &row, r->band, bx, back, &bp), g_hd_bright);
                last_bx = bx;
                last_layer = layer;
            }
            out[X] = last_c;
        }
    }
    return true;
}

/* GPU phase 3 (docs/DECISIONS.md, "The race's road drawn by a shader"): the two road pictures
   (BG1's road, BG2's), 1024x384 colour numbers 1..4 each, decoded once per race load as
   race_road_layer_pixel reads a 16x16 road row's pixel; 0 where that read would not give a road
   colour (a tile outside the road's, another palette, a colour 0 or past 4: the CPU's lookup
   stops there, so the shader must never draw such a cell), and the lines holding one.
   A cache of the presentation, not game state: outside the save states (PORT_UNSAVED, the
   pictures allocated), keyed by the road map and road tiles they were decoded from (compared
   byte for byte, so a load that brings back another race's road decodes again), and the id
   only ever counts up (a load never brings back an id gpu_road.c has sent other pictures as). */
static uint8_t* g_gpu_pics PORT_UNSAVED;  /* [2][RACE_ROAD_PIC_H][RACE_ROAD_PIC_W] */
static uint8_t* g_gpu_pics_tiles PORT_UNSAVED;  /* the road tiles they were decoded from */
static bool g_gpu_bad_line[2][RACE_ROAD_PIC_H] PORT_UNSAVED;
static uint8_t g_gpu_pics_map[4][RACE_ROAD_MAP_BYTES] PORT_UNSAVED;  /* the road map they were decoded from */
static uint32_t g_gpu_pics_tile_count PORT_UNSAVED;
static bool g_gpu_pics_made PORT_UNSAVED;
static uint32_t g_gpu_pics_id PORT_UNSAVED;     /* +1 at each decode */

#define RACE_GPU_PICS_BYTES (2u * RACE_ROAD_PIC_H * RACE_ROAD_PIC_W)
#define RACE_GPU_PIC(layer, line, bx) \
    g_gpu_pics[((size_t)(layer) * RACE_ROAD_PIC_H + (size_t)(line)) * RACE_ROAD_PIC_W + (size_t)(bx)]

static bool race_gpu_pictures(const race_pieces* rp) {
    if (g_gpu_pics == NULL) {
        g_gpu_pics = (uint8_t*)malloc(RACE_GPU_PICS_BYTES);
        g_gpu_pics_tiles = (uint8_t*)malloc(sizeof(g_road_tiles));
        if (g_gpu_pics == NULL || g_gpu_pics_tiles == NULL) {
            free(g_gpu_pics);
            free(g_gpu_pics_tiles);
            g_gpu_pics = g_gpu_pics_tiles = NULL;
            return false;
        }
    }
    const size_t tiles = (size_t)rp->road_tile_count * 64u;
    if (g_gpu_pics_made && g_gpu_pics_tile_count == rp->road_tile_count
        && memcmp(g_gpu_pics_map, rp->road_map, sizeof(g_gpu_pics_map)) == 0
        && memcmp(g_gpu_pics_tiles, g_road_tiles, tiles) == 0) {
        return true;
    }
    for (int layer = 0; layer < 2; ++layer) {
        const unsigned palette = layer == 0 ? 2u : 3u;
        for (int line = 0; line < RACE_ROAD_PIC_H; ++line) {
            bool bad = false;
            for (int bx = 0; bx < RACE_ROAD_PIC_W; ++bx) {
                const uint16_t w = race_bg_word(rp, layer, bx >> 4, line >> 4);
                const int px = (w & 0x4000u) ? 15 - (bx & 15) : (bx & 15);
                const int py = (w & 0x8000u) ? 15 - (line & 15) : (line & 15);
                const unsigned tile = ((w & 0x3FFu) + (unsigned)(px >> 3) + ((unsigned)(py >> 3) << 4)) & 0x3FFu;
                uint8_t c = 0u;
                if (tile >= RACE_ROAD_FIRST_TILE && tile < RACE_ROAD_FIRST_TILE + rp->road_tile_count
                    && ((w >> 10) & 7u) == palette) {
                    c = g_road_tiles[(tile - RACE_ROAD_FIRST_TILE) * 64u + (unsigned)((py & 7) * 8 + (px & 7))];
                    if (c > 4u) {
                        c = 0u;
                    }
                }
                RACE_GPU_PIC(layer, line, bx) = c;
                bad = bad || c == 0u;
            }
            g_gpu_bad_line[layer][line] = bad;
        }
    }
    memcpy(g_gpu_pics_map, rp->road_map, sizeof(g_gpu_pics_map));
    memcpy(g_gpu_pics_tiles, g_road_tiles, tiles);
    g_gpu_pics_tile_count = rp->road_tile_count;
    g_gpu_pics_made = true;
    ++g_gpu_pics_id;
    return true;
}

/* Road r's lines a row reaches at k: from its own line to the last sub-row's. */
static bool race_gpu_lines_good(int layer, int line, bool cont, int dline, int k) {
    const int last = cont ? line + (dline * (k - 1)) / k : line;
    for (int l = line; l <= last; ++l) {
        if (l < 0 || l >= RACE_ROAD_PIC_H || g_gpu_bad_line[layer][l]) {
            return false;
        }
    }
    return true;
}

/* Why race_screen_gpu_facts last declined (--gpu-road-check prints it). */
static const char* g_gpu_why PORT_UNSAVED = "";

const char* race_screen_gpu_declined(void) {
    return g_gpu_why;
}

bool race_screen_gpu_facts(race_gpu_facts* f, int k) {
    g_gpu_why = g_hd_vs || assets_race_vs() ? "the VS race"
                : assets_race_two_view()       ? "the split race (mode 1)"
                                               : "not a one-player race picture";
    if (!g_hd_valid || g_hd_vs || k < 2 || assets_race_two_view() || assets_race_vs()
        || g_hd_rp == NULL || g_built_gen != g_hd_rp->generation) {
        return false;
    }
    if (!race_gpu_pictures(g_hd_rp)) {
        g_gpu_why = "out of memory for the road pictures";
        return false;
    }
    /* the same game memory the last picture read: the same bands (as race_screen_draw_hd) */
    static race_bands bd;
    race_bands_read(&bd, &g_hd_views[0]);
    for (int y = 0; y < SCREEN_HEIGHT; ++y) {
        const race_hd_row* r = &g_hd_rows[y];
        race_gpu_row* o = &f->row[y];
        memset(o, 0, sizeof(*o));
        if (!r->road) {
            continue;
        }
        if (r->band < 0 || r->band >= bd.n || r->wl < 0 || r->wr > 255 || r->wl > 255) {
            g_gpu_why = "a road row above the first band";
            return false;  /* (colour $21 of the last picture): the CPU's */
        }
        const race_hd_row* n = y + 1 < SCREEN_HEIGHT ? &g_hd_rows[y + 1] : r;
        const bool joined = n != r && n->road && n->view == r->view && n->wl == r->wl && n->wr == r->wr;
        o->road = true;
        o->wl = (uint8_t)r->wl;
        o->wr = (uint8_t)r->wr;
        /* which roads this row's plain-road pixels take */
        bool uses[2] = {false, false};
        const uint8_t* pr = &g_hd_road[y * SCREEN_WIDTH];
        for (int x = 0; x < SCREEN_WIDTH; ++x) {
            if (pr[x]) {
                uses[(x >= r->wl && x <= r->wr) ? 1 : 0] = true;
            }
        }
        for (int layer = 0; layer < 2; ++layer) {
            const race_row* a = layer ? &r->r2 : &r->r1;
            const race_row* b = layer ? &n->r2 : &n->r1;
            const int dl = b->line - a->line;
            o->col[layer] = (int16_t)a->h;
            o->line[layer] = (int16_t)a->line;
            o->cont[layer] = joined && dl >= 0 && dl <= 8;
            if (o->cont[layer]) {
                o->dcol[layer] = (int16_t)(((b->h - a->h + 512) & 1023) - 512);
                o->dline[layer] = (int16_t)dl;
            }
            if (uses[layer]
                && (a->h < 0 || a->h >= RACE_ROAD_PIC_W
                    || !race_gpu_lines_good(layer, a->line, o->cont[layer], o->dline[layer], k))) {
                g_gpu_why = "a road row reaching a road-picture cell not drawn this way";
                return false;
            }
            for (int c = 0; c < 4; ++c) {
                const uint16_t bgr = layer == 0 ? bd.c21[r->band][c] : bd.c31[r->band][c];
                o->colour[layer][c] = race_hd_bright(convert_color(bgr), g_hd_bright);
            }
        }
    }
    f->plain_road = g_hd_road;
    f->road_pictures = g_gpu_pics;
    f->pictures_id = g_gpu_pics_id;
    return true;
}

/* ---- 3D mode (experimental; docs/DECISIONS.md, "3D mode (experimental)") ----
   The scene's facts from the rows road_rows_project ($85:B3D7) and road_rows_project2 ($85:B828)
   left for the picture just drawn (the game waits at its frame wait while the port draws, so they
   are that picture's), the band list race_view_draw read, the road pictures of GPU phase 3, and the
   layers the pass recorded. Every check that fails gives false and a reason, never a stop. */

static const char* g_3d_why PORT_UNSAVED = "";
static uint32_t* g_3d_layers PORT_UNSAVED;  /* 256 x RACE_3D_LAYER_ROWS */
static uint8_t* g_3d_hud_px PORT_UNSAVED;   /* 256x224: the minimap dots' boxes */

/* Phase 3: where a view's facts are read (docs/DECISIONS.md, "3D mode, phase 3"). The one-player
   race: the live memory, its rows at $34EC, its track tables at $3AEC, the player's record $0200,
   the cars' copies made before the next picture's move. The split race (mode 1): each view the
   game's own copy of its sources at their own addresses (the bottom's rows at $352C = $34EC + $40,
   its tables at $406C, player 2's record $02B3 and words), read from the memory as it was when the
   NMI took that view (g_3d_snap: the game memory copied at that NMI's entry, right after the game
   drew that view and flagged it), because the game's loop moves the cars and rebuilds both
   players' track tables between the two views' drawings. */
typedef struct {
    const uint8_t* mem;      /* the memory read: g_ram, or a view's copy (bank $7E, 64 KB) */
    int hv;                  /* its race_view (g_hd_views) */
    uint16_t ro;             /* its rows' first slot: 0, or $40 */
    uint16_t tab;            /* its track tables: $3AEC, or $406C */
    uint16_t end_at;         /* its row count word: $0190 (D+$90), or $0192 (D+$92) */
    uint16_t colour_at;      /* the Infra-Red road's word: $01E4 (D+$E4), or $01E6 (D+$E6) */
    float horizon;           /* its pinhole's centre line */
    int top;                 /* the road command's view top (header word 3): -165, or -53 */
    int y0, y1;              /* its scroll tables' rows */
    uint16_t me, me_rec;     /* its player's car (0, or $35) and record ($0200, or $02B3) */
    uint16_t me_flags;       /* the record's flags word ($0244, $02F7): bit 0 its car not itself */
    uint16_t shadow_flag, shadow_at, shadow_x;  /* the second picture: $021A, $1F18, $1F1C (or $02CD,
                                                   $1F1A, $1F1E) */
    uint16_t jump_at, jump_by, seg_end_at, seg_end_flag;  /* $1EDE, $1EE0, $1E5E, $1E66 (or $1EE2,
                                                             $1EE4, $1E62, $1E68) */
    uint16_t car_place, car_seg, car_side;  /* the cars' places: the copies $FAC1, $FAC2, $FAD5 (one
                                               player), or $FAB5, $FAB6, $FABB as that view used them */
    bool branch;             /* a rival on the branch road placed by road 2's rows (the bottom view's
                                stream reads road 1's for every rival) */
    /* phase 4 (the VS race) */
    float cx;                /* its pinhole's centre column: 128, or the VS race's 60 / 196 */
    int x0, x1;              /* its columns: 0-256, or the VS race's 0-120 / 136-256 */
    uint8_t road;            /* its road picture (0 BG1's, 1 BG2's: the VS race's right views; for
                                gpu_race3d.c only a picture index) */
    bool vs;                 /* a VS view: no road 2, the VS stream's walk, its table words one on */
} r3_src;
static const r3_src* g_r3s PORT_UNSAVED;
static int g_3d_atlas_x PORT_UNSAVED, g_3d_atlas_y PORT_UNSAVED, g_3d_atlas_shelf PORT_UNSAVED;

static uint8_t m8(uint16_t a) {
    return g_r3s->mem[a];
}

static uint16_t m16(uint16_t a) {
    return (uint16_t)(g_r3s->mem[a] | (g_r3s->mem[(uint16_t)(a + 1u)] << 8));
}

/* The split race's two copies of the game memory (bank $7E), each taken at the entry of the NMI
   that took that view ($00B8 bit 0: the top, bit 1: the bottom). Presentation only (allocated,
   PORT_UNSAVED); a copy is used only while the view's rows in the live memory are still the ones
   it holds (so after a state loaded, until the view is drawn and taken again, the view stays 2D). */
#define R3_SNAP_BYTES 0x10000u
static uint8_t* g_3d_snap[2] PORT_UNSAVED;
static bool g_3d_snap_ok[2] PORT_UNSAVED;

static void race_3d_snap(int view) {
    if (!g_3d_rec) {
        g_3d_snap_ok[0] = g_3d_snap_ok[1] = false;
        return;
    }
    if (g_3d_snap[view] == NULL) {
        g_3d_snap[view] = (uint8_t*)malloc(R3_SNAP_BYTES);
        if (g_3d_snap[view] == NULL) {
            return;
        }
    }
    memcpy(g_3d_snap[view], g_ram, R3_SNAP_BYTES);
    g_3d_snap_ok[view] = true;
}

static void race_3d_snap_drop(int view) {
    g_3d_snap_ok[view] = false;
}

static void race_3d_snap_forget(void) {
    g_3d_snap_ok[0] = g_3d_snap_ok[1] = false;
}

void race_screen_3d_record(bool on) {
    if (on && g_3d_layers == NULL) {
        g_3d_kind = (uint8_t*)malloc((size_t)SCREEN_WIDTH * SCREEN_HEIGHT);
        g_3d_hud_px = (uint8_t*)malloc((size_t)SCREEN_WIDTH * SCREEN_HEIGHT);
        g_3d_back = (uint32_t*)malloc((size_t)SCREEN_WIDTH * SCREEN_HEIGHT * sizeof(uint32_t));
        g_3d_layers = (uint32_t*)malloc((size_t)SCREEN_WIDTH * RACE_3D_LAYER_ROWS * sizeof(uint32_t));
        g_3d_bp = (int8_t*)malloc((size_t)SCREEN_WIDTH * SCREEN_HEIGHT);
        if (g_3d_kind == NULL || g_3d_hud_px == NULL || g_3d_back == NULL || g_3d_layers == NULL || g_3d_bp == NULL) {
            free(g_3d_kind);
            free(g_3d_hud_px);
            free(g_3d_back);
            free(g_3d_layers);
            free(g_3d_bp);
            g_3d_kind = NULL;
            g_3d_hud_px = NULL;
            g_3d_back = NULL;
            g_3d_layers = NULL;
            g_3d_bp = NULL;
        }
    }
    g_3d_rec = on && g_3d_layers != NULL;
    race_tap_on(g_3d_rec);
}

const char* race_screen_3d_declined(void) {
    return g_3d_why;
}

/* One road picture line's runs of one colour number, across the road from its centre (the edge
   between columns 511 and 512, which shows at 128 - x h / 32768 on screen). At lines 191 and 383
   (scale 1) a column is one world unit. False on a cell not drawn this way. */
static bool race_3d_runs(int layer, int line, race_3d_run* out, int* n) {
    int cnt = 0, start = 0;
    uint8_t prev = RACE_GPU_PIC(layer, line, 0);
    for (int bx = 1; bx <= RACE_ROAD_PIC_W; ++bx) {
        const uint8_t c = bx < RACE_ROAD_PIC_W ? RACE_GPU_PIC(layer, line, bx) : 0xFFu;
        if (c == prev) {
            continue;
        }
        if (prev < 1u || prev > 4u || cnt >= RACE_3D_RUNS) {
            return false;
        }
        out[cnt].u0 = (float)start - 512.0f;
        out[cnt].u1 = (float)bx - 512.0f;
        out[cnt].n = prev;
        ++cnt;
        start = bx;
        prev = c;
    }
    *n = cnt;
    return true;
}

/* The depth of the road shown on screen line L: 1/Z is linear in the line along a straight piece
   of road, between the camera's own line (220, where the rows begin: d 0, Z 152) and the rows
   that drew lines; above the farthest of them, its depth. */
static float race_3d_z_at(const race_3d_view* f, float L) {
    float la = f->horizon + 51.0f, ia = 1.0f / RACE_3D_FOCAL;  /* 51: the line limit $33 */
    if (L >= la) {
        return RACE_3D_FOCAL;
    }
    for (int j = 0; j < f->rows; ++j) {
        const race_3d_row* r = &f->row[j];
        if (!r->shown) {
            continue;
        }
        const float lb = (float)r->line, ib = 1.0f / r->z;
        if (L >= lb) {
            const float t = la > lb ? (la - L) / (la - lb) : 1.0f;
            return 1.0f / (ia + (ib - ia) * t);
        }
        la = lb;
        ia = ib;
    }
    return 1.0f / ia;
}

static int race_3d_root(int* parent, int i) {
    while (parent[i] != i) {
        parent[i] = parent[parent[i]];
        i = parent[i];
    }
    return i;
}

/* The cards as phase 1 made them (the fallback): the sprite table's entries on screen, grouped where
   their boxes touch (and groups whose boxes overlap merged), each group one card at the depth of the
   road on its bottom line. The minimap's two dots (minimap_car: the list's first entries, tile $0FD)
   are the HUD's. */
/* Phase 4: a VS pair's sprite table holds the left view's entries, then the right view's (vs_sprites
   for players 1 then 2, or 3 then 4), with no record of where one ends. The DSP-4's own clip on each
   stream (the stream's words 3 and 4: columns $0000-$0078 for the left views, $0088-$0100 for the
   right ones; dsp4_objects_part drops a part with x + size <= the left word or x > the right one)
   leaves the left view's parts at x <= 120 and the right view's at x >= 121 (16 wide: x + 16 > 136;
   8 wide: x + 8 > 136): an entry's column says whose it is. (A right view's part at x = 256 wraps
   to -256 in the table's 9 bits, off the screen: dropped before this, as the 2D pass never shows
   it. Counted over vs_four_players.txt's first 1,000 race pictures and vs_menu.txt's first 4,000:
   no entry on the screen in the left columns came after one in the right columns.) */
static bool race_3d_vs_left(int x) {
    return x <= 120;
}

static void race_3d_cards_by_box(race_3d_view* f, const uint8_t* oam, uint8_t* hud_px) {
    const bool vs = g_r3s->vs;
    typedef struct {
        int x0, y0, x1, y1;
    } box;
    box b[128];
    int parent[128];
    bool used[128];
    for (int k = 0; k < 128; ++k) {
        parent[k] = k;
        used[k] = false;
        const uint8_t* e = &oam[k * 4];
        const uint8_t hi = (uint8_t)((oam[0x200 + (k >> 2)] >> ((k & 3) * 2)) & 3u);
        const int dim = (hi & 2u) ? 16 : 8;
        int x = e[0] | ((hi & 1u) << 8);
        if (x >= 256) {
            x -= 512;
        }
        const int y = e[1];
        if (y >= 224) {
            continue;  /* off screen (a sprite wrapping to the top shows only on the HUD's frame rows) */
        }
        if (vs && (f->x0 == 0) != race_3d_vs_left(x)) {
            continue;  /* the VS pair's other view's */
        }
        box r = {x < f->x0 ? f->x0 : x, y < f->y0 ? f->y0 : y, x + dim > f->x1 ? f->x1 : x + dim,
                 y + dim > f->y1 ? f->y1 : y + dim};  /* the view's rows (the split: its half; VS: its quarter) */
        if (r.x0 >= r.x1 || r.y0 >= r.y1) {
            continue;
        }
        const unsigned tile = e[2] | ((e[3] & 1u) << 8);
        if (!vs && k < 2 && tile == 0x0FDu) {
            for (int yy = r.y0; yy < r.y1; ++yy) {
                memset(&hud_px[yy * SCREEN_WIDTH + r.x0], 1, (size_t)(r.x1 - r.x0));
            }
            continue;
        }
        b[k] = r;
        used[k] = true;
    }
    for (int i = 0; i < 128; ++i) {
        for (int j = i + 1; used[i] && j < 128; ++j) {
            if (used[j] && b[i].x0 <= b[j].x1 && b[j].x0 <= b[i].x1 && b[i].y0 <= b[j].y1 && b[j].y0 <= b[i].y1) {
                parent[race_3d_root(parent, j)] = race_3d_root(parent, i);
            }
        }
    }
    box g[128];
    bool have[128] = {false};
    for (int k = 0; k < 128; ++k) {
        if (!used[k]) {
            continue;
        }
        const int r = race_3d_root(parent, k);
        if (!have[r]) {
            g[r] = b[k];
            have[r] = true;
        } else {
            g[r].x0 = b[k].x0 < g[r].x0 ? b[k].x0 : g[r].x0;
            g[r].y0 = b[k].y0 < g[r].y0 ? b[k].y0 : g[r].y0;
            g[r].x1 = b[k].x1 > g[r].x1 ? b[k].x1 : g[r].x1;
            g[r].y1 = b[k].y1 > g[r].y1 ? b[k].y1 : g[r].y1;
        }
    }
    for (bool merged = true; merged;) {  /* groups whose boxes overlap: one card */
        merged = false;
        for (int i = 0; i < 128; ++i) {
            for (int j = i + 1; have[i] && j < 128; ++j) {
                if (have[j] && g[i].x0 < g[j].x1 && g[j].x0 < g[i].x1 && g[i].y0 < g[j].y1 && g[j].y0 < g[i].y1) {
                    g[i].x0 = g[j].x0 < g[i].x0 ? g[j].x0 : g[i].x0;
                    g[i].y0 = g[j].y0 < g[i].y0 ? g[j].y0 : g[i].y0;
                    g[i].x1 = g[j].x1 > g[i].x1 ? g[j].x1 : g[i].x1;
                    g[i].y1 = g[j].y1 > g[i].y1 ? g[j].y1 : g[i].y1;
                    have[j] = false;
                    merged = true;
                }
            }
        }
    }
    f->cards = 0;
    for (int i = 0; i < 128 && f->cards < RACE_3D_CARDS; ++i) {
        if (!have[i]) {
            continue;
        }
        bool any = false;  /* a group none of whose pixels won (all behind the HUD or others): none */
        for (int y = g[i].y0; y < g[i].y1 && !any; ++y) {
            for (int x = g[i].x0; x < g[i].x1; ++x) {
                const int p = y * SCREEN_WIDTH + x;
                if (g_3d_kind[p] == RACE_3D_PX_OBJECT && !hud_px[p]) {
                    any = true;
                    break;
                }
            }
        }
        if (!any) {
            continue;
        }
        race_3d_card* c = &f->card[f->cards++];
        c->ahead = false;
        c->x0 = (int16_t)g[i].x0;
        c->y0 = (int16_t)g[i].y0;
        c->x1 = (int16_t)g[i].x1;
        c->y1 = (int16_t)g[i].y1;
        c->u = c->x0;
        c->v = c->y0;
        c->z = race_3d_z_at(f, (float)g[i].y1);
        c->from = RACE_3D_CARD_BOX;
        c->owner = RACE_3D_OWNER_NONE;
    }
}

/* ---- Phase 2: each car and roadside object its own card, at its own depth (DECISIONS, "3D mode,
   phase 2"). The race's sprite stream (object_sprites_stream, $82:CBD4) walks the rows from the
   camera out: on each row its track object (the table at $7E:8CB3, an entry a segment), then the
   cars on that row (the race order $1E6A, each car's segment $FAB6); each one's sprites go into the
   sprite table one after the other. So the table (after the minimap's two dots) is those owners'
   sprites in that order. The owners are listed here from the same tables, each with its depth from
   the game's own numbers (its row's scale $38EC, or for a car the ROM table $83:ACEC at its row's
   distance $39EC plus its place in the row); the entries are then cut into consecutive runs, one an
   owner, by where the owners stand on the screen (this camera's own pinhole on the game's numbers,
   and a rival's colours: its record's $FAD1). The 2D picture is not consulted for any of this; the
   chip's sums are not redone (the boxes come from the sprite table it filled). */

#define R3_OWNERS 96
#define R3_ENTRIES 128

typedef struct {
    uint8_t what;   /* R3_OBJECT, R3_PLAYER, R3_RIVAL */
    int8_t pal;     /* a rival's colours (its record's $FAD1, bits 9-11); the player's second
                       picture's; else -1 */
    float z, s;     /* its depth, and pixels a world unit there (152 / z) */
    float cx[4];    /* its places' columns (a group of four poles: four) */
    int ncx;
    float y0;       /* its foot's line */
} r3_owner;
enum { R3_OBJECT, R3_PLAYER, R3_RIVAL };

typedef struct {
    int k;          /* its index in the sprite table */
    int x, y, dim;
    uint8_t pal;
    bool mask;      /* tile $EE: the chip's crest mask */
} r3_entry;

static float race_3d_scale_z(uint16_t h) {
    return RACE_3D_FOCAL * 32768.0f / (float)h;
}

/* The cars on row slot r (between the slots r and r + 2) of the view (g_r3s) whose segment, as the
   stream saw it, is `seg`. One player: the records' copies made before this frame's move ($FAC1 =
   the place word $FAB5, $FAD5 = the side $FABB; race_cars_frame keeps them, and the game has
   already moved the cars for the next picture when the port draws this one). A split view: the
   places themselves, in its copy of the memory taken with it. */
static void race_3d_car_owner(r3_owner* o, int* n, uint16_t r, uint16_t car) {
    const r3_src* S = g_r3s;
    const uint16_t R = (uint16_t)(S->ro + r);  /* the row's slot among $34EC's */
    const bool player_drawn = (m16(S->me_flags) & 0x0001u) == 0u;  /* the view's player's car as itself */
    if (*n >= R3_OWNERS) {
        return;
    }
    const uint16_t place = m16((uint16_t)(S->car_place + car));
    const uint16_t frame = (uint16_t)(((place >> 1) & 0x007Eu) + m16((uint16_t)(0x39ECu + R)));
    if ((frame & 0x8000u) != 0u) {
        return;  /* behind the camera's own place (the stream starts its cars at the player's place in
                    the race order and does not draw it): no index into the table */
    }
    const uint16_t h = bus_rd16(tg3000_rom(0x83ACECu) + frame);
    if (h < 256u) {
        return;
    }
    r3_owner* w = &o[(*n)++];
    w->z = race_3d_scale_z(h);
    w->s = (float)h / 32768.0f;
    w->ncx = 1;
    const float t = (float)(place & 0xFFu) / 256.0f;  /* its place in the row (dsp4's byte) */
    if (car == S->me && player_drawn && S->vs) {
        /* the VS stream's own car: its two heights $33 and its sideways place the record's +2 for
           both rows and the side (so at the view's centre), its colours its record's $FAD1 */
        w->what = R3_PLAYER;
        w->pal = (int8_t)((m16((uint16_t)(0xFAD1u + car)) >> 9) & 7u);
        w->cx[0] = S->cx;
        w->y0 = S->horizon + (float)0x33 * w->s;
    } else if (car == S->me && player_drawn) {
        int8_t up = (int8_t)m8((uint16_t)(S->me_rec + 0x43u));
        w->what = R3_PLAYER;
        /* its colours: 7 (marker, body: + $0F00), 0 (bar, item) and its second picture's
           ($0138 + $1F34; player_car_sprites, player_car_sprites_view2) */
        w->pal = (int8_t)(((0x0138u + m16(0x1F34u)) >> 9) & 7u);
        w->cx[0] = S->cx;
        w->y0 = S->horizon + (float)((int)up + 0x33) * w->s;
        if (m16(S->shadow_flag) == 0u && (m16(S->shadow_at) & 0x8000u) == 0u) {  /* its second picture */
            w->cx[1] = S->cx - (float)(int16_t)m16(S->shadow_x) * (1.0f - t) * w->s;
            w->ncx = 2;
        }
    } else {
        const bool branch = S->branch && (m16((uint16_t)(0xFADEu + car)) & 0x0022u) == 0x0020u;
        const uint16_t xa = (uint16_t)((branch ? 0x356Cu : 0x34ECu) + R);
        const uint16_t ea = (uint16_t)((branch ? 0x376Cu : 0x36ECu) + R);
        const float x0 = (float)(int16_t)m16(xa), x1 = (float)(int16_t)m16((uint16_t)(xa + 2u));
        const float e0 = (float)(int16_t)m16(ea), e1 = (float)(int16_t)m16((uint16_t)(ea + 2u));
        const float side = (float)(int16_t)m16((uint16_t)(S->car_side + car));
        w->what = R3_RIVAL;
        w->pal = (int8_t)((m16((uint16_t)(0xFAD1u + car)) >> 9) & 7u);
        w->cx[0] = S->cx + (side - (x0 + (x1 - x0) * t)) * w->s;
        w->y0 = S->horizon + (e0 + (e1 - e0) * t) * w->s;
    }
}

static void race_3d_row_cars(r3_owner* o, int* n, uint16_t r, uint16_t seg) {
    const r3_src* S = g_r3s;
    for (uint16_t i = 0; i < 40u && *n < R3_OWNERS; i = (uint16_t)(i + 2u)) {
        const uint16_t car = m16((uint16_t)(0x1E6Au + i));
        if (car >= 20u * 0x35u || m16((uint16_t)(S->car_seg + car)) != seg) {
            continue;
        }
        race_3d_car_owner(o, n, r, car);
    }
}

/* Phase 4: the owners of a VS view in its stream's order (vs_sprites, $82:BE18 and its copies): the
   player's place in the race order first (D+$28: its record's +$25 against the cars' $FAB5 at
   $1E70, $1E6E, $1E6C, $1E6A); the cars of the first row; then each row r out from the camera its
   track object (the table at $7E:8CB3 by D+$16, from the record's +$26 x 4, round the track's
   $019A x 4; its kind's handler from the VS table $82:7FFE: $DD69 a group of four places, $DD3B and
   $DCEC one, $DA46 none) and its cars (from D+$28 in the race order while their segment $FAB6 is the
   row's, D+$2C from the record's +$26; both start again at the lap's end). No armed jump, no
   segment end, no branch road. */
static int race_3d_owners_vs(r3_owner* o) {
    const r3_src* S = g_r3s;
    const uint16_t R = S->me_rec, end = m16(S->end_at), nseg = m16(0x019Au);
    int n = 0;
    if (nseg == 0u || end < 2u || end > 0x40u) {
        return 0;
    }
    const uint32_t me = m16((uint16_t)(R + 0x25u)) | (uint32_t)m16((uint16_t)(R + 0x27u)) << 16;
    uint16_t d28 = 8u;
    {
        const uint16_t c70 = m16(0x1E70u);
        const uint32_t p70 = m16((uint16_t)(0xFAB5u + c70)) | (uint32_t)m16((uint16_t)(0xFAB7u + c70)) << 16;
        if (me < p70) {
            for (d28 = 6u; d28 != 0u; d28 = (uint16_t)(d28 - 2u)) {
                const uint16_t c = m16((uint16_t)(0x1E68u + d28));
                const uint32_t p = m16((uint16_t)(0xFAB5u + c)) | (uint32_t)m16((uint16_t)(0xFAB7u + c)) << 16;
                if (me >= p) {
                    break;
                }
            }
        }
    }
    uint16_t d2c = m16((uint16_t)(R + 0x26u));
    uint16_t d16 = (uint16_t)(d2c << 2);
    const uint16_t d18 = (uint16_t)(nseg << 2);
    const uint32_t handlers = tg3000_rom(0x828000u) - 2u;
    uint16_t r = 0u;
    bool objects = false;  /* the stream begins at its cars */
    for (int guard = 0; guard < 64 && n < R3_OWNERS; ++guard) {
        if (objects) {
            const uint16_t x = d16;
            uint16_t a = (uint16_t)(x + 4u);
            if (a >= d18) {
                a = (uint16_t)(a - d18);
            }
            d16 = a;
            const uint16_t w = m16((uint16_t)(0x8CB3u + x));
            const uint16_t h = m16((uint16_t)(0x38ECu + S->ro + r));
            if (w != 0u && h >= 256u) {
                const uint16_t kind2 = (uint16_t)(((w >> 8) & 0x007Fu) << 1);
                /* the table's word is the release's code address: compared as the USA's (code_us) */
                const uint16_t handler = kind2 != 0u ? code_us(0x82, bus_rd16(handlers + kind2)) : 0u;
                if (handler == 0xDD3Bu || handler == 0xDD69u || handler == 0xDCECu) {
                    r3_owner* q = &o[n++];
                    int p = (int)m8((uint16_t)(0x8CB3u + x)) << 4;
                    if (p & 0x0800) {
                        p -= 0x1000;
                    }
                    q->what = R3_OBJECT;
                    q->pal = -1;
                    q->z = race_3d_scale_z(h);
                    q->s = (float)h / 32768.0f;
                    q->y0 = S->horizon + (float)(int16_t)m16((uint16_t)(0x37ECu + S->ro + r));
                    const float road = S->cx - (float)(int16_t)m16((uint16_t)(0x35ECu + S->ro + r));
                    const int places[4] = {p, -p, -p - 0x80, p + 0x80};  /* vs_object_group's four */
                    q->ncx = handler == 0xDD69u ? 4 : 1;
                    for (int i = 0; i < q->ncx; ++i) {
                        q->cx[i] = road + (float)places[i] * q->s;
                    }
                }
            }
        }
        objects = true;
        uint16_t car = m16((uint16_t)(0x1E6Au + d28));
        if (m16((uint16_t)(0xFAB6u + car)) == d2c) {
            for (int c = 0; c < 8; ++c) {
                if ((uint16_t)(r + 2u) == end) {
                    break;
                }
                if (car < 4u * 0x35u && car % 0x35u == 0u) {
                    race_3d_car_owner(o, &n, r, car);
                }
                d28 = (uint16_t)(d28 + 2u);
                car = m16((uint16_t)(0x1E6Au + d28));
                if (m16((uint16_t)(0xFAB6u + car)) != d2c) {
                    break;
                }
            }
        }
        d2c = (uint16_t)(d2c + 1u);
        if (d2c == nseg) {
            d2c = 0u;
            d28 = 0u;
        }
        r = (uint16_t)(r + 2u);
        if (r == end) {
            break;
        }
    }
    return n;
}

/* The owners in the stream's order (its walk, as object_sprites_stream_at, or mode1_view2_sprites
   for the split's bottom view: the segment it starts on is the one the rows were built for ($023E,
   or $02F1); the armed jump and the segment's end move the walk as they move the stream's). */
static int race_3d_owners(r3_owner* o) {
    const r3_src* S = g_r3s;
    const uint16_t end = m16(S->end_at), nseg = m16(0x019Au), seg0 = m16((uint16_t)(S->me_rec + 0x3Eu));
    int n = 0;
    if (nseg == 0u) {
        return 0;
    }
    const uint16_t d18 = (uint16_t)(nseg << 2), d30 = (uint16_t)(m16(S->jump_at) << 2);
    const uint32_t segw = (uint16_t)(m16(0x019Cu) + m16(S->seg_end_at));
    const uint16_t d2e = (uint16_t)((uint16_t)(bus_rd16(0x840000u + segw) + 0x003Fu) << 2);
    const uint16_t d36 = (m16(S->seg_end_flag) & 0x8000u) ? 0u : (uint16_t)(bus_rd16(0x840010u + segw) << 2);
    uint16_t d16 = (uint16_t)(seg0 << 2), d2c = seg0;
    if (end > 2u) {
        race_3d_row_cars(o, &n, 0u, d2c);
    }
    for (uint16_t r = 2u; r < end && r < 0x40u && n < R3_OWNERS; r = (uint16_t)(r + 2u)) {
        const uint16_t R = (uint16_t)(S->ro + r);
        d2c = (uint16_t)(d2c + 1u);
        if (d2c == nseg) {
            d2c = 0u;
        }
        const uint16_t x = d16;
        uint16_t a = (uint16_t)(x + 4u);
        if (a >= d18) {
            a = (uint16_t)(a - d18);
        }
        if (a == d30) {  /* the armed jump */
            d16 = a;
            d2c = (uint16_t)(m16(S->jump_by) + d2c);
            const uint16_t j = m16(S->jump_by);
            a = (uint16_t)((uint16_t)(j << 2) + d16 + ((j >> 14) & 1u));
        }
        if (a == d2e) {  /* the segment's end: its length */
            a = (uint16_t)(a + d36);
            d2c = (uint16_t)((d36 >> 2) + d2c);
        }
        d16 = a;
        const uint16_t w = m16((uint16_t)(0x8CB3u + x));
        const uint16_t h = m16((uint16_t)(0x38ECu + R));
        if (w != 0u && h >= 256u) {
            const uint16_t kind2 = (uint16_t)(((w >> 8) & 0x007Fu) << 1);
            /* the release's code address, compared as the USA's (code_us), as race.c's switch does */
            const uint16_t handler = code_us(0x82, bus_rd16(tg3000_rom(0x8280CEu) + kind2));
            if (handler != 0xEA80u && handler != 0xDA46u && handler != 0x0000u) {  /* none, or no sprite */
                r3_owner* q = &o[n++];
                int p = (int)m8((uint16_t)(0x8CB3u + x)) << 4;
                if (p & 0x0800) {
                    p -= 0x1000;
                }
                q->what = R3_OBJECT;
                q->pal = -1;
                q->z = race_3d_scale_z(h);
                q->s = (float)h / 32768.0f;
                q->y0 = S->horizon + (float)(int16_t)m16((uint16_t)(0x37ECu + R));
                const float road = S->cx - (float)(int16_t)m16((uint16_t)(0x35ECu + R));
                const int places[4] = {p, -p, -p - 0x80, p + 0x80};  /* object_sprite_group's four */
                q->ncx = handler == 0xDB87u ? 4 : 1;
                for (int i = 0; i < q->ncx; ++i) {
                    q->cx[i] = road + (float)places[i] * q->s;
                }
            }
        }
        if ((uint16_t)(r + 2u) != end) {
            race_3d_row_cars(o, &n, r, d2c);
        }
    }
    return n;
}

/* How far an entry lies from where an owner stands (0 inside the room its sprites take; then
   about one per 32 world units outside), and a rival's entries in other colours than its own. */
static float race_3d_cost(const r3_entry* e, const r3_owner* o) {
    static const float room[3][3] = {{64.0f, 320.0f, 128.0f},   /* half width, up, down */
                                     {64.0f, 100.0f, 24.0f},
                                     {56.0f, 96.0f, 12.0f}};
    const float* rm = room[o->what];
    const float ex = (float)e->x + (float)e->dim * 0.5f, ey = (float)e->y + (float)e->dim * 0.5f;
    float near = 1.0e9f;
    for (int i = 0; i < o->ncx; ++i) {
        const float d = fabsf(ex - o->cx[i]);
        near = d < near ? d : near;
    }
    const float dx = near > rm[0] * o->s ? near - rm[0] * o->s : 0.0f;
    const float top = o->y0 - rm[1] * o->s, bottom = o->y0 + rm[2] * o->s;
    const float dy = ey < top ? top - ey : (ey > bottom ? ey - bottom : 0.0f);
    const float unit = 32.0f * o->s > 2.0f ? 32.0f * o->s : 2.0f;
    /* inside the room, the nearer place still wins (a twentieth as much) */
    float c = (dx + dy + 0.05f * near) / unit;
    if (!e->mask && ((o->what == R3_RIVAL && e->pal != (uint8_t)o->pal)
                     || (o->what == R3_PLAYER && e->pal != 0u && e->pal != 7u && e->pal != (uint8_t)o->pal))) {
        c += 3.0f;  /* not its colours */
    }
    return c;
}

/* One entry's colour number at (px, row) of its box (0: see-through), as race_obj_line reads it. */
static uint8_t race_3d_texel(const race_pieces* rp, const race_view* v, const uint8_t* b, int dim, int px, int row) {
    const unsigned tile = b[2] | ((b[3] & 1u) << 8);
    const bool hf = (b[3] & 0x40u) != 0u, vf = (b[3] & 0x80u) != 0u;
    const int ry = vf ? dim - 1 - row : row, rx = hf ? dim - 1 - px : px;
    const unsigned t = (tile & 0x100u) | ((tile + (unsigned)(rx >> 3)) & 0x0Fu) | ((tile + ((unsigned)(ry >> 3) << 4)) & 0xF0u);
    const unsigned w0 = ((t & 0x100u) ? v->obj_second : 0x0000u) + (t & 0xFFu) * 16u + (unsigned)(ry & 7);
    const unsigned w1 = w0 + 8u;
    if (!rp->obj_have[w0] || !rp->obj_have[w1]) {
        return 0u;
    }
    const uint8_t* g = rp->obj_gfx;
    const int bit = 7 - (rx & 7);
    return (uint8_t)(((g[2u * w0] >> bit) & 1u) | (((g[2u * w0 + 1u] >> bit) & 1u) << 1)
                     | (((g[2u * w1] >> bit) & 1u) << 2) | (((g[2u * w1 + 1u] >> bit) & 1u) << 3));
}

/* The cards from the owners: false (and no card) when the table gives no owner or no entry. */
static bool race_3d_cards_owned(race_3d_view* f, const uint8_t* oam, uint8_t* hud_px) {
    /* scratch of one picture: presentation only, outside the saved state */
    static r3_owner o[R3_OWNERS] PORT_UNSAVED;
    static r3_entry e[R3_ENTRIES] PORT_UNSAVED;
    static float best[R3_ENTRIES][R3_OWNERS] PORT_UNSAVED;
    static uint8_t back[R3_ENTRIES][R3_OWNERS] PORT_UNSAVED;
    static uint8_t shown[SCREEN_HEIGHT][R3_ENTRIES] PORT_UNSAVED;  /* the first 32 entries on each line */
    static uint8_t taken[SCREEN_HEIGHT * SCREEN_WIDTH] PORT_UNSAVED;
    const race_view* v = &g_hd_views[g_r3s->hv];
    const race_pieces* rp = g_hd_rp;
    const bool vs = g_r3s->vs;
    const int m = vs ? race_3d_owners_vs(o) : race_3d_owners(o);
    f->owners = m;
    /* the entries on screen, the minimap's dots aside (the HUD's) */
    int n = 0;
    for (int k = 0; k < 128; ++k) {
        const uint8_t* b = &oam[k * 4];
        const uint8_t hi = (uint8_t)((oam[0x200 + (k >> 2)] >> ((k & 3) * 2)) & 3u);
        const int dim = (hi & 2u) ? 16 : 8;
        int x = b[0] | ((hi & 1u) << 8);
        if (x >= 256) {
            x -= 512;
        }
        const int y = b[1];
        if (y >= 224 || x + dim <= 0 || y + dim <= f->y0 || y >= f->y1) {
            continue;  /* off the screen, or (the split) off this view's rows, where it never shows */
        }
        if (vs && (f->x0 == 0) != race_3d_vs_left(x)) {
            continue;  /* the pair's other view's */
        }
        const unsigned tile = b[2] | ((b[3] & 1u) << 8);
        if (!vs && k < 2 && tile == 0x0FDu) {
            const int x0 = x < 0 ? 0 : x, x1 = x + dim > SCREEN_WIDTH ? SCREEN_WIDTH : x + dim;
            for (int yy = y < f->y0 ? f->y0 : y; yy < y + dim && yy < f->y1; ++yy) {
                memset(&hud_px[yy * SCREEN_WIDTH + x0], 1, (size_t)(x1 - x0));
            }
            continue;
        }
        r3_entry* q = &e[n++];
        q->k = k;
        q->x = x;
        q->y = y;
        q->dim = dim;
        q->pal = (uint8_t)((b[3] >> 1) & 7u);
        q->mask = tile == 0x0EEu;
    }
    if (m == 0 || n == 0) {
        return false;
    }
    /* each entry to an owner, the owners in order: the cheapest such cut */
    for (int i = 0; i < m; ++i) {
        best[0][i] = race_3d_cost(&e[0], &o[i]);
    }
    for (int k = 1; k < n; ++k) {
        float run = 1.0e30f;
        int arg = 0;
        for (int i = 0; i < m; ++i) {
            if (best[k - 1][i] < run) {
                run = best[k - 1][i];
                arg = i;
            }
            best[k][i] = run + race_3d_cost(&e[k], &o[i]);
            back[k][i] = (uint8_t)arg;
        }
    }
    int owner_of[R3_ENTRIES];
    {
        int i = 0;
        for (int q = 1; q < m; ++q) {
            if (best[n - 1][q] < best[n - 1][i]) {
                i = q;
            }
        }
        for (int k = n - 1; k >= 0; --k) {
            owner_of[k] = i;
            i = back[k][i];
        }
    }
    /* which entries show on each line: the first 32 there (race_obj_line) */
    memset(shown, 0, sizeof shown);
    for (int y = f->y0; y < f->y1; ++y) {
        int count = 0;
        for (int k = 0; k < 128 && count < 32; ++k) {
            const uint8_t* b = &oam[k * 4];
            const uint8_t hi = (uint8_t)((oam[0x200 + (k >> 2)] >> ((k & 3) * 2)) & 3u);
            const int dim = (hi & 2u) ? 16 : 8;
            int x = b[0] | ((hi & 1u) << 8);
            if (x >= 256) {
                x -= 512;
            }
            if (((y - b[1]) & 0xFF) >= dim || x + dim <= 0) {
                continue;
            }
            shown[y][k] = 1u;
            ++count;
        }
    }
    /* each owner's entries, in pieces whose boxes touch: a card each */
    int ax = g_3d_atlas_x, ay = g_3d_atlas_y, shelf = g_3d_atlas_shelf;  /* the atlas's next place (a
                                                          see-through texel around each; shared by the views) */
    f->cards = 0;
    for (int k0 = 0; k0 < n;) {
        int k1 = k0;
        while (k1 < n && owner_of[k1] == owner_of[k0]) {
            ++k1;
        }
        const r3_owner* w = &o[owner_of[k0]];
        int parent[R3_ENTRIES];
        for (int k = k0; k < k1; ++k) {
            parent[k] = k;
        }
        for (int i = k0; i < k1; ++i) {
            for (int j = i + 1; j < k1; ++j) {
                if (e[i].x <= e[j].x + e[j].dim && e[j].x <= e[i].x + e[i].dim && e[i].y <= e[j].y + e[j].dim
                    && e[j].y <= e[i].y + e[i].dim) {
                    parent[race_3d_root(parent, j)] = race_3d_root(parent, i);
                }
            }
        }
        /* a car's whole box against where the tables put it (an object: each piece against its
           nearest place) */
        int bx0 = 9999, bx1 = -9999, by1 = -9999;
        for (int k = k0; k < k1; ++k) {
            bx0 = e[k].x < bx0 ? e[k].x : bx0;
            bx1 = e[k].x + e[k].dim > bx1 ? e[k].x + e[k].dim : bx1;
            by1 = e[k].y + e[k].dim > by1 ? e[k].y + e[k].dim : by1;
        }
        bool car_ok = true;
        if (w->what != R3_OBJECT) {
            const float mid = (float)(bx0 + bx1) * 0.5f;
            const float slack_x = (w->what == R3_PLAYER ? 96.0f : 40.0f) * w->s + 8.0f;
            const float slack_y = 24.0f * w->s + 6.0f;
            car_ok = fabsf(mid - w->cx[0]) <= slack_x && fabsf((float)by1 - w->y0) <= slack_y;
        }
        for (int root = k0; root < k1; ++root) {
            if (race_3d_root(parent, root) != root || f->cards >= RACE_3D_CARDS) {
                continue;
            }
            int x0 = 9999, y0 = 9999, x1 = -9999, y1 = -9999;
            for (int k = k0; k < k1; ++k) {
                if (race_3d_root(parent, k) == root) {
                    x0 = e[k].x < x0 ? e[k].x : x0;
                    y0 = e[k].y < y0 ? e[k].y : y0;
                    x1 = e[k].x + e[k].dim > x1 ? e[k].x + e[k].dim : x1;
                    y1 = e[k].y + e[k].dim > y1 ? e[k].y + e[k].dim : y1;
                }
            }
            x0 = x0 < f->x0 ? f->x0 : x0;
            x1 = x1 > f->x1 ? f->x1 : x1;
            y0 = y0 < f->y0 ? f->y0 : y0;
            y1 = y1 > f->y1 ? f->y1 : y1;
            if (x0 >= x1 || y0 >= y1) {
                continue;
            }
            bool ok = car_ok;
            if (w->what == R3_OBJECT) {
                const float mid = (float)(x0 + x1) * 0.5f;
                float d = 1.0e9f;
                for (int i = 0; i < w->ncx; ++i) {
                    const float dd = fabsf(mid - w->cx[i]);
                    d = dd < d ? dd : d;
                }
                ok = d <= 96.0f * w->s + 8.0f;
            }
            const int cw = x1 - x0, ch = y1 - y0;
            race_3d_card* c = &f->card[f->cards];
            c->ahead = false;
            c->x0 = (int16_t)x0;
            c->y0 = (int16_t)y0;
            c->x1 = (int16_t)x1;
            c->y1 = (int16_t)y1;
            c->z = ok ? w->z : race_3d_z_at(f, (float)y1);
            c->owner = w->what == R3_OBJECT ? RACE_3D_OWNER_OBJECT : RACE_3D_OWNER_CAR;
            if (ax + cw > SCREEN_WIDTH - 1) {
                ax = 1;
                ay += shelf;
                shelf = 0;
            }
            if (ay + ch > RACE_3D_ATLAS_ROWS - 1 || cw > SCREEN_WIDTH - 2) {  /* no room: cut from the objects layer */
                c->u = c->x0;
                c->v = c->y0;
                c->from = RACE_3D_CARD_BOX;
                ++f->cards;
                continue;
            }
            /* its own picture: its entries alone, the first opaque one winning, as the 2D picture
               draws them (the first 32 on a line, the background's priority where it is on screen) */
            uint32_t* dst = &g_3d_layers[(size_t)(RACE_3D_ATLAS_ROW + ay) * SCREEN_WIDTH + ax];
            for (int yy = 0; yy < ch; ++yy) {
                memset(&dst[yy * SCREEN_WIDTH], 0, (size_t)cw * sizeof(uint32_t));
                memset(&taken[yy * SCREEN_WIDTH], 0, (size_t)cw);
            }
            bool any = false;
            for (int k = k0; k < k1; ++k) {
                if (race_3d_root(parent, k) != root) {
                    continue;
                }
                const uint8_t* b = &oam[e[k].k * 4];
                const unsigned pal = (b[3] >> 1) & 7u;
                const uint8_t prio = (uint8_t)((b[3] >> 4) & 3u);
                for (int row = 0; row < e[k].dim; ++row) {
                    const int sy = e[k].y + row;
                    if (sy < y0 || sy >= y1 || !shown[sy][e[k].k]) {
                        continue;
                    }
                    for (int px = 0; px < e[k].dim; ++px) {
                        const int sx = e[k].x + px;
                        if (sx < x0 || sx >= x1) {
                            continue;
                        }
                        uint8_t* tk = &taken[(sy - y0) * SCREEN_WIDTH + (sx - x0)];
                        if (*tk) {
                            continue;
                        }
                        const uint8_t cn = race_3d_texel(rp, v, b, e[k].dim, px, row);
                        if (cn == 0u) {
                            continue;
                        }
                        *tk = 1u;
                        const int i = sy * SCREEN_WIDTH + sx;
                        const int bp = g_3d_bp[i];
                        if (hud_px[i] || !(prio == 3u || (prio == 2u && bp < 1) || (prio <= 1u && bp < 0))) {
                            continue;  /* the background wins there (or the minimap's dot) */
                        }
                        const uint8_t index = (uint8_t)(0x80u + pal * 16u + cn);
                        const unsigned ck = (unsigned)(index - 0x71u) * 2u;
                        if (!(v->vs_high && index >= 0xC1u)  /* (the VS race's $C1-$FF: vs_race_reset's rows) */
                            && (index >= 0xF1u ? v->car_colours == NULL
                                               : (v->colours_n != 0u && ck + 2u > v->colours_n))) {
                            continue;  /* a colour race_obj_colour would stop on: none */
                        }
                        dst[(sy - y0) * SCREEN_WIDTH + (sx - x0)] =
                            race_hd_bright(race_obj_colour(v, index), g_hd_bright) | 0xFF000000u;
                        any = true;
                    }
                }
            }
            if (!any) {
                continue;
            }
            c->u = (int16_t)ax;
            c->v = (int16_t)(RACE_3D_ATLAS_ROW + ay);
            c->from = ok ? RACE_3D_CARD_OWN : RACE_3D_CARD_OWN_BOX;
            ++f->cards;
            ax += cw + 1;  /* a texel apart */
            shelf = ch + 1 > shelf ? ch + 1 : shelf;
        }
        k0 = k1;
    }
    g_3d_atlas_x = ax;
    g_3d_atlas_y = ay;
    g_3d_atlas_shelf = shelf;
    return true;
}

/* ---- The cards from the race's own sprite stream (race_tap.h; DECISIONS, "3D: the flick found and
   the road further"): every car and roadside object exactly as the game sent it, each with its own
   scale, so its own depth; whole, also where the 2D picture had no room for it on a line, a crest
   cut it or the screen's side did (the 3D scene has its own hills and sides). ---- */

static race_3d_ahead_check g_r3_ahead PORT_UNSAVED;

/* An object colour of the view, lit; false for one race_obj_colour would stop on. */
static bool race_3d_dot_colour(const race_view* rv, uint8_t index, uint32_t* argb) {
    const unsigned ck = (unsigned)(index - 0x71u) * 2u;
    if (!(rv->vs_high && index >= 0xC1u)
        && (index >= 0xF1u ? rv->car_colours == NULL : (rv->colours_n != 0u && ck + 2u > rv->colours_n))) {
        return false;
    }
    *argb = race_hd_bright(race_obj_colour(rv, index), g_hd_bright) | 0xFF000000u;
    return true;
}

/* A see-through texel around each card's picture in the atlas; false when there is no room. */
static bool race_3d_atlas_room(int cw, int ch, int* u, int* v) {
    if (cw > SCREEN_WIDTH - 2) {
        return false;
    }
    if (g_3d_atlas_x + cw > SCREEN_WIDTH - 1) {
        g_3d_atlas_x = 1;
        g_3d_atlas_y += g_3d_atlas_shelf;
        g_3d_atlas_shelf = 0;
    }
    if (g_3d_atlas_y + ch > RACE_3D_ATLAS_ROWS - 1) {
        return false;
    }
    *u = g_3d_atlas_x;
    *v = RACE_3D_ATLAS_ROW + g_3d_atlas_y;
    g_3d_atlas_x += cw + 1;
    g_3d_atlas_shelf = ch + 1 > g_3d_atlas_shelf ? ch + 1 : g_3d_atlas_shelf;
    return true;
}

/* The n parts `at` (the first opaque one winning, as the game's list has them) as one card at depth z:
   false when nothing of it shows or the atlas is full. */
static bool race_3d_parts_card(race_3d_view* f, const race_tap_part* const* at, int n, float z, uint8_t owner) {
    if (n == 0 || f->cards >= RACE_3D_CARDS) {
        return false;
    }
    int x0 = 32767, y0 = 32767, x1 = -32768, y1 = -32768;
    for (int i = 0; i < n; ++i) {
        x0 = at[i]->x < x0 ? at[i]->x : x0;
        y0 = at[i]->y < y0 ? at[i]->y : y0;
        x1 = at[i]->x + at[i]->size > x1 ? at[i]->x + at[i]->size : x1;
        y1 = at[i]->y + at[i]->size > y1 ? at[i]->y + at[i]->size : y1;
    }
    const int cw = x1 - x0, ch = y1 - y0;
    int u = 0, v = 0;
    const int ax = g_3d_atlas_x, ay = g_3d_atlas_y, shelf = g_3d_atlas_shelf;
    if (!race_3d_atlas_room(cw, ch, &u, &v)) {
        return false;
    }
    const race_view* rv = &g_hd_views[g_r3s->hv];
    bool any = false;
    for (int i = n - 1; i >= 0; --i) {  /* the last first: an earlier part covers it */
        const uint8_t b[4] = {0u, 0u, (uint8_t)at[i]->word, (uint8_t)(at[i]->word >> 8)};
        const unsigned pal = (b[3] >> 1) & 7u;
        const int dim = at[i]->size;
        for (int row = 0; row < dim; ++row) {
            uint32_t* dst = &g_3d_layers[(size_t)(v + at[i]->y - y0 + row) * SCREEN_WIDTH + u + at[i]->x - x0];
            for (int px = 0; px < dim; ++px) {
                const uint8_t cn = race_3d_texel(g_hd_rp, rv, b, dim, px, row);
                if (cn == 0u) {
                    continue;
                }
                any |= race_3d_dot_colour(rv, (uint8_t)(0x80u + pal * 16u + cn), &dst[px]);
            }
        }
    }
    if (!any) {
        g_3d_atlas_x = ax;
        g_3d_atlas_y = ay;
        g_3d_atlas_shelf = shelf;
        return false;
    }
    race_3d_card* c = &f->card[f->cards++];
    c->ahead = false;
    c->x0 = (int16_t)x0;
    c->y0 = (int16_t)y0;
    c->x1 = (int16_t)x1;
    c->y1 = (int16_t)y1;
    c->u = (int16_t)u;
    c->v = (int16_t)v;
    c->z = z;
    c->from = RACE_3D_CARD_OWN;
    c->owner = owner;
    return true;
}

/* The minimap's two dots (the first two entries, tile $FD): the HUD's, not cards. */
static void race_3d_minimap_dots(const race_3d_view* f, const uint8_t* oam, uint8_t* hud_px) {
    for (int k = 0; k < 2; ++k) {
        const uint8_t* b = &oam[k * 4];
        const uint8_t hi = (uint8_t)((oam[0x200] >> (k * 2)) & 3u);
        const int dim = (hi & 2u) ? 16 : 8;
        const int x = (b[0] | ((hi & 1u) << 8)) >= 256 ? b[0] - 256 : b[0];
        if ((b[2] | ((b[3] & 1u) << 8)) != 0x0FDu) {
            continue;
        }
        const int x0 = x < 0 ? 0 : x, x1 = x + dim > SCREEN_WIDTH ? SCREEN_WIDTH : x + dim;
        for (int y = b[1] < f->y0 ? f->y0 : b[1]; x0 < x1 && y < b[1] + dim && y < f->y1; ++y) {
            memset(&hud_px[y * SCREEN_WIDTH + x0], 1, (size_t)(x1 - x0));
        }
    }
}

/* False when no stream noted matches the sprites shown (just after a state load). */
static bool race_3d_cards_tapped(race_3d_view* f, const uint8_t* oam, uint8_t* hud_px) {
    const race_tap_stream* s = race_tap_find((int)f->cx, (int)f->horizon, oam);
    if (s == NULL) {
        ++g_r3_ahead.no_stream;
        return false;
    }
    if (!g_r3s->vs) {
        race_3d_minimap_dots(f, oam, hud_px);
    }
    f->cards = 0;
    f->owners = 0;
    for (int i = 0; i < s->objects;) {
        /* the headers one after the other at one scale: a car's layers, or an object's places */
        int j = i + 1;
        while (j < s->objects && s->object[j].car == s->object[i].car && s->object[j].h == s->object[i].h) {
            ++j;
        }
        const race_tap_object* o = &s->object[i];
        const race_tap_part* at[RACE_TAP_PARTS];
        int n = 0;
        for (int k = i; k < j; ++k) {
            for (int p = 0; p < s->object[k].parts; ++p) {
                const race_tap_part* q = &s->part[s->object[k].first + p];
                /* (a car's width of room past the view's sides: the cameras behind see more) */
                if (q->x + q->size > f->x0 - 96 && q->x < f->x1 + 96 && q->y < SCREEN_HEIGHT + 64 && q->y > -160) {
                    at[n++] = q;
                }
            }
        }
        i = j;
        if (o->h < 256u || n == 0) {
            continue;
        }
        ++f->owners;
        /* the pieces whose boxes touch: a card each */
        static int parent[RACE_TAP_PARTS] PORT_UNSAVED;
        for (int k = 0; k < n; ++k) {
            parent[k] = k;
        }
        for (int a = 0; a < n; ++a) {
            for (int b = a + 1; b < n; ++b) {
                if (at[a]->x <= at[b]->x + at[b]->size && at[b]->x <= at[a]->x + at[a]->size
                    && at[a]->y <= at[b]->y + at[b]->size && at[b]->y <= at[a]->y + at[a]->size) {
                    parent[race_3d_root(parent, b)] = race_3d_root(parent, a);
                }
            }
        }
        for (int root = 0; root < n; ++root) {
            if (race_3d_root(parent, root) != root) {
                continue;
            }
            const race_tap_part* piece[RACE_TAP_PARTS];
            int m = 0;
            for (int k = 0; k < n; ++k) {
                if (race_3d_root(parent, k) == root) {
                    piece[m++] = at[k];
                }
            }
            (void)race_3d_parts_card(f, piece, m, race_3d_scale_z(o->h),
                                     o->car ? RACE_3D_OWNER_CAR : RACE_3D_OWNER_OBJECT);
        }
    }
    return true;
}

/* A row's four colours from their source (8 bytes, the lowest address first): road 1's in bank
   $90 by $3CEC + t, road 2's in bank $90 or $7E by the sign of $3FEE + t (road_rows_project's and
   road_rows_project2's copies; the split's bottom view: $426C, $456E), lit. */
static void race_3d_pointer_colours(uint16_t p, bool rom_only, uint32_t out[4]) {
    const uint16_t s = (uint16_t)(p - 7u);
    const bool rom = rom_only || (p & 0x8000u) != 0u;
    for (unsigned c = 0; c < 4u; ++c) {
        const uint16_t a = (uint16_t)(s + 2u * c);
        const uint16_t bgr = rom ? bus_rd16(0x900000u + a) : m16(a);
        out[c] = race_hd_bright(convert_color(bgr), g_hd_bright);
    }
}

static void race_3d_source_colours(uint16_t at, bool rom_only, uint32_t out[4]) {
    race_3d_pointer_colours(m16(at), rom_only, out);
}

/* The sources of the one-player race and of the split race's two views (r3_src above). */
static const r3_src k_r3_one = {
    NULL, 0, 0x0000u, 0x3AECu, 0x0190u, 0x01E4u, RACE_3D_HORIZON, -165, 4, RACE_TABLE_ROWS_END,
    0x0000u, 0x0200u, 0x0244u, 0x021Au, 0x1F18u, 0x1F1Cu, 0x1EDEu, 0x1EE0u, 0x1E5Eu, 0x1E66u,
    0xFAC1u, 0xFAC2u, 0xFAD5u, true, RACE_3D_CX, 0, SCREEN_WIDTH, 0, false,
};
/* mode1_road_project_view1 / _view2 ($83:D1C1, $83:CD70): the rows $34EC / $352C, the tables
   $3AEC / $406C, the records $0200 / $02B3, D+$90 / D+$92, D+$E4 / D+$E6, the view top $FFCB and
   the band start $6C / $DC (header words 3 and 5: the camera's own line 108 / 220, so the centre
   line 57 / 169, as the streams' centre y $39 / $A9); mode1_view1_sprites (object_sprites_stream_at)
   and mode1_view2_sprites ($82:D2CC): player 2's car $35, its flags $02F7, its second picture
   $02CD / $1F1A / $1F1E, the jump and segment words $1EE2 / $1EE4 / $1E62 / $1E68, every rival on
   road 1's rows. */
static const r3_src k_r3_top = {
    NULL, 0, 0x0000u, 0x3AECu, 0x0190u, 0x01E4u, 57.0f, -53, 4, 108,
    0x0000u, 0x0200u, 0x0244u, 0x021Au, 0x1F18u, 0x1F1Cu, 0x1EDEu, 0x1EE0u, 0x1E5Eu, 0x1E66u,
    0xFAB5u, 0xFAB6u, 0xFABBu, true, RACE_3D_CX, 0, SCREEN_WIDTH, 0, false,
};
static const r3_src k_r3_bottom = {
    NULL, 1, 0x0040u, 0x406Cu, 0x0192u, 0x01E6u, RACE_3D_HORIZON, -53, 116, RACE_TABLE_ROWS_END,
    0x0035u, 0x02B3u, 0x02F7u, 0x02CDu, 0x1F1Au, 0x1F1Eu, 0x1EE2u, 0x1EE4u, 0x1E62u, 0x1E68u,
    0xFAB5u, 0xFAB6u, 0xFABBu, false, RACE_3D_CX, 0, SCREEN_WIDTH, 0, false,
};
/* Phase 4, the VS race's four views (docs/DECISIONS.md, "3D mode, phase 4"), in its own order
   (players 1, 2, 3, 4): vs_road_rows' copies (their records $0200 / $02B3 / $0262 / $0315 and row
   tables $3AEC / $406C / $3DEC / $436C) and vs_road_project's passes (the rows at $34EC + $00 / $40 /
   $80 / $C0, the counts D+$90 / $92 / $94 / $96; the header words 3 and 5 $FFCB and $6C / $DC: the
   centre line 57 for the top pair, 169 for the bottom; word 8 $01C4 / $013C: the road picture's centre
   column 511.5 at 512 - 452 = 60 for the left views, 512 - 316 = 196 for the right ones, as the
   sprite streams' centre x $3C / $C4), vs_sprites' (its cars 0 / $35 / $6A / $9F, the flags +$44).
   The top pair is drawn by the NMI's sprite table and bands (race_view 0), the bottom pair by the
   split's (race_view 1); the left views are BG1 (road picture 0), the right ones BG2 (picture 1).
   No second picture, no jump or segment words, no Infra-Red word (unused: `vs`). */
static const r3_src k_r3_vs[4] = {
    {NULL, 0, 0x0000u, 0x3AECu, 0x0190u, 0x0000u, 57.0f, -53, 4, 108,
     0x0000u, 0x0200u, 0x0244u, 0, 0, 0, 0, 0, 0, 0, 0xFAB5u, 0xFAB6u, 0xFABBu, false, 60.0f, 0, 120, 0, true},
    {NULL, 0, 0x0040u, 0x406Cu, 0x0192u, 0x0000u, 57.0f, -53, 4, 108,
     0x0035u, 0x02B3u, 0x02F7u, 0, 0, 0, 0, 0, 0, 0, 0xFAB5u, 0xFAB6u, 0xFABBu, false, 196.0f, 136, SCREEN_WIDTH, 1, true},
    {NULL, 1, 0x0080u, 0x3DECu, 0x0194u, 0x0000u, RACE_3D_HORIZON, -53, 116, RACE_TABLE_ROWS_END,
     0x006Au, 0x0262u, 0x02A6u, 0, 0, 0, 0, 0, 0, 0, 0xFAB5u, 0xFAB6u, 0xFABBu, false, 60.0f, 0, 120, 0, true},
    {NULL, 1, 0x00C0u, 0x436Cu, 0x0196u, 0x0000u, RACE_3D_HORIZON, -53, 116, RACE_TABLE_ROWS_END,
     0x009Fu, 0x0315u, 0x0359u, 0, 0, 0, 0, 0, 0, 0, 0xFAB5u, 0xFAB6u, 0xFABBu, false, 196.0f, 136, SCREEN_WIDTH, 1, true},
};

/* A split view's copy still holds the rows the live memory has for it (its six columns of road 1
   and of road 2, $40 bytes each from $34EC + its first slot): the view was not drawn again since. */
static bool race_3d_snap_current(int view, uint16_t ro, bool vs) {
    /* (the VS race: road 2's columns are players 3 and 4's rows; only the view's own $40 bytes) */
    for (unsigned c = 0; c < 6u; ++c) {
        for (unsigned half = 0; half < (vs ? 1u : 2u); ++half) {
            const uint16_t at = (uint16_t)(0x34ECu + ro + 0x100u * c + 0x80u * half);
            if (memcmp(&g_3d_snap[view][at], &g_ram[at], 0x40u) != 0) {
                return false;
            }
        }
    }
    return true;
}

/* ---- The road past the game's rows (DECISIONS, "3D: the flick found and the road further") ----

   The game builds its road 32 rows ahead in a ring of tables (road_rows_build, $82:DFAD; player 2's
   mode1_road_rows_view2, $82:E503; vs_road_rows, $85:BF78) and draws 27 or 28 of them. The rows
   after those come from the same track data, so they are worked out here the same way, carrying the
   builder's own state on (the height it keeps every fourth row, the armed jump, the segment, the
   last event's edges) in plain variables: everything is read (m16, the ROM), nothing is written to
   the game's memory and none of its functions is called. A few steps later the game builds these
   very rows: r3_ahead_compare checks every word of them against its tables. */
typedef struct {
    uint16_t curve, slope;       /* $3AEC, $3B6C */
    uint16_t width, colour1;     /* $3BEC, $3CEC */
    uint16_t flags;              /* $3D6C: bit 15 a road edge sent after the row (road_edge_send) */
    uint16_t x2, e2;             /* $3DEC, $3E6C: the second road's place and height from the first's */
    uint16_t l2, r2;             /* $3C6C, $3F6C: its edges */
    uint16_t colour2;            /* $3FEC */
} r3_track_row;
#define R3_TRACK_ROWS 64         /* from the row the view stands on; the first 32 are the game's */
static r3_track_row g_r3_track[R3_TRACK_ROWS] PORT_UNSAVED;
static int g_r3_track_n PORT_UNSAVED;
static uint16_t g_r3_track_at[R3_TRACK_ROWS] PORT_UNSAVED;  /* each row's place in the lap */

static uint16_t r3_twelve_bits(uint8_t b) {  /* the top of a signed 12-bit value */
    const uint16_t a = (uint16_t)(b << 4);
    return (a & 0x0800u) ? (uint16_t)(a | 0xF000u) : a;
}

static void r3_track_rows(uint16_t x0) {
    const r3_src* S = g_r3s;
    r3_track_row* T = g_r3_track;
    for (int k = 0; k < 32; ++k) {
        const uint16_t t = (uint16_t)(S->tab + ((x0 + 2 * k) & 0x3E));
        memset(&T[k], 0, sizeof T[k]);
        T[k].curve = m16(t);
        T[k].slope = m16((uint16_t)(t + 0x080u));
        T[k].width = m16((uint16_t)(t + 0x100u));
        T[k].colour1 = m16((uint16_t)(t + 0x200u));
        if (!S->vs) {
            T[k].l2 = m16((uint16_t)(t + 0x180u));
            T[k].flags = m16((uint16_t)(t + 0x280u));
            T[k].x2 = m16((uint16_t)(t + 0x300u));
            T[k].e2 = m16((uint16_t)(t + 0x380u));
            T[k].r2 = m16((uint16_t)(t + 0x480u));
            T[k].colour2 = m16((uint16_t)(t + 0x500u));
        }
    }
    g_r3_track_n = 32;
    /* the builder's state (player 1's, or the second player's; a VS view: its height word only) */
    const bool second = !S->vs && S->ro != 0u;
    static const uint16_t vs_height[4] = {0x1E1Eu, 0x1E20u, 0x1E22u, 0x1E24u};
    uint16_t height = m16(S->vs ? vs_height[(S->ro >> 6) & 3u] : second ? 0x1E20u : 0x1E1Eu);
    const uint16_t lap = m16(0x019Au), entries = m16(0x0198u);  /* (entries: D+$98) */
    uint16_t row = (uint16_t)(m16((uint16_t)(S->me_rec + 0x3Eu)) + 0x20u);
    uint16_t jump = 0x7FFFu, jump_by = 0u, segment_flag = 0u, cursor = 0u, pattern = 0u, left = 0u, right = 0u;
    if (!S->vs) {
        row = (uint16_t)(row + m16(second ? 0x1EE8u : 0x1EE6u));
        jump = m16(S->jump_at);
        jump_by = m16(S->jump_by);
        segment_flag = m16(S->seg_end_flag);
        cursor = m16(second ? 0x01A6u : 0x01A2u);  /* D+$A6, D+$A2 */
        pattern = m16(second ? 0x1F0Cu : 0x1F0Au);
        left = m16(second ? 0x1F12u : 0x1F0Eu);
        right = m16(second ? 0x1F14u : 0x1F10u);
    }
    if (lap == 0u) {
        return;
    }
    if (row >= lap) {
        row = (uint16_t)(row - lap);
    }
    for (int k = 0; k < 32; ++k) {
        g_r3_track_at[k] = (uint16_t)((row + lap - (32u - (unsigned)k) % lap) % lap);
    }
    for (int k = 32; k < R3_TRACK_ROWS; ++k) {
        r3_track_row* q = &T[k];
        memset(q, 0, sizeof *q);
        if (!S->vs && row >= jump) {  /* the armed jump: the rows past it */
            row = (uint16_t)(row + jump_by);
            jump = 0x7FFFu;
        }
        if (row >= 0x1000u) {
            return;  /* no track is that long: a jump not understood */
        }
        const uint16_t at = row;
        const uint16_t y = (uint16_t)((at << 1) & 0x3Eu), half = (uint16_t)(at & 0x3Eu);
        if (y != ((x0 + 2 * k) & 0x3E)) {
            return;  /* the ring's next place is not this row's */
        }
        const uint32_t entry = 0x840000u + (uint16_t)((uint16_t)(((uint16_t)(at << 2) >> 8) * 10u) + entries);
        q->curve = bus_rd16(0x850000u + (uint16_t)(half + bus_rd16(entry)));
        const uint16_t h = bus_rd16(0x850000u + (uint16_t)(half + bus_rd16(entry + 2u)));
        q->slope = (uint16_t)(h - height);
        if ((y & 6u) == 6u) {
            height = h;
        }
        const uint16_t c = (uint16_t)(((y & 2u) ? (half | 1u) : half) << 1);
        q->colour1 = m16((uint16_t)(0x5391u + ((c & 0x40u) ? (uint16_t)((c & 0x3Fu) + bus_rd16(entry + 8u))
                                                           : (uint16_t)(c + bus_rd16(entry + 6u)))));
        uint16_t list = bus_rd16(entry + 4u);  /* (value, limit) pairs: the first whose limit reaches the row */
        int pairs = 0;
        while (pairs < 64 && bus_rd16(0x850000u + (uint16_t)(list + 2u)) < y) {
            list = (uint16_t)(list + 4u);
            ++pairs;
        }
        if (pairs == 64) {
            return;
        }
        q->width = bus_rd16(0x850000u + list);
        if (!S->vs) {
            uint32_t seg = 0x840000u + (uint16_t)(m16(0x019Cu) + cursor);
            bool in = false;
            uint16_t into = 0u;
            if (row < bus_rd16(seg)) {
                if ((uint16_t)(row + 1u) == jump && (segment_flag & 0x8000u) != 0u) {
                    q->flags = 0x8002u;
                }
                q->colour2 = (uint16_t)(((row & 7u) << 3) + pattern);
            } else {
                in = true;
                into = (uint16_t)(row - bus_rd16(seg));
                for (int guard = 0; in && into >= 0x40u; ++guard) {  /* past the segment's end: the next one */
                    if (guard == 64) {
                        return;
                    }
                    q->flags |= 8u;
                    q->colour2 = T[k - 1].colour1;
                    cursor = (uint16_t)(cursor + 0x14u);
                    if ((segment_flag & 0x8000u) == 0u) {
                        row = (uint16_t)(row + bus_rd16(seg + 0x10u));
                    }
                    seg = 0x840000u + (uint16_t)(m16(0x019Cu) + cursor);
                    in = row >= bus_rd16(seg);
                    into = (uint16_t)(row - bus_rd16(seg));
                }
            }
            if (in) {
                if (into == 0x3Eu && (segment_flag & 0x8000u) != 0u) {
                    q->flags = 0x8001u;
                }
                const uint16_t w = (uint16_t)(into << 1);
                q->x2 = bus_rd16(0x850000u + (uint16_t)(w + bus_rd16(seg + 4u)));
                q->e2 = bus_rd16(0x850000u + (uint16_t)(w + bus_rd16(seg + 6u)));
                const uint32_t shapes = tg3000_rom(second ? 0x82E7B7u : 0x82E261u);
                if (code_us(0x82, bus_rd16(shapes + bus_rd16(seg + 0x0Au))) == (second ? 0xE7BBu : 0xE265u)) {
                    q->l2 = 0xFF00u;  /* a flat shape */
                    q->r2 = 0x0100u;
                } else if ((q->x2 & 0x8000u) != 0u) {
                    q->l2 = (uint16_t)((q->x2 >> 1) | 0x8000u);
                    q->r2 = 0x3FFFu;
                } else {
                    q->r2 = (uint16_t)(q->x2 >> 1);
                    q->l2 = 0xC001u;
                }
                q->colour2 = m16((uint16_t)(0x5391u + (w >= 0x40u ? (uint16_t)(w - 0x40u + bus_rd16(seg + 0x0Eu))
                                                                  : (uint16_t)(w + bus_rd16(seg + 0x0Cu)))));
            } else {
                q->l2 = left;
                q->r2 = right;
            }
            /* the row's track event (track_event_run: the second road's edges and its pattern) */
            const uint16_t obj = (uint16_t)(row << 2);
            const uint8_t kind = m8((uint16_t)(0x8CB4u + obj));
            if (kind != 0u) {
                const uint16_t handler = code_us(0x82, bus_rd16(tg3000_rom(0x82819Eu) + 2u * (kind + (second ? 0x68u : 0u))));
                const uint16_t place = r3_twelve_bits(m8((uint16_t)(0x8CB3u + obj)));
                const uint16_t span = m8((uint16_t)(0x8CB5u + obj));
                bool set = true, flag = true;
                uint16_t nl = (uint16_t)(place - span), nr = (uint16_t)(nl + (uint16_t)(span << 1));
                switch (handler) {
                    case 0xEA81u: case 0xEB45u: pattern = 0x2007u; break;
                    case 0xEA87u: case 0xEB4Bu: pattern = 0x2047u; break;
                    case 0xEA8Du: case 0xEB51u: pattern = 0x2087u; break;
                    case 0xEACEu: case 0xEB98u: pattern = 0x2107u; break;
                    case 0xEAD4u: case 0xEB57u: pattern = 0xC2E7u; break;
                    case 0xEA93u: case 0xEB5Du: pattern = 0x20C7u; nl = nr = place; break;
                    case 0xEADAu: case 0xEB9Eu: nl = nr = 0u; break;
                    case 0xEAFEu: case 0xEBC2u: flag = false; break;
                    default: set = false; break;
                }
                if (set) {
                    q->l2 = left = nl;
                    q->r2 = right = nr;
                    q->flags |= flag ? 1u : 0u;
                }
            }
        }
        g_r3_track_n = k + 1;
        g_r3_track_at[k] = row;
        row = (uint16_t)(row + 1u);
        if (row == lap) {
            row = 0u;
            cursor = 0u;
        }
    }
}

/* The check: one picture's rows kept, and when the view has moved on 28 rows or more (so the game has
   built the farthest shown), the ones it has built since compared with them. Not across a jump, a segment's end or a new choice of road
   (the game may decide those after the rows were worked out). */
typedef struct {
    bool have;
    uint16_t at, flag, offset, jump;
    int n;
    r3_track_row row[R3_TRACK_ROWS];
} r3_ahead_kept;
static r3_ahead_kept g_r3_kept[RACE_3D_VIEWS] PORT_UNSAVED;

race_3d_ahead_check race_screen_3d_ahead_check(void) {
    return g_r3_ahead;
}

static void r3_ahead_compare(int view) {
    const r3_src* S = g_r3s;
    r3_ahead_kept* K = &g_r3_kept[view];
    const bool second = !S->vs && S->ro != 0u;
    const uint16_t at = m16((uint16_t)(S->me_rec + 0x3Eu));
    const uint16_t flag = S->vs ? 0u : m16(S->seg_end_flag), offset = S->vs ? 0u : m16(second ? 0x1EE8u : 0x1EE6u);
    const uint16_t jump = S->vs ? 0u : m16(S->jump_at);
    const int moved = (int)at - (int)K->at;
    const bool same_way = K->have && K->flag == flag && K->offset == offset && K->jump == jump;
    if (same_way && moved >= 0 && moved < 28) {
        return;
    }
    if (same_way && moved >= 28 && moved < 32) {
        for (int k = 32; k < K->n && k - moved < 32; ++k) {
            ++g_r3_ahead.rows;
            if (memcmp(&K->row[k], &g_r3_track[k - moved], sizeof K->row[k]) != 0) {
                ++g_r3_ahead.unlike;
            }
        }
    }
    K->have = true;
    K->at = at;
    K->flag = flag;
    K->offset = offset;
    K->jump = jump;
    K->n = g_r3_track_n;
    memcpy(K->row, g_r3_track, sizeof K->row);
}

/* The rows past the game's, in the camera's space: the projection's own sums go on ($85:B3D7 /
   dsp4_road_row: each row the curve / 256 joins the road's turn, the turn its place; the slope and
   the height alike). Its exact sums are not kept in the memory, only each row's whole part: the
   straight line that the fractions leave (a start and a turn) is taken over all its rows, which
   gives them to about a hundredth of a unit a row. */
typedef struct {
    double v, d;  /* the place and the turn (or the height and the slope) */
} r3_sum;

/* A road edge sent after row j (road_edge_send, dsp4_road_edge): how much the place and the turn move. */
static void r3_edge(int j, double* a, double* b, double* on) {
    const r3_track_row* T = g_r3_track;
    int e1, e2;
    if ((T[j].flags & 2u) != 0u) {
        const int d = (int16_t)(T[j + 2].x2 - T[j + 3].x2);
        e1 = (int16_t)(uint16_t)-(uint16_t)(d + T[j + 2].x2);
        e2 = (int16_t)(d - (int8_t)(T[j + 1].curve >> 8));
    } else {
        e1 = (int16_t)T[j + 1].x2;
        e2 = (int16_t)(T[j + 1].x2 - T[j].x2 - (int8_t)(T[j].curve >> 8));
    }
    *a = e1 + e2;
    *b = e2;
    *on = e1;  /* the strip after the row starts this far over (dsp4_road_edge: the row's own end) */
}

/* Where the strip going on from row j starts, its centre at x (race_3d_row.on_x). */
static float r3_on_x(float x, int j) {
    if ((g_r3_track[j].flags & 0x8000u) == 0u) {
        return x;
    }
    double a, b, on;
    r3_edge(j, &a, &b, &on);
    return x - (float)on;
}

static r3_sum r3_sum_step(r3_sum s, int j, bool place) {
    const r3_track_row* T = g_r3_track;
    s.d += (double)(int16_t)(place ? T[j + 1].curve : T[j + 1].slope) / 256.0;
    s.v += s.d;
    if (place && (T[j].flags & 0x8000u) != 0u) {
        double a, b, on;
        r3_edge(j, &a, &b, &on);
        const double part = s.d - floor(s.d);
        s.v += a - part;
        s.d += b - part;
    }
    return s;
}

/* The sums at row n - 1 from the n rows' whole parts at `col`. */
static r3_sum r3_sum_fit(uint16_t col, int n, bool place) {
    r3_sum s = {0.0, 0.0};
    double sj = 0.0, sr = 0.0, sjj = 0.0, sjr = 0.0;
    for (int j = 0; j < n; ++j) {
        const double r = (double)(int16_t)m16((uint16_t)(col + 2 * j + 2)) + 0.5 - s.v;
        sj += j;
        sr += r;
        sjj += (double)j * j;
        sjr += j * r;
        if (j + 1 < n) {
            s = r3_sum_step(s, j, place);
        }
    }
    const double b = ((double)n * sjr - sj * sr) / ((double)n * sjj - sj * sj), a = (sr - b * sj) / n;
    s.v += a + b * (n - 1);
    s.d += b;
    return s;
}

static void race_3d_beyond(race_3d_view* f, int view, uint16_t x0, bool colour_road) {
    const r3_src* S = g_r3s;
    const r3_track_row* T = g_r3_track;
    const int n = f->rows;
    f->beyond_n = 0;
    r3_track_rows(x0);
    r3_ahead_compare(view);
    /* (no road edges in the VS race: its rows' flags are 0) */
    r3_sum x = r3_sum_fit((uint16_t)(0x34ECu + S->ro), n, true);
    r3_sum e = r3_sum_fit((uint16_t)(0x36ECu + S->ro), n, false);
    for (int j = 0; j < n; ++j) {
        f->row[j].on_x = r3_on_x(f->row[j].x, j);
    }
    const float d = (float)m16((uint16_t)(0x39ECu + S->ro + 2 * (n - 1) + 2));
    const int v = S->vs ? 1 : 0;  /* (its width and colours are read one row on) */
    for (int j = n; j < RACE_3D_ROAD_ROWS && j + 3 < g_r3_track_n; ++j) {
        x = r3_sum_step(x, j - 1, true);
        e = r3_sum_step(e, j - 1, false);
        const uint16_t add = T[j + v].width;
        if (add != 0u && add != 192u) {
            break;
        }
        race_3d_row* r = &f->beyond[f->beyond_n++];
        memset(r, 0, sizeof *r);
        r->x = -(float)(x.v - 0.5);
        r->on_x = r3_on_x(r->x, j);
        r->y = -(float)(e.v - 0.5);
        r->z = RACE_3D_FOCAL + d + 128.0f * (float)(j - n + 1);
        r->kind = add != 0u ? 1u : 0u;
        r->x2 = S->vs ? r->x : r->x - (float)(int16_t)T[j + 1].x2;
        r->l2 = 1.0f;
        r->r2 = 0.0f;
        if (!S->vs && (int16_t)T[j + 1].r2 > (int16_t)T[j + 1].l2) {
            r->l2 = (float)(int16_t)T[j + 1].l2;
            r->r2 = (float)(int16_t)T[j + 1].r2;
        }
        if (colour_road) {
            memcpy(r->colour, f->row[n - 1].colour, sizeof r->colour);
        } else {
            race_3d_pointer_colours(T[j + v].colour1, true, r->colour[0]);
            if (S->vs) {
                memcpy(r->colour[1], r->colour[0], sizeof r->colour[1]);
            } else {
                race_3d_pointer_colours(T[j + 1].colour2, false, r->colour[1]);
            }
        }
    }
    if (n + f->beyond_n < RACE_3D_ROAD_ROWS) {
        ++g_r3_ahead.cut;
    }
}

/* ---- The objects and the cars past the game's rows ----

   The game draws them on its 27 rows only. On the rows past those the track's own table ($8CB3)
   says which object stands where, and the cars' records where each car is; their pictures are the
   farthest the game itself has drawn of the same kind (and the same colours) this race, kept here
   from its sprite stream: the picture itself (colour numbers), as the game loads other pictures into
   the same place of its sprite memory as the race goes on. An object of a kind not seen yet this race is not drawn until it is. */
#define R3_FAR_SIDE 32
typedef struct {
    bool car;
    uint8_t kind, look;     /* an object: its kind and its entry's bits that change its picture; a car:
                               look its colours */
    uint8_t order;          /* an object: which of its entry's headers (a bonus ball, then its shadow; a
                               group's four): not its height, which a floating one changes */
    uint8_t at;             /* which of its entry's places (0 p, 1 -p, 2 -p - $80, 3 p + $80) */
    bool second;
    int16_t height;
    uint16_t h;             /* the scale it was drawn at */
    int x0, y0, w, rows;    /* its picture's box, from its own point */
    uint8_t dot[R3_FAR_SIDE * R3_FAR_SIDE];  /* its colours' numbers among the 256 (0 see-through) */
} r3_far_picture;
#define R3_FAR_PICTURES 160
static r3_far_picture g_r3_far[R3_FAR_PICTURES] PORT_UNSAVED;
static int g_r3_far_n PORT_UNSAVED;
static unsigned g_r3_far_race PORT_UNSAVED;

#define R3_FAR_FROM 2000.0f  /* the far pictures stand in for an object from here on */
#define R3_FAR_LOOK 0x37u    /* $8CB5: the colours (bits 0-2), the way its places are drawn (bits 4-5) */

static void race_3d_far_note(const race_tap_stream* s) {
    if (g_r3_far_race != g_hd_rp->generation) {
        g_r3_far_race = g_hd_rp->generation;
        g_r3_far_n = 0;
    }
    int order = 0;
    for (int i = 0; i < s->objects; ++i) {
        const race_tap_object* o = &s->object[i];
        order = !o->car && i > 0 && !s->object[i - 1].car && s->object[i - 1].entry == o->entry ? order + 1 : 0;
        if (o->h < 256u || o->h > 2400u || o->parts == 0 || o->parts > 8) {
            continue;  /* near: its farther pictures come first on the road */
        }
        static r3_far_picture q PORT_UNSAVED;
        memset(&q, 0, sizeof q);
        q.car = o->car;
        q.h = o->h;
        q.height = o->height;
        q.second = o->second;
        if (o->car) {
            q.look = (uint8_t)((s->part[o->first].word >> 9) & 7u);
        } else {
            q.kind = o->kind;
            q.look = (uint8_t)(m8((uint16_t)(0x8CB5u + o->entry)) & R3_FAR_LOOK);
            const int p = (int16_t)r3_twelve_bits(m8((uint16_t)(0x8CB3u + o->entry)));
            const int places[4] = {p, -p, -p - 0x80, p + 0x80};
            int a = 4;
            for (int k = 0; k < 4; ++k) {
                if (places[k] == o->place) {
                    a = a == 4 ? k : 5;
                }
            }
            if (a > 3) {
                continue;  /* none of them, or one that two of them give (another entry tells) */
            }
            q.at = (uint8_t)a;
            q.order = (uint8_t)order;
        }
        int at = 0;
        while (at < g_r3_far_n) {
            const r3_far_picture* t = &g_r3_far[at];
            if (t->car == q.car && t->kind == q.kind && t->look == q.look
                && t->order == q.order) {
                break;
            }
            ++at;
        }
        if (at == g_r3_far_n ? g_r3_far_n == R3_FAR_PICTURES : q.h >= g_r3_far[at].h) {
            continue;  /* no room, or a farther one is kept */
        }
        int x1 = -32768, y1 = -32768;
        q.x0 = q.y0 = 32767;
        for (int k = 0; k < o->parts; ++k) {
            const race_tap_part* r = &s->part[o->first + k];
            q.x0 = r->x < q.x0 ? r->x : q.x0;
            q.y0 = r->y < q.y0 ? r->y : q.y0;
            x1 = r->x + r->size > x1 ? r->x + r->size : x1;
            y1 = r->y + r->size > y1 ? r->y + r->size : y1;
        }
        q.w = x1 - q.x0;
        q.rows = y1 - q.y0;
        if (q.w > R3_FAR_SIDE || q.rows > R3_FAR_SIDE) {
            continue;
        }
        bool any = false;
        for (int k = o->parts - 1; k >= 0; --k) {  /* the last first: an earlier part covers it */
            const race_tap_part* r = &s->part[o->first + k];
            const uint8_t b[4] = {0u, 0u, (uint8_t)r->word, (uint8_t)(r->word >> 8)};
            for (int row = 0; row < r->size; ++row) {
                for (int px = 0; px < r->size; ++px) {
                    const uint8_t cn = race_3d_texel(g_hd_rp, &g_hd_views[g_r3s->hv], b, r->size, px, row);
                    if (cn != 0u) {
                        q.dot[(r->y - q.y0 + row) * R3_FAR_SIDE + r->x - q.x0 + px] =
                            (uint8_t)(0x80u + ((b[3] >> 1) & 7u) * 16u + cn);
                        any = true;
                    }
                }
            }
        }
        if (!any) {
            continue;
        }
        q.x0 -= o->x;
        q.y0 -= o->y;
        g_r3_far_n += at == g_r3_far_n;
        g_r3_far[at] = q;
    }
}

/* One kept picture standing at (x, y, z): drawn into the atlas once a view, its place there kept. */
static void race_3d_far_card(race_3d_view* f, int t, race_3d_card* drawn, float x, float y, float z) {
    const r3_far_picture* p = &g_r3_far[t];
    if (drawn[t].from != RACE_3D_CARD_OWN) {
        int u = 0, v = 0;
        if (!race_3d_atlas_room(p->w, p->rows, &u, &v)) {
            return;
        }
        for (int row = 0; row < p->rows; ++row) {
            for (int px = 0; px < p->w; ++px) {
                const uint8_t index = p->dot[row * R3_FAR_SIDE + px];
                if (index != 0u) {
                    (void)race_3d_dot_colour(&g_hd_views[g_r3s->hv], index,
                                             &g_3d_layers[(size_t)(v + row) * SCREEN_WIDTH + u + px]);
                }
            }
        }
        race_3d_card* d = &drawn[t];
        d->x0 = (int16_t)p->x0;
        d->y0 = (int16_t)p->y0;
        d->x1 = (int16_t)(p->x0 + p->w);
        d->y1 = (int16_t)(p->y0 + p->rows);
        d->u = (int16_t)u;
        d->v = (int16_t)v;
        d->from = RACE_3D_CARD_OWN;
        d->owner = p->car ? RACE_3D_OWNER_CAR : RACE_3D_OWNER_OBJECT;
    }
    if (f->cards >= RACE_3D_CARDS) {
        return;
    }
    race_3d_card* c = &f->card[f->cards++];
    *c = drawn[t];
    const float unit = 32768.0f / (float)p->h;  /* world units a pixel at the scale it was drawn at */
    c->ahead = true;
    c->z = z;
    c->wx0 = x + (float)c->x0 * unit;
    c->wx1 = x + (float)c->x1 * unit;
    c->wy0 = y - (float)p->height - (float)c->y0 * unit;
    c->wy1 = y - (float)p->height - (float)c->y1 * unit;
}

static void race_3d_far_cards(race_3d_view* f, const race_tap_stream* s) {
    const r3_src* S = g_r3s;
    static race_3d_card drawn[R3_FAR_PICTURES] PORT_UNSAVED;
    for (int t = 0; t < g_r3_far_n; ++t) {
        drawn[t].from = RACE_3D_CARD_BOX;
    }
    /* from the game's own far rows on: with its sprite table full it leaves the farthest objects out,
       for a picture or two (an object it did draw is not drawn twice) */
    for (int j = 0; j < f->rows + f->beyond_n; ++j) {
        const int b = j - f->rows;  /* past the game's rows: 0 on */
        const race_3d_row* r = b < 0 ? &f->row[j] : &f->beyond[b];
        const uint16_t at = g_r3_track_at[j], entry = (uint16_t)(at << 2);
        const uint16_t w = m16((uint16_t)(0x8CB3u + entry));
        bool drawn_by_game = b < 0 && r->z < R3_FAR_FROM;
        for (int i = 0; b < 0 && !drawn_by_game && i < s->objects; ++i) {
            drawn_by_game = !s->object[i].car && s->object[i].entry == entry;
        }
        if (w != 0u && !drawn_by_game) {
            const uint8_t kind = (uint8_t)((w >> 8) & 0x7Fu), look = (uint8_t)(m8((uint16_t)(0x8CB5u + entry)) & R3_FAR_LOOK);
            const int p = (int16_t)r3_twelve_bits((uint8_t)w);
            const int places[4] = {p, -p, -p - 0x80, p + 0x80};
            for (int t = 0; t < g_r3_far_n; ++t) {
                const r3_far_picture* q = &g_r3_far[t];
                if (!q->car && q->kind == kind && q->look == look) {
                    race_3d_far_card(f, t, drawn, (q->second ? r->x2 : r->x) + (float)places[q->at], r->y, r->z);
                }
            }
        }
        if (b < 0 || b + 1 == f->beyond_n) {
            continue;
        }
        const race_3d_row* r2 = &f->beyond[b + 1];
        const int cars = S->vs ? 4 : 20;
        /* a car between this row and the next stands in the segment after this row's object */
        const uint16_t seg = g_r3_track_at[j + 1];
        for (int i = 0; i < cars; ++i) {
            const uint16_t car = (uint16_t)(i * 0x35);
            if (car == S->me || m16((uint16_t)(S->car_seg + car)) != seg) {
                continue;
            }
            if (!S->vs && (m16((uint16_t)(0xFADEu + car)) & 0x0022u) == 0x0020u) {
                continue;  /* on the branch road */
            }
            const uint8_t look = (uint8_t)((m16((uint16_t)(0xFAD1u + car)) >> 9) & 7u);
            const float part = (float)(m16((uint16_t)(S->car_place + car)) & 0xFFu) / 256.0f;
            const float side = (float)(int16_t)m16((uint16_t)(S->car_side + car));
            for (int t = 0; t < g_r3_far_n; ++t) {
                if (g_r3_far[t].car && g_r3_far[t].look == look) {
                    race_3d_far_card(f, t, drawn, side + r->x + (r2->x - r->x) * part, r->y + (r2->y - r->y) * part,
                                     r->z + 128.0f * part);
                    break;
                }
            }
        }
    }
}

static race_bands g_3d_bands_v[2] PORT_UNSAVED;
static void race_vs_bands_read(race_bands* b1, race_bands* b3, const race_view* v);

/* One view's facts from its sources (g_r3s): false and a reason (g_3d_why) on anything not measured.
   The cards go into the shared atlas; hud_px gets the view's minimap dots. */
static bool race_3d_view_facts(race_3d_view* f, int view, uint8_t* hud_px) {
    const r3_src* S = g_r3s;
    f->horizon = S->horizon;
    f->cx = S->cx;
    f->x0 = S->x0;
    f->x1 = S->x1;
    f->road = S->road;
    f->y0 = S->y0;
    f->y1 = S->y1;
    f->rows = 0;
    f->cards = 0;
    f->owners = 0;
    f->near_n = 0;
    f->first_line = S->y0;
    const uint16_t end = m16(S->end_at);  /* the road command's last slot + 2 (D+$90 .. D+$96) */
    const int n = ((int)end - 2) / 2;
    /* (a split or VS view's rows are 32 slots, $40 bytes, the other views' after them: 31 rows at most) */
    const int most = S->ro != 0u || S->top != -165 ? RACE_3D_ROWS - 1 : RACE_3D_ROWS;
    if ((end & 1u) != 0u || n < 8 || n > most) {
        g_3d_why = "a road row count not measured";
        return false;
    }
    if (!S->vs && (m16((uint16_t)(S->me_rec + 0x42u)) & 0x8000u) != 0u) {
        g_3d_why = "the camera's line moved up ($0242 negative, never run)";
        return false;
    }
    /* the same game memory the picture read: its bands (the VS race: the pair's merged list, each
       layer's own bands: the left view's BG1 colours $21-$24, the right view's BG2 colours $31-$34) */
    race_bands* bd = &g_3d_bands_v[S->hv];
    static race_bands vs_b1 PORT_UNSAVED, vs_b3 PORT_UNSAVED;
    if (S->vs) {
        race_vs_bands_read(&vs_b1, &vs_b3, &g_hd_views[S->hv]);
        bd = S->road == 0u ? &vs_b1 : &vs_b3;
    } else {
        race_bands_read(bd, &g_hd_views[S->hv]);
    }
    if (bd->n < 1) {
        g_3d_why = "no road band";
        return false;
    }
    uint16_t(*band_colours)[4] = S->vs && S->road != 0u ? bd->c31 : bd->c21;
    const bool colour_road = !S->vs && (m16(S->colour_at) & 0x8000u) == 0u;  /* the Infra-Red item's blend */
    /* the rows' track index: from the segment they were built for ($023E = $0226 when road_rows_build
       ran, or player 2's $02F1 = $02D9; in the one-player race the game has moved $0226 on for the
       next picture by the time the port draws this one); a VS view: its record's +$26, as
       vs_road_project reads it (vs_road_rows has just made +$3E the same) */
    const uint16_t x0 = (uint16_t)((m16((uint16_t)(S->me_rec + (S->vs ? 0x26u : 0x3Eu))) << 1) & 0x3Eu);
    /* vs_road_project reads a row's width word and its colours' address one table entry on from
       road_rows_project's (its D+$16 already moved on: $102 + k and $200 + k + 2) */
    const uint16_t tw = S->vs ? 2u : 0u;
    f->rows = n;
    int m = 0x33, shown = 0;  /* the road command's line limit (header word 2) and the lowest so far */
    for (int j = 0; j < n; ++j) {
        const uint16_t k = (uint16_t)(S->ro + 2 * j + 2), t = (uint16_t)(x0 + 2 * j);
        race_3d_row* r = &f->row[j];
        const int16_t x = (int16_t)m16((uint16_t)(0x34ECu + k)), e = (int16_t)m16((uint16_t)(0x36ECu + k));
        const int16_t y = (int16_t)m16((uint16_t)(0x37ECu + k));
        const uint16_t h = m16((uint16_t)(0x38ECu + k));
        if (h < 256u || h > 0x8000u) {
            g_3d_why = "a road row's scale not measured";
            return false;
        }
        r->x = -(float)x;
        r->y = -(float)e;
        r->z = RACE_3D_FOCAL * 32768.0f / (float)h;
        const int yc = y < S->top ? S->top : y;  /* the view's top (header word 3) */
        r->shown = m - yc > 0;
        r->line = (int16_t)(S->horizon + (float)yc);
        if (y < m) {
            m = y;
        }
        const uint16_t add = m16((uint16_t)(S->tab + 0x100u + tw + t));  /* $3BEC */
        if (add != 0u && add != 192u) {
            g_3d_why = "a road width word not measured ($3BEC)";
            return false;
        }
        r->kind = add != 0u ? 1u : 0u;
        if (S->vs) {
            /* the VS race has no second road (its columns $356C / $35AC are players 3 and 4's rows) */
            r->x2 = r->x;
            r->l2 = 1.0f;
            r->r2 = 0.0f;
        } else {
            if ((int16_t)m16((uint16_t)(0x376Cu + k)) != e) {
                g_3d_why = "road 2's height unlike road 1's (never run)";
                return false;
            }
            r->x2 = -(float)(int16_t)m16((uint16_t)(0x356Cu + k));
            /* road 2's window edges (road_window_row: the row's own track index + 2 wins): $3C6C the
               screen's left one, $3F6C the right one (dsp4_window_row's "right" and "left": its word
               is left << 8 | right, and the window's bytes are read low byte first, race_view_draw);
               the split's bottom view: $41EC, $44EC (road_edge_rec2) */
            const int l = (int16_t)m16((uint16_t)(S->tab + 0x182u + t)), rr = (int16_t)m16((uint16_t)(S->tab + 0x482u + t));
            if (rr <= l) {  /* none, or only the window's own 3 pixels (no road 2 in world units) */
                r->l2 = 1.0f;
                r->r2 = 0.0f;
            } else {
                r->l2 = (float)l;
                r->r2 = (float)rr;
            }
        }
        if (r->shown) {
            int b = 0;
            while (b < bd->n && bd->line[b] != r->line) {
                ++b;
            }
            if (b == bd->n) {
                g_3d_why = "the road rows and the band list disagree";
                return false;
            }
            for (int c = 0; c < 4; ++c) {
                r->colour[0][c] = race_hd_bright(convert_color(band_colours[b][c]), g_hd_bright);
                r->colour[1][c] = race_hd_bright(convert_color(bd->c31[b][c]), g_hd_bright);
            }
            ++shown;
        } else if (S->vs) {
            race_3d_source_colours((uint16_t)(S->tab + 0x200u + tw + t), true, r->colour[0]);  /* vs_proj_pass's */
            memcpy(r->colour[1], r->colour[0], sizeof r->colour[1]);
        } else if (!colour_road) {
            race_3d_source_colours((uint16_t)(S->tab + 0x200u + t), true, r->colour[0]);   /* $3CEC */
            race_3d_source_colours((uint16_t)(S->tab + 0x502u + t), false, r->colour[1]);  /* $3FEE */
        }
    }
    if (shown != bd->n) {
        g_3d_why = "the road rows and the band list disagree";
        return false;
    }
    if (colour_road) {  /* hidden rows: the nearest shown row's blended colours */
        for (int j = 0; j < n; ++j) {
            if (f->row[j].shown) {
                continue;
            }
            int best = -1;
            for (int d = 1; d < n && best < 0; ++d) {
                if (j - d >= 0 && f->row[j - d].shown) {
                    best = j - d;
                } else if (j + d < n && f->row[j + d].shown) {
                    best = j + d;
                }
            }
            memcpy(f->row[j].colour, f->row[best].colour, sizeof f->row[j].colour);
        }
    }
    f->first_line = bd->line[0];
    race_3d_beyond(f, view, x0, colour_road);
    if (!S->vs) {   /* road 2 below the first row: the 2D picture's window on each line, taken back to the road
           at the line's depth. (The window command's lines below the first row were not traced to
           the rows' edge words: a finish line drawn as road 2 across the whole width, and a lane
           ending before the first row, both showed only there.) */
        const race_3d_row* r0 = &f->row[0];
        const race_3d_row* r1 = &f->row[1];
        f->near_n = 0;
        float own_l = r0->l2, own_r = r0->r2;  /* road 2's edges here from the track's tables */
        if (own_r <= own_l) {
            own_l = (float)(int16_t)m16((uint16_t)(S->tab + 0x180u + x0));
            own_r = (float)(int16_t)m16((uint16_t)(S->tab + 0x480u + x0));
        }
        for (int L = S->y1 - 1; L > r0->line && f->near_n < SCREEN_HEIGHT; --L) {
            const race_hd_row* hr = &g_hd_rows[L];
            const float z = race_3d_z_at(f, (float)L + 0.5f), s = z / RACE_3D_FOCAL;
            const float x2 = r1->z > r0->z + 1.0f ? r0->x2 + (r1->x2 - r0->x2) * (z - r0->z) / (r1->z - r0->z) : r0->x2;
            float l = 1.0f, rr = 0.0f;
            /* the window command's own 3 pixels at road 2's centre (dsp4_window_row's 127 - p2 ..
               129 - p2 when the edge words give no span), cut to 1 or 2 by the screen's side when
               that centre is off the screen: no road 2, as on the rows (phase 3: taken back to the
               road, a window of one column at the screen's side showed from the chase camera as a
               thin diagonal sliver of road 2, shop_lvl5 frame 4506; over shop_lvl5's first race and
               shop_2ae0 to 34000 every window of 3 pixels or less below the first row lay at road
               2's centre or at a side) */
            float cc = RACE_3D_CX + x2 / s;
            cc = cc < 0.0f ? 0.0f : (cc > (float)(SCREEN_WIDTH - 1) ? (float)(SCREEN_WIDTH - 1) : cc);
            const bool marker = hr->wr - hr->wl <= 2
                                && (hr->wl <= 0 || hr->wr >= SCREEN_WIDTH - 1
                                    || fabsf((float)(hr->wl + hr->wr) * 0.5f - cc) <= 2.5f);
            if (hr->road && hr->view == S->hv && hr->wl <= hr->wr && !marker) {
                /* a window across the whole line (a finish line) goes on past the screen's sides; one
                   reaching only one side stops there (phase 2: going on, it showed as a white band
                   over the grass beside the road from the chase camera, shop_lvl5 frame 4506) */
                const bool whole = hr->wl <= 0 && hr->wr >= SCREEN_WIDTH - 1;
                l = whole ? -4096.0f : ((float)hr->wl - RACE_3D_CX) * s - x2;
                rr = whole ? 4096.0f : ((float)hr->wr + 1.0f - RACE_3D_CX) * s - x2;
                if (!whole && own_r > own_l) {
                    /* a side cut by the screen's, not its own: road 2 goes on to the edge the first
                       row has for it, or the row under the car when it ends there (a coloured lane beside the car showed a bite at the 2D
                       picture's side, seen from the cameras behind; shop_lvl5 frame 6200) */
                    if (hr->wl <= 0 && own_l < l) {
                        l = own_l;
                    }
                    if (hr->wr >= SCREEN_WIDTH - 1 && own_r > rr) {
                        rr = own_r;
                    }
                }
            }
            f->near_z[f->near_n] = z;
            f->near_l2[f->near_n] = l;
            f->near_r2[f->near_n] = rr;
            ++f->near_n;
        }
    }
    /* the cards, and the minimap's dots for the HUD */
    if (race_3d_cards_tapped(f, g_hd_views[S->hv].oam, hud_px)) {
        const race_tap_stream* stream = race_tap_find((int)f->cx, (int)f->horizon, g_hd_views[S->hv].oam);
        race_3d_far_note(stream);
        race_3d_far_cards(f, stream);
        return true;
    }
    if (!race_3d_cards_owned(f, g_hd_views[S->hv].oam, hud_px)) {
        race_3d_cards_by_box(f, g_hd_views[S->hv].oam, hud_px);
    }
    return true;
}

bool race_screen_3d_facts(race_3d_facts* f, const uint32_t* fb, bool* blank) {
    *blank = false;
    const bool vs = g_hd_vs || assets_race_vs();
    if (vs && !g_hd_vs) {
        g_3d_why = "not a lit race picture";
        *blank = true;
        return false;
    }
    if (!g_hd_valid || g_hd_rp == NULL || g_built_gen != g_hd_rp->generation) {
        g_3d_why = "not a lit race picture";
        *blank = true;
        return false;
    }
    if (!g_3d_valid || g_3d_layers == NULL) {
        g_3d_why = "the picture was drawn before 3D was asked for";
        return false;
    }
    if (!race_gpu_pictures(g_hd_rp)) {
        g_3d_why = "out of memory for the road pictures";
        return false;
    }
    for (int road = 0; road < 2; ++road) {
        for (int kind = 0; kind < 2; ++kind) {
            if (!race_3d_runs(road, kind ? 383 : 191, f->run[road][kind], &f->runs[road][kind])) {
                g_3d_why = "the road picture's scale-1 line holds a cell not drawn this way";
                return false;
            }
        }
    }
    const bool split = !vs && assets_race_two_view();
    static r3_src src[RACE_3D_VIEWS] PORT_UNSAVED;
    f->views = vs ? 4 : (split ? 2 : 1);
    if (vs) {
        for (int v = 0; v < 4; ++v) {
            src[v] = k_r3_vs[v];
        }
    } else if (!split) {
        src[0] = k_r3_one;
        src[0].mem = g_ram;
    } else {
        src[0] = k_r3_top;
        src[1] = k_r3_bottom;
    }
    uint8_t* hud_px = g_3d_hud_px;
    memset(hud_px, 0, (size_t)SCREEN_WIDTH * SCREEN_HEIGHT);
    memset(&g_3d_layers[(size_t)RACE_3D_ATLAS_ROW * SCREEN_WIDTH], 0,
           (size_t)RACE_3D_ATLAS_ROWS * SCREEN_WIDTH * sizeof(uint32_t));
    g_3d_atlas_x = 1;
    g_3d_atlas_y = 1;
    g_3d_atlas_shelf = 0;
    int in_3d = 0;
    for (int v = 0; v < f->views; ++v) {
        race_3d_view* fv = &f->view[v];
        fv->in_3d = false;
        fv->rows = fv->beyond_n = fv->cards = fv->owners = fv->near_n = 0;
        fv->horizon = src[v].horizon;
        fv->cx = src[v].cx;
        fv->x0 = src[v].x0;
        fv->x1 = src[v].x1;
        fv->road = src[v].road;
        fv->y0 = src[v].y0;
        fv->y1 = src[v].y1;
        fv->first_line = src[v].y0;
        /* the memory copy each view is read from: the split's own per view, the VS race's one (taken
           by the NMI that took the frame for all four views) */
        const int snap = vs ? 0 : v;
        if ((split || vs) && (!g_3d_snap_ok[snap] || g_3d_snap[snap] == NULL)) {
            g_3d_why = "the view's game memory not taken with it yet";
        } else if ((split || vs) && !race_3d_snap_current(snap, src[v].ro, vs)) {
            g_3d_why = "the view's rows changed since the NMI took it (a state loaded)";
        } else {
            if (split || vs) {
                src[v].mem = g_3d_snap[snap];
            }
            g_r3s = &src[v];
            fv->in_3d = race_3d_view_facts(fv, v, hud_px);
        }
        fv->why = fv->in_3d ? "" : g_3d_why;
        in_3d += fv->in_3d ? 1 : 0;
    }
    g_r3s = NULL;
    if (in_3d == 0) {
        if (split) {
            static char why[200] PORT_UNSAVED;
            snprintf(why, sizeof why, "the split race: top view: %s; bottom view: %s", f->view[0].why, f->view[1].why);
            g_3d_why = why;
        } else if (vs) {
            static char why[400] PORT_UNSAVED;
            if (strcmp(f->view[0].why, f->view[1].why) == 0 && strcmp(f->view[0].why, f->view[2].why) == 0
                && strcmp(f->view[0].why, f->view[3].why) == 0) {
                snprintf(why, sizeof why, "the VS race, all four views: %s", f->view[0].why);
            } else {
                snprintf(why, sizeof why, "the VS race: player 1's view: %s; player 2's: %s; player 3's: %s; player 4's: %s",
                         f->view[0].why, f->view[1].why, f->view[2].why, f->view[3].why);
            }
            g_3d_why = why;
        } else {
            g_3d_why = f->view[0].why;
        }
        return false;
    }
    /* the layers */
    uint32_t* obj = g_3d_layers;
    uint32_t* hud = &g_3d_layers[SCREEN_WIDTH * SCREEN_HEIGHT];
    uint32_t* back = &g_3d_layers[2 * SCREEN_WIDTH * SCREEN_HEIGHT];
    for (int y = 0; y < SCREEN_HEIGHT; ++y) {
        bool have = false;
        uint32_t last = 0xFF000000u;
        for (int x = 0; x < SCREEN_WIDTH; ++x) {
            const int i = y * SCREEN_WIDTH + x;
            const uint8_t kind = g_3d_kind[i];
            if (vs && x == 136) {
                have = false;  /* the VS race's right view: its own background from its own first pixel */
            }
            const bool dot = kind == RACE_3D_PX_OBJECT && hud_px[i];
            obj[i] = kind == RACE_3D_PX_OBJECT && !dot ? (fb[i] | 0xFF000000u) : 0u;
            hud[i] = kind == RACE_3D_PX_HUD || kind == RACE_3D_PX_UNDRAWN || dot ? (fb[i] | 0xFF000000u) : 0u;
            if (kind == RACE_3D_PX_BACK || kind == RACE_3D_PX_OBJECT) {
                last = race_hd_bright(g_3d_back[i], g_hd_bright);
                if (!have) {  /* the row's first background pixel fills what lies left of it */
                    for (int xx = vs && x >= 136 ? 136 : 0; xx < x; ++xx) {
                        back[y * SCREEN_WIDTH + xx] = last;
                    }
                    have = true;
                }
            }
            back[i] = last;  /* under the HUD: the nearest background pixel to the left */
        }
    }
    f->layers = g_3d_layers;
    g_3d_why = "";
    return true;
}

/* One view on its rows [v->y0, v->y1): the backgrounds from its scroll tables, bands and
   windows, its objects, the HUD (BG3) in front. */
static void race_view_draw(uint32_t* fb, const race_pieces* rp, const race_view* v,
                           const uint16_t* map, const race_bg3_src* bg3, uint32_t back) {
    static race_bands bd;
    race_bands_read(&bd, v);
    const uint8_t first_band = rd8((uint16_t)(v->band_lines + rd16(v->band_first_at)));
    const bool rec_3d = g_3d_rec && g_3d_kind != NULL && g_3d_back != NULL && g_3d_bp != NULL;

    /* The rows: BG1's table and BG2's. Above the first band BG2 shows inside window 2 (W12SEL
       $C2), behind BG1 by priority (BG1 1, BG2 1, BG1 0, BG2 0): drawn there from its own rows
       (on SUBRAT and TOYGETA BG2's horizon scroll differs, $1556 against $1536; on the autopilot
       race BG2 is BG1's copy; render_check.py 0 pixels, DECISIONS "The star-name track census"). */
    race_rows r1 = v->m1_part < 0 ? race_table(v->table1, v->horizon1, "BG1")
                                  : race_table_m1(v->table1, v->m1_part, "BG1");
    race_rows r2 = v->m1_part < 0 ? race_table(v->table2, v->horizon2, "BG2")
                                  : race_table_m1(v->table2, v->m1_part, "BG2");
    const uint16_t win_a = v->win_at, win_b = v->win_b;

    int band = -1;
    for (int y = v->y0; y < v->y1; ++y) {
        /* This row: its band, BG1's scroll and tile size, and the road's window. */
        bool bg_row = y >= v->bg_y0 && y < v->bg_y1;
        bool big = y >= (int)first_band;
        while (band + 1 < bd.n && bd.line[band + 1] <= y) {
            ++band;
        }
        race_row row1 = {0, 0, false}, row2 = {0, 0, false};
        int wl = 1, wr = 0; /* window 1 (= window 2) on this row: BG2 shows inside, BG1 outside */
        int sl = 1, sr = 0; /* above the first band: window 2, where BG2 shows behind BG1 */
        race_row row2s = {0, 0, false};
        if (bg_row) {
            row1 = race_row_scroll(&r1, y, big, "BG1");
            uint16_t wa = (y < v->win_split) ? (uint16_t)(win_a + 4u * (unsigned)(y - v->win_row0))
                                             : (uint16_t)(win_b + 4u * (unsigned)(y - v->win_split));
            uint8_t w1l = rd8(wa), w1r = rd8((uint32_t)wa + 1u);
            uint8_t w2l = rd8((uint32_t)wa + 2u), w2r = rd8((uint32_t)wa + 3u);
            if (!big) {
                sl = w2l;
                sr = w2r;
                row2s = race_row_scroll(&r2, y, false, "BG2");
            }
            if (w1l <= w1r) {
                /* Measured on the road rows only, and always with window 2 the same span: BG1
                   masked and BG2 shown inside it; the colour window ((not W1) or W2) is then the
                   whole line: no colour maths. */
                if (!big || w2l != w1l || w2r != w1r) {
                    race_stop("window 1 on a row not measured: row, W1, W2",
                              ((unsigned)y << 24) | ((unsigned)w1l << 16) | ((unsigned)w1r << 8) | w2l);
                }
                wl = w1l;
                wr = w1r;
                row2 = race_row_scroll(&r2, y, big, "BG2");
            }
        }
        {
            race_hd_row* hr = &g_hd_rows[y];
            hr->road = bg_row && big;
            hr->view = v->m1_part == 1 ? 1 : 0;
            hr->band = band;
            hr->r1 = row1;
            hr->r2 = row2;
            hr->wl = wl;
            hr->wr = wr;
        }
        race_obj_px objs[SCREEN_WIDTH] = {{0u, 0u}};
        if (bg_row) {
            race_obj_line(rp, v, y, objs);
        }
        /* 3D mode: each pixel's kind, and the background under an object (the one-player race, and
           phase 3 each view of the split race) */
        const bool rec3d = rec_3d;
        for (int x = 0; x < SCREEN_WIDTH; ++x) {
            int i = y * SCREEN_WIDTH + x;
            int c3 = race_bg3_pixel(map, bg3, x, y);
            g_hd_road[i] = 0u;
            if (c3 > 0) {
                fb[i] = race_colour((uint8_t)c3, v->has_colour7, v->colour7);
                g_drawn[i] = 1u;
                if (rec3d) {
                    g_3d_kind[i] = RACE_3D_PX_HUD;
                    g_3d_bp[i] = -1;
                }
                continue;
            }
            if (!bg_row) {
                race_stop("the HUD's frame not opaque on rows 0-3 or 220-223 at y*256+x", (unsigned)i);
            }
            if (c3 < 0) {
                fb[i] = 0xFF000000u;
                g_drawn[i] = 0u;
                if (rec3d) {
                    g_3d_kind[i] = RACE_3D_PX_UNDRAWN;
                    g_3d_bp[i] = -1;
                }
                continue;
            }
            bool bg2 = x >= wl && x <= wr;
            int bp = -1;
            uint32_t bc = race_road_layer_pixel(rp, v, &bd, bg2 ? 1 : 0, bg2 ? &row2 : &row1,
                                                big ? band : -1, x, back, &bp);
            if (!big && bp < 1 && x >= sl && x <= sr) {
                /* BG2 behind BG1 above the first band: in front of BG1 only where BG1 is of
                   priority 0 (or see-through) and BG2 of 1, or BG1 see-through */
                int bp2 = -1;
                uint32_t bc2 = race_road_layer_pixel(rp, v, &bd, 1, &row2s, -1, x, back, &bp2);
                if (bp2 > bp) {
                    bc = bc2;
                    bp = bp2;
                }
            }
            const race_obj_px* o = &objs[x];
            bool plain_road = big;
            if (rec3d) {
                g_3d_back[i] = bc;
                g_3d_kind[i] = RACE_3D_PX_BACK;
                g_3d_bp[i] = (int8_t)bp;
            }
            if (o->colour != 0u
                && (o->prio == 3u || (o->prio == 2u && bp < 1) || (o->prio <= 1u && bp < 0))) {
                bc = race_obj_colour(v, o->colour);
                plain_road = false;
                if (rec3d) {
                    g_3d_kind[i] = RACE_3D_PX_OBJECT;
                }
            }
            fb[i] = bc;
            g_drawn[i] = 1u;
            g_hd_road[i] = (uint8_t)plain_road;
        }
    }
}

/* An 8-word BG3 drawing (2bpp) from a HUD run's words. */
static void race_tile_from_words(const uint16_t* w, uint8_t out[64]) {
    uint8_t raw[16];
    for (unsigned k = 0; k < 8u; ++k) {
        raw[2u * k] = (uint8_t)(w[k] & 0xFFu);
        raw[2u * k + 1u] = (uint8_t)(w[k] >> 8);
    }
    convert_tiles_2bpp(raw, 1u, out);
}

/* Mode 1 (1 PLAYER SPLIT and the two-player race, vector $85:8AF2): the top view on rows 0-107
   (player 1), rows 108-114 the divider (irq_mode1_split blanks them), the bottom view on rows
   115-223 (player 2), each drawn as the one-player race's view from its own sources
   (notes/race/MODE1.md): the top's as nmi_mode1_full sends them (sprite table, colours $71-$EF,
   colour 0 $6A33, colour 7 $00A0, $21/$31 $003A, bands from $00BE, window part $4CD0), the
   bottom's as irq_mode1_split does (sprite table $19B6/$1BD6, colours $6B35, colour 0 $6B33,
   colour 7 $00A2, $21/$31 $0038 then the streams' first chunks by $0032, bands from $00C4 in
   $050E/$061E, window part $4CD6, its objects' second table at $2000). Each view's scroll-table
   pair as race_screen_note_nmi keeps it. The HUD is one BG3 map for both. */
static void race_screen_draw_m1(uint32_t* fb) {
    const race_pieces* rp = assets_race();
    race_hd_begin();
    uint8_t braw = rd8(0x014Bu);
    if (braw == 0u || (braw & 0x80u) != 0u) {
        screen_apply_brightness(fb, 0u);
        memset(g_drawn, 1, sizeof(g_drawn));
        return;
    }
    if ((braw & 0x70u) != 0u) {
        race_stop("unexpected brightness byte $014B", braw);
    }
    const uint8_t bright = braw & 0x0Fu;
    if (!g_taken || g_last_target != 0x8B49u || g_m1_pair_top == 0 || g_m1_pair_bottom == 0) {
        /* lit before the full NMI took a view (the race's first frames, the demos): not measured;
           left black and marked not drawn, as before mode 1 was drawn */
        for (int i = 0; i < SCREEN_WIDTH * SCREEN_HEIGHT; ++i) {
            fb[i] = 0xFF000000u;
        }
        memset(g_drawn, 0, sizeof(g_drawn));
        return;
    }
    if (rd8(0x01B0u) != 0xC2u || rd8(0x01B1u) != 0xB0u || rd8(0x01B2u) != 0xA1u
        || rd8(0x01BCu) != 0xC2u || rd8(0x01BDu) != 0xB0u || rd8(0x01BEu) != 0xA1u) {
        race_stop("mode 1: window or colour-maths settings not measured: $01B0/$01BC",
                  (unsigned)rd16(0x01B0u) << 16 | rd16(0x01BCu));
    }
    if (!rp->has_oam || !rp->has_colours || !rp->has_minimap || !rp->has_oam2
        || !rp->has_colours2 || !rp->has_minimap2) {
        race_stop("mode 1: a view's sprite table, colours or minimap missing", 0);
    }
    /* The windows' table: 4 rows, the top's part (repeat 105 rows from $4CD0's word), 7 rows,
       the bottom's (repeat 104 from $4CD6's), the end. */
    static const struct { uint8_t at, want; } k_win[5] = {
        {0u, 0x04u}, {3u, 0xE9u}, {6u, 0x07u}, {9u, 0xE8u}, {12u, 0x00u}};
    for (unsigned i = 0; i < 5u; ++i) {
        if (rd8(0x4CCCu + k_win[i].at) != k_win[i].want) {
            race_stop("mode 1: the windows' table not measured at $7E:4CCC +", k_win[i].at);
        }
    }
    const uint8_t fb1 = rd8((uint16_t)(0x0486u + rd16(0x00BEu)));
    const uint8_t fb2 = rd8((uint16_t)(0x050Eu + rd16(0x00C4u)));
    /* as one player's guard (1..219: the rows above take mode $09), per view */
    if (fb1 < 1u || fb1 > 107u || fb2 < 115u || fb2 > 219u) {
        race_stop("mode 1: a view's first band line not measured (top, bottom)", (unsigned)fb1 << 8 | fb2);
    }
    race_build(rp);
    const uint8_t mask0 = rd8(0x0032u);
    race_view top = {
        .oam = rp->oam,
        .obj_second = 0x1000u,
        .colours = rp->colours,
        .car_colours = rp->has_car_colours ? rp->car_colours : NULL,
        .band_first_at = 0x00BEu,
        .band_lines = 0x0486u,
        .band_masks = 0x0596u,
        .stream1_at = 0x00C8u,
        .stream3_at = 0x00CCu,
        .mode_at = rd16(0x00B4u) ? 0x047Eu : 0x0480u,
        .c21_above = rd16(0x003Au),
        .table1 = rd16(g_m1_pair_top == 1 ? 0x1E46u : 0x1E4Au),
        .table2 = rd16(g_m1_pair_top == 1 ? 0x1E48u : 0x1E4Cu),
        .win_at = rd16(0x4CD0u),
        .win_b = 0u,
        .win_row0 = 4,
        .win_split = SCREEN_HEIGHT,
        .y0 = 0,
        .y1 = 108,
        .bg_y0 = 4,
        .bg_y1 = 108,
        .m1_part = 0,
        .colour7 = rd16(0x00A0u),
        .has_colour7 = true,
    };
    race_view bottom = top;
    bottom.oam = rp->oam2;
    bottom.obj_second = 0x2000u;
    bottom.colours = rp->colours2;
    bottom.car_colours = rp->has_car_colours2 ? rp->car_colours2 : NULL;
    bottom.band_first_at = 0x00C4u;
    bottom.band_lines = 0x050Eu;
    bottom.band_masks = 0x061Eu;
    bottom.stream1_at = 0x00CAu;
    bottom.stream3_at = 0x00CEu;
    bottom.mode_at = rd16(0x00B6u) ? 0x0482u : 0x0484u;
    bottom.pre1 = (mask0 & 0x02u) != 0u;
    bottom.pre3 = (mask0 & 0x08u) != 0u;
    /* above its first band, $21 is the split's $0038, or the first chunk's when it sent one */
    bottom.c21_above = bottom.pre1 ? rd16(rd16(0x00CAu)) : rd16(0x0038u);
    bottom.table1 = rd16(g_m1_pair_bottom == 1 ? 0x1E46u : 0x1E4Au);
    bottom.table2 = rd16(g_m1_pair_bottom == 1 ? 0x1E48u : 0x1E4Cu);
    bottom.win_at = rd16(0x4CD6u);
    bottom.win_row0 = 116;
    bottom.y0 = 115;
    bottom.y1 = SCREEN_HEIGHT;
    bottom.bg_y0 = 116;
    bottom.bg_y1 = RACE_TABLE_ROWS_END;
    bottom.m1_part = 1;
    bottom.colour7 = rd16(0x00A2u);

    uint16_t map[32 * 28];
    race_hud_words_m1(rp, map);
    race_info_hud(map);
    static uint8_t minimap[RACE_MINIMAP_TILES * 64u], minimap2[RACE_MINIMAP_TILES * 64u];
    convert_tiles_2bpp(rp->minimap, RACE_MINIMAP_TILES, minimap);
    convert_tiles_2bpp(rp->minimap2, RACE_MINIMAP_TILES, minimap2);
    uint8_t tile15c[64], tile15d[64];
    if (rp->has_hud) {
        race_tile_from_words(&rp->hud[RACE_M1_LINE_WORD1], tile15c);
    } else {
        memcpy(tile15c, &g_font[(RACE_TILE_15C - RACE_FONT_FIRST_TILE) * 64u], 64u);
    }
    if (rp->has_hud2) {
        race_tile_from_words(&rp->hud2[RACE_M1_LINE_WORD2], tile15d);
    } else {
        memcpy(tile15d, &g_font[(RACE_TILE_15C + 1u - RACE_FONT_FIRST_TILE) * 64u], 64u);
    }
    uint8_t cars[2][RACE_MAP_SIDE * RACE_MAP_SIDE];
    race_bg3_src bg3 = {minimap, minimap2, tile15c, tile15d,
                        {race_info_map(0, rp->oam, cars[0]) ? cars[0] : NULL,
                         race_info_map(1, rp->oam2, cars[1]) ? cars[1] : NULL}};

    race_view_draw(fb, rp, &top, map, &bg3, convert_color(rd16(0x6A33u)));
    for (int i = 108 * SCREEN_WIDTH; i < 115 * SCREEN_WIDTH; ++i) {
        fb[i] = 0xFF000000u;  /* the divider: forced blank */
        g_drawn[i] = 1u;
        if (g_3d_rec && g_3d_kind != NULL && g_3d_bp != NULL) {
            g_3d_kind[i] = RACE_3D_PX_HUD;  /* 3D mode: in front of both views, as the HUD */
            g_3d_bp[i] = -1;
        }
    }
    race_view_draw(fb, rp, &bottom, map, &bg3, convert_color(rd16(0x6B33u)));
    screen_apply_brightness(fb, bright);
    g_hd_views[0] = top;
    g_hd_views[1] = bottom;
    g_hd_backs[0] = convert_color(rd16(0x6A33u));
    g_hd_backs[1] = convert_color(rd16(0x6B33u));
    g_hd_rp = rp;
    g_hd_bright = bright;
    g_hd_valid = true;
    g_3d_valid = g_3d_rec && g_3d_kind != NULL && g_3d_back != NULL;
}

/* The VS race's BG3 pixel: its map as the load sent it and vs_hud_draw rewrote it, its tiles
   from $0F4 as sent (the progress strip's words written in). Colour index (0 see-through). */
static int race_vs_bg3_pixel(const race_pieces* rp, const uint8_t* tiles, int x, int y) {
    const uint16_t w = rp->vs_map[(y >> 3) * 32 + (x >> 3)];
    const unsigned tile = w & 0x3FFu;
    if (tile < RACE_VS_FIRST_TILE || tile >= RACE_VS_FIRST_TILE + RACE_VS_TILE_BYTES / 16u) {
        race_stop("a VS HUD tile never sent in the race", w);
    }
    const int px = (w & 0x4000u) ? 7 - (x & 7) : (x & 7);
    const int py = (w & 0x8000u) ? 7 - (y & 7) : (y & 7);
    const uint8_t c = tiles[(tile - RACE_VS_FIRST_TILE) * 64u + (unsigned)(py * 8 + px)];
    if (c == 0u) {
        return 0;
    }
    if ((w & 0x2000u) == 0u) {
        race_stop("a VS HUD tile of priority 0", w);
    }
    return (int)(((w >> 10) & 7u) * 4u + c);
}

/* The VS race's bands (one pair's): bands_merge joins the left player's line list (BG1) and the
   right player's (BG2), so a band's mask names the streams it sends: $02 BG1's colours (stream 1),
   $0C BG2's (stream 2's address byte and stream 3), $0E both; $80 a BG mode byte, on each layer's
   first band (one byte, $39, when both start on one line; else $19 or $29 for the first, then $39:
   the layer's tiles 16x16 from its first band). Each layer keeps its own bands: b1 BG1's (c21),
   b3 BG2's (c31). */
static void race_vs_bands_read(race_bands* b1, race_bands* b3, const race_view* v) {
    const uint16_t first = rd16(v->band_first_at);
    uint16_t s1 = rd16(v->stream1_at);
    uint16_t s3 = rd16(v->stream3_at);
    if (v->pre1) {
        s1 = (uint16_t)(s1 + 8u);
    }
    if (v->pre3) {
        s3 = (uint16_t)(s3 + 8u);
    }
    b1->n = 0;
    b3->n = 0;
    unsigned modes = 0;
    uint8_t prev = 0;
    for (int n = 0;; ++n) {
        const uint8_t line = rd8((uint32_t)v->band_lines + (uint32_t)first + (uint32_t)n);
        if (line == 0u) {
            break;
        }
        if (n >= RACE_MAX_BANDS) {
            race_stop("more road bands than the port keeps", (unsigned)n);
        }
        if (n > 0 && line <= prev) {
            race_stop("road bands not in line order", line);
        }
        prev = line;
        const uint8_t mask = rd8((uint32_t)v->band_masks + (uint32_t)first + (uint32_t)n);
        const uint8_t sends = mask & 0x7Fu;
        if (sends != 0x02u && sends != 0x0Cu && sends != 0x0Eu) {
            race_stop("VS: a road band's streams not measured: mask", mask);
        }
        const bool l1 = (sends & 0x02u) != 0u, l3 = (sends & 0x0Cu) != 0u;
        const bool starts = (l1 && b1->n == 0) || (l3 && b3->n == 0);
        if (((mask & 0x80u) != 0u) != starts) {
            race_stop("VS: a band's mode byte off a layer's first band: mask", mask);
        }
        if ((mask & 0x80u) != 0u) {
            const uint8_t want = (b1->n == 0 && b3->n == 0) ? (l1 && l3 ? 0x39u : l1 ? 0x19u : 0x29u)
                                                            : 0x39u;
            const uint8_t mode = rd8((uint32_t)v->mode_at + modes);
            if (modes > 1u || mode != want) {
                race_stop("VS: a band's BG mode byte not measured", mode);
            }
            ++modes;
        }
        if (l1) {
            b1->line[b1->n] = line;
            for (unsigned k = 0; k < 4u; ++k) {
                b1->c21[b1->n][k] = rd16((uint16_t)(s1 + 2u * k));
            }
            s1 = (uint16_t)(s1 + 8u);
            ++b1->n;
        }
        if (l3) {
            b3->line[b3->n] = line;
            for (unsigned k = 0; k < 4u; ++k) {
                b3->c31[b3->n][k] = rd16((uint16_t)(s3 + 2u * k));
            }
            s3 = (uint16_t)(s3 + 8u);
            ++b3->n;
        }
    }
}

/* One half of the VS race (the top pair or the bottom pair) on its rows [v->y0, v->y1): BG1's
   view on x 0-119, BG2's on x 136-255 (the load's windows: W12SEL $C3, WH0-3 $00/$77/$88/$FF),
   the gap between them black (no layer; the backdrop minus white: CGWSEL $20, CGADSUB $A0,
   COLDATA $FF) with BG3 in front, the half's sprites hidden in the gap (WOBJSEL $AA, WOBJLOG
   $03). Each layer from its own table, its own colours (BG1's road $21-$24 by stream 1, BG2's
   $31-$34 by stream 3, each from its own bands). Layer order as the one-player race's. */
static void race_vs_half(uint32_t* fb, const race_pieces* rp, const race_view* v,
                         const race_rows* r1, const race_rows* r2, const uint8_t* tiles,
                         uint32_t back) {
    static race_bands bd1, bd3;
    race_vs_bands_read(&bd1, &bd3, v);
    const bool rec_3d = g_3d_rec && g_3d_kind != NULL && g_3d_back != NULL && g_3d_bp != NULL;
    int band1 = -1, band3 = -1;
    for (int y = v->y0; y < v->y1; ++y) {
        const bool bg_row = y >= v->bg_y0 && y < v->bg_y1;
        const bool big1 = bd1.n > 0 && y >= (int)bd1.line[0];
        const bool big3 = bd3.n > 0 && y >= (int)bd3.line[0];
        while (band1 + 1 < bd1.n && bd1.line[band1 + 1] <= y) {
            ++band1;
        }
        while (band3 + 1 < bd3.n && bd3.line[band3 + 1] <= y) {
            ++band3;
        }
        race_row row1 = {0, 0, false}, row2 = {0, 0, false};
        race_obj_px objs[SCREEN_WIDTH] = {{0u, 0u}};
        if (bg_row) {
            row1 = race_row_scroll(r1, y, big1, "VS BG1");
            row2 = race_row_scroll(r2, y, big3, "VS BG2");
            race_obj_line(rp, v, y, objs);
        }
        {
            race_hd_row* hr = &g_hd_rows[y];
            hr->road = bg_row && (big1 || big3);
            hr->view = v->m1_part == 1 ? 1 : 0;
            hr->r1 = row1;
            hr->r2 = row2;
            hr->big1 = big1;
            hr->big3 = big3;
            hr->band = big1 ? band1 : -1;
            hr->band3 = big3 ? band3 : -1;
        }
        /* 3D mode, phase 4: each pixel's kind and the background under an object, as race_view_draw
           records them (the gap and the frame's rows are the HUD's: black, in front of every view) */
        const bool rec3d = rec_3d;
        for (int x = 0; x < SCREEN_WIDTH; ++x) {
            const int i = y * SCREEN_WIDTH + x;
            const int c3 = race_vs_bg3_pixel(rp, tiles, x, y);
            g_hd_road[i] = 0u;
            if (c3 > 0) {
                fb[i] = race_colour((uint8_t)c3, v->has_colour7, v->colour7);
                g_drawn[i] = 1u;
                if (rec3d) {
                    g_3d_kind[i] = RACE_3D_PX_HUD;
                    g_3d_bp[i] = -1;
                }
                continue;
            }
            if (!bg_row || (x >= 120 && x < 136)) {
                fb[i] = 0xFF000000u; /* the gap, the frame's rows: black */
                g_drawn[i] = 1u;
                if (rec3d) {
                    g_3d_kind[i] = RACE_3D_PX_HUD;
                    g_3d_bp[i] = -1;
                }
                continue;
            }
            const int layer = x < 120 ? 0 : 1;
            int bp = -1;
            uint32_t bc = layer == 0
                ? race_road_layer_pixel(rp, v, &bd1, 0, &row1, big1 ? band1 : -1, x, back, &bp)
                : race_road_layer_pixel(rp, v, &bd3, 1, &row2, big3 ? band3 : -1, x, back, &bp);
            const race_obj_px* o = &objs[x];
            bool plain_road = layer == 0 ? big1 : big3;
            if (rec3d) {
                g_3d_back[i] = bc;
                g_3d_kind[i] = RACE_3D_PX_BACK;
                g_3d_bp[i] = (int8_t)bp;
            }
            if (o->colour != 0u
                && (o->prio == 3u || (o->prio == 2u && bp < 1) || (o->prio <= 1u && bp < 0))) {
                bc = race_obj_colour(v, o->colour);
                plain_road = false;
                if (rec3d) {
                    g_3d_kind[i] = RACE_3D_PX_OBJECT;
                }
            }
            fb[i] = bc;
            g_drawn[i] = 1u;
            g_hd_road[i] = (uint8_t)plain_road;
        }
    }
}

/* The VS race (vector $83:9721; notes/race/VS.md): four views, the top pair on rows 4-107 (player
   1 on BG1, player 2 on BG2), rows 108-115 black (irq_vs_split's forced blank), the bottom pair on
   rows 116-219 (players 3 and 4); rows 0-3 and 220-223 black where BG3 does not cover them. The
   top pair as nmi_vs_full sends it (sprite table, OBSEL $00, bands from $00BE, streams $00C8/
   $00CC), the bottom pair as irq_vs_split does (sprite table $19B6/$1BD6, OBSEL $08: second
   table $2000, bands from $00C4, streams $00CA/$00CE after its first chunk by $0032); $21/$31
   above the first bands $0038; colour 7 $00A2 (the split's, the only writer); colour 0 as the
   load set it. Each layer's table as the taking NMI loaded it. The HUD is one BG3 map. */
static void race_screen_draw_vs(uint32_t* fb) {
    const race_pieces* rp = assets_race();
    race_hd_begin();
    const uint8_t braw = rd8(0x014Bu);
    if (braw == 0u || (braw & 0x80u) != 0u) {
        screen_apply_brightness(fb, 0u);
        memset(g_drawn, 1, sizeof(g_drawn));
        return;
    }
    if ((braw & 0x70u) != 0u) {
        race_stop("unexpected brightness byte $014B", braw);
    }
    const uint8_t bright = braw & 0x0Fu;
    if (!g_taken || g_last_target != 0x9777u || g_vs_t1 == 0u || g_vs_t2 == 0u
        || !rp->has_oam || !rp->has_oam2 || !rp->has_colours || !rp->vs_has_hud) {
        /* lit before the full NMI took a frame or the split sent its sprites: not measured; left
           black and marked not drawn */
        for (int i = 0; i < SCREEN_WIDTH * SCREEN_HEIGHT; ++i) {
            fb[i] = 0xFF000000u;
        }
        memset(g_drawn, 0, sizeof(g_drawn));
        return;
    }
    const uint8_t fb1 = rd8((uint16_t)(0x0486u + rd16(0x00BEu)));
    const uint8_t fb2 = rd8((uint16_t)(0x050Eu + rd16(0x00C4u)));
    if (fb1 < 1u || fb1 > 107u || fb2 < 116u || fb2 > 219u) {
        race_stop("VS: a pair's first band line not measured (top, bottom)", (unsigned)fb1 << 8 | fb2);
    }
    if (palette_source_of(0) != PAL_SRC_SINGLE_COLOR) {
        race_stop("VS: colour 0 not set by the load", 0);
    }
    race_build(rp);
    static uint8_t tiles[RACE_VS_TILE_BYTES / 16u * 64u];
    convert_tiles_2bpp(rp->vs_tiles, RACE_VS_TILE_BYTES / 16u, tiles);
    const uint8_t mask0 = rd8(0x0032u);
    race_view top = {
        .oam = rp->oam,
        .obj_second = 0x1000u,
        .colours = rp->colours,
        .car_colours = NULL,
        .vs_high = true,
        .band_first_at = 0x00BEu,
        .band_lines = 0x0486u,
        .band_masks = 0x0596u,
        .stream1_at = 0x00C8u,
        .stream3_at = 0x00CCu,
        .mode_at = rd16(0x00B4u) ? 0x047Eu : 0x0480u,
        .c21_above = rd16(0x0038u),
        .has_c31_above = true,
        .c31_above = rd16(0x0038u),
        .y0 = 0,
        .y1 = 108,
        .bg_y0 = 4,
        .bg_y1 = 108,
        .m1_part = 0,
        .colour7 = rd16(0x00A2u),
        .has_colour7 = true,
        .colours_n = rp->colours_n,
    };
    race_view bottom = top;
    bottom.oam = rp->oam2;
    bottom.obj_second = 0x2000u;
    bottom.band_first_at = 0x00C4u;
    bottom.band_lines = 0x050Eu;
    bottom.band_masks = 0x061Eu;
    bottom.stream1_at = 0x00CAu;
    bottom.stream3_at = 0x00CEu;
    bottom.mode_at = rd16(0x00B6u) ? 0x0482u : 0x0484u;
    bottom.pre1 = (mask0 & 0x02u) != 0u;
    bottom.pre3 = (mask0 & 0x08u) != 0u;
    bottom.c21_above = bottom.pre1 ? rd16(rd16(0x00CAu)) : rd16(0x0038u);
    bottom.c31_above = bottom.pre3 ? rd16(rd16(0x00CEu)) : rd16(0x0038u);
    bottom.y0 = 108;
    bottom.y1 = SCREEN_HEIGHT;
    bottom.bg_y0 = 116;
    bottom.bg_y1 = RACE_TABLE_ROWS_END;
    bottom.m1_part = 1;

    const uint32_t back = convert_color(palette_get(0));
    race_rows t1 = race_table_vs(g_vs_t1, 0, "VS BG1"), t2 = race_table_vs(g_vs_t2, 0, "VS BG2");
    race_vs_half(fb, rp, &top, &t1, &t2, tiles, back);
    race_rows b1 = race_table_vs(g_vs_t1, 1, "VS BG1"), b2 = race_table_vs(g_vs_t2, 1, "VS BG2");
    race_vs_half(fb, rp, &bottom, &b1, &b2, tiles, back);
    const bool rec_3d = g_3d_rec && g_3d_kind != NULL && g_3d_back != NULL && g_3d_bp != NULL;
    for (int i = 108 * SCREEN_WIDTH; i < 116 * SCREEN_WIDTH; ++i) {
        fb[i] = 0xFF000000u; /* irq_vs_split's forced blank, BG3 included */
        g_drawn[i] = 1u;
        if (rec_3d) {
            g_3d_kind[i] = RACE_3D_PX_HUD;  /* 3D mode: the divider in front of the views */
            g_3d_bp[i] = -1;
        }
    }
    screen_apply_brightness(fb, bright);
    g_hd_views[0] = top;
    g_hd_views[1] = bottom;
    g_hd_backs[0] = back;
    g_hd_backs[1] = back;
    g_hd_rp = rp;
    g_hd_bright = bright;
    g_hd_vs = true;
    g_hd_valid = true;
    g_3d_valid = rec_3d;
}

/* The VS race at k: as race_screen_draw_hd, the left half's road from BG1's rows and bands, the
   right half's from BG2's (race_vs_half); each half joins rows only where both are its road rows. */
static bool race_screen_draw_hd_vs(const uint32_t* fb, uint32_t* hd, int k) {
    static race_bands b1[2], b3[2];
    race_vs_bands_read(&b1[0], &b3[0], &g_hd_views[0]);
    race_vs_bands_read(&b1[1], &b3[1], &g_hd_views[1]);
    const int W = SCREEN_WIDTH * k;
    for (int Y = 0; Y < SCREEN_HEIGHT * k; ++Y) {
        const int y = Y / k;
        const int s = Y % k;
        const race_hd_row* r = &g_hd_rows[y];
        uint32_t* out = &hd[(size_t)Y * (size_t)W];
        const uint32_t* src = &fb[y * SCREEN_WIDTH];
        if (!r->road) {
            for (int X = 0; X < W; ++X) {
                out[X] = src[X / k];
            }
            continue;
        }
        const race_hd_row* n = y + 1 < SCREEN_HEIGHT ? &g_hd_rows[y + 1] : r;
        const bool same = n != r && n->road && n->view == r->view;
        int H1, L1, H2, L2;
        race_hd_lerp(&r->r1, &n->r1, same && r->big1 && n->big1, s, k, &H1, &L1);
        race_hd_lerp(&r->r2, &n->r2, same && r->big3 && n->big3, s, k, &H2, &L2);
        const race_view* v = &g_hd_views[r->view];
        const uint32_t back = g_hd_backs[r->view];
        const uint8_t* road = &g_hd_road[y * SCREEN_WIDTH];
        int last_bx = -1;
        int last_layer = -1;
        uint32_t last_c = 0;
        for (int X = 0; X < W; ++X) {
            const int x = X / k;
            if (!road[x]) {
                out[X] = src[x];
                continue;
            }
            const int layer = x < 120 ? 0 : 1;
            const int bx = (X + (layer ? H2 : H1)) / k;
            if (bx != last_bx || layer != last_layer) {
                const race_row row = {0, layer ? L2 : L1, true};
                int bp = -1;
                const uint32_t c = layer == 0
                    ? race_road_layer_pixel(g_hd_rp, v, &b1[r->view], 0, &row, r->band, bx, back, &bp)
                    : race_road_layer_pixel(g_hd_rp, v, &b3[r->view], 1, &row, r->band3, bx, back, &bp);
                last_c = race_hd_bright(c, g_hd_bright);
                last_bx = bx;
                last_layer = layer;
            }
            out[X] = last_c;
        }
    }
    return true;
}
