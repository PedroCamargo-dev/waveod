/*
 * Soldano SLO-100 — Authentic 3-Channel Boutique Circuit + Depth Mod (ARM Cortex-M7)
 *
 * Built directly on WaveOD's bit-accurate Sol 100 CL / OD / LD circuits (blocks/amps/sol.h):
 *  - Channel = Clean:     Exact Sol 100 CL (3D glassy clean / pushed boutique edge-of-breakup)
 *  - Channel = Crunch:    Exact Sol 100 OD (articulate, muscular hard-rock crunch)
 *  - Channel = Overdrive: Exact Sol 100 LD (creamy, vocal 1.5 kHz singing lead sustain + 5-section 5881 POWER)
 *  - Depth Knob:          Famous Soldano NFB Depth mod (92 Hz power-amp thump; 50% = stock SLO-100)
 */
#include "blocks/amps/sol.h"
#include "amp_voicing.h"

enum { K_GAIN, K_BASS, K_MIDDLE, K_TREBLE, K_PRESENCE, K_DEPTH, K_VOLUME, K_CHANNEL };

static const struct wvfx_param soldano_params[] = {
    { "Gain",     0.0f, 100.0f, 1.0f, 55.0f, K_GAIN,     0x15, 0, 0, 0, 0 },
    { "Bass",     0.0f, 100.0f, 1.0f, 50.0f, K_BASS,     0x15, 0, 0, 0, 0 },
    { "Middle",   0.0f, 100.0f, 1.0f, 55.0f, K_MIDDLE,   0x15, 0, 0, 0, 0 },
    { "Treble",   0.0f, 100.0f, 1.0f, 55.0f, K_TREBLE,   0x15, 0, 0, 0, 0 },
    { "Presence", 0.0f, 100.0f, 1.0f, 50.0f, K_PRESENCE, 0x15, 0, 0, 0, 0 },
    { "Depth",    0.0f, 100.0f, 1.0f, 55.0f, K_DEPTH,    0x15, 0, 0, 0, 0 },
    { "Volume",   0.0f, 100.0f, 1.0f, 55.0f, K_VOLUME,   0x15, 0, 0, 0, 0 },
    { "Channel",  0.0f,   2.0f, 1.0f,  2.0f, K_CHANNEL,  0,    0, 0, "Clean\0Crunch\0Overdrive\0", 0 },
};

/* Sol 100 CL pieces */
static const struct sos CL_PF3 = { 1.0424000024795532f, -1.9967999458312988f, 0.9575999975204468f, 1.1195000410079956f,
                                   -1.9967999458312988f, 0.8805000185966492f };
static const struct sos CL_POWER = { 1.056399941444397f, -1.98989999294281f, 0.9435999989509583f, 1.0884000062942505f,
                                     -1.98989999294281f, 0.9115999937057495f };

/* Sol 100 OD pieces */
static const struct sos OD_PF3 = { 1.038100004196167f, -1.9926999807357788f, 0.961899995803833f, 1.0957000255584717f,
                                   -1.9926999807357788f, 0.9042999744415283f };
static const struct sos OD_LOWPASS = { 0.07902348041534424f, 0.15804696083068848f, 0.07902348041534424f,
                                       1.3815776109695435f, -1.683906078338623f, 0.6184223890304565f };

/* Sol 100 LD pieces */
static const struct sos LD_PF[2] = {
    { 23.52809715270996f, -46.66475296020508f, 23.138200759887695f, 1.0f, -1.9310288429260254f,
      0.932539701461792f },
    { 46.66475296020508f, 27.0245304107666f, 0.9614920020103455f, 1.0f, -0.6675130128860474f,
      0.1544477939605713f },
};
static const struct sos LD_LOWPASS = { 0.011375010013580322f, 0.022750020027160645f, 0.011375010013580322f,
                                       1.1499934196472168f, -1.9544999599456787f, 0.8500065803527832f };
static const struct sos LD_POWER[5] = {
    { 0.6460756063461304f, -1.2878165245056152f, 0.641785204410553f, 1.0f, -1.9921696186065674f,
      0.9922720789909363f },
    { 0.6479961276054382f, -1.2878165245056152f, 0.6403282284736633f, 1.0f, -1.768524408340454f,
      0.7845985293388367f },
    { 0.6863203048706055f, -1.2878165245056152f, 0.6101462244987488f, 1.0f, -1.986055612564087f,
      0.9867311120033264f },
    { 1.2878165245056152f, -0.14118559658527374f, 0.0006817000103183091f, 1.0f, -0.9463592171669006f,
      0.11090680211782455f },
    { 1.2878165245056152f, -1.0170186758041382f, 0.11604160070419312f, 1.0f, -0.05773530155420303f,
      0.03105900064110756f },
};
static const struct brit_ts LD_TS = {
    .nb0 = 0.01778791f, .nk0 = 0.0004446978f, .nb1 = 0.01540551f, .nk1 = -0.0003851377f,
    .nm = { 0.01744181f, -0.04897936f, 0.04574968f, -0.01421213f },
    .nt = { 0.02614062f, -0.07612695f, 0.07385938f, -0.02387305f },
    .mb = { 0.6844468f, -1.948277f, 1.843213f, -0.5793829f },
    .m2 = { -0.01711117f, 0.04870692f, -0.04608032f, 0.01448457f },
    .db = { 1.11428f, -3.111898f, 2.88572f, -0.888102f },
    .dk = { 0.0291077f, -0.07881302f, 0.07089494f, -0.02118434f },
    .dm = { -0.009970506f, 0.02843295f, -0.026838f, 0.008375557f },
};

struct slo_state {
    float sr;
    int   chan;
    float depth;
    struct sol_state sol;
    struct sos depth_c;
    struct sos_state depth_s;
};

static void ld_gain_set(struct tone3 *o, float g)
{
    float g2 = g * g, g2c1 = g2 * -2.9761641025543213f, g2c2 = g2 * 2.95232892036438f;
    float g2c3 = g2 * -0.9761644005775452f;
    o->b[0] = st_fma(g, -1.0226759910583496f, g2);
    o->b[1] = st_fma(g, 2.998300075531006f, g2c1);
    o->b[2] = st_fma(g, -2.9296529293060303f, g2c2);
    o->b[3] = st_fma(g, 0.9540290832519531f, g2c3);
    o->a[0] = st_fma(g, -0.9876635074615479f, -0.03529201075434685f) + g2;
    o->a[1] = st_fma(g, 2.963855028152466f, 0.03416439890861511f) + g2c1;
    o->a[2] = st_fma(g, -2.964664936065674f, 0.035290781408548355f) + g2c2;
    o->a[3] = st_fma(g, 0.9884738922119141f, -0.034165628254413605f) + g2c3;
}

static void slo_presence_set(struct sos *c, int chan, float p)
{
    if (chan == 0)
        shelves_set_x(c, st_scale(p, 3.2) * 0.16609640419483185f, st_scale(p, -2.2) * 0.16609640419483185f,
                      SOL_PRES_K, SOL_PRES_G);
    else
        shelves_set(c, p, 0.5315085053443909f, -0.3654121160507202f, SOL_PRES_K, SOL_PRES_G);
}

static void slo_tone_update(struct sol_state *s, int chan)
{
    if (chan == 0)
        tmb_tone_set_d(&s->tone, &SOL_TS, s->bass, s->middle, s->treble);
    else if (chan == 1)
        tmb_tone_set(&s->tone, &SOL_TS, s->bass, s->middle, s->treble);
    else
        tone_brit_f(&s->tone, &LD_TS, s->bass, s->middle, s->treble);
}

static int soldano_init(void *state, void *buffer, const struct wvfx_env *env, const float *k)
{
    (void)buffer;
    struct slo_state *st = (struct slo_state *)state;
    *st = (struct slo_state){ 0 };
    st->sr = (env && env->rate > 0.0f) ? env->rate : 44100.0f;
    st->chan = (int)(wvfx_clamp(k[K_CHANNEL], 0.0f, 2.0f) + 0.5f);
    st->depth = k[K_DEPTH];

    struct sol_state *s = &st->sol;
    s->gain     = st_taper(st_pow2_5, k[K_GAIN]);
    s->volume   = k[K_VOLUME] * 0.01f;
    s->middle   = k[K_MIDDLE] * 0.01f;
    s->treble   = k[K_TREBLE] * 0.01f;
    s->bass     = st_taper(st_pow3, k[K_BASS]);
    s->presence = sol_presence_knob(k[K_PRESENCE]);

    ld_gain_set(&s->gain3, s->gain);
    slo_tone_update(s, st->chan);
    slo_presence_set(&s->pres_c, st->chan, s->presence);
    av_sos_peak(&st->depth_c, 92.0f, 0.85f, (st->depth * 0.01f - 0.5f) * 12.0f, st->sr);
    return 0;
}

static void soldano_process(void *state, const struct wvfx_io *io)
{
    struct slo_state *st = (struct slo_state *)state;
    struct sol_state *s = &st->sol;
    const float *k = io->knobs;

    int   chan   = (int)(wvfx_clamp(k[K_CHANNEL], 0.0f, 2.0f) + 0.5f);
    float gain   = st_taper(st_pow2_5, k[K_GAIN]);
    float bass   = st_taper(st_pow3, k[K_BASS]);
    float mid_t  = k[K_MIDDLE] * 0.01f;
    float treb_t = k[K_TREBLE] * 0.01f;
    float vol_t  = k[K_VOLUME] * 0.01f;
    float pres   = sol_presence_knob(k[K_PRESENCE]);
    float depth  = wvfx_clamp(k[K_DEPTH], 0.0f, 100.0f);

    float *p = io->io, x[WVFX_MAX_FRAMES];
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

    if (chan != st->chan) {
        s->pf[0] = s->pf[1] = s->pf3 = s->lowpass = (struct sos_state){ 0 };
        for (int j = 0; j < 5; j++)
            s->power[j] = (struct sos_state){ 0 };
        st->chan = chan;
        slo_tone_update(s, chan);
        slo_presence_set(&s->pres_c, chan, pres);
    }
    if (s->presence != pres) {
        s->presence = pres;
        slo_presence_set(&s->pres_c, chan, pres);
    }
    if (st->depth != depth) {
        st->depth = depth;
        av_sos_peak(&st->depth_c, 92.0f, 0.85f, (depth * 0.01f - 0.5f) * 12.0f, st->sr);
    }

    for (int i = 0; i < n; i++)
        x[i] = p[2 * i];

    if (chan == 2) {
        /* Overdrive / Lead (Sol 100 LD) */
        sos_block(&LD_PF[0], &s->pf[0], x, n);
        sos_block(&LD_PF[1], &s->pf[1], x, n);
        for (int i = 0; i < n; i++) {
            s->gain = st_glide(s->gain, gain);
            if (s->gain != gain)
                ld_gain_set(&s->gain3, s->gain);
            x[i] = tone3_run_std(&s->gain3, x[i]);
        }
        sos_block_div(&LD_LOWPASS, &s->lowpass, x, n);
        stage_pow_block(&s->stage, x, n, 1.5f, 0.0024414062f);
    } else if (chan == 1) {
        /* Crunch (Sol 100 OD) */
        sos_block(&SOL_PF[0], &s->pf[0], x, n);
        sos_block(&SOL_PF[1], &s->pf[1], x, n);
        for (int i = 0; i < n; i++) {
            s->gain = st_glide(s->gain, gain);
            x[i] = sos_run_div(&OD_PF3, &s->pf3, x[i] * s->gain);
        }
        sos_block_div(&OD_LOWPASS, &s->lowpass, x, n);
        stage_pow_block(&s->stage, x, n, 10.0f, 0.0029296875f);
    } else {
        /* Clean (Sol 100 CL) */
        sos_block(&SOL_PF[0], &s->pf[0], x, n);
        sos_block(&SOL_PF[1], &s->pf[1], x, n);
        for (int i = 0; i < n; i++) {
            s->gain = st_glide(s->gain, gain);
            x[i] = sos_run_div(&CL_PF3, &s->pf3, x[i] * s->gain);
        }
        stage_pow_block(&s->stage, x, n, 50.0f, 0.0001953125f);
    }

    float vol_scale = (chan == 2) ? 1.0f : (chan == 1 ? 0.1f : 0.2f);
    for (int i = 0; i < n; i++) {
        s->volume = st_glide(s->volume, vol_t);
        s->middle = st_glide(s->middle, mid_t);
        s->treble = st_glide(s->treble, treb_t);
        if (s->bass != bass || s->middle != mid_t || s->treble != treb_t) {
            s->bass = bass;
            slo_tone_update(s, chan);
        }
        x[i] = tone3_run_b1b0(&s->tone, x[i]) * (s->volume * vol_scale);
    }

    sos_block(&s->pres_c, &s->pres, x, n);
    sos_block(&st->depth_c, &st->depth_s, x, n);

    if (chan == 2) {
        for (int j = 0; j < 5; j++)
            sos_block(&LD_POWER[j], &s->power[j], x, n);
    } else if (chan == 0) {
        sos_block_div(&CL_POWER, &s->power[0], x, n);
    }

    float out_k = (chan == 2) ? 1.0124f : (chan == 1 ? 1.10884416f : 0.66f);
    for (int i = 0; i < n; i++)
        p[2 * i] = p[2 * i + 1] = x[i] * out_k;
}

const struct wvfx_desc f_tonestack_soldano_block = {
    .magic       = WVFX_MAGIC,
    .abi         = WVFX_ABI,
    .id          = 0x5704c4bau,
    .menu        = WVFX_AMP,
    .nparams     = sizeof(soldano_params) / sizeof(soldano_params[0]),
    .flags       = 0,
    .name        = "Soldano SLO-100",
    .category    = "Amp Pro",
    .params      = soldano_params,
    .state_size  = sizeof(struct slo_state),
    .buffer_size = 0,
    .init        = soldano_init,
    .process     = soldano_process,
    .poll        = 0,
};
