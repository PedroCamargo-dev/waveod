declare name "Mimiq Doubler";
declare author "WaveOD Clean-Room DSP";
import("stdfaust.lib");

// Stereo Multi-Track Guitar Doubler (TC Electronic Mimiq inspired):
// Creates realistic double/triple-tracked stereo guitar walls with organic human timing drift,
// subtle non-periodic pitch micro-variation, and spectral difference (zero robotic chorus!).

tight  = hslider("[0]Tightness[unit:%]", 62, 0, 100, 1) * 0.01 : si.smoo;
dubs   = hslider("[1]Dubs[style:menu{'1 Dub':0;'2 Dubs':1;'3 Dubs':2}]", 1, 0, 2, 1);
effect = hslider("[2]Effect[unit:%]",    85, 0, 100, 1) * 0.01 : si.smoo;
dry    = hslider("[3]Dry[unit:%]",       90, 0, 100, 1) * 0.01 : si.smoo;
spread = hslider("[4]Spread[unit:%]",    90, 0, 100, 1) * 0.01 : si.smoo;

// Human timing window: Tight 100% = 7..14 ms razor tight; Tight 0% = 18..42 ms huge loose wall
baseMs = 7.0 + (1.0 - tight) * 16.0;
driftMs = 2.2 + (1.0 - tight) * 7.5;
ms2s = 0.001 * ma.SR;

// Quasi-random non-periodic human timing drift (sum of incommensurate slow sines)
drift1 = (os.osc(0.23) + 0.6 * os.osc(0.57) + 0.35 * os.osc(1.13)) * 0.51;
drift2 = (os.osc(0.31) + 0.6 * os.osc(0.71) + 0.35 * os.osc(1.37)) * 0.51;
drift3 = (os.osc(0.19) + 0.6 * os.osc(0.49) + 0.35 * os.osc(0.97)) * 0.51;

// Independent subtly different EQ/pick-character per overdubbed take
dub1(x) = x : de.fdelay(4096, max(16.0, (baseMs + drift1 * driftMs) * ms2s))
            : fi.peak_eq_cq(1.4, 1400.0, 1.0) : fi.lowpass(1, 6800.0);
dub2(x) = x : de.fdelay(4096, max(16.0, (baseMs * 1.28 + drift2 * driftMs * 1.15) * ms2s))
            : fi.peak_eq_cq(-1.2, 950.0, 1.0) : fi.highshelf(1, 1.5, 2600.0) : fi.lowpass(1, 6400.0);
dub3(x) = x : de.fdelay(4096, max(16.0, (baseMs * 1.55 + drift3 * driftMs * 1.25) * ms2s))
            : fi.lowshelf(1, 1.4, 200.0) : fi.lowpass(1, 5800.0);

nd = int(dubs + 0.5);
// 1 Dub: Dry Left, Dub1 Right
// 2 Dubs: Dry+Dub1 Left, Dub2 Right (huge stereo pair)
// 3 Dubs: Dry+Dub1+Dub3 Left, Dub2+Dub3 Right (massive quad wall)
wetL(x) = select2(nd == 0,
          select2(nd == 1, (dub1(x) * 0.65 + dub3(x) * 0.45), dub1(x) * 0.85),
          0.0);
wetR(x) = select2(nd == 0,
          select2(nd == 1, (dub2(x) * 0.70 + dub3(x) * 0.40), dub2(x) * 0.90),
          dub1(x));

// Dry panning: in 1 Dub mode dry shifts slightly left for stereo separation; in 2-3 Dubs dry centers
dL(x) = x * dry * select2(nd == 0, 0.80, 0.95);
dR(x) = x * dry * select2(nd == 0, 0.80, 0.25);

rawL(x) = dL(x) + wetL(x) * effect;
rawR(x) = dR(x) + wetR(x) * effect;

// Stereo Spread control (100% = full wide stereo, 0% = mono sum)
panOut(l, r) = (l * (0.5 + 0.5 * spread) + r * (0.5 - 0.5 * spread)),
               (r * (0.5 + 0.5 * spread) + l * (0.5 - 0.5 * spread));

process = _, _ : (+ : *(0.5)) <: rawL, rawR : panOut;
