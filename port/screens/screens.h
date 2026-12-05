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

#endif
