/*
 * A 2:1 decimating half-band low-pass: two paths of all-passes in z^2 (shifter/mrv_tab.h MV_HBC, tools/gen_mrv.py),
 * stopband -70 dB, the transition a tenth of the high rate. The polytune pyramid and the tuner's long
 * analysis (down to 25 Hz, model/tuner.c) use it.
 */
#pragma once

#define HALFBAND_STATE 8                    /* floats of state per filter */

static const float halfband_c[4] = { 0.0798664262f, 0.283829345f, 0.545323651f, 0.834411891f };

static inline float halfband_ap(float c, float x, float *st)
{
    const float y = c * (x - st[1]) + st[0];
    st[0] = x;
    st[1] = y;
    return y;
}

/* One output from two inputs: even is the older sample, odd the newer. */
static inline float halfband_pair(float *st, float even, float odd)
{
    float a = odd, b = even;
    a = halfband_ap(halfband_c[0], a, st);
    b = halfband_ap(halfband_c[1], b, st + 2);
    a = halfband_ap(halfband_c[2], a, st + 4);
    b = halfband_ap(halfband_c[3], b, st + 6);
    return 0.5f * (a + b);
}

/* 2n samples -> n */
static inline void halfband_down(float *st, const float *x, float *y, int n)
{
    for (int i = 0; i < n; i++)
        y[i] = halfband_pair(st, x[2 * i], x[2 * i + 1]);
}
