// SPDX-License-Identifier: GPL-3.0-or-later

/* The password vault (QoL, the save's stand-in; docs/DECISIONS.md, "The password vault"): each
   password the game shows is kept, read from the game's memory (read only: it never changes what
   the game does).

   The game shows a password at the end of a system (boot.c: top_after_title, TOP_PASSWORD) with
   password_show ($8A:BE2E). Its password_show_text sets the menus' NMI ($0008 = $FC5F), packs the
   progress (password_pack, the fields of $8A:CF61), writes the letters at $0D40 (password_encode,
   from the 32-letter alphabet at $8A:BC5F) and a copy with a space after every fourth letter at
   $0D60 (string_space_fours), which it prints. $0D40 is also the password entry's typed text and
   a race's line table, so a password counts only on the password display itself (the port's
   menu_screen_active names it password_show, which needs $0008 = $FC5F: set by the text step,
   after password_show_open set $8934) and only when $0D60 is $0D40 spaced, every letter from the
   alphabet. Once per display.

   Kept with it: the date and time, the track the password continues at ($0444: track_next has
   run, so it is the next system's first track) and its system ($84:A240 + track), player 1's
   money ($038E/$0390, decimal, as the display left it) and the difficulty ($03DC bits 8-9).

   A player's session appends each one to passwords.txt next to the program (UTF-8); tests and
   replays never touch the file (--password-trace prints instead). */

#ifndef TG3000_PASSWORD_VAULT_H
#define TG3000_PASSWORD_VAULT_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    char when[24];        /* "2026-12-04 11:32" (local time) */
    char password[48];    /* as the game showed it, spaced */
    char where[72];       /* the system and the track it continues at: "ZOSMAR: HAAHE" */
    char money[24];       /* "123,456 credits" */
    char difficulty[12];  /* "Medium" */
} vault_entry;

/* A player's session: read passwords.txt next to the program and append to it from now on. */
void password_vault_use_file(void);
/* Tests: --password-trace (each password printed, no file). */
void password_vault_set_trace(bool on);
/* Once a refresh, before the game's frame code (frame.c). Nothing at all unless one of the two
   above was called. */
void password_vault_frame(unsigned long frame);
/* The passwords kept, newest first (i = 0). */
int password_vault_count(void);
const vault_entry* password_vault_entry(int i);

#ifdef __cplusplus
}
#endif

#endif
