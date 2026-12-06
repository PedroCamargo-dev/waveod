package com.pedrocamargo.waveod.core.transport

/**
 * The pedal's LZO1X flavour, ported from studio/waveod_studio/usb/htmidi.py: requests use literal-only
 * streams; the pedal's answers are compressed too (this firmware writes literal runs), and the decoder also
 * takes the back-references of the LZO1X format.
 */
object Lzo {
    fun store(data: ByteArray): ByteArray {
        val n = data.size
        if (n == 0) return byteArrayOf(0x11, 0, 0)
        if (n <= 238) return byteArrayOf((n + 17).toByte()) + data + byteArrayOf(0x11, 0, 0)
        var k = (n - 18) / 255
        var r = (n - 18) % 255
        if (r == 0) {
            k -= 1
            r = 255
        }
        val out = ArrayList<Byte>(n + k + 5)
        out += 0
        repeat(k) { out += 0 }
        out += r.toByte()
        data.forEach { out += it }
        out += 0x11
        out += 0
        out += 0
        return out.toByteArray()
    }

    fun decompress(src: ByteArray): ByteArray {
        val out = Growable()
        var ip = 0
        fun u(i: Int): Int = src[i].toInt() and 0xFF
        fun need(n: Int = 1) {
            if (ip + n > src.size) throw IllegalArgumentException("truncated LZO stream")
        }
        fun ext(t0: Int, base: Int): Int {
            var t = t0
            while (true) {
                need()
                if (u(ip) != 0) break
                t += 255
                ip++
            }
            t += base + u(ip)
            ip++
            return t
        }
        fun copyMatch(pos: Int, n: Int) {
            for (i in 0 until n) out.put(out.at(pos + i))
        }

        var state = START
        var t = 0
        while (true) {
            when (state) {
                START -> {
                    need()
                    if (u(0) > 17) {
                        t = u(0) - 17
                        ip = 1
                        need(t)
                        out.putAll(src, ip, t)
                        ip += t
                        state = if (t >= 4) FIRST_LITERAL_RUN else MATCH_NEXT_COPIED
                    } else {
                        state = LOOP
                    }
                }
                LOOP -> {
                    need()
                    t = u(ip); ip++
                    if (t >= 16) {
                        state = MATCH
                        continue
                    }
                    if (t == 0) t = ext(0, 15)
                    need(t + 3)
                    out.putAll(src, ip, t + 3)
                    ip += t + 3
                    state = FIRST_LITERAL_RUN
                }
                FIRST_LITERAL_RUN -> {
                    need()
                    t = u(ip); ip++
                    if (t >= 16) {
                        state = MATCH
                        continue
                    }
                    need()
                    val pos = out.len - (1 + 0x0800) - (t shr 2) - (u(ip) shl 2)
                    ip++
                    copyMatch(pos, 3)
                    state = MATCH_DONE
                }
                MATCH -> {
                    if (t >= 64) {
                        need()
                        val pos = out.len - 1 - ((t shr 2) and 7) - (u(ip) shl 3)
                        ip++
                        copyMatch(pos, (t shr 5) - 1 + 2)
                    } else if (t >= 32) {
                        t = t and 31
                        if (t == 0) t = ext(0, 31)
                        need(2)
                        val pos = out.len - 1 - ((u(ip) or (u(ip + 1) shl 8)) shr 2)
                        ip += 2
                        copyMatch(pos, t + 2)
                    } else if (t >= 16) {
                        var pos = out.len - ((t and 8) shl 11)
                        t = t and 7
                        if (t == 0) t = ext(0, 7)
                        need(2)
                        pos -= (u(ip) or (u(ip + 1) shl 8)) shr 2
                        ip += 2
                        if (pos == out.len) return out.toByteArray()
                        pos -= 0x4000
                        copyMatch(pos, t + 2)
                    } else {
                        need()
                        val pos = out.len - 1 - (t shr 2) - (u(ip) shl 2)
                        ip++
                        copyMatch(pos, 2)
                    }
                    state = MATCH_DONE
                }
                MATCH_DONE -> {
                    need()
                    t = u(ip - 2) and 3
                    if (t == 0) {
                        state = LOOP
                        continue
                    }
                    need(t)
                    out.putAll(src, ip, t)
                    ip += t
                    state = MATCH_NEXT_COPIED
                }
                MATCH_NEXT_COPIED -> {
                    need()
                    t = u(ip); ip++
                    state = MATCH
                }
            }
        }
    }

    private const val START = 0
    private const val LOOP = 1
    private const val FIRST_LITERAL_RUN = 2
    private const val MATCH = 3
    private const val MATCH_DONE = 4
    private const val MATCH_NEXT_COPIED = 5

    private class Growable(initial: Int = 64) {
        private var buf = ByteArray(initial)
        var len = 0
            private set

        fun at(i: Int): Byte = buf[i]

        private fun ensure(n: Int) {
            if (len + n <= buf.size) return
            var size = buf.size
            while (size < len + n) size *= 2
            buf = buf.copyOf(size)
        }

        fun put(b: Byte) {
            ensure(1)
            buf[len++] = b
        }

        fun putAll(src: ByteArray, off: Int, n: Int) {
            ensure(n)
            src.copyInto(buf, len, off, off + n)
            len += n
        }

        fun toByteArray(): ByteArray = buf.copyOf(len)
    }
}
