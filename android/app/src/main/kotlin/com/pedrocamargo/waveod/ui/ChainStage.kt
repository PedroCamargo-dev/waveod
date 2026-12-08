package com.pedrocamargo.waveod.ui

import com.pedrocamargo.waveod.core.protocol.Chain
import kotlin.math.roundToInt

/**
 * A grade da cadeia com as medidas do waveod Studio (`studio/ui/src/components/Grid.svelte` e `lib/wires.ts`):
 * seis colunas por fila, duas filas (três com a terceira linha ligada), blocos de 84 sobre um passo de 120, as
 * pílulas de IN/OUT fora das filas e os diamantes do roteamento na fila a que pertencem.
 *
 * Fica sem Compose para os testes de JVM fixarem a geometria e os fios; o `BlockGrid` só desenha o que isto devolve.
 */
object ChainStage {
    const val COLS = 6
    const val CELLS = 12            // duas filas: a grade sem a terceira linha

    // unidades do palco (os px do Studio na escala 1)
    const val X0 = 112f
    const val PITCH = 120f
    const val BLOCK = 84f
    const val IN_X = 50f
    const val OUT_X = X0 + COLS * PITCH + 54f
    const val W = X0 + COLS * PITCH + 104f
    const val H = 388f
    const val PILL = 52f
    const val RING = 8f
    const val R = 14f
    const val PAD = 6f
    const val LABEL_GAP = 10f
    const val LABEL_W = 116f
    const val JOINT = 18f

    // duas filas: as medidas do Studio; a terceira fila aproxima as filas para o palco caber na tela
    val YS = floatArrayOf(98f, 300f)
    val BUS = floatArrayOf(199f)
    val YS3 = floatArrayOf(98f, 262f, 426f)
    val BUS3 = floatArrayOf(193f, 357f)
    const val H3 = 514f

    // o que uma fila começa e termina (src/fw/preset_format.h enum route_in / route_out)
    const val SRC_OFF = 0
    const val SRC_PREV = 1
    const val SRC_IN = 2
    const val SRC_RTN = 3
    const val SRC_AUX = 4
    const val SRC_SPLIT = 5

    const val DST_NEXT = 0
    const val DST_OUT = 1
    const val DST_SND = 2
    const val DST_MERGE = 3

    /** o `route_in` gravado de um split (EDIT_ROW_IN); o resolvido, que a grade desenha, é SRC_SPLIT (5) */
    const val RIN_SPLIT = 4

    data class RowEnd(
        val src: Int, val dst: Int,
        val srow: Int = 0, val scol: Int = 0,
        val drow: Int = 0, val dcol: Int = 0,
        val pan: Int = 50,
    )

    /** o que cada fila começa e termina: uma pílula é IN/RTN/AUX ou OUT/SND, um anel é um laço com outra fila */
    data class EndMark(
        val row: Int, val out: Boolean, val pill: Boolean, val kind: Int, val pan: Int,
        val x: Float, val y: Float, val loose: Boolean,
    )

    data class JointMark(val which: Int, val row: Int, val col: Int, val x: Float, val y: Float) {
        companion object {
            const val SPLIT = 0
            const val MERGE = 1
            const val SPLIT3 = 2
            const val MERGE3 = 3
        }
    }

    data class Stage(
        val paths: List<String>,
        val marks: List<EndMark>,
        val joints: List<JointMark>,
        val w: Float = W,
        val h: Float = H,
        val fold: Boolean = false,
    )

    /** células da grade: duas filas, ou três com a terceira linha ligada */
    fun cells(rows: Int): Int = rows.coerceIn(2, 3) * COLS

    /** o centro de cada fila: a terceira linha aproxima as filas (Grid.svelte: YS) */
    fun ys(rows: Int): FloatArray = if (rows >= 3) YS3 else YS

    /** os barramentos entre as filas (Grid.svelte: BUSES) */
    fun bus(rows: Int): FloatArray = if (rows >= 3) BUS3 else BUS

    fun height(rows: Int): Float = if (rows >= 3) H3 else H

    /** as pontas de um modo sem lanes (a demonstração, um preset gravado, um pedal sem lanes) */
    fun plainEnds(mode: Int, split: Int, merge: Int): List<RowEnd> = when (mode) {
        Chain.SERIAL -> listOf(RowEnd(SRC_IN, DST_NEXT), RowEnd(SRC_PREV, DST_OUT))
        Chain.DUAL -> listOf(
            RowEnd(SRC_IN, DST_OUT, pan = 0),
            RowEnd(SRC_SPLIT, DST_OUT, scol = split, pan = 100),
        )
        else -> listOf(
            RowEnd(SRC_IN, DST_OUT),
            RowEnd(SRC_SPLIT, DST_MERGE, scol = split, dcol = merge),
        )
    }

    /** as pontas que o pedal resolveu (Lanes.row): o que a grade desenha com protocolo 18 */
    fun laneEnds(rows: List<com.pedrocamargo.waveod.core.protocol.LaneRow>): List<RowEnd> =
        rows.map { e -> RowEnd(e.src, e.dst, e.srow, e.scol, e.drow, e.dcol, e.outEnd.pan) }

    /** o centro da coluna de uma célula (0..17) */
    fun cx(cell: Int): Float = X0 + (cell % COLS) * PITCH + PITCH / 2

    /** o centro da fila de uma célula (0..17) */
    fun cy(cell: Int, rows: Int = 2): Float {
        val ys = ys(rows)
        return ys[(cell / COLS).coerceIn(0, ys.size - 1)]
    }

    /**
     * O palco de um roteamento: `fold` desenha a Série com a segunda fila vazia como uma linha só até o OUT, como o
     * Studio. Os caminhos são SVG (o mesmo formato do `wires.ts`), desenhados pelo Compose com `PathParser`.
     */
    fun stage(mode: Int, split: Int, merge: Int, fold: Boolean): Stage =
        stage(plainEnds(mode, split, merge), fold)

    /** o palco das pontas que o pedal mandou (com lanes), ou das de um modo sem lanes */
    fun stage(ends: List<RowEnd>, fold: Boolean): Stage = lanePaths(ends, fold && ends.size == 2)

    private fun lanePaths(ends: List<RowEnd>, fold: Boolean): Stage {
        val rows = ends.size.coerceIn(2, 3)
        val ys = ys(rows)
        val bus = bus(rows)
        val paths = mutableListOf<String>()
        val marks = mutableListOf<EndMark>()
        val drafts = mutableListOf<Triple<Int, Int, Int>>()     // which, row, col

        ends.forEachIndexed { row, e ->
            if (row == 0) return@forEachIndexed
            if (e.src == SRC_SPLIT) drafts += Triple(
                if (row == 1) JointMark.SPLIT else JointMark.SPLIT3, e.srow, e.scol,
            )
            if (e.dst == DST_MERGE) drafts += Triple(
                if (row == 1) JointMark.MERGE else JointMark.MERGE3, e.drow, e.dcol,
            )
        }
        // dois diamantes no mesmo lugar ficam lado a lado, e os fios vão para onde eles estão
        val joints = drafts.map { (which, row, col) ->
            val same = drafts.filter { it.second == row && it.third == col }
            val index = same.indexOfFirst { it.first == which }
            JointMark(
                which, row, col,
                X0 + col * PITCH + (index - (same.size - 1) / 2f) * JOINT,
                ys[row.coerceIn(0, ys.size - 1)],
            )
        }
        fun joint(which: Int): JointMark = joints.first { it.which == which }
        val xend = X0 + COLS * PITCH

        ends.forEachIndexed { row, e ->
            val y = ys[row.coerceIn(0, ys.size - 1)]
            val third = row == 2
            if (e.src == SRC_OFF) return@forEachIndexed
            val linked = e.src == SRC_PREV || e.src == SRC_SPLIT
            val folded = fold && row == 1
            marks += EndMark(row, out = false, pill = !linked, kind = e.src, pan = 50,
                x = IN_X, y = y, loose = folded)
            if (e.src == SRC_SPLIT) {
                // desce do diamante, volta por baixo das filas até a coluna das fontes e entra na fila
                val j = joint(if (third) JointMark.SPLIT3 else JointMark.SPLIT)
                val by = bus[row - 1] - if (third) 8f else 0f
                paths += "M${n(j.x)} ${n(j.y)}V${n(by - R)}" +
                    "a${n(R)} ${n(R)} 0 0 1 ${n(-R)} ${n(R)}H${n(IN_X + R)}" +
                    "a${n(R)} ${n(R)} 0 0 0 ${n(-R)} ${n(R)}V${n(y - RING)}"
            }
            if (folded) return@forEachIndexed

            var d = "M${n(IN_X + if (linked) RING else PILL)} ${n(y)}"
            when {
                e.dst == DST_NEXT && fold -> {
                    val o = ends[row + 1]               // a saída da cadeia, desenhada no fim desta fila
                    d += "H${n(OUT_X - PILL)}"
                    marks += EndMark(row + 1, out = true, pill = true, kind = o.dst, pan = o.pan,
                        x = OUT_X, y = y, loose = false)
                }
                e.dst == DST_NEXT -> {
                    val ny = ys[row + 1]
                    val by = bus[row]
                    d += "H${n(xend + PAD - R)}a${n(R)} ${n(R)} 0 0 1 ${n(R)} ${n(R)}V${n(by - R)}" +
                        "a${n(R)} ${n(R)} 0 0 1 ${n(-R)} ${n(R)}H${n(IN_X + R)}" +
                        "a${n(R)} ${n(R)} 0 0 0 ${n(-R)} ${n(R)}V${n(ny - RING)}"
                }
                e.dst == DST_MERGE -> {
                    val j = joint(if (third) JointMark.MERGE3 else JointMark.MERGE)
                    d += "H${n(OUT_X - RING)}"
                    marks += EndMark(row, out = true, pill = false, kind = e.dst, pan = 50,
                        x = OUT_X, y = y, loose = false)
                    if (third && e.drow == 0) {
                        // depois do fim da fila 2, por fora da coluna dos destinos
                        val xr = OUT_X + PILL + 2 * PAD
                        val by = bus[0] + 10f
                        paths += "M${n(OUT_X + RING)} ${n(y)}H${n(xr - R)}" +
                            "a${n(R)} ${n(R)} 0 0 0 ${n(R)} ${n(-R)}V${n(by + R)}" +
                            "a${n(R)} ${n(R)} 0 0 0 ${n(-R)} ${n(-R)}H${n(j.x + R)}" +
                            "a${n(R)} ${n(R)} 0 0 1 ${n(-R)} ${n(-R)}V${n(j.y)}"
                    } else {
                        val by = bus[row - 1] + if (third) 8f else 0f
                        paths += "M${n(OUT_X)} ${n(y - RING)}V${n(by + R)}" +
                            "a${n(R)} ${n(R)} 0 0 0 ${n(-R)} ${n(-R)}H${n(j.x + R)}" +
                            "a${n(R)} ${n(R)} 0 0 1 ${n(-R)} ${n(-R)}V${n(j.y)}"
                    }
                }
                else -> {
                    d += "H${n(OUT_X - PILL)}"
                    marks += EndMark(row, out = true, pill = true, kind = e.dst, pan = e.pan,
                        x = OUT_X, y = y, loose = false)
                }
            }
            paths += d
        }
        return Stage(paths, marks, joints, W, height(rows), fold)
    }

    /** números curtos e estáveis, sem depender do locale (o PathParser do Compose lê ponto) */
    private fun n(v: Float): String {
        val r = (v * 100f).roundToInt() / 100f
        if (r == 0f) return "0"
        return if (r == r.toInt().toFloat()) r.toInt().toString() else r.toString()
    }
}
