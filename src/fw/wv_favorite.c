#include "fw/wv_favorite.h"
#include "fw/bytes.h"
#include <string.h>

enum { TAG_NAME = 1, TAG_MODEL, TAG_KNOBS, TAG_NAMES };

struct writer {
    uint8_t *p;
    unsigned n, max;
    int bad;
};

static void put(struct writer *w, const void *b, unsigned n)
{
    if (w->bad || w->n + n > w->max) {
        w->bad = 1;
        return;
    }
    memcpy(w->p + w->n, b, n);
    w->n += n;
}

static void put8(struct writer *w, uint8_t v) { put(w, &v, 1); }

static void put16(struct writer *w, uint16_t v)
{
    uint8_t b[2] = { (uint8_t)v, (uint8_t)(v >> 8) };
    put(w, b, 2);
}

static void put32(struct writer *w, uint32_t v)
{
    uint8_t b[4] = { (uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24) };
    put(w, b, 4);
}

/* a chunk's header, its length filled in by end() */
static unsigned begin(struct writer *w, int tag)
{
    put8(w, (uint8_t)tag);
    unsigned at = w->n;
    put16(w, 0);
    return at;
}

static void end(struct writer *w, unsigned at)
{
    if (w->bad)
        return;
    unsigned len = w->n - at - 2;
    w->p[at] = (uint8_t)len;
    w->p[at + 1] = (uint8_t)(len >> 8);
}

static unsigned text_len(const char *s, unsigned max)
{
    unsigned n = 0;
    while (n < max && s[n])
        n++;
    return n;
}

int favorite_encode(const struct favorite *f, uint8_t *out, unsigned max)
{
    unsigned name = text_len(f->name, FAV_NAME_LEN);
    if (!name || f->menu < 0 || f->n > FAV_KNOBS)
        return -1;
    struct writer w = { out, 0, max, 0 };
    put(&w, "WF", 2);
    put8(&w, FAV_VERSION);
    put8(&w, f->flags);
    unsigned at = begin(&w, TAG_NAME);
    put(&w, f->name, name);
    end(&w, at);
    at = begin(&w, TAG_MODEL);
    put8(&w, (uint8_t)f->menu);
    put16(&w, (uint16_t)f->index);
    put32(&w, f->id);
    end(&w, at);
    at = begin(&w, TAG_KNOBS);
    put8(&w, f->n);
    for (int i = 0; i < f->n; i++) {
        uint32_t u;
        memcpy(&u, &f->knob[i], sizeof u);
        put32(&w, u);
    }
    end(&w, at);
    at = begin(&w, TAG_NAMES);
    for (int i = 0; i < f->n; i++) {
        unsigned n = text_len(f->knob_name[i], FAV_PNAME_LEN);
        put8(&w, (uint8_t)n);
        put(&w, f->knob_name[i], n);
    }
    end(&w, at);
    return w.bad ? -1 : (int)w.n;
}

int favorite_decode(const uint8_t *in, unsigned len, struct favorite *out)
{
    memset(out, 0, sizeof *out);
    out->menu = -1;
    if (!in || len < 4 || in[0] != 'W' || in[1] != 'F' || in[2] != FAV_VERSION)
        return -1;
    out->flags = in[3];
    int model = 0;
    unsigned at = 4;
    while (at + 3 <= len) {
        int tag = in[at];
        unsigned n = rd16(in + at + 1);
        const uint8_t *b = in + at + 3;
        if (at + 3 + n > len)
            break;
        at += 3 + n;
        if (tag == TAG_NAME && n && n <= FAV_NAME_LEN) {
            memcpy(out->name, b, n);
            out->name[n] = 0;
        } else if (tag == TAG_MODEL && n >= 7) {
            out->menu = (int8_t)b[0];
            out->index = (int16_t)rd16(b + 1);
            out->id = rd32(b + 3);
            model = out->menu >= 0;
        } else if (tag == TAG_KNOBS && n >= 1 && b[0] <= FAV_KNOBS && n >= 1u + 4u * b[0]) {
            out->n = b[0];
            for (int i = 0; i < out->n; i++)
                out->knob[i] = rdf32(b + 1 + 4 * i);
        } else if (tag == TAG_NAMES) {
            unsigned p = 0;
            for (int i = 0; i < FAV_KNOBS && p < n; i++) {
                unsigned k = b[p++];
                if (p + k > n)
                    break;
                unsigned c = k < FAV_PNAME_LEN ? k : FAV_PNAME_LEN;
                memcpy(out->knob_name[i], b + p, c);
                out->knob_name[i][c] = 0;
                p += k;
            }
        }
    }
    if (!out->name[0] || !model) {
        memset(out, 0, sizeof *out);
        out->menu = -1;
        return -1;
    }
    for (int i = out->n; i < FAV_KNOBS; i++)    /* names past the knobs kept mean nothing */
        out->knob_name[i][0] = 0;
    return 0;
}
