/* The tone capture wizard's chain (model/tonecap.h): the SND block and the source model it puts on the preset, the
   validation that the send really is right before the source, and what applying a finished capture leaves there —
   the source with its measured knobs and the capture's Clone item right after it, with its Gain at 100 so the
   clone is heard alone (the entry's own default of 50 would leave it half dry). Needs the firmware's library. */
#include "fw/catalog.h"
#include "fw/flash_map.h"
#include "fw/ir_store.h"
#include "fw/tcap_store.h"
#include "host/host.h"
#include "model/route.h"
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

void test_tonecap_wizard(void)
{
    static struct rig r;
    static struct tcap_header h;
    static int16_t taps[TCAP_TAPS];
    memset(host_flash_image() + FLASH_TCAP, 0xff, FLASH_TCAP_SIZE);        /* an empty capture bank */
    CHECK(rig_init(&r, RIG_AVOID_NONE) == 0, "rig with the library");
    rig_load(&r, 0);
    while (r.preset.count > 0)                       /* an empty chain: the wizard's placement is the first cells */
        rig_remove(&r, 0);
    CHECK(r.preset.count == 0, "the preset is empty for the test");

    struct catalog_item drive;
    CHECK(catalog_item(&r.cat, MENU_DRV, 0, &drive) == 0, "a drive in the library");
    int src = tonecap_build_source(&r, MENU_DRV, 0);
    CHECK(src >= 0, "the wizard's chain is built (source slot %d)", src);
    int send_pos = -1, src_pos = -1;
    CHECK(tonecap_chain(&r, src, &send_pos, &src_pos) == 0, "the SND block is right before the source");
    CHECK(send_pos == 0 && src_pos == 1, "at the head of an empty chain: positions %d and %d", send_pos, src_pos);
    CHECK(r.preset.order[src_pos] == src && r.preset.slot[src].id == drive.id, "the source is the model placed");
    CHECK(r.preset.slot[r.preset.order[send_pos]].menu == MENU_SND, "the block before it is the SEND");
    CHECK(tonecap_chain(&r, r.preset.order[send_pos], &src_pos, &send_pos) != 0, "the send is not a source");

    /* the whole point of the binding: nothing after the source reaches the send, so the real pedal hears exactly
       what the model hears — the send is behind every block that follows */
    CHECK(tonecap_position(&r, src) == 1 && r.preset.count == 2, "only the send and the source are there");

    /* a finished capture: the header carries the source and the knobs the wizard measured with */
    int knobs = 0;
    for (int k = 0, n = rig_param_count(&r, src); k < n; k++) {
        struct rig_param p;
        if (rig_param(&r, src, k, &p) != 0 || p.def.idx < 0 || p.def.idx >= TCAP_SOURCE_KNOBS)
            continue;
        rig_param_set(&r, src, k, p.def.max);        /* where the user left them */
        knobs++;
    }
    CHECK(knobs > 0, "the source has knobs (%d)", knobs);
    memset(&h, 0, sizeof h);
    memcpy(h.magic, TCAP_MAGIC, 4);
    h.version = TCAP_VERSION;
    h.mode = TCAP_STOMP;
    h.taps_log2 = TCAP_TAPS_LOG2;
    h.sample_rate = 44100;
    h.source_id = drive.id;
    h.source_on = 1;
    memcpy(h.name, "MEU TS", 6);
    for (int k = 0, n = rig_param_count(&r, src); k < n; k++) {
        struct rig_param p;
        if (rig_param(&r, src, k, &p) == 0 && p.def.idx >= 0 && p.def.idx < TCAP_SOURCE_KNOBS)
            h.source_knobs[p.def.idx] = p.def.min;   /* what the take was made with */
    }
    for (int i = 0; i < TCAP_TAPS; i++)
        taps[i] = (int16_t)((i % 97) - 48);
    CHECK(tcap_put(7, &h, taps) == 0, "a capture in bank slot 7");

    int before = r.preset.count;
    int cap = tonecap_apply(&r, src, 7, &h);
    CHECK(cap >= 0, "the capture is applied");
    CHECK(cap == r.preset.order[tonecap_position(&r, src) + 1], "the clone follows the source");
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
