declare name "Friedman BE-OD";
declare author "WaveOD Clean-Room Analog Model";
import("stdfaust.lib");

// Friedman BE-OD inspired British Hot-Rodded Plexi / BE-100 High-Gain Overdrive:
// Massive singing tube-like gain + Tight knob (tight palm-mute chug) + Bass/Treble/Presence stack!

gain   = hslider("[0]Gain[unit:%]",     62, 0, 100, 1) * 0.01 : si.smoo;
tight  = hslider("[1]Tight[unit:%]",    55, 0, 100, 1) * 0.01;
bass   = hslider("[2]Bass[unit:%]",     55, 0, 100, 1) * 0.01;
treble = hslider("[3]Treble[unit:%]",   58, 0, 100, 1) * 0.01;
pres   = hslider("[4]Presence[unit:%]", 55, 0, 100, 1) * 0.01;
vol    = hslider("[5]Volume[unit:%]",   55, 0, 100, 1) * 0.01 : si.smoo;

// Tight knob sweeps pre-clipping low-cut (120 Hz fat -> 460 Hz razor-tight modern metal)
tightHz = 120.0 + tight * 340.0;
pre = fi.dcblocker : fi.highpass(1, tightHz) : fi.peak_eq_cq(5.5, 1100.0, 0.85);

// Cascading hot-rodded British preamp gain stages (asymmetrical tube-like harmonics + fat sustain)
g1 = 4.5 + gain * 28.0;
g2 = 2.6 + (gain * gain) * 18.0;
s1(x) = ma.tanh(x * g1 + 0.12) - 0.115;
s2(x) = ma.tanh(x * g2 - 0.08) + 0.078;
core = pre : s1 : fi.highpass(1, 140.0) : fi.lowpass(1, 5800.0) : s2 : fi.dcblocker : *(0.56);

// British Plexi/BE-100 tone contour (Bass, Treble, Presence + natural speaker-friendly top roll-off)
bassDb = (bass - 0.5) * 14.0;
trebDb = (treble - 0.5) * 14.0;
presDb = (pres - 0.5) * 10.0;
stack = fi.lowshelf(1, bassDb, 150.0)
      : fi.peak_eq_cq(3.2, 820.0, 0.70)
      : fi.highshelf(1, trebDb, 2100.0)
      : fi.highshelf(1, presDb, 4200.0)
      : fi.lowpass(2, 6400.0);

outGain = vol * vol * 2.4 + vol * 0.30;
process = _ : core : stack : *(outGain);
