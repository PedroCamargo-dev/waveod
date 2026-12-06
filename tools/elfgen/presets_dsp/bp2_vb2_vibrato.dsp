declare name "VB-2 Vibrato";
declare author "WaveOD Clean-Room Analog Model";
import("stdfaust.lib");

// Boss VB-2W / Diamond Vibrato inspired 100% Pure Analog Pitch Vibrato:
// - True BBD pitch modulation (NO dry blend phase-cancellation — pure dreamy pitch sway!)
// - Authentic Rise Time control: clean pick attack, then vibrato depth blooms organically into sustained notes!
// - Standard (vintage warm BBD) vs Custom (hi-fi lush stereo shimmer) voicing

rate   = hslider("[0]Rate[unit:Hz]",    4.2, 0.4, 11.0, 0.1);
depth  = hslider("[1]Depth[unit:%]",    58,  0,  100,   1) * 0.01 : si.smoo;
rise   = hslider("[2]Rise[unit:ms]",   240,  0, 1200,  10);
mode   = hslider("[3]Mode[style:menu{'Standard':0;'Custom':1}]", 0, 0, 1, 1);

m = int(mode + 0.5);
// Rise envelope: detects new chord/note strum and smoothly ramps vibrato depth up!
riseSec = max(0.005, rise * 0.001);

// 100% wet BBD delay pitch warble (centered at 6 ms so pitch swings symmetrically up & down)
vibCh(phOff, x) = x : pre : de.fdelay(2048, delSamp) : post
with {
    // Fast attack tracks strum, smooth rise ramps vibrato depth up during sustain
    env    = abs(x) : an.amp_follower_ud(0.004, 0.18);
    // When rise == 0 -> instant full depth; otherwise blooms up after attack
    active = min(1.0, env * 14.0) : si.smooth(ba.tau2pole(riseSec));
    dEff   = select2(rise < 5.0, depth * active, depth);
    lfo    = os.oscp(rate, phOff);
    // Max swing ~4.5 ms -> musical pitch vibrato (+/- 15 to 80 cents depending on rate & depth)
    delSamp = (6.0 + lfo * dEff * 3.8) * 0.001 * ma.SR;
    pre     = fi.dcblocker : fi.lowpass(1, select2(m, 5600.0, 10500.0));
    post    = fi.peak_eq_cq(select2(m, 1.8, 0.5), 800.0, 0.9);
};

// Slight stereo phase offset in Custom mode, mono-coherent in Standard mode
process = _, _ : vibCh(0.0), vibCh(select2(m, 0.0, 0.55));
