package com.pedrocamargo.waveod.core.protocol

import java.nio.ByteBuffer
import java.nio.ByteOrder
import kotlinx.serialization.json.JsonArray
import kotlinx.serialization.json.JsonElement
import kotlinx.serialization.json.JsonNull
import kotlinx.serialization.json.JsonObject
import kotlinx.serialization.json.JsonPrimitive
import kotlinx.serialization.json.buildJsonObject
import kotlinx.serialization.json.put

/**
 * An effect's cost on the pedal's CPU (studio/waveod_studio/bench.py, protocol 11): the profile (the preset
 * playing, each slot timed in the audio interrupt) and the bench (one effect on its own).
 */
object BenchCodec {
    const val KNOBS = 15
    const val HEAD = 68 + 4 * KNOBS
    const val FS = 44100
    const val FRAMES = 64
    const val MAX_BLOCKS = 2000
    const val ELF_CHUNK = 4096
    const val ELF_MAX = 0x10000
    const val SOURCE_CATALOG = 0
    const val SOURCE_ELF = 1
    const val FLAG_COLD = 1
    const val FLAG_BYPASS = 2
    const val NAN = Float.NaN

    val POOLS = listOf("code", "const", "state", "buffer")
    val STATUS = mapOf(
        0 to "py.bench_ok", -1 to "py.bench_bad_elf", -2 to "py.bench_no_memory", -3 to "py.bench_bad_reloc",
        -4 to "py.bench_bad_header", -5 to "py.bench_init", -10 to "py.bench_bad_request", -11 to "py.bench_no_elf",
    )

    fun blockCycles(coreHz: Int): Double = if (coreHz != 0) coreHz * FRAMES.toDouble() / FS else 0.0

    /** the slots' counts since the last reset (and the engine's sections) */
    fun profile(r: ByteArray): JsonObject {
        val b = ByteBuffer.wrap(r).order(ByteOrder.LITTLE_ENDIAN)
        val hz = b.getInt(0)
        val blockMs = b.getFloat(4).toDouble()
        val worstMs = b.getFloat(8).toDouble()
        val blocks = b.getInt(12)
        val n = b.getInt(16)
        val slots = (0 until n).mapNotNull { k ->
            val at = 20 + 24 * k
            if (at + 24 > r.size) return@mapNotNull null
            buildJsonObject {
                put("slot", JsonPrimitive(b.get(at).toInt() and 0xFF))
                put("menu", JsonPrimitive(b.get(at + 1).toInt()))
                put("id", JsonPrimitive(b.getInt(at + 4).toLong() and 0xFFFF_FFFFL))
                put("blocks", JsonPrimitive(b.getInt(at + 8)))
                put("mean", JsonPrimitive(b.getInt(at + 12)))
                put("max", JsonPrimitive(b.getInt(at + 16)))
                put("last", JsonPrimitive(b.getInt(at + 20)))
            }
        }
        val at = 20 + 24 * n
        val sections = if (r.size >= at + 8) {
            val m = b.getInt(at + 4)
            (0 until m).mapNotNull { k ->
                val o = at + 8 + 4 * k
                if (o + 4 <= r.size) b.getInt(o) else null
            }
        } else emptyList()
        val txAt = at + 8 + 4 * sections.size
        val tx: JsonElement = if (r.size >= at + 8 && r.size >= txAt + 28) {
            buildJsonObject {
                listOf("slack_min", "slack_max", "margin_min", "late", "blocks", "rx_late", "underruns")
                    .forEachIndexed { i, name -> put(name, JsonPrimitive(b.getInt(txAt + 4 * i))) }
            }
        } else JsonNull
        return buildJsonObject {
            put("core_hz", JsonPrimitive(hz))
            put("budget", JsonPrimitive(blockCycles(hz)))
            put("block_ms", JsonPrimitive(blockMs))
            put("worst_ms", JsonPrimitive(worstMs))
            put("blocks", JsonPrimitive(blocks))
            put("slots", JsonArray(slots))
            put("sections", JsonArray(sections.map { JsonPrimitive(it) }))
            put("tx", tx)
        }
    }

    /** one bench's answer */
    fun bench(r: ByteArray): JsonObject {
        val b = ByteBuffer.wrap(r).order(ByteOrder.LITTLE_ENDIAN)
        val status = b.getInt(0)
        val load = b.getInt(4)
        val overhead = b.getInt(8)
        val n = b.getInt(12)
        val mn = b.getInt(16)
        val med = b.getInt(20)
        val p99 = b.getInt(24)
        val mx = b.getInt(28)
        val mean = b.getFloat(32).toDouble()
        val crc = b.getInt(36)
        val peak = b.getFloat(40).toDouble()
        val c0 = b.getInt(44)
        val c1 = b.getInt(48)
        val c2 = b.getInt(52)
        val c3 = b.getInt(56)
        val hz = b.getInt(60)
        val knobs = (0 until KNOBS).map { b.getFloat(68 + 4 * it).toDouble() }
        val cycles = if (n > 0 && r.size >= HEAD + 4 * n) (0 until n).map { b.getInt(HEAD + 4 * it) } else emptyList()
        return buildJsonObject {
            put("status", JsonPrimitive(status))
            put("status_text", JsonPrimitive(STATUS[status] ?: status.toString()))
            put("load", JsonPrimitive(load))
            put("overhead", JsonPrimitive(overhead))
            put("blocks", JsonPrimitive(n))
            put("min", JsonPrimitive(mn))
            put("median", JsonPrimitive(med))
            put("p99", JsonPrimitive(p99))
            put("max", JsonPrimitive(mx))
            put("mean", JsonPrimitive(mean))
            put("crc", JsonPrimitive("%08x".format(crc)))
            put("peak", JsonPrimitive(peak))
            put("pools", buildJsonObject {
                listOf(c0, c1, c2, c3).forEachIndexed { i, v -> put(POOLS[i], JsonPrimitive(v)) }
            })
            put("core_hz", JsonPrimitive(hz))
            put("budget", JsonPrimitive(blockCycles(hz)))
            put("knobs", JsonArray(knobs.map { JsonPrimitive(it) }))
            put("cycles", JsonArray(cycles.map { JsonPrimitive(it) }))
        }
    }
}
