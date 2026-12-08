/*
 * Reverse & Glitch — Creative Reverse / Stutter / +Oct Reverse Delay (ARM Cortex-M7)
 *
 * Clean-room DSP:
 * - Mode 0 (Reverse): Dual overlapping Hanning-windowed reverse playback heads (zero clicks!)
 * - Mode 1 (Glitch): Rhythmic micro-stutter buffer capture + pitch/pan scatter (Particle / Mood vibe)
 * - Mode 2 (Rev+Oct): Reverse delay at 2x speed (+1 Oct psychedelic reverse crystal cascades!)
 */
#include <stddef.h>
#include <stdint.h>
#include "sdk/wvfx.h"
#include "sdk/wvfx_math.h"

void *memset(void *d, int c, size_t n);

#define BUF_LEN  65536u
#define BUF_MASK 65535u
#define GL_LEN   8192u
#define GL_MASK  8191u

struct revgl_state {
    float buf_l[BUF_LEN];
    float buf_r[BUF_LEN];
    float gl_buf[GL_LEN];
    uint32_t wpos;
    float ph1, ph2;
    float anchor1, anchor2;
    uint32_t gl_cnt;
    uint32_t gl_slice;
    uint32_t gl_pos;
    uint32_t rng;
    float gl_pan;
    float lp_l, lp_r;
    float fb_l, fb_r;
    float bypass_mix;
    float sr;
};

static const struct wvfx_param revgl_params[] = {
    { "Mode",      0.0f,    2.0f,   1.0f,    0.0f, 0, 0, 0, 0,
      "Reverse\0Glitch\0Rev+Oct\0", 0 },
    { "Time",     80.0f, 1100.0f,  10.0f,  420.0f, 1, 0, 0, 0, 0, "%.0f ms" },
    { "Feedback",  0.0f,   85.0f,   1.0f,   45.0f, 2, 0, 0, 0, 0, "%.0f%%" },
    { "Glitch",   10.0f,  100.0f,   1.0f,   55.0f, 3, 0, 0, 0, 0, "%.0f%%" },
    { "Tone",   1200.0f, 12000.0f, 100.0f, 5800.0f, 4, 0, 0, 0, 0, "%.0f Hz" },
    { "Mix",       0.0f,  100.0f,   1.0f,   48.0f, 5, 0, 0, 0, 0, "%.0f%%" },
};

static inline float rd_buf(const float *b, float pos)
{
    int i0 = (int)wvm_floorf(pos);
    float f = pos - (float)i0;
    uint32_t a = (uint32_t)i0 & BUF_MASK;
    uint32_t c = (a + 1u) & BUF_MASK;
    return b[a] + (b[c] - b[a]) * f;
}

static inline float frand(struct revgl_state *st)
{
    uint32_t x = st->rng ? st->rng : 0x51a7c3d9u;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    st->rng = x;
    return (float)(x & 0x00ffffffu) * (1.0f / 16777216.0f);
}

static int revgl_init(void *state, void *buffer, const struct wvfx_env *env, const float *knobs)
{
    (void)knobs;
    struct revgl_state *st = (struct revgl_state *)buffer;
    if (!st) return WVFX_ERR_NO_MEMORY;
    memset(st, 0, sizeof(*st));
    st->sr = env->rate > 0.0f ? env->rate : 44100.0f;
    st->ph1 = 0.0f;
    st->ph2 = 0.5f;
    st->gl_slice = 2205u;
    st->rng = 0x2468ace1u;
    st->gl_pan = 0.5f;
    st->bypass_mix = 1.0f;
    *(struct revgl_state **)state = st;
    return 0;
}

static void revgl_process(void *state, const struct wvfx_io *io)
{
    struct revgl_state *st = *(struct revgl_state **)state;
    if (!st) return;
    int frames = io->frames;
    if (frames <= 0) return;
    if (frames > WVFX_MAX_FRAMES) frames = WVFX_MAX_FRAMES;

    float target_bp = io->enabled ? 1.0f : 0.0f;
    if (target_bp == 0.0f && st->bypass_mix == 0.0f) return;

    int mode       = (int)(wvfx_clamp(io->knobs[0], 0.0f, 2.0f) + 0.5f);
    float time_ms  = wvfx_clamp(io->knobs[1], 80.0f, 1100.0f);
    float fb       = wvfx_clamp(io->knobs[2], 0.0f, 85.0f) * 0.01f;
    float gl_amt   = wvfx_clamp(io->knobs[3], 10.0f, 100.0f) * 0.01f;
    float tone_hz  = wvfx_clamp(io->knobs[4], 1200.0f, 12000.0f);
    float mix      = wvfx_clamp(io->knobs[5], 0.0f, 100.0f) * 0.01f;

    float win_s = time_ms * 0.001f * st->sr;
    if (win_s < 1024.0f) win_s = 1024.0f;
    if (win_s > 48000.0f) win_s = 48000.0f;
    float ph_inc = 1.0f / win_s;
    float rev_spd = (mode == 2) ? 2.0f : 1.0f;

    float lp_a = 1.0f - wvm_expf(-6.2831853f * tone_hz / st->sr);
    if (lp_a > 0.98f) lp_a = 0.98f;

    float *x = io->io;
    float bm = st->bypass_mix;
    float dbm = wvfx_ramp_step(bm, target_bp, frames);

    for (int f = 0; f < frames; f++) {
        bm += dbm;
        float dl = x[2 * f];
        float dr = x[2 * f + 1];

        /* Write input + feedback to stereo circular delay line */
        st->buf_l[st->wpos & BUF_MASK] = wvm_tanhf(dl + st->fb_r * fb);
        st->buf_r[st->wpos & BUF_MASK] = wvm_tanhf(dr + st->fb_l * fb);

        float wl = 0.0f, wr = 0.0f;

        if (mode == 1) {
            /* Glitch / Micro-Stutter mode */
            float d_pos = (float)st->wpos - win_s;
            float base_l = rd_buf(st->buf_l, d_pos);
            float base_r = rd_buf(st->buf_r, d_pos * 0.9999f - 180.0f);
            float mono_d = 0.5f * (base_l + base_r);

            if (st->gl_cnt == 0u) {
                /* Capture new stutter grain from delayed signal */
                float sl_ms = 28.0f + (1.0f - gl_amt) * 110.0f + frand(st) * 45.0f;
                uint32_t sl = (uint32_t)(sl_ms * 0.001f * st->sr);
                if (sl < 512u) sl = 512u;
                if (sl > GL_LEN - 64u) sl = GL_LEN - 64u;
                st->gl_slice = sl;
                st->gl_pan = 0.2f + 0.6f * frand(st);
                st->gl_pos = 0u;
                st->gl_cnt = sl * (uint32_t)(2 + (int)(gl_amt * 4.0f));
            }
            if (st->gl_pos < st->gl_slice) {
                st->gl_buf[st->gl_pos] = mono_d;
            }
            uint32_t ridx = st->gl_pos % st->gl_slice;
            /* Short edge fade to prevent clicks on slice boundaries */
            float env = 1.0f;
            if (ridx < 64u) env = (float)ridx * (1.0f / 64.0f);
            else if (ridx > st->gl_slice - 64u) env = (float)(st->gl_slice - ridx) * (1.0f / 64.0f);
            float gs = st->gl_buf[ridx] * env;
            wl = base_l * 0.35f + gs * (1.0f - st->gl_pan) * 1.15f;
            wr = base_r * 0.35f + gs * st->gl_pan * 1.15f;
            st->gl_pos++;
            if (st->gl_cnt > 0u) st->gl_cnt--;
        } else {
            /* Dual Hanning-windowed reverse playback heads (Reverse or Rev+Oct) */
            st->ph1 += ph_inc;
            if (st->ph1 >= 1.0f) {
                st->ph1 -= 1.0f;
                st->anchor1 = (float)st->wpos - 4.0f;
            }
            st->ph2 += ph_inc;
            if (st->ph2 >= 1.0f) {
                st->ph2 -= 1.0f;
                st->anchor2 = (float)st->wpos - 4.0f;
            }
            float w1 = 0.5f - 0.5f * wvm_cosf(6.2831853f * st->ph1);
            float w2 = 0.5f - 0.5f * wvm_cosf(6.2831853f * st->ph2);
            float p1 = st->anchor1 - st->ph1 * win_s * rev_spd;
            float p2 = st->anchor2 - st->ph2 * win_s * rev_spd;

            wl = rd_buf(st->buf_l, p1) * w1 + rd_buf(st->buf_l, p2) * w2;
            wr = rd_buf(st->buf_r, p1 - 310.0f) * w1 + rd_buf(st->buf_r, p2 - 310.0f) * w2;
        }

        st->wpos++;

        st->lp_l += lp_a * (wl - st->lp_l);
        st->lp_r += lp_a * (wr - st->lp_r);
        st->fb_l = st->lp_l;
        st->fb_r = st->lp_r;

        float dry_g = 1.0f - mix * 0.50f;
        float wet_g = mix * 1.15f;
        x[2 * f]     = dl * (1.0f - bm) + (dl * dry_g + st->lp_l * wet_g) * bm;
        x[2 * f + 1] = dr * (1.0f - bm) + (dr * dry_g + st->lp_r * wet_g) * bm;
    }
    st->bypass_mix = target_bp;
}

const struct wvfx_desc bp2_reverse_glitch_block = {
    .magic = WVFX_MAGIC,
    .abi = WVFX_ABI,
    .id = WVFX_ID(WVFX_DLY, 0x8B03),
    .menu = WVFX_DLY,
    .nparams = (uint8_t)(sizeof(revgl_params) / sizeof(revgl_params[0])),
    .flags = 0,
    .pad = 0,
    .name = "Reverse & Glitch",
    .category = "Boutique II",
    .params = revgl_params,
    .state_size = (uint32_t)sizeof(void *),
    .buffer_size = (uint32_t)sizeof(struct revgl_state),
    .init = revgl_init,
    .process = revgl_process,
    .poll = 0,
};
