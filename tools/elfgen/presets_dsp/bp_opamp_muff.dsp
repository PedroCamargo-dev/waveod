declare name "Op-Amp Muff";
declare author "WaveOD Clean-Room Analog Model";
import("stdfaust.lib");

// EHX Op-Amp Big Muff Pi (1978 Siamese Dream wall-of-fuzz) inspired model:
// Massive dual op-amp cascading sustain + classic Big Muff tilt Tone stack
// + Tone Bypass switch + Mids knob (from classic scooped fuzz to cutting live mix!).

sustain = hslider("[0]Sustain[unit:%]", 68, 0, 100, 1) * 0.01 : si.smoo;
tone    = hslider("[1]Tone[unit:%]",    52, 0, 100, 1) * 0.01;
mids    = hslider("[2]Mids[unit:%]",    35, 0, 100, 1) * 0.01;
vol     = hslider("[3]Volume[unit:%]",  58, 0, 100, 1) * 0.01 : si.smoo;
tbyp    = hslider("[4]Tone Sw[style:menu{'On':0;'Bypass':1}]", 0, 0, 1, 1);

// Thick dual-stage cascading op-amp clipping (wall of square-ish violin sustain)
pre = fi.dcblocker : fi.highpass(1, 65.0);
g1  = 6.0 + sustain * 45.0;
g2  = 3.5 + sustain * 22.0;
fuzzCore = pre : *(g1) : ma.tanh : fi.lowpass(1, 4800.0) : *(g2) : ma.tanh : fi.dcblocker : *(0.58);

// Classic Big Muff passive LP/HP crossfade tone stack (0% = huge wooly bass, 100% = chainsaw treble)
lowSide  = fi.lowpass(1, 480.0);
highSide = fi.highpass(1, 1250.0);
muffTone(x) = (lowSide(x) * (1.0 - tone) * 1.45 + highSide(x) * tone * 1.45)
            : fi.peak_eq_cq((mids - 0.35) * 12.0, 900.0, 0.85);

// Tone Bypass mode (massive raw mid-heavy Siamese Dream roar!)
toned(x) = select2(int(tbyp + 0.5), muffTone(x), x * 1.15) : fi.lowpass(2, 6200.0);

outGain = vol * vol * 2.4 + vol * 0.30;
process = _ : fuzzCore : toned : *(outGain);
