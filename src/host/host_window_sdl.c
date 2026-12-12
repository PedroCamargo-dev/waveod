/*
 * The simulator in a window (SDL2, Linux/macOS): the pedal's screen at a whole-number scale, pixel for pixel,
 * the mouse as the finger and the keyboard as the pedal's controls. Time passes as on the clock. The script's
 * command "window" opens it where the script stands and goes on when it is closed (host/main_host.c).
 *
 * Port of host_window.c (Win32) to SDL2. Same key bindings, same touch semantics, same timing model.
 */
#include "host/host.h"
#include "platform/controls.h"
#include "platform/display.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#ifdef __linux__

#include <SDL2/SDL.h>

#define TICK_MS 10 /* the main loop's (main_host.c) */
#define LATE_MS 200 /* time owed beyond this is dropped (the window was dragged, a breakpoint) */
#define DOCK_Y (DISPLAY_H - 60) /* the knobs' cards: the wheel over one turns its knob */
#define POT_STEP 256
#define SCALE_MAX 4

static const char help[] =
    "\n"
    "  mouse             the finger: click, drag, hold\n"
    "  wheel             the MENU knob; over the three cards along the bottom: knob 1, 2 or 3\n"
    "  Left / Right      the MENU knob        Enter  push MENU        Esc  EXIT\n"
    "  1 2 / 3 4 / 5 6   knob 1 / 2 / 3, down and up\n"
    "  A B C D           the footswitches (hold the key for a long press, two keys for a pair)\n"
    "  Up / Down         BANK + / BANK -\n"
    "  E  EFX     S  SAVE     R  DRUM     G  GLOBAL     T  CTRL     X  the pedal's toe switch\n"
    "  F1 F2             the external footswitches\n"
    "  PgUp / PgDn       expression pedal 1\n"
    "  F5 F6 F7 F8       theme: Dark, Midnight, Carbon, Light\n"
    "  N                 a 220 Hz tone on the guitar input, on and off\n"
    "  F9                the window's size: 1x to 4x\n"
    "  F12               a picture of the screen into the --out folder\n"
    "\n";

static const struct { SDL_Keycode key; uint32_t button; } keys[] = {
    { SDLK_RETURN, BTN_MENU }, { SDLK_ESCAPE, BTN_EXIT }, { SDLK_e, BTN_EFX }, { SDLK_s, BTN_SAVE },
    { SDLK_r, BTN_DRUM }, { SDLK_g, BTN_GLOBAL }, { SDLK_t, BTN_CTRL }, { SDLK_x, BTN_EXP },
    { SDLK_a, BTN_FS_A }, { SDLK_b, BTN_FS_B }, { SDLK_c, BTN_FS_C }, { SDLK_d, BTN_FS_D },
    { SDLK_UP, BTN_BANK_UP }, { SDLK_DOWN, BTN_BANK_DOWN }, { SDLK_F1, BTN_EXT1 }, { SDLK_F2, BTN_EXT2 },
};
static const struct { SDL_Keycode key; int8_t enc, by; } turns[] = {
    { SDLK_LEFT, ENC_MENU, -1 }, { SDLK_RIGHT, ENC_MENU, 1 },
    { SDLK_1, ENC_KNOB1, -1 }, { SDLK_2, ENC_KNOB1, 1 },
    { SDLK_3, ENC_KNOB2, -1 }, { SDLK_4, ENC_KNOB2, 1 },
    { SDLK_5, ENC_KNOB3, -1 }, { SDLK_6, ENC_KNOB3, 1 },
};

static struct {
    SDL_Window *wnd;
    SDL_Renderer *ren;
    SDL_Texture *tex;
    void (*command)(const char *cmd);
    const char *dir; /* where the pictures go */
    int scale;
    int open;
    int touching; /* the finger is down for the application */
    int fresh; /* and no time has passed since: a release waits for some */
    int lift; /* the button came up meanwhile */
    int x, y;
    int pedal; /* expression pedal 1, 0..4095 */
    int tone;
    int shots;
} w;

static void size_to_scale(void)
{
    SDL_SetWindowSize(w.wnd, DISPLAY_W * w.scale, DISPLAY_H * w.scale);
}

static void paint(void)
{
    const uint32_t *px = host_display_pixels();
    SDL_UpdateTexture(w.tex, NULL, px, DISPLAY_W * 4);
    SDL_RenderClear(w.ren);
    SDL_RenderCopy(w.ren, w.tex, NULL, NULL);
    SDL_RenderPresent(w.ren);
}

static void finger(int mx, int my)
{
    int x = mx / w.scale, y = my / w.scale;
    w.x = x < 0 ? 0 : x >= DISPLAY_W ? DISPLAY_W - 1 : x;
    w.y = y < 0 ? 0 : y >= DISPLAY_H ? DISPLAY_H - 1 : y;
}

static void key_down(SDL_Keycode key, int repeat)
{
    char cmd[64];
    for (unsigned i = 0; i < sizeof turns / sizeof turns[0]; i++)
        if (turns[i].key == key)
            host_encoder_turn(turns[i].enc, turns[i].by);
    if (key == SDLK_PAGEUP || key == SDLK_PAGEDOWN) {
        w.pedal += key == SDLK_PAGEUP ? POT_STEP : -POT_STEP;
        w.pedal = w.pedal < 0 ? 0 : w.pedal > 4095 ? 4095 : w.pedal;
        host_pot_set(POT_EXP1, (uint16_t)w.pedal);
    }
    if (repeat) /* the keyboard's own repeat: a held button stays one press */
        return;
    for (unsigned i = 0; i < sizeof keys / sizeof keys[0]; i++)
        if (keys[i].key == key)
            host_buttons_set(keys[i].button, 1);
    if (key >= SDLK_F5 && key <= SDLK_F8) {
        snprintf(cmd, sizeof cmd, "theme:%d", (int)(key - SDLK_F5));
        w.command(cmd);
    } else if (key == SDLK_n) {
        w.tone = !w.tone;
        w.command(w.tone ? "tone:220" : "tone:0");
    } else if (key == SDLK_F9) {
        w.scale = w.scale % SCALE_MAX + 1;
        size_to_scale();
    } else if (key == SDLK_F12) {
        w.command("shot:window");
        char from[600], to[600];
        snprintf(from, sizeof from, "%s/window.png", w.dir);
        do
            snprintf(to, sizeof to, "%s/window_%03d.png", w.dir, ++w.shots);
        while (access(to, F_OK) == 0);
        if (rename(from, to) == 0)
            printf("%s\n", to);
        fflush(stdout);
    }
}

void host_window(void (*run)(uint32_t ms), void (*command)(const char *cmd), const char *dir, int scale)
{
    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return;
    }
    w.command = command;
    w.dir = dir;
    w.scale = scale < 1 ? 2 : scale > SCALE_MAX ? SCALE_MAX : scale;
    w.wnd = SDL_CreateWindow("waveod simulator", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                             DISPLAY_W * w.scale, DISPLAY_H * w.scale, SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE);
    if (!w.wnd) {
        fprintf(stderr, "SDL_CreateWindow: %s\n", SDL_GetError());
        SDL_Quit();
        return;
    }
    w.ren = SDL_CreateRenderer(w.wnd, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!w.ren) {
        fprintf(stderr, "SDL_CreateRenderer: %s\n", SDL_GetError());
        SDL_DestroyWindow(w.wnd);
        SDL_Quit();
        return;
    }
    w.tex = SDL_CreateTexture(w.ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING,
                              DISPLAY_W, DISPLAY_H);
    if (!w.tex) {
        fprintf(stderr, "SDL_CreateTexture: %s\n", SDL_GetError());
        SDL_DestroyRenderer(w.ren);
        SDL_DestroyWindow(w.wnd);
        SDL_Quit();
        return;
    }
    SDL_SetRenderDrawColor(w.ren, 0, 0, 0, 255);
    fputs(help, stdout);
    fflush(stdout);
    w.open = 1;
    Uint32 last = SDL_GetTicks();
    unsigned owed = 0;
    while (w.open) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            switch (e.type) {
            case SDL_QUIT:
                w.open = 0;
                break;
            case SDL_MOUSEBUTTONDOWN:
                if (e.button.button == SDL_BUTTON_LEFT) {
                    finger(e.button.x, e.button.y);
                    w.touching = w.fresh = 1;
                    w.lift = 0;
                    host_touch_set(1, w.x, w.y);
                }
                break;
            case SDL_MOUSEMOTION:
                if (w.touching && !w.lift) {
                    finger(e.motion.x, e.motion.y);
                    host_touch_set(1, w.x, w.y);
                }
                break;
            case SDL_MOUSEBUTTONUP:
                if (e.button.button == SDL_BUTTON_LEFT && w.touching)
                    w.lift = 1;
                break;
            case SDL_MOUSEWHEEL: {
                int mx, my;
                SDL_GetMouseState(&mx, &my);
                int n = e.wheel.y; /* positive = scroll up = more */
                int x = mx / w.scale, y = my / w.scale;
                if (y >= DOCK_Y && y < DISPLAY_H && x >= 0 && x < DISPLAY_W)
                    host_encoder_turn(ENC_KNOB1 + x * 3 / DISPLAY_W, n);
                else
                    host_encoder_turn(ENC_MENU, -n);
                break;
            }
            case SDL_KEYDOWN:
                key_down(e.key.keysym.sym, e.key.repeat != 0);
                break;
            case SDL_KEYUP:
                for (unsigned i = 0; i < sizeof keys / sizeof keys[0]; i++)
                    if (keys[i].key == e.key.keysym.sym)
                        host_buttons_set(keys[i].button, 0);
                break;
            case SDL_WINDOWEVENT:
                if (e.window.event == SDL_WINDOWEVENT_FOCUS_LOST) {
                    for (unsigned i = 0; i < sizeof keys / sizeof keys[0]; i++)
                        host_buttons_set(keys[i].button, 0);
                }
                break;
            }
        }
        Uint32 now = SDL_GetTicks();
        owed += (unsigned)(now - last);
        last = now;
        if (owed > LATE_MS)
            owed = LATE_MS;
        if (owed < TICK_MS) {
            SDL_Delay(2);
            continue;
        }
        unsigned ms = owed / TICK_MS * TICK_MS;
        run(ms);
        owed -= ms;
        if (w.touching && w.fresh && !w.lift)
            w.fresh = 0;
        else if (w.touching && w.lift && w.fresh)
            w.fresh = 0; /* a click shorter than a step: down for this one, up at the next */
        else if (w.touching && w.lift) {
            host_touch_set(0, w.x, w.y);
            w.touching = w.lift = 0;
        }
        paint();
    }
    host_touch_set(0, w.x, w.y);
    for (unsigned i = 0; i < sizeof keys / sizeof keys[0]; i++)
        host_buttons_set(keys[i].button, 0);
    SDL_DestroyTexture(w.tex);
    SDL_DestroyRenderer(w.ren);
    SDL_DestroyWindow(w.wnd);
    SDL_Quit();
}

#else

void host_window(void (*run)(uint32_t ms), void (*command)(const char *cmd), const char *dir, int scale)
{
    (void)run, (void)command, (void)dir, (void)scale;
    fprintf(stderr, "window: requires SDL2 on Linux\n");
}

#endif