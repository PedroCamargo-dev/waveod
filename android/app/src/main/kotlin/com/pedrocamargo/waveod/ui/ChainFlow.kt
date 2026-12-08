package com.pedrocamargo.waveod.ui

import com.pedrocamargo.waveod.core.protocol.Chain

/**
 * A grade em fluxo: quantas colunas cabem na largura, o tamanho do tile e os trechos que o sinal percorre.
 *
 * A cadeia continua sendo as 12 posições do pedal (2 pistas x 6); aqui só se calcula como desenhá-las. Fica puro,
 * para os testes de JVM fixarem as medidas, e o `BlockGrid` (Compose) apenas desenha o que isto devolve.
 */
object ChainFlow {
    const val PAD = 14f
    const val SIDE = 40f
    const val GAP = 8f
    const val MIN_TILE = 64f
    const val MAX_TILE = 92f
    const val NAME = 22f
    const val VGAP = 22f
    const val RETURN = 24f
    const val BRANCH = 12f
    const val COLLECTOR = 10f
    const val LABEL = 18f
    const val BETWEEN = 26f
    const val COLS_MIN = 3
    const val COLS_MAX = 6
    const val MIN_FIT_TILE = 44f

    data class Layout(val cols: Int, val tile: Float, val side: Float)

    /**
     * a stretch of the chain in signal order; its cells keep their pedal index. `splitAt`/`mergeAt` are positions
     * in `cells` (the boundary before that cell) for the routing's diamonds; null when they do not apply.
     */
    data class Segment(val label: String?, val cells: List<Int>, val splitAt: Int? = null, val mergeAt: Int? = null)

    /**
     * The largest tile that still fits the available height, so a preset with more rows does not hide its last
     * row under the panel. Below [MIN_FIT_TILE] the grid keeps that size and scrolls.
     */
    fun fitTile(widthTile: Float, heightDp: Float, rows: Int, fixed: Float): Float {
        if (rows <= 0) return widthTile
        val byHeight = (heightDp - fixed) / rows
        return minOf(widthTile, byHeight).coerceAtLeast(MIN_FIT_TILE)
    }

    /** the columns that fit at a given width, the tile they give and the side gutter (grown to centre the grid) */
    fun layout(widthDp: Float): Layout {
        var cols = COLS_MIN
        for (n in COLS_MIN..COLS_MAX) {
            val tile = (widthDp - PAD * 2 - SIDE * 2 - GAP * (n - 1)) / n
            if (tile >= MIN_TILE) cols = n
        }
        val raw = (widthDp - PAD * 2 - SIDE * 2 - GAP * (cols - 1)) / cols
        val tile = raw.coerceIn(1f, MAX_TILE)
        val used = cols * tile + GAP * (cols - 1)
        val side = ((widthDp - PAD * 2 - used) / 2f).coerceAtLeast(SIDE)
        return Layout(cols, tile, side)
    }

    /**
     * The stretches to draw: Série is one; Paralelo is Pré / Caminho A / Caminho B / Pós and Dual is Pré / L / R /
     * Pós (from the pedal's `lanes.cells`). A stretch with no block is left out.
     */
    fun segments(mode: Int, split: Int, merge: Int, lanes: List<Int>?, occupied: Set<Int>): List<Segment> {
        if (mode == Chain.SERIAL) return listOf(Segment(null, (0 until Chain.CELLS).toList()))
        fun build(useLanes: Boolean): LinkedHashMap<Int, MutableList<Int>> {
            val groups = linkedMapOf<Int, MutableList<Int>>()
            for (cell in 0 until Chain.CELLS) {
                val lane = if (useLanes && lanes != null && cell < lanes.size && lanes[cell] in 0..3) lanes[cell]
                           else Chain.laneOf(mode, split, merge, null, cell)
                groups.getOrPut(lane) { mutableListOf() }.add(cell)
            }
            return groups
        }
        val lanesOk = lanes != null && lanes.size >= Chain.CELLS && lanes.all { it in 0..3 }
        val geometric = build(false)
        val grouped = build(lanesOk)
        // an old firmware (or a Série lanes map) may hide the second lane: the mode's geometry still knows the blocks
        val secondHasBlocks = geometric[Chain.LANE_B].orEmpty().any { it in occupied }
        val groupedSecond = grouped[Chain.LANE_B].orEmpty().any { it in occupied }
        val groups = if (!lanesOk || (secondHasBlocks && !groupedSecond)) geometric else grouped
        val dual = mode == Chain.DUAL
        val pre = groups[Chain.LANE_PRE].orEmpty()
        val a = groups[Chain.LANE_A].orEmpty()
        val b = groups[Chain.LANE_B].orEmpty()
        val post = groups[Chain.LANE_POST].orEmpty()
        // like the Studio, Pré and Pós are the same top lane as A; B is the second lane
        val main = pre + a + post
        val mainLabel = if (dual) "CAMINHO L" else "CAMINHO A"
        val otherLabel = if (dual) "CAMINHO R" else "CAMINHO B · EM PARALELO"
        val hasOther = b.any { it in occupied }
        val splitAt = if (hasOther) pre.size else null
        val mergeAt = if (hasOther && !dual) pre.size + a.size else null
        val out = mutableListOf<Segment>()
        if (main.any { it in occupied }) out += Segment(mainLabel, main, splitAt, mergeAt)
        if (hasOther) out += Segment(otherLabel, b)
        return out
    }
}
