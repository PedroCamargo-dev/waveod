declare name "Leslie Rotary";
declare author "WaveOD Clean-Room Analog Model";
import("stdfaust.lib");

// Classic Dual-Rotor Leslie 122/147 Speaker Simulator (works as both Rotary & PDL Roto):
// Assign "Speed" (0..100%) to EXP1 for continuous Pedal Rotary speed sweep, or toggle Slow/Fast!
// Authentic separate Horn (treble) and Drum (bass) rotors with mechanical inertia,
// stereo Doppler pitch modulation, directional AM, and warm tube preamp drive.

speed   = hslider("[0]Speed[unit:%]",   25, 0, 100, 1) * 0.01;
drive   = hslider("[1]Drive[unit:%]",   25, 0, 100, 1) * 0.01 : si.smoo;
hornBal = hslider("[2]Horn Bal[unit:%]",55, 0, 100, 1) * 0.01 : si.smoo;
depth   = hslider("[3]Depth[unit:%]",   80, 0, 100, 1) * 0.01 : si.smoo;
mix     = hslider("[4]Mix[unit:%]",    100, 0, 100, 1) * 0.01 : si.smoo;

// Mechanical rotor inertia: Horn accelerates faster (~0.7s), heavy Drum slower (~1.9s)
hornHz = (0.75 + speed * 6.15) : si.smooth(ba.tau2pole(0.7));
drumHz = (0.60 + speed * 5.20) : si.smooth(ba.tau2pole(1.9));

// Quadrature LFOs for wide stereo mic'd cabinet image (90 deg L/R)
hSin = os.oscsin(hornHz);
hCos = os.osccos(hornHz);
dSin = os.oscsin(drumHz);
dCos = os.osccos(drumHz);

// Warm Leslie 6550/12AX7 preamp stage
preDrive(x) = ma.tanh(x * (1.2 + drive * 6.5)) * (0.85 / (1.0 + drive * 0.25));

// 800 Hz crossover into Horn (treble) and Drum (bass)
hornIn(x) = x : fi.highpass(2, 800.0) : fi.lowpass(1, 6200.0);
drumIn(x) = x : fi.lowpass(2, 800.0);

// Stereo Doppler delay + directional amplitude modulation per rotor
hornL(x) = x : de.fdelay(256, 36.0 + hSin * 22.0 * depth) : *(1.0 + hCos * 0.42 * depth);
hornR(x) = x : de.fdelay(256, 36.0 - hSin * 22.0 * depth) : *(1.0 - hCos * 0.42 * depth);
drumL(x) = x : de.fdelay(256, 28.0 + dSin * 11.0 * depth) : *(1.0 + dCos * 0.28 * depth);
drumR(x) = x : de.fdelay(256, 28.0 - dSin * 11.0 * depth) : *(1.0 - dCos * 0.28 * depth);

hornGain = 0.5 + hornBal * 0.9;
drumGain = 1.4 - hornBal * 0.8;

rotary(x) = preDrive(x) <: (hornIn <: hornL, hornR : *(hornGain), *(hornGain)),
                           (drumIn <: drumL, drumR : *(drumGain), *(drumGain))
          : ro.interleave(2, 2) : +, + : *(0.62), *(0.62);

process = _, _ <: (*(1.0 - mix), *(1.0 - mix)), ((+ : *(0.5) : rotary) : *(mix), *(mix)) :> _, _;
