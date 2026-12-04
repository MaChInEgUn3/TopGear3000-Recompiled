// SPDX-License-Identifier: GPL-3.0-or-later

/* The game's own secret codes: see game_codes.h. Reads the ROM only. */

#include "game_codes.h"

#include <string.h>

#include "tg3000.h"

#define CODE_TABLE 0x8ACDABu

/* A star code's handler: LDA #track ($A9 nn nn), then into password_code_track ($8A:BE28). */
static game_code_kind kind_of(uint16_t handler, uint16_t* track) {
    switch (handler) {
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
    int n = 0;
    int stars = 0;
    uint32_t x = 0;
    while (n < max && x < 0x400u) {
        const uint16_t handler = rom16(CODE_TABLE + x);
        if (handler == 0) {
            break;
        }
        x += 2;
        game_code* c = &out[n];
        memset(c, 0, sizeof *c);
        size_t len = 0;
        for (uint8_t b; (b = rom8(CODE_TABLE + x)) != 0 && x < 0x400u; ++x) {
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
    return n;
}
