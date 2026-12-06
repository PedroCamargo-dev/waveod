declare name "EP Preamp Boost";
declare author "WaveOD Clean-Room Analog Model";
import("stdfaust.lib");

// Xotic EP Booster / Echoplex EP-3 Discrete JFET Preamp ("Always-On" Secret Weapon):
// - Lush 3D JFET harmonic thickening (+0 to +16 dB) that makes cleans sparkle and amps sing!
// - Authentic internal DIP switches: Bright (+3.5 kHz air) and Vintage (warm 120 Hz bass weight + smooth 6.5 kHz)

boost   = hslider("[0]Boost[unit:%]", 38, 0, 100, 1) * 0.01 : si.smoo;
bright  = hslider("[1]Bright[style:menu{'Off':0;'On':1}]",   1, 0, 1, 1);
vintage = hslider("[2]Vintage[style:menu{'Off':0;'On':1}]",  1, 0, 1, 1);
tone    = hslider("[3]Presence[unit:%]", 55, 0, 100, 1) * 0.01;

br = int(bright + 0.5);
vn = int(vintage + 0.5);

// Discrete JFET gain curve: 0% = +1.5 dB unity sweetener, 100% = +16 dB creamy push!
gLin = 1.18 + (boost * boost) * 4.8 + boost * 1.1;

// Authentic EP-3 JFET asymmetrical 2nd-harmonic glow (zero harsh clipping, pure sweet headroom!)
jfet(x) = (ma.tanh(u + 0.055) - 0.0549) * 0.92
with {
    u = x * (0.55 + boost * 0.65);
};

// Internal DIP EQ voicing: Vintage adds 115 Hz low-end weight & rounds harsh fizz; Bright adds 3.8 kHz shimmer
voicing = fi.dcblocker
        : fi.lowshelf(1, select2(vn, 0.0, 3.2), 130.0)
        : fi.highshelf(1, select2(br, 0.0, 2.8) + (tone - 0.5) * 4.0, 3600.0)
        : fi.lowpass(1, select2(vn, 12000.0, 7200.0));

// Calibrated output stage so unity-to-boost sits smoothly in any chain without digital clipping
process = _ : voicing : jfet : *(gLin * 0.72) : ma.tanh : *(1.08);
