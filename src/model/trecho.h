/*
 * The routing by trechos: the chain as one line, with sections of two lanes (model/trecho.c). Agreed with Pedro
 * from UltraRig: at any point of the line a trecho has lane A (row 1, on the line) and lane B (row 2, under it),
 * each with as many blocks as it needs; the trecho's type decides its end:
 *
 *   TR_PARALLEL  the lanes merge back (balance, levels, mix, pans) and the line goes on
 *   TR_SPLIT     the lanes do not merge: each one goes to the OUT with its own level and pan
 *   TR_DUAL      lane A to OUT L and lane B to OUT R (the pans fixed)
 *
 * Several parallel trechos per preset; a split or dual one ends the chain. The cells: row 1 = the line (0 ..
 * cols-1), row 2 = lane B's cells (cols .. 2*cols-1), used only under a trecho. Unused in this first step by the
 * screens and the preset format: the model and the engine come first.
 */
#pragma once

#include "engine/chain.h"
#include "fw/preset_format.h"

#define TR_COLS_MAX  ROUTE_COLS_MAX
#define TR_CELLS     (2 * TR_COLS_MAX)
#define TR_TRECHOS   4

enum tr_type { TR_PARALLEL, TR_SPLIT, TR_DUAL };

struct tr_trecho {
    uint8_t start, end;                     /* the columns on the line: start .. end - 1 */
    uint8_t type;                           /* enum tr_type */
    uint8_t bal;                            /* parallel: balance A/B, 0..100 (50 = both) */
    uint8_t mix;                            /* parallel: mix A/B, 0..100 (50 = both) */
    uint8_t att_a, att_b;                   /* the lanes' levels: att 0 = full, 100 = silent */
    uint8_t pan_a, pan_b;                   /* split: the lanes' pans, 0 = left .. 100 = right */
};

struct tr_route {
    uint8_t cols;                           /* the line's columns (6..12) */
    int8_t cell[PRESET_SLOTS];              /* each slot's cell, -1 = none (row * cols + col) */
    uint8_t ntrecho;
    struct tr_trecho t[TR_TRECHOS];
};

/* A cell's lane: 0 = the line, 1 + 2*i = trecho i's lane A, 2 + 2*i = its lane B; -1 = no cell. */
int tr_lane(const struct tr_route *r, int cell);

/* The cells in the order the signal passes them (lane B's cells right after their trecho's A run). */
int tr_path(const struct tr_route *r, int8_t out[TR_CELLS]);

/* The steps the engine takes: they are copied by the caller into the preset's chain_prog. 0 = the routing cannot
   be played (a trecho out of range, overlapping, a split or dual before the end of the chain, a loop). */
struct chain_prog;
int tr_program(const struct preset *p, const struct tr_route *r, struct chain_prog *out);
