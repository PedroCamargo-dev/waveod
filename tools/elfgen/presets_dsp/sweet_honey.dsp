declare name "Sweet Honey OD";
declare author "WaveOD Clean-Room Analog Model";
import("stdfaust.lib");

// Touch-sensitive dynamic low-to-medium gain overdrive inspired by the classic Swedish honey OD:
// Focus knob sweeps pre-clipping bass/mid clarity and pick-attack dynamic sensitivity.

drive = hslider("[0]Drive[unit:%]",  48, 0, 100, 1) * 0.01 : si.smoo;
focus = hslider("[1]Focus[unit:%]",  55, 0, 100, 1) * 0.01;
vol   = hslider("[2]Volume[unit:%]", 60, 0, 100, 1) * 0.01 : si.smoo;

// Focus shifts pre-emphasis HPF (130 Hz warm/smooth -> 420 Hz crisp/spanky) + upper-mid sparkle
hpHz   = 130.0 + focus * 290.0;
sparkD = (focus - 0.35) * 6.0;
preEQ  = fi.dcblocker : fi.highpass(1, hpHz) : fi.highshelf(1, sparkD, 1600.0);

// Dynamic pick-response envelope boosts drive slightly on harder pick attacks
env(x) = abs(x) : an.amp_follower_ud(0.004, 0.09);
dynGain(x) = 1.8 + (drive * drive) * 26.0 + env(x) * (4.0 + focus * 14.0);

// Soft warm asymmetrical op-amp + diode clipping with preserved clean attack
softClip(u) = (0.78 * ma.tanh(u + 0.09) + 0.22 * (u / (1.0 + abs(u)))) - 0.088;
stage(x) = (softClip(x * dynGain(x)) * 0.68 + x * 0.22) : fi.dcblocker;

// Smooth warm post-filtering (never harsh)
lpHz = 3600.0 + focus * 3200.0;
postEQ = fi.lowpass(2, lpHz) : fi.lowshelf(1, 1.8, 180.0);

outGain = vol * vol * 2.6 + vol * 0.35;
process = _ : preEQ : stage : postEQ : *(outGain);
