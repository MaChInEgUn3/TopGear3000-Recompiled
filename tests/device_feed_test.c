// SPDX-License-Identifier: GPL-3.0-or-later
//
// The sound's way to the device (port/sound/device_feed.c), against a made-up device on a made-up
// clock: no audio device, no real time. A 440 Hz tone goes in a game frame at a time and comes out
// 480 samples at a time; what comes out may have gaps where the game was held up, never a step.
#include <SDL3/SDL.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "device_feed.h"

#define FRAME_S (16639267.0 / 1e9)
#define ASK 480
#define TONE 0.5

static int g_checks, g_failed;

static void check(bool ok, const char* what, double value) {
    ++g_checks;
    if (!ok) {
        ++g_failed;
        printf("FAIL: %s (%g)\n", what, value);
    }
}

typedef struct {
    double step;             /* the largest step between two samples that came out */
    device_feed_counts end;
    unsigned dry_late;       /* gaps in the run's last half */
    int queue_late_min, queue_late_max;
} result;

/* `drift`: the device's clock against the game's; the game stops for `hold_s` at `hold_at` (the
   frames it is at most three late on are caught up at once, as pace_frame does). */
static result run(double seconds, double drift, double hold_at, double hold_s, int fast) {
    const SDL_AudioSpec spec = {SDL_AUDIO_F32, 2, DEVICE_FEED_RATE};
    SDL_AudioStream* s = SDL_CreateAudioStream(&spec, &spec);
    result r = {0};
    if (s == NULL) {
        check(false, "SDL_CreateAudioStream", 0);
        return r;
    }
    device_feed_start(s);
    const double ask_s = ASK / (DEVICE_FEED_RATE * (1.0 + drift));
    double next_frame = 0, next_ask = 0, carry = 0, phase = 0;
    float last = 0.0f;
    bool held = false;
    unsigned dry_half = 0;
    r.queue_late_min = 1 << 30;
    while (next_ask < seconds) {
        if (next_frame <= next_ask) {
            static float in[2 * 1024];
            for (int k = 0; k < fast; ++k) {
                carry += FRAME_S * DEVICE_FEED_RATE;
                const int n = (int)carry;
                carry -= n;
                for (int i = 0; i < n; ++i) {
                    in[2 * i] = in[2 * i + 1] = (float)(TONE * sin(phase));
                    phase += 2.0 * 3.14159265358979 * 440.0 / DEVICE_FEED_RATE;
                }
                if (next_frame > seconds / 2) {
                    const int q = SDL_GetAudioStreamQueued(s) / (int)(2 * sizeof(float));
                    if (q < r.queue_late_min) r.queue_late_min = q;
                    if (q > r.queue_late_max) r.queue_late_max = q;
                } else {
                    dry_half = device_feed_read_counts().dry;
                }
                device_feed_put(in, n);
            }
            next_frame += FRAME_S;
            if (!held && hold_s > 0 && next_frame >= hold_at) {
                held = true;
                next_frame += hold_s > 3 * FRAME_S ? hold_s : 0;
            }
        } else {
            float out[2 * ASK];
            const int got = SDL_GetAudioStreamData(s, out, (int)sizeof out) / (int)(2 * sizeof(float));
            check(got == ASK, "the device got all it asked for", got);
            for (int i = 0; i < got; ++i) {
                const double d = fabs((double)out[2 * i] - (double)last);
                if (d > r.step) r.step = d;
                last = out[2 * i];
            }
            next_ask += ask_s;
        }
    }
    r.end = device_feed_read_counts();
    r.dry_late = r.end.dry - dry_half;
    SDL_DestroyAudioStream(s);
    return r;
}

int main(void) {
    /* the tone's own largest step, and a little for the 5 ms joins and the resampling */
    const double smooth = TONE * 2.0 * 3.14159265358979 * 440.0 / DEVICE_FEED_RATE * 1.15;

    result r = run(60, 0, 0, 0, 1);
    check(r.end.dry == 0 && r.end.dropped == 0, "steady: no gap, nothing dropped", r.end.dry);
    check(r.step <= smooth, "steady: no step", r.step);

    /* ten minutes of a device 0.1% fast, then slow: five times any real one */
    r = run(600, 0.001, 0, 0, 1);
    check(r.end.dry == 0 && r.end.dropped == 0, "a fast device: no gap, nothing dropped", r.end.dry);
    check(r.step <= smooth, "a fast device: no step", r.step);
    r = run(600, -0.001, 0, 0, 1);
    check(r.end.dry == 0 && r.end.dropped == 0, "a slow device: no gap, nothing dropped", r.end.dropped);
    check(r.step <= smooth, "a slow device: no step", r.step);

    /* held up for a second: one gap, its edges smooth, and the cushion is back after it */
    r = run(60, 0.0003, 10, 1.0, 1);
    check(r.end.dry == 1, "held up: one gap", r.end.dry);
    check(r.dry_late == 0, "held up: none after it", r.dry_late);
    check(r.queue_late_min > DEVICE_FEED_CUSHION / 2, "held up: the cushion is back", r.queue_late_min);
    check(r.step <= smooth, "held up: no step", r.step);

    /* a fast run gives three frames for one: frames are dropped, the queue stays bounded */
    r = run(20, 0, 0, 0, 3);
    check(r.end.dropped > 0, "a fast run: frames dropped", r.end.dropped);
    check(r.queue_late_max <= DEVICE_FEED_LIMIT + 800, "a fast run: the queue is bounded", r.queue_late_max);
    check(r.step <= smooth * 1.5, "a fast run: no step", r.step);

    printf("%s: %d checks, %d failed\n", g_failed ? "FAIL" : "PASS", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
