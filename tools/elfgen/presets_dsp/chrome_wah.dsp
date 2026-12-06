declare name "Chrome Wah";
declare author "WaveOD Clean-Room Analog Model";
import("stdfaust.lib");

// Classic Chrome-Top Vox V847-style Inductor Wah:
// Vocal, throaty upper-mid sweep (380 Hz - 2.35 kHz) with subtle inductor saturation.
// Assign "Pedal" (0..100%) to EXP1 in WaveOD's Controls tab for real-time expression wah!

pedal = hslider("[0]Pedal[unit:%]",  50, 0, 100, 1) * 0.01 : si.smoo;
peak  = hslider("[1]Peak",           5.2, 2.0, 11.0, 0.2);
shift = hslider("[2]Range[unit:%]",  50, 0, 100, 1) * 0.01;
mix   = hslider("[3]Mix[unit:%]",   100, 0, 100, 1) * 0.01 : si.smoo;
level = hslider("[4]Level[unit:%]",  70, 0, 100, 1) * 0.01 : si.smoo;

// Classic exponential taper sweep (Range shifts center down for bass/heavy or up for bright vintage)
baseHz = 280.0 + shift * 180.0;
fc     = baseHz * pow(6.0, pedal);

// Subtle Fasel-style inductor warmth before resonant vocal bandpass + slight dry body
wahCore(x) = ma.tanh(x * 1.45) * 0.72
           <: (fi.resonbp(fc, peak, 1.0) * 1.35), (fi.lowpass(1, 550.0) * 0.14)
           :> fi.lowpass(1, 6800.0);

outGain = 0.4 + level * 1.1;
process = _ <: *(1.0 - mix), (wahCore * mix) :> *(outGain);
