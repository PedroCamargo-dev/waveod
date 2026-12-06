/*
 * Dual Ping-Pong — Strymon TimeLine Dual / Dotted-8th Stereo Delay (ARM Cortex-M7)
 *
 * Clean-room DSP:
 * - Independent Left / Right musical subdivisions (1/4, Dot 8th, 1/8, Triplet, 1/16) synced to Tempo!
 * - Adjustable Ping-Pong cross-feedback (0% = independent dual stereo, 100% = full ping-pong bounce)
 * - Clean studio modulation + Hi/Lo Cut filter in the feedback loop
 */
#include <stddef.h>
#include <stdint.h>
#include "sdk/wvfx.h"
#include "sdk/wvfx_math.h"

void *memset(void *d, int c, size_t n);

#define DD_LEN  65536u
#define DD_MASK 65535u

struct dualdly_state {
    float buf_l[DD_LEN];
    float buf_r[DD_LEN];
    uint32_t wpos;
    float del_l_sm, del_r_sm;
    float lfo_ph;
    float lp_l, lp_r, hp_l, hp_r;
    float bypass_mix;
    float sr;
};

/* Musical beat multipliers: 1/4=1.0, Dot 8th=0.75, 1/8=0.5, 8th Trip=0.333, 1/16=0.25 */
static const float SUB_MULT[5] = { 1.0f, 0.75f, 0.5f, 0.333333f, 0.25f };

static const struct wvfx_param dualdly_params[] = {
    { "Tempo",   40.0f,  220.0f,   1.0f, 120.0f, 0, 0, 1, 0, 0, "%.0f BPM" },
    { "Sub L",    0.0f,    4.0f,   1.0f,   1.0f, 1, 0, 0, 0, "1/4\0Dot 8\01/8\0Trip\01/16\0", 0 },
    { "Sub R",    0.0f,    4.0f,   1.0f,   0.0f, 2, 0, 0, 0, "1/4\0Dot 8\01/8\0Trip\01/16\0", 0 },
    { "Feedback", 0.0f,   95.0f,   1.0f,  48.0f, 3, 0, 0, 0, 0, "%.0f%%" },
    { "PingPong", 0.0f,  100.0f,   1.0f,  75.0f, 4, 0, 0, 0, 0, "%.0f%%" },
    { "Mod",      0.0f,  100.0f,   1.0f,  25.0f, 5, 0, 0, 0, 0, "%.0f%%" },
    { "Hi Cut", 1200.0f, 12000.0f, 100.0f, 5200.0f, 6, 0, 0, 0, 0, "%.0f Hz" },
    { "Mix",      0.0f,  100.0f,   1.0f,  36.0f, 7, 0, 0, 0, 0, "%.0f%%" },
};

static inline float read_d(const float *buf, float pos)
{
    int i0 = (int)wvm_floorf(pos);
    float f = pos - (float)i0;
    uint32_t a = (uint32_t)i0 & DD_MASK;
    uint32_t b = (a + 1u) & DD_MASK;
    return buf[a] + (buf[b] - buf[a]) * f;
}

static int dualdly_init(void *state, void *buffer, const struct wvfx_env *env, const float *knobs)
{
    (void)knobs;
    struct dualdly_state *st = (struct dualdly_state *)buffer;
    if (!st) return WVFX_ERR_NO_MEMORY;
    memset(st, 0, sizeof(*st));
    st->sr = env->rate > 0.0f ? env->rate : 44100.0f;
    st->del_l_sm = 0.375f * st->sr;
    st->del_r_sm = 0.500f * st->sr;
    st->bypass_mix = 1.0f;
    *(struct dualdly_state **)state = st;
    return 0;
}

static void dualdly_process(void *state, const struct wvfx_io *io)
{
    struct dualdly_state *st = *(struct dualdly_state **)state;
    if (!st) return;
    int frames = io->frames;
    if (frames <= 0) return;
    if (frames > WVFX_MAX_FRAMES) frames = WVFX_MAX_FRAMES;

    float target_bp = io->enabled ? 1.0f : 0.0f;
    if (target_bp == 0.0f && st->bypass_mix == 0.0f)
        return;

    float bpm   = wvfx_clamp(io->knobs[0], 40.0f, 220.0f);
    int sub_l   = (int)(wvfx_clamp(io->knobs[1], 0.0f, 4.0f) + 0.5f);
    int sub_r   = (int)(wvfx_clamp(io->knobs[2], 0.0f, 4.0f) + 0.5f);
    float fb    = wvfx_clamp(io->knobs[3], 0.0f, 95.0f) * 0.01f;
    float xfeed = wvfx_clamp(io->knobs[4], 0.0f, 100.0f) * 0.01f;
    float mod   = wvfx_clamp(io->knobs[5], 0.0f, 100.0f) * 0.01f;
    float hi_hz = wvfx_clamp(io->knobs[6], 1200.0f, 12000.0f);
    float mix   = wvfx_clamp(io->knobs[7], 0.0f, 100.0f) * 0.01f;

    float beat_s = (60.0f / bpm) * st->sr;
    float tgt_l = beat_s * SUB_MULT[sub_l];
    float tgt_r = beat_s * SUB_MULT[sub_r];
    if (tgt_l > (float)(DD_LEN - 128u)) tgt_l = (float)(DD_LEN - 128u);
    if (tgt_r > (float)(DD_LEN - 128u)) tgt_r = (float)(DD_LEN - 128u);

    float lp_a = 1.0f - wvm_expf(-6.2831853f * hi_hz / st->sr);
    if (lp_a > 0.98f) lp_a = 0.98f;
    float mod_s = mod * 44.0f;

    float *x = io->io;
    float bm = st->bypass_mix;
    float dbm = wvfx_ramp_step(bm, target_bp, frames);

    for (int f = 0; f < frames; f++) {
        bm += dbm;
        float dl = x[2 * f];
        float dr = x[2 * f + 1];

        st->del_l_sm += (tgt_l - st->del_l_sm) * 0.0025f;
        st->del_r_sm += (tgt_r - st->del_r_sm) * 0.0025f;

        st->lfo_ph += 0.72f / st->sr;
        if (st->lfo_ph >= 1.0f) st->lfo_ph -= 1.0f;
        float s = wvm_sinf(6.2831853f * st->lfo_ph);
        float c = wvm_cosf(6.2831853f * st->lfo_ph);

        float wp = (float)st->wpos;
        float rl = read_d(st->buf_l, wp - (st->del_l_sm + s * mod_s));
        float rr = read_d(st->buf_r, wp - (st->del_r_sm + c * mod_s));

        st->lp_l += lp_a * (rl - st->lp_l);
        st->lp_r += lp_a * (rr - st->lp_r);
        st->hp_l += 0.010f * (st->lp_l - st->hp_l);
        st->hp_r += 0.010f * (st->lp_r - st->hp_r);
        float fl = st->lp_l - st->hp_l;
        float fr = st->lp_r - st->hp_r;

        float fb_l = fl * (1.0f - xfeed) + fr * xfeed;
        float fb_r = fr * (1.0f - xfeed) + fl * xfeed;

        /* In strong ping-pong, bias initial injection left so repeats bounce cleanly L -> R -> L */
        float in_l = dl * (0.5f + 0.5f * xfeed) + dr * (0.5f * xfeed);
        float in_r = dr * (1.0f - 0.85f * xfeed);

        st->buf_l[st->wpos & DD_MASK] = wvm_tanhf(in_l + fb_l * fb);
        st->buf_r[st->wpos & DD_MASK] = wvm_tanhf(in_r + fb_r * fb);
        st->wpos++;

        float ol = dl + rl * mix;
        float or_ = dr + rr * mix;
        x[2 * f]     = dl * (1.0f - bm) + ol * bm;
        x[2 * f + 1] = dr * (1.0f - bm) + or_ * bm;
    }
    st->bypass_mix = target_bp;
}

const struct wvfx_desc bp_dual_delay_block = {
    .magic = WVFX_MAGIC,
    .abi = WVFX_ABI,
    .id = WVFX_ID(WVFX_DLY, 0x8A07),
    .menu = WVFX_DLY,
    .nparams = (uint8_t)(sizeof(dualdly_params) / sizeof(dualdly_params[0])),
    .flags = 0,
    .pad = 0,
    .name = "Dual Ping-Pong",
    .category = "Boutique",
    .params = dualdly_params,
    .state_size = (uint32_t)sizeof(void *),
    .buffer_size = (uint32_t)sizeof(struct dualdly_state),
    .init = dualdly_init,
    .process = dualdly_process,
    .poll = 0,
};
