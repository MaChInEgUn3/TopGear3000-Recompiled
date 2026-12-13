// SPDX-License-Identifier: GPL-3.0-or-later
//
// The port's own mixer (see mixer.h). Choices (docs/DECISIONS.md, "The native sound player
// (set 1)"):
// - interpolation: 4-point cubic Hermite (Catmull-Rom) between the converted PCM samples;
// - envelope: a linear rise over the attack time, then smooth exponential falls with the
//   instrument's time constants (to the sustain level, then, once let go, towards silence),
//   and a linear fade when a voice is cut;
// - echo: one stereo delay line fed by the voices whose notes ask for it, with the game's
//   delay, feedback and volume converted to seconds and gains; no filter (the driver sets the
//   chip's filter to pass the sound through unchanged); its own, not the chip's;
// - output: 48 kHz stereo float, one game frame at a time, pushed to an SDL3 audio stream
//   from the main thread (no audio callback touches the game's data) and/or to a WAV file.
#include "mixer.h"

#include <SDL3/SDL.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "device_feed.h"
#include "port.h"
#include "savestate.h"

#define OUT_RATE 48000
#define FRAME_SECONDS (16639267.0 / 1e9)  /* one game frame, as the port paces it */
#define MAX_FRAME_SAMPLES 1024
#define SILENT_LEVEL (1.0f / 2048.0f)     /* an envelope below this has ended */
#define TAKEN_FADE_SECONDS 0.005f         /* a sounding note another one takes the voice of */
#define ECHO_MAX_SAMPLES 12288            /* past the longest delay the game can ask (240 ms) */
/* The output's headroom: one fixed gain on the whole mix (the voices' relative levels are
   untouched). Measured before it (docs/DECISIONS.md, "The mixer's output level"): the loudest
   sample of the menu song with its effects is 1.405 of full scale, of the bench's five race
   replays (music, engine, effects, echo) 1.345-1.763 (set 5). Halved, the loudest is 0.881:
   nothing reaches the clamp below, which stays only as a guard. */
#define OUTPUT_HEADROOM 0.5f

typedef enum { ENV_OFF, ENV_ATTACK, ENV_DECAY, ENV_SUSTAIN, ENV_CUT } env_phase;

typedef struct {
    const converted_sample* sample;
    double pos;
    double step;
    float left, right;
    sound_envelope env;
    env_phase phase;
    bool let_go;
    bool echo;
    float level;
    float attack_add;   /* per output sample */
    float decay_keep;   /* per output sample */
    float sustain_keep; /* per output sample; 1 = stays */
    float cut_sub;      /* per output sample */
    bool effect;        /* an effect or the engine: the effects' volume (else the music's) */
} mix_voice;

static mix_voice g_voice[MIXER_VOICES];
/* The note each voice was still sounding when another one took it (an effect, in the step that asks
   for it): it fades in 5 ms under the new one instead of stopping dead, which popped (measured:
   steps up to 0.19 of full scale; docs/DECISIONS.md, "The sound's pops"). */
static mix_voice g_taken[MIXER_VOICES];
static float g_master;
/* The voices and the echo are saved with a save state (savestate.h); the device, the WAV file
   and its statistics are not (PORT_UNSAVED). */
static SDL_AudioStream* g_stream PORT_UNSAVED;
static FILE* g_wav PORT_UNSAVED;
static uint32_t g_wav_frames PORT_UNSAVED;
static float g_peak PORT_UNSAVED;          /* the loudest sample before the clamp, full scale = 1 */
static uint32_t g_clipped PORT_UNSAVED;    /* samples the clamp cut */
static uint64_t g_frame_hash;              /* the last frame's output (mixer_frame_hash) */
static double g_frame_carry;
/* the player's volumes (1: as the game plays it): settings, a load leaves them (PORT_UNSAVED) */
static float g_music_gain PORT_UNSAVED = 1.0f;
static float g_effects_gain PORT_UNSAVED = 1.0f;
static bool g_device_check PORT_UNSAVED = false;  /* --sound-device-check */

/* The echo's delay line (stereo, interleaved), its length in output samples and gains. */
static float g_echo_line[2 * ECHO_MAX_SAMPLES];
static int g_echo_len = 1;
static int g_echo_at;
static float g_echo_feedback;
static float g_echo_volume;

static float per_sample_keep(float tau_s) {
    if (tau_s <= 0.0f) return 1.0f;
    return (float)exp(-1.0 / ((double)tau_s * OUT_RATE));
}

static bool voice_ok(int v) { return v >= 0 && v < MIXER_VOICES; }

void mixer_start(int voice, const converted_sample* sample, double hz, float left, float right,
                 const sound_envelope* env, bool let_go, bool echo) {
    if (!voice_ok(voice) || sample == NULL || env == NULL || sample->num_samples == 0) return;
    mix_voice* m = &g_voice[voice];
    if (m->phase != ENV_OFF && m->sample != NULL && m->level > 0.0f) {
        g_taken[voice] = *m;
        g_taken[voice].phase = ENV_CUT;
        g_taken[voice].cut_sub = m->level / (TAKEN_FADE_SECONDS * OUT_RATE);
    }
    m->sample = sample;
    m->echo = echo;
    m->pos = 0.0;
    m->step = hz / OUT_RATE;
    m->left = left;
    m->right = right;
    m->env = *env;
    m->let_go = let_go;
    m->level = 0.0f;
    m->attack_add = (env->attack_s > 0.0f) ? (float)(1.0 / ((double)env->attack_s * OUT_RATE)) : 1.0f;
    m->decay_keep = per_sample_keep(env->decay_tau_s);
    m->sustain_keep = per_sample_keep(env->sustain_tau_s);
    m->cut_sub = (env->release_s > 0.0f) ? (float)(1.0 / ((double)env->release_s * OUT_RATE)) : 1.0f;
    m->phase = ENV_ATTACK;
}

void mixer_set_pitch(int voice, double hz) {
    if (voice_ok(voice)) g_voice[voice].step = hz / OUT_RATE;
}

void mixer_set_volume(int voice, float left, float right) {
    if (!voice_ok(voice)) return;
    g_voice[voice].left = left;
    g_voice[voice].right = right;
}

void mixer_let_go(int voice) {
    if (voice_ok(voice)) g_voice[voice].let_go = true;
}

void mixer_cut(int voice) {
    if (voice_ok(voice) && g_voice[voice].phase != ENV_OFF) g_voice[voice].phase = ENV_CUT;
}

void mixer_stop_all(void) {
    memset(g_voice, 0, sizeof g_voice);
    memset(g_taken, 0, sizeof g_taken);
    memset(g_echo_line, 0, sizeof g_echo_line);
    g_echo_at = 0;
}

void mixer_set_master(float gain) { g_master = gain; }

void mixer_set_voice_effect(int voice, bool effect) {
    if (voice_ok(voice)) g_voice[voice].effect = effect;
}

void mixer_set_volumes(float music, float effects) {
    g_music_gain = music;
    g_effects_gain = effects;
}

void mixer_set_device_gain(float gain) {
    if (g_stream != NULL) SDL_SetAudioStreamGain(g_stream, gain);
}

void mixer_set_echo(float delay_s, float feedback, float volume) {
    int len = (int)lrint((double)delay_s * OUT_RATE);
    if (len < 1) len = 1;
    if (len > ECHO_MAX_SAMPLES) len = ECHO_MAX_SAMPLES;
    if (len != g_echo_len) {
        memset(g_echo_line, 0, sizeof g_echo_line);
        g_echo_at = 0;
        g_echo_len = len;
    }
    g_echo_feedback = feedback;
    g_echo_volume = volume;
}

/* The sample at index i, past the end wrapped into the loop (or silence without one). */
static float sample_at(const converted_sample* s, long i) {
    if (i < 0) return 0.0f;
    if ((size_t)i >= s->num_samples) {
        if (!s->loops || s->loop_sample >= s->num_samples) return 0.0f;
        size_t len = s->num_samples - s->loop_sample;
        i = (long)(s->loop_sample + ((size_t)i - s->num_samples) % len);
    }
    return (float)s->pcm[i];
}

static float envelope_next(mix_voice* m) {
    switch (m->phase) {
        case ENV_ATTACK:
            m->level += m->attack_add;
            if (m->level >= 1.0f) {
                m->level = 1.0f;
                m->phase = ENV_DECAY;
            }
            break;
        case ENV_DECAY:
            m->level *= m->decay_keep;
            if (m->level <= m->env.sustain_level) {
                m->level = m->env.sustain_level;
                m->phase = ENV_SUSTAIN;
            }
            break;
        case ENV_SUSTAIN:
            if (m->let_go) {
                m->level *= m->sustain_keep;
                if (m->level < SILENT_LEVEL) m->phase = ENV_OFF;
            }
            break;
        case ENV_CUT:
            m->level -= m->cut_sub;
            if (m->level <= 0.0f) m->phase = ENV_OFF;
            break;
        case ENV_OFF:
        default:
            break;
    }
    if (m->phase == ENV_OFF) {
        m->level = 0.0f;
        m->sample = NULL;
    }
    return m->level;
}

static void render(float* out, int frames) {
    static float send[2 * MAX_FRAME_SAMPLES];
    memset(out, 0, sizeof(float) * 2u * (size_t)frames);
    memset(send, 0, sizeof(float) * 2u * (size_t)frames);
    for (int v = 0; v < 2 * MIXER_VOICES; ++v) {
        mix_voice* m = v < MIXER_VOICES ? &g_voice[v] : &g_taken[v - MIXER_VOICES];
        if (m->phase == ENV_OFF || m->sample == NULL) continue;
        const converted_sample* s = m->sample;
        const float kind = m->effect ? g_effects_gain : g_music_gain;
        for (int i = 0; i < frames; ++i) {
            long n = (long)m->pos;
            float t = (float)(m->pos - (double)n);
            float p0 = sample_at(s, n - 1), p1 = sample_at(s, n), p2 = sample_at(s, n + 1),
                  p3 = sample_at(s, n + 2);
            float y = p1 + 0.5f * t * (p2 - p0 + t * (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3 +
                                                       t * (3.0f * (p1 - p2) + p3 - p0)));
            float e = envelope_next(m);
            float l = y * e * m->left, r = y * e * m->right;
            if (kind != 1.0f) {  /* the player's volume (1: the game's mix, untouched) */
                l *= kind;
                r *= kind;
            }
            out[2 * i] += l;
            out[2 * i + 1] += r;
            if (m->echo) {
                send[2 * i] += l;
                send[2 * i + 1] += r;
            }
            if (m->phase == ENV_OFF) break;
            m->pos += m->step;
            if (m->pos >= (double)s->num_samples) {
                if (!s->loops || s->loop_sample >= s->num_samples) {
                    m->phase = ENV_OFF;
                    m->sample = NULL;
                    break;
                }
                double len = (double)(s->num_samples - s->loop_sample);
                while (m->pos >= (double)s->num_samples) m->pos -= len;
            }
        }
    }
    /* The echo: what the line gives back now was sent `g_echo_len` samples ago. */
    for (int i = 0; i < frames; ++i) {
        float* at = &g_echo_line[2 * g_echo_at];
        for (int c = 0; c < 2; ++c) {
            float wet = at[c];
            at[c] = send[2 * i + c] + wet * g_echo_feedback;
            out[2 * i + c] = out[2 * i + c] * g_master + wet * g_echo_volume;
        }
        if (++g_echo_at >= g_echo_len) g_echo_at = 0;
    }
    const float gain = convert_pcm_gain() * OUTPUT_HEADROOM;
    for (int i = 0; i < 2 * frames; ++i) {
        float x = out[i] * gain;
        float a = fabsf(x);
        if (a > g_peak) g_peak = a;
        if (a > 1.0f) ++g_clipped;
        out[i] = x > 1.0f ? 1.0f : (x < -1.0f ? -1.0f : x);
    }
}

static void wav_put_u32(uint8_t* p, uint32_t v) {
    p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}

static void wav_close(void) {
    if (g_wav == NULL) return;
    uint8_t h[44];
    memcpy(h, "RIFF", 4);
    wav_put_u32(h + 4, 36u + g_wav_frames * 4u);
    memcpy(h + 8, "WAVEfmt ", 8);
    wav_put_u32(h + 16, 16u);
    h[20] = 1; h[21] = 0;  /* PCM */
    h[22] = 2; h[23] = 0;  /* stereo */
    wav_put_u32(h + 24, OUT_RATE);
    wav_put_u32(h + 28, OUT_RATE * 4u);
    h[32] = 4; h[33] = 0;
    h[34] = 16; h[35] = 0;
    memcpy(h + 36, "data", 4);
    wav_put_u32(h + 40, g_wav_frames * 4u);
    fseek(g_wav, 0, SEEK_SET);
    fwrite(h, 1, sizeof h, g_wav);
    fclose(g_wav);
    g_wav = NULL;
    printf("sound wav: %u frames at %d Hz written, peak %.4f, clipped %u\n",
           (unsigned)g_wav_frames, OUT_RATE, (double)g_peak, (unsigned)g_clipped);
    fflush(stdout);
}

void mixer_open_wav(const char* path) {
    g_wav = fopen(path, "wb");
    if (g_wav == NULL) port_fatal("--sound-wav: cannot open the file for writing");
    uint8_t blank[44] = {0};
    fwrite(blank, 1, sizeof blank, g_wav);
    atexit(wav_close);
}

static void device_report(void) {
    const device_feed_counts c = device_feed_read_counts();
    printf("sound device: %u frames, ran dry %u times, %u frames dropped, queue %d to %d samples\n", c.frames, c.dry,
           c.dropped, c.queue_min, c.queue_max);
    fflush(stdout);
}

void mixer_device_check(void) { g_device_check = true; }

void mixer_open_device(void) {
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        fprintf(stderr, "sound: no audio (%s)\n", SDL_GetError());
        return;
    }
    SDL_AudioSpec spec;
    spec.format = SDL_AUDIO_F32;
    spec.channels = 2;
    spec.freq = OUT_RATE;
    g_stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, NULL, NULL);
    if (g_stream == NULL) {
        fprintf(stderr, "sound: no audio device (%s)\n", SDL_GetError());
        return;
    }
    device_feed_start(g_stream);
    if (g_device_check) {
        SDL_SetAudioStreamGain(g_stream, 0.0f);
        SDL_AudioSpec dev;
        int dev_samples = 0;
        if (SDL_GetAudioDeviceFormat(SDL_GetAudioStreamDevice(g_stream), &dev, &dev_samples)) {
            printf("sound device: %s, %d Hz, %d channels, %d samples a time\n", SDL_GetCurrentAudioDriver(), dev.freq,
                   dev.channels, dev_samples);
        }
        atexit(device_report);
    }
    SDL_ResumeAudioStreamDevice(g_stream);
}

uint64_t mixer_frame_hash(void) {
    return g_frame_hash;
}

void mixer_output_frame(void) {
    if (g_stream == NULL && g_wav == NULL) return;
    g_frame_carry += FRAME_SECONDS * OUT_RATE;
    int frames = (int)g_frame_carry;
    g_frame_carry -= frames;
    if (frames > MAX_FRAME_SAMPLES) frames = MAX_FRAME_SAMPLES;
    float buf[2 * MAX_FRAME_SAMPLES];
    render(buf, frames);
    uint64_t h = 0xCBF29CE484222325ULL;
    const unsigned char* bytes = (const unsigned char*)buf;
    for (size_t i = 0; i < (size_t)frames * 2u * sizeof(float); ++i) {
        h = (h ^ bytes[i]) * 0x100000001B3ULL;
    }
    g_frame_hash = h;
    if (g_stream != NULL && device_feed_put(buf, frames)) {
        port_report_sound(port_frame_number());  /* the debug report: the device ran dry before this frame */
        if (g_device_check) printf("sound device: ran dry before frame %lu\n", port_frame_number());
    }
    if (g_wav != NULL) {
        int16_t pcm[2 * MAX_FRAME_SAMPLES];
        for (int i = 0; i < 2 * frames; ++i) pcm[i] = (int16_t)lrintf(buf[i] * 32767.0f);
        fwrite(pcm, sizeof(int16_t), (size_t)(2 * frames), g_wav);
        g_wav_frames += (uint32_t)frames;
    }
}
