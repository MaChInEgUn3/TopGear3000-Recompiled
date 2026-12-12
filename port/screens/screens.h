// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef TG3000_SCREENS_H
#define TG3000_SCREENS_H

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "port.h"

#define SCREEN_WIDTH 256
#define SCREEN_HEIGHT 224

/* Decode the game's brightness byte ($019B): 0..15, or 0 when bit 7 (forced blank) is set.
   Stops if unmeasured bits 4..6 are non-zero. */
static inline uint8_t screen_decode_brightness(const char* screen_name, uint8_t b_raw) {
    if ((b_raw & 0x70u) != 0u) {
        char msg[96];
        snprintf(msg, sizeof(msg), "%s: unexpected brightness byte 0x%02X", screen_name,
                 (unsigned)b_raw);
        port_fatal(msg);
    }
    return ((b_raw & 0x80u) != 0u) ? 0u : (b_raw & 0x0Fu);
}

/* Scale lines y0..y1-1 of the framebuffer by the game's brightness 0..15. Measured on the
   bench's pictures (fade frames of the pre-race screen, the shop and the ticker, brightness
   1..14): each 8-bit channel c becomes (c * k) >> 16 with k = (b << 16) / 15 (integer). */
static inline void screen_apply_brightness_lines(uint32_t* fb, int y0, int y1, uint8_t b) {
    if (b == 0u) {
        for (int i = y0 * SCREEN_WIDTH; i < y1 * SCREEN_WIDTH; ++i) {
            fb[i] = 0xFF000000u;
        }
        return;
    }
    if (b < 15u) {
        const uint32_t k = ((uint32_t)b << 16) / 15u;
        for (int i = y0 * SCREEN_WIDTH; i < y1 * SCREEN_WIDTH; ++i) {
            uint32_t px = fb[i];
            uint32_t r = (((px >> 16) & 0xFFu) * k) >> 16;
            uint32_t g = (((px >> 8) & 0xFFu) * k) >> 16;
            uint32_t bl = ((px & 0xFFu) * k) >> 16;
            fb[i] = 0xFF000000u | (r << 16) | (g << 8) | bl;
        }
    }
}

/* Scale the whole 256x224 framebuffer by the game's brightness 0..15. */
static inline void screen_apply_brightness(uint32_t* fb, uint8_t b) {
    screen_apply_brightness_lines(fb, 0, SCREEN_HEIGHT, b);
}

/* One colour at the game's brightness 0..15 (screen_apply_brightness's rule, one pixel): the
   internal resolution's Mode 7 pixels (title, intro, ticker). */
static inline uint32_t screen_brightness_px(uint32_t px, uint8_t b) {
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

/* Floor division by a positive divisor (also below 0). */
static inline int64_t screen_floor_div(int64_t a, int64_t d) {
    const int64_t q = a / d;
    return (a % d != 0 && a < 0) ? q - 1 : q;
}

/* A position stepped along a line of the larger picture: Q / D rounded down (q) and the
   remainder (r, 0..D-1), Q growing by a fixed step each column; no division per pixel. */
typedef struct {
    int64_t q, r, dq, dr, d;
} screen_hd_step;

static inline void screen_hd_step_init(screen_hd_step* s, int64_t Q, int64_t step, int64_t D) {
    s->d = D;
    s->q = screen_floor_div(Q, D);
    s->r = Q - s->q * D;
    s->dq = screen_floor_div(step, D);
    s->dr = step - s->dq * D;
}

static inline void screen_hd_step_next(screen_hd_step* s) {
    s->q += s->dq;
    s->r += s->dr;
    if (s->r >= s->d) {
        s->r -= s->d;
        ++s->q;
    }
}

/* The internal resolution (QoL; docs/DECISIONS.md, "Internal resolution"): the last picture of
   the screen again at k times its lines and columns (256k x 224k into hd), its Mode 7 picture
   sampled between the game's rows and columns, everything else the 256x224 pixel repeated;
   false when the last picture was not one this can draw (then show fb). At every (k x, k y) it
   is fb's pixel. */
bool title_screen_draw_hd(const uint32_t* fb, uint32_t* hd, int k);
bool intro_screen_draw_hd(const uint32_t* fb, uint32_t* hd, int k);
bool ticker_screen_draw_hd(const uint32_t* fb, uint32_t* hd, int k);

int menu_screen_active(void);
void menu_screen_draw(int which, uint32_t* fb);
const char* menu_screen_name(int which);

bool results_screen_active(void);
void results_screen_draw(uint32_t* fb);

bool credits_screen_active(void);
void credits_screen_draw(uint32_t* fb);

bool ending_screen_active(void);
void ending_screen_draw(uint32_t* fb);

bool intro_screen_active(void);
void intro_screen_draw(uint32_t* fb);

bool title_screen_active(void);
void title_screen_draw(uint32_t* fb);

bool champ_screen_active(void);
void champ_screen_draw(uint32_t* fb);
/* Each half taken as its interrupt sends it: the top at the NMI, the bottom at the IRQ. */
void champ_screen_note_split(void);
void champ_screen_note_nmi(void);
void champ_screen_note_irq(void);

bool shop_screen_active(void);
void shop_screen_draw(uint32_t* fb);

/* The ticker's view block is taken when the NMI runs (two-task branch of frame.c). */
void ticker_screen_note_nmi(void);
bool ticker_screen_active(void);
void ticker_screen_draw(uint32_t* fb);

/* The pre-race screen is drawn at the start of a frame wait, before the NMI (frame.c). */
void race_start_screen_note_nmi(uint16_t target);
bool race_start_screen_active(void);
/* The bar's first frame, right after its first NMI: drawn then (it has no frame-code pieces). */
bool race_start_screen_first_after_nmi(void);
void race_start_screen_draw(uint32_t* fb);

/* The one-player race's first slice (sky, horizon, HUD), drawn after the NMI; the race NMI's
   target is noted before it runs (frame.c). The mask says which pixels were drawn (1) and
   which were left black for the slices not drawn yet (0): tests compare only the drawn ones. */
void race_screen_note_nmi(uint16_t target);
bool race_screen_active(void);
void race_screen_draw(uint32_t* fb);
/* The internal resolution: the last one-player race picture again at k times its lines and columns
   (256k x 224k into hd), its road from the rows in between; false when that picture was not a
   one-player race's (then show fb). */
bool race_screen_draw_hd(const uint32_t* fb, uint32_t* hd, int k);
const uint8_t* race_screen_drawn_mask(void);

/* GPU phase 3 (docs/DECISIONS.md, "The race's road drawn by a shader"): the facts the road
   shader (video/gpu_road.c, shaders/race_road.hlsl) draws the larger road from, the same ones
   race_screen_draw_hd uses, from the last one-player race picture's pass. */
#define RACE_ROAD_PIC_W 1024   /* the road picture's columns (the 16x16 map's 64 cells) */
#define RACE_ROAD_PIC_H 384    /* its lines (the road's map rows 0-23) */
typedef struct {
    bool road;              /* a road row (from the first band down) */
    bool cont[2];           /* road r continues into the next row (the line on by 0..8) */
    uint8_t wl, wr;         /* the second road's span on this row (wl > wr: none) */
    int16_t col[2], line[2];/* road r's picture column (0..1023) and line (0..383) on this row */
    int16_t dcol[2], dline[2]; /* the steps to the next row's (-512..511, 0..8) where cont */
    uint32_t colour[2][4];  /* road r's colour numbers 1..4 on this row, lit (ARGB) */
} race_gpu_row;
typedef struct {
    race_gpu_row row[SCREEN_HEIGHT];
    const uint8_t* plain_road;     /* 256x224: 1 a road pixel with no HUD or object over it */
    const uint8_t* road_pictures;  /* 2 x 384 x 1024 colour numbers 1..4 (BG1's road, BG2's) */
    uint32_t pictures_id;          /* changes whenever road_pictures do */
} race_gpu_facts;
/* Fills `f` for drawing at k; false when the shader cannot draw this picture (not a one-player
   race picture, a road row above the first band, a road-picture cell not drawn this way on a
   line a road row reaches): then race_screen_draw_hd draws it. */
bool race_screen_gpu_facts(race_gpu_facts* f, int k);
/* Why it last declined (tests). */
const char* race_screen_gpu_declined(void);

/* 3D mode (experimental; docs/DECISIONS.md, "3D mode (experimental)", phases 2 to 4): the
   one-player race's (or the split race's, phase 3, or the VS race's, phase 4) last picture as the
   facts of a 3D scene, each view in its own game camera's space (X right, Y up, Z ahead,
   in the road's world units; the camera's pinhole: focal RACE_3D_FOCAL pixels, centre at column
   RACE_3D_CX, line RACE_3D_HORIZON of the 256x224 picture). From the rows road_rows_project and
   road_rows_project2 wrote (`$34EC`-`$39EC`, `$356C`, `$376C`, the edges `$3C6C`/`$3F6C`), the band
   list and three layers of the picture race_screen.c drew. */
#define RACE_3D_FOCAL 152.0f   /* the table $83:ACEC is 4,983,000 / (d + 152): F = 4983000 / 32768 */
#define RACE_3D_CX 128.0f      /* the road picture's centre column 511.5 shows at 128 - x h / 32768 */
#define RACE_3D_HORIZON 169.0f /* a row's first line is 169 + e h / 32768 (measured: the band list) */
#define RACE_3D_ROWS 32        /* the rows ahead: 27 or 28 in every race measured */
#define RACE_3D_ROAD_ROWS 60   /* the rows with those continued past the game's (race_3d_view.beyond) */
#define RACE_3D_RUNS 48        /* runs of one colour number across the road picture's line */
#define RACE_3D_CARDS 384      /* sprite groups (at most one a sprite-table entry) */
#define RACE_3D_ATLAS_ROW (3 * SCREEN_HEIGHT)   /* the cards' own pictures start on this texture row */
#define RACE_3D_ATLAS_ROWS (5 * SCREEN_HEIGHT)
#define RACE_3D_LAYER_ROWS (RACE_3D_ATLAS_ROW + RACE_3D_ATLAS_ROWS)  /* the layers' texture: objects,
                                                   HUD, background, then the cards' own pictures */
typedef struct {
    float x, y, z;          /* road 1's centre here (x = -$34EC, y = -$36EC, z = 152 x 32768 / h) */
    float on_x;             /* road 1's centre where the strip going on from here starts: x, or past a road
                               edge (a fork's or a merge's, road_edge_send) the other road's line */
    float x2;               /* road 2's centre (-$356C) */
    float l2, r2;           /* road 2's span around its centre (r2 < l2: nothing of it here) */
    uint8_t kind;           /* the road picture's half for the strip ending here: 0 lines 0-191, 1 192-383 */
    bool shown;             /* the row drew lines in the 2D picture (not behind a crest) */
    int16_t line;           /* its screen line, 169 + $37EC */
    uint32_t colour[2][4];  /* road 1's and road 2's colours 1..4 on the strip ending here, lit (ARGB) */
} race_3d_row;
typedef struct {
    float u0, u1;           /* across the road from its centre, world units (the line's columns - 511.5) */
    uint8_t n;              /* its colour number 1..4 */
} race_3d_run;
enum {
    RACE_3D_CARD_BOX,       /* cut from the objects layer, at the depth of the road on its bottom line */
    RACE_3D_CARD_OWN,       /* one car's or roadside object's own sprites, at its depth from the tables */
    RACE_3D_CARD_OWN_BOX    /* its own sprites, but its box too far from where the tables put it: the
                               depth of the road on its bottom line */
};
typedef struct {
    int16_t x0, y0, x1, y1; /* its box in the 256x224 picture, [x0, x1) x [y0, y1) */
    int16_t u, v;           /* its picture's top left texel in the layers' texture */
    float z;                /* its depth (camera space) */
    bool ahead;             /* past the game's rows: its place in wx0 .. wy1 (camera space), not x0 .. y1 */
    float wx0, wy0, wx1, wy1;  /* its left and top, right and bottom */
    uint8_t from;           /* RACE_3D_CARD_* */
    uint8_t owner;          /* RACE_3D_OWNER_*: whose sprites (RACE_3D_CARD_BOX: none) */
} race_3d_card;
enum { RACE_3D_OWNER_NONE, RACE_3D_OWNER_OBJECT, RACE_3D_OWNER_CAR };
/* One view of the race (the one-player race: one, the whole picture; the split race, phase 3: two,
   the top and the bottom halves; the VS race, phase 4: four, a pair on each half), in its own game
   camera's space: its pinhole's centre line `horizon` (169; the split's and the VS race's top views
   57, their bottom ones 169) and centre column `cx` (RACE_3D_CX; the VS race's left views 60, its
   right ones 196), the same focal length. A view the facts cannot give (in_3d false, `why`) is shown
   as the 2D picture has it. */
typedef struct {
    bool in_3d;
    const char* why;                    /* in_3d false: why ("" otherwise) */
    float horizon;                      /* the line of the camera's own height (RACE_3D_HORIZON, or 57) */
    float cx;                           /* the column of the camera's own centre (RACE_3D_CX, 60 or 196) */
    int x0, x1;                         /* the view's picture columns [x0, x1) (0-256; VS 0-120, 136-256) */
    int y0, y1;                         /* the view's picture rows [y0, y1) (its scroll tables' rows) */
    uint8_t road;                       /* the road picture its road 1 is drawn from (race_3d_facts.run[road]):
                                           0, or 1 for the VS race's right views (road picture 1:
                                           their own road) */
    int rows;
    race_3d_row row[RACE_3D_ROWS];      /* nearest first */
    int beyond_n;                       /* the road past the game's last row, from the same track data:
                                           RACE_3D_ROAD_ROWS - rows of them, or fewer (then a reason
                                           is counted: race_screen_3d_ahead_check) */
    race_3d_row beyond[RACE_3D_ROAD_ROWS];
    int cards;
    race_3d_card card[RACE_3D_CARDS];
    int owners;                         /* cars and roadside objects the tables placed on the rows */
    int first_line;                     /* the 2D picture's first road line (the sky's bottom) */
    /* Below the first row (its line down to the view's last): road 2 as the 2D picture showed it,
       each line's window taken back to the road at that line's depth; the nearest first. */
    int near_n;
    float near_z[SCREEN_HEIGHT], near_l2[SCREEN_HEIGHT], near_r2[SCREEN_HEIGHT];
} race_3d_view;
#define RACE_3D_VIEWS 4
typedef struct {
    int views;                          /* 1, 2 (the split race: [0] the top, [1] the bottom) or 4 (the
                                           VS race: players 1, 2, 3, 4: top left, top right, bottom
                                           left, bottom right) */
    race_3d_view view[RACE_3D_VIEWS];
    int runs[2][2];                     /* [road][kind] */
    race_3d_run run[2][2][RACE_3D_RUNS];
    const uint32_t* layers;             /* 256 x RACE_3D_LAYER_ROWS ARGB: rows 0-223 the objects
                                           (alpha 0 elsewhere), 224-447 the HUD (alpha 0 elsewhere;
                                           the split's divider and the VS race's gap and divider
                                           are HUD), 448-671 the background under
                                           both, lit; from RACE_3D_ATLAS_ROW the cards' own pictures
                                           (alpha 0 around them) */
} race_3d_facts;
/* Record what the 3D facts need while drawing the next pictures (frame.c, before the draw; the
   2D picture is drawn exactly the same either way). */
void race_screen_3d_record(bool on);
/* The last picture's facts, `fb` the 256x224 picture it drew (the one-player race: one view; the
   split race: two, either of which may be in_3d false); false (race_screen_3d_declined says why)
   when no view can be drawn: never a stop. `blank` is set when that picture was not a lit race
   picture (forced blank, nothing drawn yet): no 3D and no reason to report. */
bool race_screen_3d_facts(race_3d_facts* f, const uint32_t* fb, bool* blank);
const char* race_screen_3d_declined(void);
/* The road past the game's rows, checked against the game: a few steps later it builds the same rows
   itself. `rows` compared since the start, `unlike` of them different in any word, `cut` views whose
   road could not be continued all the way; `no_stream` views whose sprites matched no noted stream
   (race_tap.h: expected only just after a state load). */
typedef struct {
    unsigned long rows, unlike, cut, no_stream;
} race_3d_ahead_check;
race_3d_ahead_check race_screen_3d_ahead_check(void);

#endif
