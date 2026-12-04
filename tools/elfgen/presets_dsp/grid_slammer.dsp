declare name "Grid Slammer";
declare author "WaveOD Clean-Room Analog Model";
import("stdfaust.lib");

// Clean-room analog-inspired focused guitar overdrive:
// Tight pre-clipping low-cut + focused upper-mid hump + feedback-loop style
// asymmetric silicon soft clipping + smooth post-clip anti-fizz & musical tone tilt.

gain  = hslider("[0]Gain[unit:%]",  55, 0, 100, 1) * 0.01 : si.smoo;
tone  = hslider("[1]Tone[unit:%]",  55, 0, 100, 1) * 0.01;
level = hslider("[2]Level[unit:%]", 60, 0, 100, 1) * 0.01 : si.smoo;
tight = hslider("[3]Tight[unit:%]", 50, 0, 100, 1) * 0.01;

// Pre-clip tight bass filter (200 Hz full -> 420 Hz classic tight -> 720 Hz ultra-tight)
tightHz = 200.0 + tight * 520.0;

// Focused Mesa-style upper-mid push before clipping (articulate, never boxy/muddy)
preShape = fi.dcblocker
         : fi.highpass(1, tightHz)
         : fi.peak_eq_cq(4.5, 920.0, 0.95);

// Asymmetric diode soft-clipper with warm 2nd harmonic & singing sustain
// (gentle bias + soft tanh/algebraic blend, DC removed immediately after)
asymDiode(x) = (0.72 * ma.tanh(x + 0.14) + 0.28 * ((x + 0.14) / (1.0 + abs(x + 0.14)))) - 0.134;

// Feedback-loop overdrive stage:
// Wide musical gain (2.8x edge-of-breakup boost up to 65x saturated singing lead)
// plus subtle clean-attack blend for string articulation & chord clarity
driveAmt = 2.8 + (gain * gain) * 62.0;
clipStage(x) = (asymDiode(x * driveAmt) * 0.58 + x * 0.14)
             : fi.dcblocker
             : *(1.45) : ma.tanh : *(0.62);

// Post-clip anti-fizz & musical tone voicing (warm 1.4 kHz -> crisp 6.2 kHz + presence tilt)
toneHz   = 1400.0 + (tone * tone) * 4800.0;
presDb   = (tone - 0.45) * 4.5;
postShape = fi.lowpass(2, toneHz)
          : fi.highshelf(1, presDb, 2200.0)
          : fi.lowshelf(1, 2.2, 170.0)
          : fi.lowpass(1, 7200.0);

// Generous output level (60% ≈ unity-plus, 100% ≈ strong clean amp-pushing boost)
outGain = level * level * 2.8 + level * 0.35;

process = _ : preShape : clipStage : postShape : *(outGain);
