/*
 * Mesa/Boogie Dual Rectifier — Authentic Multi-Mode Circuit (ARM Cortex-M7)
 *
 * Built directly on WaveOD's bit-accurate Calif Dual V & Calif Dual M circuits (blocks/amps/calif.h):
 *  - Mode = Raw:     Lower-gain pushed crunch into Vintage NFB power section
 *  - Mode = Vintage: Exact Calif Dual V (NFB active, stage 1 +-25, asymmetric stage 2 +-3, DUALV_POWER[5])
 *  - Mode = Modern:  Exact Calif Dual M (NFB disconnected! +10 dB sub-bass & aggressive 2-3 kHz presence, DUALM_POWER[5])
 *  - Rectifier:      Tube (GZ34 spongy sag compression) vs Diode (bold tight silicon tracking)
 *  - Tight Switch:   Optional pre-distortion sub-bass tighten for drop-tuned riffs (Off = 100% pure loose Recto)
 */
#include "blocks/amps/calif.h"
#include "amp_voicing.h"

enum { K_GAIN, K_BASS, K_MIDDLE, K_TREBLE, K_PRESENCE, K_VOLUME, K_MODE, K_RECT, K_TIGHT };

static const struct wvfx_param mesa_params[] = {
    { "Gain",      0.0f, 100.0f, 1.0f, 55.0f, K_GAIN,     0x15, 0, 0, 0, 0 },
    { "Bass",      0.0f, 100.0f, 1.0f, 50.0f, K_BASS,     0x15, 0, 0, 0, 0 },
    { "Middle",    0.0f, 100.0f, 1.0f, 50.0f, K_MIDDLE,   0x15, 0, 0, 0, 0 },
    { "Treble",    0.0f, 100.0f, 1.0f, 55.0f, K_TREBLE,   0x15, 0, 0, 0, 0 },
    { "Presence",  0.0f, 100.0f, 1.0f, 50.0f, K_PRESENCE, 0x15, 0, 0, 0, 0 },
    { "Volume",    0.0f, 100.0f, 1.0f, 55.0f, K_VOLUME,   0x15, 0, 0, 0, 0 },
    { "Mode",      0.0f,   2.0f, 1.0f,  2.0f, K_MODE,     0,    0, 0, "Raw\0Vintage\0Modern\0", 0 },
    { "Rectifier", 0.0f,   1.0f, 1.0f,  1.0f, K_RECT,     0,    0, 0, "Tube\0Diode\0", 0 },
    { "Tight",     0.0f,   1.0f, 1.0f,  0.0f, K_TIGHT,    0,    0, 0, "Off\0On\0", 0 },
};

#define TS_V(F) { \
    F(0.01771808), F(0.000442952), F(0.01547534), F(-0.0003868835), \
    { F(0.01736307), F(-0.04890412), F(0.04582842), F(-0.01428737) }, \
    { F(0.02614062), F(-0.07612695), F(0.07385938), F(-0.02387305) }, \
    { F(0.6813673), F(-1.945197), F(1.846292), F(-0.5824625) }, \
    { F(-0.01703418), F(0.04862993), F(-0.04615731), F(0.01456156) }, \
    { F(1.108421), F(-3.106178), F(2.891579), F(-0.8938217) }, \
    { F(0.02895461), F(-0.07867671), F(0.07104787), F(-0.02132081) }, \
    { F(-0.009904502), F(0.02836346), F(-0.02690401), F(0.008445053) } }

#define TS_M(F) { \
    F(0.01742849), F(0.0004357122), F(0.01576493), F(-0.0003941233), \
    { F(0.01703656), F(-0.04859208), F(0.04615493), F(-0.01459941) }, \
    { F(0.02614062), F(-0.07612695), F(0.07385938), F(-0.02387305) }, \
    { F(0.6685962), F(-1.932426), F(1.859063), F(-0.5952336) }, \
    { F(-0.01671491), F(0.04831065), F(-0.04647658), F(0.01488084) }, \
    { F(1.084122), F(-3.082458), F(2.915878), F(-0.9175417) }, \
    { F(0.02831974), F(-0.07811142), F(0.07168208), F(-0.02188675) }, \
    { F(-0.009630778), F(0.02807525), F(-0.02717773), F(0.008733256) } }

static const struct brit_ts TONE_V = TS_V(ST_F);
static const struct brit_ts TONE_M = TS_M(ST_F);

/* Vintage / Raw power amp (with negative feedback) */
static const struct sos POWER_V[5] = {
    { 0.0110298f, -0.0208578f, 0.0098499f, 1.0f, -1.9830484f, 0.9832869f },
    { 1.7659975f, -3.5047934f, 1.738884f, 1.0f, -1.9960556f, 0.996068f },
    { 2.0264673f, -3.5047934f, 1.4807941f, 1.0f, -1.481333f, 0.5033294f },
    { 3.5047934f, -0.3522748f, 0.7531878f, 1.0f, 0.7461886f, 0.5952405f },
    { 3.5047934f, 3.1917987f, 0.3306191f, 1.0f, -0.3662435f, 0.0108067f },
};

/* Modern power amp (negative feedback disconnected: massive low-end & aggressive presence) */
static const struct sos POWER_M[5] = {
    { 0.6856151f, -1.3508667f, 0.6655459f, 1.0f, -1.9921937f, 0.9924503f },
    { 0.740451f, -1.3508667f, 0.6111739f, 1.0f, -1.8438501f, 0.8449786f },
    { 0.7400095f, -1.3508667f, 0.618928f, 1.0f, -1.6505494f, 0.6630856f },
    { 1.3508667f, -0.2702498f, 0.3697105f, 1.0f, -0.0697104f, 0.0661073f },
    { 1.3353673f, 1.3508667f, 0.7463793f, 1.0f, 1.193802f, 0.5987216f },
};

struct mesa_state {
    float gain, volume, middle, treble;
    float bass, presence;
    int   mode;
    float sag_env;
    struct sos pres_c, tight_hp;
    struct sos_state tight_s, pre, lowpass, pres, power[5];
    struct stage s1, s2;
    struct tone3 pf2, tone;
};

static float dualv_clip2(float x)
{
    return clip_pow_asym(x, 3.0f, 0.001953125f, 0.0009765625f);
}

static int mesa_init(void *state, void *buffer, const struct wvfx_env *env, const float *k)
{
    (void)buffer;
    struct mesa_state *s = (struct mesa_state *)state;
    *s = (struct mesa_state){ 0 };
    float sr = (env && env->rate > 0.0f) ? env->rate : 44100.0f;
    av_sos_highpass(&s->tight_hp, 145.0f, 0.707f, sr);

    int mode = (int)(wvfx_clamp(k[K_MODE], 0.0f, 2.0f) + 0.5f);
    s->mode     = mode;
    s->gain     = st_taper(st_pow2_5, k[K_GAIN]);
    s->presence = k[K_PRESENCE] * 0.01f;
    s->volume   = k[K_VOLUME] * 0.01f;
    s->bass     = st_taper(st_pow3, k[K_BASS]);
    s->middle   = k[K_MIDDLE] * 0.01f;
    s->treble   = k[K_TREBLE] * 0.01f;

    dual_pf2_set(&s->pf2, s->gain);
    tone_brit_f(&s->tone, mode == 2 ? &TONE_M : &TONE_V, s->bass, s->middle, s->treble);
    dual_presence_set(&s->pres_c, s->presence * 1.3287712f, s->presence * -0.1660964f);
    return 0;
}

static void mesa_process(void *state, const struct wvfx_io *io)
{
    struct mesa_state *s = (struct mesa_state *)state;
    const float *k = io->knobs;
    int   mode   = (int)(wvfx_clamp(k[K_MODE], 0.0f, 2.0f) + 0.5f);
    int   diode  = (int)(wvfx_clamp(k[K_RECT], 0.0f, 1.0f) + 0.5f);
    int   tight  = (int)(wvfx_clamp(k[K_TIGHT], 0.0f, 1.0f) + 0.5f);
    float gain   = st_taper(st_pow2_5, k[K_GAIN]);
    float pres   = k[K_PRESENCE] * 0.01f;
    float vol_t  = k[K_VOLUME] * 0.01f;
    float bass   = st_taper(st_pow3, k[K_BASS]);
    float mid_t  = k[K_MIDDLE] * 0.01f;
    float treb_t = k[K_TREBLE] * 0.01f;

    float *p = io->io, y[WVFX_MAX_FRAMES];
    const int n = io->frames <= WVFX_MAX_FRAMES ? io->frames : WVFX_MAX_FRAMES;
    if (!io->enabled || n <= 0) {
        for (int i = 0; i < n; i++) {
            s->gain = st_glide(s->gain, gain);
            s->volume = st_glide(s->volume, vol_t);
            s->middle = st_glide(s->middle, mid_t);
            s->treble = st_glide(s->treble, treb_t);
        }
        return;
    }

    if (mode != s->mode) {
        for (int j = 0; j < 5; j++)
            s->power[j] = (struct sos_state){ 0 };
        s->mode = mode;
        tone_brit_f(&s->tone, mode == 2 ? &TONE_M : &TONE_V, s->bass, s->middle, s->treble);
    }
    if (s->presence != pres) {
        s->presence = pres;
        dual_presence_set(&s->pres_c, s->presence * 1.3287712f, s->presence * -0.1660964f);
    }

    for (int i = 0; i < n; i++)
        y[i] = p[2 * i];
    if (tight)
        sos_block(&s->tight_hp, &s->tight_s, y, n);

    sos_block(&DUAL_PRE, &s->pre, y, n);

    float raw_scale = (mode == 0) ? 0.28f : 1.0f;
    for (int i = 0; i < n; i++) {
        s->gain = st_glide(s->gain, gain);
        if (s->gain != gain)
            dual_pf2_set(&s->pf2, s->gain);
        y[i] = tone3_run_std(&s->pf2, y[i] * (s->gain * raw_scale));
    }
    sos_block_div(&DUAL_LOWPASS, &s->lowpass, y, n);

    if (mode == 2)
        stage_pow_block(&s->s1, y, n, 20.0f, 0.00146484375f);
    else
        stage_pow_block(&s->s1, y, n, 25.0f, 0.0009765625f);

    const struct brit_ts *ts_spec = (mode == 2) ? &TONE_M : &TONE_V;
    for (int i = 0; i < n; i++) {
        s->volume = st_glide(s->volume, vol_t);
        s->middle = st_glide(s->middle, mid_t);
        s->treble = st_glide(s->treble, treb_t);
        if (s->treble != treb_t || s->bass != bass || s->middle != mid_t) {
            s->bass = bass;
            tone_brit_f(&s->tone, ts_spec, s->bass, s->middle, s->treble);
        }
        float v = s->volume * 0.8f * tone3_run_b1b0(&s->tone, y[i] * 0.1f);
        if (!diode) {
            /* GZ34 Tube Rectifier spongy sag vs Silicon Diode bold tracking */
            float av = st_abs(v);
            s->sag_env += (av > s->sag_env ? 0.010f : 0.0004f) * (av - s->sag_env);
            v *= 1.0f / (1.0f + 0.35f * s->sag_env);
        }
        y[i] = v;
    }

    if (mode == 2)
        stage_pow_block(&s->s2, y, n, 3.0f, 0.00390625f);
    else
        stage_clip_block(&s->s2, y, n, dualv_clip2);

    sos_block(&s->pres_c, &s->pres, y, n);

    const struct sos *pwr_sec = (mode == 2) ? POWER_M : POWER_V;
    for (int j = 0; j < 5; j++)
        sos_block(&pwr_sec[j], &s->power[j], y, n);

    float makeup = (mode == 0) ? 0.175f : 0.13977599f;
    for (int i = 0; i < n; i++)
        p[2 * i] = p[2 * i + 1] = y[i] * makeup;
}

const struct wvfx_desc f_tonestack_mesa_block = {
    .magic       = WVFX_MAGIC,
    .abi         = WVFX_ABI,
    .id          = 0x57048eafu,
    .menu        = WVFX_AMP,
    .nparams     = sizeof(mesa_params) / sizeof(mesa_params[0]),
    .flags       = 0,
    .name        = "Mesa Dual Rectifier",
    .category    = "Amp Pro",
    .params      = mesa_params,
    .state_size  = sizeof(struct mesa_state),
    .buffer_size = 0,
    .init        = mesa_init,
    .process     = mesa_process,
    .poll        = 0,
};
