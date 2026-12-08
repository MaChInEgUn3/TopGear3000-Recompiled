// SPDX-License-Identifier: GPL-3.0-or-later

/* 3D mode (experimental; docs/DECISIONS.md, "3D mode (experimental)" and its phases): on the GPU
   renderer, the race (one player; the split race's two views, the VS race's four, each in its own
   part of the picture) drawn as a 3D scene from race_screen_3d_facts (the road's rows in the game
   camera's space, the cards cut from the sprites race_screen.c drew, the sky and the HUD of that
   picture), with our own vertex and fragment shaders (shaders/race_3d.hlsl) on the renderer's own
   SDL_GPUDevice, into a 256k x 224k texture the picture filters then show. Presentation only:
   it reads the facts and draws; anything it cannot draw gives NULL and the 2D picture is shown. */

#ifndef TG3000_GPU_RACE3D_H
#define TG3000_GPU_RACE3D_H

#include <SDL3/SDL.h>
#include <stdbool.h>

#include "screens.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The 3D pipelines on the GPU renderer `renderer` (gpu_present_create): shaders, pipelines, then a
   made-up scene drawn once and read back. False (the reason on stderr and gpu_race3d_failure):
   3D stays off, the renderer stays. */
bool gpu_race3d_init(SDL_Renderer* renderer, SDL_GPUDevice* device);

/* True when the 3D pipelines started on `renderer`. */
bool gpu_race3d_ready(SDL_Renderer* renderer);

/* Why gpu_race3d_init or the last gpu_race3d_draw failed ("" when it did not). */
const char* gpu_race3d_failure(void);

/* The camera the player chooses ([video] race_3d_camera, --race-3d-camera, the Video menu's
   "3D camera"): each the game's own camera moved back and up and turned down by fixed amounts.
   RACE3D_CAMERA_GAME is the game's own camera (the "Original view": the scene lies over the 2D
   picture, the self-check). The names are the settings file's. */
enum { RACE3D_CAMERA_CHASE, RACE3D_CAMERA_GAME, RACE3D_CAMERA_LOW, RACE3D_CAMERA_HIGH, RACE3D_CAMERAS };
extern const char* const gpu_race3d_camera_names[RACE3D_CAMERAS];
void gpu_race3d_set_camera(int camera);

/* The scene from `f` drawn at k (1..8): the 256k x 224k texture it went into, or NULL (not the
   GPU renderer, any failure: gpu_race3d_failure says why). */
SDL_Texture* gpu_race3d_draw(SDL_Renderer* renderer, const race_3d_facts* f, int k);

void gpu_race3d_shutdown(void);

#ifdef __cplusplus
}
#endif

#endif
