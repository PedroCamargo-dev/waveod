/*
 * One parameter: value on top, a thin bar under it and the name (with the block tag) under the bar.
 * The strip's columns are PARAM_W wide with PARAM_GAP between them, centred in the area.
 */
#pragma once

#include "lvgl.h"

#define PARAM_W    131          /* the design's column, at 480 x 272 */
#define PARAM_GAP  10

struct param_cell {
    lv_obj_t *box;
    lv_obj_t *label, *source, *value;
    lv_obj_t *track, *fill;
    int pad;
    int bar_w;
    int label_y;
};

/* x of column i of n, centred between left and right */
static inline int param_cell_x(int i, int n, int left, int right)
{
    int total = n * PARAM_W + (n - 1) * PARAM_GAP;
    return left + (right - left - total) / 2 + i * (PARAM_W + PARAM_GAP);
}

/* pad >= 0 sets the space either side of the bar; pad < 0 fits it to the cell */
void param_cell_create(struct param_cell *c, lv_obj_t *parent, int x, int y, int w, int h,
                       const lv_font_t *value_font, int pad);

/* frac < 0 hides the bar; colours: label, value, bar fill (and its outline) */
void param_cell_set(struct param_cell *c, const char *label, const char *source, const char *value,
                    float frac, uint32_t label_color, uint32_t value_color, uint32_t fill_color);
