package com.pedrocamargo.waveod.core.protocol

import org.junit.Assert.assertEquals
import org.junit.Test

class ChainTest {
    @Test fun serialIsOneLane() {
        assertEquals((0 until 12).toList(), Chain.path(Chain.SERIAL, 1, 4))
        assertEquals(Chain.LANE_PRE, Chain.laneOf(Chain.SERIAL, 1, 4, null, 7))
        assertEquals(12, Chain.laneCells(Chain.SERIAL, 1, 4, null, Chain.LANE_PRE).size)
        assertEquals(Chain.LANE_PRE to 5, Chain.insertPoint(Chain.SERIAL, 1, 4, null, 5))
    }

    @Test fun parallelFollowsTheSplitAndTheMerge() {
        // split after cell 1, merge after cell 3: 0,1 (pre) | 2,3 (A) | 6..11 (B) | 4,5 (post)
        assertEquals(listOf(0, 1, 2, 3, 6, 7, 8, 9, 10, 11, 4, 5), Chain.path(Chain.PARALLEL, 2, 4))
        assertEquals(Chain.LANE_PRE, Chain.laneOf(Chain.PARALLEL, 2, 4, null, 1))
        assertEquals(Chain.LANE_A, Chain.laneOf(Chain.PARALLEL, 2, 4, null, 3))
        assertEquals(Chain.LANE_B, Chain.laneOf(Chain.PARALLEL, 2, 4, null, 8))
        assertEquals(Chain.LANE_POST, Chain.laneOf(Chain.PARALLEL, 2, 4, null, 4))
        assertEquals(listOf(4, 5), Chain.laneCells(Chain.PARALLEL, 2, 4, null, Chain.LANE_POST))
        assertEquals(Chain.LANE_POST to 1, Chain.insertPoint(Chain.PARALLEL, 2, 4, null, 5))
    }

    @Test fun dualSplitsTheRows() {
        assertEquals(listOf(0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11), Chain.path(Chain.DUAL, 1, 4))
        assertEquals(Chain.LANE_A, Chain.laneOf(Chain.DUAL, 1, 4, null, 5))
        assertEquals(Chain.LANE_B, Chain.laneOf(Chain.DUAL, 1, 4, null, 6))
    }

    @Test fun thePedalsOwnCellsWin() {
        // protocol 18: lanes.cells says where each cell is; -1 = not in the chain
        val cells = listOf(0, 0, 1, 1, 2, 2, 3, 3, 3, 3, -1, -1, 0, 0, 0, 0, 0, 0)
        assertEquals(Chain.LANE_A, Chain.laneOf(Chain.DUAL, 1, 4, cells, 2))
        assertEquals(Chain.LANE_POST, Chain.laneOf(Chain.DUAL, 1, 4, cells, 9))
        assertEquals(-1, Chain.laneOf(Chain.DUAL, 1, 4, cells, 10))
        assertEquals(18, Chain.path(Chain.DUAL, 1, 4, cells).size)
        assertEquals(listOf(0, 1, 12, 13, 14, 15, 16, 17), Chain.laneCells(Chain.DUAL, 1, 4, cells, Chain.LANE_PRE))
    }

    @Test fun insertOpensTheGapAndMovesTheLaneAlong() {
        // series: slots 0, 1, 2 in cells 0, 1, 2; slot 2 goes before cell 0
        val blocks = listOf(0 to 0, 1 to 1, 2 to 2)
        val plan = Chain.insert(Chain.SERIAL, 1, 4, null, blocks, 2, Chain.LANE_PRE, 0)
        assertEquals(Chain.INSERT_OK, plan.kind)
        assertEquals(mapOf(2 to 0, 0 to 1, 1 to 2), plan.cells)
        // the same place twice changes nothing
        assertEquals(Chain.INSERT_NONE,
            Chain.insert(Chain.SERIAL, 1, 4, null, blocks, 1, Chain.LANE_PRE, 1).kind)
    }
}
