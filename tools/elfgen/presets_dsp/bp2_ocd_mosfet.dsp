declare name "OCD MOSFET OD";
declare author "WaveOD Clean-Room Analog Model";
import("stdfaust.lib");

// Fulltone OCD v1.4 inspired British/American MOSFET overdrive:
// - Hard+Soft hybrid asymmetrical MOSFET clipping (punchy Marshall-like crunch with huge low-end thump!)
// - Authentic HP/LP switch: HP = boosted upper-mids (1.8 kHz) & extra gain; LP = wide-open cleanish Fender push!

drive = hslider("[0]Drive[unit:%]",  54, 0, 100, 1) * 0.01 : si.smoo;
tone  = hslider("[1]Tone[unit:%]",   58, 0, 100, 1) * 0.01;
vol   = hslider("[2]Volume[unit:%]", 60, 0, 100, 1) * 0.01 : si.smoo;
mode  = hslider("[3]Peak[style:menu{'HP':0;'LP':1}]", 0, 0, 1, 1);

m = int(mode + 0.5);
// HP = British upper-mid bark + extra bite; LP = flat transparent big headroom
pre = fi.dcblocker
    : fi.highpass(1, 82.0)
    : fi.peak_eq_cq(select2(m, 4.2, 0.5), 1650.0, 0.95)
    : fi.peak_eq_cq(2.4, 150.0, 0.75);

// 2N7000 MOSFET + Ge diode asymmetrical hard-soft hybrid clipping
g = (3.2 + (drive * drive) * 44.0) * select2(m, 1.35, 0.85);
mosClip(x) = select2(u >= 0.0,
    ma.tanh(u * 0.95) * 0.74,
    min(0.60, ma.tanh(u * 1.25) * 0.64))
with {
    u = x * g;
};

// Post passive tone filter + speaker-friendly presence
lpHz = 1350.0 + (tone * tone) * 6200.0;
post = fi.dcblocker : fi.lowpass(1, lpHz) : fi.peak_eq_cq(select2(m, 2.2, 0.4), 2400.0, 0.85);

outGain = vol * vol * 2.5 + vol * 0.35;
process = _ : pre : mosClip : post : *(outGain);
