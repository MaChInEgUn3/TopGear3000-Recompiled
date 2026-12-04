// SPDX-License-Identifier: GPL-3.0-or-later

/* The releases and the decomp's USA -> release map: see rom_release.h. The map's reading is
   adapted from the decomp's bench loader (tools/bench/variant.c, variant_load, GPL-3.0-or-later),
   with the checks a player's file needs (order, bounds, the exact kind word). */

#include "rom_release.h"

#include <stdio.h>
#include <string.h>

enum { ROM_BYTES = 0x100000, MAX_PIECES = 4096 };

/* The decomp's maps, built into the program from extern/tg3000-decomp/map/ (CMakeLists.txt:
   generated/rom_maps.c): the decomp's text, no game data. */
extern const unsigned char tg3000_map_jp[];
extern const size_t tg3000_map_jp_size;
extern const unsigned char tg3000_map_eu[];
extern const size_t tg3000_map_eu_size;

static TgRomPiece g_pieces[MAX_PIECES];
static TgRelease g_current = TG3000_USA;

uint32_t rom_fnv1a(const uint8_t* data, size_t n) {
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < n; ++i) {
        h = (h ^ data[i]) * 16777619u;
    }
    return h;
}

size_t rom_copier_header_size(size_t file_size) {
    return (file_size % 1024u) == 512u ? 512u : 0u;
}

TgRelease rom_release_of_header(const uint8_t* rom) {
    const uint8_t region = rom[0x7FD9];
    return region == 0x00 ? TG3000_JAPAN : region == 0x02 ? TG3000_EUROPE : TG3000_USA;
}

const char* rom_release_name(TgRelease release) {
    switch (release) {
        case TG3000_USA: return "USA";
        case TG3000_JAPAN: return "Japan";
        case TG3000_EUROPE: return "Europe";
        default: return "unknown";
    }
}

/* One hex number at *p (no prefix); false when there is none or it is too long. */
static bool read_hex(const char** p, const char* end, uint32_t* out) {
    const char* s = *p;
    while (s < end && (*s == ' ' || *s == '\t')) ++s;
    uint32_t v = 0;
    int digits = 0;
    for (; s < end; ++s, ++digits) {
        const char c = *s;
        int d;
        if (c >= '0' && c <= '9') d = c - '0';
        else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
        else if (c >= 'A' && c <= 'F') d = c - 'A' + 10;
        else break;
        if (digits >= 8) return false;
        v = (v << 4) | (uint32_t)d;
    }
    if (digits == 0) return false;
    *p = s;
    *out = v;
    return true;
}

/* The next word at *p (spaces skipped): its start and length. */
static size_t read_word(const char** p, const char* end, const char** word) {
    const char* s = *p;
    while (s < end && (*s == ' ' || *s == '\t')) ++s;
    *word = s;
    while (s < end && *s != ' ' && *s != '\t') ++s;
    *p = s;
    return (size_t)(s - *word);
}

static bool word_is(const char* w, size_t n, const char* lit) {
    return n == strlen(lit) && memcmp(w, lit, n) == 0;
}

int rom_map_parse(const char* text, size_t len, TgRomPiece* out, int max, uint32_t* fnv,
                  bool* have_fnv, const char** err) {
    static const char* const k_fnv = "# fnv1a ";
    *have_fnv = false;
    *fnv = 0;
    *err = NULL;
    int count = 0;
    const char* p = text;
    const char* const end = text + len;
    while (p < end) {
        const char* eol = memchr(p, '\n', (size_t)(end - p));
        const char* line_end = eol != NULL ? eol : end;
        const char* next = eol != NULL ? eol + 1 : end;
        if (line_end > p && line_end[-1] == '\r') --line_end;
        const char* s = p;
        p = next;
        while (s < line_end && (*s == ' ' || *s == '\t')) ++s;
        if (s == line_end) continue;  /* an empty line */
        if (*s == '#') {
            const size_t n = strlen(k_fnv);
            if ((size_t)(line_end - s) > n && memcmp(s, k_fnv, n) == 0) {
                const char* h = s + n;
                uint32_t v;
                if (!read_hex(&h, line_end, &v)) {
                    *err = "the map's checksum line has no number";
                    return -1;
                }
                *fnv = v;
                *have_fnv = true;
            }
            continue;
        }
        uint32_t from, to, other;
        if (!read_hex(&s, line_end, &from) || !read_hex(&s, line_end, &to)
            || !read_hex(&s, line_end, &other)) {
            *err = "a map line is not three hex numbers and a kind";
            return -1;
        }
        const char* w;
        const size_t wn = read_word(&s, line_end, &w);
        bool same;
        if (word_is(w, wn, "data")) same = true;
        else if (word_is(w, wn, "code") || word_is(w, wn, "anchor")) same = false;
        else {
            *err = "a map line's kind is not code, data or anchor";
            return -1;
        }
        const char* rest;
        if (read_word(&s, line_end, &rest) != 0) {
            *err = "a map line has more than four fields";
            return -1;
        }
        if (from >= to || to > ROM_BYTES || other >= ROM_BYTES || other + (to - from) > ROM_BYTES) {
            *err = "a map range is empty or outside the 1 MB ROM";
            return -1;
        }
        if (count > 0 && from < out[count - 1].to) {
            *err = "the map's ranges are not in order or overlap";
            return -1;
        }
        if (count >= max) {
            *err = "the map has more ranges than the program keeps";
            return -1;
        }
        out[count].from = from;
        out[count].to = to;
        out[count].delta = (int32_t)other - (int32_t)from;
        out[count].same = same;
        ++count;
    }
    if (count == 0) {
        *err = "the map has no ranges";
        return -1;
    }
    return count;
}

bool rom_release_apply(const uint8_t* rom, TgRelease release, char* err, size_t err_size) {
    if (err_size > 0) err[0] = '\0';
    if (release == TG3000_USA) {
        g_rom_pieces = NULL;
        g_rom_piece_count = 0;
        g_release = TG3000_USA;
        g_current = TG3000_USA;
        return true;
    }
    const char* text = (const char*)(release == TG3000_JAPAN ? tg3000_map_jp : tg3000_map_eu);
    const size_t len = release == TG3000_JAPAN ? tg3000_map_jp_size : tg3000_map_eu_size;
    const char* name = release == TG3000_JAPAN ? "map/jp_map.txt" : "map/eu_map.txt";
    uint32_t want = 0;
    bool have = false;
    const char* why = NULL;
    const int count = rom_map_parse(text, len, g_pieces, MAX_PIECES, &want, &have, &why);
    if (count < 0) {
        snprintf(err, err_size, "the decomp's %s cannot be read: %s", name, why);
        return false;
    }
    const uint32_t sum = rom_fnv1a(rom, ROM_BYTES);
    if (!have || want != sum) {
        snprintf(err, err_size,
                 "the decomp's %s was not made for this ROM (its FNV-1a %08X, the ROM's %08X)",
                 name, (unsigned)want, (unsigned)sum);
        return false;
    }
    if (rom_release_of_header(rom) != release) {
        snprintf(err, err_size, "the ROM's header region byte $%02X does not say %s",
                 (unsigned)rom[0x7FD9], rom_release_name(release));
        return false;
    }
    g_rom_pieces = g_pieces;
    g_rom_piece_count = count;
    g_release = release;
    g_current = release;
    return true;
}

TgRelease rom_release_current(void) { return g_current; }

static void note_once(const char* what, const char* tail) {
    static const char* seen[64];
    static int n_seen;
    for (int i = 0; i < n_seen; ++i) {
        if (seen[i] == what) return;
    }
    if (n_seen < (int)(sizeof seen / sizeof seen[0])) seen[n_seen++] = what;
    fprintf(stderr, "release %s: %s%s\n", rom_release_name(g_current), what, tail);
    fflush(stderr);
}

void rom_release_note_off(const char* what) {
    note_once(what, " is off (its ROM source is not the USA's)");
}

void rom_release_note(const char* what) {
    note_once(what, "");
}

bool rom_release_same_or_off(uint32_t us, uint32_t size, const char* what) {
    if (tg3000_rom_range_same(us, size)) return true;
    rom_release_note_off(what);
    return false;
}

uint32_t rom_release_key(uint32_t src, const uint32_t* keys, size_t n) {
    if (g_rom_pieces == NULL) return src;
    for (size_t i = 0; i < n; ++i) {
        if (keys[i] != 0u && tg3000_rom(keys[i]) == src) return keys[i];
    }
    for (size_t i = 0; i < n; ++i) {
        if (keys[i] == src) return keys[i];
    }
    return src;
}

void rom_release_identity_for_tests(void) {
    static const TgRomPiece whole = {0u, ROM_BYTES, 0, true};
    g_rom_pieces = &whole;
    g_rom_piece_count = 1;
}
