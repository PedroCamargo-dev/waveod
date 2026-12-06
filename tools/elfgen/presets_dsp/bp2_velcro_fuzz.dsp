declare name "Velcro Gate Fuzz";
declare author "WaveOD Clean-Room Analog Model";
import("stdfaust.lib");

// ZVEX Fuzz Factory inspired interactive Velcro / Starved-Bias Gate Fuzz:
// - Gate: starves transistor bias so decaying notes rip & sputter like tearing velcro!
// - Comp: crushes dynamics into square-wave synth sustain
// - Stab: voltage-starve harmonic grit & octave-up foldback edge

drive = hslider("[0]Drive[unit:%]",  78, 0, 100, 1) * 0.01 : si.smoo;
gate  = hslider("[1]Gate[unit:%]",   42, 0, 100, 1) * 0.01;
comp  = hslider("[2]Comp[unit:%]",   50, 0, 100, 1) * 0.01;
stab  = hslider("[3]Stab[unit:%]",   65, 0, 100, 1) * 0.01;
tone  = hslider("[4]Tone[unit:%]",   60, 0, 100, 1) * 0.01;
vol   = hslider("[5]Volume[unit:%]", 58, 0, 100, 1) * 0.01 : si.smoo;

pre = fi.dcblocker : fi.highpass(1, 90.0) : fi.peak_eq_cq(3.2, 650.0, 0.9);

// Velcro bias-starved gating: subtracts gate threshold from instantaneous signal magnitude!
// Creates authentic sputtery ripped-speaker velcro decay without killing loud notes!
gDrive = 10.0 + (drive * drive) * 110.0;
thr    = gate * gate * 0.14;
starve = (1.0 - stab) * 0.55;

velcro(x) = fold : fi.dcblocker
with {
    env    = abs(x) : an.amp_follower_ud(0.002, 0.025);
    // Smooth sputter gate: cuts hard when signal falls near bias threshold
    gMask  = min(1.0, max(0.0, (env - thr) / max(0.004, thr * 0.5 + 0.008)));
    // Asymmetric starved bias offset creates choppy velcro duty cycle
    offset = comp * 0.85 - starve * 0.75;
    biased = (x * gMask) * gDrive + offset;
    s1     = ma.tanh(biased) - ma.tanh(offset);
    // Voltage-starve foldback grit (lower Stab = wilder synth harmonics!)
    fold   = (s1 * (1.2 + comp * 1.4)) - starve * 0.45 * sin(s1 * 4.2) : ma.tanh : *(0.68);
};

// Direct clean signal path into velcro()
fuzzCore(x) = x : pre : velcro;

lpHz = 1300.0 + (tone * tone) * 6500.0;
post = fi.lowpass(1, lpHz);

outGain = vol * vol * 2.2 + vol * 0.34;
process = _ : fuzzCore : post : *(outGain);
