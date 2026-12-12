// SPDX-License-Identifier: GPL-3.0-or-later

/* 3D mode (experimental): see gpu_race3d.h and docs/DECISIONS.md, "3D mode (experimental)".

   The scene, in the game camera's own space (race_screen_3d_facts: X right, Y up, Z ahead, the
   road's world units):
   - the road: one strip between each two rows (and two more toward and behind the camera, the
     first two rows' line continued), each strip one quad per run of one colour number across the
     road picture's scale-1 line, coloured with the far row's colours (the band that row gave the
     2D picture); the outermost runs (grass) reach past the screen's sides;
   - the second road the same over its span, a little above the first;
   - the cards: each group of sprites cut from the objects layer, standing upright at the depth of
     the road on its bottom line;
   - behind everything the 2D picture's rows above the road (the sky, the horizon), placed so its
     bottom meets the farthest road row the 2D picture showed; in front of everything its HUD.
   Phase 3: the split race's two views, each in its own scissored half with its own camera (its
   pinhole's centre line), the HUD over both; a view the facts could not give is its 2D picture.
   Phase 4: the VS race's four views, each in its own scissored quarter (its columns and rows) with
   its own camera (its pinhole's centre column and line) and its own road picture's runs.
   One command buffer of our own a picture: the vertices and the layers uploaded, one render pass
   (4x multisampled where the device can) with a depth buffer, submitted before the renderer's own
   (which then shows the texture), so the graphics card runs ours first. */

#include "gpu_race3d.h"

#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "shaders/race_3d_blobs.h"

typedef struct {
    float pos[3];
    float uv[2];
    float colour[4];
} r3_vertex;

#define R3_MAX_VERTICES 196608
#define R3_LAYER_W SCREEN_WIDTH
#define R3_LAYER_H RACE_3D_LAYER_ROWS
#define R3_NEAR 4.0f
#define R3_FAR 40000.0f
/* The cameras: the game's camera (51 units above the road) moved back and up and turned down.
   The player's car stands close to the game's camera, so each unit back shrinks it quickly. Chase (the default, since 2026-12-10): 60 back, 25 up, 3 degrees down,
   the car about 0.75 of its width in the game's picture (measured, shop_lvl5 frames 3000-5000), the road's
   curves and hills still in perspective, and less of the stretched grass rows between the road's
   27th row and the horizon showing. (Until 2026-12-10: 200 back, 100 up, 10.5 down, the car about
   0.47: the owner found it too small and the far distance too empty; a sweep of 200 to 45 back is
   in DECISIONS "3D: the car's size and the far distance".) Low chase: closer still, the car about
   0.82. High (about 0.25): far above, the road's bends seen from the air. The game's own: no move (the
   self-check). The road is continued behind the camera far enough for each. */
typedef struct {
    float back, up, pitch;  /* world units; degrees down */
} r3_camera;
static const r3_camera k_cameras[RACE3D_CAMERAS] = {
    [RACE3D_CAMERA_CHASE] = {60.0f, 25.0f, 3.0f},
    [RACE3D_CAMERA_GAME] = {0.0f, 0.0f, 0.0f},
    [RACE3D_CAMERA_LOW] = {40.0f, 16.0f, 2.0f},
    [RACE3D_CAMERA_HIGH] = {420.0f, 330.0f, 24.0f},
};
const char* const gpu_race3d_camera_names[RACE3D_CAMERAS] = {"chase", "game", "low", "high"};

static const r3_camera* camera_now(void);

static struct {
    SDL_Renderer* renderer;  /* the GPU renderer these belong to; NULL: 3D off */
    SDL_GPUDevice* device;
    SDL_GPUShader* vs;
    SDL_GPUShader* ps;
    SDL_GPUGraphicsPipeline* scene;  /* with the depth buffer */
    SDL_GPUGraphicsPipeline* flat;   /* the sky and the HUD: no depth */
    SDL_GPUTextureFormat colour_format, depth_format;
    SDL_GPUSampleCount samples;
    SDL_GPUSampler* sampler;
    SDL_GPUBuffer* vbuf;
    SDL_GPUTransferBuffer* vtb;
    SDL_GPUTexture* layers;
    SDL_GPUTransferBuffer* ltb;
    SDL_Texture* target;  /* what the picture filters show */
    SDL_GPUTexture* msaa;
    SDL_GPUTexture* depth;
    int target_w, target_h;
    int camera;
    const char* failure;
} g = {.failure = ""};

static r3_vertex g_v[R3_MAX_VERTICES];
static int g_nv;
static bool g_full;

void gpu_race3d_set_camera(int camera) {
    g.camera = camera >= 0 && camera < RACE3D_CAMERAS ? camera : RACE3D_CAMERA_CHASE;
}

static const r3_camera* camera_now(void) {
    return &k_cameras[g.camera >= 0 && g.camera < RACE3D_CAMERAS ? g.camera : RACE3D_CAMERA_CHASE];
}

/* The depth the road is continued to behind the camera: past what the camera sees below it. */
static float behind_depth(void) {
    const r3_camera* c = camera_now();
    return -1300.0f - c->back - 2.0f * c->up;
}

const char* gpu_race3d_failure(void) {
    return g.failure;
}

bool gpu_race3d_ready(SDL_Renderer* renderer) {
    return renderer != NULL && renderer == g.renderer && g.scene != NULL;
}

static void release_targets(void) {
    if (g.target != NULL) {
        SDL_DestroyTexture(g.target);
        g.target = NULL;
    }
    if (g.device != NULL) {
        if (g.msaa != NULL) {
            SDL_ReleaseGPUTexture(g.device, g.msaa);
        }
        if (g.depth != NULL) {
            SDL_ReleaseGPUTexture(g.device, g.depth);
        }
    }
    g.msaa = NULL;
    g.depth = NULL;
    g.target_w = g.target_h = 0;
}

void gpu_race3d_shutdown(void) {
    release_targets();
    if (g.device != NULL) {
        if (g.scene != NULL) {
            SDL_ReleaseGPUGraphicsPipeline(g.device, g.scene);
        }
        if (g.flat != NULL) {
            SDL_ReleaseGPUGraphicsPipeline(g.device, g.flat);
        }
        if (g.vs != NULL) {
            SDL_ReleaseGPUShader(g.device, g.vs);
        }
        if (g.ps != NULL) {
            SDL_ReleaseGPUShader(g.device, g.ps);
        }
        if (g.sampler != NULL) {
            SDL_ReleaseGPUSampler(g.device, g.sampler);
        }
        if (g.vbuf != NULL) {
            SDL_ReleaseGPUBuffer(g.device, g.vbuf);
        }
        if (g.vtb != NULL) {
            SDL_ReleaseGPUTransferBuffer(g.device, g.vtb);
        }
        if (g.layers != NULL) {
            SDL_ReleaseGPUTexture(g.device, g.layers);
        }
        if (g.ltb != NULL) {
            SDL_ReleaseGPUTransferBuffer(g.device, g.ltb);
        }
    }
    const int camera = g.camera;
    memset(&g, 0, sizeof g);
    g.camera = camera;
    g.failure = "";
}

/* ---- the vertices ---- */

static void colour_of(uint32_t argb, float out[4]) {
    out[0] = (float)((argb >> 16) & 0xFFu) / 255.0f;
    out[1] = (float)((argb >> 8) & 0xFFu) / 255.0f;
    out[2] = (float)(argb & 0xFFu) / 255.0f;
    out[3] = 1.0f;
}

static void put(const float p[3], float u, float v, const float c[4]) {
    if (g_nv >= R3_MAX_VERTICES) {
        g_full = true;
        return;
    }
    r3_vertex* o = &g_v[g_nv++];
    memcpy(o->pos, p, sizeof o->pos);
    o->uv[0] = u;
    o->uv[1] = v;
    memcpy(o->colour, c, sizeof o->colour);
}

/* A quad a b c d (in order round it) as two triangles; uv per corner (u < 0: the colour alone). */
static void quad(const float a[3], const float b[3], const float c[3], const float d[3], const float uv[4][2],
                 const float col[4]) {
    if (g_nv + 6 > R3_MAX_VERTICES) {
        g_full = true;
        return;
    }
    put(a, uv[0][0], uv[0][1], col);
    put(b, uv[1][0], uv[1][1], col);
    put(c, uv[2][0], uv[2][1], col);
    put(a, uv[0][0], uv[0][1], col);
    put(c, uv[2][0], uv[2][1], col);
    put(d, uv[3][0], uv[3][1], col);
}

static const float k_no_uv[4][2] = {{-1.0f, 0.0f}, {-1.0f, 0.0f}, {-1.0f, 0.0f}, {-1.0f, 0.0f}};

/* A point of the road's centre line (either road) at one end of a strip. */
typedef struct {
    float x, y, z, x2, l2, r2;
    float on_x;  /* x for the strip going on from here (race_3d_row.on_x) */
} r3_end;

/* How far the ground must reach sideways at depth z (camera space) to fill the screen from the
   camera, with room to spare. */
static float ground_reach(float z) {
    const r3_camera* c = camera_now();
    const float d = (z < 0.0f ? 0.0f : z) + c->back + c->up + 64.0f;
    return d * (RACE_3D_CX / RACE_3D_FOCAL) * 1.6f + 512.0f;
}

/* One strip of road 1 from end a (near) to b (far): its runs, the outermost reaching the sides. */
static void road_strip(const r3_end* a, const r3_end* b, const race_3d_run* run, int runs, float colour[4][4]) {
    for (int i = 0; i < runs; ++i) {
        float a0 = run[i].u0, a1 = run[i].u1, b0 = run[i].u0, b1 = run[i].u1;
        if (i == 0) {
            const float ra = -ground_reach(a->z) - a->x, rb = -ground_reach(b->z) - b->x;
            a0 = ra < a0 ? ra : a0;
            b0 = rb < b0 ? rb : b0;
        }
        if (i == runs - 1) {
            const float ra = ground_reach(a->z) - a->x, rb = ground_reach(b->z) - b->x;
            a1 = ra > a1 ? ra : a1;
            b1 = rb > b1 ? rb : b1;
        }
        const float* c = colour[run[i].n - 1u];
        const float p0[3] = {a->x + a0, a->y, a->z}, p1[3] = {a->x + a1, a->y, a->z};
        const float p2[3] = {b->x + b1, b->y, b->z}, p3[3] = {b->x + b0, b->y, b->z};
        quad(p0, p1, p2, p3, k_no_uv, c);
    }
}

#define R3_ROAD2_LIFT 0.75f

/* One strip of road 2 over its span at each end, a little above road 1. */
static void road2_strip(const r3_end* a, const r3_end* b, const race_3d_run* run, int runs, float colour[4][4]) {
    if (a->r2 < a->l2 || b->r2 < b->l2) {
        return;
    }
    const float lift = R3_ROAD2_LIFT;
    for (int i = 0; i < runs; ++i) {
        /* the outermost runs go on past the picture's sides (the picture wraps; its sides are grass) */
        const float u0 = i == 0 ? -1.0e5f : run[i].u0, u1 = i == runs - 1 ? 1.0e5f : run[i].u1;
        float a0 = u0 > a->l2 ? u0 : a->l2, a1 = u1 < a->r2 ? u1 : a->r2;
        float b0 = u0 > b->l2 ? u0 : b->l2, b1 = u1 < b->r2 ? u1 : b->r2;
        if (a0 >= a1 && b0 >= b1) {
            continue;
        }
        if (a0 > a1) {
            a0 = a1 = (a0 + a1) * 0.5f;
        }
        if (b0 > b1) {
            b0 = b1 = (b0 + b1) * 0.5f;
        }
        const float* c = colour[run[i].n - 1u];
        const float p0[3] = {a->x2 + a0, a->y + lift, a->z}, p1[3] = {a->x2 + a1, a->y + lift, a->z};
        const float p2[3] = {b->x2 + b1, b->y + lift, b->z}, p3[3] = {b->x2 + b0, b->y + lift, b->z};
        quad(p0, p1, p2, p3, k_no_uv, c);
    }
}

static r3_end end_of_row(const race_3d_row* r) {
    r3_end e = {r->x, r->y, r->z, r->x2, r->l2, r->r2, r->on_x};
    return e;
}

/* The rows' colours, far ones evened out. The game's road and grass change colour every few rows; far
   away those rows are less than a line each, and the picture would show now one, now another of them
   (it shimmers, also in the 2D picture). From R3_EVEN_FROM on, a row's colour goes toward the mean
   of the R3_EVEN_ROWS rows around it, as a distant texture is drawn: 8, the number after which the
   stripes repeat, so the mean stays the same as the rows move under the car. (Until
   2026-12-12 the far road faded toward the colour of the 2D picture's line above it: that line is
   the split's black divider, a mountain or a tree from one picture to the next, and the whole far
   ground flashed with it.) Not for the game's own camera (the self-check). */
#define R3_EVEN_FROM 1400.0f
#define R3_EVEN_TO 4200.0f
#define R3_EVEN_ROWS 8
static void even_colours(const race_3d_row* const* row, int n, float out[][2][4][4]) {
    static float plain[RACE_3D_ROAD_ROWS + 2 + SCREEN_HEIGHT][2][4][4];
    for (int i = 0; i < n; ++i) {
        for (int road = 0; road < 2; ++road) {
            for (int c = 0; c < 4; ++c) {
                colour_of(row[i]->colour[road][c], plain[i][road][c]);
            }
        }
    }
    memcpy(out, plain, (size_t)n * sizeof plain[0]);
    if (g.camera == RACE3D_CAMERA_GAME) {
        return;
    }
    for (int i = 0; i < n; ++i) {
        float t = (row[i]->z - R3_EVEN_FROM) / (R3_EVEN_TO - R3_EVEN_FROM);
        if (t <= 0.0f) {
            continue;
        }
        t = t > 1.0f ? 1.0f : t;
        int first = i - R3_EVEN_ROWS / 2;  /* (at the road's far end: its last 8) */
        first = first > n - R3_EVEN_ROWS ? n - R3_EVEN_ROWS : first;
        first = first < 0 ? 0 : first;
        const int count = n - first < R3_EVEN_ROWS ? n - first : R3_EVEN_ROWS;
        for (int road = 0; road < 2; ++road) {
            for (int c = 0; c < 4; ++c) {
                for (int p = 0; p < 3; ++p) {
                    float sum = 0.0f;
                    for (int k = first; k < first + count; ++k) {
                        sum += plain[k][road][c][p];
                    }
                    const float own = plain[i][road][c][p];
                    out[i][road][c][p] = own + (sum / (float)count - own) * t;
                }
            }
        }
    }
}

/* Row 0 and row 1's line continued to depth z (road 2's span set by the caller). */
static r3_end end_before(const race_3d_view* f, float z) {
    const race_3d_row* r0 = &f->row[0];
    const race_3d_row* r1 = &f->row[1];
    const float dz = r1->z - r0->z;
    const float t = dz > 1.0f ? (z - r0->z) / dz : 0.0f;
    r3_end e = {r0->x + (r1->x - r0->x) * t, r0->y + (r1->y - r0->y) * t, z, r0->x2 + (r1->x2 - r0->x2) * t,
                r0->l2, r0->r2, 0.0f};
    e.on_x = e.x;
    return e;
}

/* ---- the camera ---- */

typedef struct {
    float m[4][4];  /* row major: clip = m * (x, y, z, 1) */
} r3_matrix;

static r3_matrix matrix_mul(const r3_matrix* a, const r3_matrix* b) {
    r3_matrix r;
    for (int i = 0; i < 4; ++i) {
        for (int j = 0; j < 4; ++j) {
            float s = 0.0f;
            for (int k = 0; k < 4; ++k) {
                s += a->m[i][k] * b->m[k][j];
            }
            r.m[i][j] = s;
        }
    }
    return r;
}

/* The game camera's pinhole on a 256x224 screen (focal 152 pixels, centre at column `cx`: 128, or
   the VS race's 60 / 196; line `horizon`: 169, or the split's and VS race's top views' 57) as a
   projection to SDL GPU's clip space (y up, depth 0..1). */
static r3_matrix projection(float horizon, float cx) {
    const float a = R3_FAR / (R3_FAR - R3_NEAR);
    r3_matrix p = {{{RACE_3D_FOCAL / 128.0f, 0.0f, (cx - 128.0f) / 128.0f, 0.0f},
                    {0.0f, RACE_3D_FOCAL / 112.0f, -(horizon - 112.0f) / 112.0f, 0.0f},
                    {0.0f, 0.0f, a, -a * R3_NEAR},
                    {0.0f, 0.0f, 1.0f, 0.0f}}};
    return p;
}

/* The view: the game camera moved back, up and turned down (the chosen camera), or not at all. */
static r3_matrix view(void) {
    const r3_camera* cam = camera_now();
    const float back = cam->back;
    const float up = cam->up;
    const float a = cam->pitch * 3.14159265f / 180.0f;
    const float c = cosf(a), s = sinf(a);
    /* moved by (0, -up, +back), then turned about X: y' = y c + z s, z' = z c - y s */
    r3_matrix v = {{{1.0f, 0.0f, 0.0f, 0.0f},
                    {0.0f, c, s, -up * c + back * s},
                    {0.0f, -s, c, up * s + back * c},
                    {0.0f, 0.0f, 0.0f, 1.0f}}};
    return v;
}

/* Where the camera puts a point on the 256x224 screen (its line), or false behind the camera. */
static bool screen_line(const r3_matrix* m, const float p[3], float* line) {
    const float y = m->m[1][0] * p[0] + m->m[1][1] * p[1] + m->m[1][2] * p[2] + m->m[1][3];
    const float w = m->m[3][0] * p[0] + m->m[3][1] * p[1] + m->m[3][2] * p[2] + m->m[3][3];
    if (w <= R3_NEAR) {
        return false;
    }
    *line = 112.0f - 112.0f * (y / w);
    return true;
}

/* A flat quad on the screen: game pixels (x0, y0)-(x1, y1), the layer texels (u0, v0)-(u1, v1). */
static void screen_quad(float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1) {
    static const float white[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    const float X0 = x0 / 128.0f - 1.0f, X1 = x1 / 128.0f - 1.0f;
    const float Y0 = 1.0f - y0 / 112.0f, Y1 = 1.0f - y1 / 112.0f;
    const float a[3] = {X0, Y0, 0.5f}, b[3] = {X1, Y0, 0.5f}, c[3] = {X1, Y1, 0.5f}, d[3] = {X0, Y1, 0.5f};
    const float uv[4][2] = {{u0 / R3_LAYER_W, v0 / R3_LAYER_H}, {u1 / R3_LAYER_W, v0 / R3_LAYER_H},
                            {u1 / R3_LAYER_W, v1 / R3_LAYER_H}, {u0 / R3_LAYER_W, v1 / R3_LAYER_H}};
    quad(a, b, c, d, uv, white);
}

/* The vertices of one view (its scissored part of the screen): [*sky, *scene) the flat part (the
   sky, or for a view the facts could not give, its 2D picture under the HUD), [*scene, end) the
   scene in its camera. */
static void build_view(const race_3d_facts* all, const race_3d_view* f, const r3_matrix* camera, int* sky, int* scene) {
    *sky = g_nv;
    const float B = 2.0f * SCREEN_HEIGHT;  /* the background layer's first row in the texture */
    const float X0 = (float)f->x0, X1 = (float)f->x1;  /* its columns (the VS race: its quarter's) */
    if (!f->in_3d) {
        /* the 2D picture's own rows of this view: its background, then its objects over it */
        const float y0 = (float)f->y0, y1 = (float)f->y1;
        screen_quad(X0, y0, X1, y1, X0, B + y0, X1, B + y1);
        screen_quad(X0, y0, X1, y1, X0, y0, X1, y1);
        *scene = g_nv;
        return;
    }
    /* the sky: the background layer's rows y0 .. first_line, its bottom on the farthest road row
       the 2D picture showed */
    const race_3d_row* far = &f->row[0];
    for (int j = 0; j < f->rows; ++j) {
        if (f->row[j].shown) {
            far = &f->row[j];
        }
    }
    const float fp[3] = {far->x, far->y, far->z};
    float bottom = (float)f->first_line;
    if (!screen_line(camera, fp, &bottom)) {
        bottom = (float)f->first_line;
    }
    const bool own_camera = g.camera == RACE3D_CAMERA_GAME;
    if (own_camera) {
        /* on a whole line, as the game's (its line is 169 + the floor of e h / 32768): from the game's
           own camera the sky then lies exactly where the 2D picture has it */
        bottom = floorf(bottom + 0.001f);
    } else {
        /* from the others it stands on the highest ground they see, the road past the game's rows
           with it, so no gap opens between them (a hill nearer than it covers it) */
        bottom = (float)f->y1;
        for (int j = 0; j < f->rows + f->beyond_n; ++j) {
            const race_3d_row* r = j < f->rows ? &f->row[j] : &f->beyond[j - f->rows];
            const float p[3] = {r->x, r->y, r->z};
            float line;
            if (screen_line(camera, p, &line) && line < bottom) {
                bottom = line;
            }
        }
    }
    /* (the background's last line holds a sliver of the 2D picture's farthest road row: left out
       where the sky does not lie on the 2D picture's own lines; it showed as a thin line there) */
    const int last = own_camera || f->first_line - f->y0 < 4 ? f->first_line : f->first_line - 1;
    const float top = bottom - (float)(last - f->y0);
    const float lo = (float)last, hi = (float)f->y0;
    if (top > 0.0f) {
        screen_quad(X0, 0.0f, X1, top, X0, B + hi + 0.25f, X1, B + hi + 0.75f);
    }
    screen_quad(X0, top, X1, bottom, X0, B + hi, X1, B + lo);
    if (bottom < SCREEN_HEIGHT) {
        screen_quad(X0, bottom, X1, SCREEN_HEIGHT, X0, B + lo - 0.75f, X1, B + lo - 0.25f);
    }
    *scene = g_nv;

    /* the road: behind the camera, to the camera's row (d 0), then row to row */
    static r3_end ends[RACE_3D_ROAD_ROWS + 2 + SCREEN_HEIGHT];
    static const race_3d_row* colours_of[RACE_3D_ROAD_ROWS + 2 + SCREEN_HEIGHT];
    static float colours[RACE_3D_ROAD_ROWS + 2 + SCREEN_HEIGHT][2][4][4];
    int ne = 0;
    const float l2_cam = f->near_n > 0 ? f->near_l2[0] : 1.0f, r2_cam = f->near_n > 0 ? f->near_r2[0] : 0.0f;
    ends[ne] = end_before(f, behind_depth());
    ends[ne].l2 = l2_cam;
    ends[ne].r2 = r2_cam;
    colours_of[ne++] = &f->row[0];
    ends[ne] = end_before(f, RACE_3D_FOCAL);
    ends[ne].l2 = l2_cam;
    ends[ne].r2 = r2_cam;
    colours_of[ne++] = &f->row[0];
    for (int i = 0; i < f->near_n; ++i) {  /* the 2D picture's lines below the first row */
        if (f->near_z[i] <= ends[ne - 1].z) {
            continue;
        }
        ends[ne] = end_before(f, f->near_z[i]);
        ends[ne].l2 = f->near_l2[i];
        ends[ne].r2 = f->near_r2[i];
        colours_of[ne++] = &f->row[0];
    }
    for (int j = 0; j < f->rows; ++j) {
        ends[ne] = end_of_row(&f->row[j]);
        colours_of[ne++] = &f->row[j];
    }
    for (int j = 0; j < f->beyond_n && !own_camera; ++j) {  /* past the game's rows */
        ends[ne] = end_of_row(&f->beyond[j]);
        colours_of[ne++] = &f->beyond[j];
    }
    even_colours(colours_of, ne, colours);
    for (int s = 0; s + 1 < ne; ++s) {
        const race_3d_row* r = colours_of[s + 1];
        /* road 1 from the view's road picture (the VS race's right views: picture 1) */
        r3_end from = ends[s];
        from.x = from.on_x;
        road_strip(&from, &ends[s + 1], all->run[f->road][r->kind], all->runs[f->road][r->kind], colours[s + 1][0]);
    }
    for (int s = 0; s + 1 < ne; ++s) {
        const race_3d_row* r = colours_of[s + 1];
        r3_end from = ends[s];
        if (from.on_x != from.x && from.r2 < from.l2) {
            /* a merge: road 1 goes over to the joining road's line here, and the road driven on goes
               on as road 2, from this row on (without this, one strip of neither: a band of grass
               across the road, race1_demos.txt 41336) */
            from.l2 = ends[s + 1].l2;
            from.r2 = ends[s + 1].r2;
            from.y -= R3_ROAD2_LIFT;  /* from road 1's own height: no hairline between the two */
        }
        road2_strip(&from, &ends[s + 1], all->run[1][r->kind], all->runs[1][r->kind], colours[s + 1][1]);
    }
    /* the cards, upright at their depth, a hair in front of the road they stand on */
    static const float white[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    for (int i = 0; i < f->cards; ++i) {
        const race_3d_card* c = &f->card[i];
        const float z = c->z, s = z / RACE_3D_FOCAL, zc = z - 0.5f;
        if (c->ahead && own_camera) {
            continue;
        }
        const float X0 = c->ahead ? c->wx0 : ((float)c->x0 - f->cx) * s;
        const float X1 = c->ahead ? c->wx1 : ((float)c->x1 - f->cx) * s;
        const float Yt = c->ahead ? c->wy0 : (f->horizon - (float)c->y0) * s;
        const float Yb = c->ahead ? c->wy1 : (f->horizon - (float)c->y1) * s;
        const float a[3] = {X0, Yt, zc}, b[3] = {X1, Yt, zc}, cc[3] = {X1, Yb, zc}, d[3] = {X0, Yb, zc};
        const float u0 = (float)c->u / R3_LAYER_W, u1 = (float)(c->u + c->x1 - c->x0) / R3_LAYER_W;
        const float v0 = (float)c->v / R3_LAYER_H, v1 = (float)(c->v + c->y1 - c->y0) / R3_LAYER_H;
        const float uv[4][2] = {{u0, v0}, {u1, v0}, {u1, v1}, {u0, v1}};
        quad(a, b, cc, d, uv, white);
    }
}

/* The vertices of the whole picture: per view its flat part and its scene (r3_ranges), then the
   HUD from *hud on. */
typedef struct {
    int sky[RACE_3D_VIEWS], scene[RACE_3D_VIEWS], end[RACE_3D_VIEWS];
    r3_matrix camera[RACE_3D_VIEWS];
    int hud;
} r3_ranges;

static bool build(const race_3d_facts* f, r3_ranges* rg) {
    g_nv = 0;
    g_full = false;
    if (f->views < 1 || f->views > RACE_3D_VIEWS) {
        g.failure = "no view to draw";
        return false;
    }
    const r3_matrix vv = view();
    for (int v = 0; v < f->views; ++v) {
        const race_3d_view* fv = &f->view[v];
        if (fv->in_3d && fv->rows < 2) {
            g.failure = "fewer than two road rows";
            return false;
        }
        const r3_matrix pv = projection(fv->horizon, fv->cx);
        rg->camera[v] = matrix_mul(&pv, &vv);
        build_view(f, fv, &rg->camera[v], &rg->sky[v], &rg->scene[v]);
        rg->end[v] = g_nv;
    }
    rg->hud = g_nv;
    /* the HUD, as the 2D picture has it (the split's divider with it) */
    screen_quad(0.0f, 0.0f, SCREEN_WIDTH, SCREEN_HEIGHT, 0.0f, SCREEN_HEIGHT, SCREEN_WIDTH, 2.0f * SCREEN_HEIGHT);
    if (g_full) {
        g.failure = "more vertices than the buffer holds";
        return false;
    }
    return true;
}

/* ---- the GPU side ---- */

static SDL_GPUTexture* gpu_texture_of(SDL_Texture* t) {
    return (SDL_GPUTexture*)SDL_GetPointerProperty(SDL_GetTextureProperties(t), SDL_PROP_TEXTURE_GPU_TEXTURE_POINTER,
                                                   NULL);
}

static bool ensure_targets(int w, int h) {
    if (g.target != NULL && g.target_w == w && g.target_h == h) {
        return true;
    }
    release_targets();
    g.target = SDL_CreateTexture(g.renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, w, h);
    if (g.target == NULL || gpu_texture_of(g.target) == NULL) {
        g.failure = "its picture texture could not be made";
        release_targets();
        return false;
    }
    SDL_SetTextureScaleMode(g.target, SDL_SCALEMODE_NEAREST);
    SDL_SetTextureBlendMode(g.target, SDL_BLENDMODE_NONE);
    SDL_GPUTextureCreateInfo ti;
    SDL_zero(ti);
    ti.type = SDL_GPU_TEXTURETYPE_2D;
    ti.width = (Uint32)w;
    ti.height = (Uint32)h;
    ti.layer_count_or_depth = 1;
    ti.num_levels = 1;
    ti.sample_count = g.samples;
    if (g.samples != SDL_GPU_SAMPLECOUNT_1) {
        ti.format = g.colour_format;
        ti.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
        g.msaa = SDL_CreateGPUTexture(g.device, &ti);
    }
    ti.format = g.depth_format;
    ti.usage = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET;
    g.depth = SDL_CreateGPUTexture(g.device, &ti);
    if (g.depth == NULL || (g.samples != SDL_GPU_SAMPLECOUNT_1 && g.msaa == NULL)) {
        g.failure = "its depth or multisample texture could not be made";
        release_targets();
        return false;
    }
    g.target_w = w;
    g.target_h = h;
    return true;
}

/* The rows of the target a view draws on (its half of the split's screen, the divider to the bottom
   half; the HUD covers the divider), at k. */
static SDL_Rect view_rect(const race_3d_facts* f, int v, int k) {
    SDL_Rect r = {0, 0, SCREEN_WIDTH * k, SCREEN_HEIGHT * k};
    if (f->views == 4) {  /* the VS race: the view's own quarter (the gap and the divider are the HUD's) */
        const race_3d_view* fv = &f->view[v];
        r.x = fv->x0 * k;
        r.y = fv->y0 * k;
        r.w = (fv->x1 - fv->x0) * k;
        r.h = (fv->y1 - fv->y0) * k;
    } else if (f->views == 2) {
        const int split = f->view[0].y1;  /* the top view's last row + 1 (108) */
        r.y = v == 0 ? 0 : split * k;
        r.h = v == 0 ? split * k : (SCREEN_HEIGHT - split) * k;
    }
    return r;
}

/* Upload the vertices and the layers, draw each view's ranges into its part of the target, then
   the HUD over the whole. */
static bool render(const race_3d_facts* f, const r3_ranges* rg, int k) {
    const uint32_t* layers = f->layers;
    const Uint32 vbytes = (Uint32)(g_nv * (int)sizeof(r3_vertex));
    SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(g.device);
    if (cmd == NULL) {
        g.failure = "no command buffer";
        return false;
    }
    void* vp = SDL_MapGPUTransferBuffer(g.device, g.vtb, true);
    void* lp = vp != NULL ? SDL_MapGPUTransferBuffer(g.device, g.ltb, true) : NULL;
    if (vp == NULL || lp == NULL) {
        if (vp != NULL) {
            SDL_UnmapGPUTransferBuffer(g.device, g.vtb);
        }
        SDL_CancelGPUCommandBuffer(cmd);
        g.failure = "a transfer buffer could not be mapped";
        return false;
    }
    memcpy(vp, g_v, vbytes);
    memcpy(lp, layers, (size_t)R3_LAYER_W * R3_LAYER_H * 4u);
    SDL_UnmapGPUTransferBuffer(g.device, g.vtb);
    SDL_UnmapGPUTransferBuffer(g.device, g.ltb);
    SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cmd);
    const SDL_GPUTransferBufferLocation vsrc = {g.vtb, 0};
    const SDL_GPUBufferRegion vdst = {g.vbuf, 0, vbytes};
    SDL_UploadToGPUBuffer(copy, &vsrc, &vdst, true);
    SDL_GPUTextureTransferInfo lsrc;
    SDL_zero(lsrc);
    lsrc.transfer_buffer = g.ltb;
    lsrc.pixels_per_row = R3_LAYER_W;
    lsrc.rows_per_layer = R3_LAYER_H;
    SDL_GPUTextureRegion ldst;
    SDL_zero(ldst);
    ldst.texture = g.layers;
    ldst.w = R3_LAYER_W;
    ldst.h = R3_LAYER_H;
    ldst.d = 1;
    SDL_UploadToGPUTexture(copy, &lsrc, &ldst, true);
    SDL_EndGPUCopyPass(copy);

    SDL_GPUColorTargetInfo ct;
    SDL_zero(ct);
    ct.clear_color.a = 1.0f;
    ct.load_op = SDL_GPU_LOADOP_CLEAR;
    if (g.samples != SDL_GPU_SAMPLECOUNT_1) {
        ct.texture = g.msaa;
        ct.store_op = SDL_GPU_STOREOP_RESOLVE;
        ct.resolve_texture = gpu_texture_of(g.target);
        ct.cycle = true;
        ct.cycle_resolve_texture = true;
    } else {
        ct.texture = gpu_texture_of(g.target);
        ct.store_op = SDL_GPU_STOREOP_STORE;
        ct.cycle = true;
    }
    SDL_GPUDepthStencilTargetInfo dt;
    SDL_zero(dt);
    dt.texture = g.depth;
    dt.clear_depth = 1.0f;
    dt.load_op = SDL_GPU_LOADOP_CLEAR;
    dt.store_op = SDL_GPU_STOREOP_DONT_CARE;
    dt.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
    dt.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
    dt.cycle = true;
    SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cmd, &ct, 1, &dt);
    if (pass == NULL) {
        SDL_SubmitGPUCommandBuffer(cmd);
        g.failure = "the render pass could not begin";
        return false;
    }
    const SDL_GPUBufferBinding vb = {g.vbuf, 0};
    SDL_BindGPUVertexBuffers(pass, 0, &vb, 1);
    const SDL_GPUTextureSamplerBinding tb = {g.layers, g.sampler};
    static const r3_matrix identity = {{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}};
    for (int v = 0; v < f->views; ++v) {
        const SDL_Rect sc = view_rect(f, v, k);
        SDL_SetGPUScissor(pass, &sc);
        SDL_BindGPUGraphicsPipeline(pass, g.flat);
        SDL_BindGPUFragmentSamplers(pass, 0, &tb, 1);
        SDL_PushGPUVertexUniformData(cmd, 0, &identity, sizeof identity);
        if (rg->scene[v] > rg->sky[v]) {
            SDL_DrawGPUPrimitives(pass, (Uint32)(rg->scene[v] - rg->sky[v]), 1, (Uint32)rg->sky[v], 0);
        }
        if (rg->end[v] > rg->scene[v]) {
            SDL_BindGPUGraphicsPipeline(pass, g.scene);
            SDL_BindGPUFragmentSamplers(pass, 0, &tb, 1);
            SDL_PushGPUVertexUniformData(cmd, 0, &rg->camera[v], sizeof rg->camera[v]);
            SDL_DrawGPUPrimitives(pass, (Uint32)(rg->end[v] - rg->scene[v]), 1, (Uint32)rg->scene[v], 0);
        }
    }
    const SDL_Rect full = {0, 0, SCREEN_WIDTH * k, SCREEN_HEIGHT * k};
    SDL_SetGPUScissor(pass, &full);
    SDL_BindGPUGraphicsPipeline(pass, g.flat);
    SDL_BindGPUFragmentSamplers(pass, 0, &tb, 1);
    SDL_PushGPUVertexUniformData(cmd, 0, &identity, sizeof identity);
    if (g_nv > rg->hud) {
        SDL_DrawGPUPrimitives(pass, (Uint32)(g_nv - rg->hud), 1, (Uint32)rg->hud, 0);
    }
    SDL_EndGPURenderPass(pass);
    if (!SDL_SubmitGPUCommandBuffer(cmd)) {
        g.failure = "the command buffer was refused";
        return false;
    }
    return true;
}

SDL_Texture* gpu_race3d_draw(SDL_Renderer* renderer, const race_3d_facts* f, int k) {
    if (renderer == NULL || renderer != g.renderer || g.scene == NULL) {
        g.failure = "the 3D renderer did not start";
        return NULL;
    }
    if (k < 1) {
        k = 1;
    }
    if (k > 8) {
        k = 8;
    }
    static r3_ranges rg;
    if (!build(f, &rg) || !ensure_targets(SCREEN_WIDTH * k, SCREEN_HEIGHT * k) || !render(f, &rg, k)) {
        return NULL;
    }
    g.failure = "";
    return g.target;
}

/* ---- the start ---- */

static SDL_GPUShader* make_shader(const unsigned char* spirv, size_t spirv_size, const unsigned char* dxil,
                                  size_t dxil_size, SDL_GPUShaderStage stage, Uint32 samplers, Uint32 uniforms) {
    const SDL_GPUShaderFormat formats = SDL_GetGPUShaderFormats(g.device);
    SDL_GPUShaderCreateInfo info;
    SDL_zero(info);
    if (formats & SDL_GPU_SHADERFORMAT_SPIRV) {
        info.format = SDL_GPU_SHADERFORMAT_SPIRV;
        info.code = spirv;
        info.code_size = spirv_size;
    } else if (formats & SDL_GPU_SHADERFORMAT_DXIL) {
        info.format = SDL_GPU_SHADERFORMAT_DXIL;
        info.code = dxil;
        info.code_size = dxil_size;
    } else {
        return NULL;
    }
    info.entrypoint = "main";
    info.stage = stage;
    info.num_samplers = samplers;
    info.num_uniform_buffers = uniforms;
    return SDL_CreateGPUShader(g.device, &info);
}

static SDL_GPUGraphicsPipeline* make_pipeline(bool depth) {
    SDL_GPUVertexBufferDescription vbd;
    SDL_zero(vbd);
    vbd.slot = 0;
    vbd.pitch = sizeof(r3_vertex);
    vbd.input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;
    SDL_GPUVertexAttribute va[3];
    SDL_zero(va);
    va[0].location = 0;
    va[0].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3;
    va[0].offset = (Uint32)offsetof(r3_vertex, pos);
    va[1].location = 1;
    va[1].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2;
    va[1].offset = (Uint32)offsetof(r3_vertex, uv);
    va[2].location = 2;
    va[2].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4;
    va[2].offset = (Uint32)offsetof(r3_vertex, colour);
    SDL_GPUColorTargetDescription cd;
    SDL_zero(cd);
    cd.format = g.colour_format;
    SDL_GPUGraphicsPipelineCreateInfo pi;
    SDL_zero(pi);
    pi.vertex_shader = g.vs;
    pi.fragment_shader = g.ps;
    pi.vertex_input_state.vertex_buffer_descriptions = &vbd;
    pi.vertex_input_state.num_vertex_buffers = 1;
    pi.vertex_input_state.vertex_attributes = va;
    pi.vertex_input_state.num_vertex_attributes = 3;
    pi.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    pi.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
    pi.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
    pi.rasterizer_state.enable_depth_clip = true;
    pi.multisample_state.sample_count = g.samples;
    pi.depth_stencil_state.enable_depth_test = depth;
    pi.depth_stencil_state.enable_depth_write = depth;
    pi.depth_stencil_state.compare_op = depth ? SDL_GPU_COMPAREOP_LESS_OR_EQUAL : SDL_GPU_COMPAREOP_ALWAYS;
    pi.target_info.color_target_descriptions = &cd;
    pi.target_info.num_color_targets = 1;
    pi.target_info.depth_stencil_format = g.depth_format;
    pi.target_info.has_depth_stencil_target = true;
    return SDL_CreateGPUGraphicsPipeline(g.device, &pi);
}

/* Made-up facts (no game data): two rows of a flat road in two colours, no card, layers of one
   colour; drawn at k = 1 with the game's camera and read back: the road's colour below the
   horizon in the middle, the layers' colour (the HUD) where the HUD layer is opaque. A pipeline
   the driver takes but cannot run draws nothing (SDL drops the draw), found here. */
static bool probe(void) {
    static race_3d_facts f;
    static uint32_t layers[R3_LAYER_W * R3_LAYER_H];
    memset(&f, 0, sizeof f);
    for (int i = 0; i < R3_LAYER_W * R3_LAYER_H; ++i) {
        layers[i] = 0u;
    }
    for (int y = 0; y < 8; ++y) {  /* the HUD layer: an opaque green block at the top left */
        for (int x = 0; x < 8; ++x) {
            layers[(SCREEN_HEIGHT + y) * R3_LAYER_W + x] = 0xFF00FF00u;
        }
    }
    for (int i = 2 * SCREEN_HEIGHT * R3_LAYER_W; i < R3_LAYER_W * R3_LAYER_H; ++i) {
        layers[i] = 0xFF0000FFu;  /* the background (the sky): blue */
    }
    f.views = 1;
    race_3d_view* fv = &f.view[0];
    fv->in_3d = true;
    fv->why = "";
    fv->horizon = RACE_3D_HORIZON;
    fv->cx = RACE_3D_CX;
    fv->x0 = 0;
    fv->x1 = SCREEN_WIDTH;
    fv->road = 0;
    fv->y0 = 4;
    fv->y1 = 220;
    fv->rows = 2;
    for (int j = 0; j < 2; ++j) {
        race_3d_row* r = &fv->row[j];
        r->x = r->on_x = 0.0f;
        r->y = -51.0f;
        r->z = 300.0f + 2000.0f * (float)j;
        r->l2 = 1.0f;
        r->r2 = 0.0f;
        r->shown = true;
        r->line = (int16_t)(RACE_3D_HORIZON + 51.0f * RACE_3D_FOCAL / r->z);
        for (int c = 0; c < 4; ++c) {
            r->colour[0][c] = 0xFFFF0000u;  /* red */
        }
    }
    f.runs[0][0] = 1;
    f.run[0][0][0].u0 = -512.0f;
    f.run[0][0][0].u1 = 512.0f;
    f.run[0][0][0].n = 1;
    fv->first_line = fv->row[1].line;
    f.layers = layers;
    const int camera = g.camera;
    g.camera = RACE3D_CAMERA_GAME;
    SDL_Texture* t = gpu_race3d_draw(g.renderer, &f, 1);
    g.camera = camera;
    bool ok = t != NULL;
    SDL_Surface* s = NULL;
    if (ok) {
        SDL_Texture* before = SDL_GetRenderTarget(g.renderer);
        ok = SDL_SetRenderTarget(g.renderer, t);
        s = ok ? SDL_RenderReadPixels(g.renderer, NULL) : NULL;
        SDL_SetRenderTarget(g.renderer, before);
    }
    SDL_Surface* argb = NULL;
    if (s != NULL) {
        argb = s->format == SDL_PIXELFORMAT_ARGB8888 ? s : SDL_ConvertSurface(s, SDL_PIXELFORMAT_ARGB8888);
    }
    ok = ok && argb != NULL && argb->w == SCREEN_WIDTH && argb->h == SCREEN_HEIGHT;
    if (ok) {
        const uint32_t* px = (const uint32_t*)argb->pixels;
        const int pitch = argb->pitch / 4;
        const uint32_t road = px[210 * pitch + 128] & 0x00FFFFFFu;
        const uint32_t hud = px[3 * pitch + 3] & 0x00FFFFFFu;
        const uint32_t sky = px[100 * pitch + 128] & 0x00FFFFFFu;
        ok = road == 0x00FF0000u && hud == 0x0000FF00u && sky == 0x000000FFu;
        if (!ok) {
            fprintf(stderr, "3D race: its probe read road %06X, HUD %06X, sky %06X\n", (unsigned)road, (unsigned)hud,
                    (unsigned)sky);
        }
    }
    if (argb != NULL && argb != s) {
        SDL_DestroySurface(argb);
    }
    if (s != NULL) {
        SDL_DestroySurface(s);
    }
    release_targets();  /* made again at the race's size */
    return ok;
}

bool gpu_race3d_init(SDL_Renderer* renderer, SDL_GPUDevice* device) {
    gpu_race3d_shutdown();
    if (renderer == NULL || device == NULL) {
        g.failure = "no GPU renderer";
        return false;
    }
    g.renderer = renderer;
    g.device = device;
    const char* what = NULL;
    const Sint64 space = SDL_GetNumberProperty(SDL_GetRendererProperties(renderer), SDL_PROP_RENDERER_OUTPUT_COLORSPACE_NUMBER,
                                               SDL_COLORSPACE_SRGB);
    g.colour_format = SDL_GetGPUTextureFormatFromPixelFormat(SDL_PIXELFORMAT_ARGB8888);
    if (space != SDL_COLORSPACE_SRGB || g.colour_format == SDL_GPU_TEXTUREFORMAT_INVALID) {
        what = "the renderer's colours";
    }
    if (what == NULL) {
        static const SDL_GPUTextureFormat depths[] = {SDL_GPU_TEXTUREFORMAT_D32_FLOAT, SDL_GPU_TEXTUREFORMAT_D24_UNORM,
                                                      SDL_GPU_TEXTUREFORMAT_D16_UNORM};
        g.depth_format = SDL_GPU_TEXTUREFORMAT_INVALID;
        for (size_t i = 0; i < sizeof depths / sizeof depths[0]; ++i) {
            if (SDL_GPUTextureSupportsFormat(device, depths[i], SDL_GPU_TEXTURETYPE_2D,
                                             SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET)) {
                g.depth_format = depths[i];
                break;
            }
        }
        if (g.depth_format == SDL_GPU_TEXTUREFORMAT_INVALID) {
            what = "a depth buffer format";
        }
    }
    if (what == NULL) {
        g.samples = SDL_GPUTextureSupportsSampleCount(device, g.colour_format, SDL_GPU_SAMPLECOUNT_4)
                            && SDL_GPUTextureSupportsSampleCount(device, g.depth_format, SDL_GPU_SAMPLECOUNT_4)
                        ? SDL_GPU_SAMPLECOUNT_4
                        : SDL_GPU_SAMPLECOUNT_1;
        g.vs = make_shader(race3d_vs_spirv, sizeof race3d_vs_spirv, race3d_vs_dxil, sizeof race3d_vs_dxil,
                           SDL_GPU_SHADERSTAGE_VERTEX, 0, 1);
        g.ps = make_shader(race3d_ps_spirv, sizeof race3d_ps_spirv, race3d_ps_dxil, sizeof race3d_ps_dxil,
                           SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 0);
        if (g.vs == NULL || g.ps == NULL) {
            what = "its shaders";
        }
    }
    if (what == NULL) {
        g.scene = make_pipeline(true);
        g.flat = make_pipeline(false);
        if (g.scene == NULL || g.flat == NULL) {
            what = "its pipelines";
        }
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
        SDL_GPUBufferCreateInfo bi;
        SDL_zero(bi);
        bi.usage = SDL_GPU_BUFFERUSAGE_VERTEX;
        bi.size = (Uint32)sizeof g_v;
        g.vbuf = SDL_CreateGPUBuffer(device, &bi);
        SDL_GPUTransferBufferCreateInfo tbi;
        SDL_zero(tbi);
        tbi.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
        tbi.size = (Uint32)sizeof g_v;
        g.vtb = SDL_CreateGPUTransferBuffer(device, &tbi);
        tbi.size = (Uint32)(R3_LAYER_W * R3_LAYER_H * 4);
        g.ltb = SDL_CreateGPUTransferBuffer(device, &tbi);
        SDL_GPUTextureCreateInfo ti;
        SDL_zero(ti);
        ti.type = SDL_GPU_TEXTURETYPE_2D;
        ti.format = SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM;  /* the ARGB8888 words as they lie in memory */
        ti.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
        ti.width = R3_LAYER_W;
        ti.height = R3_LAYER_H;
        ti.layer_count_or_depth = 1;
        ti.num_levels = 1;
        g.layers = SDL_CreateGPUTexture(device, &ti);
        if (g.sampler == NULL || g.vbuf == NULL || g.vtb == NULL || g.ltb == NULL || g.layers == NULL) {
            what = "its buffers";
        }
    }
    if (what == NULL && !probe()) {
        what = "its probe";
    }
    if (what != NULL) {
        fprintf(stderr, "3D race: %s failed (%s); the race is drawn in 2D\n", what, SDL_GetError());
        gpu_race3d_shutdown();
        g.failure = "the 3D renderer did not start";
        return false;
    }
    return true;
}
