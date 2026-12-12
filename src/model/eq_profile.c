#include "model/eq_profile.h"
#include "engine/audio_engine.h"
#include "fw/bytes.h"
#include "fw/wv_store.h"
#include "model/globals.h"
#include <string.h>
#include "platform/sdram_code.h"           /* main-loop code: SDRAM, not ITCM */

#define VERSION   1
#define AT_NAME   3
#define AT_EQ     (AT_NAME + EQ_PROFILE_NAME + 1)
#define REC_BYTES (AT_EQ + 4 * EQ_PARAMS)

static struct globals *glob;
static struct settings *set;
static uint32_t generation;

struct profile {
    uint8_t on;
    char name[EQ_PROFILE_NAME + 1];
    float eq[EQ_PARAMS];
};

/* "EQ n", n = i + 1 */
static void default_name(int i, char *out)
{
    memcpy(out, "EQ ", 3);
    int n = i + 1, at = 3;
    if (n >= 10)
        out[at++] = (char)('0' + n / 10);
    out[at++] = (char)('0' + n % 10);
    out[at] = 0;
}

/* profile i as stored; 0, or -1 with the factory one in out */
static int load(int i, struct profile *out)
{
    unsigned len = 0;
    const uint8_t *b = wvs_get(WVS_MAP, WVS_EQ_PROFILES + i, &len);
    memset(out, 0, sizeof *out);
    if (b && len >= REC_BYTES && b[0] == VERSION) {
        out->on = b[1] != 0;
        unsigned n = b[2] <= EQ_PROFILE_NAME ? b[2] : EQ_PROFILE_NAME;
        memcpy(out->name, b + AT_NAME, n);
        for (int k = 0; k < EQ_PARAMS; k++) {
            const struct eq_param_range *r = &eq_param_ranges[k];
            float v = rdf32(b + AT_EQ + 4 * k);
            out->eq[k] = !(v == v) ? r->def : v < r->min ? r->min : v > r->max ? r->max : v;
        }
        if (out->name[0])
            return 0;
        default_name(i, out->name);
        return 0;
    }
    out->on = 1;
    default_name(i, out->name);
    for (int k = 0; k < EQ_PARAMS; k++)
        out->eq[k] = eq_param_ranges[k].def;
    return -1;
}

static int store(int i, const struct profile *p)
{
    uint8_t rec[REC_BYTES];
    memset(rec, 0, sizeof rec);
    rec[0] = VERSION;
    rec[1] = p->on != 0;
    size_t n = strlen(p->name);
    rec[2] = (uint8_t)(n < EQ_PROFILE_NAME ? n : EQ_PROFILE_NAME);
    memcpy(rec + AT_NAME, p->name, rec[2]);
    for (int k = 0; k < EQ_PARAMS; k++) {
        uint32_t u;
        memcpy(&u, &p->eq[k], 4);
        put32le(rec + AT_EQ + 4 * k, u);
    }
    int flash = engine_flash_begin();     /* the audio plays on: nothing in it reads the flash */
    int err = wvs_put(WVS_MAP, WVS_EQ_PROFILES + i, rec, sizeof rec);
    engine_flash_end(flash);
    generation++;
    return err ? -1 : 0;
}

static int active(void)
{
    return set->eq_profile < EQ_PROFILES ? set->eq_profile : 0;
}

void eq_profile_init(struct globals *g, struct settings *s, struct preset_source *src)
{
    (void)src;                              /* waveod's store is opened with the presets (fw/presets.c) */
    glob = g;
    set = s;
    struct profile p;
    if (load(active(), &p) == 0 && (p.on != g->eq_on || memcmp(p.eq, g->eq, sizeof p.eq) != 0)) {
        g->eq_on = p.on;
        memcpy(g->eq, p.eq, sizeof p.eq);
        globals_apply(g);
    }
    generation++;
}

int eq_profile_active(void)
{
    return set ? active() : 0;
}

uint32_t eq_profile_generation(void)
{
    return generation;
}

void eq_profile_name(int i, char *out)
{
    struct profile p;
    load(i, &p);
    memcpy(out, p.name, sizeof p.name);
}

void eq_profile_get(int i, float eq[EQ_PARAMS], uint8_t *on)
{
    struct profile p;
    if (set && i == active()) {
        memcpy(eq, glob->eq, sizeof p.eq);
        *on = glob->eq_on;
        return;
    }
    load(i, &p);
    memcpy(eq, p.eq, sizeof p.eq);
    *on = p.on;
}

int eq_profile_sync(void)
{
    if (!set)
        return 0;
    struct profile p;
    int stored = load(active(), &p) == 0;
    if (stored && p.on == glob->eq_on && memcmp(p.eq, glob->eq, sizeof p.eq) == 0)
        return 0;
    p.on = glob->eq_on;
    memcpy(p.eq, glob->eq, sizeof p.eq);
    return store(active(), &p);
}

int eq_profile_select(int i)
{
    if (!set || i < 0 || i >= EQ_PROFILES || i == active())
        return 0;
    if (eq_profile_sync())
        return -1;
    struct profile p;
    load(i, &p);
    set->eq_profile = (uint8_t)i;
    glob->eq_on = p.on;
    memcpy(glob->eq, p.eq, sizeof p.eq);
    globals_apply(glob);                    /* the engine glides there */
    globals_touch();                        /* record 0 follows */
    settings_touch();
    generation++;
    return 1;
}

int eq_profile_step(int d)
{
    if (!set)
        return 0;
    return eq_profile_select(((active() + d) % EQ_PROFILES + EQ_PROFILES) % EQ_PROFILES);
}

void eq_profile_follow(int p)
{
    if (p >= 0 && p < EQ_PROFILES)
        eq_profile_select(p);
}

int eq_profile_rename(int i, const char *name)
{
    if (!set || i < 0 || i >= EQ_PROFILES)
        return -1;
    struct profile p;
    load(i, &p);
    if (i == active()) {                    /* the record gets the EQ playing too */
        p.on = glob->eq_on;
        memcpy(p.eq, glob->eq, sizeof p.eq);
    }
    memset(p.name, 0, sizeof p.name);
    size_t n = name ? strlen(name) : 0;
    memcpy(p.name, name, n < EQ_PROFILE_NAME ? n : EQ_PROFILE_NAME);
    if (!p.name[0])
        default_name(i, p.name);
    return store(i, &p);
}

int eq_profile_copy(int to)
{
    if (!set || to < 0 || to >= EQ_PROFILES)
        return -1;
    if (to == active())
        return eq_profile_sync();
    struct profile p;
    load(to, &p);
    p.on = glob->eq_on;
    memcpy(p.eq, glob->eq, sizeof p.eq);
    return store(to, &p);
}
