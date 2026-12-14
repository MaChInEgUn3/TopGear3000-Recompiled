// SPDX-License-Identifier: GPL-3.0-or-later

/* Track and system names from the player's cartridge: see game_names.h. Reads the ROM only. */

#include "game_names.h"

#include "rom_release.h"
#include "tg3000.h"

/* The two name tables where the decomp's HUD reads them (hud.c: tg3000_rom($86:CEA7) and
   tg3000_rom($86:CEBF), then indexed); the strings they point to are the release's own. On a
   release whose tables are not the USA's bytes (Japan: its own text) the names are off, said
   once (docs/releases-jp-eu.md); Europe's are the USA's. */
static bool names_ok(void) {
    static const char what[] = "the track and system names";
    return rom_release_same_or_off(0x86CEA7u, 2u * GAME_SYSTEMS, what)
        && rom_release_same_or_off(0x86CEBFu, 2u * GAME_TRACKS, what);
}

static void rom_string(uint32_t pointer_at, char* buf, size_t n) {
    if (n == 0) {
        return;
    }
    if (!names_ok()) {
        buf[0] = '\0';
        return;
    }
    const uint32_t str = 0x860000u | bus_rd16(pointer_at);
    size_t i = 0;
    for (; i + 1 < n && i < 32; ++i) {
        const uint8_t c = bus_rd8((str & 0xFF0000u) | (uint16_t)(str + i));
        if (c == 0 || c < 0x20 || c >= 0x7F) {
            break;
        }
        buf[i] = (char)c;
    }
    buf[i] = '\0';
}

int game_track_system(unsigned track) {
    if (track >= GAME_TRACKS) {
        return -1;
    }
    const unsigned s = bus_rd8(0x84A240u + track);  /* (as race.c and boot.c: the same place in all three) */
    return s < GAME_SYSTEMS ? (int)s : -1;
}

void game_track_name(unsigned track, char* buf, size_t n) {
    if (track >= GAME_TRACKS) {
        if (n > 0) {
            buf[0] = '\0';
        }
        return;
    }
    rom_string(tg3000_rom(0x86CEBFu) + 2u * track, buf, n);
}

void game_system_name(unsigned system, char* buf, size_t n) {
    if (system >= GAME_SYSTEMS) {
        if (n > 0) {
            buf[0] = '\0';
        }
        return;
    }
    rom_string(tg3000_rom(0x86CEA7u) + 2u * system, buf, n);
}

const char* game_difficulty_name(unsigned difficulty) {
    switch (difficulty) {
        case 0: return "Easy";
        case 1: return "Medium";
        case 2: return "Hard";
        case 3: return "Very Hard";  /* the mod's (very_hard_mod.h) */
        default: return "?";
    }
}
