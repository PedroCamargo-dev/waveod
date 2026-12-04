declare name "BD-2 Blues Drv";
declare author "WaveOD Clean-Room Analog Model";
import("stdfaust.lib");

// Boss BD-2 Blues Driver (+ Keeley Phat Mod switch) inspired discrete JFET cascading overdrive:
// - NO Tube Screamer mid-hump! Full-range sparkly pick dynamics -> raw gritty garage snarl at high gain
// - 3-stage discrete FET-style cascaded saturation (sensitive to pick attack & guitar volume knob!)
// - Phat Mod switch adds rich 115 Hz low-end fullness for single coils!

gain = hslider("[0]Gain[unit:%]",   48, 0, 100, 1) * 0.01 : si.smoo;
tone = hslider("[1]Tone[unit:%]",   56, 0, 100, 1) * 0.01;
lvl  = hslider("[2]Level[unit:%]",  60, 0, 100, 1) * 0.01 : si.smoo;
phat = hslider("[3]Mod[style:menu{'Stock':0;'Phat':1}]", 0, 0, 1, 1);

phatOn = int(phat + 0.5);
// Stock BD-2 has crisp 160 Hz tight bass & subtle 550 Hz clarity dip; Phat opens up 85 Hz body!
hpHz = select2(phatOn, 165.0, 75.0);
pre  = fi.dcblocker
     : fi.highpass(1, hpHz)
     : fi.peak_eq_cq(select2(phatOn, -1.5, 3.2), 130.0, 0.85)
     : fi.highshelf(1, 2.8, 2900.0);

// 3-stage discrete JFET cascade: crisp sparkling grit on transients, fuzzy roar when cranked!
g1 = 1.6 + gain * 5.2;
g2 = 1.4 + (gain * gain) * 14.0;
fet(u) = (u + 0.12 * u * u) / (1.0 + abs(u) * 0.92) : min(0.82) : max(-0.74);

stage(x) = x * g1 : fet : fi.dcblocker : fi.highpass(1, 110.0)
         : *(g2) : fet : fi.dcblocker
         : *(1.15) : ma.tanh : *(0.68);

// BD-2 passive tone stack (crisp Fender-like sparkle up to 7.8 kHz)
lpHz = 1200.0 + (tone * tone) * 6800.0;
post = fi.lowpass(1, lpHz) : fi.peak_eq_cq(1.6, 3200.0, 0.85);

outGain = lvl * lvl * 2.5 + lvl * 0.36;
process = _ : pre : stage : post : *(outGain);
