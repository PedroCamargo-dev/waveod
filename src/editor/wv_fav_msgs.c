/*
 * Group 0xF of the editor protocol, protocol 17: the favorites (model/favorites.h) for waveod Studio. Requests and
 * answers as in editor/wv_msgs.c; a record is a favorite in its own format (fw/wv_favorite.h).
 *
 *   0x1F000022 favorites {u32 first}                   -> {u32 total, u32 first, u8 n, per favorite (the screens'
 *                                                          order: by category, then name) {u8 key, u8 flags, i8 menu,
 *                                                          i16 index, u32 id, u8 missing, u8 name length, name}}; as
 *                                                          many as fit
 *   0x1F000023 favorite get {u32 key}                  -> {u32 key, u32 n, the record (n = 0: none)}
 *   0x1F000024 favorite put {u32 key (~0: a free one), u32 n, the record}
 *                                                       -> {u32 key, i32 error}; n = 0 deletes it; one marked as its
 *                                                          model's default takes the mark from the model's other one
 *   0x1F000025 favorite of  {u32 slot, u8 name length, name}
 *                                                       -> {u32 slot, i32 error, u32 n, the record}: the edited
 *                                                          preset's block as a favorite (not stored)
 *   0x1F000026 favorite apply {u32 key, i32 slot, i32 cell}
 *                                                       -> {u32 key, i32 result}: into the block in `slot`, or (slot
 *                                                          -1) a new block in the empty `cell`; result = its slot, -1
 *                                                          when it could not go there, -2 when its model is not on the
 *                                                          pedal, -10 no such favorite
 *              protocol 19: {u32 ~0, i32 slot, i32 cell, u32 n, the record} applies a record that is not stored
 *                                                          (the Studio's block clipboard: copied with "favorite of");
 *                                                          -12 when it is not a favorite record
 */
#define FAV_INLINE 0xFFFFFFFFu
#include "editor/server.h"
#include "fw/bytes.h"
#include "model/favorites.h"
#include "model/rig.h"
#include <string.h>
#include "platform/sdram_code.h"           /* main-loop code: SDRAM, not ITCM */

static uint8_t out[WV_CHUNK];               /* OCRAM: the SDRAM is full */
static struct favorite fav;
static int16_t order[FAVORITES];

static void w32(unsigned at, uint32_t v)
{
    for (int i = 0; i < 4; i++)
        out[at + i] = (uint8_t)(v >> (8 * i));
}

static void list(const struct msg *m)
{
    uint32_t first = msg_word(m, 2);
    int total = favorites_list(order, FAVORITES);
    unsigned at = 9, n = 0;
    for (int i = (int)first; i < total; i++) {
        if (favorites_get(order[i], &fav) != 0)
            continue;
        unsigned len = (unsigned)strlen(fav.name);
        if (at + 11 + len > sizeof out)
            break;
        int menu = fav.menu, index;
        uint8_t *e = out + at;
        e[0] = (uint8_t)order[i];
        e[1] = fav.flags;
        e[2] = (uint8_t)fav.menu;
        e[3] = (uint8_t)fav.index;
        e[4] = (uint8_t)((uint16_t)fav.index >> 8);
        for (int b = 0; b < 4; b++)
            e[5 + b] = (uint8_t)(fav.id >> (8 * b));
        e[9] = catalog_resolve(&srv.rig->cat, &menu, fav.id, &index) != RESOLVE_EXACT;
        e[10] = (uint8_t)len;
        memcpy(e + 11, fav.name, len);
        at += 11 + len;
        n++;
    }
    w32(0, (uint32_t)total);
    w32(4, first);
    out[8] = (uint8_t)n;
    reply(m->cmd, out, at);
}

static void get(const struct msg *m)
{
    uint32_t key = msg_word(m, 2);
    int n = favorites_get((int)key, &fav) == 0 ? favorite_encode(&fav, out + 8, sizeof out - 8) : 0;
    w32(0, key);
    w32(4, n > 0 ? (uint32_t)n : 0);
    reply(m->cmd, out, 8 + (n > 0 ? (unsigned)n : 0));
}

static void put(const struct msg *m)
{
    uint32_t key = msg_word(m, 2), n = msg_word(m, 3);
    int err = -10;
    if (key == 0xFFFFFFFFu)
        key = (uint32_t)favorites_free();
    if (key < FAVORITES && 16 + n <= m->len) {
        if (!n)
            err = favorites_delete((int)key);
        else if (favorite_decode(m->data + 16, n, &fav) != 0)
            err = -12;
        else
            err = favorites_put((int)key, &fav);
    } else if (key == 0xFFFFFFFFu) {
        err = -2;                           /* no free one */
    }
    w32(0, key);
    w32(4, (uint32_t)err);
    reply(m->cmd, out, 8);
}

static void of_block(const struct msg *m)
{
    uint32_t slot = msg_word(m, 2);
    unsigned len = msg_byte(m, 12);
    char name[FAV_NAME_LEN + 1];
    if (len > FAV_NAME_LEN)
        len = FAV_NAME_LEN;
    for (unsigned i = 0; i < len; i++)
        name[i] = (char)msg_byte(m, 13 + i);
    name[len] = 0;
    int n = -1, err = rig_favorite_of(srv.rig, (int)slot, name, &fav);
    if (!err)
        n = favorite_encode(&fav, out + 12, sizeof out - 12);
    if (n < 0) {
        err = err ? err : -1;
        n = 0;
    }
    w32(0, slot);
    w32(4, (uint32_t)err);
    w32(8, (uint32_t)n);
    reply(m->cmd, out, 12 + (unsigned)n);
}

static void apply(const struct msg *m)
{
    uint32_t key = msg_word(m, 2);
    int res = -10;
    if (key == FAV_INLINE) {                /* protocol 19: the record in the request (the Studio's clipboard) */
        uint32_t n = msg_word(m, 5);
        if (24 + n > m->len || favorite_decode(m->data + 24, n, &fav) != 0)
            res = -12;
        else
            res = rig_favorite_apply(srv.rig, &fav, (int)msg_word(m, 3), (int)msg_word(m, 4));
    } else if (favorites_get((int)key, &fav) == 0) {
        res = rig_favorite_apply(srv.rig, &fav, (int)msg_word(m, 3), (int)msg_word(m, 4));
    }
    w32(0, key);
    w32(4, (uint32_t)res);
    reply(m->cmd, out, 8);
}

void msg_waveod_fav(const struct msg *m)
{
    switch (m->cmd) {
    case CMD_WV_FAVORITES: list(m); break;
    case CMD_WV_FAV_GET: get(m); break;
    case CMD_WV_FAV_PUT: put(m); break;
    case CMD_WV_FAV_OF: of_block(m); break;
    case CMD_WV_FAV_APPLY: apply(m); break;
    default: break;
    }
}
