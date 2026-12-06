declare name "Phase 90 Script";
declare author "WaveOD Clean-Room Analog Model";
import("stdfaust.lib");

// Iconic 1974 Orange 4-Stage Analog Phaser (Script Logo / Block Logo switch):
// Warm, liquid 4-stage JFET allpass sweep — Script mode is smooth & subtle, Block adds chewy resonance!

speed = hslider("[0]Speed[unit:Hz]", 0.9, 0.1, 8.5, 0.05);
mode  = hslider("[1]Logo[style:menu{'Script 74':0;'Block Res':1}]", 0, 0, 1, 1);
depth = hslider("[2]Depth[unit:%]",  80,   0, 100, 1) * 0.01 : si.smoo;
mix   = hslider("[3]Mix[unit:%]",    52,   0, 100, 1) * 0.01 : si.smoo;

// Smooth vintage triangle-ish LFO
lfo = (os.osc(speed) + 1.0) * 0.5;
fc  = 240.0 * pow(10.5, lfo * depth);

// 1st-order bilinear allpass stage
ap1(f) = _ : (+ ~ *(-a)) <: *(a), mem :> _
with {
    t = tan(min(1.5, ma.PI * f / ma.SR));
    a = (t - 1.0) / (t + 1.0);
};

// 4 matched allpass stages + Script (low 0.16) vs Block (chewy 0.58) feedback
fb = select2(int(mode + 0.5), 0.16, 0.58);
chain4 = (+ : ap1(fc) : ap1(fc * 1.05) : ap1(fc * 0.96) : ap1(fc * 1.02)) ~ *(fb);

// Subtle vintage warm mid-body
phaser(x) = x <: *(1.0 - mix * 0.45), (chain4 : *(mix * 0.72)) :> fi.lowpass(1, 8500.0);

process = _ : phaser;
