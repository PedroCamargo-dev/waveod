/*
 * Interactive live host driver for WaveOD Firmware Emulator (macOS Tutorial & Recording App).
 * Completely separate from main_host.c (waveod-sim) and firmware builds — zero side effects.
 */
#include "app/app.h"
#include "host/host.h"
#include "model/rig.h"
#include "model/settings.h"
#include "platform/audio.h"
#include "platform/controls.h"
#include "platform/display.h"
#include <stdint.h>
#include <string.h>

#define TICK_MS 10

static uint64_t sim_ms;
static uint64_t audio_done;
static uint8_t rgba_buf[DISPLAY_W * DISPLAY_H * 4];

static void sync_rgba(void)
{
    const uint32_t *px = host_display_pixels();
    uint8_t *dst = rgba_buf;
    for (int i = 0; i < DISPLAY_W * DISPLAY_H; i++) {
        uint32_t c = px[i];
        dst[0] = (uint8_t)((c >> 16) & 0xff);
        dst[1] = (uint8_t)((c >> 8) & 0xff);
        dst[2] = (uint8_t)(c & 0xff);
        dst[3] = 255;
        dst += 4;
    }
}

int wv_live_init(const char *fw_path, int lang)
{
    sim_ms = 0;
    audio_done = 0;
    if (!fw_path || host_flash_load_firmware(fw_path) != 0)
        return -1;
    host_pot_set(POT_MASTER, 2048);
    host_pot_set(POT_EXP1, 4095);
    host_pot_set(POT_EXP2, 0);
    app_init();
    if (lang >= 0)
        app_settings()->language = (uint8_t)lang;
    sync_rgba();
    return 0;
}

void wv_live_step(uint32_t total_ms)
{
    if (total_ms < TICK_MS)
        total_ms = TICK_MS;
    for (uint32_t t = 0; t < total_ms; t += TICK_MS) {
        host_time_advance(TICK_MS);
        sim_ms += TICK_MS;
        uint64_t want = sim_ms * 44100ULL / 1000ULL / AUDIO_FRAMES;
        if (want > audio_done) {
            host_audio_run((int)(want - audio_done));
            audio_done = want;
        }
        app_step();
    }
    sync_rgba();
}

const uint8_t *wv_live_rgba(void)
{
    return rgba_buf;
}

void wv_live_touch(int pressed, int x, int y)
{
    if (x < 0) x = 0;
    if (x >= DISPLAY_W) x = DISPLAY_W - 1;
    if (y < 0) y = 0;
    if (y >= DISPLAY_H) y = DISPLAY_H - 1;
    host_touch_set(pressed ? 1 : 0, x, y);
}

void wv_live_buttons(uint32_t mask, int pressed)
{
    host_buttons_set(mask, pressed ? 1 : 0);
}

void wv_live_encoder(int enc, int delta)
{
    if (enc >= 0 && enc < ENC_COUNT && delta != 0)
        host_encoder_turn(enc, delta);
}

void wv_live_pot(int pot, int value)
{
    if (pot < 0 || pot >= POT_COUNT)
        return;
    if (value < 0) value = 0;
    if (value > 4095) value = 4095;
    host_pot_set(pot, (uint16_t)value);
}

void wv_live_tone(double hz, double level)
{
    host_audio_tone(hz, level);
}

void wv_live_set_theme(int theme)
{
    if (theme >= 0 && theme <= 4) {
        app_settings()->theme = (uint8_t)theme;
        settings_apply(app_settings());
    }
}

void wv_live_set_lang(int lang)
{
    if (lang >= 0) {
        app_settings()->language = (uint8_t)lang;
        settings_apply(app_settings());
    }
}

void wv_live_load_preset(int idx)
{
    if (idx >= 0 && idx < 240)
        rig_load(app_rig(), idx);
}

void wv_live_leds(char *out, unsigned size)
{
    host_leds_text(out, size);
}

int wv_live_save_png(const char *path)
{
    return host_display_save_png(path);
}
