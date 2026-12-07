package com.pedrocamargo.waveod.core.audio

import com.pedrocamargo.waveod.core.protocol.Pedal
import com.pedrocamargo.waveod.core.protocol.PresetCodec
import java.io.File
import kotlin.math.abs
import kotlin.math.ceil
import kotlin.math.log10
import kotlin.math.max
import kotlin.math.min
import kotlin.math.pow
import kotlin.math.round
import kotlin.math.tan
import kotlinx.serialization.json.Json
import kotlinx.serialization.json.JsonArray
import kotlinx.serialization.json.JsonObject
import kotlinx.serialization.json.JsonPrimitive
import kotlinx.serialization.json.buildJsonObject
import kotlinx.serialization.json.jsonArray
import kotlinx.serialization.json.jsonObject
import kotlinx.serialization.json.jsonPrimitive
import kotlinx.serialization.json.long
import kotlinx.serialization.json.put

/**
 * Preset volume levelling (studio/waveod_studio/level.py): ITU-R BS.1770 loudness of the chain's USB recording
 * 3 / 4, the re-amp loop driving each preset, and the volume written so they all reach the same loudness.
 */
object Level {
    const val RATE = 44100
    const val REC_CHANNELS = 6
    val TAP = intArrayOf(2, 3)             // recording 3 / 4 (from 0)
    const val BLOCK = 1024
    const val SUB = RATE / 10              // the meter's 100 ms step
    const val GATE_BLOCK = 4               // BS.1770: 400 ms
    const val ABS_GATE = -70.0
    const val REL_GATE = -10.0
    const val MOMENTARY = 4
    const val SHORT = 30
    const val SILENT = -60.0
    const val QUIET = -55.0
    const val QUIET_TIMEOUT = 8.0
    const val LOAD_WAIT = 0.3
    const val SETTLE = 1.5
    const val MIN_SECONDS = 3.0
    const val UNITY = 50
    const val VOL_MAX = 100

    class LevelError(message: String) : RuntimeException(message)

    data class ReampInfo(val frames: Int, val start: Int, val end: Int)
    interface ReampSource {
        fun info(): ReampInfo
        fun play(on: Boolean)
        fun seek(pos: Int)
    }

    data class Plan(val loop: Double, val window: Double, val total: Double)
    data class Row(val index: Int, val label: String, val name: String, val volume: Int, val lufs: Double?, val peak: Double?)
    data class Result(val rows: List<Row>, val loop: Double, val window: Double, val cancelled: Boolean)

    enum class Kind { SHELF, HP }

    data class Biquad(val b: DoubleArray, val a: DoubleArray)

    fun kweight(fs: Int): List<Biquad> {
        var f0 = 1681.974450955533
        var g = 3.999843853973347
        var q = 0.7071752369554196
        var k = tan(Math.PI * f0 / fs)
        var vh = 10.0.pow(g / 20)
        var vb = vh.pow(0.4996667741545416)
        var a0 = 1 + k / q + k * k
        val shelf = Biquad(
            doubleArrayOf((vh + vb * k / q + k * k) / a0, 2 * (k * k - vh) / a0, (vh - vb * k / q + k * k) / a0),
            doubleArrayOf(1.0, 2 * (k * k - 1) / a0, (1 - k / q + k * k) / a0),
        )
        f0 = 38.13547087602444; q = 0.5003270373238773
        k = tan(Math.PI * f0 / fs)
        a0 = 1 + k / q + k * k
        val hp = Biquad(
            doubleArrayOf(1.0, -2.0, 1.0),
            doubleArrayOf(1.0, 2 * (k * k - 1) / a0, (1 - k / q + k * k) / a0),
        )
        return listOf(shelf, hp)
    }

    fun lufs(power: Double): Double? = if (power > 0) -0.691 + 10 * log10(power) else null

    /** gated loudness (BS.1770) of 100 ms powers: 400 ms blocks overlapping by 75 % */
    fun integrated(subs: List<Double>): Double? {
        if (subs.size < GATE_BLOCK) return null
        val blocks = (0..subs.size - GATE_BLOCK).map { i -> subs.subList(i, i + GATE_BLOCK).sum() / GATE_BLOCK }
        val loud = blocks.filter { it > 0 && (lufs(it) ?: -999.0) > ABS_GATE }
        if (loud.isEmpty()) return null
        val rel = (lufs(loud.sum() / loud.size) ?: return null) + REL_GATE
        val kept = loud.filter { (lufs(it) ?: -999.0) > rel }
        if (kept.isEmpty()) return null
        return lufs(kept.sum() / kept.size)
    }

    /** the K-weighted power of a stereo pair, one value per 100 ms, and the sample peak */
    class KMeter(val fs: Int = RATE) {
        private val filters = kweight(fs)
        private val shelf = filters[0]
        private val hp = filters[1]
        private val z = arrayOf(DoubleArray(4), DoubleArray(4))
        private var acc = 0.0
        private var n = 0
        val subs = ArrayList<Double>()
        var total = 0
        var peak = 0.0

        private fun filter(x: FloatArray, at: Int, count: Int, zz: DoubleArray): DoubleArray {
            val out = DoubleArray(count)
            val (b, a) = shelf
            val (c, d) = hp
            var s1 = zz[0]; var s2 = zz[1]; var t1 = zz[2]; var t2 = zz[3]
            for (i in 0 until count) {
                val v = x[at + i].toDouble()
                val y = b[0] * v + s1
                s1 = b[1] * v - a[1] * y + s2
                s2 = b[2] * v - a[2] * y
                val w = c[0] * y + t1
                t1 = c[1] * y - d[1] * w + t2
                t2 = c[2] * y - d[2] * w
                out[i] = w * w
            }
            zz[0] = s1; zz[1] = s2; zz[2] = t1; zz[3] = t2
            return out
        }

        @Synchronized
        fun feed(left: FloatArray, right: FloatArray) {
            val count = min(left.size, right.size)
            if (count <= 0) return
            var pk = 0.0
            for (i in 0 until count) {
                pk = max(pk, max(abs(left[i].toDouble()), abs(right[i].toDouble())))
            }
            peak = max(peak, pk)
            val l = filter(left, 0, count, z[0])
            val r = filter(right, 0, count, z[1])
            var i = 0
            while (i < count) {
                val k = min(count - i, SUB - n)
                var sum = 0.0
                for (j in i until i + k) sum += l[j] + r[j]
                acc += sum
                n += k
                i += k
                if (n == SUB) {
                    subs += acc / SUB
                    total++
                    acc = 0.0
                    n = 0
                }
            }
        }
    }

    /** what a capture keeps for the live meter and the measurement windows (level.Capture without the audio I/O) */
    class MeterCapture(val meter: KMeter = KMeter()) {
        var mark: Int? = null
        private var wpeak = 0.0

        @Synchronized
        fun feed(left: FloatArray, right: FloatArray) {
            val count = min(left.size, right.size)
            if (count <= 0) return
            var pk = 0.0
            for (i in 0 until count) pk = max(pk, max(abs(left[i].toDouble()), abs(right[i].toDouble())))
            meter.feed(left, right)
            if (mark != null) wpeak = max(wpeak, pk)
            else if (meter.subs.size > 4 * SHORT) meter.subs.subList(0, meter.subs.size - SHORT).clear()
        }

        @Synchronized
        fun begin() {
            mark = meter.total
            wpeak = 0.0
        }

        @Synchronized
        fun end(): Pair<Double?, Double?> {
            val m = mark
            val n = if (m != null) meter.total - m else 0
            val subs = if (n > 0) meter.subs.takeLast(n) else emptyList()
            val peak = wpeak
            mark = null
            return integrated(subs) to (if (peak > 0) 20 * log10(peak) else null)
        }

        @Synchronized
        fun counted(): Int = mark?.let { meter.total - it } ?: 0

        @Synchronized
        fun momentary(): Double? {
            val subs = meter.subs
            return if (subs.size >= MOMENTARY) lufs(subs.takeLast(MOMENTARY).sum() / MOMENTARY) else null
        }

        @Synchronized
        fun shortTerm(): Double? {
            val subs = meter.subs
            return if (subs.size >= SHORT) lufs(subs.takeLast(SHORT).sum() / SHORT) else null
        }

        @Synchronized
        fun peakDb(): Double? = if (meter.peak > 0) 20 * log10(meter.peak) else null

        /** until the momentary loudness, over 100 ms steps after the call, falls under level (or the timeout) */
        fun waitQuiet(level: Double = QUIET, timeout: Double = QUIET_TIMEOUT, sleep: (Double) -> Unit = { Thread.sleep((it * 1000).toLong()) }): Boolean {
            val start = meter.total
            var waited = 0.0
            while (waited < timeout) {
                sleep(0.1)
                waited += 0.1
                val fresh = meter.total - start
                val m = momentary()
                if (fresh >= MOMENTARY + 1 && (m == null || m < level)) return true
            }
            return false
        }

        fun waitWindow(
            subs: Int, timeout: Double, cancel: () -> Boolean = { false },
            sleep: (Double) -> Unit = { Thread.sleep((it * 1000).toLong()) },
        ): Boolean {
            var waited = 0.0
            while (counted() < subs) {
                if (cancel()) return false
                if (waited > timeout) throw LevelError("py.level_stalled")
                sleep(0.05)
                waited += 0.05
            }
            return true
        }
    }

    fun planSeconds(info: ReampInfo, count: Int): Plan {
        val loop = max(1, info.end - info.start).toDouble() / RATE
        val loops = max(1.0, ceil(MIN_SECONDS / loop - 1e-9))
        val window = loops * loop
        return Plan(round(loop * 100) / 100, round(window * 100) / 100,
            round(count * (window + SETTLE + LOAD_WAIT + 1.0) * 10) / 10)
    }

    /** each preset loaded and played with the loop, its loudness measured; the active one loaded again after */
    fun measure(
        pedal: Pedal, player: ReampSource, cap: MeterCapture, indices: List<Int>,
        progress: ((Int, Int, String) -> Unit)? = null, cancel: (() -> Boolean)? = null,
        sleep: (Double) -> Unit = { Thread.sleep((it * 1000).toLong()) }, discard: Boolean = false,
    ): Result {
        val info = pedal.info()
        if (info.modified && !discard) throw LevelError("py.level_modified")
        val pinfo = player.info()
        if (pinfo.frames <= 0) throw LevelError("py.level_no_sound")
        val plan = planSeconds(pinfo, indices.size)
        val want = max(GATE_BLOCK, round(plan.window * 10).toInt())
        val active = info.active
        val rows = mutableListOf<Row>()
        var cancelled = false
        try {
            for ((n, idx) in indices.withIndex()) {
                if (cancel?.invoke() == true) { cancelled = true; break }
                val pr = PresetCodec.decode(pedal.get(idx).second)
                progress?.invoke(n, indices.size, "${PresetCodec.label(idx)} ${pr.name}")
                player.play(false)
                cap.waitQuiet(sleep = sleep)
                pedal.load(idx)
                sleep(LOAD_WAIT)
                player.seek(pinfo.start)
                player.play(true)
                sleep(SETTLE)
                cap.begin()
                if (!cap.waitWindow(want, plan.window * 3 + 5, cancel ?: { false }, sleep)) {
                    cap.end()
                    cancelled = true
                    break
                }
                val (loud, peak) = cap.end()
                rows += Row(idx, PresetCodec.label(idx), pr.name, pr.volume, loud?.let { round(it * 100) / 100 },
                    peak?.let { round(it * 10) / 10 })
            }
            if (progress != null && !cancelled) progress(indices.size, indices.size, "")
        } finally {
            player.play(false)
            try {
                cap.waitQuiet(timeout = 3.0, sleep = sleep)
                pedal.load(active)
            } finally {
                // the caller owns the capture's audio stream
            }
        }
        return Result(rows, plan.loop, plan.window, cancelled)
    }

    private fun guard(pedal: Pedal, indexes: List<Int>, discard: Boolean) {
        val info = pedal.info()
        if (info.modified && info.active in indexes && !discard) throw LevelError("py.level_unsaved_active")
    }

    /** changes [index, volume] written; the old volumes go to the undo file first */
    fun apply(pedal: Pedal, changes: List<Pair<Int, Int>>, undoPath: File, discard: Boolean = false): Int {
        guard(pedal, changes.map { it.first }, discard)
        data class Todo(val index: Int, val pr: PresetCodec, val old: Int, val new: Int, val name: String)
        val todo = mutableListOf<Todo>()
        for ((idx, vol0) in changes) {
            val vol = vol0.coerceIn(0, VOL_MAX)
            val pr = PresetCodec.decode(pedal.get(idx).second)
            if (pr.volume != vol) todo += Todo(idx, pr, pr.volume, vol, pr.name)
        }
        if (todo.isEmpty()) return 0
        val json = buildJsonObject {
            put("created", JsonPrimitive(java.time.LocalDateTime.now().withNano(0).toString()))
            put("entries", JsonArray(todo.map {
                buildJsonObject {
                    put("index", JsonPrimitive(it.index)); put("name", JsonPrimitive(it.name))
                    put("old", JsonPrimitive(it.old)); put("new", JsonPrimitive(it.new))
                }
            }))
        }
        undoPath.parentFile?.mkdirs()
        undoPath.writeText(json.toString())
        for (t in todo) {
            t.pr.volume = t.new
            pedal.put(t.index, t.pr.encode())
        }
        return todo.size
    }

    fun undoInfo(undoPath: File): JsonObject? = try {
        val d = Json.parseToJsonElement(undoPath.readText()).jsonObject
        buildJsonObject {
            put("created", JsonPrimitive(d["created"]!!.jsonPrimitive.content))
            put("count", JsonPrimitive((d["entries"] as JsonArray).size))
        }
    } catch (_: Exception) {
        null
    }

    fun undo(pedal: Pedal, undoPath: File, discard: Boolean = false): Pair<Int, Int> {
        val entries = try {
            (Json.parseToJsonElement(undoPath.readText()).jsonObject["entries"] as JsonArray).map { it.jsonObject }
        } catch (_: Exception) {
            throw LevelError("py.level_no_undo")
        }
        guard(pedal, entries.map { it["index"]!!.jsonPrimitive.long.toInt() }, discard)
        var restored = 0
        var skipped = 0
        for (e in entries) {
            val idx = e["index"]!!.jsonPrimitive.long.toInt()
            val pr = PresetCodec.decode(pedal.get(idx).second)
            if (pr.volume != e["new"]!!.jsonPrimitive.long.toInt() || pr.name != e["name"]!!.jsonPrimitive.content) {
                skipped++
                continue
            }
            pr.volume = e["old"]!!.jsonPrimitive.long.toInt()
            pedal.put(idx, pr.encode())
            restored++
        }
        undoPath.delete()
        return restored to skipped
    }
}
