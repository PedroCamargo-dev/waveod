package com.pedrocamargo.waveod.ui

import androidx.compose.animation.core.animateDpAsState
import androidx.compose.animation.core.tween
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.gestures.detectDragGestures
import androidx.compose.foundation.gestures.detectDragGesturesAfterLongPress
import androidx.compose.foundation.gestures.detectTapGestures
import androidx.compose.foundation.horizontalScroll
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.offset
import androidx.compose.foundation.layout.requiredSize
import androidx.compose.foundation.layout.requiredWidth
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.DropdownMenu
import androidx.compose.material3.DropdownMenuItem
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.key
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.draw.rotate
import androidx.compose.ui.zIndex
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.PathEffect
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.StrokeJoin
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.graphics.drawscope.withTransform
import androidx.compose.ui.graphics.vector.PathParser
import androidx.compose.ui.input.pointer.PointerInputChange
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.pedrocamargo.waveod.core.protocol.Chain
import com.pedrocamargo.waveod.core.protocol.Lanes
import com.pedrocamargo.waveod.core.protocol.Rig
import com.pedrocamargo.waveod.core.protocol.RigBlock
import com.pedrocamargo.waveod.i18n.t
import com.pedrocamargo.waveod.i18n.tr
import kotlin.math.min
import kotlin.math.roundToInt

/** The pedal's line icons (studio/ui/src/lib/menus.ts: the design's SVG paths, 24 x 24, round caps). */
private object ChainIcons {
    private val paths: Map<Int, String> = mapOf(
        0 to "M12 3v6M9 6l3 3 3-3M12 21v-6M9 18l3-3 3 3M4 12h16",                       // DYN
        1 to "M3 8h7c3 0 4 2 5 5s2 5 6 5",                                               // FX (filter)
        2 to "M5 20l3-15h8l3 15zM9.5 10h5",                                              // WAH
        3 to "M3 12h2l3-6h3v12h3l3-6h4",                                                 // DRV
        4 to "M3 6h18v12H3zM3 10h18M7 14v.5M11 14v.5M15 14v.5",                          // AMP
        5 to "M4 4h16v16H4zM8 12a4 4 0 1 0 8 0a4 4 0 1 0-8 0",                           // CAB
        6 to "M4 4h16v16H4zM8 12a4 4 0 1 0 8 0a4 4 0 1 0-8 0",                           // IR
        7 to "M6 4v16M12 4v16M18 4v16M4 9h4M10 15h4M16 7h4",                              // EQ
        8 to "M2 12c2-5 4-5 6 0s4 5 6 0 4-5 6 0",                                        // MOD
        9 to "M3 12a4 4 0 1 0 8 0a4 4 0 1 0-8 0M14 9a3 3 0 0 1 0 6M18 10a2 2 0 0 1 0 4", // DLY
        10 to "M4 20A16 16 0 0 1 20 4M4 20a10 10 0 0 1 10-10M4 20a4 4 0 0 1 4-4",         // RVB
        11 to "M3 6h18v12H3zM3 10h18M7 14v.5M11 14v.5M15 14v.5",                          // CLN (amp)
        12 to "M4 8h14l-3-3M20 16H6l3 3",                                                 // LOOP
        13 to "M3 12h14M13 8l4 4-4 4M21 6v12",                                            // SND
        14 to "M21 12H7M11 8l-4 4 4 4M3 6v12",                                            // RTN
        15 to "M4 9h4l5-4v14l-5-4H4zM17 9c1.5 1.5 1.5 4.5 0 6",                           // VOL
    )
    private val plus = "M12 5v14M5 12h14"
    private val cache = HashMap<String, Path>()

    fun path(menu: Int): Path? = paths[menu]?.let { cache.getOrPut(it) { PathParser().parsePathString(it).toPath() } }
    fun plusPath(): Path = cache.getOrPut(plus) { PathParser().parsePathString(plus).toPath() }
}

@Composable
fun MenuIcon(menu: Int, color: Color, sizeDp: Int = 26, stroke: Float = 2.1f) {
    val path = ChainIcons.path(menu) ?: return
    Canvas(Modifier.size(sizeDp.dp)) {
        val s = size.minDimension / 24f
        withTransform({ scale(s, s, pivot = Offset.Zero) }) {
            // the Studio's SVG has a 24 viewBox: stroke 1.9 there becomes 1.9 * size / 24 px
            drawPath(path, color, style = Stroke(width = stroke, cap = StrokeCap.Round, join = StrokeJoin.Round))
        }
    }
}

@Composable
fun IconPlus(color: Color, sizeDp: Int = 22) {
    Canvas(Modifier.size(sizeDp.dp)) {
        val s = size.minDimension / 24f
        withTransform({ scale(s, s, pivot = Offset.Zero) }) {
            drawPath(ChainIcons.plusPath(), color, style = Stroke(width = 1.8f, cap = StrokeCap.Round))
        }
    }
}

/** o diamante que está sendo arrastado: qual (0/1/2/3), a coluna e a fila (a terceira linha anda entre as filas 1 e 2) */
private data class JointDrag(val which: Int, val col: Int, val row: Int)

/** a vaga entre duas células onde o bloco vai cair: a fila, a coluna, a lane e a posição nela */
private data class DropTarget(val row: Int, val gap: Int, val lane: Int, val at: Int, val cell: Int)

/**
 * A vaga que o dedo indica (lib/route.ts gapTarget): a coluna da grade mais perto do ponteiro e a fila; a célula à
 * esquerda ou à direita decide a lane e a posição, então o bloco entra onde foi solto em vez de trocar com o da frente.
 */
private fun dropAt(px: Float, py: Float, mode: Int, split: Int, merge: Int, lanes: Lanes?, rows: Int): DropTarget? {
    val ys = ChainStage.ys(rows)
    val row = (0 until rows).minByOrNull { kotlin.math.abs(ys[it] - py) } ?: 0
    val gap = ((px - ChainStage.X0) / ChainStage.PITCH).roundToInt().coerceIn(0, ChainStage.COLS)
    val count = rows * ChainStage.COLS
    val cl = if (gap > 0) row * ChainStage.COLS + gap - 1 else -1
    val cr = if (gap < ChainStage.COLS) row * ChainStage.COLS + gap else -1
    val cells = lanes?.cells
    val laneCl = if (cl >= 0) Chain.laneOf(mode, split, merge, cells, cl) else -1
    val laneCr = if (cr >= 0) Chain.laneOf(mode, split, merge, cells, cr) else -1
    val left = px < ChainStage.X0 + gap * ChainStage.PITCH
    val cell = if (cl >= 0 && (cr < 0 || laneCl == laneCr || left)) cl else cr
    if (cell < 0) return null
    val lane = if (cell == cl) laneCl else laneCr
    val list = Chain.laneCells(mode, split, merge, cells, lane, count)
    val index = list.indexOf(cell)
    if (index < 0) return null
    return DropTarget(row, gap, lane, if (cell == cl) index + 1 else index, cell)
}

/**
 * A cadeia como o waveod Studio a desenha: duas filas de seis (três com a Linha 3), blocos de 84 num passo de 120,
 * os fios com as curvas do `wires.ts`, as pílulas de IN/OUT e os diamantes de divisão/junção — que se arrastam pela
 * fila, como no Studio, para mudar onde o sinal divide e volta.
 */
@Composable
fun BlockGrid(state: PedalState, rig: Rig, modifier: Modifier, onAdd: (Int) -> Unit,
              onBlock: (slot: Int, cell: Int) -> Unit, onJoint: (Int) -> Unit = {}) {
    val density = LocalDensity.current
    var drag by remember { mutableStateOf<Pair<Int, Offset>?>(null) }
    var jointDrag by remember { mutableStateOf<JointDrag?>(null) }
    var dropTarget by remember { mutableStateOf<DropTarget?>(null) }

    BoxWithConstraints(modifier) {
        val maxW = maxWidth
        val maxH = maxHeight
        val mode = rig.route.mode
        val rows = if (rig.lanes?.rows == 3) 3 else 2
        val cells = ChainStage.cells(rows)
        val splitNow = rig.route.split.coerceIn(0, ChainStage.COLS)
        val mergeNow = rig.route.merge.coerceIn(0, ChainStage.COLS)
        val split3Now = rig.lanes?.row?.getOrNull(2)?.scol?.coerceIn(0, ChainStage.COLS) ?: 0
        val merge3Now = rig.lanes?.row?.getOrNull(2)?.dcol?.coerceIn(0, ChainStage.COLS) ?: ChainStage.COLS
        val split = jointDrag?.takeIf { it.which == 0 }?.col ?: splitNow
        val merge = jointDrag?.takeIf { it.which == 1 }?.col ?: mergeNow
        // as pontas que o pedal resolveu (lanes) ou as do modo; durante o arrasto a fila do diamante acompanha
        val baseEnds = rig.lanes?.let { l -> ChainStage.laneEnds(l.row.take(rows)) }
                       ?: ChainStage.plainEnds(mode, split, merge)
        val ends = jointDrag?.let { d ->
            baseEnds.toMutableList().also { e ->
                val i = if (d.which >= 2) 2 else 1
                if (i < e.size) e[i] = if (d.which == 0 || d.which == 2) {
                    e[i].copy(srow = d.row, scol = d.col)
                } else {
                    e[i].copy(drow = d.row, dcol = d.col)
                }
            }
        } ?: baseEnds
        val row2Used = rig.blocks.any { it.cell in ChainStage.COLS until cells }
        val fold = rows == 2 && mode == Chain.SERIAL && !row2Used &&
            ends.getOrNull(1)?.src == ChainStage.SRC_PREV
        val stage = remember(ends, fold) { ChainStage.stage(ends, fold) }
        val paths = remember(stage) { stage.paths.map { PathParser().parsePathString(it).toPath() } }
        val occupied = remember(rig.blocks) { rig.blocks.map { it.cell }.toSet() }
        // o plano da inserção enquanto o bloco é arrastado (o Studio mostra os blocos abrindo a vaga)
        val blockPairs = remember(rig.blocks) { rig.blocks.map { it.slot to it.cell } }
        val plan = if (drag != null && dropTarget != null && state.canInsert) {
            Chain.insert(mode, split, merge, rig.lanes?.cells, blockPairs, drag!!.first,
                dropTarget!!.lane, dropTarget!!.at, cells)
        } else null
        val preview = plan?.takeIf { it.kind == Chain.INSERT_OK }?.cells

        val fit = min(maxW.value / stage.w, maxH.value / stage.h)
        // num celular deitado a altura é curta: deixa a grade inteira caber em vez de cortar a segunda fila
        val minZoom = if (maxW > maxH && maxH.value < 500f) 0.30f else 0.55f
        val zoom = if (fit >= minZoom) min(fit, 1.35f) else minZoom
        val stageW = (stage.w * zoom).dp
        val stageH = (stage.h * zoom).dp
        // um fio de arredondamento não deve transformar o arrasto direto em "segure para arrastar"
        val overflowX = stageW > maxW + 1.dp
        val overflowY = stageH > maxH + 1.dp
        val needsScroll = overflowX || overflowY
        val hScroll = rememberScrollState()
        val vScroll = rememberScrollState()

        Box(
            Modifier.fillMaxSize()
                .horizontalScroll(hScroll, enabled = overflowX)
                .verticalScroll(vScroll, enabled = overflowY),
        ) {
            Box(
                Modifier.width(maxOf(stageW, maxW)).height(maxOf(stageH, maxH)),
                contentAlignment = Alignment.Center,
            ) {
                Box(Modifier.size(stageW, stageH)) {
                    Canvas(Modifier.fillMaxSize()) {
                        val k = zoom * density.density
                        withTransform({ scale(k, k, pivot = Offset.Zero) }) {
                            paths.forEach { drawPath(it, Wv.wire, style = Stroke(2f)) }
                            for (cell in 0 until cells) {
                                if (cell in occupied) continue
                                // o pontinho do Studio nas posições vazias (escondido quando a célula está escolhida)
                                if (state.selectedSlot == null && state.selectedCell == cell) continue
                                drawCircle(Wv.wire, 3.5f, Offset(ChainStage.cx(cell), ChainStage.cy(cell, rows)))
                            }
                        }
                    }

                    if (mode != Chain.SERIAL) {
                        val j = stage.joints.firstOrNull { it.which == ChainStage.JointMark.SPLIT }
                        LaneLabel(
                            text = tr(if (mode == Chain.DUAL) "CAMINHO L" else "CAMINHO A"),
                            x = (j?.x ?: ChainStage.X0) + 12f, y = ChainStage.ys(rows)[0] - 66f, zoom = zoom,
                        )
                        LaneLabel(
                            text = tr(if (mode == Chain.DUAL) "CAMINHO R" else "CAMINHO B"),
                            x = ChainStage.X0 + 12f, y = ChainStage.ys(rows)[1] - (if (rows == 3) 58f else 66f),
                            zoom = zoom,
                        )
                    }

                    stage.marks.forEach {
                        StageMark(it, zoom, rig.lanes) { row, out, kind, at, col ->
                            state.setRowEnd(row, out, kind, at, col)
                        }
                    }

                    for (cell in 0 until cells) {
                        if (cell in occupied) continue
                        EmptyCell(
                            selected = state.selectedSlot == null && state.selectedCell == cell,
                            zoom = zoom, x = ChainStage.cx(cell), y = ChainStage.cy(cell, rows),
                            onClick = { state.select(null, cell); onAdd(cell) },
                        )
                    }

                    // a vaga onde o bloco vai cair, enquanto ele é arrastado
                    if (drag != null && dropTarget != null) {
                        val t = dropTarget!!
                        val gy = ChainStage.ys(rows)[t.row]
                        Box(
                            Modifier
                                .offset(
                                    x = ((ChainStage.X0 + t.gap * ChainStage.PITCH) * zoom).dp - (2 * zoom).dp,
                                    y = ((gy - ChainStage.BLOCK / 2) * zoom).dp,
                                )
                                .width((3 * zoom).dp)
                                .height((ChainStage.BLOCK * zoom).dp)
                                .zIndex(1f)
                                .background(Wv.accent, RoundedCornerShape((2 * zoom).dp)),
                        )
                    }

                    for (block in rig.blocks) {
                        if (block.cell !in 0 until cells) continue
                        key(block.slot) {
                            val dragging = drag?.first == block.slot
                            val delta = if (dragging) drag!!.second else Offset.Zero
                            val drawCell = if (dragging) block.cell else preview?.get(block.slot) ?: block.cell
                            val side = ChainStage.BLOCK * zoom
                            val dx = with(density) { delta.x.toDp() }
                            val dy = with(density) { delta.y.toDp() }
                            val baseX = (ChainStage.cx(drawCell) * zoom).dp - (side / 2).dp
                            val baseY = (ChainStage.cy(drawCell, rows) * zoom).dp - (side / 2).dp
                            // o reordenamento desliza: os blocos que abrem a vaga andam com um tween curto
                            val animatedX by animateDpAsState(baseX, tween(200), label = "block-x")
                            val animatedY by animateDpAsState(baseY, tween(200), label = "block-y")
                            Box(
                                Modifier
                                    .offset(
                                        x = if (dragging) baseX + dx else animatedX,
                                        y = if (dragging) baseY + dy else animatedY,
                                    )
                                    .width(side.dp)
                                    .zIndex(if (dragging) 2f else 0f)
                                    .pointerInput(block.slot, block.cell) {
                                        detectTapGestures { onBlock(block.slot, block.cell) }
                                    }
                                    .pointerInput(block.slot, block.cell, needsScroll) {
                                        val start: (Offset) -> Unit = {
                                            drag = block.slot to Offset.Zero
                                            dropTarget = null
                                        }
                                        val move: (PointerInputChange, Offset) -> Unit = { change, amount ->
                                            change.consume()
                                            val d0 = drag
                                            if (d0 != null) {
                                                val next = d0.first to d0.second + amount
                                                drag = next
                                                val r = state.rig
                                                if (r != null) {
                                                    val rws = if (r.lanes?.rows == 3) 3 else 2
                                                    val px = ChainStage.cx(block.cell) + next.second.x / zoom
                                                    val py = ChainStage.cy(block.cell, rws) + next.second.y / zoom
                                                    dropTarget = dropAt(px, py, r.route.mode, r.route.split,
                                                        r.route.merge, r.lanes, rws)
                                                }
                                            }
                                        }
                                        val end: () -> Unit = {
                                            val d = drag
                                            val t = dropTarget
                                            drag = null
                                            dropTarget = null
                                            if (d != null) {
                                                val r = state.rig
                                                if (r != null) {
                                                    val rws = if (r.lanes?.rows == 3) 3 else 2
                                                    val now = r.blocks.map { it.slot to it.cell }
                                                    val plan = t?.let {
                                                        Chain.insert(r.route.mode, r.route.split, r.route.merge,
                                                            r.lanes?.cells, now, block.slot, it.lane, it.at,
                                                            rws * ChainStage.COLS)
                                                    }
                                                    if (plan != null && plan.kind == Chain.INSERT_OK && state.canInsert) {
                                                        state.insertBlock(block.slot, t!!.lane, t.at)
                                                    } else {
                                                        // sem EDIT_INSERT: a célula mais perto (troca)
                                                        val px = ChainStage.cx(block.cell) + d.second.x / zoom
                                                        val py = ChainStage.cy(block.cell, rws) + d.second.y / zoom
                                                        var best = block.cell
                                                        var bestD = Float.MAX_VALUE
                                                        for (cell in 0 until rws * ChainStage.COLS) {
                                                            val ox = ChainStage.cx(cell) - px
                                                            val oy = ChainStage.cy(cell, rws) - py
                                                            val dd = ox * ox + oy * oy
                                                            if (dd < bestD) {
                                                                bestD = dd
                                                                best = cell
                                                            }
                                                        }
                                                        if (best != block.cell) state.moveBlock(block.slot, best)
                                                    }
                                                }
                                            }
                                        }
                                        val cancel: () -> Unit = {
                                            drag = null
                                            dropTarget = null
                                        }
                                        if (needsScroll) {
                                            detectDragGesturesAfterLongPress(
                                                onDragStart = start, onDrag = move, onDragEnd = end, onDragCancel = cancel,
                                            )
                                        } else {
                                            detectDragGestures(
                                                onDragStart = start, onDrag = move, onDragEnd = end, onDragCancel = cancel,
                                            )
                                        }
                                    },
                            ) {
                                ChainCell(
                                    block = block,
                                    selected = state.selectedSlot == block.slot,
                                    zoom = zoom,
                                )
                            }
                        }
                    }

                    for (j in stage.joints) {
                        val which = when (j.which) {
                            ChainStage.JointMark.SPLIT -> 0
                            ChainStage.JointMark.MERGE -> 1
                            ChainStage.JointMark.SPLIT3 -> 2
                            ChainStage.JointMark.MERGE3 -> 3
                            else -> continue
                        }
                        val third = which >= 2
                        val isSplit = which == 0 || which == 2
                        val committedCol = when (which) {
                            0 -> splitNow
                            1 -> mergeNow
                            2 -> split3Now
                            else -> merge3Now
                        }
                        val committedRow = if (third) {
                            val e = rig.lanes?.row?.getOrNull(2)
                            (if (isSplit) e?.srow else e?.drow) ?: 0
                        } else 0
                        JointHandle(
                            x = j.x,
                            y = j.y,
                            zoom = zoom,
                            committedCol = committedCol,
                            committedRow = committedRow,
                            vertical = third,
                            range = if (third) 0..ChainStage.COLS else if (which == 0) {
                                0..(if (mode == Chain.PARALLEL) (mergeNow - 1).coerceAtLeast(0) else ChainStage.COLS - 1)
                            } else {
                                (splitNow + 1)..ChainStage.COLS
                            },
                            onTap = { onJoint(which) },
                            onPreview = { col, row -> jointDrag = JointDrag(which, col, row) },
                            onPreviewEnd = { jointDrag = null },
                            onCommit = { col, row ->
                                when (which) {
                                    0, 1 -> {
                                        val s = if (which == 0) col else splitNow
                                        val m = if (which == 1) col else mergeNow
                                        state.setRoute(mode, s, m)
                                    }
                                    2 -> state.setRowEnd(2, false, ChainStage.RIN_SPLIT, row, col)
                                    else -> state.setRowEnd(2, true, ChainStage.DST_MERGE, row, col)
                                }
                            },
                        )
                    }
                }
            }
        }
    }
}

@Composable
private fun StageMark(
    m: ChainStage.EndMark,
    zoom: Float,
    lanes: Lanes?,
    onEnd: (row: Int, out: Boolean, kind: Int, at: Int, col: Int) -> Unit,
) {
    val side = (if (m.pill) ChainStage.PILL else ChainStage.RING * 2) * zoom
    val x = (m.x * zoom).dp - side.dp / 2
    val y = (m.y * zoom).dp - side.dp / 2
    var open by remember(m.row, m.out) { mutableStateOf(false) }
    Box(Modifier.offset(x, y)) {
        if (m.pill) {
            val shape = RoundedCornerShape((14 * zoom).dp)
            Box(
                Modifier.size(side.dp).clip(shape).background(Wv.surface)
                    .border((1 * zoom).dp, Wv.borderOff, shape)
                    .then(if (lanes != null) Modifier.clickable { open = true } else Modifier),
                contentAlignment = Alignment.Center,
            ) {
                Text(
                    markText(m),
                    color = Wv.label,
                    style = TextStyle(
                        fontFamily = Wv.display, fontWeight = FontWeight.Bold,
                        fontSize = (15 * zoom).sp, letterSpacing = (0.9 * zoom).sp,
                    ),
                )
            }
        } else {
            Canvas(
                Modifier.size(side.dp)
                    .then(if (lanes != null) Modifier.clickable { open = true } else Modifier),
            ) {
                drawCircle(Wv.bg)
                drawCircle(
                    Wv.wire, radius = size.minDimension / 2 - zoom * density,
                    style = Stroke(
                        width = 2f * zoom * density,
                        pathEffect = if (m.loose) PathEffect.dashPathEffect(
                            floatArrayOf(3f * zoom * density, 3f * zoom * density),
                        ) else null,
                    ),
                )
            }
        }
        // as pontas das filas abrem a fonte/destino de cada cadeia, como clicar nelas no Studio
        if (lanes != null) {
            val stored = lanes.row.getOrNull(m.row)
            val current = if (m.out) stored?.outEnd?.kind ?: 0 else stored?.inEnd?.kind ?: 0
            val third = m.row == 2
            val options = if (m.out) buildList {
                add(0 to t("routing.mode"))
                add(1 to t("routing.out"))
                add(2 to t("routing.send"))
                if (third) add(3 to t("routing.merge"))
            } else buildList {
                add(0 to t("routing.mode"))
                add(1 to "IN")
                add(2 to "RTN")
                add(3 to "AUX")
                if (third) add(4 to t("routing.split"))
            }
            DropdownMenu(expanded = open, onDismissRequest = { open = false }, containerColor = Wv.raised) {
                options.forEach { (kind, label) ->
                    DropdownMenuItem(
                        text = { Text(label, color = if (kind == current) Wv.accent else Wv.text) },
                        onClick = {
                            open = false
                            if (kind != current) {
                                val at: Int
                                val col: Int
                                when {
                                    third && kind == ChainStage.RIN_SPLIT -> {
                                        at = stored?.inEnd?.row ?: 0
                                        col = stored?.inEnd?.col ?: 0
                                    }
                                    third && kind == ChainStage.DST_MERGE -> {
                                        at = stored?.outEnd?.row ?: 1
                                        col = stored?.outEnd?.col ?: ChainStage.COLS
                                    }
                                    else -> {
                                        at = 0
                                        col = 0
                                    }
                                }
                                onEnd(m.row, m.out, kind, at, col)
                            }
                        },
                    )
                }
            }
        }
    }
}

private fun markText(m: ChainStage.EndMark): String {
    if (!m.pill) return ""
    if (!m.out) return when (m.kind) {
        ChainStage.SRC_IN -> "IN"
        ChainStage.SRC_RTN -> "RTN"
        ChainStage.SRC_AUX -> "AUX"
        else -> ""
    }
    return when {
        m.kind == ChainStage.DST_SND -> "SND"
        m.pan == 0 -> "L"
        m.pan == 100 -> "R"
        else -> "OUT"
    }
}

@Composable
private fun LaneLabel(text: String, x: Float, y: Float, zoom: Float) {
    Text(
        text,
        color = Wv.dim,
        style = TextStyle(
            fontFamily = Wv.display, fontWeight = FontWeight.SemiBold,
            fontSize = (11 * zoom).sp, letterSpacing = (1.1 * zoom).sp,
        ),
        maxLines = 1,
        modifier = Modifier.offset(x = (x * zoom).dp, y = (y * zoom).dp),
    )
}

/** uma posição vazia: o ponto do Studio; escolhida, o tracejado e o "+" */
@Composable
private fun EmptyCell(selected: Boolean, zoom: Float, x: Float, y: Float, onClick: () -> Unit) {
    val side = (ChainStage.BLOCK * zoom).dp
    Box(
        Modifier.offset(x = (x * zoom).dp - side / 2, y = (y * zoom).dp - side / 2).size(side)
            .pointerInput(Unit) { detectTapGestures { onClick() } },
        contentAlignment = Alignment.Center,
    ) {
        if (selected) {
            Canvas(Modifier.fillMaxSize()) {
                drawRoundRect(
                    color = Wv.accent,
                    style = Stroke(
                        width = 2f * zoom * density,
                        pathEffect = PathEffect.dashPathEffect(
                            floatArrayOf(5f * zoom * density, 4f * zoom * density),
                        ),
                    ),
                    cornerRadius = CornerRadius(20f * zoom * density),
                )
            }
            IconPlus(Wv.accent, (26 * zoom).roundToInt().coerceAtLeast(14))
        }
    }
}

/** o bloco: a face com o ícone do menu e o nome embaixo, como o `.spot` do Studio */
@Composable
private fun ChainCell(block: RigBlock?, selected: Boolean, zoom: Float) {
    val side = (ChainStage.BLOCK * zoom).dp
    val shape = RoundedCornerShape((20 * zoom).dp)
    val menu = block?.menu ?: -1
    val color = if (menu in Wv.menu.indices) Wv.menu[menu] else Wv.dim
    val dark = if (menu in Wv.menuDark.indices) Wv.menuDark[menu] else Wv.surface
    val on = block?.on == true
    val icon = (36 * zoom).roundToInt().coerceAtLeast(16)
    Column(Modifier.width(side), horizontalAlignment = Alignment.CenterHorizontally) {
        // exactly the .spot's 84px: no extra padding, so the label sits 10px under the face
        Box(Modifier.size(side), contentAlignment = Alignment.Center) {
            if (selected) {
                // .block.selected .face: outline 2px, offset 3px (84 + 2 * (3 + 2)).
                // requiredSize, not size: the 84px parent would clip it back to the face's size.
                Box(
                    Modifier.requiredSize(side + (10 * zoom).dp)
                        .border(
                            width = (2 * zoom).dp,
                            color = if (on) color else Wv.dim,
                            shape = RoundedCornerShape((25 * zoom).dp),
                        ),
                )
            }
            Box(
                Modifier.size(side).clip(shape)
                    .background(
                        when {
                            selected && on -> dark
                            selected -> Wv.surface       // .block.off.selected .face
                            else -> Wv.bg
                        },
                    )
                    .border(
                        width = ((if (selected) 3f else 2f) * zoom).dp,
                        color = if (on) color else Wv.borderOff,
                        shape = shape,
                    ),
                contentAlignment = Alignment.Center,
            ) {
                if (block != null) MenuIcon(menu, if (on) color else Wv.off, icon, stroke = 1.9f)
            }
        }
        if (block != null) {
            Spacer(Modifier.height((ChainStage.LABEL_GAP * zoom).dp))
            Text(
                block.name,
                color = if (on) Wv.text else Wv.off,
                style = TextStyle(
                    fontFamily = Wv.display, fontWeight = FontWeight.SemiBold,
                    fontSize = (14 * zoom).sp, lineHeight = (16 * zoom).sp,
                ),
                textAlign = TextAlign.Center,
                maxLines = 1,
                overflow = TextOverflow.Ellipsis,
                // the Studio's .label is 116px wide, 16px wider than the block on each side
                modifier = Modifier.requiredWidth((ChainStage.LABEL_W * zoom).dp),
            )
        }
    }
}

/**
 * O diamante de divisão/junção: arrastar pela fila muda a coluna em que o sinal divide ou volta (o mesmo
 * `EDIT_ROUTE` do Studio); na Linha 3 ele também sobe e desce entre as filas 1 e 2. Um toque abre os níveis.
 */
@Composable
private fun JointHandle(
    x: Float,
    y: Float,
    zoom: Float,
    committedCol: Int,
    committedRow: Int,
    vertical: Boolean,
    range: IntRange,
    onTap: () -> Unit,
    onPreview: (Int, Int) -> Unit,
    onPreviewEnd: () -> Unit,
    onCommit: (Int, Int) -> Unit,
) {
    val nowCommittedCol by rememberUpdatedState(committedCol)
    val nowCommittedRow by rememberUpdatedState(committedRow)
    val nowRange by rememberUpdatedState(range)
    val nowZoom by rememberUpdatedState(zoom)
    val tap by rememberUpdatedState(onTap)
    val preview by rememberUpdatedState(onPreview)
    val previewEnd by rememberUpdatedState(onPreviewEnd)
    val commit by rememberUpdatedState(onCommit)
    val hit = (34 * zoom).dp
    Box(
        Modifier
            .offset(x = (x * zoom).dp - hit / 2, y = (y * zoom).dp - hit / 2)
            .size(hit)
            .pointerInput(Unit) { detectTapGestures { tap() } }
            .pointerInput(Unit) {
                var startCol = nowCommittedCol
                var startRow = nowCommittedRow
                var lastCol = startCol
                var lastRow = startRow
                var accX = 0f
                var accY = 0f
                detectDragGestures(
                    onDragStart = {
                        startCol = nowCommittedCol
                        startRow = nowCommittedRow
                        lastCol = startCol
                        lastRow = startRow
                        accX = 0f
                        accY = 0f
                        preview(startCol, startRow)
                    },
                    onDrag = { change, amount ->
                        change.consume()
                        accX += amount.x
                        accY += amount.y
                        val col = (startCol + (accX / (ChainStage.PITCH * nowZoom)).roundToInt())
                            .coerceIn(nowRange.first, nowRange.last)
                        val row = if (vertical) {
                            (startRow + (accY / ((ChainStage.YS3[1] - ChainStage.YS3[0]) * nowZoom)).roundToInt())
                                .coerceIn(0, 1)
                        } else 0
                        lastCol = col
                        lastRow = row
                        preview(col, row)
                    },
                    onDragEnd = {
                        previewEnd()
                        if (lastCol != nowCommittedCol || lastRow != nowCommittedRow) commit(lastCol, lastRow)
                    },
                    onDragCancel = { previewEnd() },
                )
            },
        contentAlignment = Alignment.Center,
    ) {
        Box(
            Modifier.size((ChainStage.JOINT * zoom).dp).rotate(45f)
                .background(Wv.bg, RoundedCornerShape((3 * zoom).dp))
                .border((2 * zoom).dp, Wv.accent, RoundedCornerShape((3 * zoom).dp)),
        )
    }
}
