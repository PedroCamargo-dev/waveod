/*
 * OC-2 Sub-Octaver — Classic Analog Flip-Flop Sub-Octave Divider (Boss OC-2 inspired, ARM Cortex-M7)
 *
 * Clean-room DSP:
 * - Authentic analog 3-pole low-pass tracking filter isolates the fundamental cleanly
 * - Hysteresis Schmitt-trigger flip-flop dividers produce fat, warm -1 Oct (f/2) and -2 Oct (f/4)
 * - Shaped by the guitar's true pick envelope & warm analog filter (classic synth-bass / Royal Blood punch!)
 */
#include <stddef.h>
#include <stdint.h>
#include "sdk/wvfx.h"
#include "sdk/wvfx_math.h"

void *memset(void *d, int c, size_t n);

struct oc2_state {
    float trk_lp1, trk_lp2, trk_lp3;
    float env;
    int schmitt;
    int ff1;
    int ff2;
    float o1_lp1, o1_lp2;
    float o2_lp1, o2_lp2;
    float dc_x, dc_y;
    float bypass_mix;
    float sr;
};

static const struct wvfx_param oc2_params[] = {
    { "Direct",    0.0f,  100.0f,  1.0f,  85.0f, 0, 0, 0, 0, 0, "%.0f%%" },
    { "Oct -1",    0.0f,  100.0f,  1.0f,  75.0f, 1, 0, 0, 0, 0, "%.0f%%" },
    { "Oct -2",    0.0f,  100.0f,  1.0f,  35.0f, 2, 0, 0, 0, 0, "%.0f%%" },
    { "Tone",    180.0f, 1800.0f, 20.0f, 520.0f, 3, 0, 0, 0, 0, "%.0f Hz" },
    { "Sub Drive", 0.0f,  100.0f,  1.0f,  25.0f, 4, 0, 0, 0, 0, "%.0f%%" },
};

static int oc2_init(void *state, void *buffer, const struct wvfx_env *env, const float *knobs)
{
    (void)knobs; (void)buffer;
    struct oc2_state *st = (struct oc2_state *)state;
    if (!st) return WVFX_ERR_NO_MEMORY;
    memset(st, 0, sizeof(*st));
    st->sr = env->rate > 0.0f ? env->rate : 44100.0f;
    st->ff1 = 1;
    st->ff2 = 1;
    st->bypass_mix = 1.0f;
    return 0;
}

static void oc2_process(void *state, const struct wvfx_io *io)
{
    struct oc2_state *st = (struct oc2_state *)state;
    if (!st) return;
    int frames = io->frames;
    if (frames <= 0) return;
    if (frames > WVFX_MAX_FRAMES) frames = WVFX_MAX_FRAMES;

    float target_bp = io->enabled ? 1.0f : 0.0f;
    if (target_bp == 0.0f && st->bypass_mix == 0.0f) return;

    float direct  = wvfx_clamp(io->knobs[0], 0.0f, 100.0f) * 0.01f;
    float oct1    = wvfx_clamp(io->knobs[1], 0.0f, 100.0f) * 0.01f;
    float oct2    = wvfx_clamp(io->knobs[2], 0.0f, 100.0f) * 0.01f;
    float tone_hz = wvfx_clamp(io->knobs[3], 180.0f, 1800.0f);
    float drive   = wvfx_clamp(io->knobs[4], 0.0f, 100.0f) * 0.01f;

    /* 320 Hz tracking LP isolates guitar fundamental cleanly without overtone glitches */
    float trk_a = 1.0f - wvm_expf(-6.2831853f * 340.0f / st->sr);
    float o1_a  = 1.0f - wvm_expf(-6.2831853f * tone_hz / st->sr);
    float o2_a  = 1.0f - wvm_expf(-6.2831853f * (tone_hz * 0.65f) / st->sr);
    if (o1_a > 0.85f) o1_a = 0.85f;
    if (o2_a > 0.75f) o2_a = 0.75f;

    float *x = io->io;
    float bm = st->bypass_mix;
    float dbm = wvfx_ramp_step(bm, target_bp, frames);

    for (int f = 0; f < frames; f++) {
        bm += dbm;
        float dl = x[2 * f];
        float dr = x[2 * f + 1];
        float mono = 0.5f * (dl + dr);

        /* Fast guitar envelope follower (modulates sub-octave VCA smoothly like real OC-2!) */
        float a = wvm_fabsf(mono);
        float c_env = (a > st->env) ? 0.035f : 0.0012f;
        st->env += c_env * (a - st->env);

        /* 3-pole fundamental isolator */
        st->trk_lp1 += trk_a * (mono - st->trk_lp1);
        st->trk_lp2 += trk_a * (st->trk_lp1 - st->trk_lp2);
        st->trk_lp3 += trk_a * (st->trk_lp2 - st->trk_lp3);
        float fund = st->trk_lp3;

        /* Dynamic Schmitt trigger with noise-immune hysteresis */
        float hyst = 0.0012f + st->env * 0.08f;
        if (!st->schmitt && fund > hyst) {
            st->schmitt = 1;
            /* Rising edge toggles -1 Oct flip-flop */
            st->ff1 = -st->ff1;
            if (st->ff1 > 0) {
                /* Rising edge of -1 Oct toggles -2 Oct flip-flop */
                st->ff2 = -st->ff2;
            }
        } else if (st->schmitt && fund < -hyst) {
            st->schmitt = 0;
        }

        /* Analog OC-2 shaping: flip-flop sign * filtered envelope -> warm round synth-bass sub! */
        float raw1 = (float)st->ff1 * st->env * 1.65f;
        float raw2 = (float)st->ff2 * st->env * 1.75f;

        st->o1_lp1 += o1_a * (raw1 - st->o1_lp1);
        st->o1_lp2 += o1_a * (st->o1_lp1 - st->o1_lp2);
        st->o2_lp1 += o2_a * (raw2 - st->o2_lp1);
        st->o2_lp2 += o2_a * (st->o2_lp1 - st->o2_lp2);

        float sub = st->o1_lp2 * oct1 + st->o2_lp2 * oct2;
        if (drive > 0.01f) {
            sub = wvm_tanhf(sub * (1.0f + drive * 4.5f)) * (0.75f + 0.25f * drive);
        }

        /* DC block sub output */
        float dc_out = sub - st->dc_x + 0.996f * st->dc_y;
        st->dc_x = sub;
        st->dc_y = dc_out;

        float ol = dl * direct + dc_out;
        float or_ = dr * direct + dc_out;
        x[2 * f]     = dl * (1.0f - bm) + ol * bm;
        x[2 * f + 1] = dr * (1.0f - bm) + or_ * bm;
    }
    st->bypass_mix = target_bp;
}

const struct wvfx_desc bp2_oc2_octaver_block = {
    .magic = WVFX_MAGIC,
    .abi = WVFX_ABI,
    .id = WVFX_ID(WVFX_FX, 0x8B07),
    .menu = WVFX_FX,
    .nparams = (uint8_t)(sizeof(oc2_params) / sizeof(oc2_params[0])),
    .flags = 0,
    .pad = 0,
    .name = "OC-2 Sub-Octaver",
    .category = "Boutique II",
    .params = oc2_params,
    .state_size = (uint32_t)sizeof(struct oc2_state),
    .buffer_size = 0,
    .init = oc2_init,
    .process = oc2_process,
    .poll = 0,
};
