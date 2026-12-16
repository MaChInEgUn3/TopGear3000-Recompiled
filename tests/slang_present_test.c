// SPDX-License-Identifier: GPL-3.0-or-later
//
// RetroArch shader presets (port/video/slang_present.c): generated pictures drawn through a tiny
// preset this test writes itself (the standard stock shader with red and blue swapped) at two
// sizes, and read back. It needs no game data. It skips (77) when the librashader library is not
// found or OpenGL 3.3 is not there; the library is looked for next to the program first, then in
// the system's search path.
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "slang_present.h"

#define W 256
#define H 224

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

// One pass at the viewport's size.
static const char* const k_preset =
    "shaders = 1\n"
    "shader0 = \"swap.slang\"\n"
    "filter_linear0 = false\n"
    "scale_type0 = viewport\n"
    "scale0 = 1.0\n";

// The standard stock shader with red and blue swapped: the runtime fills Position and TexCoord
// in, the vertex stage multiplies them by MVP (a NULL MVP is the default matrix).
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

// A picture with a different colour in each corner: red top left, green top right, blue bottom
// left, white bottom right, blended between them. Upside down or mirrored shows at once.
static void make_picture(uint32_t* fb, int w, int h) {
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const uint32_t fx = (uint32_t)(x * 255 / (w - 1));
            const uint32_t fy = (uint32_t)(y * 255 / (h - 1));
            const uint32_t r = ((255u - fx) * (255u - fy)) / 255u + fx * fy / 255u;
            const uint32_t g = (fx * (255u - fy)) / 255u + (255u - fx) * fy / 255u;
            const uint32_t b = ((255u - fx) + (255u - fy)) / 2u;
            fb[(size_t)y * (size_t)w + (size_t)x] = 0xFF000000u | r << 16 | g << 8 | b;
        }
    }
}

// Draws `pictures` pictures at w x h (the output the same size) and checks the last one read
// back against the picture with red and blue swapped (the preset's shader).
static void check_size(SDL_Renderer* renderer, int w, int h) {
    uint32_t* fb = (uint32_t*)malloc((size_t)w * (size_t)h * sizeof(uint32_t));
    if (fb == NULL) {
        check(false, "memory", 0);
        return;
    }
    make_picture(fb, w, h);
    // one picture of delay: each call reads back the one before it
    SDL_Texture* out = NULL;
    for (int i = 0; i < 4 && out == NULL; ++i) {
        out = slang_present_draw(renderer, fb, w, h, w * (int)sizeof(uint32_t), w, h, (unsigned long)i + 1u);
        if (out == NULL && slang_present_error()[0] != '\0') {
            check(false, "the picture drawn", 0);
            free(fb);
            return;
        }
    }
    check(out != NULL, "the picture read back", out == NULL);
    if (out == NULL) {
        free(fb);
        return;
    }
    SDL_Texture* target = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, w, h);
    check(target != NULL, "a render target", 0);
    SDL_Surface* got = NULL;
    if (target != NULL) {
        const bool drawn = SDL_SetRenderTarget(renderer, target);
        if (drawn) {
            SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
            SDL_RenderClear(renderer);
            SDL_RenderTexture(renderer, out, NULL, NULL);
        }
        got = drawn ? SDL_RenderReadPixels(renderer, NULL) : NULL;
        SDL_SetRenderTarget(renderer, NULL);
        SDL_DestroyTexture(target);
    }
    check(got != NULL, "the pixels read back", got == NULL);
    if (got == NULL) {
        free(fb);
        return;
    }
    // SDL's own read-back format (RGBA32 or ARGB8888, by the SDL the program runs with), as ARGB
    SDL_Surface* argb = got->format == SDL_PIXELFORMAT_ARGB8888 ? got : SDL_ConvertSurface(got, SDL_PIXELFORMAT_ARGB8888);
    check(argb != NULL, "the pixels as ARGB8888", argb == NULL);
    if (argb != NULL) {
        int wrong = 0;
        int worst = 0;
        for (int y = 0; y < h; ++y) {
            const uint32_t* row = (const uint32_t*)((const uint8_t*)argb->pixels + (size_t)y * (size_t)argb->pitch);
            for (int x = 0; x < w; ++x) {
                // the shader's swap of the ARGB picture: what went in as red comes out as blue
                const uint32_t in = fb[(size_t)y * (size_t)w + (size_t)x];
                const uint32_t want = (in & 0xFF00FF00u) | (in >> 16 & 0xFFu) | (in & 0xFFu) << 16;
                const uint32_t have = row[x];
                for (int sh = 0; sh <= 16; sh += 8) {
                    const int d = (int)((want >> sh) & 0xFFu) - (int)((have >> sh) & 0xFFu);
                    const int ad = d < 0 ? -d : d;
                    if (ad > worst) {
                        worst = ad;
                    }
                    if (ad > 2) {
                        ++wrong;
                        break;
                    }
                }
            }
        }
        check(wrong == 0, "every pixel of the picture, red and blue swapped", wrong);
        check(worst <= 2, "the largest difference of a channel", worst);
        if (wrong != 0) {
            const int xs[2] = {0, w - 1}, ys[2] = {0, h - 1};
            for (int j = 0; j < 2; ++j) {
                for (int i = 0; i < 2; ++i) {
                    const int y = ys[j], x = xs[i];
                    const uint32_t* row = (const uint32_t*)((const uint8_t*)argb->pixels + (size_t)y * (size_t)argb->pitch);
                    const uint32_t in = fb[(size_t)y * (size_t)w + (size_t)x];
                    printf("corner (%d,%d): got %08X want %08X\n", x, y, row[x],
                           (in & 0xFF00FF00u) | (in >> 16 & 0xFFu) | (in & 0xFFu) << 16);
                }
            }
        }
        if (argb != got) {
            SDL_DestroySurface(argb);
        }
    }
    SDL_DestroySurface(got);
    free(fb);
}

// The real RetroArch presets (deps/librashader/presets/slang-shaders, git-ignored; none with the
// game): each one loaded, 30 pictures drawn through it, and its time noted. The preset folder is
// given by SLANG_PRESET_DIR, then "deps/librashader/presets/slang-shaders" under the working
// directory; absent, nothing is tried (the test's own preset is enough).
static void real_presets(SDL_Renderer* renderer) {
    static const char* const k_names[] = {
        "crt/crt-geom", "crt/crt-lottes", "crt/crt-royale", "dithering/mdapt", "dithering/checkerboard-dedither",
        "dithering/gendither", "crt/crt-aperture", "crt/crt-easymode", "crt/crt-hyllian", "crt/crt-pi",
        "dithering/bayer_4x4",
    };
    const char* dir = getenv("SLANG_PRESET_DIR");
    if (dir == NULL) {
        dir = "deps/librashader/presets/slang-shaders";
    }
    char first[1200];
    snprintf(first, sizeof first, "%s/%s.slangp", dir, k_names[0]);
    FILE* f = fopen(first, "rb");
    if (f == NULL) {
        printf("slang presets: %s not found; not tried\n", dir);
        return;
    }
    fclose(f);
    uint32_t* fb = (uint32_t*)malloc((size_t)W * H * sizeof(uint32_t));
    if (fb == NULL) {
        return;
    }
    make_picture(fb, W, H);
    int failed = 0;
    for (size_t i = 0; i < sizeof k_names / sizeof k_names[0]; ++i) {
        char path[1200];
        snprintf(path, sizeof path, "%s/%s.slangp", dir, k_names[i]);
        const uint64_t t0 = SDL_GetPerformanceCounter();
        if (!slang_present_load(path)) {
            ++failed;
            printf("slang preset %s: FAILED: %s\n", k_names[i], slang_present_error());
            continue;
        }
        const double load_ms = (double)(SDL_GetPerformanceCounter() - t0) * 1000.0 / (double)SDL_GetPerformanceFrequency();
        SDL_Texture* out = NULL;
        for (int n = 1; n <= 30 && out == NULL; ++n) {
            out = slang_present_draw(renderer, fb, W, H, W * (int)sizeof(uint32_t), W * 2, H * 2, (unsigned long)n);
        }
        if (out == NULL) {
            ++failed;
            printf("slang preset %s: FAILED to draw: %s\n", k_names[i], slang_present_error());
        } else {
            printf("slang preset %s: 30 pictures, %.0f ms to load\n", k_names[i], load_ms);
        }
    }
    free(fb);
    printf("slang presets: %d of %zu failed\n", failed, sizeof k_names / sizeof k_names[0]);
}

int main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;
    const char* base = SDL_GetBasePath();
    char preset[1200];
    char shader[1200];
    snprintf(preset, sizeof preset, "%sslang_test.slangp", base != NULL ? base : "./");
    snprintf(shader, sizeof shader, "%sswap.slang", base != NULL ? base : "./");

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        printf("slang test: no video (%s); skipped\n", SDL_GetError());
        return 77;
    }
    if (!write_text(preset, k_preset) || !write_text(shader, k_slang)) {
        printf("slang test: cannot write the preset next to the program\n");
        SDL_Quit();
        return 1;
    }
    int rc = 1;
    if (!slang_present_load(preset)) {
        printf("slang test: %s%s\n", slang_present_error(), slang_present_unsupported() ? "; skipped" : "");
        rc = slang_present_unsupported() ? 77 : 1;
    } else {
        // An offscreen renderer, as the game's tests have: the result is an ordinary SDL texture.
        SDL_Window* window = SDL_CreateWindow("slang test", W, H, SDL_WINDOW_HIDDEN);
        SDL_Renderer* renderer = window != NULL ? SDL_CreateRenderer(window, "software") : NULL;
        if (renderer == NULL) {
            printf("slang test: no renderer (%s)\n", SDL_GetError());
        } else {
            check_size(renderer, W, H);
            check_size(renderer, W * 4, H * 4);  // 1024x896: whole multiples, nearest, exact pixels
            real_presets(renderer);             // the real presets, when they are there (deps, git-ignored)
            {   /* developers: the time of one draw at 1280x1120 over 200 pictures */
                const int tw = 1280, th = 1120;
                uint32_t* big = (uint32_t*)malloc((size_t)tw * (size_t)th * sizeof(uint32_t));
                if (big != NULL) {
                    make_picture(big, tw, th);
                    slang_present_draw(renderer, big, tw, th, tw * 4, tw, th, 1); /* warm up */
                    const uint64_t t0 = SDL_GetPerformanceCounter();
                    for (int i = 0; i < 200; ++i) {
                        slang_present_draw(renderer, big, tw, th, tw * 4, tw, th, (unsigned long)i + 2u);
                    }
                    const double ms = (double)(SDL_GetPerformanceCounter() - t0) * 1000.0
                                      / (double)SDL_GetPerformanceFrequency() / 200.0;
                    printf("slang timing: %.3f ms a picture at %dx%d\n", ms, tw, th);
                    free(big);
                }
            }
            rc = g_failed == 0 ? 0 : 1;
            SDL_DestroyRenderer(renderer);
        }
        if (window != NULL) {
            SDL_DestroyWindow(window);
        }
    }
    slang_present_shutdown();
    SDL_Quit();
    remove(preset);
    remove(shader);
    if (rc == 0) {
        printf("PASS: %d checks, 0 failed\n", g_checks);
    } else if (rc != 77) {
        printf("FAIL: %d of %d checks\n", g_failed, g_checks);
    }
    return rc;
}
