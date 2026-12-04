/*
 * 06 Models (browse), after the design's "Fluxo de uso 4,3" v2": choosing the effect of a block, or of an empty
 * slot, in three columns: category (with its icon; scrolls with the finger), type (the library's subgroup) and
 * model. Tapping a model loads it at once, so it is heard; below, the three parameters of the loaded effect
 * follow the knobs. With nothing loaded yet the knobs walk category / type / model.
 *
 * Controls: MENU turns = the model under the cursor (whole category), MENU press = load it; knobs 1-3 = the
 * parameters shown, or with nothing loaded category / type / model; EXIT or ‹ = back (the model stays).
 * Touch: tap a category, a type or a model (= load); drag a column up / down = scroll; ‹ › = parameter pages.
 * Clone: the original's captures under "Capturas", NAM captures under "NAM" with their rate at the row's end
 * ("48k" and the resampler's icon when they run through it, "44.1k" otherwise).
 *
 * ★ FAVORITOS, the first category (model/favorites.h): one list, the browsed block's category first, then by
 * category and name; the type column jumps to a category of it. "+ SALVAR ESTE BLOCO" first (the name screen),
 * then the favorites, each with its model on the right (FALTA: not on the pedal) and a star when it is its model's
 * default. Tap = into the block (or the empty slot), like a model; hold (or MENU held) = its actions in the
 * footer: RENOMEAR, ATUALIZAR (with this block), PADRÃO (the model's default on / off), APAGAR (tap twice).
 * A model with a default favorite has the star at its row's end: choosing it starts from that favorite.
 */
#include "model/favorites.h"
#include "ui/i18n.h"
#include "ui/images/icons.h"
#include "ui/theme.h"
#include "ui/ui_internal.h"
#include "ui/widgets/param_cell.h"
#include "ui/widgets/top_bar.h"
#include <string.h>
#include "platform/sdram.h"
#include "ui/sdram_code.h"           /* last: this screen runs from SDRAM */

#define AREA_Y     (UI_TOPBAR_H + 4)
#define FOOT_H     52
#define FOOT_Y     (UI_H - FOOT_H)
#define AREA_H     (FOOT_Y - 4 - AREA_Y)
/* the design's 13-14 px text is too small on the pedal: 20 px names, taller rows, fewer of them in view */
#define CAT_X      4
#define CAT_W      132
#define CAT_ROW    34
#define CAT_ROWS   7                        /* objects (one more than fit, for the partly shown one) */
#define CAT_VIS    (AREA_H / CAT_ROW)       /* rows fully in view */
#define GRP_X      (CAT_X + CAT_W + 4)
#define GRP_W      112
#define GRP_ROW    32
#define GRP_PITCH  35
#define GRP_ROWS   6
#define GRP_VIS    ((AREA_H - 6) / GRP_PITCH)
#define MOD_X      (GRP_X + GRP_W + 4)
#define MOD_W      (UI_W - 4 - MOD_X)
#define MOD_ROW    32
#define MOD_PITCH  35
#define MOD_ROWS   6
#define MOD_VIS    ((AREA_H - 6) / MOD_PITCH)
#define NAME_W     (MOD_W - 8 - 4 - 38 - 6)
#define TAG_W      48                       /* a NAM capture's rate and icon at the row's right end */
#define MAX_GROUPS 24
#define MAX_MODELS 160
#define ARROW_W    30
#define C_FRAME    0x2A2926
#define C_ITEM     0xC9C6BF
#define C_ACTIVE   0x161514
#define FAV_TAG_W  124                      /* a favorite's model at its row's right end */
#define WIDE_W     (UI_W - 4 - GRP_X)       /* the favorites' list: the type column's room too */
#define ACTIONS    4

enum { ACT_RENAME, ACT_UPDATE, ACT_DEFAULT, ACT_DELETE };

/* the favorites as listed (the browsed block's category first), read again when they change */
struct fav_row {
    int16_t key;
    int8_t menu;
    uint8_t flags, missing;
    uint32_t id;
    char name[FAV_NAME_LEN + 1];
};
static struct {
    struct fav_row row[FAVORITES];
    int n;
    int16_t keys[FAVORITES];
    int menus[LIB_MAX_MENUS], nmenus;       /* the categories in the list, in its order */
    int first[LIB_MAX_MENUS];               /* each one's first row */
} fv;                                        /* OCRAM: the SDRAM is full */

static struct {
    lv_obj_t *cat_box, *cat_rows[CAT_ROWS], *cat_bar[CAT_ROWS], *cat_icon[CAT_ROWS], *cat_name[CAT_ROWS];
    lv_obj_t *cat_track, *cat_thumb;
    lv_obj_t *grp_box, *grp_rows[GRP_ROWS], *grp_bar[GRP_ROWS], *grp_name[GRP_ROWS];
    lv_obj_t *mod_box, *mod_rows[MOD_ROWS], *mod_num[MOD_ROWS], *mod_name[MOD_ROWS];
    lv_obj_t *mod_tag[MOD_ROWS], *mod_rs[MOD_ROWS];     /* a NAM capture's rate, the resampler's icon */
    lv_obj_t *mod_star[MOD_ROWS];                       /* a default favorite */
    lv_obj_t *acts[ACTIONS], *act_text[ACTIONS];
    lv_obj_t *mod_track, *mod_thumb;
    struct param_cell params[3];
    lv_obj_t *prev, *next, *prev_icon, *next_icon, *page_text, *hint;
    int menus[LIB_MAX_MENUS], nmenus;
    int cat_top, grp_top, mod_top;          /* first row shown */
    int follow;                             /* the cursor moved: the next refresh scrolls the type and model
                                               columns to it (a drag only scrolls: the cursor may leave the view) */
    int page;
    /* the category's types and the models of the current one */
    const char *groups[MAX_GROUPS];
    int ngroups, group;
    int16_t models[MAX_MODELS];             /* catalog indices */
    int nmodels;
    /* ★ FAVORITOS */
    int fav;                                /* the favorites are shown */
    int keep_fav;                           /* back from naming one: show them again */
    int fav_cur, fav_top;                   /* cursor and first row (the save row counts) */
    int act, act_sel, act_delete;           /* favorite whose actions are shown (-1 none), the action, APAGAR asked */
    int applied;                            /* the favorite last put into the block */
    int menu_down;                          /* MENU pressed, not held yet: it acts on release */
    int wide;                               /* the model column takes the type column's place */
} s SDRAM_BSS;

/* ---------------------------------------------------------------- the catalog by type */

static const char *group_of(int menu, const struct catalog_item *item)
{
    if (menu == MENU_CLONE)                     /* the original's captures, then NAM's (engine/nam_block.c) */
        return item->block ? "NAM" : T(MSG_BROWSE_CAPTURES);
    if (menu == MENU_IR)
        return T(MSG_BROWSE_USER);
    if (catalog_is_special(menu))
        return T(MSG_BROWSE_CABS);
    return item->engine.category && item->engine.category[0] ? item->engine.category : "-";
}

static int group_index(const char *g)
{
    for (int i = 0; i < s.ngroups; i++)
        if (strcmp(s.groups[i], g) == 0)
            return i;
    return -1;
}

/* the category's types, the type of the cursor, and that type's models */
static void build(struct ui_ctx *ui)
{
    const struct catalog *cat = &ui->rig->cat;
    int n = catalog_count(cat, ui->browse_menu);
    s.ngroups = 0;
    const char *cursor_group = 0;
    for (int k = 0; k < n; k++) {
        struct catalog_item item;
        if (catalog_item(cat, ui->browse_menu, k, &item) != 0)
            continue;
        const char *g = group_of(ui->browse_menu, &item);
        if (group_index(g) < 0 && s.ngroups < MAX_GROUPS)
            s.groups[s.ngroups++] = g;
        if (k == ui->browse_index)
            cursor_group = g;
    }
    if (cursor_group)
        s.group = group_index(cursor_group);
    if (s.group < 0 || s.group >= s.ngroups)
        s.group = 0;
    s.nmodels = 0;
    for (int k = 0; k < n && s.nmodels < MAX_MODELS; k++) {
        struct catalog_item item;
        if (catalog_item(cat, ui->browse_menu, k, &item) == 0 && s.ngroups &&
            strcmp(group_of(ui->browse_menu, &item), s.groups[s.group]) == 0)
            s.models[s.nmodels++] = (int16_t)k;
    }
}

static int loaded_slot(const struct ui_ctx *ui)
{
    return ui->browse_slot >= 0 && rig_slot_used(ui->rig, ui->browse_slot) ? ui->browse_slot : -1;
}

/* the model is the one in the block being browsed for */
static int loaded_here(const struct ui_ctx *ui, int menu, int k)
{
    struct catalog_item item;
    int slot = loaded_slot(ui);
    return slot >= 0 && catalog_item(&ui->rig->cat, menu, k, &item) == 0 && ui->rig->preset.slot[slot].id == item.id;
}

/* the category column: ★ FAVORITOS at 0, then the categories */
static int menu_pos(const struct ui_ctx *ui)
{
    if (s.fav)
        return 0;
    for (int i = 0; i < s.nmenus; i++)
        if (s.menus[i] == ui->browse_menu)
            return i + 1;
    return 1;
}

/* the first row shown, inside the list */
static void clamp_top(int *top, int rows, int total)
{
    if (*top > total - rows)
        *top = total - rows;
    if (*top < 0)
        *top = 0;
}

static void keep_visible(int *top, int cur, int rows, int total)
{
    if (cur < *top)
        *top = cur;
    if (cur > *top + rows - 1)
        *top = cur - rows + 1;
    if (*top > total - rows)
        *top = total - rows;
    if (*top < 0)
        *top = 0;
}

static void fav_load(struct ui_ctx *ui);

static void set_menu(struct ui_ctx *ui, int i)
{
    i = i < 0 ? 0 : i > s.nmenus ? s.nmenus : i;
    s.act = -1;
    if (i == 0) {
        if (!s.fav) {
            s.fav = 1;
            s.fav_cur = s.fav_top = 0;
            fav_load(ui);
        }
        s.follow = 1;
        ui->rev++;
        return;
    }
    i--;
    if (s.fav) {
        s.fav = 0;
        s.group = -1;
    }
    if (s.menus[i] != ui->browse_menu) {
        ui->browse_menu = s.menus[i];
        ui->browse_index = 0;
        s.group = 0;
        s.grp_top = s.mod_top = 0;
    }
    s.follow = 1;
    ui->rev++;
}

static void set_group(struct ui_ctx *ui, int g)
{
    g = g < 0 ? 0 : g >= s.ngroups ? s.ngroups - 1 : g;
    s.group = g;
    /* the cursor goes to the type's first model */
    int n = catalog_count(&ui->rig->cat, ui->browse_menu);
    for (int k = 0; k < n; k++) {
        struct catalog_item item;
        if (catalog_item(&ui->rig->cat, ui->browse_menu, k, &item) == 0 &&
            strcmp(group_of(ui->browse_menu, &item), s.groups[g]) == 0) {
            ui->browse_index = k;
            break;
        }
    }
    s.mod_top = 0;
    s.follow = 1;
    ui->rev++;
}

static void set_index(struct ui_ctx *ui, int i)
{
    int n = catalog_count(&ui->rig->cat, ui->browse_menu);
    i = i >= n ? n - 1 : i;
    i = i < 0 ? 0 : i;
    if (i != ui->browse_index) {
        ui->browse_index = i;
        ui->rev++;
    }
    s.follow = 1;
}

/* ---------------------------------------------------------------- ★ FAVORITOS */

/* the browsed block, when it can be saved as a favorite */
static int fav_block(const struct ui_ctx *ui)
{
    int slot = loaded_slot(ui);
    return slot >= 0 && !rig_is_routing(ui->rig, slot) ? slot : -1;
}

static int fav_save_row(const struct ui_ctx *ui)
{
    return fav_block(ui) >= 0;
}

static int fav_total(const struct ui_ctx *ui)
{
    return fav_save_row(ui) + fv.n;
}

static const struct fav_row *fav_at(const struct ui_ctx *ui, int i)
{
    i -= fav_save_row(ui);
    return i >= 0 && i < fv.n ? &fv.row[i] : 0;
}

static int fav_row_of(const struct ui_ctx *ui, int key)
{
    for (int i = 0; i < fv.n; i++)
        if (fv.row[i].key == key)
            return i + fav_save_row(ui);
    return -1;
}

/* read the favorites again: the browsed block's category first, then by category and name */
static void fav_load(struct ui_ctx *ui)
{
    static struct favorite f;
    int n = favorites_list(fv.keys, FAVORITES), slot = loaded_slot(ui);
    int mine = slot >= 0 ? ui->rig->preset.slot[slot].menu : -1;
    fv.n = 0;
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < n; i++) {
            if (favorites_get(fv.keys[i], &f) != 0 || (f.menu == mine) != (pass == 0))
                continue;
            struct fav_row *r = &fv.row[fv.n++];
            int menu = f.menu, index;
            r->key = fv.keys[i];
            r->menu = f.menu;
            r->flags = f.flags;
            r->id = f.id;
            r->missing = catalog_resolve(&ui->rig->cat, &menu, f.id, &index) != RESOLVE_EXACT;
            memcpy(r->name, f.name, sizeof r->name);
        }
    fv.nmenus = 0;
    for (int i = 0; i < fv.n && fv.nmenus < LIB_MAX_MENUS; i++)
        if (!fv.nmenus || fv.menus[fv.nmenus - 1] != fv.row[i].menu) {
            fv.menus[fv.nmenus] = fv.row[i].menu;
            fv.first[fv.nmenus++] = i;
        }
}

/* the model (menu, id) has a default favorite */
static int fav_default(int menu, uint32_t id)
{
    for (int i = 0; i < fv.n; i++)
        if ((fv.row[i].flags & FAV_DEFAULT) && fv.row[i].menu == menu && fv.row[i].id == id)
            return 1;
    return 0;
}

static void say(uint16_t msg, const char *name)
{
    char text[64];
    lv_snprintf(text, sizeof text, T(msg), name);
    ui_toast(text);
}

/* the browsed block is chain position pos's: the screens follow it */
static void took_slot(struct ui_ctx *ui, int slot)
{
    ui->browse_slot = slot;
    ui->browse_cell = -1;
    for (int pos = 0; pos < ui->rig->preset.count; pos++)
        if (ui->rig->preset.order[pos] == slot)
            ui->browse_pos = ui->sel = pos;
    ui->edit_row = 0;
}

/* row i: the save row names the block as a new favorite, a favorite goes into the block (or the empty slot) */
static void fav_activate(struct ui_ctx *ui, int i)
{
    static struct favorite f;
    const struct fav_row *row = fav_at(ui, i);
    if (!row) {
        if (fav_save_row(ui) && i == 0) {
            s.keep_fav = 1;
            ui_name_favorite(fav_block(ui), -1);
        }
        return;
    }
    if (favorites_get(row->key, &f) != 0)
        return;
    if (row->missing) {
        say(MSG_FAV_MISSING, f.name);
        return;
    }
    struct rig *rig = ui->rig;
    int key = row->key, slot = loaded_slot(ui), res = -1;
    if (slot >= 0) {
        res = rig_favorite_apply(rig, &f, slot, -1);
    } else if (ui->browse_cell >= 0) {
        res = rig_favorite_apply(rig, &f, -1, ui->browse_cell);
        if (res >= 0)
            took_slot(ui, res);
    } else {
        int menu = f.menu, index = 0;
        if (catalog_resolve(&rig->cat, &menu, f.id, &index) == RESOLVE_EXACT &&
            rig_insert(rig, ui->browse_pos, menu, index) == 0) {
            took_slot(ui, rig->preset.order[ui->browse_pos]);
            res = rig_favorite_apply(rig, &f, ui->browse_slot, -1);
        }
    }
    if (res >= 0) {
        slot = loaded_slot(ui);
        ui->browse_menu = rig->preset.slot[slot].menu;
        ui->browse_index = rig->preset.slot[slot].index;
        s.applied = key;
        s.page = 0;
        fav_load(ui);                       /* the block's category first now */
        s.fav_cur = fav_row_of(ui, key);
        s.follow = 1;
    }
    ui_changed();
}

static void act_open(struct ui_ctx *ui, int i)
{
    const struct fav_row *row = fav_at(ui, i);
    if (!row)
        return;
    s.act = row->key;
    s.act_sel = 0;
    s.act_delete = 0;
    s.fav_cur = i;
    ui->rev++;
}

static void act_close(struct ui_ctx *ui)
{
    s.act = -1;
    s.act_delete = 0;
    ui->rev++;
}

static void act_run(struct ui_ctx *ui, int a)
{
    static struct favorite f, g;
    int key = s.act;
    if (key < 0 || favorites_get(key, &f) != 0) {
        act_close(ui);
        return;
    }
    switch (a) {
    case ACT_RENAME:
        act_close(ui);
        s.keep_fav = 1;
        ui_name_favorite(-1, key);
        return;
    case ACT_UPDATE: {
        int slot = fav_block(ui);
        if (slot < 0 || rig_favorite_of(ui->rig, slot, f.name, &g) != 0)
            return;
        if ((f.flags & FAV_DEFAULT) && g.menu == f.menu && g.id == f.id)
            g.flags |= FAV_DEFAULT;         /* still the model's default */
        say(favorites_put(key, &g) ? MSG_FAV_SAVE_FAILED : MSG_FAV_UPDATED, f.name);
        break;
    }
    case ACT_DEFAULT:
        f.flags ^= FAV_DEFAULT;
        if (favorites_put(key, &f))
            say(MSG_FAV_SAVE_FAILED, f.name);
        else
            say((f.flags & FAV_DEFAULT) ? MSG_FAV_DEFAULT_ON : MSG_FAV_DEFAULT_OFF, f.name);
        break;
    case ACT_DELETE:
        if (!s.act_delete) {
            s.act_delete = 1;               /* asked: a second tap deletes */
            ui->rev++;
            return;
        }
        favorites_delete(key);
        say(MSG_FAV_DELETED, f.name);
        if (s.applied == key)
            s.applied = -1;
        break;
    default:
        return;
    }
    act_close(ui);
    fav_load(ui);
    int total = fav_total(ui);
    if (s.fav_cur >= total)
        s.fav_cur = total - 1;
    ui_changed();
}

/* into the chain at once; a new block is placed the first time and replaced from then on */
static void load(struct ui_ctx *ui)
{
    if (loaded_here(ui, ui->browse_menu, ui->browse_index))
        return;                                 /* loading it again would reset its parameters */
    if (ui->browse_slot >= 0) {
        rig_replace(ui->rig, ui->browse_slot, ui->browse_menu, ui->browse_index);
    } else if (ui->browse_cell >= 0) {
        int slot = rig_place(ui->rig, ui->browse_cell, ui->browse_menu, ui->browse_index);
        if (slot >= 0) {
            ui->browse_slot = slot;
            ui->browse_cell = -1;
            for (int pos = 0; pos < ui->rig->preset.count; pos++)
                if (ui->rig->preset.order[pos] == slot)
                    ui->browse_pos = ui->sel = pos;
            ui->edit_row = 0;
        }
    } else if (rig_insert(ui->rig, ui->browse_pos, ui->browse_menu, ui->browse_index) == 0) {
        ui->browse_slot = ui->rig->preset.order[ui->browse_pos];
        ui->sel = ui->browse_pos;
        ui->edit_row = 0;
    }
    s.page = 0;
    ui_changed();
}

/* ---------------------------------------------------------------- touch */

/* a column: tap = the row under the finger, drag = scroll by rows */
static int column_touch(const struct gesture *g, int *top, int pitch, int y0, int rows, int total)
{
    static int base;
    if (g->kind == GESTURE_DRAG && g->vertical) {
        if (g->first)
            base = *top;
        int t = base - g->dy / pitch;
        t = t > total - rows ? total - rows : t;
        *top = t < 0 ? 0 : t;
        return -2;
    }
    if (g->kind != GESTURE_TAP)
        return -1;
    int i = *top + (g->y - y0) / pitch;
    return i >= 0 && i < total ? i : -1;
}

static void on_cats(struct ui_ctx *ui, const struct gesture *g)
{
    int i = column_touch(g, &s.cat_top, CAT_ROW, AREA_Y + 1, CAT_VIS, s.nmenus + 1);
    if (i >= 0)
        set_menu(ui, i);
    else if (i == -2)
        ui->rev++;
}

static void on_groups(struct ui_ctx *ui, const struct gesture *g)
{
    if (s.fav) {                            /* a category of the list: its first favorite */
        int i = column_touch(g, &s.grp_top, GRP_PITCH, AREA_Y + 3, GRP_VIS, fv.nmenus);
        if (i >= 0) {
            s.fav_cur = fv.first[i] + fav_save_row(ui);
            s.fav_top = s.fav_cur;
            s.follow = 1;
        }
        if (i != -1)
            ui->rev++;
        return;
    }
    int i = column_touch(g, &s.grp_top, GRP_PITCH, AREA_Y + 3, GRP_VIS, s.ngroups);
    if (i >= 0)
        set_group(ui, i);
    else if (i == -2)
        ui->rev++;
}

static void on_models(struct ui_ctx *ui, const struct gesture *g)
{
    if (s.fav) {
        if (g->kind == GESTURE_LONG) {
            act_open(ui, s.fav_top + (g->y - AREA_Y - 3) / MOD_PITCH);
            return;
        }
        int i = column_touch(g, &s.fav_top, MOD_PITCH, AREA_Y + 3, MOD_VIS, fav_total(ui));
        if (i >= 0) {
            if (s.act >= 0)
                act_close(ui);
            s.fav_cur = i;
            fav_activate(ui, i);
        } else if (i == -2) {
            ui->rev++;
        }
        return;
    }
    int i = column_touch(g, &s.mod_top, MOD_PITCH, AREA_Y + 3, MOD_VIS, s.nmodels);
    if (i >= 0) {
        set_index(ui, s.models[i]);
        load(ui);
    } else if (i == -2) {
        ui->rev++;
    }
}

static void on_act(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_TAP) {
        s.act_sel = g->tag;
        act_run(ui, g->tag);
    }
}

static int param_total(const struct ui_ctx *ui)
{
    int slot = loaded_slot(ui);
    return slot >= 0 ? rig_param_count(ui->rig, slot) : 0;
}

static int pages(const struct ui_ctx *ui)
{
    int n = param_total(ui);
    return n > 3 ? (n + 2) / 3 : 1;
}

static void on_param(struct ui_ctx *ui, const struct gesture *g)
{
    int k = s.page * 3 + g->tag;
    if (g->kind == GESTURE_DRAG && k < param_total(ui))
        ui_param_drag(ui, loaded_slot(ui), k, g);
}

static void on_page(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind != GESTURE_TAP)
        return;
    int n = pages(ui), p = s.page + (g->tag ? 1 : -1);
    s.page = p < 0 ? 0 : p >= n ? n - 1 : p;
    ui->rev++;
}

/* ---------------------------------------------------------------- drawing */

static lv_obj_t *frame(lv_obj_t *root, int x, int w, uint32_t border)
{
    lv_obj_t *o = theme_box(root, x, AREA_Y, w, AREA_H, C_BG);
    lv_obj_set_style_radius(o, 4, 0);
    lv_obj_set_style_border_width(o, 1, 0);
    lv_obj_set_style_border_color(o, rgb(border), 0);
    lv_obj_set_style_clip_corner(o, 1, 0);
    return o;
}

static void create(struct ui_ctx *ui, lv_obj_t *root)
{
    (void)ui;
    s.wide = 0;                             /* the objects below are laid out narrow */
    /* categories */
    s.cat_box = frame(root, CAT_X, CAT_W, C_FRAME);
    gesture_bind(s.cat_box, on_cats, 0);
    for (int i = 0; i < CAT_ROWS; i++) {
        lv_obj_t *r = theme_box(s.cat_box, 1, 1 + i * CAT_ROW, CAT_W - 2 - 4, CAT_ROW, C_BG);
        lv_obj_set_style_bg_opa(r, LV_OPA_TRANSP, 0);
        s.cat_rows[i] = r;
        s.cat_bar[i] = theme_box(r, 0, 0, 3, CAT_ROW, C_BG);
        s.cat_icon[i] = theme_icon(r, 0, C_LABEL);
        lv_obj_align(s.cat_icon[i], LV_ALIGN_LEFT_MID, 9, 0);
        s.cat_name[i] = theme_label(r, &font_value_20, C_ITEM, 0);
        lv_obj_set_width(s.cat_name[i], CAT_W - 2 - 4 - 36 - 2);
        lv_label_set_long_mode(s.cat_name[i], LV_LABEL_LONG_DOT);
        lv_obj_align(s.cat_name[i], LV_ALIGN_LEFT_MID, 36, 0);
    }
    s.cat_track = theme_box(s.cat_box, CAT_W - 4, 1, 2, AREA_H - 2, C_LINE);
    s.cat_thumb = theme_box(s.cat_track, 0, 0, 2, 10, C_OFF);

    /* types */
    s.grp_box = frame(root, GRP_X, GRP_W, C_FRAME);
    gesture_bind(s.grp_box, on_groups, 0);
    for (int i = 0; i < GRP_ROWS; i++) {
        lv_obj_t *r = theme_box(s.grp_box, 3, 3 + i * GRP_PITCH, GRP_W - 8, GRP_ROW, C_BG);
        lv_obj_set_style_radius(r, 3, 0);
        s.grp_rows[i] = r;
        s.grp_bar[i] = theme_box(r, 0, 4, 3, GRP_ROW - 8, C_BG);
        s.grp_name[i] = theme_label(r, &font_value_20, C_ITEM, 0);
        lv_obj_set_width(s.grp_name[i], GRP_W - 8 - 16);
        lv_label_set_long_mode(s.grp_name[i], LV_LABEL_LONG_DOT);
        lv_obj_align(s.grp_name[i], LV_ALIGN_LEFT_MID, 8, 0);
    }

    /* models */
    s.mod_box = frame(root, MOD_X, MOD_W, C_FRAME);
    gesture_bind(s.mod_box, on_models, 0);
    for (int i = 0; i < MOD_ROWS; i++) {
        lv_obj_t *r = theme_box(s.mod_box, 3, 3 + i * MOD_PITCH, MOD_W - 8 - 4, MOD_ROW, C_BG);
        lv_obj_set_style_radius(r, 3, 0);
        lv_obj_set_style_border_width(r, 2, 0);
        s.mod_rows[i] = r;
        s.mod_num[i] = theme_label(r, &font_body_14, C_OFF, 0);
        lv_obj_align(s.mod_num[i], LV_ALIGN_LEFT_MID, 8, 0);
        s.mod_name[i] = theme_label(r, &font_value_20, C_ITEM, 0);
        lv_obj_set_width(s.mod_name[i], NAME_W);
        lv_label_set_long_mode(s.mod_name[i], LV_LABEL_LONG_DOT);
        lv_obj_align(s.mod_name[i], LV_ALIGN_LEFT_MID, 36, 0);
        s.mod_tag[i] = theme_label(r, &font_label_12, C_LABEL, 0);
        lv_label_set_long_mode(s.mod_tag[i], LV_LABEL_LONG_DOT);
        s.mod_rs[i] = theme_icon(r, &icon_resample, C_LABEL);
        s.mod_star[i] = theme_icon(r, &icon_star, C_ACCENT);
        lv_obj_add_flag(s.mod_star[i], LV_OBJ_FLAG_HIDDEN);
    }
    s.mod_track = theme_box(s.mod_box, MOD_W - 5, 3, 2, AREA_H - 6, C_LINE);
    s.mod_thumb = theme_box(s.mod_track, 0, 0, 2, 10, C_OFF);

    /* parameters of the loaded effect, or the hint */
    theme_box(root, 0, FOOT_Y, UI_W, 1, C_LINE);
    s.prev = theme_box(root, 0, FOOT_Y + 1, ARROW_W, FOOT_H - 1, C_BG);
    s.prev_icon = theme_icon(s.prev, &icon_prev_16, C_TEXT);
    lv_obj_center(s.prev_icon);
    gesture_bind(s.prev, on_page, 0);
    for (int i = 0; i < 3; i++) {
        param_cell_create(&s.params[i], root, param_cell_x(i, 3, ARROW_W, UI_W - ARROW_W), FOOT_Y + 1, PARAM_W,
                          FOOT_H - 1, &font_value_14, 0);
        gesture_bind(s.params[i].box, on_param, i);
    }
    s.next = theme_box(root, UI_W - ARROW_W, FOOT_Y + 1, ARROW_W, FOOT_H - 1, C_BG);
    s.next_icon = theme_icon(s.next, &icon_next_16, C_TEXT);
    lv_obj_align(s.next_icon, LV_ALIGN_CENTER, 0, -6);
    s.page_text = theme_label(s.next, &font_label_12, C_OFF, 0);
    gesture_bind(s.next, on_page, 1);
    s.hint = theme_label(root, &font_body_14, C_LABEL, 0);
    lv_obj_set_pos(s.hint, 14, FOOT_Y + (FOOT_H - 18) / 2);

    /* a favorite's actions, over the parameters */
    for (int i = 0; i < ACTIONS; i++) {
        int x = 6 + i * (UI_W - 12) / ACTIONS;
        lv_obj_t *b = theme_box(root, x, FOOT_Y + 8, (UI_W - 12) / ACTIONS - 6, FOOT_H - 14, C_BG);
        lv_obj_set_style_radius(b, 3, 0);
        lv_obj_set_style_border_width(b, 2, 0);
        lv_obj_set_style_outline_color(b, rgb(C_TEXT), 0);
        lv_obj_set_style_outline_pad(b, 2, 0);
        s.acts[i] = b;
        s.act_text[i] = theme_label(b, &font_tag_12, C_TEXT, 1);
        lv_obj_center(s.act_text[i]);
        gesture_bind(b, on_act, i);
        lv_obj_add_flag(b, LV_OBJ_FLAG_HIDDEN);
    }
}

static void enter(struct ui_ctx *ui)
{
    s.nmenus = ui_menus(ui, s.menus);
    s.fav = s.keep_fav;                     /* back from naming a favorite: the favorites again */
    s.keep_fav = 0;
    s.act = -1;
    if (!s.fav)
        s.applied = -1;
    fav_load(ui);
    if (s.fav && s.fav_cur >= fav_total(ui))
        s.fav_cur = fav_total(ui) - 1;
    int slot = loaded_slot(ui);
    if (slot >= 0) {
        ui->browse_menu = ui->rig->preset.slot[slot].menu;
        ui->browse_index = ui->rig->preset.slot[slot].index;
        if (ui->browse_index < 0)                   /* an effect of waveod's not installed */
            ui->browse_index = 0;
    } else if (catalog_count(&ui->rig->cat, ui->browse_menu) < 1) {
        ui->browse_menu = MENU_DRV;
        ui->browse_index = 0;
    }
    s.page = 0;
    s.group = -1;
    s.cat_top = menu_pos(ui) - 3;                   /* the category near the middle of its column */
    keep_visible(&s.cat_top, menu_pos(ui), CAT_VIS, s.nmenus + 1);
    s.grp_top = s.mod_top = 0;
    s.follow = 1;                                   /* the loaded model in view */
}

static void thumb(lv_obj_t *track, lv_obj_t *t, int top, int rows, int total, int h)
{
    if (total <= rows) {
        lv_obj_add_flag(track, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    lv_obj_clear_flag(track, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_height(t, h * rows / total);
    lv_obj_set_y(t, h * top / total);
}

/* model row i: a NAM capture's rate at its right end, with the resampler's icon when it runs at 48 kHz */
static void mod_tag(struct ui_ctx *ui, int i, int k, uint32_t color)
{
    enum clone_kind kind = ui->browse_menu == MENU_CLONE ? catalog_clone_kind(&ui->rig->cat, k) : CLONE_ORIGINAL;
    lv_obj_set_width(s.mod_name[i], kind == CLONE_ORIGINAL ? NAME_W : NAME_W - TAG_W);
    if (kind == CLONE_ORIGINAL) {
        lv_obj_add_flag(s.mod_tag[i], LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(s.mod_rs[i], LV_OBJ_FLAG_HIDDEN);
        return;
    }
    lv_obj_clear_flag(s.mod_tag[i], LV_OBJ_FLAG_HIDDEN);
    theme_set_text(s.mod_tag[i], kind == CLONE_NAM_48K ? "48k" : "44.1k");
    theme_set_color(s.mod_tag[i], color);
    lv_obj_align(s.mod_tag[i], LV_ALIGN_RIGHT_MID, -6, 0);
    if (kind == CLONE_NAM_48K) {
        lv_obj_clear_flag(s.mod_rs[i], LV_OBJ_FLAG_HIDDEN);
        theme_set_icon(s.mod_rs[i], &icon_resample, color);
        lv_obj_align_to(s.mod_rs[i], s.mod_tag[i], LV_ALIGN_OUT_LEFT_MID, -3, 0);
    } else {
        lv_obj_add_flag(s.mod_rs[i], LV_OBJ_FLAG_HIDDEN);
    }
}

static void refresh_cats(struct ui_ctx *ui)
{
    for (int i = 0; i < CAT_ROWS; i++) {
        int k = s.cat_top + i;
        lv_obj_t *r = s.cat_rows[i];
        if (k > s.nmenus) {
            lv_obj_add_flag(r, LV_OBJ_FLAG_HIDDEN);
            continue;
        }
        int m = k ? s.menus[k - 1] : -1, act = k ? !s.fav && m == ui->browse_menu : s.fav;
        uint32_t c = k ? theme_menu_color(m) : C_ACCENT;
        lv_obj_clear_flag(r, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_style_bg_opa(r, act ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
        theme_set_bg(r, k ? theme_menu_dim(m) : C_ACTIVE);
        lv_obj_set_style_bg_opa(s.cat_bar[i], act ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
        theme_set_bg(s.cat_bar[i], c);
        theme_set_icon(s.cat_icon[i], k ? ui_menu_icon(m, 20) : &icon_star_20, act ? c : C_LABEL);
        theme_set_text(s.cat_name[i], k ? ui_menu_name(m) : T(MSG_BROWSE_FAVORITES));
        theme_set_color(s.cat_name[i], act ? c : C_ITEM);
    }
    thumb(s.cat_track, s.cat_thumb, s.cat_top, CAT_VIS, s.nmenus + 1, AREA_H - 2);
}

/* the favorites take the type column's room too (the knob 2 still steps through their categories) */
static void layout(int wide)
{
    if (wide == s.wide)
        return;
    s.wide = wide;
    int w = wide ? WIDE_W : MOD_W;
    if (wide)
        lv_obj_add_flag(s.grp_box, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_clear_flag(s.grp_box, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_pos(s.mod_box, wide ? GRP_X : MOD_X, AREA_Y);
    lv_obj_set_width(s.mod_box, w);
    for (int i = 0; i < MOD_ROWS; i++)
        lv_obj_set_width(s.mod_rows[i], w - 8 - 4);
    lv_obj_set_x(s.mod_track, w - 5);
}

/* the model column lists the favorites */
static void refresh_favs(struct ui_ctx *ui)
{
    int total = fav_total(ui), save = fav_save_row(ui), slot = loaded_slot(ui);
    if (s.fav_cur >= total)
        s.fav_cur = total - 1;
    if (s.fav_cur < 0)
        s.fav_cur = 0;
    const struct fav_row *cur = fav_at(ui, s.fav_cur);
    int cur_menu = cur ? cur->menu : -1, group = 0;
    for (int g = 0; g < fv.nmenus; g++)
        if (fv.menus[g] == cur_menu)
            group = g;
    if (s.follow)
        keep_visible(&s.grp_top, group, GRP_VIS, fv.nmenus);
    else
        clamp_top(&s.grp_top, GRP_VIS, fv.nmenus);
    for (int i = 0; i < GRP_ROWS; i++) {
        int g = s.grp_top + i;
        lv_obj_t *r = s.grp_rows[i];
        if (g >= fv.nmenus) {
            lv_obj_add_flag(r, LV_OBJ_FLAG_HIDDEN);
            continue;
        }
        int act = cur && g == group;
        uint32_t c = theme_menu_color(fv.menus[g]);
        lv_obj_clear_flag(r, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_style_bg_opa(r, act ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
        theme_set_bg(r, C_ACTIVE);
        lv_obj_set_style_bg_opa(s.grp_bar[i], act ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
        theme_set_bg(s.grp_bar[i], c);
        theme_set_text(s.grp_name[i], ui_menu_name(fv.menus[g]));
        theme_set_color(s.grp_name[i], act ? c : C_ITEM);
    }

    lv_obj_set_style_border_color(s.mod_box, rgb(C_ACCENT), 0);
    if (s.follow)
        keep_visible(&s.fav_top, s.fav_cur, MOD_VIS, total);
    else
        clamp_top(&s.fav_top, MOD_VIS, total);
    s.follow = 0;
    for (int i = 0; i < MOD_ROWS; i++) {
        int j = s.fav_top + i;
        lv_obj_t *r = s.mod_rows[i];
        lv_obj_add_flag(s.mod_rs[i], LV_OBJ_FLAG_HIDDEN);
        if (j >= total) {
            lv_obj_add_flag(r, LV_OBJ_FLAG_HIDDEN);
            continue;
        }
        lv_obj_clear_flag(r, LV_OBJ_FLAG_HIDDEN);
        const struct fav_row *row = fav_at(ui, j);
        int cursor = j == s.fav_cur, acting = row && row->key == s.act;
        if (!row) {                         /* + SALVAR ESTE BLOCO */
            lv_obj_set_style_bg_opa(r, LV_OPA_TRANSP, 0);
            lv_obj_set_style_border_opa(r, cursor ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
            theme_set_border(r, C_ACCENT);
            theme_set_text(s.mod_num[i], "");
            lv_obj_set_width(s.mod_name[i], WIDE_W - 30);
            theme_set_text(s.mod_name[i], T(MSG_BROWSE_FAV_SAVE));
            theme_set_color(s.mod_name[i], C_ACCENT);
            lv_obj_align(s.mod_name[i], LV_ALIGN_LEFT_MID, 8, 0);
            lv_obj_add_flag(s.mod_tag[i], LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(s.mod_star[i], LV_OBJ_FLAG_HIDDEN);
            continue;
        }
        uint32_t col = theme_menu_color(row->menu);
        int on = slot >= 0 && row->key == s.applied;
        char num[8], model[32] = "";
        lv_snprintf(num, sizeof num, "%02d.", j - save + 1);
        lv_obj_set_style_bg_opa(r, on ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
        theme_set_bg(r, theme_menu_dim(row->menu));
        lv_obj_set_style_border_opa(r, on || cursor || acting ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
        theme_set_border(r, acting ? C_ACCENT : on ? col : C_OFF);
        theme_set_text(s.mod_num[i], num);
        theme_set_color(s.mod_num[i], on ? col : C_OFF);
        lv_obj_set_width(s.mod_name[i], WIDE_W - 12 - 36 - FAV_TAG_W - 8);
        lv_obj_align(s.mod_name[i], LV_ALIGN_LEFT_MID, 36, 0);
        theme_set_text(s.mod_name[i], row->name);
        theme_set_color(s.mod_name[i], row->missing ? C_OFF : on ? C_TEXT : C_ITEM);
        if (row->missing) {
            lv_snprintf(model, sizeof model, "%s", T(MSG_BROWSE_FAV_MISSING));
        } else {
            struct catalog_item item;
            int menu = row->menu, index;
            if (catalog_resolve(&ui->rig->cat, &menu, row->id, &index) == RESOLVE_EXACT &&
                catalog_item(&ui->rig->cat, menu, index, &item) == 0)
                lv_snprintf(model, sizeof model, "%s", item.name);
        }
        int star = (row->flags & FAV_DEFAULT) != 0;
        lv_obj_clear_flag(s.mod_tag[i], LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_width(s.mod_tag[i], FAV_TAG_W - (star ? 20 : 0));
        theme_set_text(s.mod_tag[i], model);
        theme_set_color(s.mod_tag[i], row->missing ? C_CLIP : on ? col : C_LABEL);
        lv_obj_align(s.mod_tag[i], LV_ALIGN_RIGHT_MID, star ? -24 : -6, 0);
        if (star) {
            lv_obj_clear_flag(s.mod_star[i], LV_OBJ_FLAG_HIDDEN);
            lv_obj_align(s.mod_star[i], LV_ALIGN_RIGHT_MID, -5, 0);
        } else {
            lv_obj_add_flag(s.mod_star[i], LV_OBJ_FLAG_HIDDEN);
        }
    }
    thumb(s.mod_track, s.mod_thumb, s.fav_top, MOD_VIS, total, AREA_H - 6);
}

static void refresh_columns(struct ui_ctx *ui)
{
    uint32_t col = theme_menu_color(ui->browse_menu), dim = theme_menu_dim(ui->browse_menu);
    refresh_cats(ui);
    layout(s.fav);
    if (s.fav) {
        refresh_favs(ui);
        return;
    }

    if (s.follow)
        keep_visible(&s.grp_top, s.group, GRP_VIS, s.ngroups);
    else
        clamp_top(&s.grp_top, GRP_VIS, s.ngroups);
    for (int i = 0; i < GRP_ROWS; i++) {
        int g = s.grp_top + i;
        lv_obj_t *r = s.grp_rows[i];
        if (g >= s.ngroups) {
            lv_obj_add_flag(r, LV_OBJ_FLAG_HIDDEN);
            continue;
        }
        int act = g == s.group;
        lv_obj_clear_flag(r, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_style_bg_opa(r, act ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
        theme_set_bg(r, C_ACTIVE);
        lv_obj_set_style_bg_opa(s.grp_bar[i], act ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
        theme_set_bg(s.grp_bar[i], col);
        theme_set_text(s.grp_name[i], s.groups[g]);
        theme_set_color(s.grp_name[i], act ? col : C_ITEM);
    }

    lv_obj_set_style_border_color(s.mod_box, rgb(col), 0);
    int cur = 0;
    for (int i = 0; i < s.nmodels; i++)
        if (s.models[i] == ui->browse_index)
            cur = i;
    if (s.follow)
        keep_visible(&s.mod_top, cur, MOD_VIS, s.nmodels);
    else
        clamp_top(&s.mod_top, MOD_VIS, s.nmodels);
    s.follow = 0;
    for (int i = 0; i < MOD_ROWS; i++) {
        int j = s.mod_top + i;
        lv_obj_t *r = s.mod_rows[i];
        struct catalog_item item;
        if (j >= s.nmodels || catalog_item(&ui->rig->cat, ui->browse_menu, s.models[j], &item) != 0) {
            lv_obj_add_flag(r, LV_OBJ_FLAG_HIDDEN);
            continue;
        }
        int on = loaded_here(ui, ui->browse_menu, s.models[j]), cursor = s.models[j] == ui->browse_index;
        char num[8];
        lv_snprintf(num, sizeof num, "%02d.", j + 1);
        lv_obj_clear_flag(r, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_style_bg_opa(r, on ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
        theme_set_bg(r, dim);
        lv_obj_set_style_border_opa(r, on || cursor ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
        theme_set_border(r, on ? col : C_OFF);
        theme_set_text(s.mod_num[i], num);
        theme_set_color(s.mod_num[i], on ? col : C_OFF);
        lv_obj_align(s.mod_name[i], LV_ALIGN_LEFT_MID, 36, 0);
        theme_set_text(s.mod_name[i], item.name);
        theme_set_color(s.mod_name[i], on ? C_TEXT : C_ITEM);
        lv_obj_set_width(s.mod_tag[i], LV_SIZE_CONTENT);
        mod_tag(ui, i, s.models[j], on ? col : C_LABEL);
        /* a default favorite: the star at the row's end (before a NAM capture's rate) */
        if (fav_default(ui->browse_menu, item.id)) {
            lv_obj_clear_flag(s.mod_star[i], LV_OBJ_FLAG_HIDDEN);
            lv_obj_t *after = !lv_obj_has_flag(s.mod_rs[i], LV_OBJ_FLAG_HIDDEN) ? s.mod_rs[i]
                              : !lv_obj_has_flag(s.mod_tag[i], LV_OBJ_FLAG_HIDDEN) ? s.mod_tag[i] : 0;
            if (after)
                lv_obj_align_to(s.mod_star[i], after, LV_ALIGN_OUT_LEFT_MID, -4, 0);
            else
                lv_obj_align(s.mod_star[i], LV_ALIGN_RIGHT_MID, -6, 0);
            lv_obj_set_width(s.mod_name[i], (lv_obj_has_flag(s.mod_tag[i], LV_OBJ_FLAG_HIDDEN) ? NAME_W : NAME_W - TAG_W) - 20);
        } else {
            lv_obj_add_flag(s.mod_star[i], LV_OBJ_FLAG_HIDDEN);
        }
    }
    thumb(s.mod_track, s.mod_thumb, s.mod_top, MOD_VIS, s.nmodels, AREA_H - 6);
}

/* a favorite's actions in place of the parameters */
static int refresh_actions(struct ui_ctx *ui)
{
    int shown = s.fav && s.act >= 0;
    for (int i = 0; i < ACTIONS; i++) {
        if (!shown) {
            lv_obj_add_flag(s.acts[i], LV_OBJ_FLAG_HIDDEN);
            continue;
        }
        static const uint16_t names[ACTIONS] = { MSG_BROWSE_FAV_RENAME, MSG_BROWSE_FAV_UPDATE, MSG_BROWSE_FAV_DEFAULT,
                                                 MSG_BROWSE_FAV_DELETE };
        int k = fav_row_of(ui, s.act), on = 1;
        const struct fav_row *row = k >= 0 ? fav_at(ui, k) : 0;
        uint32_t c = C_TEXT, border = C_BORDER_OFF, bg = C_BG;
        if (i == ACT_UPDATE && fav_block(ui) < 0)
            on = 0;                         /* no block to take the values from */
        if (i == ACT_DEFAULT && row && (row->flags & FAV_DEFAULT))
            c = border = C_ACCENT;
        if (i == ACT_DELETE && s.act_delete) {
            c = C_BG;
            bg = border = C_CLIP;
        }
        lv_obj_clear_flag(s.acts[i], LV_OBJ_FLAG_HIDDEN);
        theme_set_bg(s.acts[i], bg);
        theme_set_border(s.acts[i], on ? border : C_FRAME);
        lv_obj_set_style_outline_width(s.acts[i], i == s.act_sel ? 2 : 0, 0);
        theme_set_text(s.act_text[i], T(i == ACT_DELETE && s.act_delete ? MSG_BROWSE_FAV_DELETE_SURE : names[i]));
        theme_set_color(s.act_text[i], on ? c : C_OFF);
        lv_obj_center(s.act_text[i]);
    }
    return shown;
}

static void refresh_foot(struct ui_ctx *ui)
{
    int slot = loaded_slot(ui), total = param_total(ui), n = pages(ui);
    int has = slot >= 0;
    if (refresh_actions(ui)) {
        lv_obj_t *objs[] = { s.prev, s.next, s.params[0].box, s.params[1].box, s.params[2].box, s.hint };
        for (unsigned i = 0; i < sizeof objs / sizeof objs[0]; i++)
            lv_obj_add_flag(objs[i], LV_OBJ_FLAG_HIDDEN);
        return;
    }
    if (s.page >= n)
        s.page = n - 1;
    lv_obj_t *objs[] = { s.prev, s.next, s.params[0].box, s.params[1].box, s.params[2].box };
    for (unsigned i = 0; i < sizeof objs / sizeof objs[0]; i++) {
        if (has)
            lv_obj_clear_flag(objs[i], LV_OBJ_FLAG_HIDDEN);
        else
            lv_obj_add_flag(objs[i], LV_OBJ_FLAG_HIDDEN);
    }
    if (!has) {
        char lane[24], hint[64];
        if (ui->browse_cell >= 0)
            ui_cell_lane(ui, ui->browse_cell, lane, sizeof lane);
        else
            lv_snprintf(lane, sizeof lane, "%s", T(MSG_BROWSE_NEW_BLOCK));
        lv_snprintf(hint, sizeof hint, T(MSG_BROWSE_TAP_HINT), lane);
        theme_set_text(s.hint, hint);
        lv_obj_clear_flag(s.hint, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    lv_obj_add_flag(s.hint, LV_OBJ_FLAG_HIDDEN);
    uint32_t col = theme_menu_color(ui->rig->preset.slot[slot].menu);
    for (int i = 0; i < 3; i++) {
        int k = s.page * 3 + i;
        struct rig_param p;
        char label[24];
        if (k >= total || rig_param(ui->rig, slot, k, &p) != 0) {
            param_cell_set(&s.params[i], "", "", "", -1, C_LABEL, C_TEXT, col);
            continue;
        }
        ui_param_label(&p, label, sizeof label);
        param_cell_set(&s.params[i], label, "", p.text, ui_param_frac(&p), C_LABEL, C_ACCENT, col);
    }
    theme_set_icon(s.prev_icon, &icon_prev_16, s.page > 0 ? C_TEXT : C_FRAME);
    theme_set_icon(s.next_icon, &icon_next_16, s.page < n - 1 ? C_TEXT : C_FRAME);
    char page[8] = "";
    if (n > 1)
        lv_snprintf(page, sizeof page, "%d/%d", s.page + 1, n);
    theme_set_text(s.page_text, page);
    lv_obj_align(s.page_text, LV_ALIGN_CENTER, 0, 10);
}

static void refresh(struct ui_ctx *ui)
{
    char lane[24], title[48];
    if (ui->browse_slot >= 0)
        ui_lane_name(ui, ui->browse_pos, lane, sizeof lane);
    else if (ui->browse_cell >= 0)
        ui_cell_lane(ui, ui->browse_cell, lane, sizeof lane);
    else
        lv_snprintf(lane, sizeof lane, "%s", T(MSG_BROWSE_NEW_BLOCK));
    lv_snprintf(title, sizeof title, T(MSG_BROWSE_TITLE), lane);
    top_bar_sub(title);
    build(ui);
    refresh_columns(ui);
    refresh_foot(ui);
}

/* the model cursor through the whole category (the type follows) */
static void step_model(struct ui_ctx *ui, int d)
{
    set_index(ui, ui->browse_index + d);
    s.group = -1;                               /* build() takes the cursor's */
}

/* ★ FAVORITOS: MENU turns = the row (the action while they are shown), press = it, held = the row's actions,
   EXIT = close them; knobs as elsewhere (no block: category / the list's category / row) */
static int input_favs(struct ui_ctx *ui, const struct input_event *ev)
{
    int d = ui_turned(ev, ENC_MENU);
    if (d) {
        if (s.act >= 0) {
            s.act_sel = ((s.act_sel + d) % ACTIONS + ACTIONS) % ACTIONS;
            s.act_delete = 0;
        } else {
            int t = fav_total(ui);
            s.fav_cur = s.fav_cur + d < 0 ? 0 : s.fav_cur + d >= t ? t - 1 : s.fav_cur + d;
            s.follow = 1;
        }
        ui->rev++;
        return 1;
    }
    if ((1u << ev->id) == BTN_MENU && ev->type != IN_TURN) {   /* acts on release: held = the actions instead */
        if (ev->type == IN_PRESS) {
            s.menu_down = 1;
        } else if (ev->type == IN_HOLD) {
            s.menu_down = 0;
            if (s.act < 0)
                act_open(ui, s.fav_cur);
        } else if (ev->type == IN_RELEASE && s.menu_down) {
            s.menu_down = 0;
            if (s.act >= 0)
                act_run(ui, s.act_sel);
            else
                fav_activate(ui, s.fav_cur);
        }
        return 1;
    }
    if (s.act >= 0 && ui_pressed(ev, BTN_EXIT)) {
        act_close(ui);
        return 1;
    }
    if (loaded_slot(ui) < 0) {
        for (int k = ENC_KNOB1; k <= ENC_KNOB3; k++) {
            d = ui_turned(ev, k);
            if (!d)
                continue;
            if (k == ENC_KNOB1) {
                set_menu(ui, menu_pos(ui) + d);
                keep_visible(&s.cat_top, menu_pos(ui), CAT_VIS, s.nmenus + 1);
            } else {
                int t = fav_total(ui), step = d;
                if (k == ENC_KNOB2 && fv.nmenus) {   /* the next / previous category of the list */
                    const struct fav_row *row = fav_at(ui, s.fav_cur);
                    int g = 0;
                    for (int i = 0; i < fv.nmenus; i++)
                        if (row && fv.menus[i] == row->menu)
                            g = i;
                    g = g + d < 0 ? 0 : g + d >= fv.nmenus ? fv.nmenus - 1 : g + d;
                    s.fav_cur = fv.first[g] + fav_save_row(ui);
                    step = 0;
                }
                s.fav_cur = s.fav_cur + step < 0 ? 0 : s.fav_cur + step >= t ? t - 1 : s.fav_cur + step;
                s.follow = 1;
                ui->rev++;
            }
            return 1;
        }
    }
    return 0;
}

static int input(struct ui_ctx *ui, const struct input_event *ev)
{
    if (s.fav && input_favs(ui, ev))
        return 1;
    int d = ui_turned(ev, ENC_MENU);
    if (d) {
        if (s.fav)
            return 1;
        step_model(ui, d);
        return 1;
    }
    if (ui_pressed(ev, BTN_MENU)) {
        if (!s.fav)
            load(ui);
        return 1;
    }
    for (int k = ENC_KNOB1; k <= ENC_KNOB3; k++) {
        d = ui_turned(ev, k);
        if (!d)
            continue;
        int i = k - ENC_KNOB1, slot = loaded_slot(ui);
        if (slot >= 0) {
            if (s.page * 3 + i < param_total(ui)) {
                rig_param_nudge(ui->rig, slot, s.page * 3 + i, ev->fast);
                ui_changed();
            }
        } else if (i == 0) {
            set_menu(ui, menu_pos(ui) + d);
            keep_visible(&s.cat_top, menu_pos(ui), CAT_VIS, s.nmenus + 1);
        } else if (i == 1) {
            set_group(ui, s.group + d);
        } else {
            int cur = 0;
            for (int j = 0; j < s.nmodels; j++)
                if (s.models[j] == ui->browse_index)
                    cur = j;
            cur += d;
            cur = cur < 0 ? 0 : cur >= s.nmodels ? s.nmodels - 1 : cur;
            if (s.nmodels)
                set_index(ui, s.models[cur]);
        }
        return 1;
    }
    return 0;
}

const struct screen screen_browse = { create, enter, refresh, input };
