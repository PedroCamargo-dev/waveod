declare name "Zita Studio Hall";
declare author "Fons Adriaensen / Faust Stdlib";
import("stdfaust.lib");

pred  = hslider("PreDelay[unit:ms]", 24, 0, 100, 1) : si.smoo;
rt60l = hslider("Low Decay[unit:s]", 2.8, 0.3, 12.0, 0.1);
rt60m = hslider("Mid Decay[unit:s]", 2.4, 0.3, 12.0, 0.1);
hf    = hslider("HF Damp[unit:Hz]", 5500, 1200, 14000, 100);
mix   = hslider("Mix[unit:%]", 32, 0, 100, 1) * 0.01 : si.smoo;

wet = re.zita_rev1_stereo(pred, 200.0, hf, rt60l, rt60m, 44100.0);
process = _, _ <: (*(1.0 - mix), *(1.0 - mix)), (wet : *(mix), *(mix)) :> _, _;
