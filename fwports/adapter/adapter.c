/*
 * fwports' adapter (docs/fwports.md): what makes an original module (the Init / Process ABI of the factory's .axf
 * files, research/NOTES.md "Módulos de efeito") a block of waveod's (src/sdk/wvfx.h). The same code for every
 * converted effect: fwports/adapter/gen.py builds it once into fwports/fwports/adapter_blob.py, and the converter
 * appends that blob to each module's code with the table below pointing at the module's own Init and Process.
 *
 * The original's app calls
 *     Init(knobs, ctx)            ctx: a word with the tempo (ms per beat) for the effects fwports converts
 *     Process(io, frames, knobs, aux, &enabled, &beat_ms, extra)     extra: {FX send, FX return}
 * and keeps enabled, beat_ms and ctx in its own memory; here they live in the block's state (struct fwp_state),
 * one per instance. The module's statics stay in its own regions (ER_IRAM / ER_SRAM), which the loader gives each
 * slot a copy of. Init gets a tempo of 120 BPM: a block's init has no tempo (Process gets the real one).
 */
#include <stdint.h>

struct wvfx_io {
    float *io;
    const float *aux;
    float *send;
    const float *ret;
    const float *knobs;
    uint32_t beat_ms;
    uint16_t frames;
    uint8_t enabled;
    uint8_t pad;
};

typedef void (*orig_init_t)(const float *knobs, void *ctx);
typedef void (*orig_process_t)(float *io, uint16_t frames, const float *knobs, const float *aux,
                               const uint8_t *enabled, const uint32_t *beat_ms, float **extra);

/* the module's Init and Process: words the converter fills, with a relocation each (adapter_tab.c) */
struct fwp_tab {
    orig_init_t init;
    orig_process_t process;
};
extern const struct fwp_tab fwp_tab;

struct fwp_state {
    uint32_t ctx;
    uint32_t beat;
    float *extra[2];
    uint8_t enabled;
    uint8_t pad[3];
};

int fwp_init(void *state, void *buffer, const void *env, const float *knobs)
{
    struct fwp_state *s = state;
    (void)buffer;
    (void)env;
    s->ctx = 500;
    s->beat = 500;
    s->extra[0] = s->extra[1] = 0;
    s->enabled = 1;
    fwp_tab.init(knobs, &s->ctx);
    return 0;
}

void fwp_process(void *state, const struct wvfx_io *io)
{
    struct fwp_state *s = state;
    s->beat = io->beat_ms;
    s->enabled = io->enabled;
    s->extra[0] = io->send;
    s->extra[1] = (float *)io->ret;
    fwp_tab.process(io->io, io->frames, io->knobs, io->aux, &s->enabled, &s->beat, s->extra);
}
