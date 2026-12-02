/*
 * The favorites (fw/wv_favorite.h): up to FAVORITES blocks saved by name, each in its own record of waveod's store
 * (type WVS_MAP, keys WVS_FAVORITES + k; older firmware keeps them untouched). A favorite is found by its number k
 * (0..FAVORITES-1), which stays while it lives; the list the screens show is sorted by category, then name.
 *
 * At most one favorite per model (menu, id) is the model's default (FAV_DEFAULT): choosing the model starts from
 * its values (model/rig.c). Writing one marked so takes the mark from the model's other favorite.
 *
 * favorites_put / favorites_delete write the flash and suspend the audio meanwhile.
 */
#pragma once

#include "fw/wv_favorite.h"

#define FAVORITES 128

/* Favorite k into out; 0 = there is one. */
int favorites_get(int k, struct favorite *out);

/* The favorite named `name` (case as given), or -1. */
int favorites_find(const char *name);

/* A free number, or -1 when FAVORITES are kept. */
int favorites_free(void);

/* The favorites' numbers sorted by category, then name; returns how many (at most `max`). */
int favorites_list(int16_t *out, int max);

/* The model's default favorite (FAV_DEFAULT), or -1. */
int favorites_default(int menu, uint32_t id);

/* Write favorite k (a new one or over it). 0 = written, -1 = bad favorite, -2 = no room, -3 = flash failure. */
int favorites_put(int k, const struct favorite *f);

/* Delete favorite k. 0 = done (or nothing there). */
int favorites_delete(int k);
