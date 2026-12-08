declare name "Sonic Exciter";
declare author "WaveOD Clean-Room Analog Model";
import("stdfaust.lib");

// BBE Sonic Maximizer / Aphex Aural Exciter — Calibrated for Electric Guitar & Cabs:
// - Lo Contour (0..100%): bold +0..+12 dB tight 95 Hz cabinet thump + -0..-4.5 dB anti-mud 320 Hz cleanup
// - Process (0..100%): real upper-harmonic synthesizer + +0..+11 dB silky air/presence shelf at Tune Hz
//   (lifts the "blanket" right off dark amps, cabs, and NAM profiles!)
// - Tune (1000..5500 Hz): sets exciter focus & air shelf crossover frequency
// - Mix (0..100%): dry/wet blend (default 100% for full immediate impact)
// - Level (-12..+12 dB): calibrated output trim / solo boost

loCont = hslider("[0]Lo Contour[unit:%]", 58,   0,  100,   1) * 0.01;
proc   = hslider("[1]Process[unit:%]",    62,   0,  100,   1) * 0.01;
tuneHz = hslider("[2]Tune[unit:Hz]",    2400, 1000, 5500, 100);
mix    = hslider("[3]Mix[unit:%]",       100,   0,  100,   1) * 0.01 : si.smoo;
lvlDb  = hslider("[4]Level[unit:dB]",    0.0, -12.0, 12.0, 0.5) : si.smoo;

outLin = ba.db2linear(lvlDb);

excCh(x) = (x * (1.0 - mix) + wet * mix) * outLin
with {
    // 1. Lo Contour: bold tight 95 Hz cabinet punch + 320 Hz mud cleanup (instant 3D clarity!)
    loShaped = x : fi.peak_eq_cq(loCont * 12.0, 95.0, 0.80)
                 : fi.peak_eq_cq(0.0 - loCont * 4.5, 320.0, 0.85);

    // 2. Real Harmonic Exciter: extracts guitar midrange energy right below Tune and synthesizes
    //    brand-new 2nd & 3rd upper harmonics (sparkling air even after a dark guitar speaker cab!)
    excIn   = x : fi.highpass(2, tuneHz * 0.45) : fi.lowpass(1, tuneHz * 2.2);
    // Asymmetrical soft+full-wave harmonic generator (rich 2nd harmonic warmth + crisp sheen)
    harmGen = (ma.tanh(excIn * (3.5 + proc * 9.0) + 0.14) - 0.139) + abs(excIn) * 0.55;
    hiExc   = harmGen : fi.dcblocker : fi.highpass(2, tuneHz * 0.95) : fi.lowpass(1, 9500.0) : *(proc * 0.32);

    // 3. Process Presence/Air Shelf: +0 to +8.5 dB silky studio lift at Tune Hz
    wet     = (loShaped + hiExc)
            : fi.highshelf(1, proc * 8.5, tuneHz)
            : fi.dcblocker
            : ma.tanh : *(1.02);
};

process = _, _ : excCh, excCh;
