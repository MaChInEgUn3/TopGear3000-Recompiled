// SPDX-License-Identifier: GPL-3.0-or-later

/* GPU phase 3 (QoL; docs/DECISIONS.md, "The race's road drawn by a shader"): on the GPU renderer,
   the one-player race's larger road at the internal resolution drawn by our fragment shader
   (shaders/race_road.hlsl) into a 256k x 224k texture on the graphics card, instead of
   race_screen_draw_hd on the CPU and a 256k x 224k upload. Its inputs are the race facts
   race_screen_gpu_facts gives (the 256x224 picture, the plain-road mask, the rows, the two road
   pictures). Anything it cannot draw falls back to the CPU road for that picture. */

#ifndef TG3000_GPU_ROAD_H
#define TG3000_GPU_ROAD_H

#include <SDL3/SDL.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The road shader on the GPU renderer `renderer` (gpu_present_create, after its filters): its
   textures and state made, then drawn once and read back. False (the reason on stderr): the
   CPU road draws, the renderer stays. */
bool gpu_road_init(SDL_Renderer* renderer, SDL_GPUDevice* device);

/* The last one-player race picture's road at k drawn by the shader from `picture` (the 256x224
   texture): the 256k x 224k texture it went into, or NULL (not the GPU renderer, the road
   shader off, a picture race_screen_gpu_facts declines, any failure): then draw it on the CPU. */
SDL_Texture* gpu_road_draw(SDL_Renderer* renderer, SDL_Texture* picture, int k);

/* True when the road shader started on `renderer` (its probe passed). */
bool gpu_road_ready(SDL_Renderer* renderer);

/* True when the road shader is in use (started, not turned off): the debug report's header. */
bool gpu_road_on(void);

/* Developers: --gpu-road off keeps the CPU road on the GPU renderer (for measuring). */
void gpu_road_set_enabled(bool on);

void gpu_road_shutdown(void);

#ifdef __cplusplus
}
#endif

#endif
