// SPDX-License-Identifier: GPL-3.0-or-later

/* The game's own secret codes: see game_codes.h. Reads the ROM only. */

#include "game_codes.h"

#include <string.h>

#include "rom_release.h"
#include "tg3000.h"

#define CODE_TABLE 0x8ACDABu

/* A star code's handler: LDA #track ($A9 nn nn), then into password_code_track ($8A:BE28).
   `handler` is the loaded release's word (read out of its table); the cases are the USA's
   (code_us, as the decomp's password_code_find does with the place it names). */
static game_code_kind kind_of(uint16_t handler, uint16_t* track) {
    switch (code_us(0x8A, handler)) {
        case 0xC004: return GAME_CODE_CREDITS;
        case 0xC01D: return GAME_CODE_NO_FAIL;
        case 0xC018: return GAME_CODE_PARTS;
        case 0xC013: return GAME_CODE_TRACK_SELECT;
        case 0xBD9D: return GAME_CODE_RELAX;
        default: break;
    }
    const uint32_t at = 0x8A0000u | handler;
    if (rom8(at) == 0xA9) {
        *track = rom16(at + 1u);
        return GAME_CODE_STAR;
    }
    return GAME_CODE_OTHER;
}

int game_codes_read(game_code* out, int max) {
    /* The table where the decomp's password_code_find reads it (tg3000_rom($8A:CDAB)). On another
       release it is listed only when the decomp's map holds the whole table as the USA's bytes
       (Europe); the Japanese table lies in no range of the map (its place is only the nearest
       range's guess), so the list stays empty there. */
    const uint32_t table = tg3000_rom(CODE_TABLE);
    int n = 0;
    int stars = 0;
    uint32_t x = 0;
    while (n < max && x < 0x400u) {
        const uint16_t handler = rom16(table + x);
        if (handler == 0) {
            break;
        }
        x += 2;
        game_code* c = &out[n];
        memset(c, 0, sizeof *c);
        size_t len = 0;
        for (uint8_t b; (b = rom8(table + x)) != 0 && x < 0x400u; ++x) {
            const char ch = (char)(b ^ 0x9A);
            if (len + 1 < sizeof c->text) {
                c->text[len++] = (ch >= 0x20 && ch < 0x7F) ? ch : '?';
            }
        }
        ++x;  /* the 0 */
        c->kind = kind_of(handler, &c->track);
        if (c->kind == GAME_CODE_STAR) {
            c->system = ++stars;
        }
        ++n;
    }
    /* the walk's bytes, its final 0 word included */
    if (!rom_release_same_or_off(CODE_TABLE, x + 2u, "the Codes tab (the game's code table)")) {
        return 0;
    }
    return n;
}
