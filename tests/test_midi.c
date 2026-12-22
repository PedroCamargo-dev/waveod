/* midi/midi.c against fake ports: parsing, filters, bank select, thru, the clock in and out. */
#include "midi/midi.h"
#include "platform/midi_hw.h"
#include "test.h"
#include "usb/usb_midi.h"
#include <string.h>

/* ---------------------------------------------------------------- fakes */

static struct {
    uint8_t in[2][256];
    int in_len[2];
    uint8_t out[2][512];
    int out_len[2];
    int clocks[2];
    uint32_t now;
    int programs[16], nprog;
    int cc[16][2], ncc;
    int tempos[8], ntempo;
    uint8_t usb_bytes[64];
    int nusb;
    int link_cc, link_len, link_invert;     /* a MIDI out link of CC link_cc: what it sends when the CC comes */
    uint8_t link_msg[3];
} f;

uint32_t test_now;
uint32_t time_ms(void) { return f.now + test_now; }
void midi_hw_init(void) {}
void midi_timer_start(uint32_t first_us, uint32_t (*fn)(void)) { (void)first_us; (void)fn; }

static int take(int port, uint8_t *buf, int max)
{
    int n = f.in_len[port] < max ? f.in_len[port] : max;
    memcpy(buf, f.in[port], (size_t)n);
    memmove(f.in[port], f.in[port] + n, (size_t)(f.in_len[port] - n));
    f.in_len[port] -= n;
    return n;
}

static int put(int port, const uint8_t *msg, int len)
{
    if (f.out_len[port] + len > (int)sizeof f.out[0])
        return -1;                          /* the output's queue is full */
    memcpy(f.out[port] + f.out_len[port], msg, (size_t)len);
    f.out_len[port] += len;
    return 0;
}

int test_midi_out(int port, uint8_t *buf, int max)
{
    int n = f.out_len[port] < max ? f.out_len[port] : max;
    memcpy(buf, f.out[port], (size_t)n);
    f.out_len[port] = 0;
    return n;
}

int midi_uart_read(uint8_t *buf, int max) { return take(MIDI_TRS, buf, max); }
int midi_uart_write(const uint8_t *msg, int len) { return put(MIDI_TRS, msg, len); }
void midi_uart_clock(void) { f.clocks[MIDI_TRS]++; }
int usb_midi_ready(void) { return 1; }
int usb_midi_read(uint8_t *buf, int max) { return take(MIDI_USB, buf, max); }
int usb_midi_write(const uint8_t *msg, int len) { return put(MIDI_USB, msg, len); }
void usb_midi_clock(void) { f.clocks[MIDI_USB]++; }

static void on_program(int p) { f.programs[f.nprog++ & 15] = p; }
static void on_control(int cc, int v)
{
    f.cc[f.ncc & 15][0] = cc;
    f.cc[f.ncc++ & 15][1] = v;
    if (f.link_invert && cc == f.link_cc) {
        uint8_t m[3] = { 0xB0, (uint8_t)cc, (uint8_t)(127 - v) };
        midi_send(m, 3);
    } else if (f.link_len && cc == f.link_cc) {
        midi_send(f.link_msg, f.link_len);
    }
}
static void on_tempo(int bpm) { f.tempos[f.ntempo++ & 7] = bpm; }
static void on_usb(const uint8_t *b, int n)
{
    for (int i = 0; i < n && f.nusb < 64; i++)
        f.usb_bytes[f.nusb++] = b[i];
}

static const struct midi_handlers handlers = { on_program, on_control, on_tempo, on_usb };

static void start(const struct midi_config *c)
{
    memset(&f, 0, sizeof f);
    f.now = 1000;
    midi_init(&handlers);
    if (c)
        midi_configure(c);
}

static void in(int port, const uint8_t *b, int n)
{
    memcpy(f.in[port] + f.in_len[port], b, (size_t)n);
    f.in_len[port] += n;
    midi_poll();
}

#define IN(port, ...) do { const uint8_t m_[] = { __VA_ARGS__ }; in(port, m_, (int)sizeof m_); } while (0)

static const struct midi_config factory = { { 0, 0 }, 2, 4, 0 };

/* ---------------------------------------------------------------- tests */

static void receive(void)
{
    start(&factory);
    IN(MIDI_TRS, 0xC0, 0x05);
    CHECK(f.nprog == 1 && f.programs[0] == 5, "program change: %d %d", f.nprog, f.programs[0]);
    CHECK(f.out_len[MIDI_TRS] == 2 && f.out[MIDI_TRS][0] == 0xC0 && f.out_len[MIDI_USB] == 2,
          "thru to both outputs: %d %d", f.out_len[MIDI_TRS], f.out_len[MIDI_USB]);

    IN(MIDI_TRS, 0xC0, 0x01, 0x02);         /* running status */
    CHECK(f.nprog == 3 && f.programs[1] == 1 && f.programs[2] == 2, "running status: %d", f.nprog);
    CHECK(f.out_len[MIDI_TRS] == 6 && f.out[MIDI_TRS][4] == 0xC0 && f.out[MIDI_TRS][5] == 0x02,
          "running status thru as whole messages");

    IN(MIDI_USB, 0xB0, 0xF8, 0x07, 0x64);   /* a real-time byte inside a message */
    CHECK(f.ncc == 1 && f.cc[0][0] == 7 && f.cc[0][1] == 100, "CC around a clock: %d", f.ncc);
    CHECK(f.out[MIDI_USB][f.out_len[MIDI_USB] - 4] == 0xF8, "the clock thru first");

    IN(MIDI_TRS, 0xB0, 0x00, 0x01, 0xC0, 0x05);     /* bank 1 */
    CHECK(f.programs[3] == 125, "bank 1: %d", f.programs[3]);
    IN(MIDI_TRS, 0xC0, 0x7F);
    CHECK(f.programs[4] == 239, "bank 1, program 127: %d", f.programs[4]);
    IN(MIDI_TRS, 0xB0, 0x00, 0x00, 0xC0, 0x7F);
    CHECK(f.programs[5] == 119, "bank 0, program 127: %d", f.programs[5]);
    int n = f.nprog;
    IN(MIDI_TRS, 0xB0, 0x00, 0x02, 0xC0, 0x05);
    CHECK(f.nprog == n, "bank 2: no preset");
    CHECK(f.ncc == 1, "CC 0 is not a control: %d", f.ncc);

    IN(MIDI_USB, 0xB0, 0x44, 0x02, 0xB0, 0x45, 0x0C);
    CHECK(f.ncc == 2 && f.cc[1][0] == 69 && f.cc[1][1] == (2 << 7 | 12), "tempo CC 68 / 69: %d %d", f.cc[1][0],
          f.cc[1][1]);

    int out = f.out_len[MIDI_TRS];
    IN(MIDI_USB, 0xF0, 0x21, 0x25, 0x4D, 0xF7, 0x05);
    CHECK(f.nusb >= 5 && f.usb_bytes[f.nusb - 6] == 0xF0, "USB bytes to the editor");
    CHECK(f.out_len[MIDI_TRS] == out && f.ncc == 2, "SysEx not sent on, its bytes not taken as data");

    IN(MIDI_TRS, 0xF2, 0x01, 0x02, 0x03);   /* song position, then a stray data byte */
    CHECK(f.out_len[MIDI_TRS] == out + 3, "system common thru, no running status: %d", f.out_len[MIDI_TRS] - out);
}

static void filters(void)
{
    struct midi_config c = factory;
    c.in_channel[MIDI_TRS] = 2;
    start(&c);
    IN(MIDI_TRS, 0xC0, 0x05);
    CHECK(f.nprog == 0 && f.out_len[MIDI_TRS] == 2, "other channel: sent on, not taken");
    IN(MIDI_TRS, 0xC1, 0x06);
    CHECK(f.nprog == 1 && f.programs[0] == 6, "input channel 2");
    IN(MIDI_USB, 0xC5, 0x07);
    CHECK(f.nprog == 2, "USB omni");

    c.source = 1;                           /* USB only */
    midi_configure(&c);
    IN(MIDI_TRS, 0xC1, 0x08);
    IN(MIDI_USB, 0xC0, 0x09);
    CHECK(f.nprog == 3 && f.programs[2] == 9, "source USB only: %d", f.nprog);

    c.source = 2;
    c.in_channel[MIDI_USB] = -1;            /* out of range: matches nothing (the original compares the low byte) */
    midi_configure(&c);
    IN(MIDI_USB, 0xC0, 0x01, 0xCF, 0x02);
    CHECK(f.nprog == 3, "channel -1");
}

static void clock_in(void)
{
    struct midi_config c = factory;
    c.clock_source = 1;                     /* TRS */
    start(&c);
    midi_set_tempo(120);
    for (int k = 0; k < 30; k++) {          /* 100 BPM: a clock every 25 ms */
        f.now += 25;
        IN(MIDI_TRS, 0xF8);
    }
    CHECK(f.ntempo == 1 && f.tempos[0] == 100, "100 BPM on TRS: %d %d", f.ntempo, f.tempos[0]);
    midi_set_tempo(100);
    for (int k = 0; k < 30; k++) {
        f.now += 25;
        IN(MIDI_TRS, 0xF8);
    }
    CHECK(f.ntempo == 1, "the same tempo again: not told");
    for (int k = 0; k < 60; k++) {          /* USB clock: not the clock source */
        f.now += 20;
        IN(MIDI_USB, 0xF8);
    }
    CHECK(f.ntempo == 1, "USB clock with the source on TRS");
    f.now += 5000;                          /* a pause, then 150 BPM (16.7 ms): no 40 BPM on the way */
    for (int k = 0; k < 40; k++) {
        f.now += (k % 3 == 2) ? 16 : 17;
        IN(MIDI_TRS, 0xF8);
    }
    CHECK(f.ntempo == 2 && f.tempos[1] >= 149 && f.tempos[1] <= 151, "150 BPM after a pause: %d %d", f.ntempo,
          f.tempos[1]);
    c.clock_source = 0;
    midi_configure(&c);
    for (int k = 0; k < 60; k++) {
        f.now += 25;
        IN(MIDI_TRS, 0xF8);
    }
    CHECK(f.ntempo == 2, "internal clock source");
}

static void clock_out(void)
{
    struct midi_config c = factory;
    c.clock_out = 3;
    start(&c);
    midi_set_tempo(120);
    uint32_t a = midi_clock_tick(), b = midi_clock_tick(), d = midi_clock_tick();
    CHECK(a == 20833 && b == 20833 && d == 20834, "120 BPM: %u %u %u", (unsigned)a, (unsigned)b, (unsigned)d);
    CHECK(f.clocks[MIDI_TRS] == 3 && f.clocks[MIDI_USB] == 3, "a clock on both");
    c.clock_out = 2;
    midi_configure(&c);
    midi_set_tempo(300);
    a = midi_clock_tick();
    CHECK(a == 8333 && f.clocks[MIDI_TRS] == 3 && f.clocks[MIDI_USB] == 4, "USB only, 300 BPM: %u", (unsigned)a);
}

/* a cable from the TRS output to the TRS input: what went out comes back, then the main loop runs, `rounds` times
   (2 ms apart). Returns the channel / real-time bytes that crossed the cable (the loop probe's SysEx apart). */
static int cable(int rounds)
{
    int crossed = 0;
    for (int k = 0; k < rounds; k++) {
        int n = f.out_len[MIDI_TRS], room = (int)sizeof f.in[0] - f.in_len[MIDI_TRS];
        n = n < room ? n : room;
        for (int i = 0, sysex = 0; i < n; i++) {
            uint8_t b = f.out[MIDI_TRS][i];
            sysex = b == 0xF0 ? 1 : b == 0xF7 ? 0 : sysex;
            crossed += !sysex && b != 0xF7;
        }
        memcpy(f.in[MIDI_TRS] + f.in_len[MIDI_TRS], f.out[MIDI_TRS], (size_t)n);
        f.in_len[MIDI_TRS] += n;
        f.out_len[MIDI_TRS] = f.out_len[MIDI_USB] = 0;
        f.now += 2;
        midi_poll();
    }
    return crossed;
}

#define SEND(...) do { const uint8_t m_[] = { __VA_ARGS__ }; midi_send(m_, (int)sizeof m_); } while (0)

static void loopback(void)
{
    start(&factory);                        /* a MIDI out link's CC comes back: it acts once and the cable goes quiet */
    SEND(0xB0, 80, 127);
    cable(20);
    CHECK(f.ncc == 1 && f.cc[0][0] == 80, "looped CC acts once: %d", f.ncc);
    int late = cable(200);
    CHECK(late == 0 && f.ncc == 1, "nothing keeps going round: %d bytes, %d CCs", late, f.ncc);

    f.link_cc = 81;                         /* CC 81 has a MIDI out link: a program change */
    f.link_msg[0] = 0xC0;
    f.link_msg[1] = 5;
    f.link_len = 2;
    SEND(0xB0, 81, 127);
    late = cable(200);
    CHECK(f.ncc == 2 && f.nprog == 1 && f.programs[0] == 5, "a looped CC's link runs once: %d CCs, %d programs",
          f.ncc, f.nprog);

    start(&factory);                        /* the same as the first thing the cable ever carries */
    f.link_cc = 81;
    f.link_msg[0] = 0xC0;
    f.link_msg[1] = 5;
    f.link_len = 2;
    SEND(0xB0, 81, 127);
    cable(100);
    late = cable(100);
    CHECK(f.ncc == 1 && f.nprog == 1 && late == 0, "the first looped CC's link runs once: %d CCs, %d programs, %d bytes",
          f.ncc, f.nprog, late);

    start(&factory);                        /* and links answering each other from the first message */
    f.link_cc = 82;
    f.link_invert = 1;
    SEND(0xB0, 82, 0);
    cable(100);
    late = cable(100);
    CHECK(f.ncc >= 2 && f.ncc <= 12 && late == 0, "the first chain of links ends: %d hops, %d bytes after", f.ncc, late);

    start(&factory);
    SEND(0xB0, 80, 127);
    cable(20);
    f.link_cc = 81;
    f.link_msg[0] = 0xC0;
    f.link_msg[1] = 5;
    f.link_len = 2;

    int before = f.ncc;
    IN(MIDI_USB, 0xB0, 7, 90);              /* from the computer: once, not again from the cable */
    cable(50);
    CHECK(f.ncc == before + 1, "a USB message is not taken again from the cable: %d", f.ncc - before);

    f.link_cc = 82;                         /* a link that answers its own CC with another value: it has to end */
    f.link_invert = 1;
    before = f.ncc;
    SEND(0xB0, 82, 0);
    cable(100);
    int hops = f.ncc - before;
    late = cable(100);
    CHECK(hops >= 2 && hops <= 12 && late == 0, "a chain of links ends: %d hops, %d bytes after", hops, late);

    start(&factory);                        /* the cable there before anything: the clock from the computer */
    for (int k = 0; k < 100; k++) {
        IN(MIDI_USB, 0xF8);
        cable(4);
    }
    late = cable(100);
    CHECK(late == 0, "a looped clock dies out: %d bytes", late);

    struct midi_config c = factory;         /* the pedal's own clock on TRS: another clock is not mixed into it */
    c.clock_out = 1;
    start(&c);
    IN(MIDI_TRS, 0xF8);
    CHECK(f.out_len[MIDI_TRS] == 0 && f.out_len[MIDI_USB] == 1, "no clock thru onto the pedal's own: %d %d",
          f.out_len[MIDI_TRS], f.out_len[MIDI_USB]);
}

/* no cable back: the thru as ever, repeated messages too */
static void no_loop(void)
{
    start(&factory);
    int thru = 0;
    for (int k = 0; k < 40; k++) {          /* the same note again and again, the same clock */
        f.now += 10;
        IN(MIDI_TRS, 0x90, 60, 100);
        IN(MIDI_TRS, 0xF8);
        IN(MIDI_USB, 0xF8);
        for (int i = 0; i < f.out_len[MIDI_TRS]; i++)
            thru += f.out[MIDI_TRS][i] == 0x90;
        f.out_len[MIDI_TRS] = f.out_len[MIDI_USB] = 0;
    }
    CHECK(thru == 40, "repeated notes all sent on: %d", thru);

    start(&factory);                        /* a controller repeating a CC that has a MIDI out link */
    f.link_cc = 81;
    f.link_msg[0] = 0xC0;
    f.link_msg[1] = 5;
    f.link_len = 2;
    int sent = 0;
    for (int k = 0; k < 60; k++) {
        f.now += 10;
        IN(MIDI_TRS, 0xB0, 81, 127);
        for (int i = 0; i + 1 < f.out_len[MIDI_USB]; i++)
            sent += f.out[MIDI_USB][i] == 0xC0 && f.out[MIDI_USB][i + 1] == 5;
        f.out_len[MIDI_TRS] = f.out_len[MIDI_USB] = 0;
    }
    struct midi_stats st;
    midi_stats(&st);
    CHECK(sent == 60 && st.dropped == 0 && st.looped == 0, "its link sends every time: %d, %u dropped", sent,
          (unsigned)st.dropped);

    start(&factory);                        /* a keyboard's active sensing: nothing asked */
    int asked = 0;
    for (int k = 0; k < 20; k++) {
        f.now += 300;
        IN(MIDI_TRS, 0xFE);
        for (int i = 0; i < f.out_len[MIDI_TRS]; i++)
            asked += f.out[MIDI_TRS][i] == 0xF0;
        f.out_len[MIDI_TRS] = f.out_len[MIDI_USB] = 0;
    }
    CHECK(asked == 0, "active sensing is not taken for a loop: %d probes", asked);

    start(&factory);
    SEND(0xB0, 80, 127);                    /* a loop, then the cable is pulled: the thru is back */
    cable(20);
    f.out_len[MIDI_TRS] = 0;
    f.now += 3000;
    midi_poll();
    f.out_len[MIDI_TRS] = f.out_len[MIDI_USB] = 0;
    IN(MIDI_TRS, 0xB0, 7, 50);
    CHECK(f.out_len[MIDI_TRS] >= 3 && f.out[MIDI_TRS][f.out_len[MIDI_TRS] - 3] == 0xB0, "thru after the cable: %d",
          f.out_len[MIDI_TRS]);
}

void test_midi(void)
{
    receive();
    filters();
    clock_in();
    clock_out();
    loopback();
    no_loop();
}
