// SPDX-License-Identifier: GPL-3.0-or-later

/* The GPU renderer and the picture filters as shaders: see gpu_present.h. */

#include "gpu_present.h"

#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <sys/resource.h>
#endif

#include "gpu_race3d.h"
#include "gpu_road.h"
#include "present_filter.h"
#include "shaders/present_filters_blobs.h"

const char* const gpu_present_renderer_names[RENDERER_SETTING_COUNT] = {"auto", "gpu", "classic"};

/* The uniforms every filter reads (present_filters.hlsl, PresentParams: two float4). */
typedef struct {
    float sizes[4];  /* the texture's size in texels; the picture's size on the window, pixels */
    float shape[4];  /* k; the CRT's curvature (0: flat); the game's lines; the game's columns */
} present_params;

/* How much the CRT's glass is bent when [game] crt_curvature is on. */
#define CRT_CURVATURE 0.045f

typedef struct {
    const unsigned char* spirv;
    size_t spirv_len;
    const unsigned char* dxil;
    size_t dxil_len;
} filter_code;

static const filter_code k_code[PICTURE_FILTER_COUNT] = {
    {present_sharp_spirv, sizeof present_sharp_spirv, present_sharp_dxil, sizeof present_sharp_dxil},
    {present_smooth_spirv, sizeof present_smooth_spirv, present_smooth_dxil, sizeof present_smooth_dxil},
    {present_scanlines_spirv, sizeof present_scanlines_spirv, present_scanlines_dxil, sizeof present_scanlines_dxil},
    {present_crt_spirv, sizeof present_crt_spirv, present_crt_dxil, sizeof present_crt_dxil},
};

static struct {
    SDL_Renderer* renderer;  /* the GPU renderer these belong to; NULL: none */
    SDL_GPUDevice* device;
    SDL_GPUShader* shader[PICTURE_FILTER_COUNT];
    SDL_GPURenderState* state[PICTURE_FILTER_COUNT];
    char in_use[64];
} g;

static void release_all(void) {
    gpu_race3d_shutdown();
    gpu_road_shutdown();
    for (int i = 0; i < PICTURE_FILTER_COUNT; ++i) {
        if (g.state[i] != NULL) {
            SDL_DestroyGPURenderState(g.state[i]);
            g.state[i] = NULL;
        }
        if (g.shader[i] != NULL && g.device != NULL) {
            SDL_ReleaseGPUShader(g.device, g.shader[i]);
        }
        g.shader[i] = NULL;
    }
    g.renderer = NULL;
    g.device = NULL;
}

/* The four filters' shaders and render states on `renderer`'s device. */
static bool make_states(SDL_Renderer* renderer) {
    g.device = SDL_GetGPURendererDevice(renderer);
    if (g.device == NULL) {
        fprintf(stderr, "GPU renderer: no GPU device (%s)\n", SDL_GetError());
        return false;
    }
    const SDL_GPUShaderFormat formats = SDL_GetGPUShaderFormats(g.device);
    for (int i = 0; i < PICTURE_FILTER_COUNT; ++i) {
        SDL_GPUShaderCreateInfo info;
        SDL_zero(info);
        if (formats & SDL_GPU_SHADERFORMAT_SPIRV) {
            info.format = SDL_GPU_SHADERFORMAT_SPIRV;
            info.code = k_code[i].spirv;
            info.code_size = k_code[i].spirv_len;
        } else if (formats & SDL_GPU_SHADERFORMAT_DXIL) {
            info.format = SDL_GPU_SHADERFORMAT_DXIL;
            info.code = k_code[i].dxil;
            info.code_size = k_code[i].dxil_len;
        } else {
            fprintf(stderr, "GPU renderer: the device takes neither SPIR-V nor DXIL shaders\n");
            return false;
        }
        info.entrypoint = "main";
        info.stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
        info.num_samplers = 1;         /* the game's picture */
        info.num_uniform_buffers = 1;  /* present_params */
        g.shader[i] = SDL_CreateGPUShader(g.device, &info);
        if (g.shader[i] == NULL) {
            fprintf(stderr, "GPU renderer: the %s shader failed (%s)\n", present_filter_names[i], SDL_GetError());
            return false;
        }
        SDL_GPURenderStateCreateInfo state;
        SDL_zero(state);
        state.fragment_shader = g.shader[i];
        g.state[i] = SDL_CreateGPURenderState(renderer, &state);
        if (g.state[i] == NULL) {
            fprintf(stderr, "GPU renderer: the %s render state failed (%s)\n", present_filter_names[i], SDL_GetError());
            return false;
        }
    }
    return true;
}

/* Every filter drawn once into a small picture and read back. A shader the driver takes but
   cannot link with SDL's vertex shader fails only when its pipeline is made, at the first draw,
   and SDL then drops the draw without an error (a black game): found here, at the start, so the
   classic renderer takes over. Sharp must give the texels back exactly; the others must draw. */
static bool probe_states(SDL_Renderer* r) {
    enum { N = 4 };
    Uint32 px[N * N];
    for (int i = 0; i < N * N; ++i) {
        px[i] = 0xFF000000u | (Uint32)(40 + 9 * i) << 16 | (Uint32)(70 + 5 * i) << 8 | (Uint32)(100 + 7 * i);
    }
    SDL_Texture* src = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, N, N);
    SDL_Texture* dst = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, N, N);
    bool ok = src != NULL && dst != NULL && SDL_UpdateTexture(src, NULL, px, N * (int)sizeof(Uint32))
              && SDL_SetTextureBlendMode(src, SDL_BLENDMODE_NONE);
    const SDL_FRect rect = {0.0f, 0.0f, (float)N, (float)N};
    for (int f = 0; ok && f < PICTURE_FILTER_COUNT; ++f) {
        ok = SDL_SetRenderTarget(r, dst) && SDL_SetRenderDrawColor(r, 255, 0, 255, 255) && SDL_RenderClear(r)
             && gpu_present_draw(r, src, &rect, f, false);
        SDL_Surface* s = ok ? SDL_RenderReadPixels(r, NULL) : NULL;
        SDL_SetRenderTarget(r, NULL);
        if (s == NULL) {
            ok = false;
            break;
        }
        for (int y = 0; ok && y < N; ++y) {
            for (int x = 0; ok && x < N; ++x) {
                Uint8 cr = 0, cg = 0, cb = 0, ca = 0;
                ok = SDL_ReadSurfacePixel(s, x, y, &cr, &cg, &cb, &ca);
                const Uint32 want = px[y * N + x];
                if (cr == 255 && cg == 0 && cb == 255) {
                    ok = false;  /* nothing drawn */
                } else if (f == PICTURE_SHARP
                           && (cr != (Uint8)(want >> 16) || cg != (Uint8)(want >> 8) || cb != (Uint8)want)) {
                    ok = false;
                }
            }
        }
        SDL_DestroySurface(s);
        if (!ok) {
            fprintf(stderr, "GPU renderer: the %s filter does not draw on this device\n", present_filter_names[f]);
        }
    }
    if (src != NULL) {
        SDL_DestroyTexture(src);
    }
    if (dst != NULL) {
        SDL_DestroyTexture(dst);
    }
    return ok;
}

SDL_Renderer* gpu_present_create(SDL_Window* window, int setting) {
    if (setting == RENDERER_CLASSIC) {
        return NULL;
    }
    SDL_PropertiesID props = SDL_CreateProperties();
    if (props == 0) {
        return NULL;
    }
    SDL_SetStringProperty(props, SDL_PROP_RENDERER_CREATE_NAME_STRING, SDL_GPU_RENDERER);
    SDL_SetPointerProperty(props, SDL_PROP_RENDERER_CREATE_WINDOW_POINTER, window);
    /* our shaders come as SPIR-V and DXIL: a device that takes one of them */
    SDL_SetBooleanProperty(props, SDL_PROP_RENDERER_CREATE_GPU_SHADERS_SPIRV_BOOLEAN, true);
    SDL_SetBooleanProperty(props, SDL_PROP_RENDERER_CREATE_GPU_SHADERS_DXIL_BOOLEAN, true);
    SDL_Renderer* r = SDL_CreateRendererWithProperties(props);
    SDL_DestroyProperties(props);
    if (r == NULL) {
        fprintf(stderr, "GPU renderer unavailable (%s); the classic renderer draws\n", SDL_GetError());
        return NULL;
    }
    const char* driver = SDL_GetGPUDeviceDriver(SDL_GetGPURendererDevice(r));
    if ((SDL_GetWindowFlags(window) & SDL_WINDOW_HIDDEN) && driver != NULL && SDL_strcmp(driver, "vulkan") == 0) {
        /* only a developer's --menu-capture window is hidden: SDL's Vulkan backend draws nothing
           for a hidden window (no swapchain image, and its read-back then fails), so it is
           shown, but off every screen */
        SDL_SetWindowPosition(window, -32000, -32000);
        SDL_ShowWindow(window);
    }
    g.renderer = r;
    if (!make_states(r) || !probe_states(r)) {
        release_all();
        SDL_DestroyRenderer(r);
        fprintf(stderr, "GPU renderer: its filters could not start; the classic renderer draws\n");
        return NULL;
    }
    /* GPU phase 3: the race's larger road as a shader; on failure the CPU draws it (gpu_road.h) */
    gpu_road_init(r, g.device);
    /* 3D mode (experimental): its pipelines; on failure the race stays 2D (gpu_race3d.h) */
    gpu_race3d_init(r, g.device);
    return r;
}

void gpu_present_note_renderer(SDL_Renderer* renderer) {
    const char* name = renderer != NULL ? SDL_GetRendererName(renderer) : NULL;
    if (name == NULL) {
        name = "none";
    }
    if (renderer != NULL && renderer == g.renderer && g.device != NULL) {
        const char* driver = SDL_GetGPUDeviceDriver(g.device);
        snprintf(g.in_use, sizeof g.in_use, "%s (%s)", name, driver != NULL ? driver : "?");
    } else {
        snprintf(g.in_use, sizeof g.in_use, "%s", name);
    }
}

const char* gpu_present_in_use(void) {
    return g.in_use[0] != '\0' ? g.in_use : "none";
}

bool gpu_present_draw(SDL_Renderer* renderer, SDL_Texture* game, const SDL_FRect* dst, int filter,
                      bool crt_curvature) {
    if (renderer == NULL || renderer != g.renderer || filter < 0 || filter >= PICTURE_FILTER_COUNT
        || g.state[filter] == NULL) {
        return false;
    }
    float tw = 0.0f;
    float th = 0.0f;
    if (!SDL_GetTextureSize(game, &tw, &th)) {
        return false;
    }
    present_params p;
    p.sizes[0] = tw;
    p.sizes[1] = th;
    p.sizes[2] = dst->w;
    p.sizes[3] = dst->h;
    p.shape[0] = (float)(int)(dst->h / 224.0f + 0.5f);  /* the whole scale overlay_game_rect chose */
    p.shape[1] = (filter == PICTURE_CRT && crt_curvature) ? CRT_CURVATURE : 0.0f;
    p.shape[2] = 224.0f;
    p.shape[3] = 256.0f;
    if (!SDL_SetGPURenderStateFragmentUniforms(g.state[filter], 0, &p, (Uint32)sizeof p)) {
        return false;
    }
    /* sharp and scanlines read whole texels (no sampler); smooth and the CRT sample between them */
    const bool linear = filter == PICTURE_SMOOTH || filter == PICTURE_CRT;
    SDL_SetTextureScaleMode(game, linear ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_NEAREST);
    bool ok = SDL_SetGPURenderState(renderer, g.state[filter]);
    if (ok) {
        ok = SDL_RenderTexture(renderer, game, NULL, dst);
        SDL_SetGPURenderState(renderer, NULL);  /* the menu and everything after: SDL's own shaders */
    }
    SDL_SetTextureScaleMode(game, SDL_SCALEMODE_NEAREST);
    return ok;
}

void gpu_present_shutdown(void) {
    release_all();
}

/* ---- developers: --present-timing ---- */

static struct {
    unsigned long first;
    unsigned long count;
    unsigned long next;     /* the frame the next picture belongs to */
    unsigned long counted;
    uint64_t ticks[PRESENT_PART_COUNT];
    double cpu_start_ms;     /* the process's CPU time at the first frame measured */
    double thread_start_ms;  /* the main thread's */
    uint64_t wall_start;
} t;

static void cpu_times_ms(double* process_ms, double* thread_ms) {
#ifdef _WIN32
    FILETIME c, e, k, u;
    *process_ms = 0.0;
    *thread_ms = 0.0;
    if (GetProcessTimes(GetCurrentProcess(), &c, &e, &k, &u)) {
        const ULONGLONG kk = ((ULONGLONG)k.dwHighDateTime << 32) | k.dwLowDateTime;
        const ULONGLONG uu = ((ULONGLONG)u.dwHighDateTime << 32) | u.dwLowDateTime;
        *process_ms = (double)(kk + uu) / 10000.0;
    }
    if (GetThreadTimes(GetCurrentThread(), &c, &e, &k, &u)) {
        const ULONGLONG kk = ((ULONGLONG)k.dwHighDateTime << 32) | k.dwLowDateTime;
        const ULONGLONG uu = ((ULONGLONG)u.dwHighDateTime << 32) | u.dwLowDateTime;
        *thread_ms = (double)(kk + uu) / 10000.0;
    }
#else
    struct rusage ru;
    *process_ms = 0.0;
    *thread_ms = 0.0;
    if (getrusage(RUSAGE_SELF, &ru) == 0) {
        *process_ms = (double)(ru.ru_utime.tv_sec + ru.ru_stime.tv_sec) * 1000.0
                      + (double)(ru.ru_utime.tv_usec + ru.ru_stime.tv_usec) / 1000.0;
    }
#ifdef RUSAGE_THREAD
    if (getrusage(RUSAGE_THREAD, &ru) == 0) {
        *thread_ms = (double)(ru.ru_utime.tv_sec + ru.ru_stime.tv_sec) * 1000.0
                     + (double)(ru.ru_utime.tv_usec + ru.ru_stime.tv_usec) / 1000.0;
    }
#endif
#endif
}

void present_timing_start(unsigned long first, unsigned long count) {
    memset(&t, 0, sizeof t);
    t.first = first;
    t.count = count;
}

static bool measuring(void) {
    return t.count != 0 && t.next >= t.first && t.counted < t.count;
}

uint64_t present_timing_now(void) {
    if (!measuring()) {
        return 0;
    }
    if (t.counted == 0 && t.wall_start == 0) {
        cpu_times_ms(&t.cpu_start_ms, &t.thread_start_ms);
        t.wall_start = SDL_GetPerformanceCounter();
    }
    return SDL_GetPerformanceCounter();
}

void present_timing_add(int part, uint64_t since) {
    if (since == 0 || part < 0 || part >= PRESENT_PART_COUNT || !measuring()) {
        return;
    }
    t.ticks[part] += SDL_GetPerformanceCounter() - since;
}

void present_timing_frame(unsigned long frame) {
    const bool was = measuring() && t.wall_start != 0;
    t.next = frame + 1;
    if (!was) {
        return;
    }
    if (++t.counted < t.count) {
        return;
    }
    double cpu_ms = 0.0;
    double thread_ms = 0.0;
    cpu_times_ms(&cpu_ms, &thread_ms);
    const double f = 1000.0 / (double)SDL_GetPerformanceFrequency();
    const double n = (double)t.counted;
    double sum = 0.0;
    static const char* const names[PRESENT_PART_COUNT] = {"upload", "draw", "menu", "present"};
    printf("present timing: %s, %lu pictures from frame %lu (ms a picture, main thread's wall time):",
           gpu_present_in_use(), t.counted, t.first);
    for (int i = 0; i < PRESENT_PART_COUNT; ++i) {
        const double ms = (double)t.ticks[i] * f / n;
        sum += ms;
        printf(" %s %.3f", names[i], ms);
    }
    printf(" total %.3f\n", sum);
    printf("present timing: whole refresh %.3f ms wall; CPU a refresh: process %.3f ms, main thread %.3f ms\n",
           (double)(SDL_GetPerformanceCounter() - t.wall_start) * f / n, (cpu_ms - t.cpu_start_ms) / n,
           (thread_ms - t.thread_start_ms) / n);
    fflush(stdout);
}
