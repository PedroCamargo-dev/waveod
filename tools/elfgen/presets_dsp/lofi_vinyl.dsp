declare name "Lo-Fi Vinyl Warp";
declare author "WaveOD Clean-Room Analog Model";
import("stdfaust.lib");

// Boutique Lo-Fi Vinyl & Tape Warble (Chase Bliss Warped Vinyl / ZVEX Lo-Fi Junky inspired):
// Organic multi-rate pitch warp (wow + flutter) + squash comp + dusty vinyl tone + gentle crackle.

warp    = hslider("[0]Warp[unit:%]",    55, 0, 100, 1) * 0.01 : si.smoo;
rate    = hslider("[1]Rate[unit:Hz]",  1.1, 0.2, 5.5, 0.1);
comp    = hslider("[2]Comp[unit:%]",    55, 0, 100, 1) * 0.01 : si.smoo;
tone    = hslider("[3]Tone[unit:%]",    45, 0, 100, 1) * 0.01;
crackle = hslider("[4]Vinyl[unit:%]",   22, 0, 100, 1) * 0.01 : si.smoo;
mix     = hslider("[5]Mix[unit:%]",     75, 0, 100, 1) * 0.01 : si.smoo;

// ZVEX-style squash compressor (pumps softly and brings up sustain)
env(x) = abs(x) : an.amp_follower_ud(0.008, 0.16);
squash(x) = x * (1.0 + comp * 2.2) / (1.0 + env(x) * (1.0 + comp * 14.0));

// Dual-rate organic vinyl wow + subtle tape flutter (non-robotic asymmetrical warp)
wowL = os.osc(rate) * 0.65 + os.osc(rate * 1.618) * 0.25 + os.osc(rate * 3.7) * 0.10;
wowR = os.osc(rate * 1.03 + 0.05) * 0.65 + os.osc(rate * 1.618 + 0.12) * 0.25 - os.osc(rate * 3.5) * 0.10;
dL = 120.0 + wowL * (warp * 95.0);
dR = 120.0 + wowR * (warp * 95.0);

// Dusty vinyl / vintage cassette bandwidth (Tone 0% = warm lofi box, 100% = open tape chorus)
hpHz = 280.0 - tone * 210.0;
lpHz = 1400.0 + (tone * tone) * 6800.0;
lofiTone = fi.highpass(1, hpHz) : fi.lowpass(2, lpHz) : ma.tanh;

// Gentle analog vinyl hiss + subtle sparse crackle pops (float32-safe thresholded impulse)
n0 = no.noise;
pop = select2(abs(n0) > 0.996, 0.0, n0 * 0.16);
dust = (n0 : fi.bandpass(1, 1800.0, 5200.0) : *(0.005))
     + (pop : fi.highpass(1, 1600.0));
vinylNoise = dust * crackle;

wetChain(x) = squash(x) : lofiTone <: (de.fdelay(512, dL) + vinylNoise), (de.fdelay(512, dR) - vinylNoise * 0.8);

process = _, _ <: (*(1.0 - mix), *(1.0 - mix)), ((+ : *(0.5) : wetChain) : *(mix), *(mix)) :> _, _;
