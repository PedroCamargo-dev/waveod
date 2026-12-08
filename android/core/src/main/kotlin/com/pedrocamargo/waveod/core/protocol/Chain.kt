package com.pedrocamargo.waveod.core.protocol

/**
 * The chain's routing grid as waveod Studio's studio/ui/src/lib/route.ts: the cells in the order the signal
 * passes them and the lane each belongs to (the pedal sends `lanes.cells` with protocol 18).
 */
object Chain {
    const val COLS = 6
    const val CELLS = 12
    const val LANE_PRE = 0
    const val LANE_A = 1
    const val LANE_B = 2
    const val LANE_POST = 3
    const val SERIAL = 0
    const val PARALLEL = 1
    const val DUAL = 2

    private fun lanesEnd(mode: Int, merge: Int) = if (mode == DUAL) COLS else merge

    fun laneOf(mode: Int, split: Int, merge: Int, cells: List<Int>?, cell: Int): Int {
        if (cells != null) return cells.getOrElse(cell) { -1 }
        if (mode == SERIAL) return LANE_PRE
        if (cell >= COLS) return LANE_B
        val col = cell % COLS
        val end = lanesEnd(mode, merge)
        return if (col < split) LANE_PRE else if (col < end) LANE_A else LANE_POST
    }

    /** the cells in the order the signal passes them */
    fun path(mode: Int, split: Int, merge: Int, cells: List<Int>? = null, count: Int = CELLS): List<Int> {
        if (cells != null) return cells.indices.toList()
        if (mode == SERIAL) return (0 until count).toList()
        val end = lanesEnd(mode, merge)
        val out = mutableListOf<Int>()
        for (c in 0 until end) out += c
        for (c in COLS until count) out += c
        for (c in end until COLS) out += c
        return out
    }

    /** a lane's cells in signal order */
    fun laneCells(mode: Int, split: Int, merge: Int, cells: List<Int>?, lane: Int, count: Int = CELLS): List<Int> =
        path(mode, split, merge, cells, count).filter { laneOf(mode, split, merge, cells, it) == lane }

    fun laneName(lane: Int): String = when (lane) {
        LANE_PRE -> "Pré"
        LANE_A -> "Linha A"
        LANE_B -> "Linha B"
        LANE_POST -> "Pós"
        else -> "?"
    }

    /** where inserting "before cell" lands: the lane and the position (0..cells) */
    fun insertPoint(mode: Int, split: Int, merge: Int, cells: List<Int>?, cell: Int): Pair<Int, Int> {
        val lane = laneOf(mode, split, merge, cells, cell)
        val list = laneCells(mode, split, merge, cells, lane)
        val at = list.indexOf(cell).let { if (it < 0) list.size else it }
        return lane to at
    }

    // route_insert (src/model/route.c, lib/route.ts): the blocks of a lane move along it to open the gap
    const val INSERT_OK = 0
    const val INSERT_NONE = 1
    const val INSERT_FULL = 2

    data class InsertPlan(val kind: Int, val cells: Map<Int, Int>)

    /** `slot` into position `at` (0..n) of a lane's n cells; `blocks` = (slot, cell) of the chain */
    fun insert(
        mode: Int, split: Int, merge: Int, cells: List<Int>?,
        blocks: List<Pair<Int, Int>>, slot: Int, lane: Int, at: Int, count: Int = CELLS,
    ): InsertPlan {
        val laneCells = laneCells(mode, split, merge, cells, lane, count)
        val n = laneCells.size
        val me = blocks.firstOrNull { it.first == slot } ?: return InsertPlan(INSERT_NONE, emptyMap())
        if (me.second < 0 || n == 0 || at < 0 || at > n) return InsertPlan(INSERT_NONE, emptyMap())
        val occ = laneCells.map { c -> blocks.firstOrNull { it.second == c }?.first ?: -1 }.toMutableList()
        val o = occ.indexOf(slot)
        if (o >= 0 && (at == o || at == o + 1)) return InsertPlan(INSERT_NONE, emptyMap())
        val was = occ.toList()
        if (o >= 0) occ[o] = -1
        if (at > 0 && occ[at - 1] < 0) {
            occ[at - 1] = slot
        } else if (at < n && occ[at] < 0) {
            occ[at] = slot
        } else {
            var h = at
            while (h < n && occ[h] >= 0) h++
            if (h < n) {
                for (i in h downTo at + 1) occ[i] = occ[i - 1]
                occ[at] = slot
            } else {
                h = at - 1
                while (h >= 0 && occ[h] >= 0) h--
                if (h < 0) return InsertPlan(INSERT_FULL, emptyMap())
                for (i in h until at - 1) occ[i] = occ[i + 1]
                occ[at - 1] = slot
            }
        }
        if (occ == was) return InsertPlan(INSERT_NONE, emptyMap())
        val out = blocks.filter { it.second >= 0 }.associate { it.first to it.second }.toMutableMap()
        occ.forEachIndexed { i, s -> if (s >= 0) out[s] = laneCells[i] }
        return InsertPlan(INSERT_OK, out)
    }
}
