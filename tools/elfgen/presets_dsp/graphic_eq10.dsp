declare name "10-Band EQ";
declare author "WaveOD Clean-Room DSP";
import("stdfaust.lib");

// Classic MXR-style 10-Band Stereo Graphic EQ for Guitar & Bass
// Constant-Q musical bands in exact frequency order + master Level

b31  = hslider("[00]31 Hz[unit:dB]",  0.0, -12.0, 12.0, 0.5);
b62  = hslider("[01]62 Hz[unit:dB]",  0.0, -12.0, 12.0, 0.5);
b125 = hslider("[02]125 Hz[unit:dB]", 0.0, -12.0, 12.0, 0.5);
b250 = hslider("[03]250 Hz[unit:dB]", 0.0, -12.0, 12.0, 0.5);
b500 = hslider("[04]500 Hz[unit:dB]", 0.0, -12.0, 12.0, 0.5);
b1k  = hslider("[05]1 kHz[unit:dB]",  0.0, -12.0, 12.0, 0.5);
b2k  = hslider("[06]2 kHz[unit:dB]",  0.0, -12.0, 12.0, 0.5);
b4k  = hslider("[07]4 kHz[unit:dB]",  0.0, -12.0, 12.0, 0.5);
b8k  = hslider("[08]8 kHz[unit:dB]",  0.0, -12.0, 12.0, 0.5);
b16k = hslider("[09]16 kHz[unit:dB]", 0.0, -12.0, 12.0, 0.5);
lvl  = hslider("[10]Level[unit:dB]",  0.0, -12.0, 12.0, 0.5) : ba.db2linear : si.smoo;

eq1 = fi.lowshelf(1, b31, 38.0)
    : fi.peak_eq_cq(b62,  62.5,  1.41)
    : fi.peak_eq_cq(b125, 125.0, 1.41)
    : fi.peak_eq_cq(b250, 250.0, 1.41)
    : fi.peak_eq_cq(b500, 500.0, 1.41)
    : fi.peak_eq_cq(b1k,  1000.0, 1.41)
    : fi.peak_eq_cq(b2k,  2000.0, 1.41)
    : fi.peak_eq_cq(b4k,  4000.0, 1.41)
    : fi.peak_eq_cq(b8k,  8000.0, 1.41)
    : fi.highshelf(1, b16k, 12000.0)
    : *(lvl);

process = eq1, eq1;
