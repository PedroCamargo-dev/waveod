#include "engine/capture.h"
#include "engine/audio_engine.h"
#include "dsp/fmath.h"
#include "dsp/deconv.h"
#include "dsp/minphase.h"
#include "dsp/psd.h"
#include "dsp/sweep.h"
#include "fw/bytes.h"
#include "fw/ir_fs.h"
#include "fw/ir_store.h"
#include "fw/tcap_store.h"
#include "fw/wv_store.h"
#include "platform/audio.h"
#include "platform/sdram.h"
#ifdef WAVEOD_ENABLE_LOOPER_DRUM
#include "engine/looper.h"
#endif
#include <string.h>

/* sqrt and round-to-nearest (VSQRT and VCVTR in the firmware; no library call there, as nam_block.c's) */
static inline float sqrt_f(float x)
{
#if defined(__arm__)
    float r;
    __asm__("vsqrt.f32 %0, %1" : "=t"(r) : "t"(x));
    return r;
#else
    return __builtin_sqrtf(x);
#endif
}

static inline long lrint_f(float x)
{
#if defined(__arm__)
    return (long)__builtin_rintf(x);        /* VRINTX + VCVT: to nearest, the FPSCR's default */
#else
    return lrintf(x);
#endif
}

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

/* The loopback calibration (engine/capture.h): the IR as measured, its direct sound's lag, and whether a
   calibration is available and switched on. The correction reuses the deconvolver's slabs, so only the IR and
   the quantised record of the flash write are kept here, both main-loop only. */
static float cal_ir[CAP_CAL_TAPS] SDRAM_BSS;
static uint8_t cal_valid, cal_on;
static int32_t cal_peak;
static int32_t ir_q[CAP_IR_TAPS] SDRAM_BSS;
static uint8_t cal_rec[CAP_CAL_BYTES] SDRAM_BSS;

_Static_assert(CAP_IR_TAPS * 4 == IRFS_USER_DATA, "a user IR slot is CAP_IR_TAPS int32");
_Static_assert(CAP_CAL_BYTES <= WVS_PAYLOAD_MAX, "the calibration must fit one record of its bank");
_Static_assert(sizeof(struct capture_cal) == CAP_CAL_HEADER, "struct capture_cal must keep its 20 bytes");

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
    uint8_t cal_take;                         /* this take is the loopback calibration: never corrected */
} cap;

static inline void barrier(void) { __asm__ volatile("" ::: "memory"); }

static void calibrate(struct deconv *d);        /* defined with the calibration below */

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
    cap.cal_take = 0;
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
    if (cap.cal_take) {                         /* the loopback: the calibration itself, never corrected */
        if (deconv_result(d, cal_ir, CAP_CAL_TAPS, &peak) != 0) {
            set_phase(CAP_FAIL);
            return;
        }
        cal_valid = 1;
        cal_peak = peak;
    } else {
        if (deconv_result(d, d->blk, DECONV_BLOCK, &peak) != 0) {
            set_phase(CAP_FAIL);
            return;
        }
        if (cal_on && cal_valid)
            calibrate(d);                       /* the magnitude divided by the calibration's */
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

/* ---------------------------------------------------------------- the IR slot and the loopback calibration */

/* The 24-bit two's complement value of a tap (clamped to the format). */
static int32_t q24(float v)
{
    long q = lrint_f(v * CAP_IR_SCALE);
    if (q > 0x7fffff)
        q = 0x7fffff;
    else if (q < -0x800000)
        q = -0x800000;
    return (int32_t)q;
}

static float peak_of(const float *x, int n)
{
    float p = 0.0f;
    for (int i = 0; i < n; i++) {
        float a = absf_(x[i]);
        if (a > p)
            p = a;
    }
    return p;
}

/* H(f) -> H(f) / |C(f)| on the deconvolution's own grid, keeping H's phase: the converters and the cable of the
   calibration are divided out of the capture's magnitude. The deconvolver's accumulations are consumed by
   deconv_result, so its slabs hold the raw response (blk) and three free spectra (corr, kern, spec). */
static void calibrate(struct deconv *d)
{
    float *pad = d->corr, *c = d->kern, *h = d->spec, *out = d->blk;
    memset(pad, 0, sizeof(float) * DECONV_BLOCK);
    memcpy(pad, cal_ir, sizeof cal_ir);
    rfft_forward(&d->fft, pad, c);              /* the calibration, zero-padded to the window */
    rfft_forward(&d->fft, out, h);              /* the raw response */
    float cmax = 0.0f;
    for (int k = 0; k < DECONV_BINS; k++) {
        float m = sqrt_f(c[2 * k] * c[2 * k] + c[2 * k + 1] * c[2 * k + 1]);
        if (m > cmax)
            cmax = m;
    }
    if (!(cmax > 0.0f))
        return;                                 /* a silent calibration corrects nothing */
    const float floor = cmax * 1e-3f;           /* no boost past -60 dB where the calibration has a null */
    for (int k = 0; k < DECONV_BINS; k++) {
        float m = sqrt_f(c[2 * k] * c[2 * k] + c[2 * k + 1] * c[2 * k + 1]);
        float g = 1.0f / (m > floor ? m : floor);
        h[2 * k] *= g;
        h[2 * k + 1] *= g;
    }
    rfft_inverse(&d->fft, h, out);
}

/* The bank's payload back into cal_ir: 0, or -1 when its magic, version, tap count or sample rate is not ours.
   cal_valid is set only once the whole payload has been read: a caller's success means a calibration to use. */
static int cal_decode(const uint8_t *p, uint32_t len)
{
    struct capture_cal h;
    if (!p || len < CAP_CAL_BYTES)
        return -1;
    memcpy(&h, p, sizeof h);
    if (memcmp(h.magic, CAP_CAL_MAGIC, 4) != 0 || h.version != CAP_CAL_VERSION || h.taps_log2 != 10 ||
        h.sample_rate != AUDIO_RATE || !(h.scale > 0.0f))
        return -1;
    const float k = (1.0f / CAP_IR_SCALE) * h.scale;
    for (int i = 0; i < CAP_CAL_TAPS; i++) {
        const uint8_t *q = p + CAP_CAL_HEADER + 3 * i;
        uint32_t u = (uint32_t)q[0] | (uint32_t)q[1] << 8 | (uint32_t)q[2] << 16;
        cal_ir[i] = (float)((int32_t)(u << 8) >> 8) * k;
    }
    cal_peak = h.peak;
    cal_valid = 1;                              /* loaded from the bank: as usable as a captured one */
    return 0;
}

int capture_ir_to_slot(int slot, const char *name)
{
    if (cap.phase != CAP_READY || cap.info.mode != CAP_CAB || !cap.analysis || !name || slot < 0 ||
        slot >= IR_USER_COUNT)
        return -1;
    const float *ir = cap.analysis->deconv.blk;
    int start = cap.info.peak > CAP_IR_PRE ? cap.info.peak - CAP_IR_PRE : 0;
    float peak = 0.0f;
    for (int i = 0; i < CAP_IR_TAPS; i++) {
        int k = start + i;
        float a = k < DECONV_BLOCK ? absf_(ir[k]) : 0.0f;   /* past the block: the window is zero padded */
        if (a > peak)
            peak = a;
    }
    if (peak < 1e-6f)
        return -1;                              /* a silent result is no cabinet */
    float scale = CAP_IR_PEAK / peak;
    for (int i = 0; i < CAP_IR_TAPS; i++) {
        int k = start + i;
        put32le((uint8_t *)ir_q + 4 * i, (uint32_t)q24(k < DECONV_BLOCK ? ir[k] * scale : 0.0f));
    }
    int flash = engine_flash_begin();           /* the audio plays on unless the chain reads the flash */
    int err = irfs_write(IRFS_USER, slot, name, (const uint8_t *)ir_q, sizeof ir_q);
    engine_flash_end(flash);
    return err == 0 ? 0 : -1;
}

int capture_calibrate(void)
{
    if (capture_begin(CAP_CAB, -1) != 0)
        return -1;
    cap.cal_take = 1;
    return 0;
}

int capture_cal_save(void)
{
    if (cap.phase != CAP_READY || cap.info.mode != CAP_CAB || !cap.analysis || !cap.cal_take || !cal_valid)
        return -1;                              /* only the calibration take that just finished */
    float peak = peak_of(cal_ir, CAP_CAL_TAPS);
    if (peak < 1e-6f)
        return -1;
    float norm = CAP_IR_PEAK / peak;            /* the normalising gain; the header keeps its inverse */
    struct capture_cal h;
    memset(&h, 0, sizeof h);
    memcpy(h.magic, CAP_CAL_MAGIC, 4);
    h.version = CAP_CAL_VERSION;
    h.taps_log2 = 10;
    h.sample_rate = AUDIO_RATE;
    h.peak = cal_peak;
    h.scale = 1.0f / norm;
    memcpy(cal_rec, &h, sizeof h);
    for (int i = 0; i < CAP_CAL_TAPS; i++) {
        int32_t q = q24(cal_ir[i] * norm);
        uint8_t *p = cal_rec + CAP_CAL_HEADER + 3 * i;
        p[0] = (uint8_t)q;
        p[1] = (uint8_t)((uint32_t)q >> 8);
        p[2] = (uint8_t)((uint32_t)q >> 16);
    }
    int flash = engine_flash_begin();
    int err = tcap_cal_put(cal_rec, CAP_CAL_BYTES);
    engine_flash_end(flash);
    return err == 0 ? 0 : -1;
}

int capture_apply_calibration(int on)
{
    if (!on) {
        cal_on = 0;
        return 0;
    }
    if (!cal_valid) {
        uint32_t len = 0;
        const uint8_t *p = tcap_cal_get(&len);
        if (cal_decode(p, len) != 0)
            return -1;                          /* without one, the wizard proceeds uncorrected */
    }
    cal_on = 1;
    return 0;
}
