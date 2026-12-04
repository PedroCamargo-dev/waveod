declare name "Vintage FuzzFace";
declare author "WaveOD Clean-Room Analog Model";
import("stdfaust.lib");

// Dallas Arbiter Fuzz Face (Germanium / Silicon + Dying Battery Voltage Sag):
// - Authentic 2-transistor interactive bias: backs off cleanly with light picking / guitar volume!
// - Ge mode = warm, syrupy, woolly Hendrix/Eric Johnson sustain; Si mode = aggressive, bright Gilmour cut
// - Voltage Sag (9V -> 4.5V) creates spongy brown-sound compression & slight starved bias!

fuzz = hslider("[0]Fuzz[unit:%]",   78, 0, 100, 1) * 0.01 : si.smoo;
vol  = hslider("[1]Volume[unit:%]", 62, 0, 100, 1) * 0.01 : si.smoo;
sag  = hslider("[2]Volts[unit:V]",  8.2, 4.5, 9.0, 0.1);
tr   = hslider("[3]Type[style:menu{'Germanium':0;'Silicon':1}]", 0, 0, 1, 1);
tone = hslider("[4]Tone[unit:%]",   55, 0, 100, 1) * 0.01;

isSi = int(tr + 0.5);
// Voltage sag scales headroom and shifts transistor collector bias (spongy sag at 4.5-6V!)
vNorm = (sag - 4.5) / 4.5; // 0 = dying 4.5V battery, 1 = fresh 9V
biasShift = (1.0 - vNorm) * 0.34 + select2(isSi, 0.14, 0.06);
headroom  = 0.42 + vNorm * 0.36;

// Classic Fuzz Face dark woolly input loading (warmer on Ge, brighter on Si)
pre = fi.dcblocker
    : fi.highpass(1, select2(isSi, 58.0, 95.0))
    : fi.lowpass(1, select2(isSi, 3600.0, 6200.0))
    : fi.peak_eq_cq(select2(isSi, 3.8, 1.8), 240.0, 0.75);

// Dynamic envelope tracks guitar volume: soft input stays glassy clean, hard strums erupt into square fuzz!
gBase = (5.0 + (fuzz * fuzz) * 85.0) * select2(isSi, 0.85, 1.35);
ffCore(x) = (ma.tanh((x * gDyn + biasShift)) - ma.tanh(biasShift)) * headroom
          : fi.dcblocker
          : *(1.45) : ma.tanh : *(0.72)
with {
    env = abs(x) : an.amp_follower_ud(0.004, 0.065);
    // Input-sensitive fuzz cleanup (like rolling down Strat volume knob!)
    gDyn = gBase * (0.28 + min(1.0, env * 9.0) * 0.72);
};

lpHz = select2(isSi, 1400.0, 2200.0) + (tone * tone) * select2(isSi, 3400.0, 5200.0);
post = fi.lowpass(1, lpHz);

outGain = vol * vol * 2.4 + vol * 0.35;
process = _ : pre : ffCore : post : *(outGain);
