# Tuner: down to 25 Hz

The tuner reads one note from 25 Hz up, so a bass's low E (41.2 Hz), a five-string's low B (30.9 Hz) and a
four-string tuned down to A (27.5 Hz) show like any guitar string. There is no setting for the low notes: the fork's
three views work as before (Settings › Tuner › `Tuner view`: `Needle`, `Strobe` or `Poly`). `Poly` is made for a
guitar's open strings, and a bass string's partials can land on them and light them now and then: to tune a bass, set
`Tuner view` to `Needle` or `Strobe`.

## Why it stopped at 52 Hz

The tuner runs YIN (`src/dsp/pitch.c`) in the main loop on the guitar input decimated to 22.05 kHz, over the newest
1024 samples (46 ms), every 256 new samples (11.6 ms). The longest period it looks for is 424 samples, 52 Hz. A
41.2 Hz note has a period of 535 samples: outside the search, YIN only finds a shallow dip at the second partial
(82 Hz) with a clarity near 0.3, under the 0.8 the tuner asks for, so nothing was shown. The input filter and the 2:1
decimation pass the low end unchanged; the limit was only the analysis.

YIN needs the window to hold the integration window plus the longest period, and the integration window should be
about one period or more. For 25 Hz (882 samples at 22.05 kHz) that is about 1765 samples, twice the buffer and four
times the work per estimate at the same rate.

## What the tuner does

- That analysis stays as it was (the short one): 46 ms at 22.05 kHz, 52 Hz to 1.1 kHz.
- The input is also halved again to 11.025 kHz in `model/tuner.c` (the polytune pyramid's half-band,
  `dsp/halfband.h`) into a buffer of 1024 samples (93 ms). The long analysis (`pitch_detect_cfg`) runs there every
  estimate, on the newest 890 samples (81 ms): integration window 448, periods 14..441 samples, 788 Hz down to 25 Hz.
  It stays off the high notes, where 11.025 kHz costs precision.
- The reading is the short analysis whenever it is clear and at 54 Hz or more, as before, except when the long one
  is clear under 54 Hz and the short one found its octave above (a low note with a weak fundamental: the short one
  reads the second partial). Otherwise it is the long one. Under 54 Hz the short one is not trusted: a lower note's
  dip runs into the end of its search and reads a few cents to a semitone high.

So every note from 54 Hz up reads exactly as before, and the fork's `Needle` / `Strobe` read the one note as before
(`Poly` is the six strings; there is no `tuner_mono` switch: the view does that job). The engine and the audio
interrupt do not change.

## Cost

Per estimate the short analysis is about 425 × 512 = 218k multiply-adds, the long one 442 × 448 = 198k: about
twice the work of before, in the main loop while the tuner is open, not in the audio interrupt. Memory: 4 KB more of
SDRAM for the 11.025 kHz buffer.

## Response

The unit test (`tests/test_tuner.c`, test_low) plays plucked strings from A0 (27.5 Hz) to B5 (988 Hz) through the
tuner in the one-note view (`TUNER_NEEDLE`), and measures when the note first shows after the onset: notes under 52 Hz 75 to
86 ms, every note from 52 Hz up 51 ms, the same as the short analysis alone on those notes. A note that low needs
about two periods of signal to be measured (80 ms at 25 Hz), so that wait cannot be much shorter; the needle still
moves every 11.6 ms once the note shows. Accuracy over the test's notes, detuned ±20 cents and with a fundamental at
a quarter of its partials on the low ones: under 0.5 cent, always the right octave. The test's strings
never lit the six-string columns (`Poly`), but a real bass's partials can (above).
