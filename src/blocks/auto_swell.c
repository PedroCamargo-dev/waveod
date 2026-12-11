/*
 * Auto Swell (DYN menu, waveod's): every note fades in from silence, a volume pedal swept by itself, keyed by the
 * clean guitar at the chain's input (or, if asked, the signal at the block).
 *
 *   sensitivity  0..100 %: the key's floor (-30 .. -70 dB) and the jump that counts as a new note (12 .. 4 dB)
 *   attack       the swell's length, 10..4000 ms, or a note division of the tempo (Sync)
 *   curve        Linear (the amplitude), Log (u^3, a volume pedal's audio taper), S-Curve (smoothstep)
 *   depth        where each swell starts: -90 dB = silence
 *   trigger      Every Note (a new pick swells again, also over a ringing note) / After Silence (only a note that
 *                starts out of silence)
 *   key          Input (the guitar before the chain, io->aux) / Chain (the signal arriving at the block)
 *
 * Detector: the key's peak (both channels) through a fast follower (0.2 ms up, 30 ms down) and, behind it, a slow
 * one (40 ms). A note starts when the fast one crosses the floor after silence (below the floor - 6 dB for 10 ms),
 * or, in Every Note, when it jumps over the slow one by the sensitivity's jump; no new note for 60 ms after one.
 * On guitar it sees a pick 0.2-1.5 ms after the string starts.
 *
 * Look-ahead: the audio goes through a 6 ms line, the key does not. A new note over a raised gain ducks it to the
 * depth along a smoothstep in 4 ms, all before that note reaches the output, so neither the ringing note's cut nor
 * the new pick clicks; the swell starts as the note comes out of the line, from the depth to unity along the curve
 * over the attack. In silence the gain falls to the depth (80 ms), so a note out of silence starts there.
 * The 6 ms are heard only while the block is on, where the swell hides every attack anyway. Bypassed, the output
 * crossfades to the direct signal in 20 ms (the detector keeps running) and is then the input itself; it starts at
 * unity, so a preset loading does not dip.
 */
#include "sdk/wvfx.h"

enum { K_SENS, K_ATTACK, K_CURVE, K_DEPTH, K_TRIGGER, K_KEY, K_SYNC };

static const struct wvfx_param params[] = {
    { "Sensitivity", 0.0f, 100.0f, 1.0f, 75.0f, K_SENS, 0, 0, 0, 0, "%.0f%%" },
    { "Attack", 10.0f, 4000.0f, 10.0f, 400.0f, K_ATTACK, 0, 0x10 | K_SYNC, 0, 0, "%.0f ms" },
    { "Curve", 0.0f, 2.0f, 1.0f, 1.0f, K_CURVE, 0, 0, 0, "Linear\0Log\0S-Curve\0", 0 },
    { "Depth", -90.0f, -6.0f, 1.0f, -90.0f, K_DEPTH, 0, 0, 0, 0, "%.0f dB" },
    { "Trigger", 0.0f, 1.0f, 1.0f, 0.0f, K_TRIGGER, 0, 0, 0, "Every Note\0After Silence\0", 0 },
    { "Key", 0.0f, 1.0f, 1.0f, 0.0f, K_KEY, 0, 0, 0, "Input\0Chain\0", 0 },
    { "Sync", 0.0f, 1.0f, 1.0f, 0.0f, K_SYNC, 0, 0x20 | K_ATTACK, 0, "Off\0On\0", 0 },
};

#define FAST_UP_MS    0.2f
#define FAST_DOWN_MS  30.0f
#define SLOW_MS       40.0f
#define HYSTERESIS    0.5f              /* -6 dB: below floor x this is silence */
#define QUIET_MS      10.0f             /* that long, and the next note starts out of silence */
#define REFRACTORY_MS 60.0f
#define AHEAD_MS      6.0f              /* the audio's line: the detection (<= 1.5 ms) + the duck fit in it */
#define DUCK_MS       4.0f
#define FALL_MS       80.0f             /* the gain to the depth in silence */
#define BYPASS_MS     20.0f
#define LINE          320               /* frames: 6 ms at up to 53 kHz */

enum { P_IDLE, P_DUCK, P_SWELL, P_HELD };

struct state {
    float rate;
    float fast, slow;                   /* the key's followers */
    float gain;                         /* the swell's gain, 0..1 */
    float from;                         /* the gain a duck started at */
    float u;                            /* where the swell is, 0..1 */
    float wet;                          /* 1 = the swell's output, 0 = the direct signal (bypassed) */
    uint32_t quiet;                     /* samples below the floor's hysteresis */
    uint32_t refractory;                /* samples before another note may start */
    uint32_t ducked;                    /* samples since the duck started */
    uint32_t ahead;                     /* the line's length in samples */
    uint32_t pos;                       /* the line's write position */
    uint8_t phase;
    uint8_t silent;                     /* the key has been quiet: the next note starts out of silence */
    float line[2 * LINE];               /* the audio, interleaved */
};

static int option(float v, int n)
{
    int i = (int)(v + 0.5f);
    return i < 0 ? 0 : i >= n ? n - 1 : i;
}

static float shape(float u, int curve)
{
    switch (curve) {
    case 1:
        return u * u * u;
    case 2:
        return u * u * (3.0f - 2.0f * u);
    default:
        return u;
    }
}

/* the swell's length in samples (Sync: a division of the beat, as the Delay's Time) */
static float attack_samples(const float *k, uint32_t beat_ms, float rate)
{
    float ms = wvfx_clamp(k[K_ATTACK], 10.0f, 4000.0f);
    if (k[K_SYNC] >= 0.5f) {
        static const float beats[11] = { 4.0f, 2.0f, 3.0f, 4.0f / 3.0f, 1.0f, 1.5f, 2.0f / 3.0f, 0.5f, 0.75f,
                                         1.0f / 3.0f, 0.25f };
        ms = wvfx_clamp((float)(beat_ms & 0xffffu) * beats[option(k[K_ATTACK], 11)], 10.0f, 8000.0f);
    }
    return ms * 0.001f * rate;
}

static int init(void *state, void *buffer, const struct wvfx_env *env, const float *knobs)
{
    (void)buffer;
    (void)knobs;
    struct state *s = state;
    s->rate = env->rate;
    s->fast = s->slow = 0.0f;
    s->gain = s->from = 1.0f;           /* starts at unity: no dip when the preset loads */
    s->u = 1.0f;
    s->wet = 1.0f;
    s->quiet = 0;
    /* the followers start at 0: a note ringing while the preset loads is no new note, the slow one catches up first */
    s->refractory = (uint32_t)(REFRACTORY_MS * 0.001f * env->rate);
    s->ducked = 0;
    uint32_t ahead = (uint32_t)(AHEAD_MS * 0.001f * env->rate + 0.5f);
    s->ahead = ahead < 1 ? 1 : ahead > LINE ? LINE : ahead;
    s->pos = 0;
    s->phase = P_HELD;
    s->silent = 0;
    for (int i = 0; i < 2 * LINE; i++)
        s->line[i] = 0.0f;
    return 0;
}

static void process(void *state, const struct wvfx_io *io)
{
    struct state *s = state;
    const float *k = io->knobs;
    const float rate = s->rate;
    const float sens = wvfx_clamp(k[K_SENS], 0.0f, 100.0f) * 0.01f;
    const float floor = wvfx_db(-30.0f - 40.0f * sens), close = floor * HYSTERESIS;
    const float jump = wvfx_db(12.0f - 8.0f * sens);
    const int every = option(k[K_TRIGGER], 2) == 0;
    const int curve = option(k[K_CURVE], 3);
    const float depth_db = wvfx_clamp(k[K_DEPTH], -90.0f, -6.0f);
    const float depth = depth_db <= -89.5f ? 0.0f : wvfx_db(depth_db);
    const float du = 1.0f / attack_samples(k, io->beat_ms, rate);
    const uint32_t duck_n = (uint32_t)(DUCK_MS * 0.001f * rate), ahead = s->ahead;
    const float dv = 1.0f / (float)duck_n;
    const float up = wvfx_coef(FAST_UP_MS, rate), down = wvfx_coef(FAST_DOWN_MS, rate);
    const float sc = wvfx_coef(SLOW_MS, rate), fall = wvfx_coef(FALL_MS, rate);
    const float dwet = 1.0f / (BYPASS_MS * 0.001f * rate);
    const uint32_t quiet_n = (uint32_t)(QUIET_MS * 0.001f * rate);
    const uint32_t refr_n = (uint32_t)(REFRACTORY_MS * 0.001f * rate);
    /* the key is read before the frame is written over: Chain keys on the block's own input, undelayed */
    const float *key = k[K_KEY] >= 0.5f || !io->aux ? io->io : io->aux;
    float *x = io->io;
    float fast = s->fast, slow = s->slow, g = s->gain, u = s->u, wet = s->wet;
    const float wet_to = io->enabled ? 1.0f : 0.0f;    /* bypassed, the detector and the swell go on */
    uint32_t pos = s->pos;
    for (int f = 0; f < io->frames; f++) {
        float a = key[2 * f] < 0 ? -key[2 * f] : key[2 * f], b = key[2 * f + 1] < 0 ? -key[2 * f + 1] : key[2 * f + 1];
        float p = a > b ? a : b;
        fast = p > fast ? p + (fast - p) * up : fast * down;
        slow = fast + (slow - fast) * sc;
        if (s->refractory)
            s->refractory--;
        if (fast < close) {
            if (s->quiet < quiet_n)
                s->quiet++;
            else if (!s->silent) {
                s->silent = 1;
                s->phase = P_IDLE;
            }
        } else {
            s->quiet = 0;
        }
        if (fast >= floor && !s->refractory && (s->silent || (every && fast > slow * jump))) {
            s->silent = 0;
            s->refractory = refr_n;
            s->phase = P_DUCK;          /* down to the depth, then wait for the note to leave the line */
            s->from = g;
            s->ducked = 0;
            u = 0.0f;
        }
        switch (s->phase) {
        case P_IDLE:
            g = depth + (g - depth) * fall;
            break;
        case P_DUCK:
            if (s->ducked < duck_n) {
                float v = (float)s->ducked * dv;
                g = s->from + (depth - s->from) * v * v * (3.0f - 2.0f * v);
            } else {
                g = depth;
            }
            if (++s->ducked < ahead)
                break;
            s->phase = P_SWELL;         /* the note reaches the output */
            break;
        case P_SWELL:
            u += du;
            if (u >= 1.0f) {
                u = 1.0f;
                s->phase = P_HELD;
            }
            g = depth + (1.0f - depth) * shape(u, curve);
            break;
        default:
            g = 1.0f;
            break;
        }
        float *l = &s->line[2 * pos];
        uint32_t rd = pos >= ahead ? pos - ahead : pos + LINE - ahead;
        float dl = s->line[2 * rd], dr = s->line[2 * rd + 1];
        l[0] = x[2 * f];
        l[1] = x[2 * f + 1];
        pos = pos + 1 >= LINE ? 0 : pos + 1;
        wet = wet < wet_to ? (wet + dwet > wet_to ? wet_to : wet + dwet) : (wet - dwet < wet_to ? wet_to : wet - dwet);
        if (wet < 1.0f) {
            float gw = wet * g, d = 1.0f - wet;
            x[2 * f] = gw * dl + d * x[2 * f];
            x[2 * f + 1] = gw * dr + d * x[2 * f + 1];
        } else {
            x[2 * f] = g * dl;
            x[2 * f + 1] = g * dr;
        }
    }
    s->fast = fast;
    s->slow = slow;
    s->gain = g;
    s->u = u;
    s->wet = wet;
    s->pos = pos;
}

const struct wvfx_desc auto_swell_block = {
    .magic = WVFX_MAGIC,
    .abi = WVFX_ABI,
    .id = WVFX_ID(WVFX_DYN, 3),
    .menu = WVFX_DYN,
    .nparams = sizeof params / sizeof params[0],
    .flags = 0,
    .name = "Auto Swell",
    .category = "Swell",
    .params = params,
    .state_size = sizeof(struct state),
    .buffer_size = 0,
    .init = init,
    .process = process,
    .poll = 0,
};
