/*
 * A modulator drawn as it plays (fw/preset_format.h struct preset_mod; engine/modulators.h), in the rounded style
 * (ui/theme.h), for the modulators screen (scr_mods.c: big, with a caption above; small on the overview's cards):
 *   LFO (sine, triangle, square, saws)   two cycles of its shape, the start phase marked, the point where it is
 *                                        now running along them
 *   LFO random / smooth, ENVELOPE        what it did over the last seconds, the newest on the right
 *   SEQUÊNCIA                            a bar per step, the one playing lit, the glides as ramps, one step outlined
 *   ADSR                                 its shape (stages as wide as their times, their curves), the point where
 *                                        it is now on it (at the left at rest)
 *   PICK                                 upright -60..0 dB: Softest to Hardest shaded with their lines, the input's
 *                                        level now as a bar at the right, the last pick's peak an amber line
 * No grid, no line at the point, a plain amber point; a sequence's steps as rounded bars (the one playing amber, the
 * outlined one ringed white). Nothing for a modulator that is off. mod_graph_tick keeps the history and redraws only
 * what moved (the point, its old and new place; a sequence's lit step; a history while it changes); call it at a
 * steady rate (MOD_GRAPH_TICK_MS) while the drawing is shown. mod_graph_sync redraws the whole after a change of
 * what it shows.
 */
#pragma once

#include "ui/ui_internal.h"

#define MOD_GRAPH_HIST    150               /* values kept for the scrolling drawings */
#define MOD_GRAPH_TICK_MS 40                /* 25 a second: ~6 s of history */

struct mod_graph {
    lv_obj_t *box;
    struct ui_ctx *ui;
    int mod;                                /* 0..MOD_COUNT-1 */
    int side, top, bottom;                  /* the plot's insets: left / right, above (a caption), below */
    int small;                              /* thinner lines, smaller point */
    int outline_step;                       /* SEQ: the step outlined, -1 = none */
    float hist[MOD_GRAPH_HIST];
    int hist_n, hist_at;
    uint8_t hist_type, hist_shape;          /* what the history is of (a change starts it again) */
    int dot_x, dot_y, dot_set;              /* the point where it was last drawn */
    int play;                               /* SEQ: the step lit */
    int lvl_now, lvl_pick;                  /* PICK: the meter and the last pick as drawn, dB */
    int same;                               /* histories: values in a row equal to the newest */
    int drawn_outline;
    struct preset_mod drawn;                /* the settings drawn */
};

/* The drawing in a box of its own (no border), on modulator `mod` of ui's preset; the plot `top` px from the top. */
void mod_graph_create(struct mod_graph *g, lv_obj_t *parent, int x, int y, int w, int h, struct ui_ctx *ui, int mod,
                      int top, int small);

/* The plot `side` px in from the left and right, `top` from the top and `bottom` from the bottom (redrawn whole at
   the next mod_graph_sync). */
void mod_graph_insets(struct mod_graph *g, int side, int top, int bottom);

/* Redraw the whole when what the drawing shows (the type and its shape, phase, steps, glide, an ADSR's times and
   curves) or the outlined step differ from the ones drawn: a refresh in which nothing of it changed redraws nothing. */
void mod_graph_sync(struct mod_graph *g);

/* Another modulator: the history starts again. */
void mod_graph_set_mod(struct mod_graph *g, int mod);

/* One more value in the history (when the modulator is on) and a redraw. */
void mod_graph_tick(struct mod_graph *g);

/* SEQ: the step under display point x (-1 = outside), and the value 0..100 (5 % steps) at y. */
int mod_graph_step_at(const struct mod_graph *g, int x);
int mod_graph_value_at(const struct mod_graph *g, int y);

/* PICK: the level at display y, MOD_DB_MIN..0 dB. */
int mod_graph_db_at(const struct mod_graph *g, int y);
