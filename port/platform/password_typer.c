// SPDX-License-Identifier: GPL-3.0-or-later

/* Typing a password in for the player: see password_typer.h. Reads the game's memory and the
   player's ROM; writes nothing but controller 1's buttons (port_input_set_typer). */

#include "password_typer.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "port.h"
#include "rom_release.h"
#include "savestate.h"
#include "screens.h"
#include "tg3000.h"
#include "very_hard_mod.h"

#define ALPHABET 0x8ABC5Fu  /* the password's 32 letters (password_decode's alphabet_index) */
#define GRID 0x8AC572u      /* the entry's letters, 12 a row (password_press_a) */
#define TYPED 0x0D40u
#define COUNT 0x0180u       /* D+$80 */
#define AT_X 0x0D80u
#define AT_Y 0x0D68u
#define TARGET_X 0x0D88u
#define TARGET_Y 0x0D90u

/* controller 1's bits as the game reads them (password_pad_right..down, password_press_a) */
#define BTN_RIGHT 0x0100u
#define BTN_LEFT 0x0200u
#define BTN_DOWN 0x0400u
#define BTN_UP 0x0800u
#define BTN_A 0x0080u

#define LAST_COLUMN 12  /* SPACE, DEL, EXIT: x = $64 */
#define ROW_DEL 1
#define ROW_EXIT 2
/* Refreshes with no step forward (a cursor move, a letter) before the typer gives up: a glide is
   20 refreshes at most (the last column's 40 pixels at 2 a frame). */
#define STALL_REFRESHES 120

static bool g_active = false;
static char g_text[PASSWORD_TYPER_MAX + 1];
static size_t g_len = 0;
static uint16_t g_last = 0;          /* the buttons pressed at the last refresh; a release follows */
static bool g_exit_sent = false;     /* A pressed on EXIT */
static uint16_t g_menu_before = 0;   /* D+$6C when EXIT was pressed: + 1 for a valid password */
static uint16_t g_seen_x = 0, g_seen_y = 0, g_seen_count = 0;
static unsigned long g_start = 0, g_progress = 0;
static unsigned g_presses = 0;

static bool g_requested = false;
static char g_request[256];
/* --password-type TEXT FRAME (tests), in the order given; each waits for its frame and then for
   the screen */
#define TESTS_MAX 4
static int g_tests = 0;
static int g_test_next = 0;
static unsigned long g_test_frame[TESTS_MAX];
static char g_test_text[TESTS_MAX][64];

/* The USA's and Europe's cartridges only: the Japanese password screen and alphabet differ and
   are not checked; on Europe the alphabet and the grid must be the USA's bytes where the decomp's
   map puts them (rom_release_same_or_off). */
static bool release_ok(void) {
    if (rom_release_current() == TG3000_JAPAN) {
        rom_release_note_off("typing a password in (the Japanese PASSWORD screen is not checked)");
        return false;
    }
    return rom_release_same_or_off(ALPHABET, 32u, "typing a password in (the password alphabet)")
           && rom_release_same_or_off(GRID, 48u, "typing a password in (the entry's letter grid)");
}

bool password_typer_parse(const char* in, char* out, size_t n) {
    if (in == NULL || n < PASSWORD_TYPER_MAX + 1 || !release_ok()) {
        return false;
    }
    char alphabet[32];
    for (uint32_t i = 0; i < 32u; ++i) {  /* where the decomp's password code reads it */
        alphabet[i] = (char)bus_rd8(tg3000_rom(ALPHABET) + i);
    }
    size_t len = 0;
    for (const unsigned char* p = (const unsigned char*)in; *p != '\0'; ++p) {
        if (isspace(*p)) {
            continue;
        }
        const char c = (char)toupper(*p);
        if (len == PASSWORD_TYPER_MAX || memchr(alphabet, c, sizeof alphabet) == NULL) {
            return false;
        }
        out[len++] = c;
    }
    out[len] = '\0';
    return len >= 4;
}

/* The grid's column of a cursor x, its row of a y, or -1. */
static int column_of(uint16_t x) {
    if (x == 0x0064u) {
        return LAST_COLUMN;
    }
    const uint16_t d = (uint16_t)(x - 0xFF8Cu);
    return (d & 15u) == 0u && d <= 11u * 16u ? (int)(d >> 4) : -1;
}
static int row_of(uint16_t y) {
    const uint16_t d = (uint16_t)(y - 0x0064u);
    return d % 0x18u == 0u && d <= 3u * 0x18u ? (int)(d / 0x18u) : -1;
}

/* A letter's place on the grid, from the cartridge. */
static bool grid_find(char c, int* row, int* column) {
    for (int r = 0; r < 4; ++r) {
        for (int k = 0; k < 12; ++k) {
            const uint8_t g = bus_rd8(tg3000_rom(GRID) + (uint32_t)(12 * r + k));
            if (g != 0u && (char)g == c) {
                *row = r;
                *column = k;
                return true;
            }
        }
    }
    return false;
}

bool password_typer_screen_ready(void) {
    if (!release_ok()) {
        return false;
    }
    const int which = menu_screen_active();
    if (which < 0 || strcmp(menu_screen_name(which), "password_entry") != 0) {
        return false;
    }
    /* password_entry_ready's glide speeds: the typing loop (4/4/7 once EXIT is checked) */
    if (rd16(0x017Au) != 2u || rd16(0x017Cu) != 2u || rd16(0x017Eu) != 2u) {
        return false;
    }
    /* the cursor's target on the grid (where it is may be between two letters, gliding) */
    return rd16(COUNT) <= PASSWORD_TYPER_MAX && column_of(rd16(TARGET_X)) >= 0 && row_of(rd16(TARGET_Y)) >= 0;
}

void password_typer_request(const char* text) {
    snprintf(g_request, sizeof g_request, "%s", text != NULL ? text : "");
    g_requested = true;
}

void password_typer_test(const char* text, unsigned long frame) {
    if (g_tests == TESTS_MAX) {
        return;
    }
    snprintf(g_test_text[g_tests], sizeof g_test_text[g_tests], "%s", text);
    g_test_frame[g_tests++] = frame;
}

bool password_typer_active(void) { return g_active; }

static void stop(void) {
    g_active = false;
    g_last = 0;
    g_exit_sent = false;
    port_input_set_typer(false, 0);
}

void password_typer_cancel(unsigned long frame, void* window, const char* why) {
    if (!g_active) {
        return;
    }
    stop();
    char text[96];
    snprintf(text, sizeof text, "password typing stopped (%s)", why);
    savestate_notify(window, frame, text);
}

static void start(const char* text, unsigned long frame) {
    snprintf(g_text, sizeof g_text, "%s", text);
    g_len = strlen(g_text);
    g_active = true;
    g_last = 0;
    g_exit_sent = false;
    g_presses = 0;
    g_start = frame;
    g_progress = frame;
    g_seen_x = rd16(TARGET_X);
    g_seen_y = rd16(TARGET_Y);
    g_seen_count = rd16(COUNT);
    printf("password type: start frame %lu \"%s\" (%u typed already)\n", frame, g_text, (unsigned)g_seen_count);
    fflush(stdout);
}

/* A request: the text checked first, then the screen. */
static void take_request(const char* text, unsigned long frame, void* window) {
    char letters[PASSWORD_TYPER_MAX + 1];
    if (!release_ok()) {
        savestate_notify(window, frame, "Typing a password in: USA and European cartridges only");
        return;
    }
    if (!password_typer_parse(text, letters, sizeof letters)) {
        savestate_notify(window, frame, "Not a password");
        return;
    }
    if (!password_typer_screen_ready()) {
        savestate_notify(window, frame, "Not on the PASSWORD screen");
        return;
    }
    start(letters, frame);
}

static uint32_t bcd16(uint16_t v) {
    return (uint32_t)((v >> 12) & 15) * 1000u + ((v >> 8) & 15) * 100u + ((v >> 4) & 15) * 10u + (v & 15);
}

/* The refresh after A on EXIT: the game's password_entry_check has run. */
static void finish(unsigned long frame) {
    const bool valid = rd16(0x016Cu) != g_menu_before;  /* password_entry_check: D+$6C + 1 */
    const uint32_t money = bcd16(rd16(0x0390u)) * 10000u + bcd16(rd16(0x038Eu));
    printf("password type: entered frame %lu \"%s\" %s track %u money %lu difficulty %u (%lu refreshes, %u presses)\n",
           frame, g_text, valid ? "accepted" : "refused", (unsigned)rd16(0x0444u), (unsigned long)money,
           very_hard_difficulty(), frame - g_start, g_presses);
    fflush(stdout);
    stop();
}

/* One step on each axis that is free, toward (gc, gr) from (tc, tr), never one the game would
   refuse (password_cursor_right: not past `!`; password_cursor_down: the last row has three). The
   d-pad is read right, left, up, down; this only looks at the cursor before the frame. */
static uint16_t moves(int tc, int tr, int gc, int gr, bool x_free, bool y_free) {
    uint16_t press = 0;
    if (x_free && tc != gc) {
        if (gc < tc) {
            press |= BTN_LEFT;
        } else if (!(tr == 3 && tc >= 2)) {
            press |= BTN_RIGHT;
        }
    }
    if (y_free && tr != gr) {
        if (gr < tr) {
            press |= BTN_UP;
        } else if (!(tr == 2 && tc >= 3)) {
            press |= BTN_DOWN;
        }
    }
    return press;
}

/* This refresh's buttons. */
static uint16_t step(unsigned long frame, void* window) {
    if (g_last != 0u) {  /* every press is released at the next refresh */
        g_last = 0;
        if (g_exit_sent) {
            if (rd16(0x017Au) != 2u) {
                finish(frame);
                return 0;
            }
            g_exit_sent = false;  /* not taken: tried again below at the next refresh */
        }
        return 0;
    }
    const uint16_t tx = rd16(TARGET_X), ty = rd16(TARGET_Y), count = rd16(COUNT);
    if (tx != g_seen_x || ty != g_seen_y || count != g_seen_count) {
        g_seen_x = tx;
        g_seen_y = ty;
        g_seen_count = count;
        g_progress = frame;
    }
    if (frame - g_progress > STALL_REFRESHES) {
        password_typer_cancel(frame, window, password_typer_screen_ready() ? "the game took no key" : "the screen closed");
        return 0;
    }
    if (!password_typer_screen_ready()) {
        return 0;
    }
    /* the goal: DEL while the text typed is not the start of ours, then the next letter, then EXIT */
    bool prefix = count <= g_len;
    for (uint16_t i = 0; prefix && i < count; ++i) {
        prefix = (char)rd8(TYPED + i) == g_text[i];
    }
    int goal_row = ROW_EXIT;
    int goal_col = LAST_COLUMN;
    if (!prefix) {
        goal_row = ROW_DEL;
    } else if (count < g_len && !grid_find(g_text[count], &goal_row, &goal_col)) {
        password_typer_cancel(frame, window, "a letter not on the grid");
        return 0;
    }
    const int tc = column_of(tx), tr = row_of(ty);
    /* An axis is there in this frame when its glide ends in this frame's step: the entry's frame
       (password_entry_frame) moves the cursor (sprite_frame) before it reads A and the d-pad. */
    const bool x_there = abs((int16_t)(uint16_t)(tx - rd16(AT_X))) <= (int)rd16(0x017Au);
    const bool y_there = abs((int16_t)(uint16_t)(ty - rd16(AT_Y))) <= (int)rd16(0x017Cu);
    uint16_t press = 0;
    if (tc == goal_col && tr == goal_row) {
        if (x_there && y_there) {  /* A reads where the cursor is, not where it goes */
            press = BTN_A;
            if (prefix && count == g_len) {
                g_exit_sent = true;
                g_menu_before = rd16(0x016Cu);
            } else if (prefix) {
                /* a letter: the d-pad toward the next one in the same frame (read after A) */
                int next_row = ROW_EXIT;
                int next_col = LAST_COLUMN;
                if (count + 1u < g_len) {
                    grid_find(g_text[count + 1u], &next_row, &next_col);
                }
                press |= moves(goal_col, goal_row, next_col, next_row, true, true);
            }
        }
    } else {
        press = moves(tc, tr, goal_col, goal_row, x_there, y_there);
    }
    if (press != 0u) {
        g_last = press;
        ++g_presses;
    }
    return press;
}

void password_typer_frame(unsigned long frame, void* window) {
    if (g_requested) {
        g_requested = false;
        stop();
        take_request(g_request, frame, window);
    }
    if (g_test_next < g_tests && !g_active && frame >= g_test_frame[g_test_next]) {
        char letters[PASSWORD_TYPER_MAX + 1];
        if (!password_typer_parse(g_test_text[g_test_next], letters, sizeof letters)) {
            ++g_test_next;
            savestate_notify(window, frame, "Not a password");
        } else if (password_typer_screen_ready()) {
            ++g_test_next;
            start(letters, frame);
        }
    }
    if (!g_active) {
        return;
    }
    const uint16_t press = step(frame, window);
    if (g_active) {
        port_input_set_typer(true, press);
    }
}
