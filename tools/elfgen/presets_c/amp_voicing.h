/*
 * amp_voicing.h — Exact passive RC tone stack (Yeh/Smith float64) & NFB resonance/depth biquad helpers
 * designed to work directly alongside WaveOD's native blocks/amps/{amp,brit,calif,sol,bman}.h
 */
#pragma once

#include "blocks/amps/amp.h"
#include "sdk/wvfx_math.h"

struct rc_ts_spec {
    double r1; /* Treble pot */
    double r2; /* Bass pot   */
    double r3; /* Mid pot    */
    double r4; /* Slope res  */
    double c1; /* Treble cap */
    double c2; /* Bass cap   */
    double c3; /* Mid cap    */
};

/*
 * Computes exact 3rd-order passive FMV tone stack coefficients into WaveOD's `struct tone3`
 * (where y = (b0 x + b1 x1 + b2 x2 + b3 x3 - a1 y1 - a2 y2 - a3 y3) / a0, matching tone3_run_std / tone3_run).
 */
static inline void rc_tonestack_set(struct tone3 *o, const struct rc_ts_spec *sp,
                                    float bass, float mid, float treble, float fs)
{
    double l = (double)wvfx_clamp(bass, 0.002f, 0.999f);
    double m = (double)wvfx_clamp(mid, 0.002f, 0.999f);
    double t = (double)wvfx_clamp(treble, 0.002f, 0.999f);

    double R1 = sp->r1, R2 = sp->r2, R3 = sp->r3, R4 = sp->r4;
    double C1 = sp->c1, C2 = sp->c2, C3 = sp->c3;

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

    double inv = 1.0 / A0;
    o->b[0] = (float)(B0 * inv);
    o->b[1] = (float)(B1 * inv);
    o->b[2] = (float)(B2 * inv);
    o->b[3] = (float)(B3 * inv);
    o->a[0] = 1.0f;
    o->a[1] = (float)(A1 * inv);
    o->a[2] = (float)(A2 * inv);
    o->a[3] = (float)(A3 * inv);
}

/* Peaking EQ into WaveOD `struct sos` (with a0 = 1.0f, ready for sos_block / sos_run) */
static inline void av_sos_peak(struct sos *c, float fc, float Q, float gain_db, float fs)
{
    if (gain_db > -0.02f && gain_db < 0.02f) {
        *c = (struct sos){ 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f };
        return;
    }
    float A = wvm_powf(10.0f, gain_db * 0.025f);
    float w = 2.0f * (float)M_PI * fc / fs;
    float cs = wvm_cosf(w), sn = wvm_sinf(w);
    float alpha = sn / (2.0f * Q);
    float inv = 1.0f / (1.0f + alpha / A);
    *c = (struct sos){
        (1.0f + alpha * A) * inv,
        (-2.0f * cs) * inv,
        (1.0f - alpha * A) * inv,
        1.0f,
        (-2.0f * cs) * inv,
        (1.0f - alpha / A) * inv,
    };
}

static inline void av_sos_highpass(struct sos *c, float fc, float Q, float fs)
{
    float w = 2.0f * (float)M_PI * fc / fs;
    float cs = wvm_cosf(w), sn = wvm_sinf(w);
    float alpha = sn / (2.0f * Q);
    float inv = 1.0f / (1.0f + alpha);
    float b0 = ((1.0f + cs) * 0.5f) * inv;
    *c = (struct sos){ b0, -(1.0f + cs) * inv, b0, 1.0f, (-2.0f * cs) * inv, (1.0f - alpha) * inv };
}

static inline void av_sos_lowpass(struct sos *c, float fc, float Q, float fs)
{
    float w = 2.0f * (float)M_PI * fc / fs;
    float cs = wvm_cosf(w), sn = wvm_sinf(w);
    float alpha = sn / (2.0f * Q);
    float inv = 1.0f / (1.0f + alpha);
    float b0 = ((1.0f - cs) * 0.5f) * inv;
    *c = (struct sos){ b0, (1.0f - cs) * inv, b0, 1.0f, (-2.0f * cs) * inv, (1.0f - alpha) * inv };
}
