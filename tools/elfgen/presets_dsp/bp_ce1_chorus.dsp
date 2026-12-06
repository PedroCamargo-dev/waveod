declare name "CE-1 Chorus";
declare author "WaveOD Clean-Room Analog Model";
import("stdfaust.lib");

// Boss CE-1 Ensemble Analog BBD Chorus / Vibrato (1976 classic):
// Iconic warm CE-1 JFET preamp color + lush analog BBD Chorus or true pitch Vibrato mode.

mode   = hslider("[0]Mode[style:menu{'Chorus':0;'Vibrato':1}]", 0, 0, 1, 1);
rate   = hslider("[1]Rate[unit:Hz]",    0.65, 0.15, 7.5, 0.05);
depth  = hslider("[2]Depth[unit:%]",     58,    0,  100, 1) * 0.01 : si.smoo;
preamp = hslider("[3]Preamp[unit:%]",    30,    0,  100, 1) * 0.01 : si.smoo;
mix    = hslider("[4]Mix[unit:%]",       55,    0,  100, 1) * 0.01 : si.smoo;

// Signature warm CE-1 analog preamp (slight low-mid girth & gentle soft compression)
pre(x) = ma.tanh(x * (1.1 + preamp * 3.8)) * (0.92 / (1.0 + preamp * 0.22))
       : fi.lowshelf(1, 1.5, 200.0);

ms2s = 0.001 * ma.SR;
m = int(mode + 0.5);
// Chorus uses slow deep lush sweep; Vibrato shifts to faster musical pitch modulation
effRate = select2(m, rate, max(1.2, rate * 1.4));
s1 = os.oscsin(effRate);
s2 = os.osccos(effRate);

dL = (5.2 + s1 * (depth * 4.2)) * ms2s;
dR = (5.8 - s2 * (depth * 4.2)) * ms2s;

wetL(x) = x : de.fdelay(1024, dL) : fi.lowpass(1, 4600.0);
wetR(x) = x : de.fdelay(1024, dR) : fi.lowpass(1, 4600.0);

// In Vibrato mode output is 100% wet pitch-modulated; in Chorus mode classic stereo dry+wet!
effMix = select2(m, mix, 1.0);
chor(x) = pre(x) <: (*(1.0 - effMix * 0.5), *(1.0 - effMix * 0.5)),
                    ((wetL, wetR) : *(effMix), *(effMix)) :> _, _;

process = _, _ : (+ : *(0.5)) : chor;
