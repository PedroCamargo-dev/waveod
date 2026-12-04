declare name "Morning Glory";
declare author "WaveOD Clean-Room Analog Model";
import("stdfaust.lib");

// JHS Morning Glory / Bluesbreaker inspired sparkling transparent overdrive:
// Blue/Red Gain toggle + Bright Cut switch + crisp, glass-like chord articulation.

drive  = hslider("[0]Drive[unit:%]",  48, 0, 100, 1) * 0.01 : si.smoo;
tone   = hslider("[1]Tone[unit:%]",   58, 0, 100, 1) * 0.01;
vol    = hslider("[2]Volume[unit:%]", 60, 0, 100, 1) * 0.01 : si.smoo;
redMod = hslider("[3]Gain[style:menu{'Blue':0;'Red':1}]", 0, 0, 1, 1);
hiCut  = hslider("[4]Hi-Cut[style:menu{'Off':0;'Cut':1}]", 0, 0, 1, 1);

pre = fi.dcblocker : fi.highpass(1, 190.0) : fi.highshelf(1, 2.5, 1900.0);

gMul = 1.0 + redMod * 1.45;
g    = (2.4 + (drive * drive) * 28.0) * gMul;
clip(x) = (ma.tanh(x * g + 0.04) * 0.68 + x * 0.22) : fi.dcblocker : *(1.18) : ma.tanh : *(0.68);

cutMul = select2(int(hiCut + 0.5), 1.0, 0.62);
lpHz   = (2100.0 + (tone * tone) * 6200.0) * cutMul;
post   = fi.lowpass(2, lpHz) : fi.highshelf(1, (tone - 0.45) * 5.0, 2800.0);

outGain = vol * vol * 2.7 + vol * 0.35;
process = _ : pre : clip : post : *(outGain);
