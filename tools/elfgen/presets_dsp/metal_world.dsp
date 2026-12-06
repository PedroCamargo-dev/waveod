declare name "Metal Zone Pro";
declare author "WaveOD Clean-Room Analog Model";
import("stdfaust.lib");

// High-gain aggressive metal distortion with famous active 3-band + sweepable parametric Mid EQ:
// Tight pre-clipping shaping + dual cascading distortion stages + +-15 dB Low/High/Sweep-Mid EQ.

dist    = hslider("[0]Dist[unit:%]",      65, 0, 100, 1) * 0.01 : si.smoo;
level   = hslider("[1]Level[unit:%]",     55, 0, 100, 1) * 0.01 : si.smoo;
high    = hslider("[2]High[unit:dB]",     1.5, -15.0, 15.0, 0.5);
low     = hslider("[3]Low[unit:dB]",      2.0, -15.0, 15.0, 0.5);
mid     = hslider("[4]Mid[unit:dB]",     -3.0, -15.0, 15.0, 0.5);
midFreq = hslider("[5]Mid Freq[unit:Hz]", 850, 200, 4800, 25);

// Tight pre-distortion shaping (removes sub-mud, pushes picking articulation)
pre = fi.dcblocker : fi.highpass(1, 240.0) : fi.peak_eq_cq(6.0, 1150.0, 0.9);

// Cascading dual high-gain clipping stages (tight hard/soft hybrid)
g1 = 6.0 + dist * 38.0;
g2 = 2.4 + dist * 14.0;
clip1(x) = ma.tanh(x * g1 + 0.05) - 0.048;
clip2(x) = ma.tanh((x * g2) / (1.0 + 0.35 * abs(x * g2)));
distCore = pre : clip1 : fi.highpass(1, 120.0) : fi.lowpass(1, 5600.0) : clip2 : fi.dcblocker : *(0.55);

// Famous active MT-style 3-band + parametric sweep Mid EQ
eqSection = fi.lowshelf(1, low, 110.0)
          : fi.peak_eq_cq(mid, midFreq, 1.35)
          : fi.highshelf(1, high, 3600.0)
          : fi.lowpass(2, 6200.0);

outGain = level * level * 2.2 + level * 0.30;
process = _ : distCore : eqSection : *(outGain);
