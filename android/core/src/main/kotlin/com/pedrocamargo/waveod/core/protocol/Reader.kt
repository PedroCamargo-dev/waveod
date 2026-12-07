package com.pedrocamargo.waveod.core.protocol

import java.nio.charset.StandardCharsets

/** little-endian fields and {u8 n, UTF-8} texts of an answer (protocol._Reader). */
class Reader(private val d: ByteArray) {
    var at = 0
        private set

    fun left(): Int = d.size - at

    private fun take(size: Int): Int {
        require(at + size <= d.size) { "answer truncated at $at (needs $size, has ${d.size})" }
        val at0 = at
        at += size
        return at0
    }

    fun u8(): Int = d[take(1)].toInt() and 0xFF
    fun i8(): Int = d[take(1)].toInt()
    fun u16(): Int = (d[take(2)].toInt() and 0xFF) or ((d[at - 1].toInt() and 0xFF) shl 8)
    fun i16(): Int = u16().toShort().toInt()
    fun u32(): Long = (u16().toLong() and 0xFFFF) or ((u16().toLong() and 0xFFFF) shl 16)
    fun i32(): Int = u32().toInt()
    fun f32(): Float = Float.fromBits(i32())
    fun text(): String {
        val n = u8()
        val s = d.copyOfRange(at, at + n)
        at += n
        return String(s, StandardCharsets.UTF_8)
    }
}
