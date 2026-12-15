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
    float level_db;                 /* the finished IR's peak level, dBFS */
};

int capture_begin(enum capture_mode mode, int source_slot);
void capture_stop(void);
void capture_cancel(void);
void capture_poll(void);
void capture_get(struct capture_info *out);

/* A finished capture. The EQ-match FIR belongs to the guitar/stomp/amp modes; the CAB result is its impulse
   response, up to DECONV_BLOCK samples. Both return 0 on success and -1 when that result is unavailable. */
int capture_result_fir(float *taps, int n, float *level_db);
int capture_result_ir(float *ir, int n, int *peak);

/* --- audio interrupt: no allocation, flash access or analysis here --- */
void capture_audio_input(const float *guitar, int frames);
void capture_audio_slot(int slot, const float *io, int frames);
void capture_audio_return(const float *ret, int frames);
int capture_sweep(float *out, int frames);      /* fills the send; 1 = the CAB capture owns it */
int capture_owns_output(void);                  /* the main outputs are muted while a take/analysis runs */
