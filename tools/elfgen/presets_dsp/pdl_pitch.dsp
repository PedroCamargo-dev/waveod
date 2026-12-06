declare name "Whammy Pitch";
declare author "WaveOD Clean-Room DSP";
import("stdfaust.lib");

// Expression Pedal Pitch Bender (Whammy / PDL Pitch style):
// Assign "Pedal" (0..100%) to EXP1 to smoothly bend pitch from 0 up/down to "Target" semitones!
// Examples: Target = +12 (+1 Oct), +24 (+2 Oct), -12 (-1 Oct), -24 (Dive Bomb), +7 (5th).

pedal  = hslider("[0]Pedal[unit:%]",     100, 0, 100, 1) * 0.01 : si.smoo;
target = hslider("[1]Target[unit:st]",    12, -24, 24, 1);
mix    = hslider("[2]Mix[unit:%]",       100, 0, 100, 1) * 0.01 : si.smoo;
tone   = hslider("[3]Tone[unit:Hz]",    8500, 1500, 14000, 100);
level  = hslider("[4]Level[unit:%]",     100, 0, 150, 1) * 0.01 : si.smoo;

shiftSt = target * pedal;

// Smooth dual-window granular pitch shifter (1024-sample window, 512-sample crossfade)
wet(x) = x : ef.transpose(1024, 512, shiftSt) : fi.lowpass(1, tone);

process = _ <: *(1.0 - mix), (wet * mix) :> *(level);
