// SPDX-License-Identifier: GPL-3.0-or-later

/* Picture filters (QoL): how the game's finished 256x224 picture is put on the window. They only
   change the presentation, never the picture the game drew (the tests' reads of it come first)
   nor anything the game does. Used only with the in-game menu running (a player's window, the
   picture at a whole scale k in window pixels: overlay_game_rect); tests and replays never use
   them. [game] picture_filter in tg3000.ini, the VIEW menu, or the Video tab.

   SHARP      each game pixel a k x k block (the original look; the default);
   SMOOTH     bilinear scaling (soft, like a blurry LCD);
   SCANLINES  sharp, with the lower part of each game line darkened (k >= 2);
   CRT        scanlines, a vertical red/green/blue phosphor mask and a faint glow. */

#ifndef TG3000_PRESENT_FILTER_H
#define TG3000_PRESENT_FILTER_H

#include <SDL3/SDL.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { PICTURE_SHARP, PICTURE_SMOOTH, PICTURE_SCANLINES, PICTURE_CRT, PICTURE_FILTER_COUNT };

/* The filters' names, as written in tg3000.ini ("sharp", "smooth", "scanlines", "crt"). */
extern const char* const present_filter_names[PICTURE_FILTER_COUNT];

/* Draw `game` into `dst` (window pixels, 256k x 224k) with `filter`. */
void present_filter_draw(SDL_Renderer* renderer, SDL_Texture* game, const SDL_FRect* dst, int filter);
/* Free the filters' textures (they are made again when needed). */
void present_filter_shutdown(void);

#ifdef __cplusplus
}
#endif

#endif
