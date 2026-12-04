declare name "Greyhole Space";
declare author "Faust Standard Library / WaveOD";
import("stdfaust.lib");

dt    = hslider("Delay[unit:s]", 0.28, 0.05, 1.5, 0.01);
damp  = hslider("Damp[unit:%]", 25, 0, 95, 1) * 0.01 : si.smoo;
size  = hslider("Size", 1.4, 0.5, 3.0, 0.05);
diff  = hslider("Diffusion", 0.75, 0.1, 0.95, 0.01) : si.smoo;
fb    = hslider("Feedback[unit:%]", 55, 0, 95, 1) * 0.01 : si.smoo;
mdep  = hslider("Mod Depth", 0.2, 0.0, 1.0, 0.01) : si.smoo;
mfreq = hslider("Mod Rate[unit:Hz]", 1.2, 0.1, 6.0, 0.1);
mix   = hslider("Mix[unit:%]", 40, 0, 100, 1) * 0.01 : si.smoo;

wet = re.greyhole(dt, damp, size, diff, fb, mdep, mfreq);
process = _, _ <: (*(1.0 - mix), *(1.0 - mix)), (wet : *(mix), *(mix)) :> _, _;
