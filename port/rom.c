// SPDX-License-Identifier: GPL-3.0-or-later

#include "file_utf8.h"
#include "rom.h"
#include "rom_release.h"
#include "sha1.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { TG3000_ROM_SIZE = 1048576, TG3000_COPIER_HEADER = 512 };

/* The three releases' 1 MB ROMs (no copier header). USA: the port's reference. Japan and
   Europe: the decomp's docs/DECISIONS.md and map/jp_map.txt, map/eu_map.txt "# sha1" lines
   (decomp 014e54f, jp-1/jp-2). */
static const struct {
    TgRelease release;
    uint8_t sha1[20];
} k_releases[] = {
    {TG3000_USA, {0x05, 0x8a, 0xad, 0xf1, 0xee, 0x71, 0x9c, 0xb9, 0xe0, 0xc7,
                  0x33, 0x3e, 0x66, 0x57, 0x97, 0xf9, 0x90, 0xa6, 0x38, 0x1d}},
    {TG3000_JAPAN, {0x3e, 0x7f, 0x10, 0xe1, 0x30, 0x65, 0x42, 0x4a, 0x28, 0xc9,
                    0x38, 0x71, 0xb4, 0xa1, 0xe4, 0x58, 0x81, 0x7d, 0x75, 0x4c}},
    {TG3000_EUROPE, {0x77, 0x7d, 0x87, 0x32, 0x02, 0x3a, 0x30, 0x0a, 0x2c, 0x56,
                     0x6f, 0x2d, 0x48, 0xbc, 0x35, 0x4e, 0x0a, 0xa1, 0xda, 0x7e}},
};

bool rom_identify(const uint8_t* data, size_t size, TgRelease* release) {
    if (data == NULL || size != TG3000_ROM_SIZE) {
        return false;
    }
    uint8_t digest[20];
    sha1(data, size, digest);
    for (size_t i = 0; i < sizeof k_releases / sizeof k_releases[0]; ++i) {
        if (memcmp(digest, k_releases[i].sha1, sizeof digest) == 0) {
            if (release != NULL) {
                *release = k_releases[i].release;
            }
            return true;
        }
    }
    return false;
}

rom_status rom_load_release(const char* path, uint8_t** out_data, size_t* out_size,
                            TgRelease* out_release) {
    if (out_data == NULL || out_size == NULL || path == NULL) {
        return ROM_READ_ERROR;
    }
    *out_data = NULL;
    *out_size = 0;

    FILE* f = fopen_utf8(path, "rb");
    if (f == NULL) {
        return (errno == ENOENT) ? ROM_NOT_FOUND : ROM_READ_ERROR;
    }

    /* the largest file taken: the ROM behind a copier's header, and one byte to see more */
    enum { MOST = TG3000_ROM_SIZE + TG3000_COPIER_HEADER };
    uint8_t* buf = (uint8_t*)malloc(MOST);
    if (buf == NULL) {
        fclose(f);
        return ROM_READ_ERROR;
    }

    size_t total_read = 0;
    while (total_read < MOST) {
        size_t n = fread(buf + total_read, 1, MOST - total_read, f);
        if (n == 0) {
            break;
        }
        total_read += n;
    }

    if (ferror(f)) {
        free(buf);
        fclose(f);
        return ROM_READ_ERROR;
    }

    int extra = fgetc(f);
    if (ferror(f)) {
        free(buf);
        fclose(f);
        return ROM_READ_ERROR;
    }
    fclose(f);

    /* a copier's header (the European cartridge is commonly an .smc with one): dropped */
    const size_t header = rom_copier_header_size(total_read);
    if (extra != EOF || total_read - header != TG3000_ROM_SIZE) {
        free(buf);
        return ROM_BAD_SIZE;
    }
    if (header != 0) {
        memmove(buf, buf + header, TG3000_ROM_SIZE);
    }

    TgRelease release = TG3000_USA;
    if (!rom_identify(buf, TG3000_ROM_SIZE, &release)) {
        free(buf);
        return ROM_BAD_HASH;
    }

    if (out_release != NULL) {
        *out_release = release;
    }
    *out_data = buf;
    *out_size = TG3000_ROM_SIZE;
    return ROM_OK;
}

rom_status rom_load(const char* path, uint8_t** out_data, size_t* out_size) {
    return rom_load_release(path, out_data, out_size, NULL);
}

const char* rom_status_text(rom_status status) {
    switch (status) {
        case ROM_OK:
            return "ROM verified";
        case ROM_NOT_FOUND:
            return "ROM file not found";
        case ROM_READ_ERROR:
            return "Failed to read ROM file";
        case ROM_BAD_SIZE:
            return "Invalid ROM size (expected 1048576 bytes, or 1049088 with a 512-byte copier header)";
        case ROM_BAD_HASH:
            return "Invalid ROM SHA-1 (expected Top Gear 3000: the USA, Japanese or European cartridge)";
        case ROM_BAD_MAP:
            return "The decomp's map for this release does not fit the ROM";
        default:
            return "Unknown ROM error";
    }
}

void rom_free(uint8_t* data) {
    free(data);
}

/* The ROM the game reads, in the program's own memory: at the same address in every run, so a
   save state kept on disk can hold pointers into it (docs/DECISIONS.md, "Save states, phase 2"). */
static uint8_t s_rom_fixed[TG3000_ROM_SIZE];

const uint8_t* rom_fixed_copy(const uint8_t* data, size_t size) {
    if (data == NULL || size != TG3000_ROM_SIZE) {
        return data;
    }
    memcpy(s_rom_fixed, data, size);
    return s_rom_fixed;
}
