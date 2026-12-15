// SPDX-License-Identifier: GPL-3.0-or-later

/* The in-game menu (overlay.cpp, Dear ImGui): a menu bar above the game's picture (F10 hides and
   shows it; the window grows by its height, the picture is never covered by it), its dropdowns and
   a centred settings panel (F1) over the dimmed picture. A tiny C API; the C++ stays in
   overlay.cpp. Never initialised in tests or replays (--frames,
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
/* One event from the queue. True: the game must not see it (F10, F1, Alt+Enter, and the keyboard
   and the controllers while the menu has the input). The quit event is never taken. */
bool overlay_event(const SDL_Event* event);
/* Apply what the events and the last overlay_frame queued (see above). */
void overlay_sync(void);
/* Draw the menu over the current picture (nothing when the bar is hidden and nothing is open). */
void overlay_frame(void);
/* Where the game's 256x224 picture goes in the window, in window pixels (below the bar, the
   largest whole scale that fits, centred). False when the menu is not running: then the
   renderer's logical presentation places it. */
bool overlay_game_rect(SDL_FRect* dst);
/* Whether the menu has the keyboard and the controllers (a dropdown or the panel open, a pause, a
   "press a key"), as of the last overlay_sync: the game then sees no button. With only the bar
   shown the game keeps them (the bar takes the mouse). */
bool overlay_open(void);
/* Whether the player paused the game from the menu (as of the last overlay_sync). */
bool overlay_paused(void);
/* A short notice on the game's picture for two seconds ("Saved to slot 3"), drawn even with the
   bar hidden (fullscreen). */
void overlay_toast(const char* text);
/* The preset of tg3000.ini could not be loaded at the start (slang_present_load false): the
   reason, in the player's language, on the picture and under Video > Picture filter. */
void overlay_preset_failed(void);
/* Developers (--menu-capture): from game frame `frame`, the bar, each dropdown, sub-menu and dialog,
   the keyboard's and the mouse's scripted steps, saved as BMPs in `dir` with a trace of the mouse
   scripts (dir/trace.txt; window pixels; never in a player's run). */
void overlay_capture_start(const char* dir, unsigned long frame);
/* Once a refresh, after overlay_frame and before the present (the pause's loop too). */
void overlay_capture_tick(unsigned long frame);

#ifdef __cplusplus
}
#endif

#endif
