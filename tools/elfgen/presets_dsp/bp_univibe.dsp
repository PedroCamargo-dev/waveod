declare name "Optical Uni-Vibe";
declare author "WaveOD Clean-Room Analog Model";
import("stdfaust.lib");

// Shin-Ei Optical 4-Stage Phase-Shift Uni-Vibe (Hendrix / Gilmour throb):
// Asymmetrical incandescent lamp/photocell LFO curve driving 4 staggered optical allpass stages!

mode  = hslider("[0]Mode[style:menu{'Chorus':0;'Vibrato':1}]", 0, 0, 1, 1);
speed = hslider("[1]Speed[unit:Hz]",    2.4, 0.25, 9.5, 0.05);
inten = hslider("[2]Intensity[unit:%]", 72,    0,  100, 1) * 0.01 : si.smoo;
throb = hslider("[3]Throb[unit:%]",     55,    0,  100, 1) * 0.01;
vol   = hslider("[4]Volume[unit:%]",    70,    0,  100, 1) * 0.01 : si.smoo;

// Asymmetrical incandescent lamp/LDR envelope (faster brighten, slower thermal glow decay = iconic pulse!)
rawLfo = (os.osc(speed) + 1.0) * 0.5;
lamp   = (rawLfo * rawLfo) : si.smooth(ba.tau2pole(0.018));

// 4 staggered asymmetrical Uni-Vibe RC stage frequencies (the secret of the chewy vocal vibe!)
// Exact 1st-order bilinear allpass H(z) = (a + z^-1) / (1 + a*z^-1), a = (tan(pi*fc/SR) - 1)/(tan(pi*fc/SR) + 1)
stage(fc) = _ : (+ ~ *(-a)) <: *(a), mem :> _
with {
    t = tan(min(1.5, ma.PI * fc / ma.SR));
    a = (t - 1.0) / (t + 1.0);
};

// Staggered Uni-Vibe photocell sweeps
sw = lamp * inten;
f1 = 160.0  * pow(5.2, sw);
f2 = 340.0  * pow(5.4, sw);
f3 = 780.0  * pow(5.0, sw);
f4 = 1650.0 * pow(4.6, sw);

vibeWet = stage(f1) : stage(f2) : stage(f3) : stage(f4);
preAmp  = fi.dcblocker : fi.lowshelf(1, throb * 5.0, 140.0) : *(1.15) : ma.tanh;

m = int(mode + 0.5);
// Chorus = dry + phase-shifted wet (deep chewy notch throb); Vibrato = 100% phase-shifted wet!
vibeOut(x) = preAmp(x) <: (*(select2(m, 0.65, 0.0))), (vibeWet * select2(m, 0.72, 1.0)) :> *(0.55 + vol * 0.85);

process = _ : vibeOut;
