declare name "Nobels ODR-1X";
declare author "WaveOD Clean-Room Analog Model";
import("stdfaust.lib");

// Authentic Nashville Fat Natural Overdrive (Nobels ODR-1X topology):
// Distinctly thick, creamy, compressed low-mid warmth & smooth singing sustain!
// - Variable pre-clip Bass Cut (45 Hz huge classic ODR-1 -> 300 Hz tight humbucker)
// - Two-stage cascading op-amp + soft-diode saturation (creamy sustain, zero harsh fizz)
// - Signature active Spectrum control: boosts 210 Hz body + 2.9 kHz chime with a classic ~750 Hz Nashville scoop

drive    = hslider("[0]Drive[unit:%]",    52, 0, 100, 1) * 0.01 : si.smoo;
spectrum = hslider("[1]Spectrum[unit:%]", 55, 0, 100, 1) * 0.01;
level    = hslider("[2]Level[unit:%]",    60, 0, 100, 1) * 0.01 : si.smoo;
bassCut  = hslider("[3]Bass Cut[unit:%]", 20, 0, 100, 1) * 0.01;
hiGain   = hslider("[4]Gain Mode[style:menu{'Normal':0;'High':1}]", 0, 0, 1, 1);

// Classic thick ODR-1 pre-stage: rich 210 Hz low-mid push + warm 5.5 kHz pre-filter
hpHz = 45.0 + bassCut * 255.0;
preStage = fi.dcblocker
         : fi.highpass(1, hpHz)
         : fi.peak_eq_cq(3.4, 210.0, 0.70)
         : fi.peak_eq_cq(-2.2, 760.0, 0.85)
         : fi.lowpass(1, 5600.0);

// Creamy two-stage cascading op-amp + diode compression (thick singing Nashville sustain!)
boostMul = 1.0 + hiGain * 1.45;
g1 = (3.5 + (drive * drive) * 42.0) * boostMul;
stage1(x) = ma.tanh(x * g1 * 0.65 + 0.07) - 0.068;
stage2(x) = ma.tanh(x * (1.85 + drive * 1.4)) * 0.68;

clipStage(x) = x : stage1 : fi.dcblocker : fi.lowpass(1, 4800.0) : stage2;

// Signature active Spectrum: simultaneous chunky low-mid girth + upper-mid chime + classic 750 Hz scoop
specAmt = (spectrum - 0.5) * 2.0; // -1.0 .. +1.0
specEQ  = fi.peak_eq_cq(specAmt * 4.5, 220.0, 0.70)
        : fi.peak_eq_cq(0.0 - abs(specAmt) * 2.0 - 0.8, 750.0, 0.90)
        : fi.highshelf(1, specAmt * 6.5, 2800.0)
        : fi.lowpass(1, 5200.0);

outGain = level * level * 2.4 + level * 0.36;
process = _ : preStage : clipStage : specEQ : *(outGain);
