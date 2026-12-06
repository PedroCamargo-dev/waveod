declare name "HD Studio Hall";
declare author "WaveOD Clean-Room DSP";
import("stdfaust.lib");

// High-Definition Concert Hall Stereo Reverb:
// Dense modulated stereo FDN with clean low/high contour, pre-delay, and lush zero-metallic tail.
// Note: no si.smoo on decay/frequency parameters (prevents sample-0 startup NaN).

pred  = hslider("[0]PreDelay[unit:ms]", 28, 0, 120, 1) : si.smoo;
decay = hslider("[1]Decay[unit:s]",     3.2, 0.4, 14.0, 0.1);
loDec = hslider("[2]Low Decay[unit:s]", 3.6, 0.4, 14.0, 0.1);
damp  = hslider("[3]Hi Damp[unit:Hz]",  6200, 1200, 14000, 100);
tone  = hslider("[4]Tone[unit:Hz]",     7500, 1800, 14000, 100);
mix   = hslider("[5]Mix[unit:%]",       34, 0, 100, 1) * 0.01 : si.smoo;
level = hslider("[6]Level[unit:%]",     100, 0, 150, 1) * 0.01 : si.smoo;

// Subtle stereo tail chorus modulation for authentic studio HD Hall lushness
modL = os.osc(0.55) * 10.0 + 12.0;
modR = os.osc(0.63) * 10.0 + 12.0;
tailShape = (de.fdelay(64, modL) : fi.lowpass(1, tone) : fi.highpass(1, 90.0)),
            (de.fdelay(64, modR) : fi.lowpass(1, tone) : fi.highpass(1, 90.0));

wet = re.zita_rev1_stereo(pred, 220.0, damp, loDec, decay, 44100.0) : tailShape;

process = _, _ <: (*(1.0 - mix * 0.65), *(1.0 - mix * 0.65)), (wet : *(mix * 1.15), *(mix * 1.15))
        :> *(level), *(level);
