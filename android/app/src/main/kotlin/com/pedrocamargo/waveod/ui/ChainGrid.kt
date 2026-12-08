package com.pedrocamargo.waveod.ui

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.border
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
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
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
import com.pedrocamargo.waveod.core.protocol.Rig
import com.pedrocamargo.waveod.core.protocol.RigBlock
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

/**
 * A cadeia como o waveod Studio a desenha: duas filas de seis, blocos de 84 num passo de 120, os fios com as
 * curvas do `wires.ts`, as pílulas de IN/OUT e os diamantes de divisão/junção — que se arrastam pela fila, como
 * no Studio, para mudar onde o sinal divide e volta.
 */
@Composable
fun BlockGrid(state: PedalState, rig: Rig, modifier: Modifier, onAdd: (Int) -> Unit,
              onBlock: (slot: Int, cell: Int) -> Unit, onJoint: (Int) -> Unit = {}) {
    val density = LocalDensity.current
    var drag by remember { mutableStateOf<Pair<Int, Offset>?>(null) }
    var jointDrag by remember { mutableStateOf<Pair<Int, Int>?>(null) }

    BoxWithConstraints(modifier) {
        val maxW = maxWidth
        val maxH = maxHeight
        val mode = rig.route.mode
        val splitNow = rig.route.split.coerceIn(0, ChainStage.COLS)
        val mergeNow = rig.route.merge.coerceIn(0, ChainStage.COLS)
        val split = jointDrag?.takeIf { it.first == 0 }?.second ?: splitNow
        val merge = jointDrag?.takeIf { it.first == 1 }?.second ?: mergeNow
        val row2Used = rig.blocks.any { it.cell in ChainStage.COLS until ChainStage.CELLS }
        val fold = mode == Chain.SERIAL && !row2Used
        val stage = remember(mode, split, merge, fold) { ChainStage.stage(mode, split, merge, fold) }
        val paths = remember(stage) { stage.paths.map { PathParser().parsePathString(it).toPath() } }
        val occupied = remember(rig.blocks) { rig.blocks.map { it.cell }.toSet() }

        val fit = min(maxW.value / stage.w, maxH.value / stage.h)
        val zoom = if (fit >= 0.55f) min(fit, 1.35f) else 0.55f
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
                            for (cell in 0 until ChainStage.CELLS) {
                                if (cell in occupied) continue
                                // o pontinho do Studio nas posições vazias (escondido quando a célula está escolhida)
                                if (state.selectedSlot == null && state.selectedCell == cell) continue
                                drawCircle(Wv.wire, 3.5f, Offset(ChainStage.cx(cell), ChainStage.cy(cell)))
                            }
                        }
                    }

                    if (mode != Chain.SERIAL) {
                        val j = stage.joints.firstOrNull { it.which == ChainStage.JointMark.SPLIT }
                        LaneLabel(
                            text = tr(if (mode == Chain.DUAL) "CAMINHO L" else "CAMINHO A"),
                            x = (j?.x ?: ChainStage.X0) + 12f, y = ChainStage.YS[0] - 66f, zoom = zoom,
                        )
                        LaneLabel(
                            text = tr(if (mode == Chain.DUAL) "CAMINHO R" else "CAMINHO B"),
                            x = ChainStage.X0 + 12f, y = ChainStage.YS[1] - 66f, zoom = zoom,
                        )
                    }

                    stage.marks.forEach { StageMark(it, zoom) }

                    for (cell in 0 until ChainStage.CELLS) {
                        if (cell in occupied) continue
                        EmptyCell(
                            selected = state.selectedSlot == null && state.selectedCell == cell,
                            zoom = zoom, x = ChainStage.cx(cell), y = ChainStage.cy(cell),
                            onClick = { state.select(null, cell); onAdd(cell) },
                        )
                    }

                    for (block in rig.blocks) {
                        if (block.cell !in 0 until ChainStage.CELLS) continue
                        val dragging = drag?.first == block.slot
                        val delta = if (dragging) drag!!.second else Offset.Zero
                        val side = ChainStage.BLOCK * zoom
                        val dx = with(density) { delta.x.toDp() }
                        val dy = with(density) { delta.y.toDp() }
                        Box(
                            Modifier
                                .offset(
                                    x = (ChainStage.cx(block.cell) * zoom).dp - (side / 2).dp + dx,
                                    y = (ChainStage.cy(block.cell) * zoom).dp - (side / 2).dp + dy,
                                )
                                .width(side.dp)
                                .zIndex(if (dragging) 2f else 0f)
                                .pointerInput(block.slot, block.cell) {
                                    detectTapGestures { onBlock(block.slot, block.cell) }
                                }
                                .pointerInput(block.slot, block.cell, needsScroll) {
                                    val start: (Offset) -> Unit = { drag = block.slot to Offset.Zero }
                                    val move: (PointerInputChange, Offset) -> Unit = { change, amount ->
                                        change.consume()
                                        drag = drag?.let { it.first to it.second + amount }
                                    }
                                    val end: () -> Unit = {
                                        val d = drag
                                        drag = null
                                        if (d != null) {
                                            val px = ChainStage.cx(block.cell) + d.second.x / zoom
                                            val py = ChainStage.cy(block.cell) + d.second.y / zoom
                                            var best = block.cell
                                            var bestD = Float.MAX_VALUE
                                            for (cell in 0 until ChainStage.CELLS) {
                                                val ox = ChainStage.cx(cell) - px
                                                val oy = ChainStage.cy(cell) - py
                                                val dd = ox * ox + oy * oy
                                                if (dd < bestD) {
                                                    bestD = dd
                                                    best = cell
                                                }
                                            }
                                            if (best != block.cell) state.moveBlock(block.slot, best)
                                        }
                                    }
                                    val cancel: () -> Unit = { drag = null }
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

                    for (j in stage.joints) {
                        val which = when (j.which) {
                            ChainStage.JointMark.SPLIT -> 0
                            ChainStage.JointMark.MERGE -> 1
                            else -> continue
                        }
                        JointHandle(
                            x = j.x,
                            y = j.y,
                            zoom = zoom,
                            committed = if (which == 0) splitNow else mergeNow,
                            range = if (which == 0) {
                                0..(if (mode == Chain.PARALLEL) (mergeNow - 1).coerceAtLeast(0) else ChainStage.COLS - 1)
                            } else {
                                (splitNow + 1)..ChainStage.COLS
                            },
                            onTap = { onJoint(which) },
                            onPreview = { col -> jointDrag = which to col },
                            onPreviewEnd = { jointDrag = null },
                            onCommit = { col ->
                                val s = if (which == 0) col else splitNow
                                val m = if (which == 1) col else mergeNow
                                state.setRoute(mode, s, m)
                            },
                        )
                    }
                }
            }
        }
    }
}

@Composable
private fun StageMark(m: ChainStage.EndMark, zoom: Float) {
    val side = (if (m.pill) ChainStage.PILL else ChainStage.RING * 2) * zoom
    val x = (m.x * zoom).dp - side.dp / 2
    val y = (m.y * zoom).dp - side.dp / 2
    if (m.pill) {
        val shape = RoundedCornerShape((14 * zoom).dp)
        Box(
            Modifier.offset(x, y).size(side.dp).clip(shape).background(Wv.surface)
                .border((1 * zoom).dp, Wv.borderOff, shape),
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
        Canvas(Modifier.offset(x, y).size(side.dp)) {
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
 * `EDIT_ROUTE` do Studio); um toque abre os níveis da divisão.
 */
@Composable
private fun JointHandle(
    x: Float,
    y: Float,
    zoom: Float,
    committed: Int,
    range: IntRange,
    onTap: () -> Unit,
    onPreview: (Int) -> Unit,
    onPreviewEnd: () -> Unit,
    onCommit: (Int) -> Unit,
) {
    val nowCommitted by rememberUpdatedState(committed)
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
                var start = nowCommitted
                var last = start
                var acc = 0f
                detectDragGestures(
                    onDragStart = {
                        start = nowCommitted
                        last = start
                        acc = 0f
                        preview(start)
                    },
                    onDrag = { change, amount ->
                        change.consume()
                        acc += amount.x
                        val col = (start + (acc / (ChainStage.PITCH * nowZoom)).roundToInt())
                            .coerceIn(nowRange.first, nowRange.last)
                        last = col
                        preview(col)
                    },
                    onDragEnd = {
                        previewEnd()
                        if (last != nowCommitted) commit(last)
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
