/*
 * The WVS log (fw/wv_store.c) running on a caller-owned instance, as the tone capture bank will: two logs on two
 * ranges of the flash keep their own state. The preset store's instance is exercised by test_wvstore.c.
 */
#include "fw/flash_map.h"
#include "fw/wv_store.h"
#include "host/host.h"
#include "test.h"
#include <string.h>

/* two instances do not share state: writing the second leaves the first as it was */
void test_tcap_store(void)
{
    struct wvs a, b;
    uint8_t *img = host_flash_image();
    memset(img + FLASH_WV_STORE, 0xff, FLASH_WV_STORE_SIZE);      /* run after the preset-store tests */
    /* 0x33000 = 51 sectors each: a whole number of sectors, as the clean-up erases them */
    wvs_init(&a, FLASH_WV_STORE, 0x33000);
    wvs_init(&b, FLASH_WV_STORE + 0x33000, 0x33000);
    CHECK(wvs_put_on(&a, 0, 7, "alpha", 5) == 0, "put a");
    CHECK(wvs_put_on(&b, 0, 7, "beta", 4) == 0, "put b");
    unsigned na, nb;
    CHECK(wvs_get_on(&a, 0, 7, &na) && na == 5, "a keeps its record");
    CHECK(wvs_get_on(&b, 0, 7, &nb) && nb == 4, "b keeps its record");
}
