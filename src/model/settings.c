#include "model/settings.h"
#include "engine/audio_engine.h"
#include "engine/cabir.h"
#include "fw/settings_record.h"
#include "model/drum_user.h"
#include "model/io_volume.h"
#include "platform/display.h"
#include "platform/platform.h"
#include "platform/safety.h"
#include "platform/time.h"
#include <string.h>
#include "platform/sdram_code.h"           /* main-loop code: SDRAM, not ITCM */

/* Stored layout (little endian, version 1 of the record), the merged format:
 *   0..14  the shared prefix (up to scene_view)
 *   15     home_page (fork)              the upstream/shared layouts had theme here
 *   16     theme                         the upstream modes had tuner_mono here
 *   17     reserved                      (the old tuner_mono byte; written 0 so the offsets stay)
 *   18..23 io_cut[SETTINGS_JACKS]       100 - each jack's volume (0 = 100, the original's)
 *   24     master_out                    enum master_out with MASTER_LR and MASTER_LR_SAME swapped (stored_master)
 *   25     eq_profile                    0 = the first global EQ profile
 *   26     eq_outs                       the global EQ's outputs ^ L + R
 *   27     master_hold                   MASTER's hold, level + 1; 0 = not held
 *   28     boot_anim_off                 0 (older records) = the start-up animation plays
 *   29     stomp_view                    0 (older records) = the cards
 * Older records are read by their length: 18 = the fork's layout (home_page at 15, theme at 16, reserved at 17);
 * 16..27 = the shared/upstream layout (theme at 15, tuner_mono at 16, io_cut at 17..22, master_out at 23,
 * eq_profile at 24, eq_outs at 25, master_hold at 26; missing fields keep the defaults); 28..29 = either an
 * upstream record or a fork record truncated before stomp_view (master_hold at 27), told apart in settings_load. */
#define STORED_FORK 18
#define STORED_MERGED 30
#define STORED_V1 6                         /* the first layout, up to a4 */
#define SPILL_DEFAULT 3

struct stored {
    uint8_t brightness;
    uint8_t tuner_mute;
    uint8_t touch_cursor;
    uint8_t scene_mode;                     /* was reserved (0) */
    uint16_t a4;
    uint8_t cab_original;                   /* added: older records are 6 bytes, read as 0 */
    uint8_t spill;                          /* the choice + 1; 0 (older records) = the default */
    uint8_t tuner_strobe;                   /* the tuner view (kept name): 0 needle, 1 strobe, 2 poly */
    uint8_t scene_manual;                   /* added: 0 (older records) = AUTO */
    uint8_t drum_user;                      /* added: 0 (older records) = the bank's pattern */
    uint8_t language;                       /* added: 0 (older records) = English */
    uint8_t ctl_list;                       /* added: 0 (older records) = CONTROLES as cards */
    uint8_t cpu_clock;                      /* added: 0 (older records) = 600 MHz */
    uint8_t scene_view;                     /* added: 0 (older records) = the cards */
    uint8_t home_page;                      /* added: 0 (older records) = LAST, the mode it was left in */
    uint8_t theme;                          /* added: 0 (older records) = Dark */
    uint8_t reserved;                       /* the old tuner_mono byte: written 0 */
    uint8_t io_cut[SETTINGS_JACKS];         /* 100 - each jack's volume; INPUT and AUX IN stay 0 */
    uint8_t master_out;                     /* enum master_out with MASTER_LR and MASTER_LR_SAME swapped */
    uint8_t eq_profile;
    uint8_t eq_outs;
    uint8_t master_hold;
    uint8_t boot_anim_off;                  /* added: 0 (older records) = the start-up animation plays */
    uint8_t stomp_view;                     /* added: 0 (older records) = the cards */
};
_Static_assert(sizeof(struct stored) == STORED_MERGED, "the stored layout is the merged one");

const uint16_t settings_spill_ms[SETTINGS_SPILL_CHOICES] = { 0, 2000, 5000, 10000, 20000 };
const uint16_t settings_cpu_mhz[SETTINGS_CPU_CHOICES] = { 600, 696, 720, 792, 816 };

/* master_out as stored and back (the same swap both ways): L = R, the pedal's own MASTER, is 0 */
static uint8_t stored_master(uint8_t v)
{
    return v == MASTER_LR ? MASTER_LR_SAME : v == MASTER_LR_SAME ? MASTER_LR : v;
}

static const struct settings defaults = {
    .brightness = 60, .a4 = 440, .tuner_mute = 1, .spill = SPILL_DEFAULT,
    .tuner_view = TUNER_NEEDLE, .home_page = SETTINGS_HOME_LAST, .theme = 0,
    .io_vol = { 100, 100, 100, 100, 100, 100 }, .master_out = MASTER_LR_SAME, .eq_profile = 0,
    .eq_outs = GEQ_OUT_DEFAULT, .master_hold = 0,
};
static uint8_t clock_applied;               /* the cpu_clock the core runs at (0 = 600 MHz, the start-up's) */
static uint8_t clock_started;               /* settings_start_clock ran: the watchdogs are armed */

#define SAVE_AFTER_MS 2000

static uint8_t touched;
static uint32_t touched_at;
static uint32_t generation;

uint32_t settings_generation(void)
{
    return generation;
}

static void to_stored(const struct settings *s, struct stored *o)
{
    memset(o, 0, sizeof *o);
    o->brightness = s->brightness;
    o->tuner_mute = s->tuner_mute;
    o->touch_cursor = s->touch_cursor;
    o->scene_mode = s->scene_mode;
    o->a4 = s->a4;
    o->cab_original = s->cab_original;
    o->spill = s->spill == SPILL_DEFAULT ? 0 : (uint8_t)(s->spill + 1);
    o->tuner_strobe = s->tuner_view;
    o->scene_manual = s->scene_manual;
    o->drum_user = s->drum_user;
    o->language = s->language;
    o->ctl_list = s->ctl_list;
    o->cpu_clock = s->cpu_clock;
    o->scene_view = s->scene_view;
    o->home_page = s->home_page;
    o->theme = s->theme;
    for (int j = 0; j < SETTINGS_JACKS; j++)
        if (j != JACK_INPUT && j != JACK_AUX)
            o->io_cut[j] = (uint8_t)(100 - (s->io_vol[j] <= 100 ? s->io_vol[j] : 100));
    o->master_out = stored_master(s->master_out);
    o->eq_profile = s->eq_profile;
    o->eq_outs = (uint8_t)((s->eq_outs ^ GEQ_OUT_DEFAULT) & GEQ_OUT_ALL);
    o->master_hold = s->master_hold <= 101 ? s->master_hold : 0;
    o->boot_anim_off = s->boot_anim_off != 0;
    o->stomp_view = s->stomp_view;
}

void settings_load(struct settings *s, const struct preset_source *src)
{
    struct stored o;
    uint8_t raw[sizeof(struct stored)];
    *s = defaults;
    int n = settings_record_read(src, raw, sizeof raw);
    if (n < STORED_V1)
        return;
    const uint8_t *p = raw;
    if (p[0] >= 10 && p[0] <= 100)
        s->brightness = p[0];
    uint16_t a4 = (uint16_t)(p[4] | (uint16_t)p[5] << 8);
    if (a4 >= 430 && a4 <= 450)
        s->a4 = a4;
    s->tuner_mute = p[1] != 0;
    s->touch_cursor = p[2] != 0;
    s->scene_mode = p[3] == 1;
    s->cab_original = p[6] == 1;
    if (p[7] >= 1 && p[7] <= SETTINGS_SPILL_CHOICES)
        s->spill = (uint8_t)(p[7] - 1);
    s->tuner_view = p[8] <= TUNER_POLY ? p[8] : TUNER_NEEDLE;
    s->scene_manual = p[9] == 1;
    s->drum_user = p[10] <= DRUM_USER_SLOTS ? p[10] : 0;
    s->language = p[11] < SETTINGS_LANGUAGES ? p[11] : 0;
    s->ctl_list = p[12] == 1;
    s->cpu_clock = p[13] < SETTINGS_CPU_CHOICES ? p[13] : 0;
    s->scene_view = p[14] < SETTINGS_SCENE_VIEWS ? p[14] : 0;
    if (n == STORED_FORK) {
        /* the fork's own layout: home_page at 15, theme at 16, reserved at 17 */
        s->home_page = p[15] < SETTINGS_HOME_CHOICES ? p[15] : SETTINGS_HOME_LAST;
        s->theme = p[16] < SETTINGS_THEMES ? p[16] : 0;
    } else if (n >= STORED_MERGED) {
        memcpy(&o, raw, sizeof o);
        s->home_page = o.home_page < SETTINGS_HOME_CHOICES ? o.home_page : SETTINGS_HOME_LAST;
        s->theme = o.theme < SETTINGS_THEMES ? o.theme : 0;
        for (int j = 0; j < SETTINGS_JACKS; j++)
            if (j != JACK_INPUT && j != JACK_AUX)
                s->io_vol[j] = (uint8_t)(o.io_cut[j] <= 100 ? 100 - o.io_cut[j] : 100);
        s->master_out = o.master_out < SETTINGS_MASTER_OUTS ? stored_master(o.master_out) : MASTER_LR_SAME;
        s->eq_profile = o.eq_profile < EQ_PROFILES ? o.eq_profile : 0;
        s->eq_outs = (uint8_t)((o.eq_outs ^ GEQ_OUT_DEFAULT) & GEQ_OUT_ALL);
        s->master_hold = o.master_hold <= 101 ? o.master_hold : 0;
        s->boot_anim_off = o.boot_anim_off == 1;
        s->stomp_view = o.stomp_view < SETTINGS_STOMP_VIEWS ? o.stomp_view : 0;
    } else if (n >= 28 && p[26] <= 7 && (p[27] > 1 || p[16] > 1 || p[18] == 0)) {
        /* a fork record truncated to 28/29 bytes (the merged layout without stomp_view): home_page at 15,
           theme at 16, io_cut at 18..23, master_out at 24, eq_profile at 25, eq_outs at 26, master_hold at 27,
           boot_anim_off at 28. Told from the upstream layout by p[26] <= 7 (its eq_outs, masked to 7) and one of:
           p[27] > 1 (a master_hold, not the upstream boot_anim_off), p[16] > 1 (a theme, not tuner_mono),
           or p[18] == 0 (the fork's INPUT io_cut, always 0; the upstream RETURN cut is not). */
        s->home_page = p[15] < SETTINGS_HOME_CHOICES ? p[15] : SETTINGS_HOME_LAST;
        s->theme = p[16] < SETTINGS_THEMES ? p[16] : 0;
        if (n >= 24)
            for (int j = 0; j < SETTINGS_JACKS; j++)
                if (j != JACK_INPUT && j != JACK_AUX)
                    s->io_vol[j] = (uint8_t)(p[18 + j] <= 100 ? 100 - p[18 + j] : 100);
        if (n >= 25 && p[24] < SETTINGS_MASTER_OUTS)
            s->master_out = stored_master(p[24]);
        if (n >= 26 && p[25] < EQ_PROFILES)
            s->eq_profile = p[25];
        if (n >= 27)
            s->eq_outs = (uint8_t)((p[26] ^ GEQ_OUT_DEFAULT) & GEQ_OUT_ALL);
        if (n >= 28 && p[27] <= 101)
            s->master_hold = p[27];
        if (n >= 29)
            s->boot_anim_off = p[28] == 1;
        /* stomp_view: byte 29, absent in a truncated record */
    } else {
        /* the shared/upstream layout: theme at 15, tuner_mono at 16 (the three views replace it),
           io_cut at 17..22, master_out at 23, eq_profile at 24, eq_outs at 25, master_hold at 26 */
        if (n >= 16)
            s->theme = p[15] < SETTINGS_THEMES ? p[15] : 0;
        if (n >= 23)
            for (int j = 0; j < SETTINGS_JACKS; j++)
                if (j != JACK_INPUT && j != JACK_AUX)
                    s->io_vol[j] = (uint8_t)(p[17 + j] <= 100 ? 100 - p[17 + j] : 100);
        if (n >= 24 && p[23] < SETTINGS_MASTER_OUTS)
            s->master_out = stored_master(p[23]);
        if (n >= 25 && p[24] < EQ_PROFILES)
            s->eq_profile = p[24];
        if (n >= 26)
            s->eq_outs = (uint8_t)((p[25] ^ GEQ_OUT_DEFAULT) & GEQ_OUT_ALL);
        if (n >= 27 && p[26] <= 101)
            s->master_hold = p[26];
        if (n >= 28)
            s->boot_anim_off = p[27] == 1;          /* the upstream layout's padding byte */
        if (n >= 29 && p[28] < SETTINGS_STOMP_VIEWS)
            s->stomp_view = p[28];
    }
}

void settings_apply(const struct settings *s)
{
    generation++;
    display_backlight(s->brightness);
    cabir_set_in_use(!s->cab_original);         /* the chain follows at its next build */
    io_volume_apply(s);
    engine_set_global_eq_outs(s->eq_outs);
    engine_set_spill(settings_spill_ms[s->spill < SETTINGS_SPILL_CHOICES ? s->spill : SPILL_DEFAULT]);
    uint8_t clock = s->cpu_clock < SETTINGS_CPU_CHOICES ? s->cpu_clock : 0;
    if (clock_started && clock != clock_applied) {     /* at once; a crash with it on turns it off (app/recovery.c) */
        safety_note_clock(clock > clock_applied ? clock : clock_applied);    /* while it moves: the higher */
        engine_set_core_hz(plat_set_core_mhz(settings_cpu_mhz[clock], engine_set_core_hz));   /* then measured */
        safety_note_clock(clock);
        clock_applied = clock;
    }
}

void settings_start_clock(const struct settings *s)
{
    clock_started = 1;
    settings_apply(s);
}

int settings_save(const struct settings *s, struct preset_source *src)
{
    struct stored now, before;
    to_stored(s, &now);
    int stored = settings_record_read(src, &before, sizeof before);
    if (stored >= STORED_V1 && memcmp(&now, &before, sizeof now) == 0)
        return 0;                           /* unchanged */
    if (stored < 0 && s->brightness == defaults.brightness && s->a4 == defaults.a4 &&
        s->tuner_mute == defaults.tuner_mute && s->touch_cursor == defaults.touch_cursor &&
        s->scene_mode == defaults.scene_mode && s->cab_original == defaults.cab_original &&
        s->spill == defaults.spill && s->tuner_view == defaults.tuner_view &&
        s->scene_manual == defaults.scene_manual && s->drum_user == defaults.drum_user &&
        s->language == defaults.language && s->ctl_list == defaults.ctl_list &&
        s->cpu_clock == defaults.cpu_clock && s->scene_view == defaults.scene_view && s->theme == defaults.theme &&
        s->home_page == defaults.home_page && s->master_out == defaults.master_out &&
        s->eq_profile == defaults.eq_profile && s->eq_outs == defaults.eq_outs &&
        s->master_hold == defaults.master_hold && s->boot_anim_off == defaults.boot_anim_off &&
        s->stomp_view == defaults.stomp_view &&
        memcmp(s->io_vol, defaults.io_vol, sizeof s->io_vol) == 0)
        return 0;                           /* nothing stored and nothing to store */
    int flash = engine_flash_begin();     /* the audio plays on: nothing in it reads the flash */
    int err = settings_record_write(src, &now, sizeof now);
    engine_flash_end(flash);
    return err;
}

void settings_touch(void)
{
    touched = 1;
    touched_at = time_ms();
}

void settings_poll(const struct settings *s, struct preset_source *src)
{
    if (touched && time_ms() - touched_at >= SAVE_AFTER_MS) {
        touched = 0;
        settings_save(s, src);
    }
}
