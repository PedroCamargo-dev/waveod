#include "model/tonecap.h"
#include "fw/ir_store.h"
#include "fw/presets.h"
#include "fw/tcap_store.h"
#include "model/route.h"
#include <string.h>

int tonecap_position(const struct rig *r, int slot)
{
    if (slot < 0 || slot >= PRESET_SLOTS)
        return -1;
    for (int pos = 0; pos < r->preset.count; pos++)
        if (r->preset.order[pos] == slot)
            return pos;
    return -1;
}

int tonecap_chain(const struct rig *r, int source_slot, int *send_pos, int *source_pos)
{
    int pos = tonecap_position(r, source_slot);
    if (pos <= 0)
        return -1;
    int prev = r->preset.order[pos - 1];
    if (prev < 0 || prev >= PRESET_SLOTS || r->preset.slot[prev].menu != MENU_SND)
        return -1;
    if (send_pos)
        *send_pos = pos - 1;
    if (source_pos)
        *source_pos = pos;
    return 0;
}

/* the first cell of the signal path no block holds, -1 = the path is full */
static int free_cell(const struct preset *p)
{
    int8_t path[ROUTE_CELLS];
    int n = route_path(&p->route, path);
    for (int i = 0; i < n; i++)
        if (route_lane(&p->route, path[i]) != ROUTE_HIDDEN && route_slot_at(p, path[i]) < 0)
            return path[i];
    return -1;
}

int tonecap_build_source(struct rig *r, int menu, int index)
{
    struct preset *p = &r->preset;
    struct catalog_item item;
    if ((menu != MENU_DRV && menu != MENU_AMP) || catalog_item(&r->cat, menu, index, &item) != 0)
        return -1;
    int cell = free_cell(p), free = 0;
    for (int i = 0; i < PRESET_SLOTS; i++)
        if (p->slot[i].menu < 0)
            free++;
    if (cell < 0 || free < 2)
        return -1;                              /* the screen says why: no room for the send and the source */
    int send = rig_place(r, cell, MENU_SND, 0);
    if (send < 0)
        return -1;
    int pos = tonecap_position(r, send);
    if (pos < 0)
        return -1;
    if (rig_insert(r, pos + 1, menu, index) != 0) {
        rig_remove(r, pos);                     /* the send goes again: the preset as it was */
        return -1;
    }
    int source = r->preset.order[pos + 1];      /* rig_insert puts the new block at `pos` */
    int send_at, source_at;
    if (source < 0 || source >= PRESET_SLOTS || r->preset.slot[source].id != item.id ||
        tonecap_chain(r, source, &send_at, &source_at) != 0 || send_at != pos || source_at != pos + 1) {
        rig_remove(r, pos + 1);
        rig_remove(r, pos);
        return -1;                              /* never measure through a chain that is not the wizard's */
    }
    return source;
}

/* the library parameter whose knob is `knob`, or -1 (the Clone entry's Gain is 0) */
static int param_at_knob(const struct rig *r, int slot, int knob)
{
    for (int k = 0, n = rig_param_count(r, slot); k < n; k++) {
        struct rig_param p;
        if (rig_param(r, slot, k, &p) == 0 && p.def.idx == knob)
            return k;
    }
    return -1;
}

int tonecap_apply(struct rig *r, int source_slot, int slot, const struct tcap_header *h)
{
    int send_pos, source_pos;
    if (slot < 0 || slot >= TCAP_SLOTS || !h || tonecap_chain(r, source_slot, &send_pos, &source_pos) != 0)
        return -1;
    struct preset before = r->preset;
    for (int k = 0, n = rig_param_count(r, source_slot); k < n; k++) {  /* the source as it was measured */
        struct rig_param p;
        if (rig_param(r, source_slot, k, &p) == 0 && p.def.idx >= 0 && p.def.idx < TCAP_SOURCE_KNOBS)
            rig_param_set(r, source_slot, k, h->source_knobs[p.def.idx]);
    }
    if (rig_remove(r, send_pos) != 0)
        return -1;
    source_pos = tonecap_position(r, source_slot);
    if (source_pos < 0 || rig_insert(r, source_pos + 1, MENU_CLONE, IR_CLONE_SLOTS + slot) != 0) {
        r->preset = before;
        rig_rebuild(r);
        return -1;                              /* the bank slot has no record, or no room for it */
    }
    int cap = r->preset.order[source_pos + 1];
    int gain = cap >= 0 ? param_at_knob(r, cap, 0) : -1;
    if (cap < 0 || gain < 0) {                  /* not a place: leave the preset as it was */
        r->preset = before;
        rig_rebuild(r);
        return -1;
    }
    rig_param_set(r, cap, gain, 100.0f);        /* full wet: the clone alone, as the design's default says */
    return cap;
}

int tonecap_free_preset(const struct rig *r)
{
    for (int i = 0; i < PRESET_COUNT; i++)
        if (presets_origin(&r->src, i) == PRESET_EMPTY)
            return i;
    return -1;
}
