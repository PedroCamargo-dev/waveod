package com.pedrocamargo.waveod.ui

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.gestures.detectDragGesturesAfterLongPress
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.offset
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.remember
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.getValue
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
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
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.drawText
import androidx.compose.ui.text.rememberTextMeasurer
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import kotlin.math.roundToInt
import com.pedrocamargo.waveod.core.protocol.Rig
import com.pedrocamargo.waveod.core.protocol.RigBlock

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
fun MenuIcon(menu: Int, color: Color, sizeDp: Int = 26) {
    val path = ChainIcons.path(menu) ?: return
    Canvas(Modifier.size(sizeDp.dp)) {
        val s = size.minDimension / 24f
        withTransform({ scale(s, s, pivot = Offset.Zero) }) {
            drawPath(path, color, style = Stroke(width = 2.1f / s, cap = StrokeCap.Round, join = StrokeJoin.Round))
        }
    }
}

@Composable
fun IconPlus(color: Color, sizeDp: Int = 22) {
    Canvas(Modifier.size(sizeDp.dp)) {
        val s = size.minDimension / 24f
        withTransform({ scale(s, s, pivot = Offset.Zero) }) {
            drawPath(ChainIcons.plusPath(), color, style = Stroke(width = 2.1f / s, cap = StrokeCap.Round))
        }
    }
}

/**
 * The chain as waveod Studio draws it: a wire with square, coloured, icon-led tiles and the empty cells as a
 * dashed "add"; IN and OUT close the wire.
 */
@Composable
fun BlockGrid(state: PedalState, rig: Rig, modifier: Modifier, onAdd: (Int) -> Unit, onJoint: (Int) -> Unit = {}) {
    val rows = rig.lanes?.rows ?: 2
    val gap = 8.dp
    val side = 30.dp
    val topPad = 16.dp
    val measurer = rememberTextMeasurer()
    var drag by remember { mutableStateOf<Pair<Int, androidx.compose.ui.geometry.Offset>?>(null) }
    BoxWithConstraints(modifier) {
        val cell = ((maxWidth - 20.dp - side * 2 - gap * 5) / 6).coerceAtLeast(34.dp)
        val label = 20.dp
        val pitch = cell + label + 12.dp
        val height = topPad + pitch * rows - 12.dp
        Box(
            Modifier.fillMaxWidth().padding(horizontal = 10.dp).height(height)
                .align(Alignment.Center),
        ) {
            Canvas(Modifier.fillMaxSize()) {
                val cellPx = cell.toPx()
                val gapPx = gap.toPx()
                val sidePx = side.toPx()
                val pitchPx = pitch.toPx()
                val left = sidePx
                val right = size.width - sidePx
                val wire = 1.2.dp.toPx()
                val topPadPx = topPad.toPx()
                val rowY = { lane: Int -> topPadPx + lane * pitchPx + cellPx / 2 }
                val xAt = { col: Int -> left + col * (cellPx + gapPx) }
                val mode = rig.route.mode
                val serial = mode == 0
                val outLane = if (serial && rows > 1) rows - 1 else 0

                // each row is a wire from the sources' column to the destinations' column
                for (lane in 0 until rows) {
                    val y = rowY(lane)
                    when {
                        serial && lane == 0 && rows > 1 -> {
                            // series: out to the right, a U-turn under row 1's names, back to the left, then
                            // down into row 2 (the whole chain runs left to right, the way the pedal plays it)
                            val y1 = rowY(1)
                            val bus = cellPx + 26.dp.toPx()          // between row 1's name and row 2's tiles
                            val xr = size.width - wire
                            val r = 8.dp.toPx()
                            val path = Path().apply {
                                moveTo(left, y)
                                lineTo(xr - r, y)
                                quadraticBezierTo(xr, y, xr, y + r)
                                lineTo(xr, bus - r)
                                quadraticBezierTo(xr, bus, xr - r, bus)
                                lineTo(left + r, bus)
                                quadraticBezierTo(left, bus, left, bus + r)
                                lineTo(left, y1)
                            }
                            drawPath(path, Wv.wire, style = Stroke(wire))
                        }
                        serial -> drawLine(Wv.wire, Offset(left, y), Offset(right, y), strokeWidth = wire)
                        mode == 1 && lane == 1 -> {
                            // parallel: row 2 from the split down to the merge, both on the wire
                            val xs = xAt(rig.route.split.coerceIn(0, 6))
                            val xm = xAt(rig.route.merge.coerceIn(0, 6))
                            drawLine(Wv.wire, Offset(xs, rowY(0)), Offset(xs, y), strokeWidth = wire)
                            drawLine(Wv.wire, Offset(xs, y), Offset(xm, y), strokeWidth = wire)
                            drawLine(Wv.wire, Offset(xm, y), Offset(xm, rowY(0)), strokeWidth = wire)
                            drawCircle(Wv.wire, radius = 3.dp.toPx(), center = Offset(xs, y))
                            drawCircle(Wv.wire, radius = 3.dp.toPx(), center = Offset(xm, y))
                        }
                        mode == 2 && lane == 1 -> {
                            // dual L/R: row 2 copies row 1 before the split and has its own output
                            val xs = xAt(rig.route.split.coerceIn(0, 6))
                            drawLine(Wv.wire, Offset(xs, rowY(0)), Offset(xs, y), strokeWidth = wire)
                            drawLine(Wv.wire, Offset(xs, y), Offset(right, y), strokeWidth = wire)
                            drawCircle(Wv.wire, radius = 3.dp.toPx(), center = Offset(xs, y))
                        }
                        else -> drawLine(Wv.wire, Offset(left, y), Offset(right, y), strokeWidth = wire)
                    }
                }
                // CAMINHO A / CAMINHO B: the lanes of a split routing, named above each row
                if (rig.route.mode != 0) {
                    val names = listOf("CAMINHO A", "CAMINHO B", "CAMINHO C")
                    for (lane in 0 until rows) {
                        drawText(
                            measurer, names.getOrElse(lane) { "" },
                            topLeft = Offset(left + 4.dp.toPx(), topPadPx + lane * pitchPx - 13.dp.toPx()),
                            style = TextStyle(color = Wv.off, fontSize = 9.sp, fontFamily = Wv.display,
                                letterSpacing = 0.6.sp),
                        )
                    }
                }
                // the split and merge diamonds, as the Studio puts them on the wire
                if (rig.route.mode == 1 || rig.route.mode == 2) {
                    fun diamond(x: Float, y: Float) {
                        val r = 6.dp.toPx()
                        val outer = Path().apply {
                            moveTo(x, y - r); lineTo(x + r, y); lineTo(x, y + r); lineTo(x - r, y); close()
                        }
                        drawPath(outer, Wv.accent)
                        val i = 2.5.dp.toPx()
                        val inner = Path().apply {
                            moveTo(x, y - i); lineTo(x + i, y); lineTo(x, y + i); lineTo(x - i, y); close()
                        }
                        drawPath(inner, Wv.bg)
                    }
                    diamond(xAt(rig.route.split.coerceIn(0, 6)), rowY(0))
                    if (rig.route.mode == 1) diamond(xAt(rig.route.merge.coerceIn(0, 6)), rowY(0))
                }
                // a dot where the wire meets each cell
                for (lane in 0 until rows) {
                    val y = rowY(lane)
                    for (col in 0..6) {
                        val x = xAt(col)
                        if (x in left..right) drawCircle(Wv.wire, radius = 1.5.dp.toPx(), center = Offset(x, y))
                    }
                }
            }
            Column(Modifier.fillMaxSize()) {
                Spacer(Modifier.height(topPad))
                for (lane in 0 until rows) {
                    Row(Modifier.fillMaxWidth().height(cell + label)) {
                        Box(Modifier.width(side).height(cell), contentAlignment = Alignment.Center) {
                            if (lane == 0) WirePill("IN")
                        }
                        for (col in 0..5) {
                            val cellIndex = lane * 6 + col
                            val block = rig.blocks.firstOrNull { it.cell == cellIndex }
                            Box(
                                Modifier.pointerInput(block?.slot, cellIndex) {
                                    val b = block ?: return@pointerInput
                                    detectDragGesturesAfterLongPress(
                                        onDragStart = { drag = b.slot to androidx.compose.ui.geometry.Offset.Zero },
                                        onDrag = { change, amount ->
                                            change.consume()
                                            drag = drag?.let { it.first to (it.second + amount) }
                                        },
                                        onDragEnd = {
                                            val d = drag
                                            drag = null
                                            if (d != null) {
                                                val cw = (cell + gap).toPx()
                                                val chh = (cell + label + 12.dp).toPx()
                                                val colExact = (cellIndex % 6) + d.second.x / cw
                                                val rowExact = (cellIndex / 6) + d.second.y / chh
                                                val row = rowExact.roundToInt().coerceIn(0, rows - 1)
                                                val frac = colExact - kotlin.math.floor(colExact.toDouble()).toFloat()
                                                if (frac < 0.22f || frac > 0.78f) {
                                                    val insertCol = (if (frac < 0.22f) kotlin.math.floor(colExact.toDouble()).toInt()
                                                    else kotlin.math.floor(colExact.toDouble()).toInt() + 1).coerceIn(0, 5)
                                                    val (lane, at) = com.pedrocamargo.waveod.core.protocol.Chain.insertPoint(
                                                        rig.route.mode, rig.route.split, rig.route.merge,
                                                        rig.lanes?.cells, row * 6 + insertCol,
                                                    )
                                                    state.insertBlock(b.slot, lane, at)
                                                } else {
                                                    val target = row * 6 + colExact.roundToInt().coerceIn(0, 5)
                                                    if (target != cellIndex) state.moveBlock(b.slot, target)
                                                }
                                            }
                                        },
                                        onDragCancel = { drag = null },
                                    )
                                },
                            ) {
                                ChainCell(
                                    block = block,
                                    selected = if (block != null) state.selectedSlot == block.slot else state.selectedCell == cellIndex,
                                    width = cell,
                                    onClick = { if (block != null) state.select(block.slot, cellIndex) else { state.select(null, cellIndex); onAdd(cellIndex) } },
                                    onToggle = { block?.let { state.toggleBlock(it.slot) } },
                                )
                            }
                            if (col < 5) Spacer(Modifier.width(gap))
                        }
                        Box(Modifier.width(side).height(cell), contentAlignment = Alignment.Center) {
                            val outLane = if (rig.route.mode == 0 && rows > 1) rows - 1 else 0
                            val label = when {
                                rig.route.mode == 2 && lane == 0 -> "L"
                                rig.route.mode == 2 && lane == 1 -> "R"
                                lane == outLane -> "OUT"
                                else -> null
                            }
                            if (label != null) WirePill(label)
                        }
                    }
                    if (lane < rows - 1) Spacer(Modifier.height(12.dp))
                }
            }
            if (rig.route.mode == 1 || rig.route.mode == 2) {
                val y = topPad + cell / 2 - 13.dp
                val xSplit = side + (cell + gap) * rig.route.split.coerceIn(0, 6) - 13.dp
                Box(Modifier.offset(x = xSplit, y = y).size(26.dp).clickable { onJoint(0) })
                if (rig.route.mode == 1) {
                    val xMerge = side + (cell + gap) * rig.route.merge.coerceIn(0, 6) - 13.dp
                    Box(Modifier.offset(x = xMerge, y = y).size(26.dp).clickable { onJoint(1) })
                }
            }
        }
    }
}

@Composable
private fun WirePill(text: String) {
    Box(
        Modifier.clip(RoundedCornerShape(7.dp)).background(Wv.surface)
            .border(1.dp, Wv.borderOff, RoundedCornerShape(7.dp))
            .padding(horizontal = 6.dp, vertical = 5.dp),
    ) {
        Text(text, color = Wv.label, style = MaterialTheme.typography.labelSmall, fontSize = 10.sp)
    }
}

@Composable
private fun ChainCell(
    block: RigBlock?,
    selected: Boolean,
    width: androidx.compose.ui.unit.Dp,
    onClick: () -> Unit,
    onToggle: () -> Unit,
) {
    val on = block?.on == true
    val menu = block?.menu ?: -1
    val color = if (menu in Wv.menu.indices) Wv.menu[menu] else Wv.dim
    Column(Modifier.width(width)) {
        Box(
            Modifier.size(width).clip(RoundedCornerShape(16.dp))
                .background(Wv.bg)
                .border(
                    if (selected) 2.dp else 1.5.dp,
                    if (selected) Wv.accent else if (on) color else Wv.borderOff,
                    RoundedCornerShape(16.dp),
                )
                .clickable { onClick() },
            contentAlignment = Alignment.Center,
        ) {
            if (block == null) {
                // dashed "add" cell, as the Studio's empty gap
                Canvas(Modifier.fillMaxSize()) {
                    drawRoundRect(
                        color = Wv.wire, style = Stroke(
                            width = 1.2.dp.toPx(),
                            pathEffect = PathEffect.dashPathEffect(floatArrayOf(5.dp.toPx(), 4.dp.toPx())),
                        ),
                        cornerRadius = CornerRadius(16.dp.toPx()),
                    )
                }
                IconPlus(Wv.dim, (width.value * 0.32f).toInt().coerceAtLeast(16))
            } else {
                MenuIcon(menu, if (on) color else Wv.dim, (width.value * 0.46f).toInt().coerceAtLeast(18))
            }
        }
        if (block != null) {
            Spacer(Modifier.height(5.dp))
            Text(
                block.name,
                color = if (on) Wv.text else Wv.label,
                style = TextStyle(fontFamily = Wv.display, fontSize = 12.sp, fontWeight = FontWeight.SemiBold),
                textAlign = TextAlign.Center,
                maxLines = 1,
                overflow = TextOverflow.Ellipsis,
                modifier = Modifier.fillMaxWidth(),
            )
        }
    }
}
