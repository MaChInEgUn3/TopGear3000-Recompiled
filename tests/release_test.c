// SPDX-License-Identifier: GPL-3.0-or-later

/* Unit tests of the releases' loading (port/rom.c, port/rom_release.c) and of the decomp's map
   functions over it (extern/tg3000-decomp/src/release.c). No ROM is needed: the checks that use
   the player's USA ROM (input/TG3000.sfc, as the game tests do) say SKIP when it is absent. */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "rom.h"
#include "rom_release.h"
#include "tg3000.h"

static int g_failures = 0;
static int g_checks = 0;

#define CHECK(cond)                                                                      \
    do {                                                                                 \
        ++g_checks;                                                                      \
        if (!(cond)) {                                                                   \
            ++g_failures;                                                                \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);              \
        }                                                                                \
    } while (0)

static void test_fnv(void) {
    /* the published FNV-1a 32 vectors */
    CHECK(rom_fnv1a((const uint8_t*)"", 0) == 0x811C9DC5u);
    CHECK(rom_fnv1a((const uint8_t*)"a", 1) == 0xE40C292Cu);
    CHECK(rom_fnv1a((const uint8_t*)"foobar", 6) == 0xBF9CF968u);
}

static void test_header_size(void) {
    CHECK(rom_copier_header_size(1048576u) == 0u);
    CHECK(rom_copier_header_size(1048576u + 512u) == 512u);
    CHECK(rom_copier_header_size(512u) == 512u);
    CHECK(rom_copier_header_size(1048577u) == 0u);
    CHECK(rom_copier_header_size(0u) == 0u);
}

static void test_region(void) {
    uint8_t* rom = (uint8_t*)calloc(0x100000u, 1u);
    CHECK(rom != NULL);
    if (rom == NULL) return;
    rom[0x7FD9] = 0x01;
    CHECK(rom_release_of_header(rom) == TG3000_USA);
    rom[0x7FD9] = 0x00;
    CHECK(rom_release_of_header(rom) == TG3000_JAPAN);
    rom[0x7FD9] = 0x02;
    CHECK(rom_release_of_header(rom) == TG3000_EUROPE);
    rom[0x7FD9] = 0x33;
    CHECK(rom_release_of_header(rom) == TG3000_USA);
    free(rom);
}

static int parse(const char* text, TgRomPiece* out, int max, uint32_t* fnv, bool* have,
                 const char** err) {
    return rom_map_parse(text, strlen(text), out, max, fnv, have, err);
}

static void test_map_parse(void) {
    TgRomPiece p[8];
    uint32_t fnv = 0;
    bool have = false;
    const char* err = NULL;
    /* CRLF, comments, an empty line, the checksum line, the three kinds */
    const char* ok =
        "# US offset range -> other ROM offset\r\n"
        "# fnv1a 0b534fab  (the other ROM's)\r\n"
        "\r\n"
        "000000 00009E 000000 code\r\n"
        "0000A0 0000E4 0000A8 data\r\n"
        "008000 008010 007FF0 anchor\r\n"
        "0FF422 100000 0FF422 data";  /* no line end at the end */
    CHECK(parse(ok, p, 8, &fnv, &have, &err) == 4);
    CHECK(have && fnv == 0x0B534FABu);
    CHECK(p[0].from == 0x000000u && p[0].to == 0x00009Eu && p[0].delta == 0 && !p[0].same);
    CHECK(p[1].from == 0x0000A0u && p[1].delta == 8 && p[1].same);
    CHECK(p[2].delta == -0x10 && !p[2].same);
    CHECK(p[3].to == 0x100000u && p[3].same);

    /* no checksum line: parsed, the caller refuses it */
    CHECK(parse("000000 000010 000000 code\n", p, 8, &fnv, &have, &err) == 1 && !have);

    /* refused maps */
    CHECK(parse("000000 000010 000000 dato\n", p, 8, &fnv, &have, &err) == -1 && err != NULL);
    CHECK(parse("000000 000010 000000 datum\n", p, 8, &fnv, &have, &err) == -1);
    CHECK(parse("000000 000010 000000\n", p, 8, &fnv, &have, &err) == -1);
    CHECK(parse("000000 000010 000000 code x\n", p, 8, &fnv, &have, &err) == -1);
    CHECK(parse("000010 000010 000000 code\n", p, 8, &fnv, &have, &err) == -1);      /* empty */
    CHECK(parse("0FFFF0 100010 000000 code\n", p, 8, &fnv, &have, &err) == -1);      /* past 1 MB */
    CHECK(parse("000000 000010 0FFFF8 code\n", p, 8, &fnv, &have, &err) == -1);      /* other side */
    CHECK(parse("000020 000030 000000 code\n000000 000010 000000 code\n", p, 8, &fnv, &have, &err)
          == -1);                                                                    /* order */
    CHECK(parse("000000 000030 000000 code\n000020 000040 000000 code\n", p, 8, &fnv, &have, &err)
          == -1);                                                                    /* overlap */
    CHECK(parse("# fnv1a zz\n000000 000010 000000 code\n", p, 8, &fnv, &have, &err) == -1);
    CHECK(parse("# only a comment\n", p, 8, &fnv, &have, &err) == -1);
    CHECK(parse("000000 000010 000000 code\n000010 000020 000000 code\n", p, 1, &fnv, &have, &err)
          == -1);                                                                    /* too many */
}

/* The maps built into the program are the decomp's, whole (counts and checksums of the pinned
   map/jp_map.txt and map/eu_map.txt, decomp 014e54f). */
extern const unsigned char tg3000_map_jp[];
extern const size_t tg3000_map_jp_size;
extern const unsigned char tg3000_map_eu[];
extern const size_t tg3000_map_eu_size;

static void test_built_in_maps(void) {
    static TgRomPiece p[4096];
    uint32_t fnv = 0;
    bool have = false;
    const char* err = NULL;
    const int jp = rom_map_parse((const char*)tg3000_map_jp, tg3000_map_jp_size, p, 4096, &fnv,
                                 &have, &err);
    CHECK(jp == 977 && have && fnv == 0xA5A3BE1Fu);
    const int eu = rom_map_parse((const char*)tg3000_map_eu, tg3000_map_eu_size, p, 4096, &fnv,
                                 &have, &err);
    CHECK(eu == 750 && have && fnv == 0x0B534FABu);
    if (jp < 0 || eu < 0) fprintf(stderr, "map: %s\n", err ? err : "?");
}

/* rom_release_apply refuses a ROM its map was not made for, and leaves the USA state. */
static void test_apply(void) {
    uint8_t* rom = (uint8_t*)calloc(0x100000u, 1u);
    CHECK(rom != NULL);
    if (rom == NULL) return;
    char err[256];
    rom[0x7FD9] = 0x00;
    CHECK(!rom_release_apply(rom, TG3000_JAPAN, err, sizeof err));
    CHECK(strstr(err, "jp_map.txt") != NULL && strstr(err, "FNV-1a") != NULL);
    CHECK(g_rom_pieces == NULL && g_release == TG3000_USA);
    rom[0x7FD9] = 0x02;
    CHECK(!rom_release_apply(rom, TG3000_EUROPE, err, sizeof err));
    CHECK(strstr(err, "eu_map.txt") != NULL);
    CHECK(g_rom_pieces == NULL && g_release == TG3000_USA);
    CHECK(rom_release_apply(rom, TG3000_USA, err, sizeof err));
    CHECK(g_rom_pieces == NULL && g_rom_piece_count == 0 && g_release == TG3000_USA);
    CHECK(rom_release_current() == TG3000_USA);
    free(rom);
}

/* The decomp's map functions over a parsed map: the identity without one; with one, a USA place
   moves by its piece's delta, its $80 mirror bit kept, and only "data" ranges are the same. */
static void test_decomp_functions(void) {
    CHECK(tg3000_rom(0x8AC363u) == 0x8AC363u);
    CHECK(tg3000_rom_us(0x8AC36Bu) == 0x8AC36Bu);
    CHECK(tg3000_rom_range_same(0x84A2DBu, 64u));
    CHECK(code_us(0x80, 0xFC5Fu) == 0xFC5Fu);

    static TgRomPiece p[8];
    uint32_t fnv = 0;
    bool have = false;
    const char* err = NULL;
    const char* map =
        "# fnv1a 00000000\n"
        "007C14 007D07 007C45 code\n"   /* $80:FC14-$80:FD06, +$31 (JP's NMI hooks) */
        "020000 02231B 020000 data\n"   /* $84:8000-$84:A31A, the same place */
        "0542C7 054421 0542CF code\n";  /* $8A:C2C7-$8A:C420, +8 */
    const int n = parse(map, p, 8, &fnv, &have, &err);
    CHECK(n == 3);
    if (n != 3) return;
    g_rom_pieces = p;
    g_rom_piece_count = n;
    CHECK(tg3000_rom(0x80FC5Fu) == 0x80FC90u);
    CHECK(tg3000_rom(0x00FC5Fu) == 0x00FC90u);     /* the mirror bit kept */
    CHECK(tg3000_rom16(0x80FC5Fu) == 0xFC90u);
    CHECK(code_us(0x80, 0xFC90u) == 0xFC5Fu);
    CHECK(tg3000_rom(0x8AC363u) == 0x8AC36Bu);
    CHECK(tg3000_rom_us(0x8AC36Bu) == 0x8AC363u);
    CHECK(tg3000_rom(0x7E2000u) == 0x7E2000u);     /* work RAM: unchanged */
    CHECK(tg3000_rom_range_same(0x84A2DBu, 64u));  /* in the data range */
    CHECK(!tg3000_rom_range_same(0x84A2F0u, 0x100u)); /* runs past it */
    CHECK(!tg3000_rom_range_same(0x8AC363u, 2u));  /* code: never "the same bytes" */
    CHECK(!tg3000_rom_range_same(0x908000u, 2u));  /* in no range */
    g_rom_pieces = NULL;
    g_rom_piece_count = 0;
}

static bool write_file(const char* path, const uint8_t* data, size_t n) {
    FILE* f = fopen(path, "wb");
    if (f == NULL) return false;
    const bool ok = fwrite(data, 1, n, f) == n;
    return fclose(f) == 0 && ok;
}

/* rom_load_release: sizes, the copier's header, an unknown ROM, and (with the player's USA ROM)
   the same ROM behind a 512-byte header. */
static void test_load(const char* dir) {
    char path[1024];
    snprintf(path, sizeof path, "%s/release_test_rom.bin", dir);
    uint8_t* data = NULL;
    size_t size = 0;
    TgRelease rel = TG3000_JAPAN;

    CHECK(rom_load_release("release_test_no_such_file.sfc", &data, &size, &rel) == ROM_NOT_FOUND);

    uint8_t* buf = (uint8_t*)calloc(0x100000u + 512u + 1u, 1u);
    CHECK(buf != NULL);
    if (buf == NULL) return;
    /* zeros: the right sizes, an unknown ROM */
    CHECK(write_file(path, buf, 0x100000u));
    CHECK(rom_load_release(path, &data, &size, &rel) == ROM_BAD_HASH && data == NULL);
    CHECK(write_file(path, buf, 0x100000u + 512u));
    CHECK(rom_load_release(path, &data, &size, &rel) == ROM_BAD_HASH);
    CHECK(write_file(path, buf, 0x100000u + 1u));
    CHECK(rom_load_release(path, &data, &size, &rel) == ROM_BAD_SIZE);
    CHECK(write_file(path, buf, 0x100000u + 513u));
    CHECK(rom_load_release(path, &data, &size, &rel) == ROM_BAD_SIZE);
    CHECK(write_file(path, buf, 0x80000u));
    CHECK(rom_load_release(path, &data, &size, &rel) == ROM_BAD_SIZE);
    CHECK(strstr(rom_status_text(ROM_BAD_HASH), "Japanese") != NULL);

    uint8_t* usa = NULL;
    size_t usa_size = 0;
    TgRelease usa_rel = TG3000_JAPAN;
    if (rom_load_release("input/TG3000.sfc", &usa, &usa_size, &usa_rel) == ROM_OK) {
        CHECK(usa_size == 0x100000u && usa_rel == TG3000_USA);
        CHECK(rom_identify(usa, usa_size, NULL));
        CHECK(rom_release_of_header(usa) == TG3000_USA);
        memset(buf, 0xA5, 512u);  /* a copier's header: its bytes are not looked at */
        memcpy(buf + 512u, usa, 0x100000u);
        CHECK(write_file(path, buf, 0x100000u + 512u));
        rel = TG3000_JAPAN;
        CHECK(rom_load_release(path, &data, &size, &rel) == ROM_OK);
        CHECK(data != NULL && size == 0x100000u && rel == TG3000_USA
              && memcmp(data, usa, 0x100000u) == 0);
        rom_free(data);
        data = NULL;
        /* one byte changed: no longer any release */
        buf[512u + 0x1234u] ^= 0x01u;
        CHECK(write_file(path, buf, 0x100000u + 512u));
        CHECK(rom_load_release(path, &data, &size, &rel) == ROM_BAD_HASH);
        rom_free(usa);
    } else {
        printf("SKIP the USA ROM's checks (input/TG3000.sfc not found)\n");
    }
    remove(path);
    free(buf);
}

int main(int argc, char** argv) {
    const char* dir = argc > 1 ? argv[1] : ".";
    test_fnv();
    test_header_size();
    test_region();
    test_map_parse();
    test_built_in_maps();
    test_apply();
    test_decomp_functions();
    test_load(dir);
    printf("%s: %d checks, %d failed\n", g_failures ? "FAIL" : "PASS", g_checks, g_failures);
    return g_failures ? 1 : 0;
}
