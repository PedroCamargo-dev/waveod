/*
 * Signal-flow view of the chain for the screens, from the preset's routing (model/route.h): every block in
 * chain order with its lane (PRE, A, B, POST; a series chain is all PRE) and its column inside the lane. With
 * rows that have a source or a destination of their own (route.h's lanes) the blocks go by the grid's rows.
 */
#pragma once

#include "model/rig.h"
#include "model/route.h"

enum topo_lane { LANE_PRE = ROUTE_PRE, LANE_A = ROUTE_A, LANE_B = ROUTE_B, LANE_POST = ROUTE_POST };
enum topo_kind { NODE_EFFECT };

struct topo_node {
    int8_t pos;         /* chain position */
    int8_t slot;
    int8_t cell;        /* grid cell (route.h) */
    uint8_t lane;       /* route.h: PRE / A / B / POST in the plain modes */
    uint8_t col;        /* column inside its lane, counting blocks; inside its row with 
ows */
    uint8_t gcol;       /* the column of its cell in the grid */
    uint8_t row;        /* the grid's row */
    uint8_t kind;
};

struct topology {
    struct topo_node node[PRESET_SLOTS];
    int count;
    int parallel;                       /* 1 when lanes A / B exist (parallel or dual) */
    int dual;                           /* lanes A / B go to the left / right outputs, no POST */
    int cols[ROUTE_LANES];              /* blocks per lane */
    int rows;                           /* 0 = one of the plain modes; else rows with ends of their own (2 or 3):
                                           the screens show the blocks by row */
    int row_cols[ROUTE_ROWS];           /* blocks per row */
};

void topology_build(const struct rig *r, struct topology *t);
