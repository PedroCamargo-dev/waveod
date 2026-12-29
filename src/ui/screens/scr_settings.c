/*
 * Settings (GLOBAL): twelve groups as a scrollable list, five in view, each with its icon, its name and what it is
 * set to. MENU turns = the group; MENU press or a second tap on it opens what it stands for: its own page of
 * settings (the group's rows) or the screen it opens (the tuner, the calibration, the global EQ, the global
 * controls, the latency test, About this pedal). The Tuner has both: its page holds its settings and the first row
 * opens the tuner.
 *
 * Two kinds of settings: the original's global settings (input, AUX IN, cabinets on the outputs, global EQ, MIDI,
 * USB; record 0, shared with the stock firmware) and waveod's own (tuner, display, touch, the processor's clock).
 *
 * What the groups open: Expression pedals the calibration, Output EQ the EQ, Controls the global links, Latency
 * its page (LAST TEST opens the latency test, TONE CAPTURE the capture wizard), About a page of its own: the
 * version, the processor (temperature, the highest since start-up,
 * clock), the faster clock (a warning and TURBO typed first), the bootloader's protection, the diagnostics panel,
 * the clocks of the processor, the memory and the flash, and the crash test.
 *
 * Controls: MENU turns = group (in a group's page: row), knobs 1-3 = the selected setting, MENU press = open /
 * step, EXIT or GLOBAL = back (from a page to the list, from the list to the screen it came from), EFX = the chain
 * tab (not while the diagnostics panel is shown). Touch: tap a group to select it, tap it again to open it; swipe
 * the list to scroll; in a page, tap a setting to step it (a pedal: calibrate it; links, last test, tone capture:
 * open them), drag it sideways to change it. About: MENU turns = row, knobs = its value, MENU press or a tap = step
 * it / show the panel / run the test; drag up / down = scroll, sideways = change.
 * Changes apply at once and are written to the flash when the screen is left.
 */
#include "engine/capture.h"
#include "engine/latency.h"
#include "model/globals.h"
#include "platform/audio.h"
#include "platform/clocks.h"
#include "platform/flash.h"
#include "model/settings.h"
#include "model/sysmon.h"
#include "platform/platform.h"
#include "platform/safety.h"
#include "ui/diag_panel.h"
#include "ui/images/icons.h"
#include "ui/i18n.h"
#include "ui/theme.h"
#include "ui/ui_internal.h"
#include "ui/widgets/dock.h"
#include "ui/widgets/fs_keys.h"
#include "ui/widgets/list_col.h"
#include "ui/widgets/param_bar.h"
#include "ui/widgets/top_bar.h"
#include <string.h>
#include "platform/sdram.h"
#include "ui/sdram_code.h"           /* last: this screen runs from SDRAM */

#ifndef WAVEOD_VERSION
#define WAVEOD_VERSION "dev"
#endif

#define LIST_Y    (UI_TOPBAR_H + 2)
#define GROUP_ROW_H 40                      /* height of each group row in the main list */
#define GROUP_VIS 5                         /* groups visible at once */
#define GROUP_ICON_SZ 22
#define GROUP_PAD 10                        /* left padding inside row */
#define DRAG_PX   24                        /* finger travel per step */
#define ABOUT_Y   LIST_Y
#define ABOUT_ROW 40
#define ABOUT_VIS 5
#define ABOUT_PAD 10                        /* a row's texts from its ends */
#define ABOUT_NAME_W 200
#define CARET     12

enum row {
    R_TUNER, R_A4, R_TUNER_OUT, R_TUNER_VIEW, R_INPUT_LEVEL, R_INPUT_MODE, R_AUX, R_CABS, R_USB_MODE, R_USB_REC, R_USB_WET,
    R_USB_AUX, R_USB_MON, R_MIDI_SOURCE, R_MIDI_TRS, R_MIDI_USB, R_CLOCK_SOURCE, R_CLOCK_OUT, R_EQ, R_EQ_EDIT,
    R_TEMPO, R_EXP1_CAL, R_EXP2_CAL, R_CALIBRATE, R_EXP2_JACK, R_EXT1, R_EXT2, R_CONTROLS, R_CAB_ENGINE, R_SPILL, R_SCENE_EDIT,
    R_SCENE_VIEW, R_BRIGHTNESS, R_CURSOR, R_LANGUAGE, R_HOME_PAGE, R_THEME, R_LATENCY, R_CAPTURE, R_CPU_TEMP, R_CPU_CLOCK, R_BOOT_LOCK, R_CLOCKS, R_DIAG,
    R_SAFETY_TEST, R_VERSION, R_BANK_SELECT, R_STANDBY, R_ABOUT, R_AUTO_CAB, R_VOLUMES, R_TUNER_STRUM, R_BOOT_ANIM,
    R_STOMP_VIEW, R_COUNT
};

/* the settings' names (Pedal 1 / 2 and the clocks' line: title()) */
static const uint16_t titles[R_COUNT] = {
    [R_TUNER] = MSG_SETTINGS_OPEN_TUNER,
    [R_A4] = MSG_SETTINGS_A4,
    [R_TUNER_OUT] = MSG_SETTINGS_TUNER_OUT,
    [R_TUNER_VIEW] = MSG_SETTINGS_TUNER_VIEW,
    [R_INPUT_LEVEL] = MSG_SETTINGS_INPUT_LEVEL,
    [R_INPUT_MODE] = MSG_SETTINGS_INPUT_MODE,
    [R_AUX] = MSG_SETTINGS_AUX,
    [R_CABS] = MSG_SETTINGS_CABS,
    [R_USB_MODE] = MSG_SETTINGS_USB_MODE,
    [R_USB_REC] = MSG_SETTINGS_USB_REC,
    [R_USB_WET] = MSG_SETTINGS_USB_WET,
    [R_USB_AUX] = MSG_SETTINGS_USB_AUX,
    [R_USB_MON] = MSG_SETTINGS_USB_MON,
    [R_MIDI_SOURCE] = MSG_SETTINGS_MIDI_IN,
    [R_MIDI_TRS] = MSG_SETTINGS_MIDI_TRS,
    [R_MIDI_USB] = MSG_SETTINGS_MIDI_USB,
    [R_CLOCK_SOURCE] = MSG_SETTINGS_CLOCK_SOURCE,
    [R_CLOCK_OUT] = MSG_SETTINGS_CLOCK_OUT,
    [R_EQ] = MSG_MENU_CARD_EQ,
    [R_TEMPO] = MSG_SETTINGS_TEMPO,
    [R_EXP2_JACK] = MSG_SETTINGS_EXP2_JACK,
    [R_EXT1] = MSG_SETTINGS_EXT1,
    [R_EXT2] = MSG_SETTINGS_EXT2,
    [R_CONTROLS] = MSG_SETTINGS_CONTROLS,
    [R_BRIGHTNESS] = MSG_SETTINGS_BRIGHTNESS,
    [R_CURSOR] = MSG_SETTINGS_CURSOR,
    [R_LANGUAGE] = MSG_SETTINGS_LANGUAGE,
    [R_HOME_PAGE] = MSG_SETTINGS_HOME_PAGE,
    [R_THEME] = MSG_SETTINGS_THEME,
    [R_CAB_ENGINE] = MSG_SETTINGS_CAB_ENGINE,
    [R_AUTO_CAB] = MSG_SETTINGS_AUTO_CAB,
    [R_SPILL] = MSG_SETTINGS_SPILL,
    [R_SCENE_EDIT] = MSG_SETTINGS_SCENE_EDIT,
    [R_SCENE_VIEW] = MSG_SETTINGS_SCENE_VIEW,
    [R_LATENCY] = MSG_SETTINGS_LATENCY,
    [R_CAPTURE] = MSG_CAPTURE_SCR_MENU,
    [R_CPU_TEMP] = MSG_SETTINGS_CPU_TEMP,
    [R_CPU_CLOCK] = MSG_SETTINGS_CPU_CLOCK,
    [R_BOOT_LOCK] = MSG_SETTINGS_BOOT_LOCK,
    [R_DIAG] = MSG_SETTINGS_DIAG,
    [R_SAFETY_TEST] = MSG_SETTINGS_SAFETY_TEST,
    [R_VERSION] = MSG_SETTINGS_VERSION,
    [R_BANK_SELECT] = MSG_SETTINGS_BANK_SELECT,
    [R_STANDBY] = MSG_SETTINGS_STANDBY,
    [R_VOLUMES] = MSG_SETTINGS_VOLUMES,
    [R_TUNER_STRUM] = MSG_SETTINGS_TUNER_STRUM,
    [R_BOOT_ANIM] = MSG_SETTINGS_BOOT_ANIM,
    [R_STOMP_VIEW] = MSG_SETTINGS_STOMP_VIEW,
};

static const char *title(int row, char *buf, unsigned size)
{
    if (row == R_EXP1_CAL || row == R_EXP2_CAL) {
        lv_snprintf(buf, size, T(MSG_SETTINGS_EXP_PEDAL), row == R_EXP2_CAL ? 2 : 1);
        return buf;
    }
    if (row == R_CLOCKS)
        return "CPU \xC2\xB7 RAM \xC2\xB7 flash";
    return T(titles[row]);
}

/* the groups: name, icon, the settings on the group's page (-1 ends), the screen that opens instead of the page
   (-1 = the group has a page). A group with both (the Tuner: A4, the output, the view, and the tuner itself) keeps
   open = -1 and puts the screen as its first row: the page holds the settings, the row opens the screen. */
#define CARD_ROWS 8
static const struct card_def {
    uint16_t name;                          /* enum i18n_msg */
    const lv_image_dsc_t *icon;
    int8_t rows[CARD_ROWS];
    int8_t open;
} cards[] = {
    { MSG_SETTINGS_CARD_IO, &icon_g_io, { R_INPUT_MODE, R_INPUT_LEVEL, R_CABS, R_AUX, R_VOLUMES, -1 }, -1 },
    { MSG_FSKEYS_FN_TUNER, &icon_g_tuner, { R_TUNER, R_A4, R_TUNER_OUT, R_TUNER_VIEW, R_TUNER_STRUM, -1 }, -1 },
    { MSG_SETTINGS_CARD_USB, &icon_g_usb, { R_USB_MODE, R_USB_REC, R_USB_MON, R_USB_WET, R_USB_AUX, -1 }, -1 },
    { MSG_SETTINGS_CARD_EXP, &icon_g_exp, { R_EXP1_CAL, R_EXP2_CAL, -1 }, R_CALIBRATE },
    { MSG_MENU_CARD_EQ, &icon_g_eq, { R_EQ, -1 }, R_EQ_EDIT },
    { MSG_SETTINGS_CARD_FS, &icon_g_fs, { R_EXP2_JACK, R_EXT1, R_EXT2, -1 }, -1 },
    { MSG_SETTINGS_CARD_MIDI, &icon_g_midi, { R_MIDI_SOURCE, R_MIDI_TRS, R_MIDI_USB, R_CLOCK_SOURCE, R_CLOCK_OUT, -1 }, -1 },
    { MSG_SETTINGS_CARD_PRESETS, &icon_g_presets, { R_TEMPO, R_SPILL, R_SCENE_EDIT, R_CAB_ENGINE, R_BANK_SELECT, R_AUTO_CAB, -1 }, -1 },
    { MSG_SETTINGS_CARD_CONTROLS, &icon_g_controls, { R_CONTROLS, -1 }, R_CONTROLS },
    { MSG_SETTINGS_CARD_DISPLAY, &icon_g_display, { R_BRIGHTNESS, R_STANDBY, R_LANGUAGE, R_THEME, R_CURSOR, R_HOME_PAGE,
        R_STOMP_VIEW, R_BOOT_ANIM, -1 }, -1 },
    { MSG_SETTINGS_CARD_LATENCY, &icon_g_latency, { R_LATENCY, R_CAPTURE, -1 }, -1 },
    { MSG_SETTINGS_CARD_SYSTEM, &icon_g_system, { -1 }, R_ABOUT },
};
#define CARDS ((int)(sizeof cards / sizeof cards[0]))
#define PAGES ((CARDS + PER_PAGE - 1) / PER_PAGE)
#define C_ABOUT (CARDS - 1)

/* About this pedal, from the top */
static const int8_t about_rows[] = { R_VERSION, R_CPU_TEMP, R_CPU_CLOCK, R_BOOT_LOCK, R_DIAG, R_CLOCKS, R_SAFETY_TEST };
#define ABOUT_ROWS ((int)sizeof about_rows)

static const uint16_t input_modes[3] = { MSG_SETTINGS_IN_ACOUSTIC, MSG_SETTINGS_IN_GUITAR, MSG_SETTINGS_IN_LINE };
/* the screen's timeout in seconds (globals.standby): never, then up to an hour; the original offers 5 min / 30 min /
   always on */
static const uint16_t standby_s[] = { 0, 60, 300, 600, 1800, 3600 };
#define STANDBY_CHOICES ((int)(sizeof standby_s / sizeof standby_s[0]))

/* the choice a stored value is at (one the original or the editor wrote may lie between two: the next one) */
static int standby_choice(unsigned s)
{
    int i = 0;
    while (i < STANDBY_CHOICES - 1 && standby_s[i] < s)
        i++;
    return i;
}

static const uint16_t exp2_jacks[3] = { MSG_SETTINGS_JACK_PEDAL, MSG_SETTINGS_JACK_FS1, MSG_SETTINGS_JACK_FS2 };

/* cabinets on the outputs, as one choice: index = no cab on L | no cab on R << 1 */
static const uint16_t cab_outputs[4] = { MSG_SETTINGS_CAB_BOTH, MSG_SETTINGS_CAB_R, MSG_SETTINGS_CAB_L,
                                         MSG_SETTINGS_CAB_NONE };
static const uint8_t cab_cycle[4] = { 0, 2, 1, 3 };     /* order of the choices: both, L only, R only, none */

/* USB recording channels 1 / 2: index = processed L | processed R << 1 */
static const uint16_t usb_wet[4] = { MSG_SETTINGS_WET_DD, MSG_SETTINGS_WET_WD, MSG_SETTINGS_WET_DW,
                                     MSG_SETTINGS_WET_WW };

/* MIDI (midi/midi.h): the original editor's lists (the TRS port is "the jack") */
static const uint16_t midi_sources[3] = { MSG_SETTINGS_MIDI_TRS_ONLY, MSG_SETTINGS_MIDI_USB_ONLY,
                                          MSG_SETTINGS_TRS_USB };
static const uint16_t clock_sources[5] = { MSG_SETTINGS_CLK_INTERNAL, MSG_SETTINGS_CLK_TRS, MSG_SETTINGS_CLK_USB,
                                           MSG_SETTINGS_CLK_EXTERNAL, MSG_SETTINGS_CLK_BOTH };

/* the clock out: off, the jack, USB, both */
static const char *clock_out_name(int i)
{
    switch (i & 3) {
    case 0:  return T(MSG_FSKEYS_OFF);
    case 1:  return T(MSG_SETTINGS_CLK_OUT_JACK);
    case 2:  return "USB";
    default: return T(MSG_SETTINGS_TRS_USB);
    }
}

/* deliberate failures (platform/safety.h): the pedal restarts and tells what happened; 0 = none chosen */
static const uint16_t safety_tests[4] = { MSG_SETTINGS_TEST_CHOOSE, MSG_SETTINGS_TEST_FAULT, MSG_SETTINGS_TEST_HANG,
                                          MSG_SETTINGS_TEST_HANG_NOIRQ };

/* the bootloader's write protection in the flash chip (platform/flash.h enum flash_lock) */
static const uint16_t boot_lock_names[4] = { MSG_SETTINGS_LOCK_NONE, MSG_SETTINGS_LOCK_ON, MSG_SETTINGS_LOCK_FAILED,
                                             MSG_SETTINGS_LOCK_UNSUPPORTED };

static struct {
    struct list_col group_list;              /* the main list of 12 groups */
    lv_obj_t *group_icon[LIST_COL_MAX];      /* icon per visible row */
    lv_obj_t *group_value[LIST_COL_MAX];     /* status/value per visible row */
    uint32_t group_value_set[LIST_COL_MAX];
    int group_sel;                           /* selected group index (0..CARDS-1) */
    int group_top;                           /* first visible group in list */
    struct list_col sub_list;                /* generic parameter sub-screen list */
    lv_obj_t *sub_value[LIST_COL_MAX];
    lv_obj_t *sub_caret[LIST_COL_MAX];
    uint32_t sub_value_set[LIST_COL_MAX];
    int in_sub;                              /* 1 when a parameter sub-screen is shown */
    int sub_group;                           /* which group's sub-screen is open */
    int sub_top;                             /* scroll position in sub-screen */
    int sub_sel;                             /* cursor row in sub-screen */
    int follow;                              /* the cursor moved: the next refresh brings it into view */
    struct list_col about;
    lv_obj_t *about_value[LIST_COL_MAX], *about_caret[LIST_COL_MAX];
    uint32_t about_value_set[LIST_COL_MAX];
    int drag_start, drag_row;
    int test;                               /* the crash test offered */
    int about_sel, about_top;               /* About this pedal: the cursor's row, the first row shown */
    int exp_seen[2];                        /* pedal values shown */
    uint32_t lat_seen;
    uint32_t temp_seen;                     /* sysmon's seq shown */
} s SDRAM_BSS;

static int clamp(int v, int lo, int hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

static int iabs(int v)
{
    return v < 0 ? -v : v;
}

/* a drag is horizontal only when the finger moved mostly sideways; diagonal drags (where the gesture system's
   binary vertical/horizontal picked horizontal by a thin margin) pass through as vertical so scroll works */
static int drag_is_horizontal(const struct gesture *g)
{
    return !g->vertical && iabs(g->dx) > 2 * iabs(g->dy);
}

/* the finger scrolled the cursor out of view: it stops at the edge, so the ring stays on screen and MENU acts
   on a row that is shown */
static void keep_cursor(int *sel, int top, int vis)
{
    if (*sel < top)
        *sel = top;
    else if (*sel > top + vis - 1)
        *sel = top + vis - 1;
}

static void show(lv_obj_t *o, int on)
{
    if (on == !lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN))
        return;                             /* as it is: no redraw */
    if (on)
        lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
}

/* a label that may end in "...": set when the text is not the one given last */
static void set_hashed(lv_obj_t *l, uint32_t *set, const char *text)
{
    uint32_t h = list_col_hash(text);
    if (h != *set) {
        *set = h;
        lv_label_set_text(l, text);
    }
}

static int card_rows(int c)
{
    int n = 0;
    while (n < CARD_ROWS && cards[c].rows[n] >= 0)
        n++;
    return n;
}




/* ---------------------------------------------------------------- values */

static void change(struct ui_ctx *ui, int row, int d)
{
    struct settings *st = ui->settings;
    struct globals *g = ui->globals;
    switch (row) {
    case R_A4:
        st->a4 = (uint16_t)clamp(st->a4 + d, 430, 450);
        break;
    case R_TUNER_OUT:
        if (d)
            st->tuner_mute = !st->tuner_mute;
        break;
    case R_TUNER_VIEW:
        if (d)
            st->tuner_view = (uint8_t)((st->tuner_view + SETTINGS_TUNER_VIEWS + (d > 0 ? 1 : -1)) %
                                       SETTINGS_TUNER_VIEWS);
        break;
    case R_TUNER_STRUM:                     /* polyphonic (TUNER_POLY) or a single note: the view's own toggle */
        if (d)
            st->tuner_view = st->tuner_view == TUNER_POLY ? TUNER_NEEDLE : TUNER_POLY;
        break;
    case R_INPUT_LEVEL:
        g->input_level = (int8_t)clamp(g->input_level + d, -20, 20);
        globals_apply(g);
        break;
    case R_INPUT_MODE:
        g->input_mode = (uint8_t)((g->input_mode + 3 + d % 3) % 3);
        globals_apply(g);
        break;
    case R_AUX:
        g->aux_level = (uint8_t)clamp(g->aux_level + d, 0, 100);
        globals_apply(g);
        break;
    case R_CABS: {
        int now = g->no_cab[0] | g->no_cab[1] << 1, i = 0;
        while (cab_cycle[i] != now)
            i++;
        int next = cab_cycle[((i + d) % 4 + 4) % 4];
        g->no_cab[0] = (uint8_t)(next & 1);
        g->no_cab[1] = (uint8_t)(next >> 1);
        globals_apply(g);
        break;
    }
    case R_USB_MODE:                        /* the computer sees the pedal again with the other configuration */
        if (d) {
            g->usb_mode = !g->usb_mode;
            globals_apply(g);
        }
        break;
    case R_USB_REC:
        g->usb_rec_level = (int8_t)clamp(g->usb_rec_level + d, -20, 20);
        globals_apply(g);
        break;
    case R_USB_MON:
        g->usb_mon_level = (int8_t)clamp(g->usb_mon_level + d, -20, 20);
        globals_apply(g);
        break;
    case R_USB_AUX:
        if (d) {
            g->usb_rec_aux = !g->usb_rec_aux;
            globals_apply(g);
        }
        break;
    case R_USB_WET: {
        int v = ((g->usb_rec_wet[0] | g->usb_rec_wet[1] << 1) + d % 4 + 4) % 4;
        g->usb_rec_wet[0] = (uint8_t)(v & 1);
        g->usb_rec_wet[1] = (uint8_t)(v >> 1);
        globals_apply(g);
        break;
    }
    case R_MIDI_SOURCE:
        g->midi_source = (uint8_t)(((g->midi_source < 3 ? g->midi_source : 2) + 3 + d % 3) % 3);
        globals_apply(g);
        break;
    case R_MIDI_TRS:
    case R_MIDI_USB: {
        int16_t *ch = &g->midi_channel[row == R_MIDI_USB];
        *ch = (int16_t)((((*ch >= 0 && *ch <= 16) ? *ch : 0) + 17 + d % 17) % 17);
        globals_apply(g);
        break;
    }
    case R_CLOCK_SOURCE:
        g->clock_source = (uint8_t)(((g->clock_source < 5 ? g->clock_source : 4) + 5 + d % 5) % 5);
        globals_apply(g);
        break;
    case R_CLOCK_OUT:
        g->clock_out = (uint8_t)(((g->clock_out & 3) + 4 + d % 4) % 4);
        globals_apply(g);
        break;
    case R_EQ:
        if (d) {
            g->eq_on = !g->eq_on;
            globals_apply(g);
        }
        break;
    case R_TEMPO: {
        /* off below 40 BPM; the effects follow it instead of the presets' tempo while it is on */
        int bpm = g->tempo_mode && g->bpm ? g->bpm : 39;
        bpm = clamp(bpm + d, 39, 300);
        if (!g->tempo_mode && d > 0)
            bpm = g->bpm ? g->bpm : ui->rig->preset.bpm;
        g->tempo_mode = bpm >= 40;
        if (bpm >= 40)
            g->bpm = (uint16_t)bpm;
        rig_set_global_tempo(ui->rig, g->tempo_mode ? g->bpm : 0);
        break;
    }
    case R_EXP2_JACK:
        g->exp2_jack = (uint8_t)((g->exp2_jack + 3 + d % 3) % 3);
        break;
    case R_EXT1:
    case R_EXT2:
        g->ext_fn[row == R_EXT2] = (int8_t)assign_fn_step(g->ext_fn[row == R_EXT2], d);
        break;
    case R_BANK_SELECT:                     /* WAIT: BANK - / + open the bank screen (scr_bank.c) */
        if (d)
            g->bank_select = g->bank_select == BANK_WAIT ? BANK_INSTANT : BANK_WAIT;
        break;
    case R_STANDBY:                         /* ui.c switches the backlight off */
        if (d)
            g->standby = standby_s[clamp(standby_choice(g->standby) + d, 0, STANDBY_CHOICES - 1)];
        break;
    case R_BRIGHTNESS:
        st->brightness = (uint8_t)clamp(st->brightness + 10 * d, 10, 100);
        settings_apply(st);
        break;
    case R_CPU_CLOCK: {                     /* at once (settings_apply); a crash with it on turns it off */
        int to = clamp(st->cpu_clock + d, 0, SETTINGS_CPU_CHOICES - 1);
        if (!st->cpu_clock && to) {         /* the overclock going on: a warning, then TURBO typed (scr_name.c) */
            ui_name_turbo(to);
            break;
        }
        st->cpu_clock = (uint8_t)to;
        settings_apply(st);
        break;
    }
    case R_SPILL:                           /* from the next preset change */
        st->spill = (uint8_t)clamp(st->spill + d, 0, SETTINGS_SPILL_CHOICES - 1);
        settings_apply(st);
        break;
    case R_SCENE_EDIT:                      /* AUTO: a parameter turned while the scenes are in play joins them */
        if (d) {
            st->scene_manual = !st->scene_manual;
            ui->rig->scene_auto = !st->scene_manual;
        }
        break;
    case R_SCENE_VIEW:                      /* the scenes tab builds itself again when shown */
        st->scene_view = (uint8_t)((st->scene_view + SETTINGS_SCENE_VIEWS + d % SETTINGS_SCENE_VIEWS) % SETTINGS_SCENE_VIEWS);
        break;
    case R_SAFETY_TEST:
        s.test = (s.test + 4 + d % 4) % 4;
        break;
    case R_CURSOR:
        if (d) {
            st->touch_cursor = !st->touch_cursor;
            gesture_cursor_set(st->touch_cursor);
        }
        break;
    case R_LANGUAGE:                        /* ui_tick builds every screen again in it */
        if (d) {
            st->language = (uint8_t)((st->language + LANG_COUNT + d % LANG_COUNT) % LANG_COUNT);
            settings_apply(st);
        }
        break;
    case R_HOME_PAGE:                       /* the boot screen: read at the next start, nothing to apply now */
        if (d)
            st->home_page = (uint8_t)((st->home_page + SETTINGS_HOME_CHOICES + d % SETTINGS_HOME_CHOICES) %
                                      SETTINGS_HOME_CHOICES);
        break;
    case R_STOMP_VIEW:                      /* the stomp tab builds itself again when shown */
        if (d)
            st->stomp_view = (uint8_t)((st->stomp_view + SETTINGS_STOMP_VIEWS + d % SETTINGS_STOMP_VIEWS) %
                                       SETTINGS_STOMP_VIEWS);
        break;
    case R_BOOT_ANIM:                         /* from the next power-up */
        if (d)
            st->boot_anim_off = !st->boot_anim_off;
        break;
    case R_THEME:                           /* ui_tick builds every screen again in its colours */
        if (d) {
            st->theme = (uint8_t)((st->theme + THEME_COUNT + d % THEME_COUNT) % THEME_COUNT);
            settings_apply(st);
        }
        break;
    case R_AUTO_CAB:                        /* an amp chosen takes its cabinet along (model/rig.c) */
        if (d)
            g->auto_cab = !g->auto_cab;
        break;
    case R_CAB_ENGINE:                      /* A / B: the preset reloads on the other engine */
        if (d) {
            st->cab_original = !st->cab_original;
            settings_apply(st);
            rig_rebuild(ui->rig);
        }
        break;
    case R_DIAG:
        if (d)
            diag_toggle();
        break;
    default:
        break;
    }
    ui->rev++;
}

/* a tap on the setting, or MENU on a group that opens something */
static void activate(struct ui_ctx *ui, int row)
{
    switch (row) {
    case R_TUNER:
        ui_open_tuner();
        break;
    case R_EQ_EDIT:
        ui_go(SCR_EQ);
        break;
    case R_CONTROLS:
        ui_global_controls();
        break;
    case R_LATENCY:
        ui_go(SCR_LATENCY);
        break;
    case R_VOLUMES:
        ui_go(SCR_VOLUMES);
        break;
    case R_CAPTURE:
        ui_go(SCR_CAPTURE);
        break;
    case R_CALIBRATE:
    case R_EXP1_CAL:
    case R_EXP2_CAL:
        ui->exp_cal = row == R_EXP2_CAL;
        ui_go(SCR_EXP_CAL);
        break;
    case R_ABOUT:
        s.in_sub = 1;
        s.sub_group = C_ABOUT;
        s.about_sel = 0;
        s.about_top = 0;
        ui->rev++;
        break;
    case R_SAFETY_TEST:
        if (!s.test)
            break;
        settings_save(ui->settings, &ui->rig->src);     /* the test restarts the pedal */
        globals_save(ui->globals, &ui->rig->src);
        safety_test((enum safety_test)(s.test - 1));
        break;
    case R_VERSION:
    case R_CPU_TEMP:
    case R_BOOT_LOCK:
    case R_CLOCKS:
        break;
    default:
        change(ui, row, 1);                 /* toggles flip, choices step */
        break;
    }
}

/* shown, not set (a tap may open it) */
static int is_info(int row)
{
    return row == R_VERSION || row == R_CPU_TEMP || row == R_BOOT_LOCK || row == R_CLOCKS || row == R_CONTROLS ||
           row == R_LATENCY || row == R_CAPTURE || row == R_EXP1_CAL || row == R_EXP2_CAL || row == R_VOLUMES;
}

/* An information row that opens a screen (the Latency group's): the same caret as a setting that steps. */
static int opens(int row)
{
    return row == R_LATENCY || row == R_CAPTURE;
}

static void signed_db(char *out, unsigned size, int db)
{
    lv_snprintf(out, size, "%s%d dB", db > 0 ? "+" : "", db);
}

static void latency_text(char *out, unsigned size)
{
    struct latency_result r;
    latency_get(&r);
    if (r.status == LAT_OK || r.status == LAT_UNSTABLE) {
        int n = (int)(r.mean * (100000.0f / AUDIO_RATE) + 0.5f);       /* hundredths of a ms */
        lv_snprintf(out, size, "%d.%02d ms", n / 100, n % 100);
    } else {
        lv_snprintf(out, size, "%s", T(MSG_SETTINGS_NOT_MEASURED));
    }
}

/* a language's own name ("PORTUGUÊS") in sentence case: the letters after the first in lower case (ASCII and the
   Latin-1 capitals the names have) */
static void sentence(char *out, unsigned size, const char *name)
{
    unsigned n = 0;
    for (const uint8_t *p = (const uint8_t *)name; *p && n + 2 < size; p++) {
        uint8_t c = *p;
        if (n && c >= 'A' && c <= 'Z')
            c = (uint8_t)(c + 32);
        out[n++] = (char)c;
        if (c == 0xC3 && p[1] >= 0x80 && p[1] <= 0x9E && p[1] != 0x97) {
            int first = n == 1;             /* the C3 just written was the name's first byte */
            out[n] = (char)(first ? p[1] : p[1] + 0x20);
            n++;
            p++;
        }
    }
    out[n] = 0;
}

/* the value and its position in the range (-1 = no bar) */
static float value_text(const struct ui_ctx *ui, int row, char *out, unsigned size)
{
    const struct settings *st = ui->settings;
    const struct globals *g = ui->globals;
    switch (row) {
    case R_A4:          lv_snprintf(out, size, "%d Hz", st->a4); return (st->a4 - 430) / 20.0f;
    case R_TUNER_OUT:   lv_snprintf(out, size, "%s", T(st->tuner_mute ? MSG_SETTINGS_MUTE : MSG_FSKEYS_ON)); return -1;
    case R_TUNER_VIEW: {
        static const uint16_t views[SETTINGS_TUNER_VIEWS] = { MSG_SETTINGS_NEEDLE, MSG_SETTINGS_STROBE, MSG_SETTINGS_POLY };
        lv_snprintf(out, size, "%s", T(views[st->tuner_view < SETTINGS_TUNER_VIEWS ? st->tuner_view : 0]));
        return -1;
    }
    case R_TUNER_STRUM: lv_snprintf(out, size, "%s", T(st->tuner_view == TUNER_POLY ? MSG_FSKEYS_ON : MSG_FSKEYS_OFF)); return -1;
    case R_INPUT_LEVEL: signed_db(out, size, g->input_level); return (g->input_level + 20) / 40.0f;
    case R_INPUT_MODE:  lv_snprintf(out, size, "%s", T(g->input_mode < 3 ? input_modes[g->input_mode] : MSG_SETTINGS_IN_MODE4)); return -1;
    case R_AUX:         lv_snprintf(out, size, "%d", g->aux_level); return g->aux_level / 100.0f;
    case R_CABS:        lv_snprintf(out, size, "%s", T(cab_outputs[g->no_cab[0] | g->no_cab[1] << 1])); return -1;
    case R_USB_MODE:    lv_snprintf(out, size, T(MSG_SETTINGS_USB_CHANNELS), g->usb_mode ? 2 : 6, g->usb_mode ? 2 : 4); return -1;
    case R_USB_REC:     signed_db(out, size, g->usb_rec_level); return (g->usb_rec_level + 20) / 40.0f;
    case R_USB_MON:     signed_db(out, size, g->usb_mon_level); return (g->usb_mon_level + 20) / 40.0f;
    case R_USB_AUX:     lv_snprintf(out, size, "%s", T(g->usb_rec_aux ? MSG_FSKEYS_ON : MSG_FSKEYS_OFF)); return -1;
    case R_USB_WET:     lv_snprintf(out, size, "%s", T(usb_wet[g->usb_rec_wet[0] | g->usb_rec_wet[1] << 1])); return -1;
    case R_MIDI_SOURCE: lv_snprintf(out, size, "%s", T(midi_sources[g->midi_source < 3 ? g->midi_source : 2])); return -1;
    case R_MIDI_TRS:
    case R_MIDI_USB: {
        int ch = g->midi_channel[row == R_MIDI_USB];
        if (ch == 0)
            lv_snprintf(out, size, "Omni");
        else
            lv_snprintf(out, size, "%d", ch);
        return -1;
    }
    case R_CLOCK_SOURCE: lv_snprintf(out, size, "%s", g->clock_source < 5 ? T(clock_sources[g->clock_source]) : "-"); return -1;
    case R_CLOCK_OUT:   lv_snprintf(out, size, "%s", clock_out_name(g->clock_out)); return -1;
    case R_EQ:          lv_snprintf(out, size, "%s", T(g->eq_on ? MSG_FSKEYS_ON : MSG_FSKEYS_OFF)); return -1;
    case R_TEMPO:
        if (g->tempo_mode && g->bpm) {
            lv_snprintf(out, size, "%d BPM", g->bpm);
            return (g->bpm - 40) / 260.0f;
        }
        lv_snprintf(out, size, "%s", T(MSG_FSKEYS_OFF));
        return 0;
    case R_EXP1_CAL:
    case R_EXP2_CAL: {                      /* the range; the bar is where the pedal is now */
        int n = row == R_EXP2_CAL;
        lv_snprintf(out, size, "%d \xE2\x80\x93 %d", g->exp_min[n], g->exp_max[n]);
        return expression_value(ui->pedals, n) / 255.0f;
    }
    case R_EXP2_JACK:   lv_snprintf(out, size, "%s", T(exp2_jacks[g->exp2_jack % 3])); return -1;
    case R_EXT1:
    case R_EXT2: {
        int fn = g->ext_fn[row == R_EXT2];
        lv_snprintf(out, size, "%s", fn == FSF_NONE ? "-" : fs_fn_name(fn));
        return -1;
    }
    case R_BRIGHTNESS:  lv_snprintf(out, size, "%d%%", st->brightness); return st->brightness / 100.0f;
    case R_STANDBY:
        if (!g->standby)
            lv_snprintf(out, size, "%s", T(MSG_SETTINGS_NEVER));
        else if (g->standby % 60)
            lv_snprintf(out, size, "%d s", g->standby);
        else
            lv_snprintf(out, size, T(MSG_SETTINGS_MINUTES), g->standby / 60);
        return standby_choice(g->standby) / (float)(STANDBY_CHOICES - 1);
    case R_CURSOR:      lv_snprintf(out, size, "%s", T(st->touch_cursor ? MSG_FSKEYS_ON : MSG_FSKEYS_OFF)); return -1;
    case R_CAB_ENGINE:  lv_snprintf(out, size, "%s", st->cab_original ? T(MSG_SETTINGS_CAB_ORIGINAL) : "waveod"); return -1;
    case R_AUTO_CAB:    lv_snprintf(out, size, "%s", T(g->auto_cab ? MSG_FSKEYS_ON : MSG_FSKEYS_OFF)); return -1;
    case R_VOLUMES: {                       /* what MASTER turns */
        static const char *const outs[SETTINGS_MASTER_OUTS] = { "L + R", "L", "R", 0, "L = R" };
        int m = st->master_out < SETTINGS_MASTER_OUTS ? st->master_out : 0;
        lv_snprintf(out, size, "MASTER \xC2\xB7 %s", outs[m] ? outs[m] : T(MSG_VOLUMES_SEND_SHORT));
        return -1;
    }
    case R_LANGUAGE:    sentence(out, size, i18n_lang_names[st->language < LANG_COUNT ? st->language : 0]); return -1;
    case R_HOME_PAGE:   sentence(out, size, T(ui_home_page(st->home_page)->name)); return -1;
    case R_STOMP_VIEW: {
        static const uint16_t views[SETTINGS_STOMP_VIEWS] = { MSG_SETTINGS_SCENE_CARDS, MSG_SETTINGS_STOMP_BADGES,
                                                              MSG_SETTINGS_SCENE_CHAIN };
        lv_snprintf(out, size, "%s", T(views[st->stomp_view < SETTINGS_STOMP_VIEWS ? st->stomp_view : 0]));
        return -1;
    }
    case R_BOOT_ANIM:   lv_snprintf(out, size, "%s", T(st->boot_anim_off ? MSG_FSKEYS_OFF : MSG_FSKEYS_ON)); return -1;
    case R_THEME:
        lv_snprintf(out, size, "%s", T(MSG_SETTINGS_THEME_DARK + (st->theme < THEME_COUNT ? st->theme : 0)));
        return -1;
    case R_SPILL:
        if (st->spill && st->spill < SETTINGS_SPILL_CHOICES)
            lv_snprintf(out, size, T(MSG_SETTINGS_SPILL_UP_TO), settings_spill_ms[st->spill] / 1000);
        else
            lv_snprintf(out, size, "%s", T(MSG_FSKEYS_OFF));
        return st->spill / (float)(SETTINGS_SPILL_CHOICES - 1);
    case R_SCENE_EDIT:  lv_snprintf(out, size, "%s", T(st->scene_manual ? MSG_SETTINGS_MANUAL : MSG_SETTINGS_AUTO)); return -1;
    case R_SCENE_VIEW: {
        static const uint16_t views[SETTINGS_SCENE_VIEWS] = { MSG_SETTINGS_SCENE_CARDS, MSG_SETTINGS_SCENE_CHAIN,
                                                              MSG_SETTINGS_SCENE_CHAIN_BANK };
        lv_snprintf(out, size, "%s", T(views[st->scene_view < SETTINGS_SCENE_VIEWS ? st->scene_view : 0]));
        return -1;
    }
    case R_BANK_SELECT: lv_snprintf(out, size, "%s", T(g->bank_select == BANK_WAIT ? MSG_SETTINGS_BANK_WAIT : MSG_SETTINGS_BANK_INSTANT)); return -1;
    case R_CONTROLS:    lv_snprintf(out, size, "%d", ui->rig->global.count); return -1;
    case R_LATENCY:     latency_text(out, size); return -1;
    case R_CAPTURE: {
        /* the mode the wizard was last used in: the row opens the Mode page, which starts there */
        static const uint16_t modes[] = { MSG_CAPTURE_SCR_MODE_GUITAR, MSG_CAPTURE_SCR_MODE_STOMP,
                                          MSG_CAPTURE_SCR_MODE_AMP, MSG_CAPTURE_SCR_MODE_CAB };
        int m = capture_screen_mode();
        lv_snprintf(out, size, "%s", T(modes[m >= 0 && m <= CAP_CAB ? m : CAP_CAB]));
        return -1;
    }
    case R_DIAG:        lv_snprintf(out, size, "%s", T(diag_shown() ? MSG_SETTINGS_DIAG_HIDE : MSG_SETTINGS_DIAG_SHOW)); return -1;
    case R_SAFETY_TEST: lv_snprintf(out, size, "%s", T(safety_tests[s.test])); return -1;
    case R_VERSION:     lv_snprintf(out, size, "%s", WAVEOD_VERSION); return -1;
    case R_BOOT_LOCK:   lv_snprintf(out, size, "%s", T(boot_lock_names[flash_lock_state() & 3])); return -1;
    case R_CPU_CLOCK:
        if (st->cpu_clock && st->cpu_clock < SETTINGS_CPU_CHOICES)
            lv_snprintf(out, size, "%d MHz", settings_cpu_mhz[st->cpu_clock]);
        else
            lv_snprintf(out, size, "%s", T(MSG_FSKEYS_OFF));
        return st->cpu_clock / (float)(SETTINGS_CPU_CHOICES - 1);
    case R_CLOCKS: {                        /* the core, the SDRAM and the flash controllers, in MHz */
        struct clock_tree t;
        plat_clock_tree(0, &t);
        if (!t.core)
            lv_snprintf(out, size, "\xE2\x80\x93");     /* the fonts have no em dash */
        else
            lv_snprintf(out, size, "%u \xC2\xB7 %u \xC2\xB7 %u MHz%s", (unsigned)((t.core + 500000u) / 1000000u),
                        (unsigned)((t.semc + 500000u) / 1000000u), (unsigned)((t.flexspi + 500000u) / 1000000u),
                        t.semc_on_core ? " \xC2\xB7 RAM = CPU" : "");     /* the SDRAM's clock is the core's */
        return -1;
    }
    case R_CPU_TEMP: {                      /* now, the highest since start-up, the clock */
        const struct sysmon *m = sysmon_get();
        char now[24], max[32] = "";
        sysmon_temp_text(m->temp, now, sizeof now);
        if (m->temp_max != PLAT_TEMP_NONE) {
            max[0] = ' ', max[1] = '\xC2', max[2] = '\xB7', max[3] = ' ';
            lv_snprintf(max + 4, sizeof max - 4, T(MSG_SETTINGS_TEMP_MAX), (m->temp_max + 5) / 10);
        }
        lv_snprintf(out, size, "%s%s \xC2\xB7 %d MHz", now, max,
                    settings_cpu_mhz[st->cpu_clock < SETTINGS_CPU_CHOICES ? st->cpu_clock : 0]);
        return -1;
    }
    default:            out[0] = 0; return -1;
    }
}

/* the line under a group's name: what it is set to */
static void card_status(const struct ui_ctx *ui, int c, char *out, unsigned size)
{
    const struct settings *st = ui->settings;
    const struct globals *g = ui->globals;
    char a[48], b[48];
    switch (c) {
    case 0:
        value_text(ui, R_INPUT_MODE, a, sizeof a);
        value_text(ui, R_INPUT_LEVEL, b, sizeof b);
        lv_snprintf(out, size, "%s \xC2\xB7 %s", a, b);
        break;
    case 1:
        lv_snprintf(out, size, T(st->tuner_mute ? MSG_SETTINGS_STATUS_TUNER_MUTE : MSG_SETTINGS_STATUS_TUNER_SOUND),
                    st->a4);
        break;
    case 2:
        value_text(ui, R_USB_MODE, out, size);
        break;
    case 3:
        lv_snprintf(out, size, "%d\xE2\x80\x93%d \xC2\xB7 %d\xE2\x80\x93%d", g->exp_min[0], g->exp_max[0], g->exp_min[1],
                    g->exp_max[1]);
        break;
    case 4:
        value_text(ui, R_EQ, out, size);
        break;
    case 5:
        value_text(ui, R_EXP2_JACK, out, size);
        break;
    case 6:
        value_text(ui, R_MIDI_SOURCE, out, size);
        break;
    case 7:
        if (g->tempo_mode && g->bpm)
            lv_snprintf(out, size, T(MSG_SETTINGS_STATUS_TEMPO), g->bpm);
        else if (st->spill && st->spill < SETTINGS_SPILL_CHOICES)
            lv_snprintf(out, size, T(MSG_SETTINGS_STATUS_SPILL), settings_spill_ms[st->spill] / 1000);
        else
            lv_snprintf(out, size, "%s", T(MSG_SETTINGS_STATUS_NO_SPILL));
        break;
    case 8:
        lv_snprintf(out, size, T(MSG_SETTINGS_STATUS_LINKS), ui->rig->global.count);
        break;
    case 9:
        lv_snprintf(out, size, T(MSG_SETTINGS_STATUS_BRIGHTNESS), st->brightness);
        break;
    case 10:
        latency_text(out, size);
        break;
    default: {
        int t = sysmon_get()->temp;
        if (st->cpu_clock && st->cpu_clock < SETTINGS_CPU_CHOICES) {   /* overclocked: say so */
            sysmon_temp_text(t, a, sizeof a);
            if (t != PLAT_TEMP_NONE)
                lv_snprintf(out, size, "%d MHz \xC2\xB7 %s", settings_cpu_mhz[st->cpu_clock], a);
            else
                lv_snprintf(out, size, "%d MHz", settings_cpu_mhz[st->cpu_clock]);
        } else {
            lv_snprintf(out, size, T(MSG_SETTINGS_STATUS_VERSION), WAVEOD_VERSION);
        }
        break;
    }
    }
}

/* ---------------------------------------------------------------- touch */



/* a drag sideways on a setting: a step per DRAG_PX */
static void drag(struct ui_ctx *ui, const struct gesture *g, int row)
{
    if (g->first) {
        s.drag_start = 0;
        s.drag_row = row;
    }
    int steps = g->dx / DRAG_PX;
    if (steps != s.drag_start && s.drag_row >= 0) {
        change(ui, s.drag_row, steps - s.drag_start);
        s.drag_start = steps;
    }
}

static void on_about(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_DRAG && drag_is_horizontal(g)) {     /* sideways on a row: its value */
        int i = g->first ? s.about_top + list_col_row_at(&s.about, g->y - g->dy) : -1;
        if (g->first && i >= 0 && i < ABOUT_ROWS) {
            s.about_sel = i;
            ui->rev++;
        }
        int row = about_rows[s.about_sel];
        if (row == R_CPU_CLOCK || row == R_DIAG || row == R_SAFETY_TEST)
            drag(ui, g, g->first ? row : s.drag_row);
        return;
    }
    int i = list_col_touch(&s.about, g, &s.about_top, ABOUT_ROWS);
    if (i == -2) {
        keep_cursor(&s.about_sel, s.about_top, ABOUT_VIS);
        ui->rev++;
    } else if (i >= 0) {
        s.about_sel = i;
        activate(ui, about_rows[i]);
        ui->rev++;
    }
}

/* ---------------------------------------------------------------- drawing */

static void on_group_list(struct ui_ctx *ui, const struct gesture *g);
static void on_sub_screen(struct ui_ctx *ui, const struct gesture *g);

static void create(struct ui_ctx *ui, lv_obj_t *root)
{
    (void)ui;
    /* main group list */
    list_col_create(&s.group_list, root, UI_GUTTER, LIST_Y, UI_W - 2 * UI_GUTTER, GROUP_ROW_H, GROUP_VIS, on_group_list);
    for (int i = 0; i < LIST_COL_MAX; i++) {
        lv_obj_t *box = s.group_list.rows[i].box;
        s.group_icon[i] = theme_icon(box, &icon_g_io, C_SECOND);
        lv_obj_set_pos(s.group_icon[i], GROUP_PAD - LIST_COL_RING, (GROUP_ROW_H - GROUP_ICON_SZ) / 2 - LIST_COL_RING);
        s.group_value[i] = theme_label(box, &font_body_16, C_SECOND, 0);
        lv_obj_align(s.group_value[i], LV_ALIGN_RIGHT_MID, -GROUP_PAD + LIST_COL_RING, 0);
        s.group_value_set[i] = 0;
    }
    /* generic parameter sub-screen list (reuses About layout) */
    list_col_create(&s.sub_list, root, UI_GUTTER, LIST_Y, UI_W - 2 * UI_GUTTER, ABOUT_ROW, ABOUT_VIS, on_sub_screen);
    for (int i = 0; i < ABOUT_VIS; i++) {
        lv_obj_t *box = s.sub_list.rows[i].box;
        s.sub_value[i] = theme_label(box, &font_body_16, C_SECOND, 0);
        lv_obj_align(s.sub_value[i], LV_ALIGN_RIGHT_MID, -ABOUT_PAD + LIST_COL_RING, 0);
        s.sub_caret[i] = theme_icon(box, &icon_next_12, C_SECOND);
        lv_obj_align(s.sub_caret[i], LV_ALIGN_RIGHT_MID, -ABOUT_PAD + LIST_COL_RING, 0);
        s.sub_value_set[i] = 0;
    }
    show(s.sub_list.card, 0);
    /* About list (unchanged layout) */
    list_col_create(&s.about, root, UI_GUTTER, ABOUT_Y, UI_W - 2 * UI_GUTTER, ABOUT_ROW, ABOUT_VIS, on_about);
    int rw = UI_W - 2 * UI_GUTTER - LIST_COL_PAD - LIST_COL_END;
    for (int i = 0; i < ABOUT_VIS; i++) {
        lv_obj_t *box = s.about.rows[i].box;
        s.about_value[i] = theme_label(box, &font_body_16, C_SECOND, 0);
        lv_obj_align(s.about_value[i], LV_ALIGN_RIGHT_MID, -ABOUT_PAD, 0);
        s.about_caret[i] = theme_icon(box, &icon_next_12, C_SECOND);
        lv_obj_align(s.about_caret[i], LV_ALIGN_RIGHT_MID, -ABOUT_PAD + LIST_COL_RING, 0);
        s.about_value_set[i] = 0;
        if (i < ABOUT_VIS - 1)
            theme_box(s.about.card, LIST_COL_PAD + ABOUT_PAD, LIST_COL_PAD + (i + 1) * ABOUT_ROW, rw - ABOUT_PAD, 1,
                      C_RAISED);
    }
    show(s.about.card, 0);
}

static void enter(struct ui_ctx *ui)
{
    (void)ui;
    for (int n = 0; n < 2; n++)
        s.exp_seen[n] = -1;
    /* the place is kept: coming back from a screen a group opens (the tuner, the EQ, the calibration, the
       controls, the latency test) returns to that group, and a screen rebuilt for a language or a theme stays
       on the page it was on. The statics at zero are the top of the list, a fresh start. */
    s.follow = 1;                           /* the cursor's row in view */
}

static void leave(struct ui_ctx *ui)
{
    if (diag_shown())
        diag_toggle();
    int err = settings_save(ui->settings, &ui->rig->src);
    err |= globals_save(ui->globals, &ui->rig->src);
    if (err)
        ui_toast(T(MSG_SETTINGS_SAVE_FAILED));
}

/* the pedals' values, the latency result and the temperature are on screen: redraw when they move */
static void tick(struct ui_ctx *ui)
{
    struct latency_result r;
    latency_get(&r);
    int moved = r.seq != s.lat_seen || sysmon_get()->seq != s.temp_seen;
    s.lat_seen = r.seq;
    s.temp_seen = sysmon_get()->seq;
    if (s.in_sub && s.sub_group == 3)       /* EXP group sub-screen: pedal values live */
        for (int n = 0; n < 2; n++) {
            int v = expression_value(ui->pedals, n);
            moved |= v != s.exp_seen[n];
            s.exp_seen[n] = v;
        }
    if (moved)
        ui->rev++;
}

static void refresh_list(struct ui_ctx *ui)
{
    if (s.follow)                           /* the cursor moved (MENU): bring it into view, else leave the
                                               list where the finger scrolled it */
        list_col_keep(&s.group_top, s.group_sel, GROUP_VIS, CARDS);
    s.follow = 0;
    list_col_clamp(&s.group_top, GROUP_VIS, CARDS);
    list_col_thumb(&s.group_list, s.group_top, CARDS);
    for (int i = 0; i < GROUP_VIS; i++) {
        int c = s.group_top + i;
        list_col_paint(&s.group_list, i, 0, c == s.group_sel);
        if (c >= CARDS) {
            show(s.group_list.rows[i].box, 0);
            continue;
        }
        show(s.group_list.rows[i].box, 1);
        char status[64];
        card_status(ui, c, status, sizeof status);
        theme_set_icon(s.group_icon[i], cards[c].icon, C_SECOND);
        list_col_name(&s.group_list, i, &font_body_16,
                      GROUP_PAD + GROUP_ICON_SZ + 6 - LIST_COL_RING,
                      UI_W - 2 * UI_GUTTER - LIST_COL_PAD - LIST_COL_END
                      - (GROUP_PAD + GROUP_ICON_SZ + 6) - GROUP_PAD - 6,
                      T(cards[c].name));
        set_hashed(s.group_value[i], &s.group_value_set[i], status);
    }
}

static void refresh_about(struct ui_ctx *ui)
{
    if (s.follow)
        list_col_keep(&s.about_top, s.about_sel, ABOUT_VIS, ABOUT_ROWS);
    s.follow = 0;
    list_col_clamp(&s.about_top, ABOUT_VIS, ABOUT_ROWS);
    list_col_thumb(&s.about, s.about_top, ABOUT_ROWS);
    for (int i = 0; i < ABOUT_VIS; i++) {
        int k = s.about_top + i, row = about_rows[k];
        char value[96], name[32];
        value_text(ui, row, value, sizeof value);
        /* a row that does something: the caret (the crash test once one is chosen) */
        int caret = row == R_CPU_CLOCK || row == R_DIAG || (row == R_SAFETY_TEST && s.test);
        uint32_t vc = C_SECOND;
        if (row == R_CPU_TEMP) {            /* red from 85 C */
            int t = sysmon_get()->temp;
            if (t != PLAT_TEMP_NONE && t >= 850)
                vc = C_CLIP;
        } else if (row == R_BOOT_LOCK) {    /* protected in green, a failed lock in red */
            int lock = flash_lock_state();
            vc = lock == FLASH_LOCK_ON ? C_TUNED : lock == FLASH_LOCK_FAILED ? C_CLIP : C_SECOND;
        }
        list_col_paint(&s.about, i, 0, k == s.about_sel);
        list_col_name(&s.about, i, &font_body_16, ABOUT_PAD - LIST_COL_RING, ABOUT_NAME_W, title(row, name, sizeof name));
        show(s.about_caret[i], caret);
        lv_obj_set_x(s.about_value[i], caret ? -ABOUT_PAD - CARET - 6 + LIST_COL_RING : -ABOUT_PAD + LIST_COL_RING);
        set_hashed(s.about_value[i], &s.about_value_set[i], value);
        theme_set_color(s.about_value[i], vc);
    }
}

static void open_group(struct ui_ctx *ui, int c)
{
    int dest = cards[c].open;
    switch (dest) {
    case R_TUNER:     activate(ui, R_TUNER); break;
    case R_EQ_EDIT:   activate(ui, R_EQ_EDIT); break;
    case R_CONTROLS:  activate(ui, R_CONTROLS); break;
    case R_CALIBRATE: activate(ui, R_EXP1_CAL); break;
    case R_LATENCY:   activate(ui, R_LATENCY); break;
    case R_ABOUT:
        s.in_sub = 1;
        s.sub_group = c;
        s.about_sel = 0;
        s.about_top = 0;
        ui->rev++;
        break;
    default:
        if (card_rows(c) > 0) {
            s.in_sub = 1;
            s.sub_group = c;
            s.sub_sel = 0;
            s.sub_top = 0;
            ui->rev++;
        }
        break;
    }
}

static void on_group_list(struct ui_ctx *ui, const struct gesture *g)
{
    int i = list_col_touch(&s.group_list, g, &s.group_top, CARDS);
    if (i == -2) {
        keep_cursor(&s.group_sel, s.group_top, GROUP_VIS);
        ui->rev++;
    } else if (i >= 0) {
        if (i == s.group_sel)
            open_group(ui, i);
        else {
            s.group_sel = i;
            ui->rev++;
        }
    }
}

static void refresh_sub(struct ui_ctx *ui)
{
    int nrows = card_rows(s.sub_group);
    if (s.follow)
        list_col_keep(&s.sub_top, s.sub_sel, ABOUT_VIS, nrows);
    s.follow = 0;
    list_col_clamp(&s.sub_top, ABOUT_VIS, nrows);
    list_col_thumb(&s.sub_list, s.sub_top, nrows);
    for (int i = 0; i < ABOUT_VIS; i++) {
        int k = s.sub_top + i;
        if (k >= nrows) {
            show(s.sub_list.rows[i].box, 0);
            continue;
        }
        int row = cards[s.sub_group].rows[k];
        char value[96], name[32];
        value_text(ui, row, value, sizeof value);
        const char *label = title(row, name, sizeof name);
        int caret = !is_info(row) || opens(row);
        list_col_paint(&s.sub_list, i, 0, k == s.sub_sel);
        list_col_name(&s.sub_list, i, &font_body_16, ABOUT_PAD - LIST_COL_RING, ABOUT_NAME_W, label);
        show(s.sub_caret[i], caret);
        lv_obj_set_x(s.sub_value[i], caret ? -ABOUT_PAD - CARET - 6 + LIST_COL_RING : -ABOUT_PAD + LIST_COL_RING);
        set_hashed(s.sub_value[i], &s.sub_value_set[i], value);
    }
}

static void on_sub_screen(struct ui_ctx *ui, const struct gesture *g)
{
    int nrows = card_rows(s.sub_group);
    if (drag_is_horizontal(g)) {
        int i = g->first ? s.sub_top + list_col_row_at(&s.sub_list, g->y - g->dy) : -1;
        if (g->first && i >= 0 && i < nrows) {
            s.sub_sel = i;
            ui->rev++;
        }
        int row = cards[s.sub_group].rows[s.sub_sel];
        if (row >= 0 && !is_info(row))
            drag(ui, g, row);
        return;
    }
    int i = list_col_touch(&s.sub_list, g, &s.sub_top, nrows);
    if (i == -2) {
        keep_cursor(&s.sub_sel, s.sub_top, ABOUT_VIS);
        ui->rev++;
    } else if (i >= 0) {
        s.sub_sel = i;
        activate(ui, cards[s.sub_group].rows[i]);
        ui->rev++;
    }
}

static void refresh(struct ui_ctx *ui)
{
    if (s.in_sub) {
        if (s.sub_group == C_ABOUT) {
            top_bar_sub_note(T(MSG_SETTINGS_ABOUT_TITLE), T(MSG_MENU_CARD_SETTINGS));
            show(s.group_list.card, 0);
            show(s.sub_list.card, 0);
            show(s.about.card, 1);
            refresh_about(ui);
        } else {
            top_bar_sub_note(T(cards[s.sub_group].name), T(MSG_MENU_CARD_SETTINGS));
            show(s.group_list.card, 0);
            show(s.about.card, 0);
            show(s.sub_list.card, 1);
            refresh_sub(ui);
        }
    } else {
        char note[96];
        lv_snprintf(note, sizeof note, "%s", T(MSG_SETTINGS_NOTE_GENERAL));
        top_bar_sub_note(T(MSG_MENU_CARD_SETTINGS), note);
        show(s.about.card, 0);
        show(s.sub_list.card, 0);
        show(s.group_list.card, 1);
        refresh_list(ui);
    }
}

static int input(struct ui_ctx *ui, const struct input_event *ev)
{
    int d = ui_turned(ev, ENC_MENU);
    if (d) {
        if (s.in_sub) {
            if (s.sub_group == C_ABOUT) {
                s.about_sel = clamp(s.about_sel + d, 0, ABOUT_ROWS - 1);
            } else {
                s.sub_sel = clamp(s.sub_sel + d, 0, card_rows(s.sub_group) - 1);
            }
            ui->rev++;
        } else {
            s.group_sel = clamp(s.group_sel + d, 0, CARDS - 1);
            ui->rev++;
        }
        s.follow = 1;                       /* the cursor moved: bring it into view */
        return 1;
    }
    for (int k = ENC_KNOB1; k <= ENC_KNOB3; k++) {
        d = ui_turned(ev, k);
        if (!d)
            continue;
        int row = -1;
        if (s.in_sub) {
            if (s.sub_group == C_ABOUT)
                row = about_rows[s.about_sel];
            else {
                int nrows = card_rows(s.sub_group);
                if (s.sub_sel >= 0 && s.sub_sel < nrows)
                    row = cards[s.sub_group].rows[s.sub_sel];
            }
        }
        if (row >= 0 && !is_info(row))
            change(ui, row, d);
        return 1;
    }
    if (ui_pressed(ev, BTN_MENU)) {
        if (s.in_sub) {
            if (s.sub_group == C_ABOUT)
                activate(ui, about_rows[s.about_sel]);
            else {
                int nrows = card_rows(s.sub_group);
                if (s.sub_sel >= 0 && s.sub_sel < nrows)
                    activate(ui, cards[s.sub_group].rows[s.sub_sel]);
            }
        } else {
            open_group(ui, s.group_sel);
        }
        return 1;
    }
    if (ui_pressed(ev, BTN_EXIT) || ui_pressed(ev, BTN_GLOBAL)) {
        if (diag_shown()) {
            diag_toggle();
            ui->rev++;
        } else if (s.in_sub) {
            s.in_sub = 0;
            ui->rev++;
        } else {
            ui_back();
        }
        return 1;
    }
    return ui_pressed(ev, BTN_EFX) && diag_shown();    /* the panel stays up: not the chain under it */
}

const struct screen screen_settings = { create, enter, refresh, input, leave, tick };
