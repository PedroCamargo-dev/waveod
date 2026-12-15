#include "engine/capture.h"
#include "dsp/deconv.h"
#include "dsp/minphase.h"
#include "dsp/psd.h"
#include "dsp/sweep.h"
#include "platform/audio.h"
#include "platform/sdram.h"
#ifdef WAVEOD_ENABLE_LOOPER_DRUM
#include "engine/looper.h"
#endif
#include <math.h>
#include <string.h>

#define SWEEP_SECONDS  0.5f
#define SWEEP_SAMPLES  22050                  /* 0.5 s at AUDIO_RATE; precomputed in the main loop */
#define TAIL_SECONDS   0.6f
#define RETURN_RING    16384                  /* 371 ms: the ISR writes, capture_poll deconvolves */
#define DB_PER_LOG     8.685889638f           /* 20 / ln(10) */

/* The analysis lives in the looper's SDRAM buffer while that buffer is idle. Layout, in order: the PSD instance
   and its FFT tables, the minimum-phase working memory, the precomputed sweep, then the deconvolver and its
   FFT/work slabs. The return ring is separate because the interrupt writes it while the main loop owns the
   analysis blocks. */
struct capture_analysis {
    struct psd psd;
    uint32_t psd_mem[RFFT_MEM_WORDS(PSD_N)];
    uint32_t minphase_mem[MINPHASE_MEM_WORDS(PSD_BINS)];
    float sweep_samples[SWEEP_SAMPLES];
    struct deconv deconv;
    uint32_t deconv_mem[DECONV_MEM_WORDS(DECONV_BLOCK)];
};

#define PSD_BYTES       (sizeof(struct psd) + sizeof(uint32_t) * RFFT_MEM_WORDS(PSD_N))
#define MINPHASE_BYTES  (sizeof(uint32_t) * MINPHASE_MEM_WORDS(PSD_BINS))
#define SWEEP_BYTES     (sizeof(float) * SWEEP_SAMPLES)
#define DECONV_BYTES    (sizeof(struct deconv) + sizeof(uint32_t) * DECONV_MEM_WORDS(DECONV_BLOCK))
#define ANALYSIS_BYTES  (PSD_BYTES + MINPHASE_BYTES + SWEEP_BYTES + DECONV_BYTES)

_Static_assert(sizeof(struct capture_analysis) >= ANALYSIS_BYTES,
               "the capture layout must hold the PSD, minimum phase, precomputed sweep and deconvolution");

#ifdef WAVEOD_ENABLE_LOOPER_DRUM
_Static_assert(LOOPER_SAMPLES * sizeof(int16_t) >= sizeof(struct capture_analysis),
               "the looper scratch must hold the complete capture analysis");
#else
/* fw-lite has no looper, but its SDRAM area is still available. Never put this block in the OCRAM. */
_Alignas(32) static uint8_t scratch[sizeof(struct capture_analysis)] SDRAM_BSS;
_Static_assert(sizeof(scratch) >= ANALYSIS_BYTES, "the fw-lite capture scratch is too small");
#endif

static float return_ring[RETURN_RING] SDRAM_BSS;

static struct {
    volatile uint8_t phase;                   /* main loop <-> interrupt (enum capture_phase) */
    struct capture_info info;
    int source_slot;
    struct sweep sweep;
    struct capture_analysis *analysis;
    volatile uint32_t head;                   /* return ring: written by the interrupt */
    volatile uint32_t tail;                   /* read by the main loop, read by the interrupt for overflow */
    uint32_t received;
    uint32_t take_samples;
    uint32_t send_pos;
    uint8_t send_started;                     /* the first send block is out; the next return is aligned */
    uint8_t scratch_held;                     /* looper lease: held until cancel, READY/FAIL included */
} cap;

static inline void barrier(void) { __asm__ volatile("" ::: "memory"); }

static void set_phase(int phase)
{
    cap.info.phase = (uint8_t)phase;
    barrier();
    cap.phase = (uint8_t)phase;
}

static struct capture_analysis *analysis_mem(void)
{
#ifdef WAVEOD_ENABLE_LOOPER_DRUM
    unsigned bytes = 0;
    void *p = looper_scratch(&bytes);
    return p && bytes >= sizeof(struct capture_analysis) ? p : 0;
#else
    return (struct capture_analysis *)scratch;
#endif
}

static void release_analysis(void)
{
#ifdef WAVEOD_ENABLE_LOOPER_DRUM
    if (cap.scratch_held)
        looper_scratch_release();
#endif
    cap.scratch_held = 0;
    cap.analysis = 0;
}

static float absf_(float v) { return v < 0.0f ? -v : v; }

static void meter(const float *x, int frames, float *peak)
{
    float p = *peak;
    for (int i = 0; i < 2 * frames; i++) {
        float a = absf_(x[i]);
        if (a > p)
            p = a;
    }
    *peak = p;
}

int capture_begin(enum capture_mode mode, int source_slot)
{
    if (cap.phase != CAP_IDLE || mode < CAP_GUIT || mode > CAP_CAB)
        return -1;
    cap.phase = CAP_IDLE;                       /* the interrupt stays out while the scratch is initialised */
    barrier();
    memset(&cap.info, 0, sizeof cap.info);
    cap.info.mode = (uint8_t)mode;
    cap.info.peak = -1;
    cap.info.level_db = -120.0f;
    cap.source_slot = source_slot;
    cap.analysis = analysis_mem();
#ifdef WAVEOD_ENABLE_LOOPER_DRUM
    cap.scratch_held = cap.analysis != 0;
#endif
    cap.head = cap.tail = 0;
    cap.received = 0;
    cap.take_samples = 1;
    cap.send_pos = 0;
    cap.send_started = 0;
    if (!cap.analysis)
        return -1;
    if (mode == CAP_CAB) {
        sweep_init(&cap.sweep, (float)AUDIO_RATE, 20.0f, 20000.0f, SWEEP_SECONDS);
        int sweep_samples = sweep_len(&cap.sweep);
        if (sweep_samples <= 0 || sweep_samples > SWEEP_SAMPLES) {
            release_analysis();
            return -1;
        }
        cap.take_samples = (uint32_t)sweep_samples + (uint32_t)(TAIL_SECONDS * AUDIO_RATE);
        if (deconv_init(&cap.analysis->deconv, &cap.sweep, DECONV_BLOCK, cap.analysis->deconv_mem,
                        DECONV_MEM_WORDS(DECONV_BLOCK)) != 0) {
            release_analysis();
            return -1;
        }
        for (int i = 0; i < sweep_samples; i++)
            cap.analysis->sweep_samples[i] = sweep_next(&cap.sweep);  /* main loop: sinf/double stay out of the ISR */
    }
    set_phase(CAP_RUN);
    return 0;
}

void capture_stop(void)
{
    if (cap.phase != CAP_RUN)
        return;
    cap.info.progress = 100;
    set_phase(CAP_ANALYZE);
}

void capture_cancel(void)
{
    cap.phase = CAP_IDLE;                       /* stop the interrupt before touching its ring/session state */
    barrier();
    memset(&cap.info, 0, sizeof cap.info);
    cap.info.peak = -1;
    cap.info.level_db = -120.0f;
    cap.source_slot = -1;
    release_analysis();
    cap.tail = cap.head;
    cap.received = 0;
}

void capture_poll(void)
{
    if (cap.info.mode == CAP_CAB && cap.analysis &&
        (cap.phase == CAP_RUN || cap.phase == CAP_ANALYZE)) {
        for (;;) {
            uint32_t head = cap.head;
            uint32_t at = cap.tail & (RETURN_RING - 1);
            uint32_t n = head - cap.tail;
            if (!n)
                break;
            if (n > RETURN_RING - at)
                n = RETURN_RING - at;
            deconv_push(&cap.analysis->deconv, return_ring + at, (int)n);
            cap.tail += n;
        }
    }
    if (cap.phase != CAP_ANALYZE)
        return;
    if (cap.info.mode != CAP_CAB) {             /* the EQ-match analyses arrive with Tasks 12/13 */
        set_phase(CAP_READY);
        return;
    }
    struct deconv *d = &cap.analysis->deconv;
    int peak = -1;
    if (deconv_result(d, d->blk, DECONV_BLOCK, &peak) != 0) {
        set_phase(CAP_FAIL);
        return;
    }
    cap.info.peak = peak;
    float a = absf_(d->blk[peak]);
    cap.info.level_db = a > 1e-6f ? DB_PER_LOG * logf(a) : -120.0f;
    cap.info.progress = 100;
    set_phase(CAP_READY);
}

void capture_get(struct capture_info *out)
{
    if (!out)
        return;
    *out = cap.info;
    out->phase = cap.phase;
}

int capture_result_fir(float *taps, int n, float *level_db)
{
    return -1;                                  /* CAP_GUIT/STOMP/AMP: Tasks 12/13, not a fabricated filter */
}

int capture_result_ir(float *ir, int n, int *peak)
{
    if (!ir || n < 1 || n > DECONV_BLOCK || cap.phase != CAP_READY || cap.info.mode != CAP_CAB || !cap.analysis)
        return -1;
    memcpy(ir, cap.analysis->deconv.blk, sizeof(float) * (unsigned)n);
    if (peak)
        *peak = cap.info.peak;
    return 0;
}

/* ---------------------------------------------------------------- audio interrupt */

void capture_audio_input(const float *guitar, int frames)
{
    if (cap.phase != CAP_RUN)
        return;
    meter(guitar, frames, &cap.info.in_peak);
}

void capture_audio_slot(int slot, const float *io, int frames)
{
    if (cap.phase != CAP_RUN || slot != cap.source_slot)
        return;
    meter(io, frames, &cap.info.in_peak);
}

void capture_audio_return(const float *ret, int frames)
{
    if (cap.phase != CAP_RUN)
        return;
    if (cap.info.mode == CAP_CAB && !cap.send_started)
        return;                                 /* this return predates the first sweep block later in engine_audio */
    float peak = cap.info.ret_peak;
    for (int i = 0; i < 2 * frames; i++) {
        float a = absf_(ret[i]);
        if (a > peak)
            peak = a;
    }
    cap.info.ret_peak = peak;
    if (peak >= 1.0f) {
        cap.info.clipped = 1;
        set_phase(CAP_FAIL);
        return;
    }
    if (cap.info.mode != CAP_CAB)
        return;
    if (cap.head - cap.tail + (uint32_t)frames > RETURN_RING) {
        set_phase(CAP_FAIL);                    /* never overwrite a sample the main loop has not deconvolved */
        return;
    }
    uint32_t h = cap.head;
    for (int f = 0; f < frames; f++) {
        return_ring[h & (RETURN_RING - 1)] = 0.5f * (ret[2 * f] + ret[2 * f + 1]);
        h++;
    }
    cap.head = h;
    cap.received += (uint32_t)frames;
    uint32_t progress = cap.received * 100u / cap.take_samples;
    cap.info.progress = (uint8_t)(progress > 100u ? 100u : progress);
    if (cap.received >= cap.take_samples)
        set_phase(CAP_ANALYZE);                 /* the whole sweep and 0.6 s of its response are in the ring */
}

int capture_sweep(float *out, int frames)
{
    if (cap.phase != CAP_RUN || cap.info.mode != CAP_CAB)
        return 0;
    uint32_t pos = cap.send_pos;
    for (int f = 0; f < frames; f++, pos++) {
        float v = pos < (uint32_t)cap.sweep.len ? cap.analysis->sweep_samples[pos] : 0.0f;
        out[2 * f] = out[2 * f + 1] = v;        /* only a copy during the sweep, then zeros through the post-roll */
    }
    cap.send_pos = pos;
    cap.send_started = 1;                       /* the return read at the next block's start belongs to this send */
    return 1;
}

int capture_owns_output(void)
{
    return cap.phase == CAP_RUN || cap.phase == CAP_ANALYZE;
}
