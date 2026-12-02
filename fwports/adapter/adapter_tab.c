/* The adapter's table (adapter.c): in a file of its own, so the compiler cannot see its zeros and fold the calls
   away. The converter writes the module's Init and Process here. */
#include <stdint.h>

struct fwp_tab {
    void (*init)(void);
    void (*process)(void);
};

__attribute__((section(".text.fwp_tab"), used, aligned(4)))
const struct fwp_tab fwp_tab = { 0, 0 };
