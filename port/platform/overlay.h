// SPDX-License-Identifier: GPL-3.0-or-later

/* The in-game menu (overlay.cpp, Dear ImGui): F10 opens and closes it over the game's picture.
   A tiny C API; the C++ stays in overlay.cpp. Never initialised in tests or replays (--frames,
   --movie, TG3000_HEADLESS, SDL's dummy video driver): then every call here does nothing, so no
   test changes (docs/DECISIONS.md, "The in-game menu (F10)").

   Order, once per screen refresh (frame.c):
     events: overlay_event() for each, then overlay_sync() once (the only point where the menu's
             choices change what the game reads: the input gate, the keys, the pause);
     picture: the game's picture, then overlay_frame() just before SDL_RenderPresent (it draws
             the menu and only queues what the player chose, for the next overlay_sync). */

#ifndef TG3000_OVERLAY_H
#define TG3000_OVERLAY_H

#include <SDL3/SDL.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Start the menu for this window and renderer. False (and nothing else happens) on failure. */
bool overlay_init(SDL_Window* window, SDL_Renderer* renderer);
void overlay_shutdown(void);
/* One event from the queue. True: the game must not see it (F10, Alt+Enter, Esc while the menu
   is open, and the keyboard and mouse while the menu is open). The quit event is never taken. */
bool overlay_event(const SDL_Event* event);
/* Apply what the events and the last overlay_frame queued (see above). */
void overlay_sync(void);
/* Draw the menu over the current picture (nothing when closed). */
void overlay_frame(void);
/* Whether the menu is open (as of the last overlay_sync). */
bool overlay_open(void);
/* Whether the player paused the game from the menu (as of the last overlay_sync). */
bool overlay_paused(void);

#ifdef __cplusplus
}
#endif

#endif
