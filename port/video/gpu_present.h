// SPDX-License-Identifier: GPL-3.0-or-later

/* The GPU renderer (QoL; docs/DECISIONS.md, "The GPU renderer and the filters as shaders"): on a
   player's window, SDL's GPU renderer (Vulkan or Direct3D 12) with the picture filters as our
   own fragment shaders (shaders/present_filters.hlsl). [game] renderer in tg3000.ini or
   --renderer: auto (try the GPU renderer), gpu, classic (SDL's default renderer, as before).
   Any failure falls back to the classic renderer, whose filters stay present_filter.c's.
   Presentation only: the game's 256x224 picture (and the larger one of the internal
   resolution) is drawn on the CPU exactly as before; tests and headless runs never come here
   (SDL's software renderer, main.c). */

#ifndef TG3000_GPU_PRESENT_H
#define TG3000_GPU_PRESENT_H

#include <SDL3/SDL.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { RENDERER_AUTO, RENDERER_GPU, RENDERER_CLASSIC, RENDERER_SETTING_COUNT };

/* The setting's values, as written in tg3000.ini ("auto", "gpu", "classic"). */
extern const char* const gpu_present_renderer_names[RENDERER_SETTING_COUNT];

/* The GPU renderer for `window`, its shaders made, when `setting` asks for it (auto, gpu);
   NULL for classic or on any failure (the reason on stderr): then main.c makes the classic one. */
SDL_Renderer* gpu_present_create(SDL_Window* window, int setting);

/* Records what draws the window (main.c, once the renderer is made), e.g. "gpu (vulkan)",
   "direct3d11", "software"; gpu_present_in_use() gives it back (the debug report, the menu). */
void gpu_present_note_renderer(SDL_Renderer* renderer);
const char* gpu_present_in_use(void);

/* Draw `game` into `dst` (window pixels, 256k x 224k) with picture filter `filter` as a shader.
   False when the GPU renderer is not the one drawing (then present_filter_draw does it). */
bool gpu_present_draw(SDL_Renderer* renderer, SDL_Texture* game, const SDL_FRect* dst, int filter,
                      bool crt_curvature);

/* Free the shaders and their states (before the renderer is destroyed). */
void gpu_present_shutdown(void);

/* Developers (--present-timing FIRST COUNT): the main thread's time in each part of putting a
   picture on the window, over COUNT pictures from frame FIRST, printed once. */
enum { PRESENT_PART_UPLOAD, PRESENT_PART_DRAW, PRESENT_PART_MENU, PRESENT_PART_PRESENT, PRESENT_PART_COUNT };
void present_timing_start(unsigned long first, unsigned long count);
uint64_t present_timing_now(void);                 /* 0 when not measuring */
void present_timing_add(int part, uint64_t since); /* since: present_timing_now() */
void present_timing_frame(unsigned long frame);    /* after the picture's present */

#ifdef __cplusplus
}
#endif

#endif
