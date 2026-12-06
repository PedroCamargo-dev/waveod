declare name "Slow Gear Swell";
declare author "WaveOD Clean-Room Analog Model";
import("stdfaust.lib");

// Classic Boss SG-1 Slow Gear Auto-Swell:
// Detects new note pick attacks and smoothly fades in volume like a violin / volume-pedal swell.

attack = hslider("[0]Attack[unit:ms]", 320, 25, 1600, 5);
sens   = hslider("[1]Sens[unit:%]",     62,  5,  100, 1) * 0.01;
curve  = hslider("[2]Curve[style:menu{'Smooth':0;'Violin':1}]", 1, 0, 1, 1);
mix    = hslider("[3]Mix[unit:%]",     100,  0,  100, 1) * 0.01 : si.smoo;
level  = hslider("[4]Level[unit:%]",   100,  0,  150, 1) * 0.01 : si.smoo;

// Fast & slow envelope followers for accurate guitar note-onset detection
fastEnv(x) = abs(x) : an.amp_follower_ud(0.002, 0.035);
slowEnv(x) = abs(x) : an.amp_follower_ud(0.045, 0.140);

// Threshold scales smoothly with Sens (higher Sens = triggers on softer picking)
thresh = 0.004 + (1.0 - sens) * (1.0 - sens) * 0.08;

// Gate open when note is present; resets instantly when a new transient spikes > 1.7x slowEnv
noteOn(x)   = fastEnv(x) > thresh;
retrig(x)   = (fastEnv(x) > slowEnv(x) * 1.75) & (fastEnv(x) > thresh * 1.3);
swellTarget(x) = select2(retrig(x), select2(noteOn(x), 0.0, 1.0), 0.0);

// Asymmetric envelope: rises at Attack time (ms), resets swiftly on new attack / silence
attSec = max(0.02, attack * 0.001);
relSec = 0.018;
rawSwell(x) = swellTarget(x) : an.amp_follower_ud(attSec, relSec);

// Smooth (linear-ish) vs Violin (exponential S-curve swell)
shapedSwell(x) = select2(int(curve + 0.5), rawSwell(x), rawSwell(x) * rawSwell(x));

wet(x) = x * shapedSwell(x);
process = _, _ <: (*(1.0 - mix), *(1.0 - mix)),
                  (((+ : *(0.5) : shapedSwell) <: _, _) , (_, _) : ro.interleave(2, 2) : *, * : *(mix), *(mix))
        :> *(level), *(level);
