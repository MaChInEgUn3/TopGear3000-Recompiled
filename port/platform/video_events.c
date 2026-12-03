// SPDX-License-Identifier: GPL-3.0-or-later

#include "assets.h"
#include "palette.h"
#include "platform.h"
#include "port.h"
#include "tg3000.h"

#include <stdbool.h>
#include <string.h>

/* Graphics uploads identify a known cartridge block and mark it loaded; palette uploads update
   the screen's 256-colour palette. One exception keeps something by video address: the race's
   objects' drawings (the cars and roadside objects move through slots the game allocates), and
   only from recognised sources, into the measured region (assets_note_upload_at). A second one:
   the race HUD's BG3 tile $157 (words $5AB8-$5ABF), which the race never sends: its 16 bytes as
   the game last wrote them (the 64 KB clear's fill, or the bytes of each write over it, taken
   from the source the write names, at the write), so the race can draw what the game left
   there (docs/DECISIONS.md, "The race HUD's left-over tile"). */

#define LEFT_FIRST 0x5AB8u
#define LEFT_WORDS 8u
static bool g_left_known = false;          /* false at boot and after an unseen write over it */
static uint8_t g_left_bytes[LEFT_WORDS * 2u];
/* Where a stream into video memory may start: the address the game set, moved on by each
   stream after it by half its size (a word every two bytes) to all of it (a word a byte): a
   range [lo, hi], never narrower than the truth. */
static uint32_t g_vram_lo = 0, g_vram_hi = 0;
static bool g_vram_addr_known = false;

/* A write of `words` words from `word` whose byte k comes from byte(k) (fill: one value). */
static void left_write(uint32_t word, uint32_t words, uint32_t src, bool fill, uint8_t value) {
    if (word >= LEFT_FIRST + LEFT_WORDS || word + words <= LEFT_FIRST) {
        return;
    }
    const bool whole = word <= LEFT_FIRST && word + words >= LEFT_FIRST + LEFT_WORDS;
    if (!g_left_known && !whole) {
        return; /* part of an unknown tile stays unknown */
    }
    for (uint32_t w = LEFT_FIRST; w < LEFT_FIRST + LEFT_WORDS; ++w) {
        if (w < word || w >= word + words) {
            continue;
        }
        const uint32_t k = (w - LEFT_FIRST) * 2u, off = (w - word) * 2u;
        g_left_bytes[k] = fill ? value : bus_rd8(src + off);
        g_left_bytes[k + 1u] = fill ? value : bus_rd8(src + off + 1u);
    }
    g_left_known = true;
}

bool video_left_over_157(const uint8_t** bytes) {
    if (!g_left_known) {
        return false;
    }
    *bytes = g_left_bytes;
    return true;
}

void video_set_vram_address(uint16_t word) {
    g_vram_lo = word;
    g_vram_hi = word;
    g_vram_addr_known = true;
}

void video_upload_vram(uint16_t vram_word, uint32_t src, uint32_t size) {
    left_write(vram_word, size / 2u, src, false, 0u);
    if ((size & 1u) != 0u && vram_word + size / 2u >= LEFT_FIRST && vram_word + size / 2u < LEFT_FIRST + LEFT_WORDS) {
        g_left_known = false; /* an odd last byte over the tile: not measured */
    }
    g_vram_addr_known = false;
    assets_reset_word_run();
    if (assets_note_upload_at(vram_word, src, size)) {
        return;
    }
    assets_note_upload(src, size);
}

void video_fill_vram(uint16_t vram_word, uint8_t value, uint32_t size) {
    left_write(vram_word, (size + 1u) / 2u, 0u, true, value);
    g_vram_addr_known = false;
    assets_reset_word_run();
    if (size == 0x10000u) {
        assets_clear_loaded();
    }
}

void video_write_vram_word(uint16_t vram_word, uint16_t value) {
    if (vram_word >= LEFT_FIRST && vram_word < LEFT_FIRST + LEFT_WORDS && g_left_known) {
        g_left_bytes[(vram_word - LEFT_FIRST) * 2u] = (uint8_t)(value & 0xFFu);
        g_left_bytes[(vram_word - LEFT_FIRST) * 2u + 1u] = (uint8_t)(value >> 8);
    }
    g_vram_addr_known = false;
    if (assets_note_ending_word(vram_word, value)) {
        return;
    }
    if (assets_note_credits_word(vram_word, value)) {
        return;
    }
    if (assets_note_vs_word(vram_word, value)) {
        return;
    }
    assets_note_word(value);
}

void video_upload_cgram(uint8_t index, uint32_t src, uint32_t size) {
    assets_reset_word_run();
    assets_note_cgram(index, src, size);
    palette_load(index, src, size);
}

void video_set_color(uint8_t index, uint16_t bgr) {
    assets_reset_word_run();
    palette_set(index, bgr);
}

void video_note_source(uint32_t rom, uint16_t vram_word) {
    (void)vram_word;
    assets_reset_word_run();
    assets_note_source(rom);
}

/* The HUD's named runs (decomp 148a49d, requests K and T: the one-player HUD, its markers and the
   pre-race meter). Not used yet: the race's HUD is drawn from its own cells (race_screen.c,
   k_hud_cells) and the pre-race meter by race_start_screen.c, both from game memory. */
void video_note_hud_run(uint8_t run, uint16_t vram_word) {
    assets_note_hud_run(run, vram_word);
}

void video_note_vs_panels(uint16_t vram_word, uint32_t rows) {
    (void)vram_word;
    assets_reset_word_run();
    assets_note_vs_panels(rows);
}

void video_upload_oam(uint16_t oam_word, uint32_t src, uint32_t size) {
    (void)oam_word;
    assets_note_oam(src, size);
}

/* A streamed upload comes as three calls (source, size, start); only its WRAM source and size
   are kept, joined here, and handed to the catalogue at the start. The mode and the target
   register are ignored, as are the upload destinations. */
static uint32_t g_stream_src[8];
static uint32_t g_stream_size[8];
static uint8_t g_stream_target[8];

void dma_stream_setup(int slot, uint8_t mode, uint8_t target, uint32_t src) {
    (void)mode;
    if (slot >= 0 && slot < 8) {
        g_stream_src[slot] = src;
        g_stream_target[slot] = target;
    }
}

void dma_stream_set_source(int slot, uint16_t src) {
    if (slot >= 0 && slot < 8) {
        g_stream_src[slot] = (g_stream_src[slot] & 0xFF0000u) | src;
    }
}

void dma_stream_size(int slot, uint32_t size) {
    if (slot >= 0 && slot < 8) {
        g_stream_size[slot] = size;
    }
}

void dma_stream_kick(uint8_t slots) {
    for (int slot = 0; slot < 8; ++slot) {
        if ((slots >> slot) & 1u) {
            if (g_stream_target[slot] == 0x18u || g_stream_target[slot] == 0x19u) {
                /* into video memory: at most a word a byte from the address the game set; one that
                   may reach the tile (or from no address seen) makes it unknown */
                const uint32_t n = g_stream_size[slot];
                if (!g_vram_addr_known || g_vram_hi + n > 0x10000u
                    || (g_vram_lo < LEFT_FIRST + LEFT_WORDS && g_vram_hi + n > LEFT_FIRST)) {
                    g_left_known = false;
                    g_vram_addr_known = false;
                } else {
                    g_vram_lo += n / 2u;
                    g_vram_hi += n;
                }
            }
            assets_note_stream(g_stream_src[slot], g_stream_size[slot]);
        }
    }
}
