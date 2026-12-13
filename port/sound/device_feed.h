// SPDX-License-Identifier: GPL-3.0-or-later
//
// What stands between the mixer and the audio device (docs/DECISIONS.md, "The sound's pops"): the
// rendered frames go into an SDL audio stream, and this keeps that stream's queue near a fixed
// cushion. The device's clock is not the game's, and the game's thread can be held up (a monitor
// that comes and goes, a pause): the queue is steered back by playing a fraction of a percent
// faster or slower, the cushion is put back whenever the queue ran dry, and the sound goes down
// and comes back smoothly there instead of with a click. The frames themselves are not touched
// anywhere else (the WAV file and the mixer's fingerprint are taken before this).
#ifndef TG3000_SOUND_DEVICE_FEED_H
#define TG3000_SOUND_DEVICE_FEED_H

#include <SDL3/SDL.h>
#include <stdbool.h>

#define DEVICE_FEED_RATE 48000
#define DEVICE_FEED_CUSHION 3200  /* samples kept queued: 4 game frames, 67 ms */
#define DEVICE_FEED_LIMIT 6400    /* past this a frame is dropped (--fast, a device that stopped) */

typedef struct {
    unsigned frames;   /* frames given */
    unsigned dry;      /* times the device asked for more than was queued (one a gap) */
    unsigned dropped;  /* frames dropped at the limit */
    int queue_min;     /* the queue as each frame found it, in samples */
    int queue_max;
} device_feed_counts;

/* `stream`: 48 kHz stereo float on the game's side, before its device runs. Queues the cushion. */
void device_feed_start(SDL_AudioStream* stream);
/* One rendered frame: `samples` stereo samples. True when the device had run dry before it. */
bool device_feed_put(const float* stereo, int samples);
device_feed_counts device_feed_read_counts(void);

#endif
