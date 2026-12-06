declare name "Timmy OD";
declare author "WaveOD Clean-Room Analog Model";
import("stdfaust.lib");

// Paul Cochrane Timmy authentic non-inverting op-amp feedback topology:
// Output = dry + clipped_gain_loop -> ultra-open, glassy, hi-fi chime with zero blanket compression!
// - PRE-clipping Bass cut (keeps chords razor-tight and articulated)
// - POST-clipping Treble cut (wide-open 11.5 kHz air down to warm 1.5 kHz)
// - 3-way Clip switch: Sym (highest headroom crisp bark), Asym (sweet 2nd-harmonic bite), Comp (earlier 2-diode crunch)

gain   = hslider("[0]Gain[unit:%]",   48, 0, 100, 1) * 0.01 : si.smoo;
bass   = hslider("[1]Bass[unit:%]",   55, 0, 100, 1) * 0.01;
treble = hslider("[2]Treble[unit:%]", 72, 0, 100, 1) * 0.01;
vol    = hslider("[3]Volume[unit:%]", 62, 0, 100, 1) * 0.01 : si.smoo;
clipM  = hslider("[4]Clip[style:menu{'Sym':0;'Asym':1;'Comp':2}]", 0, 0, 2, 1);

// Pre-clipping Bass cut + subtle glassy pick-attack clarity (3.8 kHz air)
hpHz = 460.0 - bass * 380.0;
pre  = fi.dcblocker : fi.highpass(1, hpHz) : fi.highshelf(1, 2.2, 3600.0);

cm = int(clipM + 0.5);
// Non-inverting op-amp loop: clean signal always rides underneath clipped gain path!
g  = 1.2 + (gain * gain) * 26.0;
// Sharp silicon-diode knee (harder, glassier & crisper than soft tanh)
diodeSym(u)  = u / (1.0 + abs(u) * 0.85) : min(0.72) : max(-0.72);
diodeAsym(u) = ((u + 0.16) / (1.0 + abs(u + 0.16) * 0.95) - 0.138) : min(0.65) : max(-0.76);
diodeComp(u) = ma.tanh(u * 1.35) * 0.52;

loopSym(x)  = x * 0.42 + diodeSym(x * g) * 0.62;
loopAsym(x) = x * 0.36 + diodeAsym(x * g * 1.15) * 0.66;
loopComp(x) = x * 0.24 + diodeComp(x * g * 1.55) * 0.72;

core(x) = ba.selectn(3, cm, loopSym(x), loopAsym(x), loopComp(x)) : fi.dcblocker;

// Post-clipping Treble cut: wide-open hi-fi sparkle up to 11.5 kHz
lpHz = 1500.0 + (treble * treble) * 10000.0;
post = fi.lowpass(1, lpHz);

outGain = vol * vol * 2.6 + vol * 0.38;
process = _ : pre : core : post : *(outGain);
