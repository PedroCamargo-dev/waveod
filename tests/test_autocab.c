/* Auto cab (model/rig.c): an amp chosen takes its cabinet to the Cab blocks it plays through (the engine stubbed by
   test_scenes.c). The pairs are the library's (fw/library.h link_id). */
#include "fw/catalog.h"
#include "fw/flash_map.h"
#include "fw/globals_format.h"
#include "model/favorites.h"
#include "model/rig.h"
#include "model/route.h"
#include "test.h"
#include <stdio.h>
#include <string.h>

/* amps of the original's library and the cabinets it names for them */
#define AMP_TWD      0x07000001u            /* TWD Deluxe */
#define CAB_TWD      0x0a000002u            /* Prince 1x10 */
#define AMP_BRIT800  0x07000035u            /* Brit 800 */
#define CAB_BRIT800  0x0a000022u            /* Brit GN 4x12 */
#define AMP_HALEN    0x0700005au            /* Halen 51 */
#define CAB_HALEN    0x0a000023u            /* Halen 4x12 */
#define AMP_ENG      0x0700005fu            /* Eng 120 */
#define CAB_ENG      0x0a000026u            /* Eng 4x12 */
#define CAB_OTHER    0x0a000000u            /* Supero 1x6: no amp's */
#define CAB_HAND     0x0a00002au            /* Watt 4x12: no amp's */

static struct globals g;

static int amp(const struct rig *r, uint32_t id)
{
    return lib_find(&r->cat.lib, MENU_AMP, id);
}

static int cab(const struct rig *r, uint32_t id)
{
    int menu = MENU_CAB, index = -1;
    return catalog_resolve(&r->cat, &menu, id, &index) == RESOLVE_EXACT && menu == MENU_CAB ? index : -1;
}

/* an empty chain in series, the auto cab off (the chains below are built without it) */
static void empty(struct rig *r)
{
    rig_load(r, 0);
    while (r->preset.count)
        rig_remove(r, 0);
    rig_route(r, ROUTE_SERIAL, 0, 0);
    g.auto_cab = 0;
    r->globals = &g;
}

/* a block at the end of the chain; its slot */
static int add(struct rig *r, int menu, int index)
{
    int pos = r->preset.count;
    return rig_insert(r, pos, menu, index) == 0 ? r->preset.order[pos] : -1;
}

static uint32_t id_of(const struct rig *r, int slot)
{
    return r->preset.slot[slot].id;
}

static void test_series(void)
{
    static struct rig r;
    memset(&r, 0, sizeof r);
    CHECK(rig_init(&r, RIG_AVOID_NONE) == 0, "rig with the library");
    CHECK(amp(&r, AMP_TWD) >= 0 && amp(&r, AMP_BRIT800) >= 0 && amp(&r, AMP_HALEN) >= 0 && amp(&r, AMP_ENG) >= 0 &&
          cab(&r, CAB_TWD) >= 0 && cab(&r, CAB_BRIT800) >= 0 && cab(&r, CAB_HALEN) >= 0 && cab(&r, CAB_ENG) >= 0 &&
          cab(&r, CAB_OTHER) >= 0 && cab(&r, CAB_HAND) >= 0, "the amps and cabinets of the tests are in the library");
    struct catalog_item item;
    CHECK(catalog_item(&r.cat, MENU_AMP, amp(&r, AMP_BRIT800), &item) == 0 && (uint32_t)item.engine.link_id == CAB_BRIT800,
          "the library names the Brit 800's cabinet (%#x)", (unsigned)item.engine.link_id);

    /* amp, cab, user IR */
    empty(&r);
    int a = add(&r, MENU_AMP, amp(&r, AMP_TWD)), c = add(&r, MENU_CAB, cab(&r, CAB_OTHER)), ir = add(&r, MENU_IR, 3);
    CHECK(a >= 0 && c >= 0 && ir >= 0 && r.preset.count == 3, "amp, cab and user IR in series");
    if (a < 0 || c < 0 || ir < 0)
        return;
    uint32_t ir_id = id_of(&r, ir);

    /* off: the amp alone */
    CHECK(rig_replace(&r, a, MENU_AMP, amp(&r, AMP_BRIT800)) == 0 && id_of(&r, a) == AMP_BRIT800 &&
          id_of(&r, c) == CAB_OTHER, "auto cab off: another amp keeps the cabinet");
    r.globals = 0;
    g.auto_cab = 1;
    CHECK(rig_replace(&r, a, MENU_AMP, amp(&r, AMP_TWD)) == 0 && id_of(&r, c) == CAB_OTHER,
          "a rig without the pedal's settings keeps the cabinet");
    r.globals = &g;

    /* on: the cabinet follows, its knobs and its scene parameter stay, the user IR is no cabinet of an amp's */
    struct rig_param p;
    CHECK(rig_param(&r, c, 0, &p) == 0 && p.def.idx < PRESET_KNOBS, "the cab has a first parameter");
    rig_param_set(&r, c, 0, p.def.min + (p.def.max - p.def.min) * 0.25f);
    CHECK(rig_scene_param_toggle(&r, c, 0) == 1, "the cab's first parameter per scene");
    float knobs[PRESET_KNOBS];
    memcpy(knobs, r.preset.slot[c].knobs, sizeof knobs);
    int nparams = r.preset.scenes.nparams;
    rig_set_dirty(&r, 0);
    CHECK(rig_replace(&r, a, MENU_AMP, amp(&r, AMP_HALEN)) == 0 && id_of(&r, a) == AMP_HALEN, "another amp");
    CHECK(id_of(&r, c) == CAB_HALEN && r.preset.slot[c].index == cab(&r, CAB_HALEN) && r.preset.slot[c].menu == MENU_CAB,
          "auto cab on: the cabinet is the amp's (%#x)", (unsigned)id_of(&r, c));
    CHECK(r.chain.slot[c].id == CAB_HALEN && r.chain.slot[c].index == cab(&r, CAB_HALEN), "the chain plays it");
    CHECK(memcmp(knobs, r.preset.slot[c].knobs, sizeof knobs) == 0, "the cabinet's knobs stay");
    CHECK(r.preset.scenes.nparams == nparams && rig_scene_param(&r, c, 0), "its scene parameter stays");
    CHECK(id_of(&r, ir) == ir_id && r.preset.slot[ir].menu == MENU_IR, "the user IR stays");
    CHECK(r.dirty, "an edit");

    /* the same amp again: nothing to do; a cabinet chosen by hand stays, until an amp is chosen */
    CHECK(rig_replace(&r, c, MENU_CAB, cab(&r, CAB_HAND)) == 0 && id_of(&r, c) == CAB_HAND && id_of(&r, a) == AMP_HALEN,
          "a cabinet chosen by hand is taken");
    CHECK(rig_replace(&r, a, MENU_AMP, amp(&r, AMP_HALEN)) == 0 && id_of(&r, c) == CAB_HAND,
          "the amp it already has: the cabinet chosen by hand stays");
    CHECK(rig_replace(&r, a, MENU_AMP, amp(&r, AMP_ENG)) == 0 && id_of(&r, c) == CAB_ENG, "another amp: its cabinet");

    /* a favorite and a pasted block choose the amp the same way (rig_favorite_apply) */
    static struct favorite f;
    memset(&f, 0, sizeof f);
    snprintf(f.name, sizeof f.name, "%s", "LEAD");
    f.menu = MENU_AMP;
    f.id = AMP_BRIT800;
    CHECK(rig_favorite_apply(&r, &f, a, -1) == a && id_of(&r, a) == AMP_BRIT800 && id_of(&r, c) == CAB_BRIT800,
          "an amp from a favorite takes its cabinet along");

    /* a module that does not load: the edit is taken back, the cabinet with it */
    test_break_module(AMP_TWD);
    CHECK(rig_replace(&r, a, MENU_AMP, amp(&r, AMP_TWD)) == -1 && id_of(&r, a) == AMP_BRIT800 &&
          id_of(&r, c) == CAB_BRIT800 && r.chain.slot[c].id == CAB_BRIT800, "an amp that does not load: nothing changed");
    test_break_module(0);

    /* another block becoming an amp counts; a block becoming a Cab keeps the cabinet asked for */
    int d = add(&r, MENU_DRV, 0), c2 = add(&r, MENU_CAB, cab(&r, CAB_OTHER));
    CHECK(d >= 0 && c2 >= 0 && id_of(&r, c2) == CAB_OTHER, "a new Cab block after the amp keeps the cabinet asked for");
    if (d < 0 || c2 < 0)
        return;
    CHECK(rig_replace(&r, d, MENU_CAB, cab(&r, CAB_HAND)) == 0 && id_of(&r, d) == CAB_HAND,
          "a block turned into a Cab keeps the cabinet asked for");
    CHECK(rig_replace(&r, d, MENU_AMP, amp(&r, AMP_HALEN)) == 0 && id_of(&r, c2) == CAB_HALEN && id_of(&r, c) == CAB_BRIT800,
          "a block turned into an amp: the cabinet after it follows, the one before it stays");

    /* two amps: each its own cabinets, up to the next amp */
    CHECK(rig_replace(&r, a, MENU_AMP, amp(&r, AMP_ENG)) == 0 && id_of(&r, c) == CAB_ENG && id_of(&r, c2) == CAB_HALEN,
          "the first amp's cabinet only");

    /* a Clone is an amp too: the cabinets after it are its own */
    empty(&r);
    a = add(&r, MENU_AMP, amp(&r, AMP_TWD));
    int cl = add(&r, MENU_CLONE, 0);
    c = add(&r, MENU_CAB, cab(&r, CAB_OTHER));
    CHECK(a >= 0 && cl >= 0 && c >= 0, "amp, Clone, cab");
    g.auto_cab = 1;
    CHECK(rig_replace(&r, a, MENU_AMP, amp(&r, AMP_HALEN)) == 0 && id_of(&r, c) == CAB_OTHER,
          "the cabinet after a Clone stays");

    /* an amp inserted before a cab, and after one */
    empty(&r);
    c = add(&r, MENU_CAB, cab(&r, CAB_OTHER));
    c2 = add(&r, MENU_CAB, cab(&r, CAB_OTHER));
    g.auto_cab = 1;
    CHECK(rig_insert(&r, 1, MENU_AMP, amp(&r, AMP_BRIT800)) == 0 && id_of(&r, c) == CAB_OTHER && id_of(&r, c2) == CAB_BRIT800,
          "an amp inserted between two cabs: the one after it");
    CHECK(rig_insert(&r, 0, MENU_AMP, amp(&r, AMP_ENG)) == 0 && id_of(&r, c) == CAB_ENG && id_of(&r, c2) == CAB_BRIT800,
          "an amp inserted before them: up to the next amp");

    /* an amp without a cabinet of its own (a block of waveod's, when the menu has one) */
    int n = catalog_count(&r.cat, MENU_AMP), plain = -1;
    for (int i = 0; i < n && plain < 0; i++)
        if (catalog_item(&r.cat, MENU_AMP, i, &item) == 0 && item.engine.link_id == -1)
            plain = i;
    if (plain >= 0) {
        int first = r.preset.order[0];
        CHECK(rig_replace(&r, first, MENU_AMP, plain) == 0 && id_of(&r, c) == CAB_ENG,
              "an amp without a cabinet of its own keeps the one there");
    }
}

/* the routing: after the amp is where its signal goes */
static void test_lanes_of(void)
{
    static struct rig r;
    memset(&r, 0, sizeof r);
    CHECK(rig_init(&r, RIG_AVOID_NONE) == 0, "rig with the library");
    empty(&r);
    rig_route(&r, ROUTE_PARALLEL, 1, 4);                /* entering lays the chain out... */
    CHECK(rig_route(&r, ROUTE_PARALLEL, 1, 4) && route_lane(&r.preset.route, 0) == ROUTE_PRE &&
          route_lane(&r.preset.route, 2) == ROUTE_A && route_lane(&r.preset.route, ROUTE_COLS + 1) == ROUTE_B &&
          route_lane(&r.preset.route, 4) == ROUTE_POST, "parallel: PRE | A over B | POST");
    int other = cab(&r, CAB_OTHER);
    int a = rig_place(&r, 1, MENU_AMP, amp(&r, AMP_TWD));           /* lane A */
    int ca = rig_place(&r, 2, MENU_CAB, other);                     /* lane A, after the amp */
    int cb = rig_place(&r, ROUTE_COLS + 2, MENU_CAB, other);        /* lane B, after the amp */
    int cp = rig_place(&r, 4, MENU_CAB, other);                     /* POST */
    CHECK(a >= 0 && ca >= 0 && cb >= 0 && cp >= 0, "an amp and a cab in lane A, a cab in lane B, a cab after the merge");
    if (a < 0 || ca < 0 || cb < 0 || cp < 0)
        return;
    g.auto_cab = 1;
    CHECK(rig_replace(&r, a, MENU_AMP, amp(&r, AMP_BRIT800)) == 0 && id_of(&r, ca) == CAB_BRIT800, "the cab of its lane");
    CHECK(id_of(&r, cb) == CAB_OTHER, "the cab of the lane beside it stays");
    CHECK(id_of(&r, cp) == CAB_BRIT800, "the cab after the merge follows the only amp");

    /* an amp in lane B too: after the merge the cabinet is neither's */
    g.auto_cab = 0;
    rig_replace(&r, cp, MENU_CAB, other);
    rig_replace(&r, cb, MENU_CAB, other);
    int b = rig_place(&r, ROUTE_COLS + 1, MENU_AMP, amp(&r, AMP_TWD));
    CHECK(b >= 0, "an amp in lane B");
    g.auto_cab = 1;
    CHECK(rig_replace(&r, a, MENU_AMP, amp(&r, AMP_HALEN)) == 0 && id_of(&r, ca) == CAB_HALEN &&
          id_of(&r, cb) == CAB_OTHER && id_of(&r, cp) == CAB_OTHER, "two amps mixed: the cab after the merge stays");
    CHECK(rig_replace(&r, b, MENU_AMP, amp(&r, AMP_ENG)) == 0 && id_of(&r, cb) == CAB_ENG && id_of(&r, ca) == CAB_HALEN &&
          id_of(&r, cp) == CAB_OTHER, "lane B's amp: lane B's cab");

    /* an amp before the split plays through both lanes; placed there, it takes them at once */
    empty(&r);
    rig_route(&r, ROUTE_DUAL, 1, 4);
    ca = rig_place(&r, 2, MENU_CAB, other);
    cb = rig_place(&r, ROUTE_COLS + 2, MENU_CAB, other);
    CHECK(ca >= 0 && cb >= 0 && route_lane(&r.preset.route, 2) == ROUTE_A, "dual: a cab on each side");
    g.auto_cab = 1;
    a = rig_place(&r, 0, MENU_AMP, amp(&r, AMP_BRIT800));
    CHECK(a >= 0 && id_of(&r, ca) == CAB_BRIT800 && id_of(&r, cb) == CAB_BRIT800,
          "an amp placed before the split: the cab of both sides");
}

/* In series the routing's path is the chain order: on every factory preset, another amp changes exactly the Cab
   blocks after it up to the next amp or Clone, as the original's rule reads. */
static void test_factory(void)
{
    static struct rig r;
    static struct preset was;
    memset(&r, 0, sizeof r);
    CHECK(rig_init(&r, RIG_AVOID_NONE) == 0, "rig with the library");
    g.auto_cab = 1;
    r.globals = &g;
    int amps = 0, moved = 0, wrong = 0;
    for (int i = 0; i < FLASH_FACTORY_COUNT; i++) {
        rig_load(&r, i);
        for (int pos = 0; pos < r.preset.count; pos++) {
            int s = r.preset.order[pos];
            if (r.preset.slot[s].menu != MENU_AMP)
                continue;
            uint32_t to = id_of(&r, s) == AMP_BRIT800 ? AMP_HALEN : AMP_BRIT800;
            uint32_t to_cab = to == AMP_BRIT800 ? CAB_BRIT800 : CAB_HALEN;
            was = r.preset;
            if (rig_replace(&r, s, MENU_AMP, amp(&r, to)) != 0) {
                wrong++;
                continue;
            }
            amps++;
            int mine = 1;
            for (int k = pos + 1; k < r.preset.count; k++) {
                int t = r.preset.order[k];
                if (was.slot[t].menu == MENU_AMP || was.slot[t].menu == MENU_CLONE)
                    mine = 0;
                uint32_t want = mine && was.slot[t].menu == MENU_CAB ? to_cab : was.slot[t].id;
                if (id_of(&r, t) != want)
                    wrong++;
                moved += want != was.slot[t].id;
            }
            for (int k = 0; k < pos; k++)
                if (id_of(&r, r.preset.order[k]) != was.slot[r.preset.order[k]].id)
                    wrong++;
            rig_load(&r, i);
        }
    }
    CHECK(amps > 100 && moved > 50 && wrong == 0, "factory presets: %d amps replaced, %d cabinets followed, %d wrong",
          amps, moved, wrong);
}

void test_autocab(void)
{
    test_series();
    test_lanes_of();
    test_factory();
}
