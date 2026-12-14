/* SPDX-License-Identifier: GPL-3.0-or-later */

/* See race_tap.h. CMakeLists.txt compiles the decomp's race.c, mode1.c and vs.c with the names of
   five of its sprite list functions (src/dsp4.h) turned into the port_tap_ ones below; each notes
   what it is given and calls the decomp's own. */

#include "race_tap.h"

#include <string.h>

#include "dsp4.h"
#include "rival_flame.h"
#include "savestate.h"
#include "tg3000.h"

void port_tap_begin(const uint16_t pre[7]);
void port_tap_scenery(const uint16_t head[7]);
uint16_t port_tap_car(const uint16_t head[9]);
unsigned port_tap_part(uint16_t w, uint16_t a, uint16_t b, uint16_t out[2][2]);
void port_tap_end(void);

/* The streams kept: the VS race sends four a picture, and the picture shown can be two behind. */
#define TAP_STREAMS 16
static race_tap_stream g_tap[TAP_STREAMS] PORT_UNSAVED;
static int g_tap_at PORT_UNSAVED;       /* the newest */
static bool g_tap_on PORT_UNSAVED;
static bool g_tap_open PORT_UNSAVED;    /* between a stream's start and its end */

void race_tap_on(bool on) {
    if (on != g_tap_on) {
        g_tap_open = false;
        for (int i = 0; i < TAP_STREAMS; ++i) {
            g_tap[i].done = false;
        }
    }
    g_tap_on = on;
}

void port_tap_begin(const uint16_t pre[7]) {
    dsp4_objects_begin(pre);
    rival_flame_begin(pre);
    if (!g_tap_on) {
        return;
    }
    g_tap_at = (g_tap_at + 1) % TAP_STREAMS;
    race_tap_stream* s = &g_tap[g_tap_at];
    s->done = s->overflow = false;
    s->cx = (int16_t)pre[0];
    s->cy = (int16_t)pre[1];
    s->objects = s->parts = s->sent = 0;
    g_tap_open = true;
}

static race_tap_object* tap_object(void) {
    race_tap_stream* s = &g_tap[g_tap_at];
    if (!g_tap_on || !g_tap_open) {
        return NULL;
    }
    if (s->objects >= RACE_TAP_OBJECTS) {
        s->overflow = true;
        return NULL;
    }
    race_tap_object* o = &s->object[s->objects++];
    memset(o, 0, sizeof *o);
    o->first = s->parts;
    return o;
}

void port_tap_scenery(const uint16_t head[7]) {
    dsp4_objects_scenery(head);
    race_tap_object* o = tap_object();
    if (o == NULL) {
        return;
    }
    Dsp4Sprites sp;
    dsp4_sprites_get(&sp);
    o->h = head[1];
    o->x = (int16_t)sp.x0;
    o->y = (int16_t)sp.y0;
    o->place = (int16_t)head[4];
    o->height = (int16_t)head[5];
    const uint16_t slot = rd16(DP + 0x14);
    o->second = head[2] != rd16(0x35ECu + (uint32_t)slot) && head[2] == rd16(0x366Cu + (uint32_t)slot);
    o->entry = rd16(DP + 0x1C);
    o->kind = (uint8_t)(rd16(DP + 0x1E) >> 1);
}

uint16_t port_tap_car(const uint16_t head[9]) {
    rival_flame_car(head);
    const uint16_t answer = dsp4_objects_car(head);
    race_tap_object* o = tap_object();
    if (o != NULL) {
        Dsp4Sprites sp;
        dsp4_sprites_get(&sp);
        o->car = true;
        o->h = head[7];
        o->x = (int16_t)sp.x0;
        o->y = (int16_t)sp.y0;
    }
    return answer;
}

unsigned port_tap_part(uint16_t w, uint16_t a, uint16_t b, uint16_t out[2][2]) {
    const unsigned n = dsp4_objects_part(w, a, b, out);
    race_tap_stream* s = &g_tap[g_tap_at];
    if (!g_tap_on || !g_tap_open || s->objects == 0) {
        return n;
    }
    for (unsigned i = 0; i < n; ++i) {
        if (s->sent >= RACE_TAP_SENT) {
            s->overflow = true;
            return n;
        }
        s->out[s->sent][0] = out[i][0];
        s->out[s->sent][1] = out[i][1];
        ++s->sent;
    }
    if (s->parts >= RACE_TAP_PARTS) {
        s->overflow = true;
        return n;
    }
    Dsp4Sprites sp;
    dsp4_sprites_get(&sp);
    race_tap_part* p = &s->part[s->parts++];
    p->x = (int16_t)(sp.x0 + (int16_t)b);
    p->y = (int16_t)(sp.y0 + (int16_t)a);
    p->word = (uint16_t)(sp.attr + w);
    p->size = sp.list == 0 ? 16u : 8u;
    ++s->object[s->objects - 1].parts;
    return n;
}

void port_tap_end(void) {
    dsp4_objects_end();
    rival_flame_end();
    if (g_tap_on && g_tap_open) {
        g_tap[g_tap_at].done = true;
    }
    g_tap_open = false;
}

const race_tap_stream* race_tap_find(int cx, int cy, const uint8_t* oam) {
    for (int back = 0; back < TAP_STREAMS; ++back) {
        const race_tap_stream* s = &g_tap[(g_tap_at + TAP_STREAMS - back) % TAP_STREAMS];
        if (!s->done || s->overflow || s->cx != cx || s->cy != cy) {
            continue;
        }
        if (s->sent == 0) {  /* nothing on the road (a VS demo's start): no sprite shown either */
            int shown = 0;
            for (int i = 0; i < 128; ++i) {
                shown += oam[i * 4 + 1] < 224u;
            }
            if (shown == 0) {
                return s;
            }
            continue;
        }
        /* (with the table full the game drops the last part's second entry, its crest mask given) */
        for (int at = 0; at + s->sent <= 128 + 1; ++at) {
            const int n = at + s->sent > 128 ? 128 - at : s->sent;
            int i = 0;
            for (; i < n; ++i) {
                const uint8_t* e = &oam[(at + i) * 4];
                if ((e[0] | (e[1] << 8)) != s->out[i][0] || (e[2] | (e[3] << 8)) != s->out[i][1]) {
                    break;
                }
            }
            if (i == n) {
                return s;
            }
        }
    }
    return NULL;
}
