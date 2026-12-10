package com.pedrocamargo.waveod.demo

import android.content.Context
import android.util.Log
import com.pedrocamargo.waveod.core.protocol.Commands
import com.pedrocamargo.waveod.core.protocol.Chain
import com.pedrocamargo.waveod.core.protocol.ControlsCodec
import com.pedrocamargo.waveod.core.protocol.PresetCodec
import com.pedrocamargo.waveod.core.transport.Sysex
import com.pedrocamargo.waveod.core.transport.Transport
import kotlinx.serialization.json.Json
import kotlinx.serialization.json.JsonArray
import kotlinx.serialization.json.JsonObject
import kotlinx.serialization.json.jsonObject
import kotlinx.serialization.json.jsonPrimitive
import java.io.ByteArrayOutputStream
import java.nio.ByteBuffer
import java.nio.ByteOrder
import kotlin.math.round

/**
 * The pedal of the demonstration: instead of a USB port, the answers recorded by the golden tests
 * (tools/android_golden.py). Some answers are bent so the demonstration behaves like a whole pedal:
 * every preset opens with its own name, every block shows its own knobs (the control tables of the
 * recording), the routing chosen on the grid sticks, the on/off switches and the knobs stay where
 * the app put them, and saving/copying/renaming a preset works. What the recording does not have is
 * answered with a NAK, and the app shows the same error it would on a pedal that refused.
 */
class DemoTransport(context: Context) : Transport {
    override val name = "Demo"

    /** command -> payload of its recorded answer */
    private val answers: Map<Int, ByteArray>

    /** the names of the 240 presets, in the order the pedal lists them */
    private val presetNames: MutableList<String>

    /** slot -> the knobs of that block, from the control tables recorded for the preset */
    private val blocks: Map<Int, ControlsCodec.Block>

    /** presets written (renamed, copied, duplicated or saved) during the demonstration */
    private val bodies = HashMap<Int, ByteArray>()

    /** the global settings after the changes made in the demonstration */
    private var settingsState: ByteArray? = null

    private var queue: ArrayDeque<ByteArray> = ArrayDeque()
    private var last = 0

    /** the last serial/parallel/dual chosen in the demonstration; the recorded rig is a serial one */
    private var routeMode = -1

    /** where the signal divides and comes back, after dragging the diamonds (the Studio's split/merge) */
    private var routeSplit = -1
    private var routeMerge = -1

    /** protocol 18: the stored ends of each row (0 = the mode's), the third row and its joints */
    private val inKind = IntArray(3)
    private val inRow = IntArray(3)
    private val inCol = IntArray(3)
    private val outKind = IntArray(3)
    private val outRow = IntArray(3)
    private val outCol = IntArray(3)
    private val joint3 = intArrayOf(50, 100, 100, 50, 50, 50)
    private var row3Refused = false
    private var lastInsert = -1

    /** the preset the demonstration is "playing"; the recording has one body, copied for every preset */
    private var loadedIndex = -1

    /** edits made in the demonstration, so the rig read back shows them */
    private var sceneIndex = -1
    private var dirty = false
    private var pendingName: String? = null
    private val blockOn = HashMap<Int, Boolean>()

    /** slot -> cell, for the blocks dragged on the grid */
    private val cellOf = HashMap<Int, Int>()

    init {
        val text = context.assets.open("demo/golden.json").bufferedReader().use { it.readText() }
        val root = Json { ignoreUnknownKeys = true }.parseToJsonElement(text).jsonObject
        val cases = root["cases"]!!.jsonObject
        val map = HashMap<Int, ByteArray>()
        for ((_, element) in cases) {
            val c = element.jsonObject
            val packets = (c["packets_b64"] as JsonArray).map {
                android.util.Base64.decode(it.jsonPrimitive.content, android.util.Base64.DEFAULT)
            }
            // a recording may hold notifications before the reply: keep every message it carried
            val r = Sysex.Reassembler()
            for (p in packets) {
                val f = r.feed(p) ?: continue
                // get0, preset_view0 and preset_mods0 are the same recording
                if (map[f.cmd] == null) map[f.cmd] = f.payload
            }
        }
        answers = map
        settingsState = map[Commands.SETTINGS]?.copyOf()
        presetNames = parseNames(cases["presets"]!!.jsonObject).toMutableList()
        blocks = parseBlocks(cases["describe0"]!!.jsonObject)
        parseRigCells(map[Commands.RIG])
    }

    private fun framesOf(c: JsonObject): List<Sysex.Frame> {
        val packets = (c["packets_b64"] as JsonArray).map {
            android.util.Base64.decode(it.jsonPrimitive.content, android.util.Base64.DEFAULT)
        }
        val r = Sysex.Reassembler()
        val out = mutableListOf<Sysex.Frame>()
        for (p in packets) {
            val f = r.feed(p) ?: continue
            out += f
        }
        return out
    }

    private fun parseNames(c: JsonObject): List<String> {
        val f = framesOf(c).lastOrNull { it.cmd == Commands.LIST } ?: return emptyList()
        val b = ByteBuffer.wrap(f.payload).order(ByteOrder.LITTLE_ENDIAN)
        val count = b.getShort(0).toInt() and 0xFFFF
        if (count <= 0 || 4 + 19 * count > f.payload.size) return emptyList()
        return (0 until count).map { i ->
            val e = f.payload.copyOfRange(4 + 19 * i, 4 + 19 * (i + 1))
            String(e.copyOfRange(2, e.size), Charsets.ISO_8859_1).substringBefore('\u0000')
        }
    }

    /** read the recorded rig's block cells, so a drag can swap two of them */
    private fun parseRigCells(payload: ByteArray?) {
        if (payload == null || payload.size < 30) return
        var at = 25
        fun skipText(): Boolean {
            if (at >= payload.size) return false
            val n = payload[at].toInt() and 0xFF
            if (at + 1 + n > payload.size) return false
            at += 1 + n
            return true
        }
        if (!skipText()) return
        repeat(4) { if (!skipText()) return }
        at += 1 + (payload[at].toInt() and 0xFF)
        val count = payload[at].toInt() and 0xFF; at++
        repeat(count) {
            if (at + 12 > payload.size) return
            val slot = payload[at].toInt() and 0xFF
            val cell = payload[at + 9].toInt()
            cellOf[slot] = cell
            at += 12
            if (!skipText()) return
            if (!skipText()) return
        }
    }

    private fun parseBlocks(c: JsonObject): Map<Int, ControlsCodec.Block> {
        val f = framesOf(c).lastOrNull { it.cmd == Commands.DESCRIBE } ?: return emptyMap()
        return try {
            ControlsCodec.parseDescribe(f.payload).third.second.associateBy { it.slot }
        } catch (_: Exception) {
            emptyMap()
        }
    }

    override fun send(packet: ByteArray) {
        val frame = try {
            Sysex.Reassembler().feed(packet)
        } catch (_: Exception) {
            null
        }
        if (frame == null) return
        last = frame.cmd
        noteRequest(frame.payload)
        val body = when (last) {
            Commands.LOAD -> ByteArray(0)                       // accepted: only the active slot changes
            Commands.PUT -> putAnswer(frame.payload)
            Commands.MOVE, Commands.COPY -> copyAnswer(frame.payload, last == Commands.COPY)
            Commands.SETTINGS -> settingsState
            Commands.SETTINGS_PUT -> settingsAnswer(frame.payload)
            Commands.BLOCK -> blockAnswer(frame.payload) ?: answers[last]
            Commands.LIST -> listAnswer(answers[last])
            else -> answers[last]
        }
        queue = if (body == null) {
            Log.i(TAG, "no recording for command 0x${last.toString(16)}: NAK")
            ArrayDeque(Sysex.packets(Sysex.message(last), Sysex.FLAG_NAK))
        } else {
            ArrayDeque(Sysex.packets(Sysex.message(last, bent(last, body, frame.payload))))
        }
    }

    /** the edits the app asks for, remembered and shown by the next rig read */
    private fun noteRequest(request: ByteArray) {
        val b = ByteBuffer.wrap(request).order(ByteOrder.LITTLE_ENDIAN)
        when (last) {
            Commands.LOAD -> if (request.size >= 4) loadedIndex = b.getInt(0)
            Commands.EDIT -> if (request.size >= 12) {
                val op = b.getInt(0); val a = b.getInt(4); val b2 = b.getInt(8)
                val c = if (request.size >= 16) b.getInt(12) else 0
                when (op) {
                    Commands.EDIT_ON -> blockOn[a] = b2 != 0
                    Commands.EDIT_MOVE -> moveCell(a, b2)
                    Commands.EDIT_MODE -> {
                        routeMode = a
                        // the mode links rows 1 and 2 again (route_set_mode), the third row follows the mode
                        inKind[1] = RIN_LINK; inRow[1] = 0; inCol[1] = 0
                        outKind[0] = ROUT_LINK; outKind[1] = ROUT_LINK
                        outRow[0] = 0; outCol[0] = 0; outRow[1] = 0; outCol[1] = 0
                    }
                    Commands.EDIT_ROUTE -> {
                        routeMode = a
                        routeSplit = b2
                        routeMerge = c
                    }
                    Commands.EDIT_ROW3 -> {
                        // off only while the third row is empty, as the pedal says ("Row 3 still has blocks")
                        row3Refused = a == 0 && cellOf.values.any { it >= 12 }
                        if (!row3Refused) setRow3(a != 0)
                    }
                    Commands.EDIT_INSERT -> {
                        val mode = if (routeMode >= 0) routeMode else 0
                        val split = if (routeSplit >= 0) routeSplit else 1
                        val merge = if (routeMerge >= 0) routeMerge else 4
                        val rows = if (inKind[2] != RIN_LINK) 3 else 2
                        val map = laneMap(mode, split, merge, rows)
                        val plan = Chain.insert(mode, split, merge, map,
                            cellOf.map { it.key to it.value }, a, b2, c, rows * 6)
                        lastInsert = if (plan.kind == Chain.INSERT_OK) {
                            plan.cells.forEach { (s, cell) -> cellOf[s] = cell }
                            0
                        } else -1
                    }
                    Commands.EDIT_ROW_IN -> if (a in 0..2) {
                        if (a == 2 && b2 == RIN_LINK && cellOf.values.any { it >= 12 }) {
                            row3Refused = true                 // the third row still has blocks
                        } else {
                            row3Refused = false
                            val at = c and 0xFF
                            val col = (c ushr 8) and 0xFF
                            inKind[a] = b2
                            inRow[a] = if (b2 == RIN_SPLIT) at else 0
                            inCol[a] = if (b2 == RIN_SPLIT) col else 0
                            if (a == 2 && b2 == RIN_LINK) setRow3(false)
                        }
                    }
                    Commands.EDIT_ROW_OUT -> if (a in 0..2) {
                        row3Refused = false
                        val at = c and 0xFF
                        val col = (c ushr 8) and 0xFF
                        outKind[a] = b2
                        outRow[a] = if (b2 == ROUT_MERGE) at else 0
                        outCol[a] = if (b2 == ROUT_MERGE) col else 0
                    }
                    Commands.EDIT_JOINT -> if (a in 6..11) joint3[a - 6] = b2
                    Commands.EDIT_SCENE, Commands.EDIT_SCENE_PICK -> sceneIndex = a
                    Commands.EDIT_NAME -> if (request.size > 20) {
                        val n = request[20].toInt() and 0xFF
                        if (21 + n <= request.size) {
                            pendingName = String(request, 21, n, Charsets.ISO_8859_1)
                        }
                    }
                    Commands.EDIT_SAVE -> saveAnswer(a)
                    in 0..10, 16, 17, 18, 19, 20, 21 -> dirty = true
                    else -> {}
                }
            }
            else -> {}
        }
    }

    /** a block dragged onto another: they trade cells, which is what the grid then draws */
    private fun moveCell(slot: Int, target: Int) {
        val old = cellOf[slot] ?: return
        if (old == target) return
        val other = cellOf.entries.firstOrNull { it.value == target && it.key != slot }
        if (other != null) cellOf[other.key] = old
        cellOf[slot] = target
    }

    private fun saveAnswer(index: Int) {
        dirty = false
        if (index !in 0 until presetNames.size) return
        pendingName?.takeIf { it.isNotBlank() }?.let { presetNames[index] = it.take(PresetCodec.NAME_LEN).trimEnd() }
        pendingName = null
        bodies[index] = presetBody(index)
        loadedIndex = index
    }

    private fun putAnswer(request: ByteArray): ByteArray {
        if (request.size >= 12) {
            val b = ByteBuffer.wrap(request).order(ByteOrder.LITTLE_ENDIAN)
            val index = b.getInt(0)
            val n = b.getInt(4)
            if (n >= 0 && 8 + n <= request.size) {
                val data = request.copyOfRange(8, 8 + n)
                bodies[index] = data
                try {
                    val nm = PresetCodec.decode(data).name
                    presetNames.getOrNull(index)?.let { presetNames[index] = nm }
                } catch (_: Exception) {
                }
            }
        }
        return ByteArray(8)                                     // error 0
    }

    private fun copyAnswer(request: ByteArray, copy: Boolean): ByteArray {
        if (request.size >= 8) {
            val b = ByteBuffer.wrap(request).order(ByteOrder.LITTLE_ENDIAN)
            val src = b.getInt(0); val dst = b.getInt(4)
            if (src in 0 until presetNames.size && dst in 0 until presetNames.size) {
                presetNames[dst] = presetNames[src]
                bodies[dst] = bodies[src] ?: presetBody(src)
                if (!copy) {
                    presetNames[src] = ""
                    bodies.remove(src)
                }
            }
        }
        return ByteArray(12)                                    // error 0
    }

    /** the recorded body (or the one written in the demonstration) with the wanted index */
    private fun presetBody(index: Int): ByteArray {
        bodies[index]?.let { return it }
        val recorded = answers[Commands.GET] ?: return ByteArray(0)
        if (recorded.size < 12) return ByteArray(0)
        val n = ByteBuffer.wrap(recorded).order(ByteOrder.LITTLE_ENDIAN).getInt(8)
        if (n < 0 || 12 + n > recorded.size) return ByteArray(0)
        val data = recorded.copyOfRange(12, 12 + n).copyOf()
        val name = presetNames.getOrNull(index)?.takeIf { it.isNotBlank() }
        if (name != null) {
            try {
                val preset = PresetCodec.decode(data)
                preset.name = name
                return preset.encode()
            } catch (_: Exception) {
            }
        }
        return data
    }

    /** the recorded control tables describe every block of the preset: answer with those knobs */
    private fun blockAnswer(request: ByteArray): ByteArray? {
        if (request.size < 4) return null
        val slot = ByteBuffer.wrap(request).order(ByteOrder.LITTLE_ENDIAN).getInt(0)
        val block = blocks[slot] ?: return null
        val out = ByteArrayOutputStream()
        out.write(le32(slot))
        out.write(le32(0))                                      // error
        out.write(block.params.size)
        for (p in block.params) {
            val value = blockOn[slot]?.let { if (it) middle(p.min, p.max, p.step) else p.min } ?: middle(p.min, p.max, p.step)
            out.write(p.knob and 0xFF)
            out.write(0)                                        // flags: not synced, not per scene
            out.write(f32(p.min)); out.write(f32(p.max)); out.write(f32(p.step))
            out.write(f32(value)); out.write(f32(value))
            out.write(text(p.name)); out.write(text(""))
            out.write(0)                                        // no options
        }
        return out.toByteArray()
    }

    /** a knob turned in the demonstration answers with the same knob and the value the app sent */
    private fun editAnswer(request: ByteArray): ByteArray? {
        if (request.size < 20) return null
        val b = ByteBuffer.wrap(request).order(ByteOrder.LITTLE_ENDIAN)
        if (b.getInt(0) == Commands.EDIT_INSERT) {
            // -1 = no room, or nothing to change (the pedal's route_insert)
            return ByteBuffer.allocate(12).order(ByteOrder.LITTLE_ENDIAN)
                .putInt(0).putInt(lastInsert).putInt(7).array()
        }
        if (b.getInt(0) == Commands.EDIT_ROW3 || b.getInt(0) == Commands.EDIT_ROW_IN ||
            b.getInt(0) == Commands.EDIT_ROW_OUT) {
            // the pedal's routing edits: 1 when it changed, 0 when it refused (the third row still has blocks, a loop)
            return ByteBuffer.allocate(12).order(ByteOrder.LITTLE_ENDIAN)
                .putInt(0).putInt(if (row3Refused) 0 else 1).putInt(7).array()
        }
        if (b.getInt(0) != Commands.EDIT_PARAM) return null
        val slot = b.getInt(4)
        val k = b.getInt(8)
        val value = b.getFloat(16)
        val block = blocks[slot] ?: return null
        val p = block.params.getOrNull(k) ?: return null
        val out = ByteArrayOutputStream()
        out.write(le32(0))                                      // generation echo
        out.write(le32(0))                                      // result: accepted
        out.write(le32(7))                                      // generation
        out.write(p.knob and 0xFF)
        out.write(0)
        out.write(f32(p.min)); out.write(f32(p.max)); out.write(f32(p.step))
        out.write(f32(value)); out.write(f32(value))
        out.write(text(p.name)); out.write(text(""))
        out.write(0)
        return out.toByteArray()
    }

    /** the third row on/off with the defaults of src/model/route.c route_third; off keeps nothing of it */
    private fun setRow3(on: Boolean) {
        if (on) {
            inKind[2] = RIN_SPLIT
            inRow[2] = 0
            inCol[2] = 0
            // beside the others: serial/parallel mix it in at the end, dual sends it to both outputs (resolved below)
            outKind[2] = BESIDE
            outRow[2] = 0
            outCol[2] = 0
            joint3[0] = 50; joint3[1] = 100; joint3[2] = 100
            joint3[3] = 50; joint3[4] = 50; joint3[5] = 50
        } else {
            inKind[2] = RIN_LINK; inRow[2] = 0; inCol[2] = 0
            outKind[2] = ROUT_LINK; outRow[2] = 0; outCol[2] = 0
            joint3.fill(0)
        }
    }

    private data class LaneEnds(val src: Int, val srow: Int, val scol: Int, val dst: Int, val drow: Int, val dcol: Int)

    private fun physical(kind: Int): Int = when (kind) {
        RIN_IN -> E_IN
        RIN_RTN -> E_RTN
        RIN_AUX -> E_AUX
        else -> -1
    }

    private fun effOutKind(row: Int, mode: Int): Int =
        if (row == 2 && outKind[2] == BESIDE) if (mode == Chain.DUAL) ROUT_LINK else ROUT_MERGE else outKind[row]

    private fun effOutRow(row: Int, mode: Int): Int =
        if (row == 2 && outKind[2] == BESIDE && mode != Chain.DUAL) if (mode == Chain.SERIAL) 1 else 0 else outRow[row]

    private fun effOutCol(row: Int, mode: Int): Int =
        if (row == 2 && outKind[2] == BESIDE && mode != Chain.DUAL) Chain.COLS else outCol[row]

    private fun panOf(mode: Int, row: Int): Int {
        if (mode == Chain.DUAL && row < 2 && outKind[0] != ROUT_SND && outKind[1] != ROUT_SND)
            return if (row == 1) 100 else 0
        return 50
    }

    /** the lane of each of the 18 cells, as the grid and EDIT_INSERT read it */
    private fun laneMap(mode: Int, split: Int, merge: Int, rows: Int): List<Int> = (0 until 18).map { cell ->
        when {
            cell < 12 -> Chain.laneOf(mode, split, merge, null, cell)
            rows == 3 -> 3
            else -> -1
        }
    }

    /** src/model/route.c route_ends: what each row really is, the mode's links resolved */
    private fun endsOf(mode: Int, split: Int, merge: Int): List<LaneEnds> {
        val e = MutableList(3) { LaneEnds(E_OFF, 0, 0, E_NEXT, 0, 0) }
        val p1 = physical(inKind[1])
        e[1] = when {
            p1 >= 0 -> e[1].copy(src = p1)
            inKind[1] != RIN_LINK -> return emptyList()
            mode == Chain.SERIAL -> e[1].copy(src = E_PREV)
            else -> e[1].copy(src = E_SPLIT, scol = split)
        }
        e[1] = when {
            outKind[1] == ROUT_SND -> e[1].copy(dst = E_SND)
            outKind[1] == ROUT_OUT || (outKind[1] == ROUT_LINK && mode != Chain.PARALLEL) ->
                e[1].copy(dst = E_OUT)
            outKind[1] == ROUT_LINK -> e[1].copy(dst = E_MERGE, dcol = merge)
            else -> return emptyList()
        }
        val p0 = physical(inKind[0])
        if (p0 < 0 && inKind[0] != RIN_LINK) return emptyList()
        e[0] = e[0].copy(src = if (p0 < 0) E_IN else p0)
        e[0] = e[0].copy(dst = when {
            e[1].src == E_PREV -> E_NEXT
            outKind[0] == ROUT_SND -> E_SND
            outKind[0] == ROUT_OUT || outKind[0] == ROUT_LINK -> E_OUT
            else -> return emptyList()
        })
        if (inKind[2] == RIN_LINK) return e
        val p2 = physical(inKind[2])
        e[2] = if (p2 >= 0) e[2].copy(src = p2)
               else e[2].copy(src = E_SPLIT, srow = inRow[2], scol = inCol[2])
        e[2] = when (effOutKind(2, mode)) {
            ROUT_SND -> e[2].copy(dst = E_SND)
            ROUT_OUT, ROUT_LINK -> e[2].copy(dst = E_OUT)
            ROUT_MERGE -> e[2].copy(dst = E_MERGE, drow = effOutRow(2, mode), dcol = effOutCol(2, mode))
            else -> return emptyList()
        }
        return e
    }

    /** the protocol 18 block of the rig reply (wv_rig_msgs.c): rows, the ends of the three rows, joint3, the cells' lanes */
    private fun lanesRecord(mode: Int, split: Int, merge: Int): ByteArray {
        val ends = endsOf(mode, split, merge)
        val rows = if (inKind[2] != RIN_LINK) 3 else 2
        val holds = inKind[0] == RIN_LINK && inKind[1] == RIN_LINK &&
            outKind[0] == ROUT_LINK && outKind[1] == ROUT_LINK
        val out = ByteArrayOutputStream()
        out.write(1)                                            // the lanes block
        out.write(rows)
        out.write(if (holds) 1 else 0)                          // rows 1 and 2 follow the mode
        for (row in 0..2) {
            val e = ends.getOrElse(row) { LaneEnds(E_OFF, 0, 0, E_NEXT, 0, 0) }
            out.write(inKind[row]); out.write(inRow[row]); out.write(inCol[row]); out.write(100)
            out.write(effOutKind(row, mode)); out.write(effOutRow(row, mode)); out.write(effOutCol(row, mode))
            out.write(100)
            out.write(panOf(mode, row))
            out.write(e.src); out.write(e.srow); out.write(e.scol)
            out.write(e.dst); out.write(e.drow); out.write(e.dcol)
            out.write(0)                                        // the mode's levels: not live
        }
        joint3.forEach { out.write(it and 0xFF) }
        val map = laneMap(mode, split, merge, rows)
        for (cell in 0 until 18) out.write(map[cell] and 0xFF)
        return out.toByteArray()
    }

    private fun bent(cmd: Int, body: ByteArray, request: ByteArray): ByteArray = when (cmd) {
        Commands.RIG -> rigAnswer(body)
        Commands.GET -> presetAnswer(body, request)
        Commands.EDIT -> editAnswer(request) ?: body
        Commands.BLOCK, Commands.DRUM_GET, Commands.DESCRIBE -> withIndex(body, request)
        else -> body
    }

    /** the GET answer: the recorded body (or the one written), with the slot and name of the index */
    private fun presetAnswer(body: ByteArray, request: ByteArray): ByteArray {
        if (request.size < 4 || body.size < 12) return body
        val index = ByteBuffer.wrap(request).order(ByteOrder.LITTLE_ENDIAN).getInt(0)
        val origin = ByteBuffer.wrap(body).order(ByteOrder.LITTLE_ENDIAN).getInt(4)
        val data = presetBody(index)
        if (data.isEmpty()) return withIndex(body, request)
        val rebuilt = ByteArray(12 + data.size)
        ByteBuffer.wrap(rebuilt).order(ByteOrder.LITTLE_ENDIAN)
            .putInt(index).putInt(origin).putInt(data.size)
        data.copyInto(rebuilt, 12)
        return rebuilt
    }

    /** the rig of the demonstration: the recorded chain, with the slot and name of the loaded preset */
    private fun rigAnswer(body: ByteArray): ByteArray {
        if (body.size < 26) return body
        var out = body.copyOf()
        if (routeMode >= 0 && out.size > 14) out[14] = routeMode.toByte()
        if (routeSplit >= 0 && out.size > 15) out[15] = routeSplit.toByte()
        if (routeMerge >= 0 && out.size > 16) out[16] = routeMerge.toByte()
        if (out.size > 10) out[10] = if (dirty) 1 else 0        // dirty flag
        if (sceneIndex >= 0 && out.size > 23) out[23] = sceneIndex.toByte()
        patchBlocks(out)
        // protocol 18: the lanes after everything an older reader sees (wv_rig_msgs.c), with what the grid shows
        if (out.size > 16) out += lanesRecord(
            out[14].toInt() and 0xFF, out[15].toInt() and 0xFF, out[16].toInt() and 0xFF,
        )
        if (loadedIndex < 0) return out
        ByteBuffer.wrap(out).order(ByteOrder.LITTLE_ENDIAN).putShort(8, loadedIndex.toShort())
        val name = presetNames.getOrNull(loadedIndex)?.takeIf { it.isNotBlank() } ?: return out
        val len = out[25].toInt() and 0xFF
        if (26 + len > out.size) return out
        val prefix = out.copyOfRange(0, 25)
        val tail = out.copyOfRange(26 + len, out.size)
        val all = name.toByteArray(Charsets.ISO_8859_1)
        val bytes = all.copyOf(minOf(255, all.size))
        val rebuilt = ByteArray(26 + bytes.size + tail.size)
        prefix.copyInto(rebuilt)
        rebuilt[25] = bytes.size.toByte()
        bytes.copyInto(rebuilt, 26)
        tail.copyInto(rebuilt, 26 + bytes.size)
        return rebuilt
    }

    /** write the on/off switches turned in the demonstration into the rig's block list */
    private fun patchBlocks(out: ByteArray) {
        if (out.size < 30) return
        var at = 25
        fun skipText(): Boolean {
            if (at >= out.size) return false
            val n = out[at].toInt() and 0xFF
            if (at + 1 + n > out.size) return false
            at += 1 + n
            return true
        }
        if (!skipText()) return                                // preset name
        repeat(4) { if (!skipText()) return }                  // scene names
        if (at + 1 > out.size) return
        at += 1 + (out[at].toInt() and 0xFF)                   // order
        if (at >= out.size) return
        val count = out[at].toInt() and 0xFF; at++
        repeat(count) {
            if (at + 12 > out.size) return
            val slot = out[at].toInt() and 0xFF
            blockOn[slot]?.let { out[at + 1] = if (it) 1 else 0 }
            cellOf[slot]?.let { out[at + 9] = it.toByte() }
            at += 12
            if (!skipText()) return                            // block name
            if (!skipText()) return                            // block type
        }
    }

    /** the list of presets, with the current slot and the names written in the demonstration */
    private fun listAnswer(recorded: ByteArray?): ByteArray? {
        if (recorded == null || recorded.size < 4) return recorded
        val out = recorded.copyOf()
        for (i in 0 until minOf(presetNames.size, (out.size - 4) / 19)) {
            val at = 4 + 19 * i + 2
            val name = presetNames[i].toByteArray(Charsets.ISO_8859_1)
            java.util.Arrays.fill(out, at, at + 17, 0)         // the recording has 17 bytes per name
            name.copyOf(minOf(17, name.size)).copyInto(out, at)
        }
        if (loadedIndex in 0 until 240) {
            ByteBuffer.wrap(out).order(ByteOrder.LITTLE_ENDIAN).putShort(2, loadedIndex.toShort())
        }
        return out
    }

    /** the GLOBAL screen's changes: written into the current settings and answered like the pedal */
    private fun settingsAnswer(request: ByteArray): ByteArray? {
        val state = settingsState?.copyOf() ?: answers[Commands.SETTINGS]?.copyOf() ?: return null
        applySettings(state, request)
        settingsState = state
        val out = ByteArray(8 + state.size)          // error 0, bad setting 0, then the settings
        state.copyInto(out, 8)
        return out
    }

    private fun applySettings(dst: ByteArray, request: ByteArray) {
        if (request.size < 4 || dst.isEmpty()) return
        val b = ByteBuffer.wrap(request).order(ByteOrder.LITTLE_ENDIAN)
        val pairs = b.getInt(0)
        val count = dst[0].toInt() and 0xFF
        for (i in 0 until pairs) {
            val at = 4 + 8 * i
            if (at + 8 > request.size) return
            val id = b.getInt(at)
            val value = b.getFloat(at + 4)
            for (k in 0 until count) {
                val base = 4 + 20 * k
                if (base + 4 > dst.size) break
                if ((dst[base].toInt() and 0xFF) == id) {
                    ByteBuffer.wrap(dst).order(ByteOrder.LITTLE_ENDIAN).putFloat(base + 4, value)
                }
            }
        }
    }

    private fun withIndex(body: ByteArray, request: ByteArray): ByteArray {
        if (request.size < 4 || body.size < 4) return body
        val index = ByteBuffer.wrap(request).order(ByteOrder.LITTLE_ENDIAN).getInt(0)
        return body.copyOf().also {
            ByteBuffer.wrap(it).order(ByteOrder.LITTLE_ENDIAN).putInt(0, index)
        }
    }

    override fun receive(timeoutMs: Long): ByteArray? =
        if (timeoutMs == 0L) null else queue.removeFirstOrNull()

    override fun close() {}

    private companion object {
        const val TAG = "waveod-demo"

        // src/fw/preset_format.h: a row's stored source and destination (0 = what the mode says)
        const val RIN_LINK = 0
        const val RIN_IN = 1
        const val RIN_RTN = 2
        const val RIN_AUX = 3
        const val RIN_SPLIT = 4
        const val ROUT_LINK = 0
        const val ROUT_OUT = 1
        const val ROUT_SND = 2
        const val ROUT_MERGE = 3
        const val BESIDE = -2                                  // the third row beside the others (not stored)

        // src/model/route.h: what the ends resolve to (enum route_end_src / route_end_dst)
        const val E_OFF = 0
        const val E_PREV = 1
        const val E_IN = 2
        const val E_RTN = 3
        const val E_AUX = 4
        const val E_SPLIT = 5
        const val E_NEXT = 0
        const val E_OUT = 1
        const val E_SND = 2
        const val E_MERGE = 3

        fun le32(v: Int): ByteArray = ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putInt(v).array()

        fun f32(v: Float): ByteArray = ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putFloat(v).array()

        fun text(s: String): ByteArray {
            val b = s.toByteArray(Charsets.ISO_8859_1).copyOf(minOf(255, s.length))
            return byteArrayOf(b.size.toByte()) + b
        }

        fun middle(min: Float, max: Float, step: Float): Float {
            val mid = min + (max - min) / 2f
            if (step <= 0f) return mid
            val snapped = min + round((mid - min) / step) * step
            return snapped.coerceIn(min, max)
        }
    }
}

/** where the app keeps the demonstration choice: a preference, so the next start keeps it */
object DemoMode {
    private const val PREFS = "waveod"
    private const val KEY = "demo"

    fun enabled(context: Context): Boolean =
        context.getSharedPreferences(PREFS, Context.MODE_PRIVATE).getBoolean(KEY, false)

    fun set(context: Context, on: Boolean) {
        context.getSharedPreferences(PREFS, Context.MODE_PRIVATE).edit().putBoolean(KEY, on).apply()
    }
}
