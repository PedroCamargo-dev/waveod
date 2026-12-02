#include "model/favorites.h"
#include "engine/audio_engine.h"
#include "fw/wv_store.h"
#include "platform/sdram.h"
#include <string.h>
#include "platform/sdram_code.h"           /* main-loop code: SDRAM, not ITCM */

int favorites_get(int k, struct favorite *out)
{
    unsigned n = 0;
    const uint8_t *p = k >= 0 && k < FAVORITES ? wvs_get(WVS_MAP, WVS_FAVORITES + k, &n) : 0;
    if (!p || !n)
        return favorite_decode(0, 0, out);
    return favorite_decode(p, n, out);
}

int favorites_find(const char *name)
{
    static struct favorite f;
    for (int k = 0; k < FAVORITES; k++)
        if (favorites_get(k, &f) == 0 && strcmp(f.name, name) == 0)
            return k;
    return -1;
}

int favorites_free(void)
{
    unsigned n;
    for (int k = 0; k < FAVORITES; k++) {
        const uint8_t *p = wvs_get(WVS_MAP, WVS_FAVORITES + k, &n);
        if (!p || !n)
            return k;
    }
    return -1;
}

int favorites_list(int16_t *out, int max)
{
    static struct favorite f;
    static struct {
        int8_t menu;
        char name[FAV_NAME_LEN + 1];
    } key[FAVORITES];
    int n = 0;
    for (int k = 0; k < FAVORITES && n < max; k++) {
        if (favorites_get(k, &f) != 0)
            continue;
        key[k].menu = f.menu;
        memcpy(key[k].name, f.name, sizeof key[k].name);
        int at = n++;                       /* insertion: few of them, read rarely */
        while (at > 0) {
            int o = out[at - 1];
            int before = key[o].menu < f.menu || (key[o].menu == f.menu && strcmp(key[o].name, f.name) <= 0);
            if (before)
                break;
            out[at] = out[at - 1];
            at--;
        }
        out[at] = (int16_t)k;
    }
    return n;
}

int favorites_default(int menu, uint32_t id)
{
    static struct favorite f;
    for (int k = 0; k < FAVORITES; k++)
        if (favorites_get(k, &f) == 0 && (f.flags & FAV_DEFAULT) && f.menu == menu && f.id == id)
            return k;
    return -1;
}

static int write(int k, const struct favorite *f)
{
    static uint8_t rec[FAV_RECORD_MAX];          /* OCRAM: the SDRAM is full */
    int n = f ? favorite_encode(f, rec, sizeof rec) : 0;
    if (n < 0)
        return -1;
    int flash = engine_flash_begin();     /* the audio plays on: nothing in it reads the flash */
    int err = wvs_put(WVS_MAP, WVS_FAVORITES + k, rec, (unsigned)n);
    engine_flash_end(flash);
    return err == -1 ? -1 : err;
}

int favorites_put(int k, const struct favorite *f)
{
    static struct favorite o;
    if (k < 0 || k >= FAVORITES || !f)
        return -1;
    int err = write(k, f);
    if (err || !(f->flags & FAV_DEFAULT))
        return err;
    for (int j = 0; j < FAVORITES; j++)     /* the model's one default */
        if (j != k && favorites_get(j, &o) == 0 && (o.flags & FAV_DEFAULT) && o.menu == f->menu && o.id == f->id) {
            o.flags &= (uint8_t)~FAV_DEFAULT;
            write(j, &o);
        }
    return 0;
}

int favorites_delete(int k)
{
    unsigned n;
    if (k < 0 || k >= FAVORITES)
        return -1;
    const uint8_t *p = wvs_get(WVS_MAP, WVS_FAVORITES + k, &n);
    if (!p || !n)
        return 0;
    return write(k, 0) ? -3 : 0;              /* an empty record: gone, also after a restart */
}
