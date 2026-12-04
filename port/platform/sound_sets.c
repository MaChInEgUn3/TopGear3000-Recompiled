// SPDX-License-Identifier: GPL-3.0-or-later
//
// The game's sound sets as it hands them over (decomp 2d72646, request 4 step 2;
// docs/proposals/sound.md). Each scene change sends one set: a songs block, an instruments and
// settings block, the samples one by one, then the sample directory. The port keeps the songs,
// instruments and samples by ROLE (never as a copy of the sound CPU's memory); the directory is
// ignored (each sample arrives with its slot and loop). The native player (port/sound/sequencer.c)
// is handed the songs and instruments here; a new set resets it first.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "convert_audio.h"
#include "platform.h"
#include "port.h"
#include "savestate.h"
#include "sequencer.h"
#include "tg3000.h"

// Destinations that name a block's role (measured: docs/proposals/sound.md, notes on the 8 sets).
#define SOUND_DEST_SONGS 0x1600u
#define SOUND_DEST_INSTRUMENTS 0x0400u
// The sample directory arrives at the set's directory address (measured: $4000, $2000, $2500).
static int is_directory_dest(uint16_t d) { return d == 0x4000u || d == 0x2000u || d == 0x2500u; }

typedef struct {
    converted_sample pcm;
    uint16_t brr_size;
    uint16_t loop_offset;  // loop point as a byte offset into the BRR sample
    int present;
} port_sample;

static uint8_t* g_songs;
static uint16_t g_songs_size;
static uint8_t* g_instruments;
static uint16_t g_instruments_size;
static port_sample g_samples[32];
static int g_in_upload;

// The driver's start-up upload (decomp e966da4, request 4 step 1). The port runs no sound-CPU
// program, so the blocks are not kept; only the driver's left/right balance table (16 bytes at
// its address $1333 in the code block, notes/sound/SEQUENCER.md section 5.1) is read out of it,
// for the native player's volumes.
#define DRIVER_BALANCE_TABLE 0x1333u
#define DRIVER_BALANCE_SIZE 16u

void sound_boot_begin(void) {}
void sound_boot_start(uint16_t spc_entry) { (void)spc_entry; }
void sound_clear_ports(void) {}

void sound_boot_block(uint16_t spc_dest, uint32_t src, uint16_t size) {
    if (spc_dest <= DRIVER_BALANCE_TABLE &&
        (uint32_t)DRIVER_BALANCE_TABLE + DRIVER_BALANCE_SIZE <= (uint32_t)spc_dest + size) {
        uint8_t table[DRIVER_BALANCE_SIZE];
        for (unsigned i = 0; i < DRIVER_BALANCE_SIZE; ++i) {
            table[i] = bus_rd8(src + (uint32_t)(DRIVER_BALANCE_TABLE - spc_dest) + i);
        }
        sequencer_balance_loaded(table);
    }
}

const converted_sample* sound_set_sample(unsigned slot) {
    if (slot >= 32u || !g_samples[slot].present) return NULL;
    return &g_samples[slot].pcm;
}

static uint8_t* copy_bus(uint32_t src, uint16_t size) {
    uint8_t* p = (uint8_t*)state_heap_alloc(size ? size : 1u);
    if (p == NULL) port_fatal("sound: out of memory");
    for (uint16_t i = 0; i < size; ++i) p[i] = bus_rd8(src + i);
    return p;
}

void sound_upload_begin(void) {
    if (g_in_upload) port_fatal("sound: upload begun twice");
    g_in_upload = 1;
}

void sound_upload_end(void) {
    if (!g_in_upload) port_fatal("sound: upload ended without a begin");
    g_in_upload = 0;
}

void sound_upload_block(uint16_t spc_dest, uint32_t src, uint16_t size) {
    if (spc_dest == SOUND_DEST_SONGS) {
        // A new set starts with its songs: the player lets go of the previous set, then its
        // samples are forgotten.
        sequencer_new_set();
        for (int i = 0; i < 32; ++i) { state_heap_free(g_samples[i].pcm.pcm); memset(&g_samples[i], 0, sizeof g_samples[i]); }
        state_heap_free(g_songs);
        g_songs = copy_bus(src, size);
        g_songs_size = size;
        sequencer_songs_loaded(g_songs, g_songs_size);
    } else if (spc_dest == SOUND_DEST_INSTRUMENTS) {
        state_heap_free(g_instruments);
        g_instruments = copy_bus(src, size);
        g_instruments_size = size;
        sequencer_instruments_loaded(g_instruments, g_instruments_size);
    } else if (is_directory_dest(spc_dest)) {
        // ignored: every sample already came with its slot and loop
    } else {
        char msg[96];
        snprintf(msg, sizeof msg, "sound: a block for an unknown place $%04X", (unsigned)spc_dest);
        port_fatal(msg);
    }
}

void sound_upload_sample(uint8_t slot, uint16_t spc_dest, uint32_t src, uint16_t size, uint16_t spc_loop) {
    if (slot >= 32u) port_fatal("sound: sample slot out of the measured range");
    if (spc_loop < spc_dest || spc_loop > (uint32_t)spc_dest + size) {
        char msg[128];
        snprintf(msg, sizeof msg,
                 "sound: sample loop point outside the sample (slot %u dest $%04X size %u loop $%04X)",
                 (unsigned)slot, (unsigned)spc_dest, (unsigned)size, (unsigned)spc_loop);
        port_fatal(msg);
    }
    uint16_t loop_offset = (uint16_t)(spc_loop - spc_dest);
    uint8_t* brr = copy_bus(src, size);
    converted_sample conv;
    if (!convert_brr_to_pcm(brr, size, loop_offset, &conv)) {
        state_heap_free(brr);
        port_fatal("sound: invalid BRR sample or out of memory");
    }
    state_heap_free(brr);

    port_sample* s = &g_samples[slot];
    state_heap_free(s->pcm.pcm);
    s->pcm = conv;
    s->brr_size = size;
    s->loop_offset = loop_offset;
    s->present = 1;
}

void port_sound_print_set_summary(void) {
    unsigned count = 0;
    size_t total_pcm = 0;
    for (int i = 0; i < 32; ++i) {
        if (!g_samples[i].present) continue;
        ++count;
        total_pcm += g_samples[i].pcm.num_samples;
        printf("  slot %d: brr %u B, loop_off %u B, pcm %zu samples, loop_sample %zu, loops %d\n",
               i, (unsigned)g_samples[i].brr_size, (unsigned)g_samples[i].loop_offset,
               g_samples[i].pcm.num_samples, g_samples[i].pcm.loop_sample, g_samples[i].pcm.loops ? 1 : 0);
    }
    printf("sound set: songs %u B, instruments %u B, samples %u, total pcm %zu samples\n",
           (unsigned)g_songs_size, (unsigned)g_instruments_size, count, total_pcm);
    fflush(stdout);
}
