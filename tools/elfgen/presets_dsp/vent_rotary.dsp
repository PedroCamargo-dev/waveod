declare name "Vent Rotary 122";
declare author "WaveOD Clean-Room Analog Model";
import("stdfaust.lib");

// Boutique Dual-Rotor 122 Rotary Cabinet (Neo Ventilator / Strymon Lex inspired):
// - 3-state Speed switch: Slow (Chorale), Fast (Tremolo), Brake (Stop) — assignable to footswitch!
// - Adjustable Fast Rate, Mechanical Acceleration ramp, Tube Drive, Mic Distance, and Horn Balance.

mode     = hslider("[0]Speed[style:menu{'Slow':0;'Fast':1;'Brake':2}]", 0, 0, 2, 1);
fastRate = hslider("[1]Fast Hz[unit:Hz]", 6.4, 4.2, 8.8, 0.1);
accel    = hslider("[2]Accel[unit:%]",    55,  10, 100, 1) * 0.01;
drive    = hslider("[3]Drive[unit:%]",    32,   0, 100, 1) * 0.01 : si.smoo;
dist     = hslider("[4]Distance[unit:%]", 45,   0, 100, 1) * 0.01 : si.smoo;
hornLvl  = hslider("[5]Horn[unit:%]",     55,   0, 100, 1) * 0.01 : si.smoo;
mix      = hslider("[6]Mix[unit:%]",     100,   0, 100, 1) * 0.01 : si.smoo;

// Target frequencies for Slow / Fast / Brake
m = int(mode + 0.5);
tHorn = select2(m == 2, select2(m == 1, 0.72, fastRate), 0.0);
tDrum = select2(m == 2, select2(m == 1, fastRate * 0.86, 0.62), 0.0);

// Mechanical rotor inertia (Accel scales ramp speed: 100% = snappy, 10% = heavy vintage coast)
hTau = 0.35 + (1.0 - accel) * 1.4;
dTau = 0.90 + (1.0 - accel) * 2.6;
hornHz = tHorn : si.smooth(ba.tau2pole(hTau));
drumHz = tDrum : si.smooth(ba.tau2pole(dTau));

// Quadrature LFOs (phase-continuous even down to 0 Hz Brake!)
hSin = os.oscsin(hornHz);
hCos = os.osccos(hornHz);
dSin = os.oscsin(drumHz);
dCos = os.osccos(drumHz);

// Warm 122 tube preamp + classic wooden rotary cabinet voicing
tubePre(x) = ma.tanh(x * (1.2 + drive * 8.0)) * (0.82 / (1.0 + drive * 0.25))
           : fi.lowpass(1, 5600.0);

// 800 Hz crossover
hornIn(x) = x : fi.highpass(2, 800.0) : fi.peak_eq_cq(2.5, 2200.0, 0.9);
drumIn(x) = x : fi.lowpass(2, 800.0)  : fi.lowshelf(1, 2.0, 140.0);

// Mic Distance controls stereo intensity & Doppler depth (0% = close mic huge swirl, 100% = room smooth)
dop = 1.0 - dist * 0.55;
am  = 0.52 - dist * 0.26;
hL(x) = x : de.fdelay(256, 40.0 + hSin * 26.0 * dop) : *(1.0 + hCos * am);
hR(x) = x : de.fdelay(256, 40.0 - hSin * 26.0 * dop) : *(1.0 - hCos * am);
dL(x) = x : de.fdelay(256, 30.0 + dSin * 13.0 * dop) : *(1.0 + dCos * (am * 0.65));
dR(x) = x : de.fdelay(256, 30.0 - dSin * 13.0 * dop) : *(1.0 - dCos * (am * 0.65));

hg = 0.45 + hornLvl * 0.95;
dg = 1.35 - hornLvl * 0.70;

cab(x) = tubePre(x) <: (hornIn <: hL, hR : *(hg), *(hg)),
                       (drumIn <: dL, dR : *(dg), *(dg))
       : ro.interleave(2, 2) : +, + : *(0.60), *(0.60);

// Stereo width blend as Distance increases
wBlend(l, r) = (l * (1.0 - dist * 0.25) + r * (dist * 0.25)),
               (r * (1.0 - dist * 0.25) + l * (dist * 0.25));

process = _, _ <: (*(1.0 - mix), *(1.0 - mix)), ((+ : *(0.5) : cab : wBlend) : *(mix), *(mix)) :> _, _;
