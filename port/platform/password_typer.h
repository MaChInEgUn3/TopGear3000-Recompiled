// SPDX-License-Identifier: GPL-3.0-or-later

/* Typing a password in for the player (QoL, docs/DECISIONS.md, "The password vault"): on the
   game's own PASSWORD screen, Ctrl+V types the clipboard's password and the menu's vault types a
   kept one. Pure input: the port presses controller 1's buttons for the player (the d-pad over the
   letter grid, A on each letter, A on EXIT), one press and one release at a time, and the game's
   own code does everything else: its typing, its checks, its INVALID PASSWORD. Game memory is
   only read, to see where the cursor is and what is typed.

   The entry screen, from the decomp (src/password.c, password_entry $8A:B232):
   - the typed text at $0D40 (21 letters at most, password_type_char $8A:B403), their count at
     D+$80 ($0180); the grid's cursor: its target $0D88 (x) / $0D90 (y) and where it is now,
     $0D80 / $0D68, gliding 2 pixels a frame (sprite_frame $8A:A0F9, D+$7A/$7C = 2);
   - the grid, 12 letters a row from $8A:C572 (4 rows; the last has three), x = $FF8C + 16 * column,
     y = $64 + $18 * row; a 13th column (x = $64) holds SPACE, DEL and EXIT;
   - a d-pad move is taken only when that axis has arrived (password_pad_right..down); A types
     the letter under $0D80 on row $0D90 (password_press_a $8A:B339), DEL or EXIT under $0D80 /
     $0D68 (password_press_last_column $8A:B4A4);
   - the typing loop runs once password_entry_ready ($8A:B28C) set D+$7A/$7C/$7E = 2; EXIT's
     password_entry_check ($8A:B2CE) sets them to 4/4/7 and decodes the text: a valid password
     ($8A:BD25's checksum) is unpacked into $03DC, the money and $0444; else INVALID PASSWORD.

   USA and European cartridges only (the Japanese screen and alphabet are not checked).
   The typer's state is the port's (input), never saved with a state: a load cancels it. */

#ifndef TG3000_PASSWORD_TYPER_H
#define TG3000_PASSWORD_TYPER_H

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PASSWORD_TYPER_MAX 21  /* the entry's own limit ($8A:B403: $15 letters) */

/* `in` as the game's letters: spaces and other blanks dropped, upper case; false unless every
   letter is in the password alphabet ($8A:BC5F, read from the cartridge) and there are 4 to 21. */
bool password_typer_parse(const char* in, char* out, size_t n);

/* Whether the PASSWORD screen is taking letters now (the menu enables "Type in" by it). */
bool password_typer_screen_ready(void);

/* Ask to type `text` (Ctrl+V's clipboard, the menu's vault): taken at the next refresh, which
   shows "Not a password" or "Not on the PASSWORD screen" (savestate_notify) when it cannot. */
void password_typer_request(const char* text);
/* Tests (--password-type TEXT FRAME): the same request, from FRAME, as soon as the screen takes
   letters. */
void password_typer_test(const char* text, unsigned long frame);

/* Once a refresh, after the events and before the game's frame code reads the pads (frame.c):
   this refresh's buttons for controller 1. `window`: the SDL window for the notices. */
void password_typer_frame(unsigned long frame, void* window);

bool password_typer_active(void);
/* The player pressed a key or a button, or a state was loaded: stop now. */
void password_typer_cancel(unsigned long frame, void* window, const char* why);

#ifdef __cplusplus
}
#endif

#endif
