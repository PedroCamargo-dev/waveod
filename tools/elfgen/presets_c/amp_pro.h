/*
 * amp_pro.h — High-Fidelity Circuit-Modeled Tube Amplifier Engine for WaveOD (ARM Cortex-M7)
 *
 * Features:
 *  - 4x oversampling (two-stage 2x polyphase IIR halfband allpass, >80 dB alias rejection)
 *  - Cascaded 12AX7 triode gain stages with dynamic grid-conduction bias shift (blocking sag),
 *    asymmetric soft-clipping, cold-clipper (39k cathode) modeling, interstage coupling HPF & Miller LPF
 *  - Cathode follower stage driving an exact 3rd-order passive FMV tone stack (Yeh/Smith bilinear
 *    transform from real R1..R4, C1..C3 component values, computed in hardware float64)
 *  - Push-pull power amp stage (KT66 / EL34 / 6L6 / 5881) with B+ supply sag, Presence & Depth/Resonance
 *  - Clickless parameter smoothing & bypass crossfade, zero libm calls, tiny OCRAM state
 */
#pragma once

#include <stddef.h>
#include <stdint.h>
#include "sdk/wvfx.h"
#include "sdk/wvfx_math.h"

#ifndef memset
void *memset(void *d, int c, size_t n);
#endif

/* ------------------------------------------------------------------ 1st/2nd-order filters */

struct ap_biquad {
    float b0, b1, b2, a1, a2;
    float z1, z2;
};

static inline void ap_bq_reset(struct ap_biquad *q)
{
    q->z1 = 0.0f;
    q->z2 = 0.0f;
}

static inline float ap_bq_run(struct ap_biquad *q, float x)
{
    float y = q->b0 * x + q->z1;
    q->z1 = q->b1 * x - q->a1 * y + q->z2;
    q->z2 = q->b2 * x - q->a2 * y;
    return y;
}

static inline void ap_bq_lowpass(struct ap_biquad *q, float fc, float Q, float fs)
{
    if (fc > fs * 0.45f) fc = fs * 0.45f;
    if (fc < 10.0f) fc = 10.0f;
    float w = 2.0f * M_PI * fc / fs;
    float c = wvm_cosf(w), s = wvm_sinf(w);
    float alpha = s / (2.0f * Q);
    float a0 = 1.0f + alpha;
    float inv = 1.0f / a0;
    q->b0 = ((1.0f - c) * 0.5f) * inv;
    q->b1 = (1.0f - c) * inv;
    q->b2 = q->b0;
    q->a1 = (-2.0f * c) * inv;
    q->a2 = (1.0f - alpha) * inv;
}

static inline void ap_bq_highpass(struct ap_biquad *q, float fc, float Q, float fs)
{
    if (fc > fs * 0.45f) fc = fs * 0.45f;
    if (fc < 5.0f) fc = 5.0f;
    float w = 2.0f * M_PI * fc / fs;
    float c = wvm_cosf(w), s = wvm_sinf(w);
    float alpha = s / (2.0f * Q);
    float a0 = 1.0f + alpha;
    float inv = 1.0f / a0;
    q->b0 = ((1.0f + c) * 0.5f) * inv;
    q->b1 = -(1.0f + c) * inv;
    q->b2 = q->b0;
    q->a1 = (-2.0f * c) * inv;
    q->a2 = (1.0f - alpha) * inv;
}

static inline void ap_bq_peak(struct ap_biquad *q, float fc, float Q, float gain_db, float fs)
{
    if (fc > fs * 0.45f) fc = fs * 0.45f;
    float A = wvm_powf(10.0f, gain_db * 0.025f);
    float w = 2.0f * M_PI * fc / fs;
    float c = wvm_cosf(w), s = wvm_sinf(w);
    float alpha = s / (2.0f * Q);
    float a0 = 1.0f + alpha / A;
    float inv = 1.0f / a0;
    q->b0 = (1.0f + alpha * A) * inv;
    q->b1 = (-2.0f * c) * inv;
    q->b2 = (1.0f - alpha * A) * inv;
    q->a1 = (-2.0f * c) * inv;
    q->a2 = (1.0f - alpha / A) * inv;
}

static inline void ap_bq_highshelf(struct ap_biquad *q, float fc, float S, float gain_db, float fs)
{
    if (fc > fs * 0.45f) fc = fs * 0.45f;
    float A = wvm_powf(10.0f, gain_db * 0.025f);
    float w = 2.0f * M_PI * fc / fs;
    float c = wvm_cosf(w), s = wvm_sinf(w);
    float beta = wvm_sqrtf((A * A + 1.0f) / S - (A - 1.0f) * (A - 1.0f));
    float sb = s * beta;
    float a0 = (A + 1.0f) - (A - 1.0f) * c + sb;
    float inv = 1.0f / a0;
    q->b0 = A * ((A + 1.0f) + (A - 1.0f) * c + sb) * inv;
    q->b1 = -2.0f * A * ((A - 1.0f) + (A + 1.0f) * c) * inv;
    q->b2 = A * ((A + 1.0f) + (A - 1.0f) * c - sb) * inv;
    q->a1 = 2.0f * ((A - 1.0f) - (A + 1.0f) * c) * inv;
    q->a2 = ((A + 1.0f) - (A - 1.0f) * c - sb) * inv;
}

static inline void ap_bq_lowshelf(struct ap_biquad *q, float fc, float S, float gain_db, float fs)
{
    if (fc > fs * 0.45f) fc = fs * 0.45f;
    float A = wvm_powf(10.0f, gain_db * 0.025f);
    float w = 2.0f * M_PI * fc / fs;
    float c = wvm_cosf(w), s = wvm_sinf(w);
    float beta = wvm_sqrtf((A * A + 1.0f) / S - (A - 1.0f) * (A - 1.0f));
    float sb = s * beta;
    float a0 = (A + 1.0f) + (A - 1.0f) * c + sb;
    float inv = 1.0f / a0;
    q->b0 = A * ((A + 1.0f) - (A - 1.0f) * c + sb) * inv;
    q->b1 = 2.0f * A * ((A - 1.0f) - (A + 1.0f) * c) * inv;
    q->b2 = A * ((A + 1.0f) - (A - 1.0f) * c - sb) * inv;
    q->a1 = -2.0f * ((A - 1.0f) + (A + 1.0f) * c) * inv;
    q->a2 = ((A + 1.0f) + (A - 1.0f) * c - sb) * inv;
}

/* 1-pole filters (fast at 4x oversampled rate) */
struct ap_onepole {
    float a;
    float z;
};

static inline void ap_op_set_lp(struct ap_onepole *f, float fc, float fs)
{
    float x = -2.0f * M_PI * fc / fs;
    f->a = 1.0f - wvm_expf(x);
}

static inline float ap_op_lp(struct ap_onepole *f, float x)
{
    f->z += f->a * (x - f->z);
    return f->z;
}

static inline float ap_op_hp(struct ap_onepole *f, float x)
{
    f->z += f->a * (x - f->z);
    return x - f->z;
}

/* ------------------------------------------------------------------ 4x Polyphase Halfband Oversampler */
/*
 * 2-branch allpass halfband (order 4+4 per 2x step).
 * Steep transition band, >80 dB stopband attenuation, minimal CPU on Cortex-M7.
 */
struct ap_hb2 {
    float a0, a1, a2, a3; /* branch A (4 first-order allpass) */
    float b0, b1, b2, b3; /* branch B (4 first-order allpass) */
    float d;              /* 1-sample delay on branch B */
};

static inline float ap_allpass1(float x, float c, float *s)
{
    float y = c * (x - *s) + *s;
    /* Wait: standard 1st-order allpass y[n] = c*x[n] + x[n-1] - c*y[n-1] in DF2T:
       t = x - c*s; y = c*t + s; s = t;  (uses z^-1 with 1 state variable!) */
    (void)y;
    float t = x - c * (*s);
    float out = c * t + (*s);
    *s = t;
    return out;
}

/* Coefficients for 8th-order elliptic halfband (hiir 4+4, ~85 dB stopband) */
#define HB_A0 0.036681502163648017f
#define HB_A1 0.13654762463195794f
#define HB_A2 0.27463175937945444f
#define HB_A3 0.42313861743656711f
#define HB_B0 0.56109869787919531f
#define HB_B1 0.67754004997416184f
#define HB_B2 0.76974183386322703f
#define HB_B3 0.85792074060900491f

/* Actually pair interleaved coefficients: branch A gets A0,A2,B0,B2; branch B gets A1,A3,B1,B3 */
static inline void ap_hb2_up(struct ap_hb2 *h, float in, float *out0, float *out1)
{
    float ya = in;
    ya = ap_allpass1(ya, HB_A0, &h->a0);
    ya = ap_allpass1(ya, HB_A2, &h->a1);
    ya = ap_allpass1(ya, HB_B0, &h->a2);
    ya = ap_allpass1(ya, HB_B2, &h->a3);

    float yb = in;
    yb = ap_allpass1(yb, HB_A1, &h->b0);
    yb = ap_allpass1(yb, HB_A3, &h->b1);
    yb = ap_allpass1(yb, HB_B1, &h->b2);
    yb = ap_allpass1(yb, HB_B3, &h->b3);

    *out0 = ya;
    *out1 = yb;
}

static inline float ap_hb2_down(struct ap_hb2 *h, float in0, float in1)
{
    float ya = in0;
    ya = ap_allpass1(ya, HB_A0, &h->a0);
    ya = ap_allpass1(ya, HB_A2, &h->a1);
    ya = ap_allpass1(ya, HB_B0, &h->a2);
    ya = ap_allpass1(ya, HB_B2, &h->a3);

    float yb = in1;
    yb = ap_allpass1(yb, HB_A1, &h->b0);
    yb = ap_allpass1(yb, HB_A3, &h->b1);
    yb = ap_allpass1(yb, HB_B1, &h->b2);
    yb = ap_allpass1(yb, HB_B3, &h->b3);

    float out = 0.5f * (ya + h->d);
    h->d = yb;
    return out;
}

struct ap_os4 {
    struct ap_hb2 up1, up2;
    struct ap_hb2 dn1, dn2;
};

static inline void ap_os4_up(struct ap_os4 *o, float in, float out[4])
{
    float m0, m1;
    ap_hb2_up(&o->up1, in, &m0, &m1);
    ap_hb2_up(&o->up2, m0, &out[0], &out[1]);
    ap_hb2_up(&o->up2, m1, &out[2], &out[3]);
}

static inline float ap_os4_down(struct ap_os4 *o, const float in[4])
{
    float m0 = ap_hb2_down(&o->dn1, in[0], in[1]);
    float m1 = ap_hb2_down(&o->dn1, in[2], in[3]);
    return ap_hb2_down(&o->dn2, m0, m1);
}

/* ------------------------------------------------------------------ 12AX7 Triode Stage */

struct ap_triode {
    struct ap_onepole hp;   /* interstage coupling capacitor (DC + tight low end) */
    struct ap_onepole lp;   /* Miller capacitance + plate rolloff */
    float env;              /* dynamic grid-current bias shift (blocking sag) */
    float att, rel;
};

static inline void ap_triode_init(struct ap_triode *t, float hp_hz, float lp_hz, float fs_os)
{
    ap_op_set_lp(&t->hp, hp_hz, fs_os);
    ap_op_set_lp(&t->lp, lp_hz, fs_os);
    t->hp.z = 0.0f;
    t->lp.z = 0.0f;
    t->env = 0.0f;
    t->att = 1.0f - wvm_expf(-1.0f / (0.002f * fs_os));
    t->rel = 1.0f - wvm_expf(-1.0f / (0.075f * fs_os));
}

static inline float ap_triode_shape(float u, float pos_lim, float neg_lim)
{
    if (u >= 0.0f) {
        return pos_lim * wvm_tanhf(u / pos_lim);
    } else {
        float a = -u / neg_lim;
        return -neg_lim * (a / wvm_sqrtf(1.0f + a * a * (1.0f + 0.18f * a)));
    }
}

/*
 * Realistic asymmetric 12AX7 triode waveshaper:
 *  - drive: stage gain
 *  - bias: quiescent asymmetry (>0 shifts toward positive grid clipping, <0 toward cold-clipper cutoff)
 *  - pos_lim / neg_lim: positive (grid conduction) and negative (plate cutoff) ceilings
 *  - sag_amt: dynamic bias shift when driven hard
 * Subtracts quiescent operating point f(bias) so silence = exact 0.0 with zero startup pop.
 */
static inline float ap_triode_run(struct ap_triode *t, float x, float drive,
                                  float bias, float pos_lim, float neg_lim, float sag_amt)
{
    float v = x * drive;
    /* Grid conduction envelope (tracks positive excursions into grid current) */
    float rect = v > 0.25f ? (v - 0.25f) : 0.0f;
    float c = rect > t->env ? t->att : t->rel;
    t->env += c * (rect - t->env);
    float dyn_bias = bias - sag_amt * (t->env / (1.0f + t->env));

    float y = ap_triode_shape(v + dyn_bias, pos_lim, neg_lim)
            - ap_triode_shape(bias, pos_lim, neg_lim);
    /* Remove dynamic DC shift introduced by asymmetry, then apply Miller LPF */
    y = ap_op_hp(&t->hp, y);
    y = ap_op_lp(&t->lp, y);
    return y;
}

/* Cathode follower: warm even-order compression before passive tone stack */
static inline float ap_cathode_follower(struct ap_triode *t, float x, float drive)
{
    float v = x * drive;
    float y = (v >= 0.0f) ? (1.35f * wvm_tanhf(v / 1.35f))
                          : (1.05f * wvm_tanhf(v / 1.05f));
    y = ap_op_hp(&t->hp, y);
    y = ap_op_lp(&t->lp, y);
    return y;
}

/* ------------------------------------------------------------------ Exact 3rd-Order FMV Tone Stack (Yeh/Smith) */
/*
 * Exact bilinear transform of the classic Fender/Marshall/Vox/Soldano/Mesa/Peavey/Sovtek
 * passive 3-knob tone stack from physical component values (R1..R4 in Ohms, C1..C3 in Farads).
 * Computed in hardware float64 (Cortex-M7 fpv5-d16) for zero low-frequency quantization error.
 */
struct ap_tonestack_spec {
    double r1; /* Treble pot (e.g. 250e3) */
    double r2; /* Bass pot   (e.g. 1e6)   */
    double r3; /* Mid pot    (e.g. 25e3)  */
    double r4; /* Slope res  (e.g. 33e3..56e3) */
    double c1; /* Treble cap (e.g. 470e-12) */
    double c2; /* Bass cap   (e.g. 22e-9) */
    double c3; /* Mid cap    (e.g. 22e-9) */
    float  makeup_db; /* Passive insertion loss compensation (typically +10..+14 dB) */
};

struct ap_tonestack {
    double b0, b1, b2, b3;
    double a1, a2, a3;
    double z1, z2, z3;
    float  makeup;
    float  last_b, last_m, last_t;
};

static inline void ap_ts_reset(struct ap_tonestack *ts)
{
    ts->z1 = ts->z2 = ts->z3 = 0.0;
    ts->last_b = ts->last_m = ts->last_t = -1.0f;
}

static inline void ap_ts_update(struct ap_tonestack *ts, const struct ap_tonestack_spec *sp,
                                float bass, float mid, float treble, float fs)
{
    /* Audio taper on Bass (like real log pot), smooth linear/semi-log on Mid & Treble */
    double l = (double)(0.01f + 0.99f * (bass * bass * 0.72f + bass * 0.28f));
    double m = (double)(0.01f + 0.99f * mid);
    double t = (double)(0.01f + 0.99f * treble);

    double R1 = sp->r1, R2 = sp->r2, R3 = sp->r3, R4 = sp->r4;
    double C1 = sp->c1, C2 = sp->c2, C3 = sp->c3;

    /* Analog s-domain transfer function H(s) = (b1*s + b2*s^2 + b3*s^3) / (1 + a1*s + a2*s^2 + a3*s^3) */
    double b1 = t * C1 * R1 + m * C3 * R3 + l * (C1 * R2 + C2 * R2) + (C1 * R3 + C2 * R3);
    double b2 = t * (C1 * C2 * R1 * R4 + C1 * C3 * R1 * R4)
              - m * m * (C1 * C3 * R3 * R3 + C2 * C3 * R3 * R3)
              + m * (C1 * C3 * R1 * R3 + C1 * C3 * R3 * R3 + C2 * C3 * R3 * R3)
              + l * (C1 * C2 * R1 * R2 + C1 * C2 * R2 * R4 + C1 * C3 * R2 * R4)
              + l * m * (C1 * C3 * R2 * R3 + C2 * C3 * R2 * R3)
              + (C1 * C2 * R1 * R3 + C1 * C2 * R3 * R4 + C1 * C3 * R3 * R4);
    double b3 = l * m * (C1 * C2 * C3 * R1 * R2 * R3 + C1 * C2 * C3 * R2 * R3 * R4)
              - m * m * (C1 * C2 * C3 * R1 * R3 * R3 + C1 * C2 * C3 * R3 * R3 * R4)
              + m * (C1 * C2 * C3 * R1 * R3 * R3 + C1 * C2 * C3 * R3 * R3 * R4)
              + t * C1 * C2 * C3 * R1 * R3 * R4
              - t * m * C1 * C2 * C3 * R1 * R3 * R4
              + t * l * C1 * C2 * C3 * R1 * R2 * R4;

    double a0 = 1.0;
    double a1 = (C1 * R1 + C1 * R3 + C2 * R3 + C2 * R4 + C3 * R4)
              + m * C3 * R3 + l * (C1 * R2 + C2 * R2);
    double a2 = m * (C1 * C3 * R1 * R3 - C2 * C3 * R3 * R4 + C1 * C3 * R3 * R3 + C2 * C3 * R3 * R3)
              + l * m * (C1 * C3 * R2 * R3 + C2 * C3 * R2 * R3)
              - m * m * (C1 * C3 * R3 * R3 + C2 * C3 * R3 * R3)
              + l * (C1 * C2 * R2 * R4 + C1 * C2 * R1 * R2 + C1 * C3 * R2 * R4 + C2 * C3 * R2 * R4)
              + (C1 * C2 * R1 * R4 + C1 * C3 * R1 * R4 + C1 * C2 * R3 * R4
                 + C1 * C2 * R1 * R3 + C1 * C3 * R3 * R4 + C2 * C3 * R3 * R4);
    double a3 = l * m * (C1 * C2 * C3 * R1 * R2 * R3 + C1 * C2 * C3 * R2 * R3 * R4)
              - m * m * (C1 * C2 * C3 * R1 * R3 * R3 + C1 * C2 * C3 * R3 * R3 * R4)
              + m * (C1 * C2 * C3 * R3 * R3 * R4 + C1 * C2 * C3 * R1 * R3 * R3
                     - C1 * C2 * C3 * R1 * R3 * R4)
              + l * C1 * C2 * C3 * R1 * R2 * R4
              + C1 * C2 * C3 * R1 * R3 * R4;

    /* Bilinear transform s = c * (1 - z^-1)/(1 + z^-1), c = 2 * fs */
    double c = 2.0 * (double)fs;
    double c2 = c * c;
    double c3 = c2 * c;

    double B0 =  b1 * c + b2 * c2 + b3 * c3;
    double B1 =  b1 * c - b2 * c2 - 3.0 * b3 * c3;
    double B2 = -b1 * c - b2 * c2 + 3.0 * b3 * c3;
    double B3 = -b1 * c + b2 * c2 - b3 * c3;

    double A0 = a0 + a1 * c + a2 * c2 + a3 * c3;
    double A1 = 3.0 * a0 + a1 * c - a2 * c2 - 3.0 * a3 * c3;
    double A2 = 3.0 * a0 - a1 * c - a2 * c2 + 3.0 * a3 * c3;
    double A3 = a0 - a1 * c + a2 * c2 - a3 * c3;

    double invA0 = 1.0 / A0;
    ts->b0 = B0 * invA0;
    ts->b1 = B1 * invA0;
    ts->b2 = B2 * invA0;
    ts->b3 = B3 * invA0;
    ts->a1 = A1 * invA0;
    ts->a2 = A2 * invA0;
    ts->a3 = A3 * invA0;
    ts->makeup = wvfx_db(sp->makeup_db);
    ts->last_b = bass;
    ts->last_m = mid;
    ts->last_t = treble;
}

static inline float ap_ts_run(struct ap_tonestack *ts, float x)
{
    double xd = (double)x;
    double y = ts->b0 * xd + ts->z1;
    ts->z1 = ts->b1 * xd - ts->a1 * y + ts->z2;
    ts->z2 = ts->b2 * xd - ts->a2 * y + ts->z3;
    ts->z3 = ts->b3 * xd - ts->a3 * y;
    return (float)y * ts->makeup;
}

/* ------------------------------------------------------------------ Push-Pull Power Amp Stage */

struct ap_poweramp {
    float sag_env;
    float sag_att, sag_rel;
    struct ap_onepole dc;
    struct ap_onepole xfmr_lp; /* output transformer bandwidth (~7.5–9.5 kHz) */
    struct ap_biquad presence;
    struct ap_biquad depth;
};

static inline void ap_pwr_init(struct ap_poweramp *p, float xfmr_lp_hz, float fs)
{
    p->sag_env = 0.0f;
    p->sag_att = 1.0f - wvm_expf(-1.0f / (0.008f * fs));
    p->sag_rel = 1.0f - wvm_expf(-1.0f / (0.140f * fs));
    ap_op_set_lp(&p->dc, 25.0f, fs);
    ap_op_set_lp(&p->xfmr_lp, xfmr_lp_hz, fs);
    p->dc.z = 0.0f;
    p->xfmr_lp.z = 0.0f;
    ap_bq_reset(&p->presence);
    ap_bq_reset(&p->depth);
}

/*
 * Push-pull power tubes (EL34 / 6L6 / KT66 / 5881):
 *  - Symmetric saturation with B+ supply sag compression
 *  - Subtle transformer low-pass & DC removal
 */
static inline float ap_pwr_run(struct ap_poweramp *p, float x, float drive,
                               float ceiling, float sag_amt)
{
    float v = x * drive;
    float av = wvm_fabsf(v);
    float c = av > p->sag_env ? p->sag_att : p->sag_rel;
    p->sag_env += c * (av - p->sag_env);

    /* Power supply sag compresses headroom slightly under heavy playing */
    float droop = 1.0f / (1.0f + sag_amt * p->sag_env);
    float eff_ceil = ceiling * (0.65f + 0.35f * droop);

    float y = eff_ceil * wvm_tanhf((v * droop) / eff_ceil);
    y = ap_op_hp(&p->dc, y);
    y = ap_op_lp(&p->xfmr_lp, y);
    return y;
}

/* Smooth knob glide helper */
static inline float ap_smooth(float cur, float tgt, float coeff)
{
    return cur + coeff * (tgt - cur);
}
