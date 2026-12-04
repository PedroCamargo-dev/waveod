declare name "Gold Centaur";
declare author "WaveOD Clean-Room Analog Model";
import("stdfaust.lib");

// Transparent golden overdrive inspired by the classic dual-gang clean/dirty boost topology:
// As Gain rises, the clean high-headroom path smoothly yields to the focused 1 kHz germanium clipping path.

gain   = hslider("[0]Gain[unit:%]",   45, 0, 100, 1) * 0.01 : si.smoo;
treble = hslider("[1]Treble[unit:%]", 55, 0, 100, 1) * 0.01;
output = hslider("[2]Output[unit:%]", 60, 0, 100, 1) * 0.01 : si.smoo;

// Clean path: crystal clear buffered boost that tapers off as Gain rises
cleanMix = 1.0 - gain * 0.72;
cleanPath(x) = x : fi.dcblocker : fi.lowpass(1, 9500.0) : *(cleanMix * 1.15);

// Dirty path: classic ~400 Hz pre-cut + 1.05 kHz nasal-free mid bloom + warm germanium diode soft/hard knee
germClip(u) = ma.tanh(u * 0.85 + 0.06) * 0.62 + (u / (1.0 + 1.6 * abs(u))) * 0.38 - 0.05;
dirtyDrive = 3.5 + (gain * gain) * 52.0;
dirtyMix   = 0.12 + gain * 0.92;
dirtyPath(x) = x : fi.dcblocker
             : fi.highpass(1, 380.0)
             : fi.peak_eq_cq(5.5, 1050.0, 0.85)
             : *(dirtyDrive) : germClip : fi.dcblocker
             : fi.lowpass(1, 5800.0)
             : *(dirtyMix * 0.65);

// Active Treble shelving control (centered at 50% = flat, +-9 dB around 2.8 kHz)
trebDb = (treble - 0.5) * 16.0;
outGain = output * output * 2.8 + output * 0.35;

process = _ <: cleanPath, dirtyPath :> fi.highshelf(1, trebDb, 2800.0) : fi.lowpass(1, 7800.0) : *(outGain);
