declare name "Zen Dumble OD";
declare author "WaveOD Clean-Room Analog Model";
import("stdfaust.lib");

// Hermida Zendrive / Dumble ODS inspired fusion & blues overdrive:
// - Signature pre-clipping "Voice" control: shifts mid-focus (450 Hz -> 1.2 kHz) AND asymmetrical MOSFET/Ge clipping sweetness!
// - Singing, violin-like sustain with liquid upper-mid bloom (Robben Ford / Larry Carlton)

gain  = hslider("[0]Gain[unit:%]",   52, 0, 100, 1) * 0.01 : si.smoo;
voice = hslider("[1]Voice[unit:%]",  58, 0, 100, 1) * 0.01;
tone  = hslider("[2]Tone[unit:%]",   55, 0, 100, 1) * 0.01;
vol   = hslider("[3]Volume[unit:%]", 62, 0, 100, 1) * 0.01 : si.smoo;

// Voice knob: shifts mid-hump frequency and pre-gain bite before MOSFET/Germanium hybrid clipping
voiceHz = 480.0 + voice * 760.0;
pre = fi.dcblocker
    : fi.highpass(1, 145.0)
    : fi.peak_eq_cq(2.5 + voice * 5.0, voiceHz, 1.15)
    : fi.lowpass(1, 5200.0);

// Creamy asymmetrical MOSFET + Germanium soft knee (rich 2nd harmonic singing bloom!)
g = 3.0 + (gain * gain) * 34.0 + voice * 4.5;
zenClip(x) = select2(u >= 0.0,
    ma.tanh(u * 1.15) * 0.62,
    (u / (1.0 + 0.72 * u)) * 0.78)
with {
    u = x * g;
};

// Post Dumble warm jazz/fusion tone rolloff + slight singing 850 Hz warmth
lpHz = 1600.0 + (tone * tone) * 4400.0;
post = fi.dcblocker
     : fi.lowpass(1, lpHz)
     : fi.peak_eq_cq(1.8, 860.0, 0.9);

outGain = vol * vol * 2.5 + vol * 0.35;
process = _ : pre : zenClip : post : *(outGain);
