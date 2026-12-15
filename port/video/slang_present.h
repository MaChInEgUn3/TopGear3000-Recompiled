// SPDX-License-Identifier: GPL-3.0-or-later

/* RetroArch shader presets (librashader, loaded at run time): the finished 256x224 picture drawn
   through a player's .slangp preset. Off by default: [game] slang_preset in tg3000.ini, or
   --slang-preset FILE. The library (librashader.dll on Windows, librashader.so on Linux) is looked
   for next to the program first, then where the system looks, and loaded at run time: the program
   starts without it. The preset is drawn on a second, hidden OpenGL 3.3 context of our own (a
   hidden window), never the window's renderer, and comes back as an ordinary SDL texture the
   window's renderer draws (docs/DECISIONS.md, "RetroArch shader presets (librashader)").
   When the library or the preset is missing or fails, the game goes on with its own filters and
   says why once on stderr. */

#ifndef TG3000_SLANG_PRESENT_H
#define TG3000_SLANG_PRESENT_H

#include <SDL3/SDL.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Load `preset` (a .slangp file, its .slang shaders relative to it), making the library, the hidden
   OpenGL context and the filter chain. False on any failure, the reason in slang_present_error();
   a preset already loaded is freed first. */
bool slang_present_load(const char* preset);

/* True when a preset is loaded and drew its last picture. */
bool slang_present_active(void);

/* True when a preset is loaded (whether or not its last picture was given): the caller tries it
   and falls back to the filters when the draw gives nothing. */
bool slang_present_loaded(void);

/* Draw the picture `argb` (w x h pixels, ARGB8888, `pitch` bytes a row) through the preset, at
   out_w x out_h window pixels (the picture's rectangle on the window), `frame` the game's frame
   counter (the shaders' FrameCount). Gives a streaming SDL texture of the result, owned by this
   module and valid until the next call, or NULL when no preset is loaded or this picture could
   not be drawn (the game's own filters draw it then). The result is one picture behind: the
   first call after a load gives NULL. */
SDL_Texture* slang_present_draw(SDL_Renderer* renderer, const void* argb, int w, int h, int pitch,
                               int out_w, int out_h, unsigned long frame);

/* The same for a picture the GPU drew (the 3D race's texture, or a larger internal-resolution
   one): `picture` (w x h) is drawn into a render target of the renderer and read back, then goes
   through the preset; NULL when no preset is loaded or the picture could not be read. A big
   picture is read at most READ_MAX pixels wide and high (the preset's own output is the
   picture's rectangle, so nothing shows: the shaders see a smaller, whole picture). */
#define SLANG_READ_MAX 640
SDL_Texture* slang_present_draw_gpu(SDL_Renderer* renderer, SDL_Texture* picture, int out_w, int out_h,
                                   unsigned long frame);

/* The last failure's reason (never NULL, empty before any). */
const char* slang_present_error(void);

/* Why the library itself could not be used, for the menu to say it in the player's words:
   MISSING (not beside the program; `folder` is the program's folder), BLOCKED (the file is there
   but the system would not open it, as when an antivirus blocks it or a library it needs is
   absent; `detail` is the system's reason), VERSION (not the version this program was built
   for). NONE when the library loaded or was not tried. The pointers may be NULL. */
enum { SLANG_LIBRARY_NONE, SLANG_LIBRARY_MISSING, SLANG_LIBRARY_BLOCKED, SLANG_LIBRARY_VERSION };
int slang_present_library_problem(const char** folder, const char** detail);

/* True when the last failure was the library or OpenGL 3.3 not being there (a test skips then);
   false for a failure of the preset itself. */
bool slang_present_unsupported(void);

/* Free the filter chain, the GL objects, the context and its window, the library's handles. */
void slang_present_shutdown(void);

#ifdef __cplusplus
}
#endif

#endif
