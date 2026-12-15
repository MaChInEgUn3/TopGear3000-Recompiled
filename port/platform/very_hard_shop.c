// SPDX-License-Identifier: GPL-3.0-or-later

/* See very_hard_shop.h. A saved module (port/platform/savestate_*.ld). */

#include "very_hard_shop.h"

#include "port.h"
#include "settings.h"
#include "very_hard_items.h"
#include "very_hard_mod.h"
#include "whiteout_mod.h"

enum {
    OPEN = 0x036E,           /* the lists' open rows, a byte a list */
    JUMP = 6,                /* the cartridge's numbers: Jump, Attractor, Warp, Infra-red, White out */
    ATTRACTOR = 7,
    WARP = 8,
    INFRARED = 9,
    WHITEOUT = 10,
    INFRARED_PRICE = 40000,  /* (160,000 in the cartridge): it only changes the colours of six tracks */
};
enum { LISTS = 5, LEVELS = 6, ENTRY = 16 };  /* the parts' lists 1-5 and their rows, $10 bytes each */

/* The level each car came to the shop with, by player and list: the byte at $0393 + list has bit 7 once a
   part has been bought in this visit. */
static uint8_t s_came[2][LISTS];
static uint16_t s_entry[2];  /* the row whose price was asked last ($81:A89B + its entry) */

static uint32_t from_bcd(uint16_t high, uint16_t low) {
    uint32_t v = 0;
    const uint32_t word = (uint32_t)high << 16 | low;
    for (int k = 28; k >= 0; k -= 4) {
        v = v * 10u + ((word >> k) & 15u);
    }
    return v;
}

static uint32_t to_bcd(uint32_t v) {
    uint32_t word = 0;
    for (int k = 0; k < 32; k += 4, v /= 10u) {
        word |= (v % 10u) << k;
    }
    return word;
}

static uint32_t row_price(uint16_t entry) {
    const uint16_t p = rom16(0x81A89Bu + entry);
    return from_bcd(rom16(0x81A88Eu + p), rom16(0x81A890u + p));
}

/* The price of the row last asked for, in decimal words: less half of the part the car came with. */
static uint32_t trade_price(int player) {
    const uint16_t entry = s_entry[player];
    if (entry == rom16(0x81A892u + 2u * INFRARED)) {
        return to_bcd(INFRARED_PRICE);
    }
    const uint32_t full = row_price(entry);
    for (unsigned list = 0; list < LISTS; ++list) {
        const uint16_t first = rom16(0x81A892u + 2u * (list + 1u));
        const unsigned row = (uint16_t)(entry - first) / ENTRY;
        if (entry < first || row >= LEVELS || (entry - first) % ENTRY != 0) {
            continue;
        }
        const uint8_t now = rd8(0x0393u + list + (player != 0 ? 0x2Fu : 0u));
        if ((now & 0x80u) == 0) {
            s_came[player][list] = now;
        }
        if (row == s_came[player][list] || s_came[player][list] >= LEVELS) {
            return to_bcd(full);
        }
        const uint32_t old = row_price((uint16_t)(first + ENTRY * s_came[player][list])) / 2u;
        return to_bcd(full > old ? full - old : 0);
    }
    return to_bcd(full);  /* the items: one level each, nothing to trade */
}

/* The menu's lines in Very Hard: the Infra-red right after the Jump, White out after it. The shop's code goes
   by a list's number everywhere through three tables, so its tables are read as if the lists were in that
   order: line 6 Jump, 7 Infra-red, 8 White out, 9 Attractor, 10 Warp. */
static unsigned list_at(unsigned line) {
    switch (line) {
    case ATTRACTOR: return INFRARED;
    case WARP: return WHITEOUT;
    case INFRARED: return ATTRACTOR;
    case WHITEOUT: return WARP;
    default: return line;
    }
}

/* Whether the championship has opened a list by now (results_tally's steps: $036C / 4 of them done, hard's row
   of the table at $85:D590). */
static bool opened(unsigned list) {
    for (unsigned i = 0; i < rd16(0x036C) / 4u && i < 32u; ++i) {
        if (rom16(0x85D590u + 0x44u + 4u * i) == list) {
            return true;
        }
    }
    return false;
}

unsigned very_hard_shop_line(unsigned list) {
    for (unsigned line = 0; line <= WHITEOUT; ++line) {
        if (list_at(line) == list) {
            return line;
        }
    }
    return list;
}

void very_hard_shop_sync(void) {
    if (!very_hard_active() || settings_current()->cheat_shop_unlock || rd8(OPEN + JUMP) == 0) {
        return;
    }
    /* White out's count is left at 1 when it is already open (the White out mod raises it before the shop
       runs, cheats_shop_split): the menu stops at the first closed list, so it must not close here. */
    const unsigned whiteout = very_hard_shop_line(WHITEOUT);
    wr8(OPEN + very_hard_shop_line(INFRARED), 1);
    if (rd8(OPEN + whiteout) == 0) {
        wr8(OPEN + whiteout, 1);
    }
    wr8(OPEN + very_hard_shop_line(ATTRACTOR), opened(ATTRACTOR) ? 1 : 0);
    wr8(OPEN + very_hard_shop_line(WARP), opened(WARP) ? 1 : 0);
}

/* A table with a word a list, from `table`: the address for the line asked. */
static uint32_t by_line(uint32_t bus, uint32_t table) {
    const uint32_t line = (bus - table) / 2u;
    return bus >= table && line <= WHITEOUT && (bus - table) % 2u == 0 ? table + 2u * list_at((unsigned)line) : bus;
}

/* shop_level_marks lights the mark of an item owned by its line's own byte (shop_list_level, a switch): the
   read that comes right after the line's open rows goes to the byte of the list that is there. */
uint16_t port_vh_shop_rd16(uint32_t at) {
    static int s_next;  /* reads since the rows' */
    if (very_hard_active()) {
        static const uint16_t k_owned[5] = {0x0398, 0x0399, 0x039A, 0x039C, 0x039B};  /* the lists 6-10's */
        static unsigned s_line;
        if (at >= OPEN + JUMP && at <= OPEN + WHITEOUT) {
            s_line = (unsigned)(at - OPEN);
            s_next = 4;
        } else if (s_next > 0) {
            --s_next;
            const uint32_t own = k_owned[s_line - JUMP];
            if (at == own || at == own + 0x2Fu) {
                s_next = 0;
                return rd16(k_owned[list_at(s_line) - JUMP] + (at - own));
            }
        }
    }
    return rd16(at);
}

uint16_t port_vh_shop_rom16(uint32_t bus) {
    if (!very_hard_active()) {
        return rom16(bus);
    }
    bus = by_line(by_line(bus, 0x81A892u), tg3000_rom(0x80B371u));  /* the lists' rows, their names */
    const int player = port_in_second_task() ? 1 : 0;  /* two players: each shop runs in its own task */
    const uint16_t p = rom16(0x81A89Bu + s_entry[player]);
    if (bus == 0x81A88Eu + p) {
        return (uint16_t)(trade_price(player) >> 16);
    }
    if (bus == 0x81A890u + p) {
        return (uint16_t)trade_price(player);
    }
    if (bus >= 0x81A89Bu && bus < 0x81A89Bu + 0x0600u) {
        s_entry[player] = (uint16_t)(bus - 0x81A89Bu);
    }
    return rom16(bus);
}

/* very_hard_items.h: the race does not offer the Fuel pump, it works by itself. */
uint8_t port_vh_race_item_byte(uint8_t at) {
    return (at != 0 && very_hard_active() && !whiteout_mod_on()) ? 0 : at;
}
