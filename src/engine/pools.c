#include "engine/pools.h"

/* The buffer pool at its stock size, or grown in the lite firmware (no looper/drum): the SDRAM the
 * .looper buffer and the drum pack no longer link goes to the effects' delay lines and reverb tails
 * instead, the pool reaching 0x81E00000 -- a 1 MB guard band before the frame buffers (0x81F00000,
 * board/qme200/lcd.c), with nothing else of waveod's mapped in between. The base stays the stock one,
 * so the addresses a module sees for a buffer do not move, only how many fit. */
#ifdef WAVEOD_ENABLE_LOOPER_DRUM
#define BUFFER_POOL_SIZE 0x006CF000u                      /* stock: ends at 0x819F0000 */
#define STATE_POOL_SIZE  0x00044000u                      /* stock: ends at 0x20248000 */
#else
#define BUFFER_POOL_SIZE 0x00ADF000u                      /* lite: ends at 0x81E00000 */
/* The app's bss shrank with the looper/drum out of the lite firmware (125.8 KB of its 192 KB): the OCRAM
 * it no longer uses goes to the blocks instead. With 320 KB four Clone captures (66 KB each, the original's
 * convolution spectra) take 81 % instead of 95 %, and the heavier presets of the stock effects fit too.
 * board/qme200/qme200.ld.in gives the same split to the linker (OCRAM starts at 0x20254000). */
#define STATE_POOL_SIZE  0x00050000u                      /* lite: 320 KB, ends at 0x20254000 */
#endif

struct pool pools[POOL_COUNT] = {
    [POOL_CODE]   = { 0x00058000u, 0x00020000u, 0, 0 },
    [POOL_CONST]  = { 0x81301000u, 0x00020000u, 0, 0 },
    [POOL_STATE]  = { 0x20204000u, STATE_POOL_SIZE, 0, 0 },  /* board/qme200/qme200.ld STATE */
    [POOL_BUFFER] = { 0x81321000u, BUFFER_POOL_SIZE, 0, 0 },
};

#ifdef WAVEOD_HOST
#include <stdlib.h>

void pools_init(void)
{
    for (int i = 0; i < POOL_COUNT; i++)
        if (!pools[i].mem)
            pools[i].mem = calloc(1, pools[i].size);
}
#else
void pools_init(void)
{
    for (int i = 0; i < POOL_COUNT; i++)
        pools[i].mem = (uint8_t *)(uintptr_t)pools[i].addr;
}
#endif

static int side_in_use;

void pools_reset(void)
{
    for (int i = 0; i < POOL_COUNT; i++)
        pools[i].used = pools[i].top = 0;
    side_in_use = 0;
}

void pools_use(int side)
{
    side_in_use = side != 0;
    for (int i = 0; i < POOL_COUNT; i++) {
        if (side_in_use)
            pools[i].top = 0;
        else
            pools[i].used = 0;
    }
}

uint32_t pool_alloc(enum pool_id id, uint32_t size)
{
    struct pool *p = &pools[id];
    uint32_t low = (p->used + 7u) & ~7u;                /* the first free byte of the bottom side */
    uint32_t high = p->size - p->top;                   /* the end of the free space */
    if (low > high || size > high - low)
        return 0;
    if (!side_in_use) {
        p->used = low + size;
        return p->addr + low;
    }
    uint32_t start = (high - size) & ~7u;
    if (start < low)
        return 0;
    p->top = p->size - start;
    return p->addr + start;
}

uint32_t pool_used(enum pool_id id)
{
    return side_in_use ? pools[id].top : pools[id].used;
}

int pools_percent(void)
{
    uint32_t most = 0;                                  /* in 1/10000 */
    for (int i = 0; i < POOL_COUNT; i++) {
        uint32_t v = (uint32_t)((uint64_t)pool_used((enum pool_id)i) * 10000u / pools[i].size);
        most = v > most ? v : most;
    }
    return (int)((most + 50) / 100);
}

uint32_t pool_room(enum pool_id id)
{
    const struct pool *p = &pools[id];
    const uint32_t low = (p->used + 7u) & ~7u, high = p->size - p->top;
    return low < high ? high - low : 0;
}

int pool_shared(enum pool_id id)
{
    return (side_in_use ? pools[id].used : pools[id].top) != 0;
}

uint8_t *pool_ptr(uint32_t addr, uint32_t len)
{
    for (int i = 0; i < POOL_COUNT; i++) {
        struct pool *p = &pools[i];
        if (addr >= p->addr && addr - p->addr <= p->size && len <= p->size - (addr - p->addr))
            return p->mem + (addr - p->addr);
    }
    return 0;
}
