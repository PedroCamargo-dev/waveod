declare name "Mu-Tron Env Flt";
declare author "WaveOD Clean-Room Analog Model";
import("stdfaust.lib");

// Mu-Tron III / Q-Tron inspired Classic Funky Envelope Filter:
// - Musical optical-style fast attack / smooth decay envelope follower
// - Selectable LP / BP / HP resonant filter modes + Up / Down sweep direction + Hi/Lo Range!

mode  = hslider("[0]Mode[style:menu{'LP':0;'BP':1;'HP':2}]", 1, 0, 2, 1);
dir   = hslider("[1]Drive[style:menu{'Up':0;'Down':1}]",     0, 0, 1, 1);
sens  = hslider("[2]Sens[unit:%]",   68,  10, 100, 1) * 0.01;
peak  = hslider("[3]Peak[unit:%]",   62,  10,  95, 1) * 0.01;
range = hslider("[4]Range[style:menu{'Low':0;'High':1}]",    0, 0, 1, 1);
mix   = hslider("[5]Mix[unit:%]",    85,   0, 100, 1) * 0.01 : si.smoo;

m = int(mode + 0.5);
d = int(dir + 0.5);
r = int(range + 0.5);

// Q factor from musical warm sweep (1.8) up to juicy funky quack (8.5)
qVal = 1.8 + peak * peak * 6.8;

// Sweep frequency bounds (Low = vocal funk 180..2400 Hz; High = bright Jerry Garcia 320..4200 Hz)
fMin = select2(r, 180.0, 320.0);
fMax = select2(r, 2600.0, 4400.0);

envFilt(x) = x * (1.0 - mix) + (wet : ma.tanh) * mix
with {
    eRaw = abs(x) : an.amp_follower_ud(0.006, 0.14);
    eAmt = min(1.0, eRaw * (2.5 + sens * 14.0));
    pos  = select2(d, eAmt, 1.0 - eAmt);
    // Exponential frequency sweep sounds natural to human ears!
    fc   = fMin * pow(fMax / fMin, pos);
    yLP  = fi.resonlp(fc, qVal, 1.0, x);
    yBP  = fi.resonbp(fc, qVal, 1.45, x);
    yHP  = fi.resonhp(fc, qVal, 1.0, x);
    wet  = ba.selectn(3, m, yLP, yBP, yHP) : fi.dcblocker;
};

process = _ : envFilt;
