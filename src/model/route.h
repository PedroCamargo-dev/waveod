/*
 * The chain's routing grid (fw/preset_format.h, struct preset_route): 2 rows x ROUTE_COLS cells, one per slot,
 * all of them in use in every mode. The signal passes the cells along a path that depends on the mode:
 *
 *   series    row 1 left to right, then row 2 left to right
 *   parallel  row 1 before the split (PRE), then lane A = row 1 from the split to the merge and lane B = the
 *             whole row 2, mixed at the merge, then row 1 after the merge (POST)
 *   dual L/R  PRE as above, then lane A = row 1 from the split to the end (left output) and lane B = row 2
 *             (right output)
 *
 * The chain order (preset.order) is always the blocks in path order; the routing only adds where the lanes
 * start and end, and which cells are empty.
 */
#pragma once

#include "fw/preset_format.h"

enum route_lane { ROUTE_PRE, ROUTE_A, ROUTE_B, ROUTE_POST, ROUTE_LANES };

#define ROUTE_HIDDEN (-1)

/* Lane of a cell (ROUTE_PRE for every cell in series), ROUTE_HIDDEN for no cell. */
int route_lane(const struct preset_route *r, int cell);

/* The cells in the order the signal passes them; returns how many. */
int route_path(const struct preset_route *r, int8_t out[ROUTE_CELLS]);

/* Column after lane A: the merge (ROUTE_COLS in dual mode). */
int route_lanes_end(const struct preset_route *r);

/* Slot in a cell, -1 = empty. */
int route_slot_at(const struct preset *p, int cell);

/* Blocks of each lane in chain order (for the audio engine). */
void route_counts(const struct preset *p, uint8_t counts[ROUTE_LANES]);

/* preset.order / count from the cells. */
void route_apply_order(struct preset *p);

/* Make the routing agree with the preset: a missing or broken one is laid out from `order`; when `order` was
   changed by position (the PC editor) the blocks keep their lanes and are packed in order. */
void route_fit(struct preset *p);

/* A lane's cells in signal order (in series the whole path is ROUTE_PRE); returns how many. */
int route_lane_cells(const struct preset_route *r, int lane, int8_t out[ROUTE_CELLS]);

/* Insert a block at position `at` (0..n) of a lane's n cells, the gap before its cell `at`, into r (the preset's
   route or a copy of it; only r->cell changes, the split and merge stay). The block leaves its cell, then takes
   an empty cell beside the gap, else the run of blocks from the gap on moves one cell on (into the first empty
   cell after it), else the run before the gap one cell back. Every other block keeps its lane and its order; a
   lane without an empty cell takes nothing (FULL). */
enum { ROUTE_INSERT_OK, ROUTE_INSERT_NONE, ROUTE_INSERT_FULL };    /* NONE: nothing would change */
int route_insert(const struct preset *p, struct preset_route *r, int slot, int lane, int at);

/* Where the split / merge may go now. */
void route_split_range(const struct preset *p, int *lo, int *hi);
void route_merge_range(const struct preset *p, int *lo, int *hi);

/* Change mode and joints, kept in range; then the order follows. 1 = something changed. */
int route_set(struct preset *p, int mode, int split, int merge);

/* Dual L/R per-lane physical input sources (packed inside joint[JOINT_MIX] alongside L/R output swap,
 * 100% backward compatible with existing presets, flash format, .wvp files and protocol 16):
 *   0 = IN (main guitar/mic jack)
 *   1 = FX Return (mono differential 1/4" return jack)
 *   2 = AUX IN (3.5mm stereo aux jack; dry AUX-to-output bleed is suppressed while active) */
enum route_dual_in { ROUTE_IN_MAIN = 0, ROUTE_IN_RETURN = 1, ROUTE_IN_AUX = 2, ROUTE_IN_COUNT = 3 };

static inline void route_dual_decode(const uint8_t joint[JOINT_PARAMS], int *in_a, int *in_b, int *swapped)
{
    uint8_t m = joint[JOINT_MIX];
    int sw = m >= 75 ? 1 : 0;
    int code = 0;
    if (m >= 1 && m <= 8)
        code = m;
    else if (m >= 91 && m <= 98)
        code = m - 90;
    if (in_a)
        *in_a = code / 3;
    if (in_b)
        *in_b = code % 3;
    if (swapped)
        *swapped = sw;
}

static inline uint8_t route_dual_encode(int in_a, int in_b, int swapped)
{
    if (in_a < 0 || in_a >= ROUTE_IN_COUNT)
        in_a = 0;
    if (in_b < 0 || in_b >= ROUTE_IN_COUNT)
        in_b = 0;
    int code = in_a * 3 + in_b;
    if (code == 0)
        return swapped ? 100 : 0;
    return (uint8_t)(swapped ? 90 + code : code);
}
