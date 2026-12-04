// SPDX-License-Identifier: GPL-3.0-or-later

/* Picture filters: see present_filter.h. Plain SDL renderer calls: the game's texture drawn
   once or twice, then small patterns tiled over it in window pixels. */

#include "present_filter.h"

const char* const present_filter_names[PICTURE_FILTER_COUNT] = {"sharp", "smooth", "scanlines", "crt"};

static SDL_Renderer* g_owner;
static SDL_Texture* g_lines;   /* 1 x k: one game line's darkening, for the scale it was made for */
static int g_lines_k;
static int g_lines_strength;
static SDL_Texture* g_mask;    /* 3 x 1: the phosphor triad */

static void drop(SDL_Texture** t) {
    if (*t != NULL) {
        SDL_DestroyTexture(*t);
        *t = NULL;
    }
}

void present_filter_shutdown(void) {
    drop(&g_lines);
    drop(&g_mask);
    g_lines_k = 0;
    g_owner = NULL;
}

/* One game line, k window rows: the top rows untouched, then darker towards the bottom row
   (`strength`: the bottom row's opacity, 0-255). */
static SDL_Texture* lines_for(SDL_Renderer* r, int k, int strength) {
    if (g_lines != NULL && g_lines_k == k && g_lines_strength == strength) {
        return g_lines;
    }
    drop(&g_lines);
    SDL_Texture* t = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, 1, k);
    if (t == NULL) {
        return NULL;
    }
    Uint32 px[64];
    const int dark = k / 3 > 0 ? k / 3 : 1;  /* the rows darkened: a third of the line */
    for (int y = 0; y < k && y < 64; ++y) {
        int a = 0;
        if (y >= k - dark) {
            const int step = y - (k - dark) + 1;  /* 1 .. dark */
            a = strength * step / dark;
        } else if (y == k - dark - 1 && k >= 4) {
            a = strength / 4;  /* a soft edge above */
        }
        px[y] = (Uint32)a << 24;  /* black, a/255 opaque */
    }
    SDL_UpdateTexture(t, NULL, px, (int)sizeof(Uint32));
    SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(t, SDL_SCALEMODE_NEAREST);
    g_lines = t;
    g_lines_k = k;
    g_lines_strength = strength;
    return t;
}

static SDL_Texture* mask_for(SDL_Renderer* r) {
    if (g_mask != NULL) {
        return g_mask;
    }
    SDL_Texture* t = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, 3, 1);
    if (t == NULL) {
        return NULL;
    }
    const Uint32 px[3] = {0xFFFFC8C8u, 0xFFC8FFC8u, 0xFFC8C8FFu};  /* red, green, blue stripes */
    SDL_UpdateTexture(t, NULL, px, (int)sizeof px);
    SDL_SetTextureBlendMode(t, SDL_BLENDMODE_MOD);
    SDL_SetTextureScaleMode(t, SDL_SCALEMODE_NEAREST);
    g_mask = t;
    return t;
}

void present_filter_draw(SDL_Renderer* r, SDL_Texture* game, const SDL_FRect* dst, int filter) {
    if (r != g_owner) {
        present_filter_shutdown();
        g_owner = r;
    }
    const int k = (int)(dst->h / 224.0f + 0.5f);
    SDL_BlendMode blend = SDL_BLENDMODE_NONE;
    SDL_GetTextureBlendMode(game, &blend);

    SDL_SetTextureScaleMode(game, filter == PICTURE_SMOOTH ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_NEAREST);
    SDL_RenderTexture(r, game, NULL, dst);

    if (filter == PICTURE_CRT) {
        /* a faint glow: the picture again, soft, added at a quarter */
        SDL_SetTextureScaleMode(game, SDL_SCALEMODE_LINEAR);
        SDL_SetTextureBlendMode(game, SDL_BLENDMODE_ADD);
        SDL_SetTextureAlphaMod(game, 56);
        SDL_RenderTexture(r, game, NULL, dst);
        SDL_SetTextureAlphaMod(game, 255);
        SDL_SetTextureBlendMode(game, blend);
    }
    if ((filter == PICTURE_SCANLINES || filter == PICTURE_CRT) && k >= 2) {
        SDL_Texture* lines = lines_for(r, k, filter == PICTURE_CRT ? 150 : 120);
        if (lines != NULL) {
            SDL_RenderTextureTiled(r, lines, NULL, 1.0f, dst);
        }
    }
    if (filter == PICTURE_CRT && k >= 3) {
        SDL_Texture* mask = mask_for(r);
        if (mask != NULL) {
            SDL_RenderTextureTiled(r, mask, NULL, 1.0f, dst);
        }
    }
    SDL_SetTextureScaleMode(game, SDL_SCALEMODE_NEAREST);
}
