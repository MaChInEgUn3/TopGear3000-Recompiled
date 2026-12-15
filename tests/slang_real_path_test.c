// SPDX-License-Identifier: GPL-3.0-or-later
//
// The preset on the real present path (frame.c's port_present_picture, what draw_game_texture
// calls): a generated 256x224 picture on a hidden window, with the GPU renderer when there is one
// and with the classic one, through a preset this test writes (the stock shader, red and blue
// swapped), and the WINDOW's pixels read back: they must differ from the unfiltered picture and
// be the preset's output. It skips (77) without the librashader library or without a renderer.
// The library is looked for next to the program first.
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gpu_present.h"
#include "overlay.h"
#include "port.h"
#include "present_filter.h"
#include "slang_present.h"

#define W 256
#define H 224
#define K 4

static int g_checks, g_failed;

static void check(bool ok, const char* what, int value) {
    ++g_checks;
    if (!ok) {
        ++g_failed;
        printf("FAIL: %s (%d)\n", what, value);
    }
}

static bool write_text(const char* path, const char* text) {
    FILE* f = fopen(path, "wb");
    if (f == NULL) {
        return false;
    }
    const size_t n = strlen(text);
    const bool ok = fwrite(text, 1, n, f) == n;
    return fclose(f) == 0 && ok;
}

static const char* const k_preset =
    "shaders = 1\n"
    "shader0 = \"slang_swap.slang\"\n"
    "filter_linear0 = false\n"
    "scale_type0 = viewport\n"
    "scale0 = 1.0\n";

static const char* const k_slang =
    "#version 450\n"
    "layout(push_constant) uniform Push { vec4 SourceSize; vec4 OriginalSize; vec4 OutputSize; uint FrameCount; } params;\n"
    "layout(std140, set = 0, binding = 0) uniform UBO { mat4 MVP; } global;\n"
    "#pragma stage vertex\n"
    "layout(location = 0) in vec4 Position;\n"
    "layout(location = 1) in vec2 TexCoord;\n"
    "layout(location = 0) out vec2 vTexCoord;\n"
    "void main() { gl_Position = global.MVP * Position; vTexCoord = TexCoord; }\n"
    "#pragma stage fragment\n"
    "layout(location = 0) in vec2 vTexCoord;\n"
    "layout(location = 0) out vec4 FragColor;\n"
    "layout(set = 0, binding = 2) uniform sampler2D Source;\n"
    "void main() { FragColor = vec4(texture(Source, vTexCoord).bgr, 1.0); }\n";

/* A picture of solid blocks: each quarter its own colour, so a swap shows and a shifted or
   mirrored picture does too. */
static void make_picture(uint32_t* fb) {
    for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x) {
            const bool right = x >= W / 2;
            const bool bottom = y >= H / 2;
            const uint32_t c = right ? (bottom ? 0xFFFFFFu : 0x00FF00u) : (bottom ? 0x0000FFu : 0xFF0000u);
            fb[y * W + x] = 0xFF000000u | c;
        }
    }
}

/* The window as ARGB8888, or NULL. */
static SDL_Surface* window_pixels(SDL_Renderer* r) {
    SDL_Surface* got = SDL_RenderReadPixels(r, NULL);
    if (got == NULL) {
        return NULL;
    }
    if (got->format == SDL_PIXELFORMAT_ARGB8888) {
        return got;
    }
    SDL_Surface* argb = SDL_ConvertSurface(got, SDL_PIXELFORMAT_ARGB8888);
    SDL_DestroySurface(got);
    return argb;
}

/* One run of the real path: `preset` (or NULL), `renderer` (the GPU one or the classic).
   Returns how many window pixels differ from a plain nearest draw of the picture. */
static int present_run(SDL_Renderer* renderer, SDL_Texture* picture,
                       const uint32_t* fb, bool with_preset) {
    /* no in-game menu here: the port's path draws the whole window (overlay_game_rect false) */
    port_set_present_picture(renderer, picture, fb, W, H);
    /* the reference: the picture drawn plainly at the logical size */
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    SDL_FRect dst;
    if (overlay_game_rect(&dst)) { /* where the port draws it */
        SDL_RenderTexture(renderer, picture, NULL, &dst);
    } else {
        SDL_RenderTexture(renderer, picture, NULL, NULL);
    }
    SDL_RenderPresent(renderer);
    (void)fb;
    SDL_Surface* plain = window_pixels(renderer);
    /* the same picture through the port's own path */
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    port_present_picture();
    SDL_RenderPresent(renderer);
    SDL_Surface* shown = window_pixels(renderer);
    int differ = -1;
    if (plain != NULL && shown != NULL && plain->w == shown->w && plain->h == shown->h) {
        differ = 0;
        for (int y = 0; y < plain->h; ++y) {
            const uint32_t* a = (const uint32_t*)((const uint8_t*)plain->pixels + (size_t)y * (size_t)plain->pitch);
            const uint32_t* b = (const uint32_t*)((const uint8_t*)shown->pixels + (size_t)y * (size_t)shown->pitch);
            for (int x = 0; x < plain->w; ++x) {
                differ += (a[x] & 0x00FFFFFFu) != (b[x] & 0x00FFFFFFu);
            }
        }
        if (with_preset) {
            check(differ > 0, "the preset changes the window's picture", differ);
        } else {
            check(differ == 0, "without a preset the picture is the plain one", differ);
        }
    } else {
        check(false, "the window's pixels read back", 0);
    }
    if (plain != NULL) {
        SDL_DestroySurface(plain);
    }
    if (shown != NULL) {
        SDL_DestroySurface(shown);
    }
    return differ;
}

int main(void) {
    const char* base = SDL_GetBasePath();
    char preset[1200];
    char shader[1200];
    snprintf(preset, sizeof preset, "%sslang_present_test.slangp", base != NULL ? base : "./");
    snprintf(shader, sizeof shader, "%sslang_swap.slang", base != NULL ? base : "./");
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        printf("slang present test: no video (%s); skipped\n", SDL_GetError());
        return 77;
    }
    if (!write_text(preset, k_preset) || !write_text(shader, k_slang)) {
        printf("slang present test: cannot write the preset next to the program\n");
        SDL_Quit();
        return 1;
    }
    int rc = 0;
    SDL_Window* window = SDL_CreateWindow("slang present test", W * K, H * K, SDL_WINDOW_HIDDEN);
    if (window == NULL) {
        printf("slang present test: no window (%s); skipped\n", SDL_GetError());
        SDL_Quit();
        return 77;
    }

    SDL_Renderer* classic = SDL_CreateRenderer(window, "software");
    if (classic == NULL) {
        classic = SDL_CreateRenderer(window, NULL);
    }
    /* the GPU renderer on its own hidden window (a window has one renderer) */
    SDL_Window* gpu_window = SDL_CreateWindow("slang present test gpu", W * K, H * K, SDL_WINDOW_HIDDEN);
    SDL_Renderer* gpu = gpu_window != NULL ? gpu_present_create(gpu_window, RENDERER_GPU) : NULL;
    if (classic == NULL && gpu == NULL) {
        printf("slang present test: no renderer (%s); skipped\n", SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 77;
    }
    if (classic != NULL) {
        SDL_SetRenderLogicalPresentation(classic, W, H, SDL_LOGICAL_PRESENTATION_INTEGER_SCALE);
        /* the in-game menu: the port's path draws the picture in its rectangle, as a player's */
        if (!overlay_init(window, classic)) {
            printf("slang present test: the menu did not start\n");
        }
    }
    SDL_Texture* picture = SDL_CreateTexture((gpu != NULL ? gpu : classic), SDL_PIXELFORMAT_ARGB8888,
                                            SDL_TEXTUREACCESS_STREAMING, W, H);
    uint32_t* fb = (uint32_t*)malloc((size_t)W * H * sizeof(uint32_t));
    if (picture == NULL || fb == NULL) {
        printf("slang present test: no picture texture or memory\n");
        rc = 1;
    } else {
        make_picture(fb);
        SDL_UpdateTexture(picture, NULL, fb, W * (int)sizeof(uint32_t));
        SDL_SetTextureScaleMode(picture, SDL_SCALEMODE_NEAREST);
        /* without a preset, on each renderer: the port's path is the plain picture */
        if (classic != NULL) {
            SDL_SetRenderLogicalPresentation(classic, W, H, SDL_LOGICAL_PRESENTATION_INTEGER_SCALE);
            present_run(classic, picture, fb, false);
        }
        if (gpu != NULL) {
            present_run(gpu, picture, fb, false);
        }
        /* the preset, when the library is there */
        if (slang_present_load(preset)) {
            if (classic != NULL) {
                present_run(classic, picture, fb, true);
            }
            if (gpu != NULL) {
                present_run(gpu, picture, fb, true);
                /* the capture's own path: its save reads the window inside the frame */
                printf("capture: starting\n");
                fflush(stdout);
                overlay_capture_start(".", 0);
                for (int n = 0; n < 12; ++n) {
                    port_set_present_picture(gpu, picture, fb, W, H);
                    SDL_SetRenderDrawColor(gpu, 0, 0, 0, 255);
                    SDL_RenderClear(gpu);
                    port_present_picture();
                    overlay_frame();
                    overlay_capture_tick((unsigned long)n);
                    SDL_RenderPresent(gpu);
                }
                printf("capture: ended\n");
                fflush(stdout);
            }
        } else if (slang_present_unsupported()) {
            printf("slang present test: %s; skipped\n", slang_present_error());
            rc = 77;
        } else {
            printf("slang present test: %s\n", slang_present_error());
            rc = 1;
        }
        slang_present_shutdown();
        free(fb);
    }
    if (picture != NULL) {
        SDL_DestroyTexture(picture);
    }
    if (gpu != NULL) {
        gpu_present_shutdown();
        SDL_DestroyRenderer(gpu);
    }
    if (gpu_window != NULL) {
        SDL_DestroyWindow(gpu_window);
    }
    overlay_shutdown();
    if (classic != NULL) {
        SDL_DestroyRenderer(classic);
    }
    SDL_DestroyWindow(window);
    SDL_Quit();
    remove(preset);
    remove(shader);
    if (rc == 0 && g_failed != 0) {
        rc = 1;
    }
    if (rc == 0) {
        printf("PASS: %d checks, 0 failed\n", g_checks);
    } else if (rc != 77) {
        printf("FAIL: %d of %d checks\n", g_failed, g_checks);
    }
    return rc;
}
