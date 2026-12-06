declare name "JPverb Ambient";
declare author "Faust Standard Library / WaveOD";
import("stdfaust.lib");

t60   = hslider("Decay[unit:s]", 3.2, 0.2, 20.0, 0.1);
damp  = hslider("Damp[unit:%]", 35, 0, 100, 1) * 0.01 : si.smoo;
size  = hslider("Size", 1.2, 0.5, 3.0, 0.05);
early = hslider("Diffusion", 0.707, 0.1, 0.95, 0.01) : si.smoo;
mdep  = hslider("Mod Depth", 0.18, 0.0, 1.0, 0.01) : si.smoo;
mfreq = hslider("Mod Rate[unit:Hz]", 1.5, 0.1, 8.0, 0.1);
mix   = hslider("Mix[unit:%]", 38, 0, 100, 1) * 0.01 : si.smoo;

wet = re.jpverb(t60, damp, size, early, mdep, mfreq, 1.0, 1.0, 1.0, 350.0, 2400.0);
process = _, _ <: (*(1.0 - mix), *(1.0 - mix)), (wet : *(mix), *(mix)) :> _, _;
