// SPDX-License-Identifier: GPL-3.0-or-later

/* The port's own texts in the player's language: the in-game menu, its notices on the picture and
   the boxes at the start. The code holds them in English; menu_text.c has the Portuguese (Brazil)
   of each. The game's own texts are the cartridge's and are never touched, and neither is what
   goes to the terminal, tg3000.ini or a debug report's own lines. */

#ifndef TG3000_MENU_TEXT_H
#define TG3000_MENU_TEXT_H

#include <stdbool.h>

/* [game] menu_language */
enum { MENU_LANGUAGE_AUTO, MENU_LANGUAGE_EN, MENU_LANGUAGE_PT, MENU_LANGUAGE_COUNT };
extern const char* const menu_language_names[MENU_LANGUAGE_COUNT]; /* auto, en, pt */

/* The language from now on (English until the first call); auto: Portuguese when it comes first
   in the system's list of preferred languages, English otherwise. */
void menu_text_use(int language);
/* The one in use: MENU_LANGUAGE_EN or MENU_LANGUAGE_PT. */
int menu_text_language(void);

/* The text in the language in use: `en` itself in English, or when it has no translation (a name,
   a number). A printf format keeps its conversions (menu_text_check). */
#if defined(__GNUC__)
__attribute__((format_arg(1)))
#endif
const char* tr(const char* en);

/* Tests (--menu-text-check): no text twice or empty, each translation valid UTF-8 within Latin-1
   (the menu's font has it), and with the same printf conversions as its English. How many are
   wrong, each named on stdout. */
int menu_text_check(void);

#endif
