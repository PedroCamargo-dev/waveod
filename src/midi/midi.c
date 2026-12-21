#include "midi/midi.h"
#include "platform/midi_hw.h"
#include "platform/time.h"
#include "usb/usb_midi.h"
#include <string.h>

#define READS_PER_POLL  8
#define CLOCK_GAP_MS    200                 /* clocks at 40 BPM come every 62.5 ms */

/* the cable loop (midi.h) */
#define SENT            128                 /* messages sent on TRS that are remembered (its queue holds 170) */
#define SENT_MS         500                 /* for this long: the queue's 164 ms and a slow main loop pass */
#define HOPS_MAX        8                   /* trips round the cable a chain of MIDI out links may make */
#define PROBE_EVERY_MS  250                 /* while the loop is there */
#define PROBE_RETRY_MS  1000               /* after a probe that did not come back */
#define LOOP_HOLD_MS    1000                /* the loop is gone when no probe came back for this long */
#define PROBE_LEN       7                   /* F0 7D 'W' 'V' nonce nonce F7 (7D: the ID no product uses) */

struct parser {
    uint8_t msg[3];
    uint8_t status;         /* running status (0 = none) */
    uint8_t need, n;        /* bytes of the message, bytes so far */
    uint8_t in_sysex;
    uint8_t sx[PROBE_LEN - 2], sxn;         /* the SysEx's first bytes and its length (TRS: the loop probe) */
};

struct sent {
    uint32_t at;
    uint8_t msg[3];
    uint8_t len : 2, thru : 1, hops : 4;    /* len 0 = free; thru: passed on, not waveod's own; hops: see md.hops */
};

static struct {
    struct midi_handlers h;
    struct midi_config cfg;
    struct parser p[MIDI_PORTS];
    uint8_t bank;                           /* CC 0 (0x2023400C[0]) */
    uint8_t tempo_hi;                       /* CC 68 ([1]) */
    /* clock in, per port (0x20234014 / 18 / 1C) */
    uint16_t clocks[MIDI_PORTS];
    uint32_t since[MIDI_PORTS];
    uint32_t last[MIDI_PORTS];              /* the last clock (waveod) */
    volatile uint16_t tempo;                /* the running tempo (also read by the clock timer) */
    float frac;                             /* clock out: microseconds carried (0x2023400C + 4) */
    struct midi_stats stats;
    /* the cable loop */
    struct sent sent[SENT];
    uint8_t sent_next;
    uint8_t loop;                           /* the TRS output is wired to the TRS input */
    uint8_t probing;                        /* a probe was sent (probe_at) */
    uint8_t hops;                           /* trips round the cable behind the message being handled */
    uint8_t nonce[2];
    uint32_t probe_at, probe_back;
    uint32_t rt_usb_at[8];                  /* real-time bytes F8..FF: the last one passed on from USB to TRS */
    uint8_t rt_usb;                         /* (bits: there was one) */
} md;

enum { TO_TRS = 1, TO_USB = 2, TO_BOTH = 3 };   /* the bits of midi_config's clock_out */

/* what goes out on TRS is remembered until it comes back, were the cable a loop (real-time bytes apart) */
static void send(const uint8_t *msg, int len, int to, int thru)
{
    if ((to & TO_TRS) && midi_uart_write(msg, len) == 0 && msg[0] < 0xF8 && len <= 3) {
        struct sent *s = &md.sent[md.sent_next++ % SENT];
        memcpy(s->msg, msg, (size_t)len);
        s->at = time_ms();
        s->len = (uint8_t)len;
        s->thru = thru != 0;
        s->hops = md.hops;
    }
    if ((to & TO_USB) && usb_midi_ready())
        usb_midi_write(msg, len);
}

/* the oldest message sent on TRS in the last SENT_MS that is this one */
static struct sent *sent_find(const uint8_t *msg, int len, uint32_t now)
{
    for (int i = 0; i < SENT; i++) {
        struct sent *s = &md.sent[(md.sent_next + i) % SENT];
        if (s->len == len && now - s->at < SENT_MS && memcmp(s->msg, msg, (size_t)len) == 0)
            return s;
    }
    return 0;
}

/* A SysEx no other device answers, with a number of this moment: back on the TRS input, the output is wired to
   it (a loop through a device that keeps SysEx to itself is not seen). Straight to the jack, not to USB. */
static void probe(uint32_t now)
{
    uint32_t x = now * 2654435761u >> 18;
    uint8_t m[PROBE_LEN] = { 0xF0, 0x7D, 'W', 'V', (uint8_t)(x & 0x7f), (uint8_t)(x >> 7 & 0x7f), 0xF7 };
    if (midi_uart_write(m, sizeof m) != 0)
        return;                             /* no room: the next pass, or the next message that looks looped */
    memcpy(md.nonce, m + 4, 2);
    md.probe_at = now;
    md.probing = 1;
}

/* a message came in on TRS that just went out on it: a loop, or another device saying the same; ask */
static void suspect(uint32_t now)
{
    if (!md.loop && (!md.probing || now - md.probe_at >= PROBE_RETRY_MS))
        probe(now);
}

static void probe_back(const struct parser *p)
{
    static const uint8_t head[3] = { 0x7D, 'W', 'V' };
    if (p->sxn != PROBE_LEN - 2 || memcmp(p->sx, head, 3) != 0 || memcmp(p->sx + 3, md.nonce, 2) != 0 || !md.probing)
        return;
    md.loop = 1;
    md.probe_back = time_ms();
}

/* each main loop pass: the loop is asked after while it is there, and gone when the answers stop */
static void loop_poll(void)
{
    uint32_t now = time_ms();
    if (!md.loop)
        return;
    if (now - md.probe_back >= LOOP_HOLD_MS)
        md.loop = md.probing = 0;
    else if (now - md.probe_at >= PROBE_EVERY_MS)
        probe(now);
}

/* the port is a MIDI source and the message is on its input channel (FUN_0003082C / FUN_00030750) */
static int accepted(int port, int channel)
{
    if (!((md.cfg.source + 1) & (1 << port)))
        return 0;
    uint8_t want = (uint8_t)md.cfg.in_channel[port];
    return want == 0 || want == channel + 1;
}

static void program(int pc)
{
    int preset;
    if (md.bank == 0)
        preset = pc > 119 ? 119 : pc;
    else if (md.bank == 1)
        preset = pc < 120 ? pc + 120 : 239;
    else
        return;                             /* the original loads preset "input channel" here (stale register) */
    if (md.h.program)
        md.h.program(preset);
}

static void control(int cc, int value)
{
    if (cc == 0) {
        md.bank = (uint8_t)value;
        return;
    }
    if (cc == 0x44) {
        md.tempo_hi = (uint8_t)value;
        return;
    }
    if (cc == 0x45)
        value |= (md.tempo_hi & 0x7f) << 7;
    if (md.h.control)
        md.h.control(cc, value);
}

/* FUN_000308A4. After a pause the original measures from its last measurement and takes 40 BPM for a moment;
   here a gap of more than CLOCK_GAP_MS starts the measurement again. */
static void clock_in(int port)
{
    uint32_t now = time_ms(), gap = now - md.last[port];
    md.last[port] = now;
    if (gap > CLOCK_GAP_MS) {               /* this clock starts the count */
        md.clocks[port] = 0;
        md.since[port] = now;
        return;
    }
    uint32_t elapsed = now - md.since[port];
    uint16_t n = ++md.clocks[port];
    int bpm = elapsed ? (int)((float)n * 2500.0f / (float)elapsed + 0.5f) : 300;
    bpm = bpm < 40 ? 40 : bpm > 300 ? 300 : bpm;
    if (n < bpm / 4)
        return;
    md.clocks[port] = 0;
    md.since[port] = now;
    if (bpm == md.tempo)
        return;
    switch (md.cfg.clock_source) {
    case 1: if (port != MIDI_TRS) return; break;
    case 2: if (port != MIDI_USB) return; break;
    case 3: case 4: break;
    default: return;                        /* internal */
    }
    if (md.h.tempo)
        md.h.tempo(bpm);
}

static void dispatch(int port, const uint8_t *msg, int len)
{
    md.stats.in[port]++;
    int to = TO_BOTH;
    uint32_t now = time_ms();
    md.hops = 0;
    if (msg[0] >= 0xF8) {                   /* real time: all alike, so told by where the last one came from */
        int i = msg[0] & 7;
        if (msg[0] == 0xF8)
            to &= ~md.cfg.clock_out;        /* not mixed into the pedal's own clock */
        if (port == MIDI_TRS) {
            if ((md.rt_usb >> i & 1) && now - md.rt_usb_at[i] < SENT_MS)
                suspect(now);               /* the computer's, back? */
            if (md.loop) {
                md.stats.looped++;
                return;                     /* one the pedal sent or passed on */
            }
        } else if (to & TO_TRS) {
            md.rt_usb |= (uint8_t)(1u << i);
            md.rt_usb_at[i] = now;
        }
    } else if (port == MIDI_TRS) {
        struct sent *s = sent_find(msg, len, now);
        int thru = s && s->thru;
        if (s) {
            s->len = 0;
            suspect(now);
            /* one of waveod's own, back (or so it seems: the answer is awaited): a trip more behind it */
            if (!thru && (md.loop || (md.probing && now - md.probe_at < SENT_MS)))
                md.hops = (uint8_t)(s->hops + (s->hops < 15));
        }
        if (md.loop) {
            md.stats.looped++;
            if (thru) {
                md.hops = 0;
                return;                     /* passed on once and taken where it came in */
            }
            to = 0;                         /* waveod's own, back: it acts, and stops here */
        }
    }
    send(msg, len, to, 1);                  /* thru (FUN_000307D8 and the others first of all) */
    int kind = msg[0] >> 4, channel = msg[0] & 0x0f;
    if (kind == 0xC && accepted(port, channel))
        program(msg[1] & 0x7f);
    else if (kind == 0xB && accepted(port, channel))
        control(msg[1] & 0x7f, msg[2] & 0x7f);
    else if (msg[0] == 0xF8)
        clock_in(port);
    md.hops = 0;
}

/* message length by status (the original's table 0x4711A, with F1 / F3 = 2 and F2 = 3) */
static int length(uint8_t status)
{
    if (status < 0xF0)
        return (status >> 4) == 0xC || (status >> 4) == 0xD ? 2 : 3;
    return status == 0xF2 ? 3 : status == 0xF1 || status == 0xF3 ? 2 : 1;
}

static void feed(int port, uint8_t b)
{
    struct parser *p = &md.p[port];
    if (b >= 0xF8) {                        /* real time: anywhere, nothing else changes */
        dispatch(port, &b, 1);
        return;
    }
    if (b == 0xF0 || b == 0xF7) {
        if (b == 0xF7 && p->in_sysex && port == MIDI_TRS)
            probe_back(p);
        p->in_sysex = b == 0xF0;
        p->sxn = 0;
        p->status = 0;
        return;
    }
    if (b & 0x80) {
        p->in_sysex = 0;
        p->msg[0] = b;
        p->n = 1;
        p->need = (uint8_t)length(b);
        p->status = b;
        if (p->need == 1) {
            p->status = 0;
            dispatch(port, p->msg, 1);
        }
        return;
    }
    if (p->in_sysex) {
        if (p->sxn < sizeof p->sx)
            p->sx[p->sxn] = b;
        if (p->sxn < 255)
            p->sxn++;
        return;
    }
    if (!p->status)
        return;
    p->msg[p->n++] = b;
    if (p->n < p->need)
        return;
    dispatch(port, p->msg, p->need);
    p->n = 1;
    if (p->status >= 0xF0)                  /* system common: no running status */
        p->status = 0;
}

void midi_poll(void)
{
    uint8_t buf[256];
    int n;
    loop_poll();
    for (int k = 0; k < READS_PER_POLL && (n = midi_uart_read(buf, sizeof buf)) > 0; k++)
        for (int i = 0; i < n; i++)
            feed(MIDI_TRS, buf[i]);
    for (int k = 0; k < READS_PER_POLL && (n = usb_midi_read(buf, sizeof buf)) > 0; k++) {
        if (md.h.usb_bytes)
            md.h.usb_bytes(buf, n);
        for (int i = 0; i < n; i++)
            feed(MIDI_USB, buf[i]);
    }
}

uint32_t midi_clock_tick(void)
{
    uint8_t out = md.cfg.clock_out;
    if (out & 1)
        midi_uart_clock();
    if (out & 2)
        usb_midi_clock();
    if (out & 3)
        md.stats.clocks_out++;
    int bpm = md.tempo >= 40 ? md.tempo : 120;
    float next = 2500000.0f / (float)bpm + md.frac;
    uint32_t us = (uint32_t)next;
    md.frac = next - (float)us;
    return us;
}

void midi_init(const struct midi_handlers *h)
{
    memset(&md, 0, sizeof md);
    md.h = *h;
    md.tempo = 120;
    md.cfg.source = 2;                      /* the factory settings until configured */
    md.cfg.clock_source = 4;
    midi_hw_init();
    midi_timer_start(1000, midi_clock_tick);    /* FUN_00035F00(1, 1000, ...) */
}

void midi_configure(const struct midi_config *c)
{
    md.cfg = *c;
}

void midi_set_tempo(int bpm)
{
    md.tempo = (uint16_t)bpm;
}

void midi_send(const uint8_t *msg, int len)
{
    if (md.hops > HOPS_MAX) {               /* links answering each other round the cable: the chain ends */
        md.stats.dropped++;
        return;
    }
    send(msg, len, TO_BOTH, 0);
}

void midi_stats(struct midi_stats *out)
{
    *out = md.stats;
}
