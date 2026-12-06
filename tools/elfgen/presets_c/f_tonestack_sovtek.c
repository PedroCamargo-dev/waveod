/*
 * Sovtek MIG-50 / MIG-100H — Authentic Russian 5881 Tube Circuit (ARM Cortex-M7)
 *
 * Built on WaveOD's Tweed Bassman (blocks/amps/bman.h) & British power components (blocks/amps/brit.h)
 * with authentic Russian Sovtek circuit topology:
 *  - Exact Sovtek FMV Tone Stack: R1=250k, R2=1M, R3=25k, R4=47k, C1=500pF, C2=22nF, C3=22nF
 *  - Channel = MIG-50 N:   5F6-A/MIG-50 Ch I Normal (Tone Stack BEFORE envelope-sagging 5881 power stage!
 *                          Fat low-mids, huge clean/pushed headroom, chewy stoner breakup when cranked)
 *  - Channel = MIG-50 Bri: MIG-50 Ch II Bright (2nd-order bright-capped input -> Sovtek Tone Stack -> 5881 sag stage)
 *  - Channel = MIG-100H:   Hot-rodded Russian high-gain head (cascaded 12AX7 preamp stage40 with thick low-end
 *                          -> Sovtek 47k/500pF Tone Stack -> sagging 5881 power stage + BRIT45_POWER[4] resonance;
 *                          massive stoner/doom/grunge roar!)
 */
#include "blocks/amps/bman.h"
#include "blocks/amps/brit.h"
#include "amp_voicing.h"

enum { K_GAIN, K_BASS, K_MIDDLE, K_TREBLE, K_PRESENCE, K_VOLUME, K_CHANNEL };

static const struct wvfx_param sovtek_params[] = {
    { "Gain",     0.0f, 100.0f, 1.0f, 55.0f, K_GAIN,     0x15, 0, 0, 0, 0 },
    { "Bass",     0.0f, 100.0f, 1.0f, 55.0f, K_BASS,     0x15, 0, 0, 0, 0 },
    { "Middle",   0.0f, 100.0f, 1.0f, 60.0f, K_MIDDLE,   0x15, 0, 0, 0, 0 },
    { "Treble",   0.0f, 100.0f, 1.0f, 58.0f, K_TREBLE,   0x15, 0, 0, 0, 0 },
    { "Presence", 0.0f, 100.0f, 1.0f, 50.0f, K_PRESENCE, 0x15, 0, 0, 0, 0 },
    { "Volume",   0.0f, 100.0f, 1.0f, 55.0f, K_VOLUME,   0x15, 0, 0, 0, 0 },
    { "Channel",  0.0f,   2.0f, 1.0f,  2.0f, K_CHANNEL,  0,    0, 0, "MIG-50 N\0MIG-50 Bri\0MIG-100H\0", 0 },
};

/* Exact Sovtek Tone Stack: 47k slope, 500pF treble cap, 1M Bass, 25k Mid, 250k Treble */
static const struct rc_ts_spec SOVTEK_TS = {
    .r1 = 250e3, .r2 = 1.0e6, .r3 = 25e3, .r4 = 47e3,
    .c1 = 500e-12, .c2 = 22e-9, .c3 = 22e-9,
};

/* Bright channel 2nd-order gain section constants (from bman_bri.c) */
static const float BRI_GAIN_K[7] = {
    -1.1133790016174316f, -0.8866212964057922f, -0.9994331002235413f, -0.11400990188121796f,
    -0.00012854729720856994f, -1.0005669593811035f, 0.11388129740953445f,
};

#define SOV_N_PK   0.7871752977371216f
#define SOV_N_PC  -0.6563876271247864f
#define SOV_BRI_PK 0.38513273000717163f
#define SOV_BRI_PC 1.773593783378601f

struct sovtek_state {
    float sr;
    int   chan;
    struct bman_state b;
    struct fos gain_n_c;
    struct fos_state gs_n;
    struct sos gain_bri_c, mig100_mid;
    struct sos_state gs_bri, mig100_pre[3], mig100_mid_s, power[4];
    struct stage mig100_s1, mig100_s2;
};

static void sov_n_gain_set(struct fos *c, float g)
{
    c->b0 = g * 0.9994333982467651f;
    c->b1 = g * -0.9994333982467651f;
    c->a1 = -0.9988669157028198f;
}

static void sov_update_ts(struct sovtek_state *s)
{
    rc_tonestack_set(&s->b.tone, &SOVTEK_TS, s->b.bass, s->b.middle, s->b.treble, s->sr);
}

static int sovtek_init(void *state, void *buffer, const struct wvfx_env *env, const float *k)
{
    (void)buffer;
    struct sovtek_state *s = (struct sovtek_state *)state;
    *s = (struct sovtek_state){ 0 };
    s->sr = (env && env->rate > 0.0f) ? env->rate : 44100.0f;
    s->chan = (int)(wvfx_clamp(k[K_CHANNEL], 0.0f, 2.0f) + 0.5f);

    s->b.gain     = st_taper(st_pow2, k[K_GAIN]);
    s->b.presence = st_taper(st_pow1_5, k[K_PRESENCE]);
    s->b.volume   = k[K_VOLUME] * 0.01f;
    s->b.bass     = st_taper(st_pow3_5, k[K_BASS]);
    s->b.middle   = k[K_MIDDLE] * 0.01f;
    s->b.treble   = k[K_TREBLE] * 0.01f;

    sov_n_gain_set(&s->gain_n_c, s->b.gain);
    gain2_set(&s->gain_bri_c, s->b.gain, s->b.gain, BRI_GAIN_K);
    sov_update_ts(s);

    /* Fat Russian 380 Hz low-mid push on MIG-100H */
    av_sos_peak(&s->mig100_mid, 380.0f, 0.70f, 4.0f, s->sr);

    float pk = (s->chan == 0) ? SOV_N_PK : SOV_BRI_PK;
    float pc = (s->chan == 0) ? SOV_N_PC : SOV_BRI_PC;
    shelf_set(&s->b.pres_c, s->b.presence, BMAN_PRES_X, pk, pc);
    return 0;
}

static void sovtek_process(void *state, const struct wvfx_io *io)
{
    struct sovtek_state *s = (struct sovtek_state *)state;
    struct bman_state *b = &s->b;
    const float *kn = io->knobs;

    int   chan   = (int)(wvfx_clamp(kn[K_CHANNEL], 0.0f, 2.0f) + 0.5f);
    float gain   = st_taper(st_pow2, kn[K_GAIN]);
    float pres   = st_taper(st_pow1_5, kn[K_PRESENCE]);
    float vol_t  = kn[K_VOLUME] * 0.01f;
    float bass   = st_taper(st_pow3_5, kn[K_BASS]);
    float mid_t  = kn[K_MIDDLE] * 0.01f;
    float treb_t = kn[K_TREBLE] * 0.01f;

    float *p = io->io, x[WVFX_MAX_FRAMES], env_k[WVFX_MAX_FRAMES];
    const int n = io->frames <= WVFX_MAX_FRAMES ? io->frames : WVFX_MAX_FRAMES;
    if (!io->enabled || n <= 0) {
        for (int i = 0; i < n; i++) {
            b->gain   = st_glide(b->gain, gain);
            b->volume = st_glide(b->volume, vol_t);
            b->middle = st_glide(b->middle, mid_t);
            b->treble = st_glide(b->treble, treb_t);
        }
        return;
    }

    float pk = (chan == 0) ? SOV_N_PK : SOV_BRI_PK;
    float pc = (chan == 0) ? SOV_N_PC : SOV_BRI_PC;
    if (chan != s->chan || b->presence != pres) {
        if (chan != s->chan) {
            for (int j = 0; j < 4; j++)
                s->power[j] = (struct sos_state){ 0 };
        }
        s->chan = chan;
        b->presence = pres;
        shelf_set(&b->pres_c, pres, BMAN_PRES_X, pk, pc);
    }

    if (chan <= 1) {
        /*
         * Authentic Sovtek MIG-50 (Ch I Normal / Ch II Bright):
         * Sovtek 47k/500pF Tone Stack sits BEFORE the envelope-sagging 5881 power clipper!
         */
        for (int i = 0; i < n; i++) {
            b->gain   = st_glide(b->gain, gain);
            b->middle = st_glide(b->middle, mid_t);
            b->treble = st_glide(b->treble, treb_t);
            if (b->gain != gain) {
                if (chan == 0)
                    sov_n_gain_set(&s->gain_n_c, b->gain);
                else
                    gain2_set(&s->gain_bri_c, b->gain, b->gain, BRI_GAIN_K);
            }
            if (b->bass != bass || b->middle != mid_t || b->treble != treb_t) {
                b->bass = bass;
                sov_update_ts(s);
            }
            float v = bman_pre(b, p[2 * i]);
            if (chan == 0)
                v = fos_run_div(&s->gain_n_c, 1.0f, &s->gs_n, v);
            else
                v = sos_run_div(&s->gain_bri_c, &s->gs_bri, v);

            /* Sovtek 47k/500pF stack -> drives envelope-sagging 5881 power tubes */
            v = tone3_run_std(&b->tone, v) * 1.12f;
            env_k[i] = st_fma(amp_env_run(&b->env, v), 2.2f, 1.4f);
            x[i] = v;
        }
        bman_post_block(b, x, env_k, n);
        float out_lvl = (chan == 0) ? 72.0f : 48.0f;
        for (int i = 0; i < n; i++) {
            b->volume = st_glide(b->volume, vol_t);
            p[2 * i] = p[2 * i + 1] = bman_out(b, x[i], out_lvl);
        }
    } else {
        /*
         * Authentic Sovtek MIG-100H (Hot-Rodded Russian High-Gain Head):
         * Cascaded Russian 12AX7 preamp (thick low-mids + bright bite) -> stage40
         * -> Sovtek 47k/500pF Tone Stack -> pushed 5881 power clipper (stage15) -> 5881 transformer!
         */
        for (int i = 0; i < n; i++)
            x[i] = p[2 * i];
        for (int j = 0; j < 3; j++)
            sos_block(&BRIT45_PRE[j], &s->mig100_pre[j], x, n);
        sos_block(&s->mig100_mid, &s->mig100_mid_s, x, n);

        for (int i = 0; i < n; i++) {
            b->gain = st_glide(b->gain, gain);
            if (b->gain != gain) {
                sov_n_gain_set(&s->gain_n_c, b->gain);
                gain2_set(&s->gain_bri_c, b->gain, b->gain, BRI_GAIN_K);
            }
            /* Blend fat Russian low-end + hot-rodded bright stage */
            float vn = fos_run_div(&s->gain_n_c, 1.0f, &s->gs_n, x[i]);
            float vb = sos_run_div(&s->gain_bri_c, &s->gs_bri, x[i]);
            x[i] = (0.42f * vn + 0.88f * vb) * 0.065f;
        }
        stage40_block(&s->mig100_s1, x, n);

        for (int i = 0; i < n; i++) {
            b->middle = st_glide(b->middle, mid_t);
            b->treble = st_glide(b->treble, treb_t);
            if (b->bass != bass || b->middle != mid_t || b->treble != treb_t) {
                b->bass = bass;
                sov_update_ts(s);
            }
            x[i] = tone3_run_std(&b->tone, x[i] * 0.20f);
        }
        stage15_block(&s->mig100_s2, x, n);

        for (int i = 0; i < n; i++)
            x[i] = sos_run_div_b1(&b->pres_c, &b->pres, x[i]);
        for (int j = 0; j < 4; j++)
            sos_block(&BRIT45_POWER[j], &s->power[j], x, n);

        for (int i = 0; i < n; i++) {
            b->volume = st_glide(b->volume, vol_t);
            p[2 * i] = p[2 * i + 1] = x[i] * b->volume * 0.46f;
        }
    }
}

const struct wvfx_desc f_tonestack_sovtek_block = {
    .magic       = WVFX_MAGIC,
    .abi         = WVFX_ABI,
    .id          = 0x57049810u,
    .menu        = WVFX_AMP,
    .nparams     = sizeof(sovtek_params) / sizeof(sovtek_params[0]),
    .flags       = 0,
    .name        = "Sovtek MIG-50/100",
    .category    = "Amp Pro",
    .params      = sovtek_params,
    .state_size  = sizeof(struct sovtek_state),
    .buffer_size = 0,
    .init        = sovtek_init,
    .process     = sovtek_process,
    .poll        = 0,
};
