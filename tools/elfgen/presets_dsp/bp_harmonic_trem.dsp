declare name "Harmonic Trem";
declare author "WaveOD Clean-Room Analog Model";
import("stdfaust.lib");

// Fender Brownface (1961-63) / Strymon Flint Harmonic Tremolo (+ Opto & Bias Tube modes):
// Splits guitar into Low & High bands and cross-modulates them 180 degrees out of phase
// for hypnotic phasey-tremolo shimmer! Includes stereo pan spread!

mode   = hslider("[0]Mode[style:menu{'Harmonic':0;'Opto':1;'Tube Bias':2}]", 0, 0, 2, 1);
speed  = hslider("[1]Speed[unit:Hz]",  3.8, 0.4, 14.0, 0.1);
depth  = hslider("[2]Depth[unit:%]",   75,   0,  100, 1) * 0.01 : si.smoo;
stereo = hslider("[3]Stereo[unit:%]",  65,   0,  100, 1) * 0.01 : si.smoo;
level  = hslider("[4]Level[unit:%]",  105,   0,  150, 1) * 0.01 : si.smoo;

m = int(mode + 0.5);
sL = (os.oscsin(speed) + 1.0) * 0.5;
sR = (os.oscsin(speed) * (1.0 - 2.0 * stereo) + 1.0) * 0.5;
// Smooth opto bulb curve (warmer rounded trough)
optoL = pow(sL, 1.45);
optoR = pow(sR, 1.45);

// 0: Brownface Harmonic Tremolo (Low band & High band alternate out of phase around 750 Hz!)
harm(l, r) = (loL * gLoL + hiL * gHiL), (loR * gLoR + hiR * gHiR)
with {
    loL = l : fi.lowpass(2, 750.0);
    hiL = l : fi.highpass(2, 750.0);
    loR = r : fi.lowpass(2, 750.0);
    hiR = r : fi.highpass(2, 750.0);
    gLoL = 1.0 - depth + depth * sL;
    gHiL = 1.0 - depth + depth * (1.0 - sL);
    gLoR = 1.0 - depth + depth * sR;
    gHiR = 1.0 - depth + depth * (1.0 - sR);
};

// 1: Vintage Blackface Optical Photocell Tremolo
opto(l, r) = l * (1.0 - depth + depth * optoL),
             r * (1.0 - depth + depth * optoR);

// 2: Warm Power-Tube Bias Tremolo (adds subtle tube warmth on peaks!)
bias(l, r) = ma.tanh(l * (1.05 + depth * 0.35 * sL)) * (1.0 - depth * 0.85 + depth * 0.85 * sL),
             ma.tanh(r * (1.05 + depth * 0.35 * sR)) * (1.0 - depth * 0.85 + depth * 0.85 * sR);

outL(l, r) = ba.selectn(3, m, (harm(l, r) : _, !), (opto(l, r) : _, !), (bias(l, r) : _, !)) * level;
outR(l, r) = ba.selectn(3, m, (harm(l, r) : !, _), (opto(l, r) : !, _), (bias(l, r) : !, _)) * level;

process = _, _ <: outL, outR;
