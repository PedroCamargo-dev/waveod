/*
 * Unified Obsidian Studio parameter card: every cell in a row shares identical label and value baselines
 * so neighboring cells never look uneven.
 *   - Continuous parameter (frac >= 0): left LVGL rotary arc + right-aligned label & value
 *   - Discrete ON/OFF switch (frac < 0, ON/OFF): left sliding LED pill switch + right-aligned label & value
 *   - Discrete selector / text (frac < 0): full-width label & value on the exact same baselines + subtle bar
 */
#pragma once

#include "lvgl.h"

struct param_cell {
    lv_obj_t *box, *card, *divider;
    lv_obj_t *arc;
    lv_obj_t *sw_bg, *sw_knob;
    lv_obj_t *track, *fill;
    lv_obj_t *label, *source, *value;
    int card_w, card_h, bar_w;
    int top_y, val_y20, val_y14;
    int mode; /* -1 = uninit, 0 = arc, 1 = on/off switch, 2 = text selector */
};

void param_cell_create(struct param_cell *c, lv_obj_t *parent, int x, int y, int w, int h,
                       const lv_font_t *value_font, int divider);

/* frac < 0 hides the arc; colours: label, value, arc/switch fill */
void param_cell_set(struct param_cell *c, const char *label, const char *source, const char *value,
                    float frac, uint32_t label_color, uint32_t value_color, uint32_t fill_color);
