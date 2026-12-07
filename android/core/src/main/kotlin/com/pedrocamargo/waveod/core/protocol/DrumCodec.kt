package com.pedrocamargo.waveod.core.protocol

import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.text.Normalizer

/** The drum patterns the pedal stores (studio/waveod_studio/drums.py). */
object DrumCodec {
    const val VERSION = 1
    const val HIT = 0x8000
    const val LOOP = 0xFFFF
    const val END = 0xFFFE
    const val ONCE = 0x01
    const val NAME_LEN = 16

    data class Record(val flags: Int, val once: Boolean, val bpm: Int, val name: String, val events: List<Int>)
    data class Roll(val hits: List<IntArray>, val length: Int, val once: Boolean)

    fun record(bpm: Int, name: String, once: Boolean, events: IntArray): ByteArray {
        val nm = cleanName(name).toByteArray(Charsets.US_ASCII).copyOf(NAME_LEN)
        val out = ByteBuffer.allocate(22 + 2 * events.size).order(ByteOrder.LITTLE_ENDIAN)
        out.put(VERSION.toByte()).put((if (once) ONCE else 0).toByte()).putShort(bpm.toShort())
        out.put(nm).putShort(events.size.toShort())
        events.forEach { out.putShort(it.toShort()) }
        return out.array()
    }

    fun parse(rec: ByteArray): Record? {
        if (rec.size < 24 || (rec[0].toInt() and 0xFF) != VERSION) return null
        val b = ByteBuffer.wrap(rec).order(ByteOrder.LITTLE_ENDIAN)
        val flags = b.get(1).toInt() and 0xFF
        val bpm = b.getShort(2).toInt() and 0xFFFF
        val name = rec.copyOfRange(4, 20).toString(Charsets.ISO_8859_1).substringBefore('\u0000')
        val n = b.getShort(20).toInt() and 0xFFFF
        if (rec.size != 22 + 2 * n) return null
        return Record(flags, flags and ONCE != 0, bpm, name, List(n) { b.getShort(22 + 2 * it).toInt() and 0xFFFF })
    }

    fun renamed(rec: ByteArray, name: String): ByteArray {
        require(parse(rec) != null) { "invalid drum record" }
        val nm = cleanName(name).toByteArray(Charsets.US_ASCII).copyOf(NAME_LEN)
        return rec.copyOfRange(0, 4) + nm + rec.copyOfRange(20, rec.size)
    }

    fun roll(events: List<Int>): Roll {
        val hits = mutableListOf<IntArray>()
        var now = 0
        var once = false
        for (ev in events) {
            if (ev == END) { once = true; break }
            if (ev == LOOP) break
            if (ev and HIT != 0) hits += intArrayOf(now, (ev shr 8) and 0x7F, ev and 0xFF)
            else now += ev
        }
        return Roll(hits, now, once)
    }

    fun cleanName(s: String): String {
        val ascii = Normalizer.normalize(s, Normalizer.Form.NFD)
            .filter { it.code < 128 }.uppercase()
        val cleaned = ascii.replace(Regex("[^A-Z0-9 .,+\\-#/()&]"), " ").replace(Regex("\\s+"), " ").trim()
        return cleaned.take(NAME_LEN).trim().ifBlank { "MIDI" }
    }
}
