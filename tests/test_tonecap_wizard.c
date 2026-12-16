/* The tone capture wizard's chain (model/tonecap.h): the SND block and the source model it puts on the preset, the
   validation that the send really is right before the source — and at the head, so the real pedal hears the guitar
   and not what the preset's own effects made of it — and what applying a finished capture leaves there: the source
   with its measured knobs and the capture's Clone item right after it, with its Gain at 100 so the clone is heard
   alone (the entry's own default of 50 would leave it half dry), its Volume at the header's level trim (the block's
   LEVEL) and the tone bands neutral. Needs the firmware's library. */
#include "fw/catalog.h"
#include "fw/flash_map.h"
#include "fw/ir_store.h"
#include "fw/tcap_store.h"
#include "host/host.h"
#include "model/tonecap.h"
#include "test.h"
#include <math.h>
#include <string.h>

/* the parameter of `slot` whose knob is `knob`, or -1 */
static int param_of_knob(const struct rig *r, int slot, int knob)
{
    for (int k = 0, n = rig_param_count(r, slot); k < n; k++) {
        struct rig_param p;
        if (rig_param(r, slot, k, &p) == 0 && p.def.idx == knob)
            return k;
    }
    return -1;
}

/* the header of a capture whose source is `src`, with the source's knobs at their minimum */
static void header_of(struct rig *r, int src, uint32_t drive_id, struct tcap_header *h)
{
    memset(h, 0, sizeof *h);
    memcpy(h->magic, TCAP_MAGIC, 4);
    h->version = TCAP_VERSION;
    h->mode = TCAP_STOMP;
    h->taps_log2 = TCAP_TAPS_LOG2;
    h->sample_rate = 44100;
    h->source_id = drive_id;
    h->source_on = 1;
    memcpy(h->name, "MEU TS", 6);
    for (int k = 0, n = rig_param_count(r, src); k < n; k++) {
        struct rig_param p;
        if (rig_param(r, src, k, &p) == 0 && p.def.idx >= 0 && p.def.idx < TCAP_SOURCE_KNOBS)
            h->source_knobs[p.def.idx] = p.def.min;
    }
}

void test_tonecap_wizard(void)
{
    static struct rig r;
    static struct tcap_header h;
    static int16_t taps[TCAP_TAPS];
    memset(host_flash_image() + FLASH_TCAP, 0xff, FLASH_TCAP_SIZE);        /* an empty capture bank */
    CHECK(rig_init(&r, RIG_AVOID_NONE) == 0, "rig with the library");
    rig_load(&r, 0);
    struct catalog_item drive;
    CHECK(catalog_item(&r.cat, MENU_DRV, 0, &drive) == 0, "a drive in the library");

    /* a preset with blocks of its own: the wizard's chain goes to the head and they shift along */
    while (r.preset.count > 2)
        rig_remove(&r, r.preset.count - 1);
    int kept0 = r.preset.slot[r.preset.order[0]].id, kept1 = r.preset.slot[r.preset.order[1]].id;
    int src = tonecap_build_source(&r, MENU_DRV, 0);
    CHECK(src >= 0, "the wizard's chain is built on a preset that was not empty (source slot %d)", src);
    if (src < 0)
        return;                                 /* the chain is not there: the checks below index it */
    int send_pos = -1, src_pos = -1;
    CHECK(tonecap_chain(&r, src, &send_pos, &src_pos) == 0, "the SND block is right before the source");
    CHECK(send_pos == 0 && src_pos == 1, "at the head of the chain: positions %d and %d", send_pos, src_pos);
    CHECK(r.preset.slot[r.preset.order[0]].menu == MENU_SND, "the first block is the SEND: it carries the guitar");
    CHECK(r.preset.order[1] == src && r.preset.slot[src].id == drive.id, "the source is the model placed");
    CHECK(r.preset.count == 4 && r.preset.slot[r.preset.order[2]].id == kept0 &&
          r.preset.slot[r.preset.order[3]].id == kept1,
          "the preset's own blocks shifted, in their order (%d blocks)", r.preset.count);
    CHECK(tonecap_chain(&r, r.preset.order[0], &src_pos, &send_pos) != 0, "the send is not a source");

    /* a finished capture: the header carries the source and the knobs the wizard measured with */
    for (int k = 0, n = rig_param_count(&r, src); k < n; k++) {
        struct rig_param p;
        if (rig_param(&r, src, k, &p) == 0 && p.def.idx >= 0 && p.def.idx < TCAP_SOURCE_KNOBS)
            rig_param_set(&r, src, k, p.def.max);        /* where the user left them */
    }
    header_of(&r, src, drive.id, &h);
    for (int i = 0; i < TCAP_TAPS; i++)
        taps[i] = (int16_t)((i % 97) - 48);
    CHECK(tcap_put(7, &h, taps) == 0, "a capture in bank slot 7");

    int before = r.preset.count;
    int cap = tonecap_apply(&r, src, 7, &h);
    CHECK(cap >= 0, "the capture is applied");
    CHECK(tonecap_position(&r, src) == 0 && r.preset.order[1] == cap, "the clone follows the source");
    CHECK(r.preset.slot[r.preset.order[2]].id == kept0 && r.preset.slot[r.preset.order[3]].id == kept1,
          "the preset's own blocks stay after it");
    CHECK(r.preset.slot[cap].menu == MENU_CLONE && r.preset.slot[cap].index == IR_CLONE_SLOTS + 7,
          "it is the Clone menu's item for bank slot 7 (menu %d, index %d)", r.preset.slot[cap].menu,
          r.preset.slot[cap].index);
    int gain = param_of_knob(&r, cap, 0);
    CHECK(gain >= 0, "the capture block has its Gain");
    struct rig_param g;
    CHECK(gain < 0 || (rig_param(&r, cap, gain, &g) == 0 && g.value == 100.0f),
          "Gain 100: the clone alone, not the entry's 50 (got %.0f)", gain < 0 ? -1.0f : g.value);
    CHECK(before == r.preset.count, "the SEND went and the capture came (%d blocks)", r.preset.count);
    int snd = 0;
    for (int pos = 0; pos < r.preset.count; pos++)
        if (r.preset.slot[r.preset.order[pos]].menu == MENU_SND)
            snd++;
    CHECK(snd == 0, "no SND block is left");
    int restored = 1;
    for (int k = 0, n = rig_param_count(&r, src); k < n; k++) {
        struct rig_param p;
        if (rig_param(&r, src, k, &p) == 0 && p.value != p.def.min)
            restored = 0;
    }
    CHECK(restored, "the source took the knobs the take was made with");

    /* the take's level trim lands on the Clone item's Volume (the block's LEVEL): 0 dB -> 50, and the tone bands
       neutral. The header above has level_db = 0. */
    int vol = param_of_knob(&r, cap, 1);
    struct rig_param v;
    CHECK(vol >= 0 && rig_param(&r, cap, vol, &v) == 0 && fabsf(v.value - 50.0f) < 0.01f,
          "Volume 50 = 0 dB for a 0 dB trim (got %.1f)", vol < 0 ? -1.0f : v.value);
    int neutral = 1;
    for (int knob = 2; knob <= 4; knob++) {
        const int k = param_of_knob(&r, cap, knob);
        struct rig_param p;
        if (k < 0 || rig_param(&r, cap, k, &p) != 0 || p.value != 50.0f)
            neutral = 0;
    }
    CHECK(neutral, "the three tone bands at 50: the capture is the correction, not a taste");

    /* a measured trim, negative and positive, mapped by the block's own LEVEL curve: k = 50 + db / 0.48 below
       50 and 50 + db / 0.24 above; ±1 knob unit is the tolerance. The two extremes of the knob's range clamp the
       mapping (0 at −24 dB and below, 100 at +12 dB and above). The expected values are the curve by hand:
       src/model/tonecap.c's level_knob and src/engine/tonecap_block.c's level_db are two copies kept in sync by
       hand (nothing asserts across the model and the block), so this test is what holds them together. */
    static const float trims[] = { -6.0f, 6.0f, -100.0f, 100.0f },
                       want[] = { 37.5f, 75.0f, 0.0f, 100.0f };
    for (int i = 0; i < 4; i++) {
        while (r.preset.count > 0)
            rig_remove(&r, 0);
        int s3 = tonecap_build_source(&r, MENU_DRV, 0);
        CHECK(s3 >= 0, "the wizard's chain again, for the %+.0f dB take", trims[i]);
        if (s3 < 0)
            return;
        struct tcap_header h3;
        header_of(&r, s3, drive.id, &h3);
        h3.level_db = trims[i];
        CHECK(tcap_put(8 + i, &h3, taps) == 0, "a capture with a %+.0f dB trim", trims[i]);
        int c3 = tonecap_apply(&r, s3, 8 + i, &h3);
        int vk = c3 >= 0 ? param_of_knob(&r, c3, 1) : -1;
        int gk = c3 >= 0 ? param_of_knob(&r, c3, 0) : -1;
        struct rig_param p3, g3;
        CHECK(vk >= 0 && rig_param(&r, c3, vk, &p3) == 0 && fabsf(p3.value - want[i]) <= 1.0f,
              "Volume %.1f for the %+.0f dB trim (got %.1f)", want[i], trims[i], vk < 0 ? -1.0f : p3.value);
        CHECK(gk >= 0 && rig_param(&r, c3, gk, &g3) == 0 && g3.value == 100.0f,
              "Gain stays 100 with the trim (got %.0f)", gk < 0 ? -1.0f : g3.value);
    }

    /* an empty preset is the same chain, with nothing to shift */
    while (r.preset.count > 0)
        rig_remove(&r, 0);
    int src2 = tonecap_build_source(&r, MENU_AMP, 0);
    CHECK(src2 >= 0 && r.preset.count == 2 && r.preset.slot[r.preset.order[0]].menu == MENU_SND &&
          r.preset.order[1] == src2, "on an empty preset: the SEND and the source alone");
    if (src2 < 0)
        return;

    /* a chain with no room: the wizard refuses and leaves the preset as it was */
    rig_load(&r, 0);
    while (r.preset.count < PRESET_SLOTS)
        if (rig_insert(&r, r.preset.count, MENU_DYN, 0) != 0)
            break;
    int full = r.preset.count;
    CHECK(tonecap_build_source(&r, MENU_DRV, 0) < 0, "no room: the wizard refuses to start");
    CHECK(r.preset.count == full, "and the preset is untouched (%d blocks)", r.preset.count);

    /* the place a "create preset" would use */
    int place = tonecap_free_preset(&r);
    CHECK(place >= 0 && place < PRESET_COUNT, "a free preset place (%d)", place);
}
