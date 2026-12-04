declare name "Dimension D";
declare author "WaveOD Clean-Room Analog Model";
import("stdfaust.lib");

// Roland SDD-320 / Boss DC-2W Dimension D inspired 3D Stereo Spatial Chorus:
// Zero-warble counter-phased dual BBD triangle-LFO chorus with classic 4-button presets (+ combo modes!).

mode  = hslider("[0]Mode[style:menu{'1 Subtle':0;'2 Med':1;'3 Lush':2;'4 Deep':3;'1+4':4;'2+4':5}]", 2, 0, 5, 1);
mix   = hslider("[1]Mix[unit:%]",   55, 0, 100, 1) * 0.01 : si.smoo;
width = hslider("[2]Width[unit:%]",100, 0, 100, 1) * 0.01 : si.smoo;

m = int(mode + 0.5);
// Authentic Dimension D triangle LFO rates (Hz) & BBD depths (ms)
rateHz = ba.selectn(6, m, 0.25, 0.42, 0.62, 0.92, 0.55, 0.78);
depMs  = ba.selectn(6, m, 1.40, 2.20, 3.20, 4.40, 3.80, 4.80);
ms2s   = 0.001 * ma.SR;

// Pure triangle LFO (signature smooth pitch sweep with zero sine turnaround wobble)
tri1 = os.lf_trianglepos(rateHz) * 2.0 - 1.0;
tri2 = -tri1; // exact 180-degree opposite phase cancels pitch-drift in mono & creates wide 3D stereo!

// Warm BBD anti-alias filtering + subtle cross-channel mixing (classic SDD-320 spatial matrix)
bbd1(x) = x : de.fdelay(1024, (5.5 + tri1 * depMs) * ms2s) : fi.lowpass(1, 5800.0);
bbd2(x) = x : de.fdelay(1024, (6.2 + tri2 * depMs) * ms2s) : fi.lowpass(1, 5800.0);

dim(x) = x <: bbd1, bbd2 : (
    \(a, b).( (a * 0.85 - b * 0.28), (b * 0.85 - a * 0.28) )
);

wPan(l, r) = (l * (0.5 + 0.5 * width) + r * (0.5 - 0.5 * width)),
             (r * (0.5 + 0.5 * width) + l * (0.5 - 0.5 * width));

process = _, _ <: (*(1.0 - mix * 0.45), *(1.0 - mix * 0.45)),
                  ((+ : *(0.5) : dim : wPan) : *(mix * 0.95), *(mix * 0.95)) :> _, _;
