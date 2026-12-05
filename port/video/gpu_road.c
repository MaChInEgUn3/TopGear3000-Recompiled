// SPDX-License-Identifier: GPL-3.0-or-later

/* The race's road drawn by a shader (GPU phase 3): see gpu_road.h and docs/DECISIONS.md, "The
   race's road drawn by a shader". */

#include "gpu_road.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "screens.h"
#include "shaders/race_road_blobs.h"

#define ROWS_W 16  /* texels a row in the rows texture (13 used: race_road.hlsl) */
#define ROADS_H (2 * RACE_ROAD_PIC_H)

/* The uniforms (race_road.hlsl, RoadParams: one int4). */
typedef struct {
    int32_t k[4];  /* k; the target's width and height */
} road_params;

static struct {
    SDL_Renderer* renderer;  /* the GPU renderer these belong to; NULL: the road shader off */
    SDL_GPUDevice* device;
    SDL_GPUShader* shader;
    SDL_GPUSampler* sampler;
    SDL_GPURenderState* state;
    SDL_Texture* rows;    /* 16 x 224: each row's facts */
    SDL_Texture* plain;   /* 256 x 224: the plain-road mask */
    SDL_Texture* roads;   /* 1024 x 768: the two road pictures */
    SDL_Texture* target;  /* 256k x 224k: what the shader draws into */
    int target_k;
    bool roads_sent;
    uint32_t roads_id;    /* race_gpu_facts.pictures_id of the pictures sent */
    bool off;             /* --gpu-road off */
} g;

static uint32_t g_rows_px[SCREEN_HEIGHT * ROWS_W];
static uint32_t g_plain_px[SCREEN_WIDTH * SCREEN_HEIGHT];
static uint32_t g_roads_px[RACE_ROAD_PIC_W * ROADS_H];
static race_gpu_facts g_facts;

void gpu_road_set_enabled(bool on) {
    g.off = !on;
}

static SDL_GPUTexture* gpu_texture_of(SDL_Texture* t) {
    return (SDL_GPUTexture*)SDL_GetPointerProperty(SDL_GetTextureProperties(t), SDL_PROP_TEXTURE_GPU_TEXTURE_POINTER,
                                                   NULL);
}

static void destroy_texture(SDL_Texture** t) {
    if (*t != NULL) {
        SDL_DestroyTexture(*t);
        *t = NULL;
    }
}

void gpu_road_shutdown(void) {
    if (g.state != NULL) {
        SDL_DestroyGPURenderState(g.state);
    }
    if (g.device != NULL) {
        if (g.shader != NULL) {
            SDL_ReleaseGPUShader(g.device, g.shader);
        }
        if (g.sampler != NULL) {
            SDL_ReleaseGPUSampler(g.device, g.sampler);
        }
    }
    destroy_texture(&g.rows);
    destroy_texture(&g.plain);
    destroy_texture(&g.roads);
    destroy_texture(&g.target);
    const bool off = g.off;
    memset(&g, 0, sizeof g);
    g.off = off;
}

/* The rows' texels, as race_road.hlsl reads them. */
static void pack_rows(const race_gpu_facts* f) {
    for (int y = 0; y < SCREEN_HEIGHT; ++y) {
        const race_gpu_row* r = &f->row[y];
        uint32_t* o = &g_rows_px[y * ROWS_W];
        memset(o, 0, ROWS_W * sizeof(uint32_t));
        if (!r->road) {
            continue;
        }
        o[0] = 1u | (r->cont[0] ? 2u : 0u) | (r->cont[1] ? 4u : 0u) | ((uint32_t)r->wl << 8) | ((uint32_t)r->wr << 16);
        for (int k = 0; k < 2; ++k) {
            o[1 + 2 * k] = ((uint32_t)(uint16_t)r->col[k]) | ((uint32_t)(uint16_t)r->line[k] << 16);
            o[2 + 2 * k] = ((uint32_t)(uint16_t)(r->dcol[k] + 512)) | ((uint32_t)(uint16_t)r->dline[k] << 16);
            for (int c = 0; c < 4; ++c) {
                o[5 + 4 * k + c] = 0xFF000000u | r->colour[k][c];
            }
        }
    }
}

static bool ensure_target(SDL_Renderer* r, int k) {
    if (g.target != NULL && g.target_k == k) {
        return true;
    }
    destroy_texture(&g.target);
    g.target_k = 0;
    g.target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, SCREEN_WIDTH * k,
                                 SCREEN_HEIGHT * k);
    if (g.target == NULL) {
        return false;
    }
    SDL_SetTextureScaleMode(g.target, SDL_SCALEMODE_NEAREST);
    SDL_SetTextureBlendMode(g.target, SDL_BLENDMODE_NONE);
    g.target_k = k;
    return true;
}

/* Send the facts and draw `picture` through the road shader into the target at k. */
static bool draw_facts(SDL_Renderer* r, SDL_Texture* picture, int k, const race_gpu_facts* f) {
    if (!ensure_target(r, k)) {
        return false;
    }
    pack_rows(f);
    for (int i = 0; i < SCREEN_WIDTH * SCREEN_HEIGHT; ++i) {
        g_plain_px[i] = f->plain_road[i] ? 0xFFFFFFFFu : 0u;
    }
    if (!SDL_UpdateTexture(g.rows, NULL, g_rows_px, ROWS_W * (int)sizeof(uint32_t))
        || !SDL_UpdateTexture(g.plain, NULL, g_plain_px, SCREEN_WIDTH * (int)sizeof(uint32_t))) {
        return false;
    }
    if (!g.roads_sent || g.roads_id != f->pictures_id) {
        for (int i = 0; i < RACE_ROAD_PIC_W * ROADS_H; ++i) {
            g_roads_px[i] = 0xFF000000u | f->road_pictures[i];
        }
        g.roads_sent = false;
        if (!SDL_UpdateTexture(g.roads, NULL, g_roads_px, RACE_ROAD_PIC_W * (int)sizeof(uint32_t))) {
            return false;
        }
        g.roads_sent = true;
        g.roads_id = f->pictures_id;
    }
    road_params p = {{k, SCREEN_WIDTH * k, SCREEN_HEIGHT * k, 0}};
    if (!SDL_SetGPURenderStateFragmentUniforms(g.state, 0, &p, (Uint32)sizeof p)) {
        return false;
    }
    SDL_Texture* before = SDL_GetRenderTarget(r);
    SDL_BlendMode blend = SDL_BLENDMODE_NONE;
    SDL_GetTextureBlendMode(picture, &blend);
    SDL_SetTextureBlendMode(picture, SDL_BLENDMODE_NONE);
    bool ok = SDL_SetRenderTarget(r, g.target) && SDL_SetGPURenderState(r, g.state);
    if (ok) {
        ok = SDL_RenderTexture(r, picture, NULL, NULL);
    }
    SDL_SetGPURenderState(r, NULL);  /* everything after: SDL's own shaders */
    SDL_SetRenderTarget(r, before);
    SDL_SetTextureBlendMode(picture, blend);
    return ok;
}

SDL_Texture* gpu_road_draw(SDL_Renderer* renderer, SDL_Texture* picture, int k) {
    if (renderer == NULL || renderer != g.renderer || g.state == NULL || g.off || k < 2 || k > 8) {
        return NULL;
    }
    if (!race_screen_gpu_facts(&g_facts, k)) {
        return NULL;
    }
    return draw_facts(renderer, picture, k, &g_facts) ? g.target : NULL;
}

/* ---- the start-up probe ---- */

/* The pixel race_road.hlsl must give at (X, Y): race_screen_draw_hd's rule on the facts. */
static uint32_t probe_expect(const race_gpu_facts* f, const uint32_t* pic, int k, int X, int Y) {
    const int y = Y / k, s = Y % k, x = X / k;
    const race_gpu_row* r = &f->row[y];
    if (!r->road || !f->plain_road[y * SCREEN_WIDTH + x]) {
        return pic[y * SCREEN_WIDTH + x];
    }
    const int road = (x >= r->wl && x <= r->wr) ? 1 : 0;
    int H = r->col[road] * k;
    int line = r->line[road];
    if (r->cont[road]) {
        H += r->dcol[road] * s;
        line += (r->dline[road] * s) / k;
    }
    const int col = ((X + H) / k) & (RACE_ROAD_PIC_W - 1);
    const uint8_t n = f->road_pictures[((size_t)road * RACE_ROAD_PIC_H + (size_t)line) * RACE_ROAD_PIC_W + (size_t)col];
    return (n >= 1u && n <= 4u) ? r->colour[road][n - 1] : pic[y * SCREEN_WIDTH + x];
}

/* Made-up facts (no game data) through the shader at k = 3, read back, every pixel compared: a
   shader the driver takes but cannot link draws nothing (SDL drops the draw), found here. */
static bool probe(SDL_Renderer* r) {
    enum { K = 3 };
    static uint32_t pic[SCREEN_WIDTH * SCREEN_HEIGHT];
    static uint8_t plain[SCREEN_WIDTH * SCREEN_HEIGHT];
    static uint8_t roads[2 * RACE_ROAD_PIC_H * RACE_ROAD_PIC_W];
    static race_gpu_facts f;
    memset(&f, 0, sizeof f);
    for (int i = 0; i < SCREEN_WIDTH * SCREEN_HEIGHT; ++i) {
        pic[i] = 0xFF000000u | (uint32_t)((i * 7) & 0xFF) << 16 | (uint32_t)((i * 3) & 0xFF) << 8 | (uint32_t)(i & 0xFF);
        plain[i] = (i % 7) != 0;
    }
    for (int i = 0; i < 2 * RACE_ROAD_PIC_H * RACE_ROAD_PIC_W; ++i) {
        roads[i] = (uint8_t)(((i % RACE_ROAD_PIC_W) * 3 + i / RACE_ROAD_PIC_W) % 4 + 1);
    }
    for (int y = 100; y <= 110; ++y) {
        race_gpu_row* w = &f.row[y];
        w->road = true;
        w->wl = 50;
        w->wr = 80;
        w->col[0] = (int16_t)(1000 + y);
        w->line[0] = (int16_t)(y - 90);
        w->col[1] = (int16_t)(5 + y);
        w->line[1] = (int16_t)(y + 100);
        w->cont[0] = w->cont[1] = y < 110;
        w->dcol[0] = -37;
        w->dline[0] = 3;
        w->dcol[1] = 20;
        w->dline[1] = 8;
        for (int c = 0; c < 4; ++c) {
            w->colour[0][c] = 0xFF000000u | (uint32_t)(40 * c + y) << 16 | 0x1100u * (uint32_t)(c + 1);
            w->colour[1][c] = 0xFF000000u | (uint32_t)(200 - 30 * c) << 8 | (uint32_t)(y + c);
        }
    }
    f.plain_road = plain;
    f.road_pictures = roads;
    f.pictures_id = 0xFFFFFFFFu;
    SDL_Texture* src = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, SCREEN_WIDTH,
                                         SCREEN_HEIGHT);
    bool ok = src != NULL && SDL_UpdateTexture(src, NULL, pic, SCREEN_WIDTH * (int)sizeof(uint32_t))
              && SDL_SetTextureScaleMode(src, SDL_SCALEMODE_NEAREST) && draw_facts(r, src, K, &f);
    SDL_Surface* s = NULL;
    if (ok) {
        SDL_Texture* before = SDL_GetRenderTarget(r);
        ok = SDL_SetRenderTarget(r, g.target);
        s = ok ? SDL_RenderReadPixels(r, NULL) : NULL;
        SDL_SetRenderTarget(r, before);
    }
    SDL_Surface* argb = NULL;
    if (s != NULL) {
        argb = s->format == SDL_PIXELFORMAT_ARGB8888 ? s : SDL_ConvertSurface(s, SDL_PIXELFORMAT_ARGB8888);
    }
    ok = ok && argb != NULL && argb->w == SCREEN_WIDTH * K && argb->h == SCREEN_HEIGHT * K;
    int bad = 0;
    for (int Y = 0; ok && Y < SCREEN_HEIGHT * K; ++Y) {
        const uint32_t* row = (const uint32_t*)((const uint8_t*)argb->pixels + (size_t)Y * (size_t)argb->pitch);
        for (int X = 0; X < SCREEN_WIDTH * K; ++X) {
            if ((row[X] & 0x00FFFFFFu) != (probe_expect(&f, pic, K, X, Y) & 0x00FFFFFFu)) {
                ++bad;
            }
        }
    }
    if (ok && bad != 0) {
        fprintf(stderr, "GPU road: the shader's probe differs in %d pixels\n", bad);
        ok = false;
    }
    if (argb != NULL && argb != s) {
        SDL_DestroySurface(argb);
    }
    if (s != NULL) {
        SDL_DestroySurface(s);
    }
    if (src != NULL) {
        SDL_DestroyTexture(src);
    }
    destroy_texture(&g.target);  /* made again at the race's k */
    g.target_k = 0;
    g.roads_sent = false;        /* the race's pictures go up at its first picture */
    return ok;
}

bool gpu_road_init(SDL_Renderer* renderer, SDL_GPUDevice* device) {
    gpu_road_shutdown();
    if (renderer == NULL || device == NULL) {
        return false;
    }
    g.renderer = renderer;
    g.device = device;
    const SDL_GPUShaderFormat formats = SDL_GetGPUShaderFormats(device);
    SDL_GPUShaderCreateInfo info;
    SDL_zero(info);
    if (formats & SDL_GPU_SHADERFORMAT_SPIRV) {
        info.format = SDL_GPU_SHADERFORMAT_SPIRV;
        info.code = road_main_spirv;
        info.code_size = sizeof road_main_spirv;
    } else if (formats & SDL_GPU_SHADERFORMAT_DXIL) {
        info.format = SDL_GPU_SHADERFORMAT_DXIL;
        info.code = road_main_dxil;
        info.code_size = sizeof road_main_dxil;
    }
    info.entrypoint = "main";
    info.stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
    info.num_samplers = 4;         /* the picture, the rows, the mask, the road pictures */
    info.num_uniform_buffers = 1;  /* road_params */
    const char* what = NULL;
    if (info.code == NULL) {
        what = "no shader format the device takes";
    } else if ((g.shader = SDL_CreateGPUShader(device, &info)) == NULL) {
        what = "the shader";
    }
    if (what == NULL) {
        SDL_GPUSamplerCreateInfo si;
        SDL_zero(si);
        si.min_filter = SDL_GPU_FILTER_NEAREST;
        si.mag_filter = SDL_GPU_FILTER_NEAREST;
        si.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
        si.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
        si.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
        si.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
        g.sampler = SDL_CreateGPUSampler(device, &si);
        g.rows = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, ROWS_W, SCREEN_HEIGHT);
        g.plain = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, SCREEN_WIDTH,
                                    SCREEN_HEIGHT);
        g.roads = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, RACE_ROAD_PIC_W,
                                    ROADS_H);
        if (g.sampler == NULL || g.rows == NULL || g.plain == NULL || g.roads == NULL) {
            what = "its textures";
        }
    }
    if (what == NULL) {
        const SDL_GPUTextureSamplerBinding binds[3] = {
            {gpu_texture_of(g.rows), g.sampler},
            {gpu_texture_of(g.plain), g.sampler},
            {gpu_texture_of(g.roads), g.sampler},
        };
        SDL_GPURenderStateCreateInfo st;
        SDL_zero(st);
        st.fragment_shader = g.shader;
        st.num_sampler_bindings = 3;
        st.sampler_bindings = binds;
        if (binds[0].texture == NULL || binds[1].texture == NULL || binds[2].texture == NULL) {
            what = "its textures' GPU side";
        } else if ((g.state = SDL_CreateGPURenderState(renderer, &st)) == NULL) {
            what = "its render state";
        } else if (!probe(renderer)) {
            what = "its probe";
        }
    }
    if (what != NULL) {
        fprintf(stderr, "GPU road: %s failed (%s); the CPU draws the larger road\n", what, SDL_GetError());
        gpu_road_shutdown();
        return false;
    }
    return true;
}

bool gpu_road_ready(SDL_Renderer* renderer) {
    return renderer != NULL && renderer == g.renderer && g.state != NULL;
}

bool gpu_road_on(void) {
    return g.state != NULL && !g.off;
}
