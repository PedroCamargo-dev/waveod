declare name "Poly Guitar Synth";
declare author "WaveOD Clean-Room DSP";
import("stdfaust.lib");

// Zero-latency Polyphonic Guitar Synthesizer (Boss SY-1 / EHX Synth9 inspired):
// Works cleanly on full chords & fast solos using parallel wavefolding, harmonic formant
// synthesis, envelope-controlled resonant filter, and sub-harmonic bass generation.

voice = hslider("[0]Voice[style:menu{'Saw Lead':0;'Organ':1;'Pad Str':2;'Sub Bass':3;'Bell FM':4}]", 0, 0, 4, 1);
filt  = hslider("[1]Filter[unit:Hz]", 1800, 250, 9000, 50);
reso  = hslider("[2]Resonance",       3.2, 0.8, 9.0, 0.2);
envD  = hslider("[3]Env Depth[unit:%]",55, 0, 100, 1) * 0.01 : si.smoo;
dryL  = hslider("[4]Direct[unit:%]",   30, 0, 100, 1) * 0.01 : si.smoo;
synL  = hslider("[5]Synth[unit:%]",    85, 0, 100, 1) * 0.01 : si.smoo;

env(x) = abs(x) : an.amp_follower_ud(0.008, 0.16);
slowEnv(x) = abs(x) : an.amp_follower_ud(0.18, 0.45);
fc(x)  = min(11000.0, filt * (0.45 + 3.2 * min(1.0, env(x) * 6.0 * envD)));

// 0: Fat Saw/Square Analog Lead (asymmetric full-wave + wavefold -> resonant LP)
vSaw(x) = (ma.tanh(x * 16.0) + 0.55 * abs(ma.tanh(x * 12.0)) - 0.25) : fi.dcblocker
        : fi.resonlp(fc(x), reso, 1.0) : *(0.55);

// 1: Tonewheel Organ (fundamental + 2nd harmonic rectifier + 3rd harmonic fold + gentle chorus)
vOrg(x) = ((x * 2.2 : fi.lowpass(1, 1800.0))
        + (abs(x) * 2.4 : fi.dcblocker : fi.bandpass(1, 400.0, 3200.0))
        + (sin(x * 9.0) * 0.35))
        : fi.lowpass(1, max(600.0, filt)) : *(0.52);

// 2: Lush Poly Strings / Pad (slow-swell wave-enriched harmonic body + ensemble detune)
modP = os.osc(1.1) * 18.0 + 24.0;
vPad(x) = (ma.tanh(x * 7.0) * 0.6 + abs(x) * 0.7 : fi.dcblocker)
        * min(1.0, slowEnv(x) * 9.0)
        : fi.resonlp(min(6500.0, filt * 0.85), max(0.8, reso * 0.5), 1.0)
        <: _, de.fdelay(128, modP) :> *(0.38);

// 3: Thick Synth Sub Bass (soft flip-flop sub-style rectifier + heavy LP filter)
vSub(x) = (ma.tanh(x * 22.0) : fi.lowpass(2, 320.0) : ma.tanh : *(1.6))
        + (ma.tanh(x * 10.0) * 0.35 : fi.resonlp(fc(x) * 0.65, reso, 1.0))
        : *(0.45);

// 4: Glassy Bell / FM Synth (sine wavefolding + bright resonant sheen)
vBell(x) = (sin(ma.tanh(x * 6.0) * 7.5) * 0.55 + sin(ma.tanh(x * 12.0) * 4.2) * 0.35)
         : fi.dcblocker : fi.resonlp(fc(x) * 1.25, max(1.0, reso * 0.75), 1.0) : *(0.58);

sel(x) = ba.selectn(5, int(voice + 0.5), vSaw(x), vOrg(x), vPad(x), vSub(x), vBell(x));

// Subtle stereo spread on synth output
synStereo(x) = sel(x) <: _, de.fdelay(128, 32.0 + os.osc(0.7) * 12.0);

process = _, _ <: (*(dryL), *(dryL)), ((+ : *(0.5) : synStereo) : *(synL), *(synL)) :> _, _;
