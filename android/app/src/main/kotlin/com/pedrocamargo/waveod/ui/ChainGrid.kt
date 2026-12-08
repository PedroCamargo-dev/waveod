package com.pedrocamargo.waveod.ui

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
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
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import kotlin.math.roundToInt
import com.pedrocamargo.waveod.core.protocol.Chain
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
private data class FlowSeg(val seg: ChainFlow.Segment, val top: Dp, val rows: Int)
private data class FlowCell(val cell: Int, val seg: Int, val row: Int, val col: Int)

/**
 * The chain as a flow: the 12 positions wrapped in the columns the width allows, the names below their tiles and
 * the wires in their own gutters, so nothing runs over a name. Série is one stretch, Paralelo/Dual two (the top
 * lane with Pré/Pós and the second lane), and the routing's diamonds sit on the boundaries between the blocks.
 */
@Composable
fun BlockGrid(state: PedalState, rig: Rig, modifier: Modifier, onAdd: (Int) -> Unit, onJoint: (Int) -> Unit = {}) {
    var drag by remember { mutableStateOf<Pair<Int, Offset>?>(null) }
    BoxWithConstraints(modifier) {
        val availH = maxHeight
        val widthLayout = ChainFlow.layout(maxWidth.value)
        val cols = widthLayout.cols
        val gap = ChainFlow.GAP.dp
        val pad = ChainFlow.PAD.dp
        val nameH = ChainFlow.NAME.dp
        val vgap = ChainFlow.VGAP.dp
        val labelH = ChainFlow.LABEL.dp
        val between = ChainFlow.BETWEEN.dp
        val occupied = rig.blocks.map { it.cell }.toSet()
        val segs = ChainFlow.segments(rig.route.mode, rig.route.split, rig.route.merge, rig.lanes?.cells, occupied)
        fun rowsOf(seg: ChainFlow.Segment) = ((seg.cells.size + cols - 1) / cols).coerceAtLeast(1)
        val rowsTotal = segs.sumOf { rowsOf(it) }
        val fixedH = segs.count { it.label != null } * ChainFlow.LABEL +
            (segs.size - 1).coerceAtLeast(0) * ChainFlow.BETWEEN + rowsTotal * ChainFlow.NAME +
            segs.fold(0f) { acc, seg -> acc + (rowsOf(seg) - 1) * ChainFlow.VGAP }
        val tileDp = ChainFlow.fitTile(widthLayout.tile, availH.value, rowsTotal, fixedH)
        val sideDp = maxOf(
            ChainFlow.SIDE,
            (maxWidth.value - ChainFlow.PAD * 2 - (cols * tileDp + (cols - 1) * ChainFlow.GAP)) / 2f,
        )
        val tile = tileDp.dp
        val side = sideDp.dp
        val rowPitch = tile + nameH + vgap
        val left = pad + side
        val right = left + (tile + gap) * cols.toFloat() - gap
        var top = 0.dp
        val placed = segs.map { seg ->
            if (seg.label != null) top += labelH
            val rows = ((seg.cells.size + cols - 1) / cols).coerceAtLeast(1)
            val g = FlowSeg(seg, top, rows)
            top += (tile + nameH) * rows.toFloat() + vgap * (rows - 1).toFloat() + between
            g
        }
        val height = (top - between).coerceAtLeast(1.dp)
        val cells = placed.flatMapIndexed { si, g ->
            g.seg.cells.mapIndexed { i, c -> FlowCell(c, si, i / cols, i % cols) }
        }
        val mode = rig.route.mode
        val main = placed.firstOrNull { it.seg.splitAt != null } ?: placed.firstOrNull()
        val other = placed.firstOrNull { it !== main }

        fun boundary(g: FlowSeg, index: Int): Pair<Dp, Dp> {
            val row = (index / cols).coerceIn(0, g.rows - 1)
            val y = g.top + rowPitch * row.toFloat() + tile / 2
            if (index >= g.seg.cells.size) return right to y
            val col = index % cols
            val x = if (col == 0) left - gap / 2 else left + (tile + gap) * col.toFloat() - gap / 2
            return x to y
        }
        val splitDp = main?.seg?.splitAt?.let { s ->
            if (s == 0) ChainFlow.BRANCH.dp to (main.top + tile / 2) else boundary(main, s)
        }
        val mergeDp = if (mode == Chain.PARALLEL) main?.seg?.mergeAt?.let { boundary(main, it) } else null

        val scroll = rememberScrollState()
        Box(Modifier.fillMaxSize().verticalScroll(scroll, enabled = height > availH)) {
            Box(
                Modifier.fillMaxWidth().height(maxOf(height, availH))
                    .padding(top = if (height < availH) (availH - height) / 2 else 0.dp),
            ) {
            Canvas(Modifier.fillMaxSize()) {
                val tilePx = tile.toPx()
                val gapPx = gap.toPx()
                val namePx = nameH.toPx()
                val vgapPx = vgap.toPx()
                val radius = 8.dp.toPx()
                val w = 1.4.dp.toPx()
                val dot = 1.8.dp.toPx()
                val leftPx = left.toPx()
                val rightPx = right.toPx()
                val retL = ChainFlow.RETURN.dp.toPx()
                val retR = size.width - retL
                val collX = size.width - ChainFlow.COLLECTOR.dp.toPx()
                fun rowY(g: FlowSeg, r: Int) = g.top.toPx() + r * (tilePx + namePx + vgapPx) + tilePx / 2
                fun rowTop(g: FlowSeg, r: Int) = g.top.toPx() + r * (tilePx + namePx + vgapPx)
                fun diamondAt(x: Float, y: Float) {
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

                for (g in placed) {
                    for (r in 0 until g.rows) {
                        val y = rowY(g, r)
                        drawLine(Wv.wire, Offset(leftPx, y), Offset(rightPx, y), strokeWidth = w)
                        if (r < g.rows - 1) {
                            val bus = rowTop(g, r) + tilePx + namePx + vgapPx / 2
                            val yn = rowY(g, r + 1)
                            val path = Path().apply {
                                moveTo(rightPx, y)
                                lineTo(retR - radius, y); quadraticBezierTo(retR, y, retR, y + radius)
                                lineTo(retR, bus - radius); quadraticBezierTo(retR, bus, retR - radius, bus)
                                lineTo(retL + radius, bus); quadraticBezierTo(retL, bus, retL, bus + radius)
                                lineTo(retL, yn - radius); quadraticBezierTo(retL, yn, retL + radius, yn)
                                lineTo(leftPx, yn)
                            }
                            drawPath(path, Wv.wire, style = Stroke(w))
                        }
                        val count = minOf(cols, g.seg.cells.size - r * cols)
                        for (c in 0..count) {
                            val x = leftPx + c * (tilePx + gapPx)
                            if (x <= rightPx + 0.5f) drawCircle(Wv.wire, dot, Offset(x, y))
                        }
                    }
                }

                if (main != null) {
                    val y0 = rowY(main, 0)
                    val yl = rowY(main, main.rows - 1)
                    if (mode == Chain.SERIAL) {
                        drawLine(Wv.wire, Offset(leftPx - 8.dp.toPx(), y0), Offset(leftPx, y0), w)
                        drawCircle(Wv.wire, dot, Offset(leftPx, y0))
                    } else if (main.seg.splitAt != 0) {
                        drawLine(Wv.wire, Offset(leftPx - 8.dp.toPx(), y0), Offset(leftPx, y0), w)
                        drawCircle(Wv.wire, dot, Offset(leftPx, y0))
                    }
                    drawLine(Wv.wire, Offset(rightPx, yl), Offset(rightPx + 4.dp.toPx(), yl), w)
                    drawCircle(Wv.wire, dot, Offset(rightPx, yl))
                }
                if (mode == Chain.DUAL && other != null) {
                    val yl = rowY(other, other.rows - 1)
                    drawLine(Wv.wire, Offset(rightPx, yl), Offset(rightPx + 4.dp.toPx(), yl), w)
                    drawCircle(Wv.wire, dot, Offset(rightPx, yl))
                }

                if (main != null && other != null) {
                    val split = main.seg.splitAt
                    if (split != null && splitDp != null) {
                        val sx = splitDp.first.toPx()
                        val sy = splitDp.second.toPx()
                        val yB = rowY(other, 0)
                        val gutter = if (sx < (leftPx + rightPx) / 2) ChainFlow.BRANCH.dp.toPx() else retR
                        val path = Path().apply {
                            if (split == 0) {
                                moveTo(2.dp.toPx(), sy); lineTo(sx, sy)
                                moveTo(sx, sy); lineTo(leftPx, sy)
                            } else {
                                moveTo(sx, sy); lineTo(gutter, sy)
                            }
                            moveTo(gutter, sy); lineTo(gutter, yB)
                            lineTo(if (gutter < leftPx) leftPx else rightPx, yB)
                        }
                        drawPath(path, Wv.wire, style = Stroke(w))
                        drawCircle(Wv.wire, dot, Offset(if (gutter < leftPx) leftPx else rightPx, yB))
                        diamondAt(sx, sy)
                    }
                    val merge = mergeDp
                    if (merge != null && mode == Chain.PARALLEL) {
                        val mx = merge.first.toPx()
                        val my = merge.second.toPx()
                        val yBe = rowY(other, other.rows - 1)
                        // the B output loops under the top lane and joins at the merge diamond, not on the OUT
                        val loopY = (main.top + (tile + nameH) * main.rows.toFloat() +
                            vgap * (main.rows - 1).toFloat()).toPx() + 6.dp.toPx()
                        val path = Path().apply {
                            moveTo(rightPx, yBe); lineTo(collX, yBe)
                            lineTo(collX, loopY); lineTo(mx, loopY)
                            lineTo(mx, my)
                        }
                        drawPath(path, Wv.wire, style = Stroke(w))
                        diamondAt(mx, my)
                    }
                }
            }

            placed.forEach { g ->
                g.seg.label?.let { text ->
                    Text(text, color = Wv.off,
                        style = TextStyle(fontFamily = Wv.display, fontSize = 9.sp, letterSpacing = 0.6.sp),
                        maxLines = 1,
                        modifier = Modifier.offset(x = left, y = g.top - labelH + 2.dp))
                }
            }

            if (main != null) {
                val y0 = main.top + tile / 2
                val yl = main.top + rowPitch * (main.rows - 1).toFloat() + tile / 2
                if (mode == Chain.SERIAL) {
                    Box(Modifier.offset(x = left - 32.dp, y = y0 - 11.dp)) { WirePill("IN") }
                }
                Box(Modifier.offset(x = right + 4.dp, y = yl - 11.dp)) {
                    WirePill(if (mode == Chain.DUAL) "L" else "OUT")
                }
            }
            if (mode == Chain.DUAL && other != null) {
                val yl = other.top + rowPitch * (other.rows - 1).toFloat() + tile / 2
                Box(Modifier.offset(x = right + 4.dp, y = yl - 11.dp)) { WirePill("R") }
            }
            splitDp?.let { (x, y) ->
                Box(Modifier.offset(x = x - 13.dp, y = y - 13.dp).size(26.dp).clickable { onJoint(0) })
            }
            if (mode == Chain.PARALLEL) {
                mergeDp?.let { (x, y) ->
                    Box(Modifier.offset(x = x - 13.dp, y = y - 13.dp).size(26.dp).clickable { onJoint(1) })
                }
            }

            cells.forEach { c ->
                val x = left + (tile + gap) * c.col.toFloat()
                val y = placed[c.seg].top + rowPitch * c.row.toFloat()
                val block = rig.blocks.firstOrNull { it.cell == c.cell }
                Box(
                    Modifier.offset(x = x, y = y).width(tile).height(tile + nameH).pointerInput(block?.slot, c.cell) {
                        if (block == null) return@pointerInput
                        detectDragGesturesAfterLongPress(
                            onDragStart = { drag = block.slot to Offset.Zero },
                            onDrag = { change, amount ->
                                change.consume()
                                drag = drag?.let { it.first to it.second + amount }
                            },
                            onDragEnd = {
                                val d = drag
                                drag = null
                                if (d != null) {
                                    val tilePx = tile.toPx()
                                    val gapPx = gap.toPx()
                                    fun centerX(o: FlowCell) =
                                        (left + (tile + gap) * o.col.toFloat()).toPx() + tilePx / 2
                                    fun centerY(o: FlowCell) =
                                        (placed[o.seg].top + rowPitch * o.row.toFloat()).toPx() + tilePx / 2
                                    val px = centerX(c) + d.second.x
                                    val py = centerY(c) + d.second.y
                                    var best = c
                                    var bestD = Float.MAX_VALUE
                                    for (o in cells) {
                                        val dx = centerX(o) - px
                                        val dy = centerY(o) - py
                                        val dd = dx * dx + dy * dy
                                        if (dd < bestD) { bestD = dd; best = o }
                                    }
                                    val cellLeft = (left + (tile + gap) * best.col.toFloat()).toPx()
                                    val frac = (px - cellLeft) / tilePx
                                    if (frac < 0.24f || frac > 0.76f) {
                                        val lanes = rig.lanes?.cells
                                        val lane = Chain.laneOf(rig.route.mode, rig.route.split, rig.route.merge, lanes, best.cell)
                                        val list = Chain.laneCells(rig.route.mode, rig.route.split, rig.route.merge, lanes, lane)
                                        val at = (list.indexOf(best.cell) + if (frac > 0.76f) 1 else 0)
                                            .coerceIn(0, list.size)
                                        state.insertBlock(block.slot, lane, at)
                                    } else if (best.cell != c.cell) {
                                        state.moveBlock(block.slot, best.cell)
                                    }
                                }
                            },
                            onDragCancel = { drag = null },
                        )
                    },
                ) {
                    ChainCell(
                        block = block,
                        selected = block != null && state.selectedSlot == block.slot,
                        width = tile,
                        onClick = {
                            if (block != null) state.select(block.slot, c.cell)
                            else { state.select(null, c.cell); onAdd(c.cell) }
                        },
                        onToggle = { block?.let { state.toggleBlock(it.slot) } },
                    )
                }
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
