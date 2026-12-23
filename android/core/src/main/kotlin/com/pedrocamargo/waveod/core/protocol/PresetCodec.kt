package com.pedrocamargo.waveod.core.protocol

import java.io.ByteArrayOutputStream
import java.nio.ByteBuffer
import java.nio.ByteOrder
import kotlinx.serialization.json.JsonArray
import kotlinx.serialization.json.JsonNull
import kotlinx.serialization.json.JsonObject
import kotlinx.serialization.json.JsonPrimitive
import kotlinx.serialization.json.buildJsonObject
import kotlinx.serialization.json.jsonArray
import kotlinx.serialization.json.jsonObject
import kotlinx.serialization.json.jsonPrimitive
import kotlinx.serialization.json.double
import kotlinx.serialization.json.int

/**
 * waveod's preset format (studio/waveod_studio/wvpreset.py): "WP", version, flags and chunks
 * {u8 tag, u16 length, bytes}; unknown chunks are kept exactly as they came.
 */
class PresetCodec(
    var version: Int = 1,
    var flags: Int = 0,
    val chunks: MutableList<Pair<Int, ByteArray>> = mutableListOf(),
) {
    companion object {
        const val NAME = 1
        const val STYLE = 2
        const val MAIN = 3
        const val SLOT = 4
        const val QK = 5
        const val EXP = 6
        const val CTRL = 7
        const val FS = 8
        const val ROUTE = 9
        const val SCENES = 10
        const val CONTROLS = 11
        const val MODS = 12
        const val SLOTS = 12
        const val KNOBS = 15
        const val NAME_LEN = 17
        const val STYLE_LEN = 10
        const val SCENE_COUNT = 4
        const val MOD_COUNT = 4
        const val MOD_STEPS = 16
        const val MOD_BYTES = 32

        fun decode(data: ByteArray): PresetCodec {
            if (data.size < 4 || data[0] != 'W'.code.toByte() || data[1] != 'P'.code.toByte() ||
                (data[2].toInt() and 0xFF) < 1) throw PedalError("not a waveod preset")
            val p = PresetCodec(data[2].toInt() and 0xFF, data[3].toInt() and 0xFF)
            var at = 4
            while (at + 3 <= data.size) {
                val tag = data[at].toInt() and 0xFF
                val n = (data[at + 1].toInt() and 0xFF) or ((data[at + 2].toInt() and 0xFF) shl 8)
                if (at + 3 + n > data.size) throw PedalError("preset chunk $tag is cut")
                p.chunks += tag to data.copyOfRange(at + 3, at + 3 + n)
                at += 3 + n
            }
            return p
        }

        fun label(index: Int): String = "%02d%s".format(index / 4 + 1, "ABCD"[index % 4])
    }

    data class Main(val volume: Int, val pan: Int, val bpm: Int, val fxLoop: Int, val expGroup: Int,
                    val count: Int, val order: List<Int>)
    data class Slot(val slot: Int, val on: Boolean, val menu: Int, val index: Int, val id: Long, val knobs: List<Float>)
    data class Scene(val name: String, val on: Map<Int, Boolean>)
    data class Scenes(val active: Int, val scenes: List<Scene>, val params: Int)

    fun chunk(tag: Int): ByteArray? = chunks.firstOrNull { it.first == tag }?.second

    fun setChunk(tag: Int, body: ByteArray) {
        val i = chunks.indexOfFirst { it.first == tag }
        if (i >= 0) chunks[i] = tag to body else chunks += tag to body
    }

    var name: String
        get() = (chunk(NAME) ?: ByteArray(0)).toString(Charsets.ISO_8859_1)
        set(value) = setChunk(NAME, value.toByteArray(Charsets.ISO_8859_1).take(NAME_LEN).toByteArray())

    /** the preset volume, 0..100 (50 = unity, 100 = +6 dB) */
    var volume: Int
        get() = ((chunk(MAIN)?.getOrNull(0)?.toInt() ?: 50) and 0xFF)
        set(value) {
            val b = chunk(MAIN) ?: return
            val c = b.copyOf()
            c[0] = value.coerceIn(0, 100).toByte()
            setChunk(MAIN, c)
        }

    var style: String
        get() = (chunk(STYLE) ?: ByteArray(0)).toString(Charsets.ISO_8859_1)
        set(value) = setChunk(STYLE, value.toByteArray(Charsets.ISO_8859_1).take(STYLE_LEN).toByteArray())

    fun main(): Main? {
        val b = chunk(MAIN) ?: return null
        if (b.size < 7 + SLOTS) return null
        val bb = ByteBuffer.wrap(b).order(ByteOrder.LITTLE_ENDIAN)
        val volume = bb.get(0).toInt() and 0xFF
        val pan = bb.get(1).toInt()
        val bpm = bb.getShort(2).toInt() and 0xFFFF
        val loop = bb.get(4).toInt() and 0xFF
        val grp = bb.get(5).toInt() and 0xFF
        val count = bb.get(6).toInt() and 0xFF
        val order = (0 until SLOTS).map { bb.get(7 + it).toInt() }.map { if (it > 127) it - 256 else it }
        return Main(volume, pan, bpm, loop, grp, count, order.take(count))
    }

    fun slots(): List<Slot> = chunks.mapNotNull { (tag, b) ->
        if (tag != SLOT || b.size < 10) return@mapNotNull null
        val bb = ByteBuffer.wrap(b).order(ByteOrder.LITTLE_ENDIAN)
        val slot = bb.get(0).toInt() and 0xFF
        val on = bb.get(1).toInt() != 0
        val menu = bb.get(2).toInt()
        val index = bb.getShort(3).toInt()
        val id = bb.getInt(5).toLong() and 0xFFFF_FFFFL
        val n = bb.get(9).toInt() and 0xFF
        val count = minOf(n, (b.size - 10) / 4)
        Slot(slot, on, menu, index, id, List(count) { bb.getFloat(10 + 4 * it) })
    }

    fun chain(): List<Slot> {
        val by = slots().associateBy { it.slot }
        return (main()?.order ?: emptyList()).mapNotNull { by[it] }
    }

    fun route(): Route {
        val b = chunk(ROUTE)
        if (b == null || b.size < 4 + SLOTS) return Route(0, 1, 4, List(SLOTS) { -1 })
        val mode = b[1].toInt() and 7
        val split = b[2].toInt() and 0xFF
        val merge = b[3].toInt() and 0xFF
        val cells = (0 until SLOTS).map { b[4 + it].toInt().let { v -> if (v > 127) v - 256 else v } }
        return Route(mode, split, merge, cells)
    }

    fun scenes(): Scenes {
        val used = slots().filter { it.menu >= 0 }.associate { it.slot to it.on }
        val plain = Scenes(0, List(SCENE_COUNT) { Scene("", LinkedHashMap(used)) }, 0)
        val b = chunk(SCENES) ?: return plain
        if (b.size < 2) return plain
        val active = b[0].toInt() and 0xFF
        val count = b[1].toInt() and 0xFF
        var at = 2
        val list = mutableListOf<Scene>()
        repeat(count) {
            if (at + 3 > b.size || at + 3 + (b[at + 2].toInt() and 0xFF) > b.size) return plain
            val mask = (b[at].toInt() and 0xFF) or ((b[at + 1].toInt() and 0xFF) shl 8)
            val n = b[at + 2].toInt() and 0xFF
            val nm = b.copyOfRange(at + 3, at + 3 + n).toString(Charsets.ISO_8859_1)
            val on = LinkedHashMap<Int, Boolean>()
            used.keys.forEach { s -> on[s] = (mask shr s) and 1 != 0 }
            list += Scene(nm, on)
            at += 3 + n
        }
        if (list.isEmpty()) return plain
        while (list.size < SCENE_COUNT) list += Scene("", LinkedHashMap(list[0].on))
        if (active < list.size) list[active] = Scene(list[active].name, LinkedHashMap(used))
        var params = 0
        if (at < b.size) {
            val nparams = b[at].toInt() and 0xFF
            for (i in 0 until nparams) {
                val atV = at + 3
                if (atV + 4 * count > b.size) break
                params++
                at += 2 + 4 * count
            }
        }
        return Scenes(if (active < SCENE_COUNT) active else 0, list.take(SCENE_COUNT), params)
    }


    private val modTypes = listOf("off", "lfo", "env", "seq", "adsr")
    private val modShapes = listOf("sine", "triangle", "square", "saw up", "saw down", "random", "smooth")
    private val modTrigs = listOf("hold", "latch", "shot", "pick")

    private fun pickByte(thresh: Int): Byte {
        val t = thresh.coerceIn(-60, 0)
        return (if (t < 0) t else 1).toByte()            // 0 means "written before PICK"; 0 dB is written +1
    }

    private fun modDefault(type: String): JsonObject {
        val adsr = type == "adsr"
        return buildJsonObject {
            put("type", JsonPrimitive(type)); put("shape", JsonPrimitive("sine")); put("sync", JsonPrimitive(0))
            put("rate", JsonPrimitive(1.0)); put("steps", JsonPrimitive(8)); put("phase", JsonPrimitive(0))
            put("glide", JsonPrimitive(0)); put("sens", JsonPrimitive(0))
            put("attack", JsonPrimitive(if (adsr) 50 else 10)); put("release", JsonPrimitive(if (adsr) 400 else 200))
            put("step", JsonArray(List(MOD_STEPS) { JsonPrimitive(it % 8 * 100 / 7) }))
            put("decay", JsonPrimitive(250)); put("hold", JsonPrimitive(0)); put("sustain", JsonPrimitive(60))
            put("trig", JsonPrimitive("hold")); put("curve", JsonArray(List(3) { JsonPrimitive(0) }))
            put("retrig", JsonPrimitive(0)); put("thresh", JsonPrimitive(-40))
        }
    }

    fun mods(): JsonArray {
        val out = MutableList<JsonObject>(MOD_COUNT) { modDefault("off") }
        val b = chunk(MODS) ?: return JsonArray(out)
        var at = 0
        while (at + MOD_BYTES <= b.size) {
            val bb = ByteBuffer.wrap(b).order(ByteOrder.LITTLE_ENDIAN)
            val i = b[at].toInt() and 0xFF; val typ = b[at + 1].toInt() and 0xFF
            val shape = b[at + 2].toInt() and 0xFF; val sync = b[at + 3].toInt() and 0xFF
            val rate = bb.getFloat(at + 4); val steps = b[at + 8].toInt() and 0xFF
            val phase = b[at + 9].toInt() and 0xFF; val glide = b[at + 10].toInt(); val sens = b[at + 11].toInt()
            val attack = (b[at + 12].toInt() and 0xFF) or ((b[at + 13].toInt() and 0xFF) shl 8)
            val release = (b[at + 14].toInt() and 0xFF) or ((b[at + 15].toInt() and 0xFF) shl 8)
            if (i < MOD_COUNT && typ < modTypes.size) {
                val m = modDefault(modTypes[typ]).toMutableMap()
                m["shape"] = JsonPrimitive(modShapes.getOrElse(shape) { "sine" })
                m["sync"] = JsonPrimitive(sync); m["rate"] = JsonPrimitive(rate.toDouble()); m["steps"] = JsonPrimitive(steps)
                m["phase"] = JsonPrimitive(phase); m["glide"] = JsonPrimitive(glide); m["sens"] = JsonPrimitive(sens)
                m["attack"] = JsonPrimitive(attack); m["release"] = JsonPrimitive(release)
                if (modTypes[typ] == "adsr") {
                    val decay = (b[at + 16].toInt() and 0xFF) or ((b[at + 17].toInt() and 0xFF) shl 8)
                    val hold = (b[at + 18].toInt() and 0xFF) or ((b[at + 19].toInt() and 0xFF) shl 8)
                    val sus = b[at + 20].toInt() and 0xFF
                    val trig = b[at + 21].toInt() and 0xFF
                    val ca = b[at + 22].toInt(); val cd = b[at + 23].toInt(); val cr = b[at + 24].toInt()
                    m["decay"] = JsonPrimitive(decay); m["hold"] = JsonPrimitive(hold); m["sustain"] = JsonPrimitive(minOf(sus, 100))
                    m["trig"] = JsonPrimitive(modTrigs.getOrElse(trig) { "hold" })
                    m["curve"] = JsonArray(listOf(ca, cd, cr).map { JsonPrimitive(maxOf(-100, minOf(100, it))) })
                    m["retrig"] = JsonPrimitive(if ((b[at + 25].toInt() and 0xFF) != 0) 1 else 0)
                    val thresh = b[at + 27].toInt()             // signed: 0 = written before PICK
                    if (thresh != 0) m["thresh"] = JsonPrimitive(thresh.coerceIn(-60, 0))
                } else {
                    m["step"] = JsonArray((0 until MOD_STEPS).map { JsonPrimitive(b[at + 16 + it].toInt() and 0xFF) })
                }
                out[i] = JsonObject(m)
            }
            at += MOD_BYTES
        }
        return JsonArray(out)
    }

    fun setMods(mods: JsonArray) {
        val out = java.io.ByteArrayOutputStream()
        for (i in 0 until minOf(mods.size, MOD_COUNT)) {
            val m = mods[i].jsonObject
            val type = (m["type"] as? JsonPrimitive)?.content ?: "off"
            if (type == "off") continue
            val typ = modTypes.indexOf(type).let { if (it < 0) 0 else it }
            val shape = modShapes.indexOf((m["shape"] as? JsonPrimitive)?.content ?: "sine").let { if (it < 0) 0 else it }
            val bb = ByteBuffer.allocate(16).order(ByteOrder.LITTLE_ENDIAN)
            bb.put(i.toByte()).put(typ.toByte()).put(shape.toByte()).put((m["sync"]?.jsonPrimitive?.int ?: 0).toByte())
            bb.putFloat((m["rate"]?.jsonPrimitive?.double ?: 1.0).toFloat())
            bb.put((m["steps"]?.jsonPrimitive?.int ?: 8).toByte()).put((m["phase"]?.jsonPrimitive?.int ?: 0).toByte())
            bb.put((m["glide"]?.jsonPrimitive?.int ?: 0).toByte()).put((m["sens"]?.jsonPrimitive?.int ?: 0).toByte())
            bb.putShort((m["attack"]?.jsonPrimitive?.int ?: 10).toShort()).putShort((m["release"]?.jsonPrimitive?.int ?: 200).toShort())
            out.write(bb.array())
            if (type == "adsr") {
                val ad = ByteBuffer.allocate(16).order(ByteOrder.LITTLE_ENDIAN)
                ad.putShort((m["decay"]?.jsonPrimitive?.int ?: 250).toShort()).putShort((m["hold"]?.jsonPrimitive?.int ?: 0).toShort())
                ad.put((m["sustain"]?.jsonPrimitive?.int ?: 60).toByte())
                ad.put(modTrigs.indexOf((m["trig"] as? JsonPrimitive)?.content ?: "hold").coerceAtLeast(0).toByte())
                val curve = (m["curve"]?.jsonArray ?: JsonArray(emptyList())).map { it.jsonPrimitive.int }
                ad.put((curve.getOrElse(0) { 0 }).toByte()).put((curve.getOrElse(1) { 0 }).toByte()).put((curve.getOrElse(2) { 0 }).toByte())
                ad.put((if ((m["retrig"]?.jsonPrimitive?.int ?: 0) != 0) 1 else 0).toByte())
                ad.put(0)                                // pad at +26
                ad.put(pickByte(m["thresh"]?.jsonPrimitive?.int ?: -40))   // +27
                ad.put(ByteArray(4))                     // +28..31 pad
                out.write(ad.array())
            } else {
                val steps = (m["step"]?.jsonArray ?: JsonArray(emptyList())).map { it.jsonPrimitive.int }
                out.write(ByteArray(MOD_STEPS) { (steps.getOrElse(it) { 0 }).toByte() })
            }
        }
        chunks.removeAll { it.first == MODS }
        if (out.size() > 0) chunks += MODS to out.toByteArray()
    }

    fun setControls(table: ControlsCodec.Table) { setChunk(CONTROLS, table.encode()) }

    fun modsCount(): Int {
        val b = chunk(MODS) ?: return 0
        var n = 0
        var at = 0
        while (at + MOD_BYTES <= b.size) {
            if ((b[at + 1].toInt() and 0xFF) != 0) n++
            at += MOD_BYTES
        }
        return n
    }

    fun encode(): ByteArray {
        val out = ByteArrayOutputStream()
        out.write('W'.code); out.write('P'.code); out.write(version); out.write(flags)
        for ((tag, body) in chunks) {
            out.write(tag)
            out.write(body.size and 0xFF); out.write((body.size ushr 8) and 0xFF)
            out.write(body)
        }
        return out.toByteArray()
    }

    // ---------------------------------------------------------------- the grid the pedal lays out on loading
    private val routeModes = listOf("série", "paralelo", "dual L/R")
    private val cols = 6
    private val cellsCount = 12
    private val pre = 0
    private val laneA = 1
    private val laneB = 2
    private val post = 3
    private val hidden = -1

    private fun routeCols(modeByte: Int): Int = minOf(12, 6 + ((modeByte ushr 3) and 7))

    private fun lane(mode: Int, split: Int, merge: Int, cell: Int, cols: Int): Int {
        if (cell < 0 || cell >= 3 * cols) return hidden
        if (mode == 0) return if (cell < 2 * cols) pre else hidden
        val row = cell / cols
        val col = cell % cols
        if (row >= 2) return hidden
        if (row == 1) {
            if (mode == 1 && (col < split || col >= merge)) return hidden
            return laneB
        }
        val end = if (mode == 2) cols else merge
        return if (col < split) pre else if (col < end) laneA else post
    }

    private fun path(mode: Int, split: Int, merge: Int, cols: Int): List<Int> {
        if (mode == 0) return (0 until 2 * cols).toList()
        val end = if (mode == 2) cols else merge
        val b0 = if (mode == 1) split else 0
        return (0 until end).toList() + (cols + b0 until cols + end).toList() + (end until cols).toList()
    }

    fun routeFit(mode0: Int, split0: Int, merge0: Int, cells0: List<Int>, order: List<Int>, cols: Int = 6): Route {
        fun default(): List<Int> {
            val c = MutableList(cells0.size) { -1 }
            order.forEachIndexed { pos, s -> c[s] = pos }
            return c
        }
        var mode = mode0; var split = split0; var merge = merge0
        if (mode > 2 || split >= cols || merge <= split || merge > cols) {
            return Route(0, 1, 4, default())
        }
        val cells = cells0.toMutableList()
        val valid = MutableList(cells.size) { false }
        val seen = mutableSetOf<Int>()
        var ok = true
        val chain = order.toSet()
        for (s in cells.indices) {
            if (s !in chain) { cells[s] = -1; continue }
            val c = cells[s]
            if (lane(mode, split, merge, c, cols) == hidden || !seen.add(c)) { ok = false; continue }
            valid[s] = true
        }
        val path = path(mode, split, merge, cols)
        if (ok) {
            val byCell = order.associateWith { cells[it] }
            if (path.mapNotNull { byCell.entries.firstOrNull { e -> e.value == it }?.key } == order) {
                return Route(mode, split, merge, cells)
            }
        }
        val laneCells = mapOf(pre to mutableListOf<Int>(), laneA to mutableListOf(), laneB to mutableListOf(), post to mutableListOf())
        for (c in path) laneCells[lane(mode, split, merge, c, cols)]!!.add(c)
        var prev = if (mode == 0 || split > 0) pre else laneA
        val lanes = mutableListOf<Int>()
        for (s in order) {
            var l = if (valid[s]) lane(mode, split, merge, cells[s], cols) else prev
            l = maxOf(l, prev)
            lanes += l
            prev = l
        }
        val used = mutableMapOf(pre to 0, laneA to 0, laneB to 0, post to 0)
        val out = cells.toMutableList()
        order.forEachIndexed { i, s ->
            val l = lanes[i]
            val pool = laneCells[l]!!
            if (used[l]!! >= pool.size) return Route(0, split, merge, default())
            out[s] = pool[used[l]!!]
            used[l] = used[l]!! + 1
        }
        return Route(mode, split, merge, out)
    }

    fun view(index: Int, origin: Int): JsonObject {
        val m = main()
        val chain = chain()
        val rb = chunk(ROUTE)
        val order = chain.map { it.slot }
        var cols = 6
        val route = if (rb != null && rb.size >= 4 + SLOTS && ((rb[1].toInt() and 0xFF) and 7) < routeModes.size) {
            val raw = rb[1].toInt() and 0xFF
            cols = routeCols(raw)
            val cells = (4 until 4 + SLOTS).map { rb[it].toInt().let { v -> if (v > 127) v - 256 else v } }
            routeFit(raw and 7, rb[2].toInt() and 0xFF, rb[3].toInt() and 0xFF, cells, order, cols)
        } else routeFit(0, 1, 4, List(SLOTS) { -1 }, order)
        val sc = scenes()
        return buildJsonObject {
            put("index", JsonPrimitive(index))
            put("origin", JsonPrimitive(origin))
            put("name", JsonPrimitive(name))
            put("style", JsonPrimitive(style.trim()))
            put("volume", m?.let { JsonPrimitive(it.volume) } ?: JsonNull)
            put("bpm", m?.let { JsonPrimitive(it.bpm) } ?: JsonNull)
            put("bytes", JsonPrimitive(encode().size))
            put("route", buildJsonObject {
                put("mode", JsonPrimitive(route.mode)); put("split", JsonPrimitive(route.split))
                put("merge", JsonPrimitive(route.merge)); put("cols", JsonPrimitive(cols))
            })
            put("blocks", JsonArray(chain.map { s ->
                buildJsonObject {
                    put("slot", JsonPrimitive(s.slot)); put("on", JsonPrimitive(s.on))
                    put("menu", JsonPrimitive(s.menu)); put("index", JsonPrimitive(s.index))
                    put("id", JsonPrimitive(s.id)); put("cell", JsonPrimitive(route.joints[s.slot]))
                }
            }))
            put("scenes", buildJsonObject {
                put("own", JsonPrimitive(chunk(SCENES) != null))
                put("active", JsonPrimitive(sc.active))
                put("names", JsonArray(sc.scenes.map { JsonPrimitive(it.name) }))
                put("on", JsonArray(sc.scenes.map { scene ->
                    JsonArray(scene.on.filterValues { it }.keys.map { JsonPrimitive(it) })
                }))
                put("params", JsonPrimitive(sc.params))
            })
            put("mods", JsonPrimitive(modsCount()))
            put("controls", JsonPrimitive(chunk(CONTROLS) != null))
        }
    }
}
