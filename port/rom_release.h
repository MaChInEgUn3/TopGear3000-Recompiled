// SPDX-License-Identifier: GPL-3.0-or-later

/* The three releases of the game (USA, Japan, Europe) and the decomp's map from the USA ROM's
   places to the loaded release's (decomp jp-2: src/release.c, map/jp_map.txt, map/eu_map.txt;
   docs/releases-jp-eu.md). The decomp's C is written with the USA's addresses; on another
   release the platform hands it the map's pieces (g_rom_pieces) and the release (g_release).
   On the USA ROM nothing is set: every function of the decomp's map is the identity. */

#ifndef TG3000_ROM_RELEASE_H
#define TG3000_ROM_RELEASE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "tg3000.h"

#ifdef __cplusplus
extern "C" {
#endif

/* FNV-1a 32 of `n` bytes (the map's "# fnv1a" line is that of the other release's 1 MB ROM). */
uint32_t rom_fnv1a(const uint8_t* data, size_t n);

/* The bytes of a copier's header in front of a cartridge file of `file_size` bytes: 512 when
   the size is 512 past a multiple of 1024 (the .smc convention), else 0. */
size_t rom_copier_header_size(size_t file_size);

/* The release a 1 MB ROM says it is, from its header's region byte ($7FD9 in the file:
   $00 Japan, $02 Europe, anything else the USA's $01). A cross-check only: the release is
   known from the SHA-1. */
TgRelease rom_release_of_header(const uint8_t* rom);

const char* rom_release_name(TgRelease release);

/* Reads a map's text (`len` bytes, LF or CRLF): lines "usStart usEnd otherStart kind" in hex
   file offsets, kind code, data (equal bytes: same = true) or anchor; "#" lines are comments,
   one of them "# fnv1a XXXXXXXX". Writes at most `max` pieces to `out` (sorted by start, not
   overlapping, inside the 1 MB ROM on both sides, or the map is refused). Returns the number
   of pieces, or -1 with a reason in *err. *have_fnv says whether the checksum line was met. */
int rom_map_parse(const char* text, size_t len, TgRomPiece* out, int max, uint32_t* fnv,
                  bool* have_fnv, const char** err);

/* Sets the decomp's g_release and g_rom_pieces for a verified 1 MB ROM of `release`: the USA
   clears them; Japan and Europe load the map built into the program and check its checksum
   against `rom`. False (and a message in `err`) when the map is missing, broken or made for
   another ROM; the USA state is left then. */
bool rom_release_apply(const uint8_t* rom, TgRelease release, char* err, size_t err_size);

/* Tests only (TG3000_TEST_IDENTITY_MAP): on the USA ROM, a map of one range, the whole ROM to
   itself, so every branch the port takes on another release runs while every place stays the
   USA's: the pictures must not change. */
void rom_release_identity_for_tests(void);

/* The release last applied (TG3000_USA before any). */
TgRelease rom_release_current(void);

/* A port feature the loaded release cannot serve (its ROM source is not the USA's): written to
   stderr once per `what` (a string literal; compared by address). */
void rom_release_note_off(const char* what);
/* Any other note about the loaded release, written once per `what` (as above). */
void rom_release_note(const char* what);

/* True when the port's own read of the USA place `us` (`size` bytes) is the same bytes in the
   loaded release (tg3000_rom_range_same); else notes `what` off once and returns false. */
bool rom_release_same_or_off(uint32_t us, uint32_t size, const char* what);

/* A ROM source address the decomp hands the platform (an upload's, a colour block's), as the
   USA place among `keys` it stands for: the key whose tg3000_rom() it is (the decomp's rule for
   a place its code names), else a key equal to it (a place the decomp still names by its USA
   address), else `src` itself. On the USA ROM always `src`. The port's catalogues are keyed by
   USA places; reading the bytes stays with `src`. */
uint32_t rom_release_key(uint32_t src, const uint32_t* keys, size_t n);

#ifdef __cplusplus
}
#endif

#endif
