/*
 * The Cab / User IR engine (engine/cabir.h) as a block of waveod's (sdk/wvfx.h): an engine block, run for every
 * item of the Cab and User IR menus while GLOBAL › PRESETS › MOTOR CAB / IR = WAVEOD. Its parameters, the virtual
 * mics' (engine/cabmic.h), come after the library entry's own (VOLUME, LOW CUT, HIGH CUT): mic A, then mic B.
 *
 * MIC B's list (Off, Same Cab, then every factory cab and user IR by name) is made from the catalog
 * (cabir_sources), so it follows the user IRs' names.
 */
#include "engine/cabir.h"
#include "engine/cabmic.h"
#include "fw/catalog.h"
#include "platform/flash.h"
#include "platform/sdram.h"
#include "sdk/wvfx.h"
#include <string.h>

#define MIC_TYPES "Original\0" "57 Dynamic\0" "421 Dynamic\0" "121 Ribbon\0" "160 Ribbon\0" "414 Cond\0"
#define SOURCES_MAX (CABIR_B_FIRST + 96)
#define IR_BYTES (CABIR_LEN * 4u)

/* "Off", "Same Cab", the factory cabs, the user IRs ("IR: " and its name), packed (until cabir_sources the list
   is the first two); in the OCRAM's .bss, the SDRAM's image being full up to the looper */
static char sources[SOURCES_MAX * 28 + 1];
static const struct catalog *source_cat;
static int source_cabs;

static struct wvfx_param params[CABIR_PARAMS] = {
    { "Mic Position", -100.0f, 100.0f, 5.0f, 0.0f, CABMIC_KNOB_POSITION, WVFX_FMT_SIGNED, 0, 0, 0, 0 },
    { "Mic Distance", -100.0f, 100.0f, 5.0f, 0.0f, CABMIC_KNOB_DISTANCE, WVFX_FMT_SIGNED, 0, 0, 0, 0 },
    { "Mic Angle", 0.0f, 45.0f, 1.0f, 0.0f, CABMIC_KNOB_ANGLE, WVFX_FMT_DEGREES, 0, 0, 0, 0 },
    /* "Original", then cabmic_type_names (tests/test_cabir.c checks they match) */
    { "Mic Type", 0.0f, (float)CABMIC_TYPES, 1.0f, 0.0f, CABMIC_KNOB_TYPE, 0, 0, 0, MIC_TYPES, 0 },
    { "Mic B", 0.0f, (float)CABIR_B_SAME, 1.0f, 0.0f, CABIR_KNOB_B_SOURCE, 0, 0, 0, "Off\0Same Cab\0", 0 },
    { "A/B Mix", -100.0f, 100.0f, 1.0f, 0.0f, CABIR_KNOB_MIX, WVFX_FMT_SIGNED, 0, 0, 0, 0 },
    { "Mic B Position", -100.0f, 100.0f, 5.0f, 0.0f, CABMIC_KNOB_B_POSITION, WVFX_FMT_SIGNED, 0, 0, 0, 0 },
    { "Mic B Distance", -100.0f, 100.0f, 5.0f, 0.0f, CABMIC_KNOB_B_DISTANCE, WVFX_FMT_SIGNED, 0, 0, 0, 0 },
    { "Mic B Angle", 0.0f, 45.0f, 1.0f, 0.0f, CABMIC_KNOB_B_ANGLE, WVFX_FMT_DEGREES, 0, 0, 0, 0 },
    { "Mic B Type", 0.0f, (float)CABMIC_TYPES, 1.0f, 0.0f, CABMIC_KNOB_B_TYPE, 0, 0, 0, MIC_TYPES, 0 },
    { "Mic B Delay", 0.0f, CABIR_MAX_DELAY, 0.01f, 0.0f, CABIR_KNOB_B_DELAY, 0, 0, 0, 0, "%.2f ms" },
    { "Mic B Phase", 0.0f, 1.0f, 1.0f, 0.0f, CABIR_KNOB_B_PHASE, 0, 0, 0, "Normal\0Invert\0", 0 },
};

enum { P_SOURCE = CABIR_P_B_SOURCE };
_Static_assert(CABIR_P_MIX == 5 && CABIR_P_B_MIC == 6 && CABIR_P_B_DELAY == 10 && CABIR_P_B_PHASE == 11,
               "engine/cabir.h names the parameters' places");

/* source n -> the IR of factory cab n - 2, then of user IR n - 2 - cabs */
static const int32_t *source_ir(int source)
{
    int i = source - CABIR_B_FIRST;
    if (!source_cat || i < 0)
        return 0;
    uint32_t off = i < source_cabs ? catalog_data(source_cat, MENU_CAB, i)
                                   : catalog_data(source_cat, MENU_IR, i - source_cabs);
    return off ? (const int32_t *)flash_ptr(off, IR_BYTES) : 0;
}

static unsigned add_name(unsigned at, const char *prefix, const char *name)
{
    size_t p = strlen(prefix), n = strlen(name);
    if (at + p + n + 2 > sizeof sources)
        return at;
    memcpy(sources + at, prefix, p);
    memcpy(sources + at + p, name, n);
    sources[at + p + n] = 0;
    return at + (unsigned)(p + n) + 1;
}

void cabir_sources(const struct catalog *cat)
{
    unsigned at = 0;
    at = add_name(at, "", "Off");
    at = add_name(at, "", "Same Cab");
    int cabs = catalog_count(cat, MENU_CAB), irs = catalog_count(cat, MENU_IR), n = CABIR_B_FIRST;
    struct catalog_item item;
    for (int i = 0; i < cabs && n < SOURCES_MAX; i++, n++)
        at = add_name(at, "", catalog_item(cat, MENU_CAB, i, &item) == 0 ? item.name : "?");
    int user = 0;
    for (; user < irs && n < SOURCES_MAX; user++, n++)
        at = add_name(at, "IR: ", catalog_item(cat, MENU_IR, user, &item) == 0 ? item.name : "?");
    sources[at] = 0;                            /* the list's end */
    source_cat = cat;
    source_cabs = cabs;
    params[P_SOURCE].max = (float)(n - 1);
    params[P_SOURCE].options = sources;
    cabir_set_source_fn(source_ir);
}

static int init(void *state, void *buffer, const struct wvfx_env *env, const float *knobs)
{
    (void)buffer;
    cabir_init(state, knobs, env->data, env->max_frames);
    return 0;
}

static void process(void *state, const struct wvfx_io *io)
{
    cabir_process(state, io->io, io->frames, io->knobs, io->enabled);
}

static int poll(void *state, const float *knobs)
{
    return cabir_poll(state, knobs);
}

const struct wvfx_desc cabir_block = {
    .magic = WVFX_MAGIC,
    .abi = WVFX_ABI,
    .id = WVFX_ID(WVFX_CAB, 0),
    .menu = WVFX_CAB,
    .nparams = CABIR_PARAMS,
    .flags = WVFX_ENGINE | WVFX_INHERIT,
    .name = "waveod Cab / IR",
    .category = "",
    .params = params,
    .state_size = sizeof(struct cabir),
    .buffer_size = 0,
    .init = init,
    .process = process,
    .poll = poll,
};
