// SPDX-License-Identifier: GPL-3.0-or-later

/* The password vault: see password_vault.h. Reads the game's memory and the player's ROM only. */

#include "password_vault.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "file_utf8.h"
#include "game_names.h"
#include "screens.h"
#include "tg3000.h"
#include "very_hard_mod.h"

#define VAULT_FILE "passwords.txt"
#define TEXT_MAX 30  /* the letters at $0D40: (bits / 5) + 3, about 22 for the game's fields */

static bool g_trace = false;
static bool g_file = false;
static bool g_shown = false;  /* this display's password already taken */
static vault_entry* g_list = NULL;  /* oldest first */
static int g_count = 0;
static int g_cap = 0;

static void file_path(char* path, size_t size) {
    const char* base = SDL_GetBasePath();
    snprintf(path, size, "%s%s", base != NULL ? base : "", VAULT_FILE);
}

static void add(const vault_entry* e) {
    if (g_count == g_cap) {
        const int cap = g_cap == 0 ? 16 : g_cap * 2;
        vault_entry* n = (vault_entry*)realloc(g_list, (size_t)cap * sizeof *n);
        if (n == NULL) {
            return;
        }
        g_list = n;
        g_cap = cap;
    }
    g_list[g_count++] = *e;
}

static void copy_field(char* dst, size_t n, const char* src, size_t len) {
    if (len >= n) {
        len = n - 1;
    }
    memcpy(dst, src, len);
    dst[len] = '\0';
}

/* One line of the file: "when | password | where | money | difficulty". */
static bool parse_line(char* line, vault_entry* e) {
    size_t n = strlen(line);
    while (n > 0 && (line[n - 1] == '\n' || line[n - 1] == '\r')) {
        line[--n] = '\0';
    }
    if (n == 0 || line[0] == '#') {
        return false;
    }
    char* field[5];
    size_t len[5];
    char* at = line;
    for (int i = 0; i < 5; ++i) {
        char* bar = i < 4 ? strstr(at, " | ") : NULL;
        if (i < 4 && bar == NULL) {
            return false;
        }
        field[i] = at;
        len[i] = bar != NULL ? (size_t)(bar - at) : strlen(at);
        at = bar != NULL ? bar + 3 : at;
    }
    memset(e, 0, sizeof *e);
    copy_field(e->when, sizeof e->when, field[0], len[0]);
    copy_field(e->password, sizeof e->password, field[1], len[1]);
    copy_field(e->where, sizeof e->where, field[2], len[2]);
    copy_field(e->money, sizeof e->money, field[3], len[3]);
    copy_field(e->difficulty, sizeof e->difficulty, field[4], len[4]);
    return e->password[0] != '\0';
}

void password_vault_use_file(void) {
    g_file = true;
    char path[1024];
    file_path(path, sizeof path);
    FILE* f = fopen_utf8(path, "r");
    if (f == NULL) {
        return;
    }
    char line[256];
    vault_entry e;
    while (fgets(line, sizeof line, f) != NULL) {
        if (parse_line(line, &e)) {
            add(&e);
        }
    }
    fclose(f);
}

void password_vault_set_trace(bool on) { g_trace = on; }

int password_vault_count(void) { return g_count; }

const vault_entry* password_vault_entry(int i) {
    if (i < 0 || i >= g_count) {
        return NULL;
    }
    return &g_list[g_count - 1 - i];
}

static uint32_t bcd16(uint16_t v) {
    return (uint32_t)((v >> 12) & 15) * 1000u + ((v >> 8) & 15) * 100u + ((v >> 4) & 15) * 10u + (v & 15);
}

static void credits_text(uint32_t v, char* out, size_t n) {
    char digits[16];
    const int len = snprintf(digits, sizeof digits, "%lu", (unsigned long)v);
    char buf[16];
    int o = 0;
    for (int i = 0; i < len && o < (int)sizeof buf - 2; ++i) {
        if (i > 0 && (len - i) % 3 == 0) {
            buf[o++] = ',';
        }
        buf[o++] = digits[i];
    }
    buf[o] = '\0';
    snprintf(out, n, "%s credits", buf);
}

/* The password on the display now, spaced as shown, or false. */
static bool read_shown(char* out, size_t n) {
    const int which = menu_screen_active();
    if (which < 0 || strcmp(menu_screen_name(which), "password_show") != 0) {
        return false;
    }
    char alphabet[33];
    for (int i = 0; i < 32; ++i) {
        /* where the decomp's password code reads it (tg3000_rom($8A:BC5F), then indexed) */
        alphabet[i] = (char)bus_rd8(tg3000_rom(0x8ABC5Fu) + (uint32_t)i);
    }
    alphabet[32] = '\0';
    char spaced[48];
    size_t s = 0;
    size_t len = 0;
    for (;; ++len) {
        if (len >= TEXT_MAX) {
            return false;  /* not a zero-ended password */
        }
        const char c = (char)rd8(0x0D40u + (uint32_t)len);
        if (c == 0) {
            break;
        }
        if (memchr(alphabet, c, 32) == NULL) {
            return false;
        }
        spaced[s++] = c;
        if (((len + 1) & 3) == 0) {
            spaced[s++] = ' ';
        }
    }
    spaced[s] = '\0';
    if (len < 4) {
        return false;
    }
    /* string_space_fours' copy, the text the display printed */
    for (size_t i = 0; i <= s; ++i) {
        if ((char)rd8(0x0D60u + (uint32_t)i) != spaced[i]) {
            return false;
        }
    }
    while (s > 0 && spaced[s - 1] == ' ') {
        spaced[--s] = '\0';
    }
    snprintf(out, n, "%s", spaced);
    return true;
}

static void append_file(const vault_entry* e) {
    char path[1024];
    file_path(path, sizeof path);
    FILE* f = fopen_utf8(path, "r");
    const bool fresh = f == NULL;
    if (f != NULL) {
        fclose(f);
    }
    f = fopen_utf8(path, "a");
    if (f == NULL) {
        fprintf(stderr, "%s: cannot write the password (%s)\n", VAULT_FILE, path);
        return;
    }
    if (fresh) {
        fprintf(f, "# Top Gear 3000 Recompiled: each password the game showed, oldest first. Written by the\n"
                   "# port (the in-game menu's Passwords section lists them); delete a line to forget it.\n"
                   "# date | password | where it continues | player 1's money when shown | difficulty\n");
    }
    fprintf(f, "%s | %s | %s | %s | %s\n", e->when, e->password, e->where, e->money, e->difficulty);
    fclose(f);
}

void password_vault_frame(unsigned long frame) {
    if (!g_trace && !g_file) {
        return;
    }
    char text[48];
    if (!read_shown(text, sizeof text)) {
        g_shown = false;
        return;
    }
    if (g_shown) {
        return;
    }
    g_shown = true;
    const unsigned track = rd16(0x0444);
    const int system = game_track_system(track);
    char track_name[33];
    char system_name[33];
    game_track_name(track, track_name, sizeof track_name);
    game_system_name(system < 0 ? 0xFFu : (unsigned)system, system_name, sizeof system_name);
    const uint32_t money = bcd16(rd16(0x0390)) * 10000u + bcd16(rd16(0x038E));
    const unsigned difficulty = very_hard_difficulty();

    vault_entry e;
    memset(&e, 0, sizeof e);
    snprintf(e.password, sizeof e.password, "%s", text);
    if (system >= 0) {
        snprintf(e.where, sizeof e.where, "%s: %s", system_name, track_name);
    } else {
        snprintf(e.where, sizeof e.where, "track $%04X", track);
    }
    credits_text(money, e.money, sizeof e.money);
    snprintf(e.difficulty, sizeof e.difficulty, "%s", game_difficulty_name(difficulty));
    if (g_trace) {
        printf("password: shown frame %lu \"%s\" track %u system %d money %lu difficulty %u (%s)\n", frame,
               e.password, track, system, (unsigned long)money, difficulty, e.where);
        fflush(stdout);
    }
    if (g_file) {
        const time_t now = time(NULL);
        const struct tm* t = localtime(&now);
        if (t != NULL) {
            strftime(e.when, sizeof e.when, "%Y-%m-%d %H:%M", t);
        }
        append_file(&e);
    } else {
        snprintf(e.when, sizeof e.when, "frame %lu", frame);  /* a trace run: the list only */
    }
    add(&e);
}
