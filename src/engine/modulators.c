#include "engine/modulators.h"
#include "platform/audio.h"
#include "platform/sdram.h"
#include "sdk/wvfx.h"
#include <string.h>

#define TWO_PI 6.28318531f

/* beats of the note divisions (model/param_format.c param_sync_divisions: 1/1 .. 1/16) */
static const float division_beats[11] = {
    4.0f, 2.0f, 3.0f, 4.0f / 3.0f, 1.0f, 1.5f, 2.0f / 3.0f, 0.5f, 0.75f, 1.0f / 3.0f, 0.25f,
};

struct mod_set {
    struct preset_mods mods;
    struct mod_route route[MOD_ROUTES];
    int n;
};

static struct {
    struct mod_set set[2];
    volatile uint8_t cur;               /* the set the interrupt reads; the main loop writes the other */
    volatile uint8_t restart;
    volatile uint8_t edges[MOD_COUNT];  /* main loop -> interrupt: the ADSR triggers (mods_key, mods_tap) */
    volatile uint8_t taps[MOD_COUNT];
    uint32_t held[MOD_COUNT];           /* main loop: the keys holding each gate (bit key, 31 = MIDI) */
    struct mod_state st[MOD_COUNT];
    float value[MOD_COUNT];
} md SDRAM_BSS;                          /* a block reads ~1 KB of it, cached */

/* cos 2 pi x, x any (error < 2e-5) */
static float cos_turns(float x)
{
    x -= (float)(int)x;
    if (x < 0.0f)
        x += 1.0f;
    float s = 1.0f;                     /* fold to [0, 0.25]: cos is even and cos(pi - a) = -cos a */
    if (x > 0.5f)
        x = 1.0f - x;
    if (x > 0.25f) {
        x = 0.5f - x;
        s = -1.0f;
    }
    float a = x * TWO_PI, a2 = a * a;
    return s * (1.0f - a2 * (0.5f - a2 * (1.0f / 24.0f - a2 * (1.0f / 720.0f - a2 * (1.0f / 40320.0f)))));
}

static float random01(uint32_t *seed)
{
    uint32_t x = *seed ? *seed : 0x9E3779B9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *seed = x;
    return (float)(x >> 8) * (1.0f / 16777216.0f);
}

/* samples of an LFO cycle or a SEQ step */
static float period(const struct preset_mod *m, uint32_t beat_ms)
{
    if (m->sync >= 1 && m->sync <= 11) {
        float ms = (float)(beat_ms & 0xffffu) * division_beats[m->sync - 1];
        return ms > 1.0f ? ms * (float)AUDIO_RATE / 1000.0f : (float)AUDIO_RATE;
    }
    float hz = wvfx_clamp(m->rate, 0.01f, 50.0f);
    return (float)AUDIO_RATE / hz;
}

void mod_reset(struct mod_state *s, const struct preset_mod *m)
{
    uint32_t seed = s->seed ? s->seed : 0x1234567u;
    uint8_t edges = s->edges, taps = s->taps;
    memset(s, 0, sizeof *s);
    s->seed = seed;
    s->edges = s->edges_seen = edges;   /* triggers from before start nothing */
    s->taps = s->taps_seen = taps;
    s->phase = m->type == MOD_LFO ? (float)(m->phase % 100) * 0.01f : 0.0f;
    s->from = random01(&s->seed);
    s->to = random01(&s->seed);
    s->since = 0x7fffffffu;
    s->pick_db = -127.0f;
}

static float lfo(struct mod_state *s, const struct preset_mod *m)
{
    float p = s->phase;
    switch (m->shape) {
    case MS_TRIANGLE: return p < 0.5f ? 2.0f * p : 2.0f - 2.0f * p;
    case MS_SQUARE:   return p < 0.5f ? 1.0f : 0.0f;
    case MS_SAW_UP:   return p;
    case MS_SAW_DOWN: return 1.0f - p;
    case MS_RANDOM:   return s->to;
    case MS_SMOOTH:   return s->from + (s->to - s->from) * (0.5f - 0.5f * cos_turns(0.5f * p));
    default:          return 0.5f - 0.5f * cos_turns(p);        /* a sine from its bottom */
    }
}

static float seq(const struct mod_state *s, const struct preset_mod *m)
{
    int n = m->steps >= 1 && m->steps <= MOD_STEPS ? m->steps : MOD_STEPS;
    int i = (int)(s->cycle % (uint32_t)n), prev = (i + n - 1) % n;
    float v = (float)(m->step[i] > 100 ? 100 : m->step[i]) * 0.01f;
    float g = (float)(m->glide > 100 ? 100 : m->glide) * 0.01f;
    if (g > 0.0f && s->phase < g && s->cycle > 0) {
        float u = (float)(m->step[prev] > 100 ? 100 : m->step[prev]) * 0.01f;
        return u + (v - u) * (s->phase / g);
    }
    return v;
}

/* ---------------------------------------------------------------- ADSR */

/* a stage's bend at x 0..1: c -100 (slow start) .. 0 (straight) .. +100 (fast start); (1 - e^-kx) / (1 - e^-k) */
float mod_bend(int c, float x)
{
    float k = (float)c * 0.05f;
    if (k > -1e-3f && k < 1e-3f)
        return x;
    const float log2e = 1.44269504f;
    return (1.0f - wvfx_exp2(-k * x * log2e)) / (1.0f - wvfx_exp2(-k * log2e));
}

static float samples(unsigned ms)
{
    float n = (float)(ms > MOD_ADSR_MS ? MOD_ADSR_MS : ms) * ((float)AUDIO_RATE / 1000.0f);
    return n < 1.0f ? 1.0f : n;
}

static void stage(struct mod_state *s, int st, float from)
{
    s->stage = (uint8_t)st;
    s->start = from;
    s->t = 0.0f;
}

static void attack(struct mod_state *s, const struct preset_mod *m, int shot)
{
    s->shot = (uint8_t)shot;
    stage(s, MST_ATTACK, m->retrig ? 0.0f : s->value);
}

static void release(struct mod_state *s)
{
    s->open = 0;
    if (s->stage != MST_IDLE && s->stage != MST_RELEASE)
        stage(s, MST_RELEASE, s->value);
}

/* a key down (or a tap: shot = 1) / up, as the modulator's trigger mode takes it */
static void trigger(struct mod_state *s, const struct preset_mod *m, int down, int tap)
{
    int trig = m->trig < MT_COUNT ? m->trig : MT_HOLD;
    if (trig == MT_LATCH) {
        if (!down)
            return;
        if (s->open)
            release(s);
        else {
            s->open = 1;
            attack(s, m, 0);
        }
    } else if (trig == MT_SHOT || trig == MT_PICK || tap) {
        if (down)
            attack(s, m, 1);
    } else if (down) {
        s->open = 1;
        attack(s, m, 0);
    } else if (s->open) {
        release(s);
    }
}

/* ---------------------------------------------------------------- picks */

static float block_peak(const float *in, int frames)
{
    float peak = 0.0f;
    for (int k = 0; in && k < 2 * frames; k++) {
        float a = in[k] < 0 ? -in[k] : in[k];
        if (a > peak)
            peak = a;
    }
    return peak;
}

/* one block of the pick detector, picks from `db` up: 1 = a pick starts in it; *peak = the block's peak */
static int pick_detect(struct mod_state *s, float db, const float *in, int frames, float *peak)
{
    float p = block_peak(in, frames), thr = wvfx_db(db);
    int pick = s->since >= (uint32_t)(PICK_GUARD_MS * AUDIO_RATE / 1000) && p >= thr && p >= PICK_RISE * s->slow;
    s->since = pick ? 0u : s->since < 0x7fffffffu - (uint32_t)frames ? s->since + (uint32_t)frames : s->since;
    float ms = p > s->slow ? 5.0f : 80.0f;
    float c = wvfx_exp2(-1442.69504f * (float)frames / (ms * (float)AUDIO_RATE));
    s->slow = p + (s->slow - p) * c;
    if (pick)
        s->pick_db = wvfx_to_db(p);
    *peak = p;
    return pick;
}

/* PICK: the value of the last pick (its loudest block in the first 8 ms), slid to in `slide` ms */
static float pick_level(struct mod_state *s, const struct preset_mod *m, const float *in, int frames)
{
    float p;
    int pick = pick_detect(s, (float)(m->soft - PICK_FLOOR_DB), in, frames, &p);
    if (pick)
        s->peak = 0.0f;
    if (s->since < (uint32_t)(PICK_WINDOW_MS * AUDIO_RATE / 1000) && p > s->peak) {
        s->peak = p;                        /* the pick's peak so far: the value rises with it */
        float db = wvfx_to_db(p), lo = (float)m->soft, hi = (float)m->hard;
        if (hi < lo + 1.0f)
            hi = lo + 1.0f;
        s->target = wvfx_clamp((db - lo) / (hi - lo), 0.0f, 1.0f);
        s->pick_db = db;
        s->start = s->value;
        s->t = 0.0f;
    }
    float len = (float)(m->slide > MOD_ADSR_MS ? MOD_ADSR_MS : m->slide) * ((float)AUDIO_RATE / 1000.0f);
    s->t += (float)frames;
    if (s->t >= len)
        s->value = s->target;
    else
        s->value = s->start + (s->target - s->start) * (s->t / len);
    return s->value;
}

static float adsr(struct mod_state *s, const struct preset_mod *m, const float *in, int frames)
{
    while (s->edges_seen != s->edges) {     /* in order: odd counts are the gate opening */
        s->edges_seen++;
        trigger(s, m, s->edges_seen & 1, 0);
    }
    if (s->taps_seen != s->taps) {
        s->taps_seen = s->taps;
        trigger(s, m, 1, 1);
    }
    float p;
    if (m->trig == MT_PICK && pick_detect(s, (float)m->thresh, in, frames, &p))
        trigger(s, m, 1, 1);                /* a pick plays it as a SHOT */
    float sus = (float)(m->sustain > 100 ? 100 : m->sustain) * 0.01f;
    float left = (float)frames;
    for (;;) {
        float len, to;
        int c;
        switch (s->stage) {
        case MST_ATTACK:                    /* the time for the way still to go: a retrigger keeps the slope */
            len = samples(m->attack) * (1.0f - s->start);
            to = 1.0f, c = m->curve[0];
            break;
        case MST_DECAY:
            len = samples(m->decay), to = sus, c = m->curve[1];
            break;
        case MST_RELEASE:
            len = samples(m->release), to = 0.0f, c = m->curve[2];
            break;
        case MST_SUSTAIN:
            s->value = sus;
            if (!s->shot)
                return sus;
            len = samples(m->hold);
            if (s->t + left < len) {
                s->t += left;
                return sus;
            }
            left -= len - s->t;
            stage(s, MST_RELEASE, sus);
            continue;
        default:
            s->value = 0.0f;
            return 0.0f;
        }
        if (len < 1.0f)
            len = 1.0f;
        if (s->t + left < len) {
            s->t += left;
            s->value = s->start + (to - s->start) * mod_bend(c, s->t / len);
            return s->value;
        }
        left -= len - s->t;
        s->value = to;
        stage(s, s->stage == MST_ATTACK ? MST_DECAY : s->stage == MST_DECAY ? MST_SUSTAIN : MST_IDLE, to);
    }
}

float mod_step(struct mod_state *s, const struct preset_mod *m, const float *in, int frames, uint32_t beat_ms)
{
    if (m->type == MOD_ADSR)
        return adsr(s, m, in, frames);
    if (m->type == MOD_PICK)
        return pick_level(s, m, in, frames);
    if (m->type == MOD_ENV) {
        float peak = block_peak(in, frames);
        float ms = peak > s->env ? (float)m->attack : (float)m->release;
        float c = ms > 0.0f ? wvfx_exp2(-1442.69504f * (float)frames / (ms * (float)AUDIO_RATE)) : 0.0f;
        s->env = peak + (s->env - peak) * c;
        float db = wvfx_to_db(s->env) + (float)m->sens;
        s->value = wvfx_clamp((db + 60.0f) / 60.0f, 0.0f, 1.0f);
        return s->value;
    }
    if (m->type == MOD_LFO)
        s->value = lfo(s, m);
    else if (m->type == MOD_SEQ)
        s->value = seq(s, m);
    else
        s->value = 0.0f;
    s->phase += (float)frames / period(m, beat_ms);
    while (s->phase >= 1.0f) {
        s->phase -= 1.0f;
        s->cycle++;
        s->from = s->to;
        s->to = random01(&s->seed);
    }
    return s->value;
}

static float curve(int c, float x)
{
    if (c == CC_SLOW)
        return x * x;
    if (c == CC_FAST)
        return 1.0f - (1.0f - x) * (1.0f - x);
    return x;
}

void mods_set(const struct preset_mods *mods, const struct mod_route *routes, int n)
{
    struct mod_set *s = &md.set[!md.cur];
    s->mods = *mods;
    s->n = n < 0 ? 0 : n > MOD_ROUTES ? MOD_ROUTES : n;
    memcpy(s->route, routes, sizeof(struct mod_route) * (unsigned)s->n);
    __asm__ volatile("" ::: "memory");
    md.cur = (uint8_t)!md.cur;
}

void mods_restart(void)
{
    for (int i = 0; i < MOD_COUNT; i++) {   /* every gate closed: the keys held go with the preset */
        md.held[i] = 0;
        if (md.edges[i] & 1)
            md.edges[i]++;
    }
    md.restart = 1;
}

void mods_key(int mod, int key, int down)
{
    if (mod < 0 || mod >= MOD_COUNT || key < 0)
        return;
    uint32_t bit = key < 31 ? 1u << key : 1u << 31, was = md.held[mod];
    md.held[mod] = down ? was | bit : was & ~bit;
    if ((was != 0) != (md.held[mod] != 0))
        md.edges[mod]++;
}

void mods_key_up(int key)
{
    for (int i = 0; i < MOD_COUNT; i++)
        mods_key(i, key, 0);
}

void mods_tap(int mod)
{
    if (mod >= 0 && mod < MOD_COUNT)
        md.taps[mod]++;
}

int mods_active(int i)
{
    return i >= 0 && i < MOD_COUNT && md.st[i].stage != MST_IDLE;
}

int mods_stage(int i)
{
    return i >= 0 && i < MOD_COUNT ? md.st[i].stage : MST_IDLE;
}

float mods_pick_db(int i)
{
    return i >= 0 && i < MOD_COUNT ? md.st[i].pick_db : -127.0f;
}

float mods_level_db(int i)
{
    return i >= 0 && i < MOD_COUNT ? wvfx_to_db(md.st[i].slow) : -127.0f;
}

float mods_value(int i)
{
    return i >= 0 && i < MOD_COUNT ? md.value[i] : 0.0f;
}

float mods_phase(int i)
{
    return i >= 0 && i < MOD_COUNT ? md.st[i].phase : 0.0f;
}

uint32_t mods_cycle(int i)
{
    return i >= 0 && i < MOD_COUNT ? md.st[i].cycle : 0u;
}

void mods_run(struct chain *c, const float *in, int frames, uint32_t beat_ms)
{
    const struct mod_set *s = &md.set[md.cur];
    for (int i = 0; i < MOD_COUNT; i++) {
        md.st[i].edges = md.edges[i];
        md.st[i].taps = md.taps[i];
    }
    if (md.restart) {
        for (int i = 0; i < MOD_COUNT; i++)
            mod_reset(&md.st[i], &s->mods.m[i]);
        md.restart = 0;
    }
    for (int i = 0; i < MOD_COUNT; i++)
        md.value[i] = s->mods.m[i].type == MOD_OFF ? 0.0f : mod_step(&md.st[i], &s->mods.m[i], in, frames, beat_ms);
    if (!c)
        return;
    for (int k = 0; k < s->n; k++) {
        const struct mod_route *r = &s->route[k];
        if (r->slot >= PRESET_SLOTS || r->knob >= PRESET_KNOBS || r->mod >= MOD_COUNT)
            continue;
        float v = r->off + (r->on - r->off) * curve(r->curve, md.value[r->mod]);
        if (r->step > 0.0f)
            v = r->min + (float)(int)((v - r->min) / r->step + 0.5f) * r->step;
        c->slot[r->slot].knobs[r->knob] = wvfx_clamp(v, r->min, r->max);
    }
}
