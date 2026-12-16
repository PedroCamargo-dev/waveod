#include "model/topology.h"
#include <string.h>

void topology_build(const struct rig *r, struct topology *t)
{
    const struct preset *p = &r->preset;
    const struct preset_route *rt = &p->route;
    memset(t, 0, sizeof *t);
    t->parallel = rt->mode != ROUTE_SERIAL;
    t->dual = rt->mode == ROUTE_DUAL;
    t->rows = route_plain(rt) ? 0 : route_rows(rt);
    for (int pos = 0; pos < p->count; pos++) {
        struct topo_node *n = &t->node[t->count++];
        n->pos = (int8_t)pos;
        n->slot = p->order[pos];
        n->cell = n->slot >= 0 && n->slot < PRESET_SLOTS ? rt->cell[n->slot] : -1;
        n->kind = NODE_EFFECT;
        int lane = route_lane(rt, n->cell);
        n->lane = (uint8_t)(lane < 0 || lane >= ROUTE_LANES ? LANE_PRE : lane);
        int cols = rt->cols ? rt->cols : ROUTE_COLS;
        n->row = (uint8_t)(n->cell >= 0 && n->cell < ROUTE_CELLS ? n->cell / cols : 0);
        n->gcol = (uint8_t)(n->cell >= 0 ? n->cell % cols : 0);
        n->col = (uint8_t)(t->rows ? t->row_cols[n->row]++ : t->cols[n->lane]++);
    }
}
