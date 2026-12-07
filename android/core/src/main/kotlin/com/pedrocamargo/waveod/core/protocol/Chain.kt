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
}
