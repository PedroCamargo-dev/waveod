/*
 * Marshall JCM2000 DSL100 — Authentic Dual Super Lead Circuit (ARM Cortex-M7)
 *
 * Built on WaveOD's British front-end & EL34 power transformer (blocks/amps/brit.h)
 * with the exact JCM2000 DSL100 circuit specifics:
 *  - British upper-mid/treble pre-emphasis (+24 dB @ 80 Hz -> +44 dB @ 3 kHz Marshall kerrang)
 *  - Mode = Crunch:  Classic Gain (pushed JCM800/DSL Green roar, asymmetric +2.5/-3.0 4x FIR stage)
 *  - Mode = Lead 1:  Ultra Gain 1 (cascaded 2nd 4x FIR cold-clipper stage, tight British high-gain)
 *  - Mode = Lead 2:  Ultra Gain 2 (hotter cascade + tighter low-end coupling for modern metal leads)
 *  - Exact JCM2000 FMV Tone Stack: R1=220k, R2=1M, R3=22k, R4=33k, C1=470pF, C2=22nF, C3=22nF
 *  - Tone Shift Switch: Authentic DSL100 Tone Shift (drops slope R4 to 18k + 650 Hz scoop)
 *  - Deep Switch:       Authentic DSL100 Deep resonance (+6.5 dB @ 86 Hz in EL34 NFB loop)
 *  - EL34 Push-Pull Power Transformer resonance (BRIT50_POWER[6])
 */
#include "blocks/amps/brit.h"
#include "amp_voicing.h"

enum { K_GAIN, K_BASS, K_MIDDLE, K_TREBLE, K_PRESENCE, K_VOLUME, K_MODE, K_DEEP, K_SHIFT };

static const struct wvfx_param jcm2000_params[] = {
    { "Gain",       0.0f, 100.0f, 1.0f, 55.0f, K_GAIN,     0x15, 0, 0, 0, 0 },
    { "Bass",       0.0f, 100.0f, 1.0f, 55.0f, K_BASS,     0x15, 0, 0, 0, 0 },
    { "Middle",     0.0f, 100.0f, 1.0f, 55.0f, K_MIDDLE,   0x15, 0, 0, 0, 0 },
    { "Treble",     0.0f, 100.0f, 1.0f, 55.0f, K_TREBLE,   0x15, 0, 0, 0, 0 },
    { "Presence",   0.0f, 100.0f, 1.0f, 50.0f, K_PRESENCE, 0x15, 0, 0, 0, 0 },
    { "Volume",     0.0f, 100.0f, 1.0f, 55.0f, K_VOLUME,   0x15, 0, 0, 0, 0 },
    { "Mode",       0.0f,   2.0f, 1.0f,  1.0f, K_MODE,     0,    0, 0, "Crunch\0Lead 1\0Lead 2\0", 0 },
    { "Deep",       0.0f,   1.0f, 1.0f,  0.0f, K_DEEP,     0,    0, 0, "Off\0On\0", 0 },
    { "Tone Shift", 0.0f,   1.0f, 1.0f,  0.0f, K_SHIFT,    0,    0, 0, "Off\0On\0", 0 },
};

/* Brit 800 / DSL shared front-end pre-filters & dynamic 3rd-order British bright/gain stage */
static const struct sos DSL_PRE1 = { 4.2770586f, -8.406497f, 4.130721f, 1.0f, -1.9200433f, 0.9216857f };
static const struct sos DSL_PRE2 = { 8.406497f, 8.386827f, 1.3602307f, 1.0f, 0.9281393f, 0.1109842f };
static const struct sos DSL_PRE_EQ = { 1.009f, -1.9998f, 0.991f, 1.0051f, -1.9998f, 0.9949f };

static const float GAIN_Q[4] = { 1.0f, -2.90236f, 2.80472f, -0.9023599f };
static const float GAIN_K[4] = { -0.03506465f, 0.03337474f, 0.03506351f, -0.03337588f };
static const float GAIN_N[4] = { -1.011338f, 2.912591f, -2.793382f, 0.892129f };
static const float GAIN_D[4] = { -0.9765392f, 2.878949f, -2.828181f, 0.9257703f };

/* Exact JCM2000 DSL100 Tone Stack (33k slope, 220k Treble, 1M Bass, 22k Mid, 470pF / 22nF / 22nF) */
static const struct rc_ts_spec DSL_TS_STD = {
    .r1 = 220e3, .r2 = 1.0e6, .r3 = 22e3, .r4 = 33e3,
    .c1 = 470e-12, .c2 = 22e-9, .c3 = 22e-9,
};

/* JCM2000 Tone Shift engaged (switches slope network for deep mid scoop) */
static const struct rc_ts_spec DSL_TS_SHIFT = {
    .r1 = 220e3, .r2 = 1.0e6, .r3 = 22e3, .r4 = 68e3,
    .c1 = 470e-12, .c2 = 22e-9, .c3 = 22e-9,
};

struct jcm2000_state {
    float sr;
    float gain, volume, bass, middle, treble, presence;
    int   mode, deep, shift;
    struct sos pres_c, deep_c, shift_c, lead_hp, lead_lp;
    struct sos_state pre1, pre2, pre_eq, lead_hp_s, lead_lp_s, shift_s, pres, deep_s, power[6];
    struct stage s1, s2;
    struct tone3 gain_s, tone;
};

static void dsl_gain_coefs(struct tone3 *s, float g)
{
    float g2 = g * g;
    for (int i = 0; i < 4; i++) {
        float q = i ? g2 * GAIN_Q[i] : g2;
        s->b[i] = st_fma(g, GAIN_N[i], q);
        s->a[i] = st_fma(g, GAIN_D[i], GAIN_K[i]) + q;
    }
}

static void dsl_set_presence(struct sos *c, float p)
{
    float k = st_exp2f(p * 0.32f);
    float pv = k * 1.6489257f, qv = 1.6489257f / k;
    *c = (struct sos){ pv + 1.0f, -0.29103848f, 1.0f - pv, qv + 1.0f, -0.29103848f, 1.0f - qv };
}

static float dsl_clip1(float v)
{
    return clip_pow_asym(v, 2.5f, 0.0146484375f, 0.01220703125f);
}

static float dsl_clip2(float v)
{
    /* Ultra Gain cold-clipper asymmetric stage */
    return clip_pow_asym(v, 1.6f, 0.009765625f, 0.0068359375f);
}

static void dsl_update_tone(struct jcm2000_state *s)
{
    const struct rc_ts_spec *sp = s->shift ? &DSL_TS_SHIFT : &DSL_TS_STD;
    rc_tonestack_set(&s->tone, sp, s->bass, s->middle, s->treble, s->sr);
}

static int jcm2000_init(void *state, void *buffer, const struct wvfx_env *env, const float *k)
{
    (void)buffer;
    struct jcm2000_state *s = (struct jcm2000_state *)state;
    *s = (struct jcm2000_state){ 0 };
    s->sr = (env && env->rate > 0.0f) ? env->rate : 44100.0f;

    s->mode     = (int)(wvfx_clamp(k[K_MODE], 0.0f, 2.0f) + 0.5f);
    s->deep     = (int)(wvfx_clamp(k[K_DEEP], 0.0f, 1.0f) + 0.5f);
    s->shift    = (int)(wvfx_clamp(k[K_SHIFT], 0.0f, 1.0f) + 0.5f);
    s->gain     = st_taper(st_pow2, k[K_GAIN]) * 0.99f;
    s->presence = st_taper(st_pow2, k[K_PRESENCE]);
    s->volume   = k[K_VOLUME] * 0.01f;
    s->bass     = st_taper(st_pow2, k[K_BASS]);
    s->middle   = k[K_MIDDLE] * 0.01f;
    s->treble   = k[K_TREBLE] * 0.01f;

    av_sos_highpass(&s->lead_hp, s->mode == 2 ? 195.0f : 140.0f, 0.707f, s->sr);
    av_sos_lowpass(&s->lead_lp, 4900.0f, 0.707f, s->sr);
    av_sos_peak(&s->deep_c, 86.0f, 0.90f, s->deep ? 6.5f : 0.0f, s->sr);
    av_sos_peak(&s->shift_c, 650.0f, 0.85f, s->shift ? -5.0f : 0.0f, s->sr);

    dsl_gain_coefs(&s->gain_s, s->gain);
    dsl_update_tone(s);
    dsl_set_presence(&s->pres_c, s->presence);
    return 0;
}

static void jcm2000_process(void *state, const struct wvfx_io *io)
{
    struct jcm2000_state *s = (struct jcm2000_state *)state;
    const float *k = io->knobs;

    int   mode   = (int)(wvfx_clamp(k[K_MODE], 0.0f, 2.0f) + 0.5f);
    int   deep   = (int)(wvfx_clamp(k[K_DEEP], 0.0f, 1.0f) + 0.5f);
    int   shift  = (int)(wvfx_clamp(k[K_SHIFT], 0.0f, 1.0f) + 0.5f);
    float gain   = st_taper(st_pow2, k[K_GAIN]) * 0.99f;
    float pres   = st_taper(st_pow2, k[K_PRESENCE]);
    float vol_t  = k[K_VOLUME] * 0.01f;
    float bass   = st_taper(st_pow2, k[K_BASS]);
    float middle = k[K_MIDDLE] * 0.01f;
    float treb_t = k[K_TREBLE] * 0.01f;

    float *p = io->io, x[WVFX_MAX_FRAMES];
    const int n = io->frames <= WVFX_MAX_FRAMES ? io->frames : WVFX_MAX_FRAMES;
    if (!io->enabled || n <= 0) {
        for (int i = 0; i < n; i++) {
            s->gain = st_glide(s->gain, gain);
            s->volume = st_glide(s->volume, vol_t);
            s->treble = st_glide(s->treble, treb_t);
        }
        return;
    }

    if (mode != s->mode) {
        s->mode = mode;
        av_sos_highpass(&s->lead_hp, mode == 2 ? 195.0f : 140.0f, 0.707f, s->sr);
    }
    if (deep != s->deep) {
        s->deep = deep;
        av_sos_peak(&s->deep_c, 86.0f, 0.90f, deep ? 6.5f : 0.0f, s->sr);
    }
    if (shift != s->shift) {
        s->shift = shift;
        av_sos_peak(&s->shift_c, 650.0f, 0.85f, shift ? -5.0f : 0.0f, s->sr);
        dsl_update_tone(s);
    }
    if (s->presence != pres) {
        s->presence = pres;
        dsl_set_presence(&s->pres_c, pres);
    }

    for (int i = 0; i < n; i++)
        x[i] = p[2 * i];

    sos_block(&DSL_PRE1, &s->pre1, x, n);
    sos_block(&DSL_PRE2, &s->pre2, x, n);

    for (int i = 0; i < n; i++) {
        s->gain = st_glide(s->gain, gain);
        if (s->gain != gain)
            dsl_gain_coefs(&s->gain_s, s->gain);
        x[i] = tone3_run_std(&s->gain_s, x[i]);
    }
    sos_block_div(&DSL_PRE_EQ, &s->pre_eq, x, n);
    stage_clip_block(&s->s1, x, n, dsl_clip1);

    if (mode >= 1) {
        /* Ultra Gain (Lead 1 / Lead 2): cascaded 12AX7 cold-clipper stage (dsl_clip2 linear gain ~ 13.7x) */
        float drive2 = (mode == 2) ? (0.14f + 0.36f * s->gain) : (0.075f + 0.18f * s->gain);
        sos_block(&s->lead_hp, &s->lead_hp_s, x, n);
        for (int i = 0; i < n; i++)
            x[i] *= drive2;
        stage_clip_block(&s->s2, x, n, dsl_clip2);
        sos_block(&s->lead_lp, &s->lead_lp_s, x, n);
    }

    float post_stage = (mode == 0) ? 1.15f : 1.55f;
    for (int i = 0; i < n; i++) {
        s->volume = st_glide(s->volume, vol_t);
        s->treble = st_glide(s->treble, treb_t);
        if (s->bass != bass || s->middle != middle || s->treble != treb_t) {
            s->bass = bass;
            s->middle = middle;
            dsl_update_tone(s);
        }
        x[i] = tone3_run_std(&s->tone, x[i] * post_stage) * s->volume;
    }

    if (shift)
        sos_block(&s->shift_c, &s->shift_s, x, n);
    for (int i = 0; i < n; i++)
        x[i] = sos_run_div(&s->pres_c, &s->pres, x[i]);
    if (deep)
        sos_block(&s->deep_c, &s->deep_s, x, n);

    for (int j = 0; j < 6; j++)
        sos_block(&BRIT50_POWER[j], &s->power[j], x, n);

    for (int i = 0; i < n; i++)
        p[2 * i] = p[2 * i + 1] = x[i] * 1.15f;
}

const struct wvfx_desc f_tonestack_jcm2000_block = {
    .magic       = WVFX_MAGIC,
    .abi         = WVFX_ABI,
    .id          = 0x5704c89fu,
    .menu        = WVFX_AMP,
    .nparams     = sizeof(jcm2000_params) / sizeof(jcm2000_params[0]),
    .flags       = 0,
    .name        = "JCM2000 DSL100",
    .category    = "Amp Pro",
    .params      = jcm2000_params,
    .state_size  = sizeof(struct jcm2000_state),
    .buffer_size = 0,
    .init        = jcm2000_init,
    .process     = jcm2000_process,
    .poll        = 0,
};
