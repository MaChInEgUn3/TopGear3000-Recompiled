// SPDX-License-Identifier: GPL-3.0-or-later
#include "device_feed.h"

#include <string.h>

#include "savestate.h"

#define BYTES ((int)(2 * sizeof(float)))  /* a stereo sample */
#define JOIN_SAMPLES 240                  /* 5 ms: a gap's edges and a dropped frame's are smoothed over it */
#define STEER_FROM 800                    /* the mean queue this far from the cushion starts steering, */
#define STEER_TO 80                       /* and this near to it ends it */
#define STEER_RATIO 0.004f                /* 0.4% faster or slower: 7 hundredths of a semitone */
#define MEAN_KEEP 0.96875f                /* the queue's running mean, over about 32 frames */

/* All of it is the device's, none the game's: a save state leaves it alone. The stream's lock
   guards g_last, g_is_dry and g_counts.dry (the audio thread runs device_asks holding it). */
static SDL_AudioStream* g_feed PORT_UNSAVED = NULL;
static float g_last[2] PORT_UNSAVED = {0.0f, 0.0f};  /* the last sample queued */
static bool g_is_dry PORT_UNSAVED = false;
static bool g_join PORT_UNSAVED = false;             /* the next frame does not follow the last one */
static float g_mean PORT_UNSAVED = (float)DEVICE_FEED_CUSHION;
static int g_steer PORT_UNSAVED = 0;                 /* -1 slower, 0 as it is, 1 faster */
static device_feed_counts g_counts PORT_UNSAVED = {0, 0, 0, 0, 0};

/* The audio thread, holding the stream's lock: the device wants more than is queued. The sound
   goes from its last sample down to silence, and stays there until the next frame comes. */
static void SDLCALL device_asks(void* userdata, SDL_AudioStream* stream, int additional, int total) {
    (void)userdata;
    (void)total;
    if (additional <= 0) return;
    if (!g_is_dry) {
        g_is_dry = true;
        ++g_counts.dry;
        float down[2 * JOIN_SAMPLES];
        for (int i = 0; i < JOIN_SAMPLES; ++i) {
            const float k = (float)(JOIN_SAMPLES - 1 - i) / (float)JOIN_SAMPLES;
            down[2 * i] = g_last[0] * k;
            down[2 * i + 1] = g_last[1] * k;
        }
        g_last[0] = g_last[1] = 0.0f;
        SDL_PutAudioStreamData(stream, down, (int)sizeof down);
        additional -= (int)sizeof down;
    }
    static const float silence[2 * 256];
    while (additional > 0) {
        SDL_PutAudioStreamData(stream, silence, (int)sizeof silence);
        additional -= (int)sizeof silence;
    }
}

static void put_cushion(int queued) {
    static const float silence[2 * DEVICE_FEED_CUSHION];
    if (queued < DEVICE_FEED_CUSHION) {
        SDL_PutAudioStreamData(g_feed, silence, (DEVICE_FEED_CUSHION - queued) * BYTES);
    }
    g_mean = (float)DEVICE_FEED_CUSHION;
}

void device_feed_start(SDL_AudioStream* stream) {
    g_feed = stream;
    g_last[0] = g_last[1] = 0.0f;
    g_is_dry = g_join = false;
    g_steer = 0;
    memset(&g_counts, 0, sizeof g_counts);
    g_counts.queue_min = DEVICE_FEED_LIMIT;
    put_cushion(0);
    SDL_SetAudioStreamGetCallback(stream, device_asks, NULL);
}

bool device_feed_put(const float* stereo, int samples) {
    if (g_feed == NULL || samples <= 0) return false;
    SDL_LockAudioStream(g_feed);
    const int queued = SDL_GetAudioStreamQueued(g_feed) / BYTES;
    const bool was_dry = g_is_dry;
    ++g_counts.frames;
    if (queued < g_counts.queue_min) g_counts.queue_min = queued;
    if (queued > g_counts.queue_max) g_counts.queue_max = queued;
    if (was_dry) {
        put_cushion(queued);
        g_is_dry = false;
        g_join = true;
    } else {
        g_mean = g_mean * MEAN_KEEP + (float)queued * (1.0f - MEAN_KEEP);
    }

    /* The queue back to the cushion, a little at a time. */
    const float off = g_mean - (float)DEVICE_FEED_CUSHION;
    int steer = g_steer;
    if (steer == 0 && (off > STEER_FROM || off < -STEER_FROM)) steer = off > 0.0f ? 1 : -1;
    if ((steer > 0 && off < STEER_TO) || (steer < 0 && off > -STEER_TO)) steer = 0;
    if (steer != g_steer) {
        SDL_SetAudioStreamFrequencyRatio(g_feed, 1.0f + (float)steer * STEER_RATIO);
        g_steer = steer;
    }

    if (queued >= DEVICE_FEED_LIMIT) {
        ++g_counts.dropped;
        g_join = true;
    } else {
        int from = 0;
        if (g_join) {
            /* From the last sample queued into this frame, without a step. */
            float in[2 * JOIN_SAMPLES];
            from = samples < JOIN_SAMPLES ? samples : JOIN_SAMPLES;
            const float step[2] = {g_last[0] - stereo[0], g_last[1] - stereo[1]};
            for (int i = 0; i < from; ++i) {
                const float k = (float)(from - i) / (float)from;
                in[2 * i] = stereo[2 * i] + step[0] * k;
                in[2 * i + 1] = stereo[2 * i + 1] + step[1] * k;
            }
            SDL_PutAudioStreamData(g_feed, in, from * BYTES);
            g_join = false;
        }
        if (samples > from) SDL_PutAudioStreamData(g_feed, stereo + 2 * from, (samples - from) * BYTES);
        g_last[0] = stereo[2 * (samples - 1)];
        g_last[1] = stereo[2 * (samples - 1) + 1];
    }
    SDL_UnlockAudioStream(g_feed);
    return was_dry;
}

device_feed_counts device_feed_read_counts(void) {
    device_feed_counts c = g_counts;
    if (c.frames == 0) c.queue_min = 0;
    return c;
}
