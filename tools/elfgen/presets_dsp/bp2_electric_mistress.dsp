declare name "Electric Mistress";
declare author "WaveOD Clean-Room Analog Model";
import("stdfaust.lib");

// EHX Electric Mistress Analog BBD Flanger + Filter Matrix (Gilmour / Andy Summers):
// - Metallic chimey short BBD flanger (0.35 ms .. 8.5 ms) with resonant Color feedback
// - Authentic Filter Matrix switch: freezes LFO so Range dials in a static resonant metallic comb filter!

mode  = hslider("[0]Mode[style:menu{'Flanger':0;'FilterMatrix':1}]", 0, 0, 1, 1);
rate  = hslider("[1]Rate[unit:Hz]",    0.45, 0.08, 6.0, 0.02);
range = hslider("[2]Range[unit:%]",    62,   0,  100, 1) * 0.01;
color = hslider("[3]Color[unit:%]",    64,   0,   92, 1) * 0.01;
mix   = hslider("[4]Mix[unit:%]",      50,   0,  100, 1) * 0.01 : si.smoo;

fm = int(mode + 0.5);
// Exponential LFO sweep (musical equal-interval comb motion!)
lfoL = (os.osc(rate) + 1.0) * 0.5;
lfoR = (os.oscp(rate, ma.PI * 0.5) + 1.0) * 0.5;

// In Flanger mode: sweeps 0.35 ms -> 0.35 + range*8.0 ms; in FilterMatrix: static comb at Range!
delMsL = select2(fm, 0.35 + pow(lfoL, 1.4) * (0.6 + range * 7.8), 0.35 + range * range * 7.8);
delMsR = select2(fm, 0.35 + pow(lfoR, 1.4) * (0.6 + range * 7.8), 0.42 + range * range * 7.8);

fb = color * 0.86;
// BBD-colored feedback loop (warm 5.2 kHz rolloff + soft tanh prevents runaway whistle)
flangeCh(dMs) = (+ : de.fdelay(1024, max(2.0, dMs * 0.001 * ma.SR)) : fi.lowpass(1, 5200.0) : ma.tanh) ~ *(fb);

// Stereo Mistress: dry + resonant comb wet
procCh(dMs, x) = x * (1.0 - mix * 0.45) + flangeCh(dMs, x) * mix * 0.82;
process = _, _ : procCh(delMsL), procCh(delMsR);
