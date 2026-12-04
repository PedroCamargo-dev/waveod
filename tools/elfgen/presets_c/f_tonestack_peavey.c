/*
 * Peavey 5150 / 6505 — Authentic High-Gain Metal Circuit (ARM Cortex-M7)
 *
 * Built directly on WaveOD's bit-accurate Halen 51 circuit (blocks/amps/halen_51.c):
 *  - Razor-tight pre-filters (+29.4 dB @ 80 Hz vs +53.8 dB @ 1.5 kHz, steep 6 kHz rolloff)
 *  - Asymmetric 39k cold-clipper stage (+-0.5, k 1/204.8 neg, 1/146.3 pos, 4x + 40-tap FIR)
 *  - Exact 5150 polynomial Tone Stack + authentic 6L6GC POWER[4] section
 *  - Added real 5150 front-panel controls:
 *      * Resonance (95 Hz power-amp NFB speaker thump; 50% = exact stock Halen 51)
 *      * Channel: Rhythm (Crunch) / Lead
 */
#include "amp_voicing.h"

enum { K_GAIN, K_BASS, K_MIDDLE, K_TREBLE, K_PRESENCE, K_RESONANCE, K_VOLUME, K_CHANNEL };

static const struct wvfx_param peavey_params[] = {
    { "Gain",      0.0f, 100.0f, 1.0f, 50.0f, K_GAIN,      0x15, 0, 0, 0, 0 },
    { "Bass",      0.0f, 100.0f, 1.0f, 50.0f, K_BASS,      0x15, 0, 0, 0, 0 },
    { "Middle",    0.0f, 100.0f, 1.0f, 50.0f, K_MIDDLE,    0x15, 0, 0, 0, 0 },
    { "Treble",    0.0f, 100.0f, 1.0f, 50.0f, K_TREBLE,    0x15, 0, 0, 0, 0 },
    { "Presence",  0.0f, 100.0f, 1.0f, 55.0f, K_PRESENCE,  0x15, 0, 0, 0, 0 },
    { "Resonance", 0.0f, 100.0f, 1.0f, 55.0f, K_RESONANCE, 0x15, 0, 0, 0, 0 },
    { "Volume",    0.0f, 100.0f, 1.0f, 55.0f, K_VOLUME,    0x15, 0, 0, 0, 0 },
    { "Channel",   0.0f,   1.0f, 1.0f,  1.0f, K_CHANNEL,   0,    0, 0, "Rhythm\0Lead\0", 0 },
};

static const struct sos PF[2] = {
    { 13.271702766418457f, -25.718732833862305f, 12.448835372924805f, 1.0f, -1.9052027463912964f,
      0.9086843729019165f },
    { 25.718732833862305f, 17.032678604125977f, 4.2849555015563965f, 1.0f, -0.6983562111854553f,
      0.04672899842262268f },
};
static const struct sos LOWPASS = { 0.008551985025405884f, 0.017103970050811768f, 0.008551985025405884f,
                                    1.1302413940429688f, -1.9657920598983765f, 0.8697585463523865f };
static const struct sos POWER[4] = {
    { 0.6875929832458496f, -1.313806414604187f, 0.6280083060264587f, 1.0f, -1.9427403211593628f,
      0.9442933201789856f },
    { 1.313806414604187f, 0.18840719759464264f, 0.3976357877254486f, 1.0f, 0.44458478689193726f,
      0.47705620527267456f },
    { 1.313806414604187f, -0.0710282027721405f, 1.0338363647460938f, 1.0f, -0.08692699670791626f,
      0.8083435297012329f },
    { 0.9007272124290466f, 1.313806414604187f, 0.6369361281394958f, 1.0f, 1.4017421007156372f,
      0.7002798914909363f },
};

struct peavey_state {
    float sr;
    float gain, volume, middle, treble;
    float bass, presence, resonance;
    struct sos gain_c, pres_c, res_c;
    struct sos_state pf[2], gs, lowpass, pres, res_s, power[4];
    struct stage st;
    struct tone3 tone;
};

static void pv_gain_set(struct sos *c, float g)
{
    float g2 = g * g;
    c->b0 = st_fma(g2, 0.9761977791786194f, g * -0.9834938049316406f);
    c->b1 = (g - g2) * 1.930508017539978f;
    c->b2 = st_fma(g2, 0.9543099999427795f, g * -0.9470140933990479f);
    c->a0 = st_fma(g, -0.9841318726539612f, -0.023460540920495987f) + g2;
    c->a1 = st_fma(g2, -1.9299739599227905f, st_fma(g, 1.9303300380706787f, -0.0009487656061537564f));
    c->a2 = st_fma(g2, 0.9310414791107178f, st_fma(g, -0.9465538263320923f, 0.022511780261993408f));
}

#define F st_fma
static void pv_tone_set(struct tone3 *o, float b, float m, float t)
{
    float m2 = m * m, t2 = t * t, tb = t * b, mb = m * b, m2b = m2 * b;
    float TB1 = tb * 0.7403758764266968f, TB3 = tb * 2.221127986907959f;
    float bk0 = b * 0.011833390220999718f, bk1 = b * 0.010508069768548012f;
    float n = F(t, 0.012469490058720112f, (bk0 + 0.0001911233994178474f) + TB1);
    n = F(F(t, 0.0009027631022036076f, b + 0.0162927508354187f), m, n);
    o->b[0] = F(F(t, -0.012860720045864582f, F(b, -0.5154638886451721f, -0.016151199117302895f)), m2, n);
    n = F(t, -0.03637984022498131f, -0.00016971799777820706f - (bk1 + TB3));
    n = F(F(t, 0.0383031889796257f, F(b, 1.4801119565963745f, 0.04637686163187027f)), m2, n);
    o->b[1] = F(F(t, -0.002429310930892825f, F(b, -2.871417999267578f, -0.046497538685798645f)), m, n);
    n = F(t, 0.035362351685762405f, (-0.0001911233994178474f - bk0) + TB3);
    n = F(F(t, 0.002150333020836115f, F(b, 2.7428359985351562f, 0.04415855184197426f)), m, n);
    o->b[2] = F(F(t, -0.038024209439754486f, F(b, -1.4138330221176147f, -0.044300101697444916f)), m2, n);
    n = F(t, -0.01145200990140438f, (bk1 + 0.00016971799777820706f) - TB1);
    n = F(F(t, 0.012581749819219112f, F(b, 0.4491845965385437f, 0.014074450358748436f)), m2, n);
    o->b[3] = F(F(t, -0.0006237850175239146f, F(b, -0.8714181184768677f, -0.013953760266304016f)), m, n);
    float F6 = (m2b * 0.10149919986724854f) * t2, F8 = (mb * 0.19690850377082825f) * t2;
    float F3 = (m2b * 0.3044975996017456f) * t2, F4 = (mb * 0.5907254219055176f) * t2;
    float d = (F(b, 0.8119447827339172f, 0.013666120357811451f) + F6) - F8;
    d = F(F(b, 1.0404020547866821f, 0.017919890582561493f), m, d);
    d = F(F(F(b, 0.17515060305595398f, 0.0031079279724508524f), m, F(b, 0.2012445032596588f, 0.003388399025425315f)),
          t, d);
    d = F(F(m, -0.003438778920099139f, F(b, -0.18712350726127625f, -0.0031501529738307f)), t2, d);
    o->a[0] = F(F(F(b, -0.09028381109237671f, -0.006299885921180248f), t,
                  F(t2, 0.006395489908754826f, F(b, -0.5362898707389832f, -0.030687719583511353f))), m2, d);
    d = (F(b, -2.2912399768829346f, -0.03747110068798065f) - F3) + F4;
    d = F(F(b, -2.985793113708496f, -0.05082378908991814f), m, d);
    d = F(F(m, 0.010181030258536339f, F(b, 0.557311475276947f, 0.009127738885581493f)), t2, d);
    d = F(F(F(b, -0.4949299097061157f, -0.008643620647490025f), m, F(b, -0.5711178779602051f, -0.009340442717075348f)),
          t, d);
    o->a[1] = F(F(F(b, 0.2551184892654419f, 0.017819780856370926f), t,
                  F(t2, -0.0191167201846838f, F(b, 1.5390690565109253f, 0.08752840012311935f))), m2, d);
    d = (F(b, 2.14955997467041f, 0.03416663035750389f) + F3) - F4;
    d = F(F(b, 2.85050892829895f, 0.04797609895467758f), m, d);
    d = F(F(F(b, 0.46440809965133667f, 0.007984988391399384f), m, F(b, 0.5391312837600708f, 0.008569782599806786f)),
          t, d);
    d = F(F(m, -0.010045729577541351f, F(b, -0.5532522797584534f, -0.008807807229459286f)), t2, d);
    o->a[2] = F(F(F(b, -0.23938560485839844f, -0.016750989481806755f), t,
                  F(t2, 0.019046980887651443f, F(b, -1.4693349599838257f, -0.08304011076688766f))), m2, d);
    d = (F(b, -0.6702619791030884f, -0.010359839536249638f) - F6) + F8;
    d = F(F(b, -0.905117928981781f, -0.015072209760546684f), m, d);
    d = F(F(m, 0.0033034749794751406f, F(b, 0.18306440114974976f, 0.0028302210848778486f)), t2, d);
    d = F(F(F(b, -0.14462879300117493f, -0.0024492950178682804f), m, F(b, -0.1692579984664917f, -0.0026172949001193047f)),
          t, d);
    o->a[3] = F(F(F(b, 0.07455091178417206f, 0.0052311010658741f), t,
                  F(t2, -0.006325745023787022f, F(b, 0.4665555953979492f, 0.026199430227279663f))), m2, d);
}
#undef F

static float pv_presence_knob(float k)
{
    return (int)(k * 2.55f) < 27 ? 0.01f : st_taper(st_pow4, k);
}

static void pv_presence_set(struct sos *c, float p)
{
    shelves_set_x(c, p * 0.830482006072998f, p * -0.16609640419483185f, 0.03563403710722923f, 0.07126807421445847f);
}

static float pv_clip(float x)
{
    return clip_pow_asym(x, 0.5f, 0.0048828125f, 0.0068359375f);
}

static int peavey_init(void *state, void *buffer, const struct wvfx_env *env, const float *k)
{
    (void)buffer;
    struct peavey_state *s = (struct peavey_state *)state;
    *s = (struct peavey_state){ 0 };
    s->sr = (env && env->rate > 0.0f) ? env->rate : 44100.0f;
    s->gain = st_taper(st_pow2_5, k[K_GAIN]);
    s->volume = k[K_VOLUME] * 0.01f;
    s->bass = st_taper(st_pow2_5, k[K_BASS]);
    s->middle = st_taper(st_pow2_5, k[K_MIDDLE]);
    s->treble = k[K_TREBLE] * 0.01f;
    s->presence = pv_presence_knob(k[K_PRESENCE]);
    s->resonance = k[K_RESONANCE];

    pv_gain_set(&s->gain_c, s->gain);
    pv_tone_set(&s->tone, s->bass, s->middle, s->treble);
    pv_presence_set(&s->pres_c, s->presence);
    av_sos_peak(&s->res_c, 96.0f, 0.85f, (s->resonance * 0.01f - 0.5f) * 13.0f, s->sr);
    return 0;
}

static void peavey_process(void *state, const struct wvfx_io *io)
{
    struct peavey_state *s = (struct peavey_state *)state;
    const float *k = io->knobs;
    int   lead   = (int)(wvfx_clamp(k[K_CHANNEL], 0.0f, 1.0f) + 0.5f);
    float gain   = st_taper(st_pow2_5, k[K_GAIN]);
    float volume = k[K_VOLUME] * 0.01f;
    float bass   = st_taper(st_pow2_5, k[K_BASS]);
    float middle = st_taper(st_pow2_5, k[K_MIDDLE]);
    float treble = k[K_TREBLE] * 0.01f;
    float pres   = pv_presence_knob(k[K_PRESENCE]);
    float res    = wvfx_clamp(k[K_RESONANCE], 0.0f, 100.0f);

    float *p = io->io, x[WVFX_MAX_FRAMES];
    const int n = io->frames <= WVFX_MAX_FRAMES ? io->frames : WVFX_MAX_FRAMES;
    if (!io->enabled || n <= 0) {
        for (int i = 0; i < n; i++) {
            s->gain = st_glide(s->gain, gain);
            s->volume = st_glide(s->volume, volume);
            s->middle = st_glide(s->middle, middle);
            s->treble = st_glide(s->treble, treble);
        }
        return;
    }

    if (s->presence != pres) {
        s->presence = pres;
        pv_presence_set(&s->pres_c, s->presence);
    }
    if (s->resonance != res) {
        s->resonance = res;
        av_sos_peak(&s->res_c, 96.0f, 0.85f, (res * 0.01f - 0.5f) * 13.0f, s->sr);
    }

    /* Rhythm channel drops pre-drive by ~11 dB for punchy 5150 Crunch while keeping tight bark */
    float ch_scale = lead ? 1.0f : 0.28f;
    for (int i = 0; i < n; i++)
        x[i] = p[2 * i] * ch_scale;

    sos_block(&PF[0], &s->pf[0], x, n);
    sos_block(&PF[1], &s->pf[1], x, n);

    for (int i = 0; i < n; i++) {
        s->gain = st_glide(s->gain, gain);
        if (s->gain != gain)
            pv_gain_set(&s->gain_c, s->gain);
        x[i] = sos_run_div(&s->gain_c, &s->gs, x[i]);
    }
    sos_block_div(&LOWPASS, &s->lowpass, x, n);
    stage_clip_block(&s->st, x, n, pv_clip);

    float post_makeup = lead ? 3.0f : 3.6f;
    for (int i = 0; i < n; i++) {
        s->volume = st_glide(s->volume, volume);
        s->middle = st_glide(s->middle, middle);
        s->treble = st_glide(s->treble, treble);
        if (s->bass != bass || s->middle != middle || s->treble != treble) {
            s->bass = bass;
            pv_tone_set(&s->tone, s->bass, s->middle, s->treble);
        }
        x[i] = tone3_run_b1b0(&s->tone, x[i]) * (post_makeup * s->volume);
    }

    sos_block(&s->pres_c, &s->pres, x, n);
    sos_block(&s->res_c, &s->res_s, x, n);
    for (int j = 0; j < 4; j++)
        sos_block(&POWER[j], &s->power[j], x, n);

    for (int i = 0; i < n; i++)
        p[2 * i] = p[2 * i + 1] = x[i] * 0.6196f;
}

const struct wvfx_desc f_tonestack_peavey_block = {
    .magic       = WVFX_MAGIC,
    .abi         = WVFX_ABI,
    .id          = 0x5704a399u,
    .menu        = WVFX_AMP,
    .nparams     = sizeof(peavey_params) / sizeof(peavey_params[0]),
    .flags       = 0,
    .name        = "Peavey 5150 / 6505",
    .category    = "Amp Pro",
    .params      = peavey_params,
    .state_size  = sizeof(struct peavey_state),
    .buffer_size = 0,
    .init        = peavey_init,
    .process     = peavey_process,
    .poll        = 0,
};
