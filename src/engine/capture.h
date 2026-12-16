/* Tone-capture sessions. The audio hooks run in the converter interrupt; capture_poll does the analysis in the main
   loop. Audio blocks are interleaved stereo, as in the audio engine. */
#pragma once

#include <stdint.h>

enum capture_mode { CAP_GUIT, CAP_STOMP, CAP_AMP, CAP_CAB };
enum capture_phase { CAP_IDLE, CAP_RUN, CAP_ANALYZE, CAP_READY, CAP_FAIL };

struct capture_info {
    uint8_t phase;                  /* enum capture_phase */
    uint8_t mode;                   /* enum capture_mode */
    uint8_t progress;               /* 0..100, the sweep and its post-roll included */
    uint8_t clipped;                /* the return reached full scale: the take was refused */
    float in_peak, ret_peak;        /* linear peaks since the take began */
    int peak;                       /* the direct sound's lag in the finished IR */
    float level_db;                 /* the CAB IR's peak level, dBFS; the EQ modes' trim (10 log10 of the power ratio) */
    float coherence;                /* the EQ modes' magnitude-shape proxy, 0..1 (a diagnostic) */
    float xcoherence;               /* the EQ modes' real coherence, 0..1: the Stomp/Amp take's gate */
    float max_boost_db, max_cut_db; /* the EQ modes' correction's extremes, dB (the TCAP header's diagnostics) */
};

int capture_begin(enum capture_mode mode, int source_slot);
void capture_stop(void);
void capture_cancel(void);
void capture_poll(void);
void capture_get(struct capture_info *out);

/* A finished capture. The EQ-match FIR belongs to the guitar/stomp/amp modes: `capture_result_fir` returns its first
   `n` (<= 512) taps as the TCAP record keeps them, the int16 values at the 2^-15 scale (a 0.99 peak is 32440) as
   floats, so `(int16_t)lrintf(tap * 32768)` round-trips; `level_db` is the measured level trim, 10 log10 of the
   target's power over the source's (30 Hz-18 kHz), the design's default for the LEVEL knob. The correction's shape
   is in the taps only: minphase_fir normalises their peak. The CAB result is its impulse response, up to
   DECONV_BLOCK samples. Both return 0 on success and -1 when that result is unavailable (not the mode's, not
   finished, a failed take). The Guitar mode's second take (the target) is F3: a CAP_GUIT session measures only the
   input, so its analysis fails rather than fabricating a clone.

   The Stomp/Amp take (engine/capture.c, dsp/psd.h): the interrupt copies the source slot's output and the FX return
   as a pair; the main loop accumulates their two PSDs and the cross-spectrum T conj(S), and a finished take must
   pass the real magnitude coherence's gate (dsp/eqmatch.h's eqmatch_xcoherence, EQMATCH_COHERENCE_MIN over
   100 Hz-8 kHz) and have a source that is not silent (30 Hz-8 kHz). A take that fails either is CAP_FAIL and has no
   FIR: "play again". `capture_info.coherence` keeps the shape proxy as a diagnostic; `capture_info.xcoherence` is
   the gate's value. */
int capture_result_fir(float *taps, int n, float *level_db);
int capture_result_ir(float *ir, int n, int *peak);

/* The EQ modes' correction curve, |H(f)| in dB: `n` (<= CAP_CURVE_POINTS) values log-spaced from 30 Hz to 18 kHz,
   the curve dsp/eqmatch.h's eqmatch_curve measured and minphase turned into the taps — what the Result page draws
   (a band of +-24 dB). It carries the shape only: the level trim is `level_db`, separate. 0, or -1 when there is no
   finished EQ take. */
#define CAP_CURVE_POINTS 113                /* the Result page's columns */
int capture_result_curve(float *db, int n);

/* --- the CAB result in a user IR slot (F1) --- */

#define CAP_IR_TAPS     1024                /* the user IR's samples (ir_fs.h IRFS_USER_DATA is 4 bytes each) */
#define CAP_IR_PEAK     0.95f               /* the stored IR's peak, the original's headroom */
#define CAP_IR_SCALE    8388608.0f          /* 24-bit values, 2^23 */
#define CAP_IR_PRE      8                   /* the saved window starts this many taps before the direct sound */

/* Store the ready CAB result in user IR slot (0..IR_USER_COUNT-1): the 1024 taps from max(peak - CAP_IR_PRE, 0),
   zero-padded past the deconvolution's block, normalised to a 0.95 peak and quantised to 24 bits (scale 2^-23).
   The transport lag is therefore not in the slot (its direct sound is at tap CAP_IR_PRE, or earlier when the peak
   was closer than CAP_IR_PRE). The flash is written with the audio suspended (engine_flash_begin); the caller then
   refreshes the catalog, as the editor's store does (rig_rebuild). 0, or -1 outside CAP_READY / CAP_CAB, for a bad
   slot or name, a silent result, or a flash failure. */
int capture_ir_to_slot(int slot, const char *name);

/* The loopback calibration (cable SEND -> RETURN): capture_calibrate begins that take as any other CAB session;
   when it is CAP_READY, capture_cal_save stores its IR in the tone capture bank (fw/tcap_store.h, type 1, key 0).
   capture_cal_save works only on that finished calibration take (CAP_READY, CAP_CAB), not on a later capture or an
   idle session. capture_apply_calibration(on) divides the next captures' magnitude by it (the measured phase
   stays): the CAB deconvolution by |C(f)| on its grid, the Stomp/Amp target PSD by |C(f)|^2 on the PSD's own bins
   (the calibration's 1024 taps zero-padded to the 2048-point window, so the two grids coincide). Without a
   calibration the captures go uncorrected. apply returns -1 when switching on and there is none in RAM or bank. */
int capture_calibrate(void);
int capture_cal_save(void);
int capture_apply_calibration(int on);

/* The calibration's payload in the bank: this 20-byte header, then 1024 taps of 3 bytes, little-endian, two's
   complement, value = the tap x 2^23 x 0.95 / peak; decode as (value x 2^-23) x scale. 3092 bytes in all, well
   under WVS_PAYLOAD_MAX (4048). All fields little-endian. */
#define CAP_CAL_MAGIC      "TCAL"
#define CAP_CAL_VERSION    1
#define CAP_CAL_TAPS       1024
#define CAP_CAL_HEADER     20u
#define CAP_CAL_BYTES      (CAP_CAL_HEADER + 3u * CAP_CAL_TAPS)

struct __attribute__((packed)) capture_cal {
    char magic[4];                      /* "TCAL" */
    uint8_t version;                    /* CAP_CAL_VERSION */
    uint8_t taps_log2;                  /* 10 */
    uint8_t reserved[2];
    uint32_t sample_rate;               /* AUDIO_RATE at the capture */
    int32_t peak;                       /* the direct sound's lag in the calibration IR */
    float scale;                        /* the gain of the normalised taps: tap = value x 2^-23 x scale */
};

/* --- audio interrupt: no allocation, flash access or analysis here --- */
void capture_audio_input(const float *guitar, int frames);
void capture_audio_slot(int slot, const float *io, int frames);
void capture_audio_return(const float *ret, int frames);
int capture_sweep(float *out, int frames);      /* fills the send; 1 = the CAB capture owns it */
int capture_owns_output(void);                  /* the main outputs are muted while a take/analysis runs */
