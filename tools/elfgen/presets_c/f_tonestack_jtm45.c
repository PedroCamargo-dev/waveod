/*
 * Marshall JTM45 (1962 Bluesbreaker) — Authentic Multi-Channel Circuit (ARM Cortex-M7)
 *
 * Built directly on WaveOD's bit-accurate Brit 45 / 45+ / 45JP components (blocks/amps/brit.h):
 *  - Normal Channel: Booming, dark, woody (+35.5 dB @ 80 Hz -> +14.4 dB @ 6 kHz), thick vintage blues breakup
 *  - High Treble Channel: Glassy bright-cap chime & bark (+22.7 dB @ 80 Hz -> +40.3 dB @ 6 kHz)
 *  - Jumpered Channel: Parallel patch of Normal (Norm Body) + High Treble (Gain), summed into V2
 *  - Stage 1 (40 - 40 e^-0.2|x|, 4x + 40-tap FIR) -> Exact JTM45 56k/270pF Tone Stack (double)
 *    -> Stage 2 KT66 Power Clipper (+-1.5, 4x + 40-tap FIR) with dynamic GZ34 Sag -> Presence -> KT66 BRIT45_POWER[4]
 */
#include "blocks/amps/brit.h"
#include "amp_voicing.h"

enum { K_GAIN, K_BASS, K_MIDDLE, K_TREBLE, K_PRESENCE, K_VOLUME, K_CHANNEL, K_NORM_BODY, K_SAG };

static const struct wvfx_param jtm45_params[] = {
    { "Gain",      0.0f, 100.0f, 1.0f, 50.0f, K_GAIN,      0x15, 0, 0, 0, 0 },
    { "Bass",      0.0f, 100.0f, 1.0f, 48.0f, K_BASS,      0x15, 0, 0, 0, 0 },
    { "Middle",    0.0f, 100.0f, 1.0f, 55.0f, K_MIDDLE,    0x15, 0, 0, 0, 0 },
    { "Treble",    0.0f, 100.0f, 1.0f, 60.0f, K_TREBLE,    0x15, 0, 0, 0, 0 },
    { "Presence",  0.0f, 100.0f, 1.0f, 55.0f, K_PRESENCE,  0x15, 0, 0, 0, 0 },
    { "Volume",    0.0f, 100.0f, 1.0f, 55.0f, K_VOLUME,    0x15, 0, 0, 0, 0 },
    { "Channel",   0.0f,   2.0f, 1.0f,  2.0f, K_CHANNEL,   0,    0, 0, "Normal\0High Treb\0Jumpered\0", 0 },
    { "Norm Body", 0.0f, 100.0f, 1.0f, 45.0f, K_NORM_BODY, 0x15, 0, 0, 0, 0 },
    { "GZ34 Sag",  0.0f, 100.0f, 1.0f, 35.0f, K_SAG,       0x15, 0, 0, 0, 0 },
};

struct jtm45_state {
    float volume, treble;
    float gain1, gain2, bass, middle, presence;
    int   chan;
    float sag_env;
    struct fos nrm_gain_c;
    struct sos pres_c;
    struct sos_state pre[3], nrm_lowpass, brt_eq1, brt_eq2, pres, power[4];
    struct fos_state nrm_gain_s;
    struct stage s1, s2;
    struct tone3 brt_gain, tone;
};

static void set_nrm_gain(struct jtm45_state *s, float g)
{
    s->nrm_gain_c = (struct fos){ g * BRIT45_NRM_GAIN_K, g * -BRIT45_NRM_GAIN_K, BRIT45_NRM_GAIN_A1 };
}

static void set_jtm_presence(struct jtm45_state *s, int chan, float p)
{
    if (chan == 0)
        presence45_shelf(&s->pres_c, st_exp2f(p * 1.8851943f));
    else
        presence45_set_d(&s->pres_c, p);
}

static int jtm45_init(void *state, void *buffer, const struct wvfx_env *env, const float *k)
{
    (void)buffer; (void)env;
    struct jtm45_state *s = (struct jtm45_state *)state;
    *s = (struct jtm45_state){ 0 };
    int chan = (int)(wvfx_clamp(k[K_CHANNEL], 0.0f, 2.0f) + 0.5f);
    s->chan     = chan;
    s->gain1    = st_taper(st_pow3, k[K_GAIN]);
    s->gain2    = st_taper(st_pow3, k[K_NORM_BODY]) * 0.5f;
    s->presence = st_taper(st_pow2, k[K_PRESENCE]);
    s->volume   = k[K_VOLUME] * 0.01f;
    s->bass     = st_taper(st_pow3, k[K_BASS]);
    s->middle   = k[K_MIDDLE] * 0.01f;
    s->treble   = k[K_TREBLE] * 0.01f;

    set_nrm_gain(s, chan == 0 ? s->gain1 : s->gain2);
    brit45_brt_gain(&s->brt_gain, s->gain1);
    tone_brit_d(&s->tone, &BRIT45_TS_D, s->bass, s->middle, s->treble);
    set_jtm_presence(s, chan, s->presence);
    return 0;
}

static void jtm45_process(void *state, const struct wvfx_io *io)
{
    struct jtm45_state *s = (struct jtm45_state *)state;
    const float *k = io->knobs;
    int   chan   = (int)(wvfx_clamp(k[K_CHANNEL], 0.0f, 2.0f) + 0.5f);
    float g_main = st_taper(st_pow3, k[K_GAIN]);
    float g_body = st_taper(st_pow3, k[K_NORM_BODY]) * 0.5f;
    float pres   = st_taper(st_pow2, k[K_PRESENCE]);
    float vol_t  = k[K_VOLUME] * 0.01f;
    float bass   = st_taper(st_pow3, k[K_BASS]);
    float middle = k[K_MIDDLE] * 0.01f;
    float treb_t = k[K_TREBLE] * 0.01f;
    float sag    = wvfx_clamp(k[K_SAG], 0.0f, 100.0f) * 0.01f;

    float *p = io->io, x[WVFX_MAX_FRAMES], y[WVFX_MAX_FRAMES], vol[WVFX_MAX_FRAMES];
    const int n = io->frames <= WVFX_MAX_FRAMES ? io->frames : WVFX_MAX_FRAMES;
    if (!io->enabled || n <= 0) {
        for (int i = 0; i < n; i++) {
            s->volume = st_glide(s->volume, vol_t);
            s->treble = st_glide(s->treble, treb_t);
        }
        return;
    }

    float nrm_target = (chan == 0) ? g_main : g_body;
    if (s->gain1 != g_main || s->gain2 != nrm_target || s->chan != chan) {
        s->gain1 = g_main;
        s->gain2 = nrm_target;
        set_nrm_gain(s, nrm_target);
        brit45_brt_gain(&s->brt_gain, g_main);
    }
    if (s->presence != pres || s->chan != chan) {
        s->presence = pres;
        s->chan = chan;
        set_jtm_presence(s, chan, pres);
    }

    for (int i = 0; i < n; i++)
        x[i] = p[2 * i];
    for (int j = 0; j < 3; j++)
        sos_block(&BRIT45_PRE[j], &s->pre[j], x, n);

    if (chan == 0) {
        /* Pure Normal Channel (Brit 45): huge woody low-end & warm bluesy breakup */
        for (int i = 0; i < n; i++) {
            float nr = sos_run_div(&BRIT45_NRM_LOWPASS, &s->nrm_lowpass, fos_run(&s->nrm_gain_c, &s->nrm_gain_s, x[i]));
            y[i] = nr * 0.13f;
        }
    } else if (chan == 1) {
        /* Pure High Treble Channel (Brit 45+): bright-cap sparkle & chime */
        for (int i = 0; i < n; i++)
            y[i] = tone3_run_std(&s->brt_gain, x[i]);
        sos_block(&BRIT45_BRT_EQ1, &s->brt_eq1, y, n);
        sos_block(&BRIT45_BRT_EQ2, &s->brt_eq2, y, n);
        for (int i = 0; i < n; i++)
            y[i] = st_scale(y[i], 0.13);
    } else {
        /* Jumpered (Brit 45JP): High Treble + Normal summed in parallel */
        for (int i = 0; i < n; i++)
            y[i] = tone3_run_std(&s->brt_gain, x[i]);
        sos_block(&BRIT45_BRT_EQ1, &s->brt_eq1, y, n);
        sos_block(&BRIT45_BRT_EQ2, &s->brt_eq2, y, n);
        for (int i = 0; i < n; i++) {
            float nr = sos_run_div(&BRIT45_NRM_LOWPASS, &s->nrm_lowpass, fos_run(&s->nrm_gain_c, &s->nrm_gain_s, x[i]));
            y[i] = st_scale(nr + y[i], 0.13);
        }
    }

    stage40_block(&s->s1, y, n);

    for (int i = 0; i < n; i++) {
        s->volume = st_glide(s->volume, vol_t);
        s->treble = st_glide(s->treble, treb_t);
        if (s->treble != treb_t || s->bass != bass || s->middle != middle) {
            s->bass = bass;
            s->middle = middle;
            tone_brit_d(&s->tone, &BRIT45_TS_D, s->bass, s->middle, s->treble);
        }
        float v = tone3_run(&s->tone, st_scale(y[i], 0.1));
        /* GZ34 Tube Rectifier B+ Sag before KT66 power stage */
        float av = st_abs(v);
        s->sag_env += (av > s->sag_env ? 0.008f : 0.0003f) * (av - s->sag_env);
        float droop = 1.0f / (1.0f + sag * 0.85f * s->sag_env);
        y[i] = v * (1.0f + sag * 0.35f) * droop;
        vol[i] = s->volume;
    }

    stage15_block(&s->s2, y, n);

    for (int i = 0; i < n; i++)
        y[i] = sos_run_div_b1(&s->pres_c, &s->pres, y[i]);
    for (int j = 0; j < 4; j++)
        sos_block(&BRIT45_POWER[j], &s->power[j], y, n);

    float out_k = (chan == 0) ? 1.3979349f : 0.44f;
    for (int i = 0; i < n; i++)
        p[2 * i] = p[2 * i + 1] = y[i] * out_k * vol[i];
}

const struct wvfx_desc f_tonestack_jtm45_block = {
    .magic       = WVFX_MAGIC,
    .abi         = WVFX_ABI,
    .id          = 0x57049bf6u,
    .menu        = WVFX_AMP,
    .nparams     = sizeof(jtm45_params) / sizeof(jtm45_params[0]),
    .flags       = 0,
    .name        = "JTM45 Bluesbreaker",
    .category    = "Amp Pro",
    .params      = jtm45_params,
    .state_size  = sizeof(struct jtm45_state),
    .buffer_size = 0,
    .init        = jtm45_init,
    .process     = jtm45_process,
    .poll        = 0,
};
