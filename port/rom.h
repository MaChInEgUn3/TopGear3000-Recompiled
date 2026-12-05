// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef TG3000_ROM_H
#define TG3000_ROM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "tg3000.h"

typedef enum {
    ROM_OK,
    ROM_NOT_FOUND,
    ROM_READ_ERROR,
    ROM_BAD_SIZE,
    ROM_BAD_HASH,
    ROM_BAD_MAP
} rom_status;

/* Reads a cartridge file: 1 MB, or 1 MB behind a 512-byte copier's header (dropped), whose
   SHA-1 is one of the three releases'. *out_release (may be NULL): which one. */
rom_status rom_load_release(const char* path, uint8_t** out_data, size_t* out_size,
                            TgRelease* out_release);
rom_status rom_load(const char* path, uint8_t** out_data, size_t* out_size);
/* True when the 1 MB `data` is one of the three releases (*release, may be NULL: which). */
bool rom_identify(const uint8_t* data, size_t size, TgRelease* release);
const char* rom_status_text(rom_status status);
void rom_free(uint8_t* data);
/* A copy of the 1 MB ROM in the program's own memory (the same address in every run, for the
   save state files); returns `data` itself when it is not 1 MB. */
const uint8_t* rom_fixed_copy(const uint8_t* data, size_t size);

#endif
