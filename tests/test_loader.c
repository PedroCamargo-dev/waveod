/*
 * Module loader: every module of the library must load into empty pools with a valid header, and the
 * loaded bytes must match an independent implementation (tools/check_loader.py reads the --dump file).
 */
#include "engine/module_loader.h"
#include "engine/pools.h"
#include "fw/bytes.h"
#include "fw/catalog.h"
#include "test.h"
#include <stdio.h>
#include <string.h>

static uint32_t fnv1a(const uint8_t *p, uint32_t n)
{
    uint32_t h = 2166136261u;
    while (n--)
        h = (h ^ *p++) * 16777619u;
    return h;
}

void test_loader(const char *dump_path)
{
    struct catalog cat;
    if (catalog_open(&cat) != 0)
        return;
    pools_init();
    FILE *dump = dump_path ? fopen(dump_path, "w") : 0;
    int loaded = 0;
    for (int m = 0; m < cat.lib.menus; m++) {
        int n = lib_count(&cat.lib, m);
        for (int i = 0; i < n; i++) {
            struct lib_entry e;
            struct module mod;
            lib_entry(&cat.lib, m, i, &e);
            pools_reset();
            int err = module_load(e.elf, e.elf_size, (uint16_t)i, &mod);
            CHECK(err == MODULE_OK, "%d.%d %s: error %d", m, i, e.name, err);
            if (err != MODULE_OK)
                continue;
            loaded++;
            /* the header id is not checked: several factory modules are copies that kept another id */
            uint32_t code = pools[POOL_CODE].addr, end = code + mod.region_size[POOL_CODE];
            CHECK((mod.init & 1) && mod.init > code && mod.init < end, "%d.%d Init %#x", m, i, mod.init);
            CHECK((mod.process & 1) && mod.process > code && mod.process < end, "%d.%d Process %#x", m, i,
                  mod.process);
            if (dump) {
                fprintf(dump, "%d.%d %08x", m, i, e.id);
                for (int r = 0; r < POOL_COUNT; r++) {
                    uint32_t size = mod.region_size[r];
                    const uint8_t *p = size ? pool_ptr(mod.region[r], size) : 0;
                    fprintf(dump, " %x:%08x", size, p ? fnv1a(p, size) : 0);
                }
                fprintf(dump, "\n");
            }
        }
    }
    if (dump)
        fclose(dump);

    /* the pools fill up like the original's: a chain of big modules eventually reports MODULE_NO_MEMORY */
    pools_reset();
    struct lib_entry cab;
    struct module mod;
    int fitted = 0, err = MODULE_OK;
    lib_entry(&cat.lib, MENU_CAB, 0, &cab);
    while (fitted < 12 && (err = module_load(cab.elf, cab.elf_size, 0, &mod)) == MODULE_OK)
        fitted++;
#ifdef WAVEOD_ENABLE_LOOPER_DRUM
    const int cabs = 3;                             /* 272 KB of state in the full firmware */
#else
    const int cabs = 4;                             /* 320 KB: the app's bss shrank (engine/pools.c) */
#endif
    CHECK(err == MODULE_NO_MEMORY && fitted == cabs, "cab engines (70 KB of state) that fit the state pool: %d "
          "(error %d)", fitted, err);

    /* a module that uses one of the original app's RAM words (the old Split / Path B / Merge, the old NAM Clone
       module) is refused: waveod keeps none of them */
    static uint8_t elf[256 * 1024];
    if (cab.elf_size <= sizeof elf) {
        static const uint32_t words[] = { 0x20234025u, 0x20241F44u, 0x20238198u, 0x202382A0u };
        uint32_t shoff = rd32(cab.elf + 32), shnum = rd16(cab.elf + 48), at = 0;
        for (uint32_t i = 0; i < shnum && !at; i++) {
            const uint8_t *h = cab.elf + shoff + 40 * i;    /* the code section at module address 0 */
            if (rd32(h + 4) == 1 && (rd32(h + 8) & 4u) && rd32(h + 12) == 0 && rd32(h + 20) > 0x40)
                at = rd32(h + 16) + ((rd32(h + 20) - 4) & ~3u);
        }
        for (unsigned w = 0; w < 4; w++) {
            memcpy(elf, cab.elf, cab.elf_size);
            put32le(elf + at, words[w]);
            pools_reset();
            err = at ? module_load(elf, cab.elf_size, 0, &mod) : MODULE_OK;
            CHECK(err == MODULE_BAD_HEADER, "a module with the app's word %08x refused (error %d)", (unsigned)words[w],
                  err);
        }
        pools_reset();
        CHECK(module_load(cab.elf, cab.elf_size, 0, &mod) == MODULE_OK, "the same module without it loads");
    }
    printf("loader: %d modules loaded and relocated\n", loaded);
}
