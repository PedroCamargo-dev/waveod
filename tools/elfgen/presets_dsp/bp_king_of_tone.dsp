declare name "King of Tone";
declare author "WaveOD Clean-Room Analog Model";
import("stdfaust.lib");

// AnalogMan King of Tone inspired transparent boutique overdrive:
// 3 DIP-switch clipping modes (Clean Boost, OD soft-clip, Dist hard-clip) + internal Presence trim.

drive = hslider("[0]Drive[unit:%]",    50, 0, 100, 1) * 0.01 : si.smoo;
tone  = hslider("[1]Tone[unit:%]",     55, 0, 100, 1) * 0.01;
vol   = hslider("[2]Volume[unit:%]",   60, 0, 100, 1) * 0.01 : si.smoo;
mode  = hslider("[3]Mode[style:menu{'Boost':0;'OD':1;'Dist':2}]", 1, 0, 2, 1);
pres  = hslider("[4]Presence[unit:%]", 50, 0, 100, 1) * 0.01;

// Open, airy Bluesbreaker-derived input voicing (retains guitar character with gentle low-tightening)
pre = fi.dcblocker : fi.highpass(1, 160.0) : fi.peak_eq_cq(2.4, 880.0, 0.75);

m = int(mode + 0.5);
// 0: Clean/edge-of-breakup Boost, 1: Soft-clip asymmetrical OD, 2: Punchy hard-clip Distortion
cBoost(x) = ma.tanh(x * (1.8 + drive * 8.0)) * 0.80;
cOD(x)    = (ma.tanh(x * (3.2 + drive * drive * 32.0) + 0.06) - 0.058) * 0.65 + x * 0.16;
cDist(x)  = (ma.tanh(x * (5.5 + drive * drive * 58.0)) * 0.72
          + ((x * (4.0 + drive * 30.0)) / (1.0 + 1.4 * abs(x * (4.0 + drive * 30.0)))) * 0.28) * 0.56;

clip(x) = ba.selectn(3, m, cBoost(x), cOD(x), cDist(x)) : fi.dcblocker;

lpHz   = 1800.0 + (tone * tone) * 5800.0;
presDb = (pres - 0.5) * 8.0;
post   = fi.lowpass(2, lpHz) : fi.highshelf(1, presDb, 2600.0) : fi.lowpass(1, 7800.0);

outGain = vol * vol * 2.8 + vol * 0.35;
process = _ : pre : clip : post : *(outGain);
