declare name "Vintage RAT";
declare author "WaveOD Clean-Room Analog Model";
import("stdfaust.lib");

// Classic ProCo RAT LM308 Distortion with 3 clipping modes (Silicon, Turbo LED, Dirty Boost):
// Authentic LM308 slew-warmed midrange growl + classic musical Filter sweep.

dist   = hslider("[0]Dist[unit:%]",   55, 0, 100, 1) * 0.01 : si.smoo;
filter = hslider("[1]Filter[unit:%]", 55, 0, 100, 1) * 0.01;
vol    = hslider("[2]Volume[unit:%]", 60, 0, 100, 1) * 0.01 : si.smoo;
clipM  = hslider("[3]Clip[style:menu{'Silicon':0;'Turbo LED':1;'Dirty':2}]", 0, 0, 2, 1);

// Classic RAT pre-clipping mid-focused bass cut (60 Hz + 1.5 kHz grit)
pre = fi.dcblocker : fi.highpass(1, 110.0) : fi.peak_eq_cq(4.0, 1450.0, 0.80) : fi.lowpass(1, 6500.0);

cm = int(clipM + 0.5);
g = 4.0 + (dist * dist) * 75.0;
// 0: Classic tight Silicon hard-knee, 1: Louder open Turbo LED, 2: Raw op-amp Dirty Boost
cSil(x) = ma.tanh((x * g) * 1.15) * 0.58;
cLed(x) = ma.tanh((x * g * 0.65) + 0.05) * 0.76 - 0.035;
cDty(x) = ma.tanh((x * g * 0.45)) * 0.82 + x * 0.12;

core(x) = ba.selectn(3, cm, cSil(x), cLed(x), cDty(x)) : fi.dcblocker;

// Musical Filter knob (0% = dark woolly doom fuzz 900 Hz -> 100% = biting punk/rock 7.5 kHz)
lpHz = 900.0 + (filter * filter) * 6600.0;
post = fi.lowpass(1, lpHz) : fi.lowpass(1, 7200.0);

outGain = vol * vol * 2.6 + vol * 0.32;
process = _ : pre : core : post : *(outGain);
