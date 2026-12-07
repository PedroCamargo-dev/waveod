package com.pedrocamargo.waveod.core.protocol

import java.io.ByteArrayOutputStream
import java.nio.ByteBuffer
import java.nio.ByteOrder
import kotlin.math.PI
import kotlin.math.abs
import kotlin.math.ceil
import kotlin.math.cos
import kotlin.math.log10
import kotlin.math.min
import kotlin.math.round
import kotlin.math.sin

/** User IRs: WAV conversion and the pedal's small IR file system (studio/waveod_studio/irs.py). */
object IrCodec {
    const val RATE = 44100
    const val SAMPLES = 1024
    const val DATA_SIZE = SAMPLES * 4
    const val SLOTS = 20
    const val NAME_MAX = 16
    const val FULL = 1 shl 23
    const val FACTORY_PEAK = 8287945
    const val FADE = 64
    const val FS_BASE = 0x753000
    const val FS_SIZE = 0x2D000
    const val FS_MAGIC = 0x5AFA
    const val CLONE_FS_BASE = 0x40A000
    const val CLONE_FS_SIZE = 0x36000
    const val CLONE_SLOTS = 20
    const val CLONE_DATA = 0x2000

    data class Wav(val rate: Int, val channels: Int, val bits: Int, val fmt: String, val frames: Int, val samples: List<Double>)
    data class Info(
        val rate: Int, val channels: Int, val bits: Int, val fmt: String, val frames: Int, val ms: Double,
        val peakDb: Double, val kept: Double, val resampled: Boolean, val cut: Boolean,
        val normalized: Boolean, val gainDb: Double, val clipped: Int,
    )
    data class Slot(val name: String, val data: ByteArray)

    fun readWav(data: ByteArray): Wav {
        if (data.size < 12 || ascii(data, 0, 4) != "RIFF" || ascii(data, 8, 4) != "WAVE")
            throw PedalError("not a WAV file (RIFF/WAVE)")
        var pos = 12
        var fmt: ByteArray? = null
        var raw: ByteArray? = null
        while (pos + 8 <= data.size) {
            val id = ascii(data, pos, 4)
            val size = u32(data, pos + 4)
            val body = data.copyOfRange(pos + 8, minOf(pos + 8 + size, data.size))
            if (id == "fmt ") fmt = body
            else if (id == "data") { raw = body; if (fmt != null) break }
            pos += 8 + size + (size and 1)
        }
        if (fmt == null || fmt.size < 16) throw PedalError("WAV without the fmt chunk")
        if (raw == null) throw PedalError("WAV without the data chunk")
        var tag = u16(fmt, 0)
        val ch = u16(fmt, 2)
        val rate = u32(fmt, 4)
        val alignField = u16(fmt, 12)
        val bits = u16(fmt, 14)
        if (tag == 0xFFFE && fmt.size >= 26) tag = u16(fmt, 24)
        if (tag !in intArrayOf(1, 3)) throw PedalError("WAV format ${tag.toString(16)} not supported (PCM and float only)")
        if (ch < 1 || rate < 8000) throw PedalError("invalid WAV header ($ch channels, $rate Hz)")
        val width = bits / 8
        if ((tag == 1 && width !in intArrayOf(1, 2, 3, 4)) || (tag == 3 && width !in intArrayOf(4, 8)))
            throw PedalError("$bits-bit ${if (tag == 1) "PCM" else "float"} not supported")
        val align = if (alignField != 0) alignField else width * ch
        val frames = raw.size / align
        val samples = DoubleArray(frames)
        for (k in 0 until frames) {
            val o = k * align
            val v = when {
                tag == 3 -> if (width == 4) ByteBuffer.wrap(raw).order(ByteOrder.LITTLE_ENDIAN).getFloat(o).toDouble()
                            else ByteBuffer.wrap(raw).order(ByteOrder.LITTLE_ENDIAN).getDouble(o)
                width == 1 -> (raw[o].toInt() and 0xFF) - 128.0
                width == 2 -> (raw[o].toInt() and 0xFF or ((raw[o + 1].toInt() and 0xFF) shl 8)).toShort() / 32768.0
                width == 3 -> {
                    var v = (raw[o].toInt() and 0xFF) or ((raw[o + 1].toInt() and 0xFF) shl 8) or ((raw[o + 2].toInt() and 0xFF) shl 16)
                    if (v and 0x800000 != 0) v = v or -0x1000000
                    v / FULL.toDouble()
                }
                else -> ByteBuffer.wrap(raw).order(ByteOrder.LITTLE_ENDIAN).getInt(o) / 2147483648.0
            }
            samples[k] = if (v.isFinite()) v else 0.0
        }
        return Wav(rate, ch, bits, if (tag == 1) "PCM" else "float", frames, samples.toList())
    }

    fun resample(x: List<Double>, src: Int, dst: Int = RATE, nOut: Int? = null): List<Double> {
        if (src == dst) return if (nOut != null) x.take(nOut) else x
        val ratio = src.toDouble() / dst
        val fc = min(1.0, dst.toDouble() / src) * 0.97
        val half = 32 / fc
        val total = (x.size / ratio).toInt()
        val n = if (nOut != null) min(total, nOut) else total
        val out = ArrayList<Double>(n)
        for (i in 0 until n) {
            val t = i * ratio
            val lo = maxOf(0, ceil(t - half).toInt())
            val hi = minOf(x.size - 1, (t + half).toInt())
            var acc = 0.0
            for (k in lo..hi) {
                val d = k - t
                val u = d / half
                if (abs(u) >= 1.0) continue
                val w = 0.42 + 0.5 * cos(PI * u) + 0.08 * cos(2 * PI * u)
                val s = if (d == 0.0) fc else sin(PI * fc * d) / (PI * d)
                acc += x[k] * s * w
            }
            out += acc
        }
        return out
    }

    fun convert(data: ByteArray, normalize: Boolean = false): Pair<List<Double>, Info> {
        val w = readWav(data)
        val src = w.samples
        val peakIn = src.maxOfOrNull { abs(it) } ?: 0.0
        if (peakIn <= 0.0) throw PedalError("the file holds only silence")
        val keep = round(SAMPLES * w.rate.toDouble() / RATE).toInt()
        val total = src.sumOf { it * it }
        var x = resample(src, w.rate, RATE, SAMPLES + 1)
        val cut = x.size > SAMPLES
        x = x.take(SAMPLES)
        if (cut) {
            val m = x.toMutableList()
            for (k in 0 until FADE) m[SAMPLES - FADE + k] *= 0.5 + 0.5 * cos(PI * (k + 1) / FADE)
            x = m
        }
        if (x.size < SAMPLES) x = x + List(SAMPLES - x.size) { 0.0 }
        val peak = x.maxOfOrNull { abs(it) } ?: 0.0
        if (peak <= 0.0) throw PedalError("the IR is only silence at its start")
        val gain = if (normalize) FACTORY_PEAK.toDouble() / FULL / peak else 1.0
        val out = x.map { it * gain }
        val clipped = out.count { abs(it) >= 1.0 }
        return out to Info(
            w.rate, w.channels, w.bits, w.fmt, w.frames, w.frames * 1000.0 / w.rate,
            20 * log10(peakIn), if (total > 0) src.take(keep).sumOf { it * it } / total else 0.0,
            w.rate != RATE, cut, normalize, 20 * log10(gain), clipped,
        )
    }

    fun pack(samples: List<Double>): ByteArray {
        val b = ByteBuffer.allocate(DATA_SIZE).order(ByteOrder.LITTLE_ENDIAN)
        for (i in 0 until SAMPLES) {
            val v = samples.getOrElse(i) { 0.0 }
            b.putInt(round(v * FULL).toLong().coerceIn((-FULL).toLong(), (FULL - 1).toLong()).toInt())
        }
        return b.array()
    }

    fun unpack(data: ByteArray): List<Double> {
        val b = ByteBuffer.wrap(data).order(ByteOrder.LITTLE_ENDIAN)
        return List(SAMPLES) { b.getInt(it * 4) / FULL.toDouble() }
    }

    fun defaultName(path: String): String =
        path.substringAfterLast('/').substringAfterLast('\\').substringBeforeLast('.').take(NAME_MAX)

    fun userSlots(read: (Int, Int) -> ByteArray): List<Slot?> {
        val out = MutableList<Slot?>(SLOTS) { null }
        val head = read(0, 0x10)
        if (head.size < 0x10 || (u16(head, 0) shr 7) != (FS_MAGIC shr 7)) return out
        val sector = u16(head, 4)
        val esize = head[0x0d].toInt() and 0xFF
        val cap = head[0x0c].toInt() and 0xFF
        if (sector == 0 || sector * 3 > FS_SIZE || esize == 0 || (sector - 0x10) / esize == 0) return out
        val per = (sector - 0x10) / esize
        val area = read(0, 3 * sector)
        val dirs = HashMap<Int, Int>()
        for (s in 0 until 3) {
            val h = s * sector
            if (h + 0x10 > area.size) continue
            if (u16(area, h) == FS_MAGIC) dirs[area[h + 0x0b].toInt() and 0xFF] = h
        }
        for (n in 0 until minOf(cap, SLOTS)) {
            val h = dirs[n / per] ?: continue
            val e = h + 0x10 + (n % per) * esize
            if (e + esize > area.size || area[e] != 'Z'.code.toByte()) continue
            val block = u16(area, e + 2)
            val off = sector * block
            if (block == 0 || off + DATA_SIZE > FS_SIZE) continue
            val name = String(area, e + 8, 17, Charsets.ISO_8859_1).substringBefore('\u0000').substringBefore('\u00ff')
            out[n] = Slot(name, read(off, DATA_SIZE))
        }
        return out
    }

    /** the Clone file system: {slot: Slot?} for the wanted slots (null: an empty slot or the factory capture) */
    fun cloneSlots(read: (Int, Int) -> ByteArray, wanted: List<Int>? = null): Map<Int, Slot?> {
        val out = LinkedHashMap<Int, Slot?>()
        for (n in wanted ?: (0 until CLONE_SLOTS)) out[n] = null
        val head = read(0, 0x10)
        if (head.size < 0x10 || (u16(head, 0) shr 7) != (FS_MAGIC shr 7)) return out
        val sector = u16(head, 4)
        val blockSize = u16(head, 0x0a)
        val esize = head[0x08].toInt() and 0xFF
        if (sector == 0 || sector > 0x10000 || esize == 0 || (sector - 0x10) / esize == 0) return out
        val per = (sector - 0x10) / esize
        val area = read(0, 3 * sector)
        val dirs = HashMap<Int, Int>()
        for (s in 0 until 3) {
            val h = s * sector
            if (h + 0x10 > area.size) continue
            if (u16(area, h) == FS_MAGIC) dirs[area[h + 0x07].toInt() and 0xFF] = h
        }
        for (n in out.keys.toList()) {
            if (n < 0 || n >= CLONE_SLOTS) continue
            val h = dirs[n / per] ?: continue
            val e = h + 0x10 + (n % per) * esize
            if (e + esize > area.size || area[e] != 'Z'.code.toByte()) continue
            val off = blockSize * u16(area, e + 2) + 3 * sector
            if (blockSize == 0 || off + CLONE_DATA > CLONE_FS_SIZE) continue
            val name = String(area, e + 8, 17, Charsets.ISO_8859_1).substringBefore('\u0000').substringBefore('\u00ff')
            out[n] = Slot(name, read(off, CLONE_DATA))
        }
        return out
    }

    private fun ascii(a: ByteArray, at: Int, n: Int) = String(a, at, n, Charsets.US_ASCII)
    private fun u16(a: ByteArray, at: Int): Int = (a[at].toInt() and 0xFF) or ((a[at + 1].toInt() and 0xFF) shl 8)
    private fun u32(a: ByteArray, at: Int): Int = (a[at].toInt() and 0xFF) or ((a[at + 1].toInt() and 0xFF) shl 8) or
        ((a[at + 2].toInt() and 0xFF) shl 16) or ((a[at + 3].toInt() and 0xFF) shl 24)
}
