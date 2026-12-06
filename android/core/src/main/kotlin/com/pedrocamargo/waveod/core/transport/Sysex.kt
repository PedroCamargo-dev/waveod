package com.pedrocamargo.waveod.core.transport

/** waveod's editor messages inside USB-MIDI SysEx packets (studio/waveod_studio/usb/htmidi.py). */
object Sysex {
    const val FLAG_REQ = 0x11
    const val FLAG_DATA = 0x12
    const val FLAG_NAK = 0x13

    private val HDR = byteArrayOf(0x21, 0x25, 0x4D, 0x50, 0, 0)       // "!%MP", version 0
    private const val CHUNK = 0xB8

    data class Frame(val flag: Int, val cmd: Int, val payload: ByteArray, val offset: Int = 0)

    fun message(cmd: Int, payload: ByteArray = ByteArray(0)): ByteArray {
        val z = if (payload.isEmpty()) ByteArray(0) else Lzo.store(payload)
        val out = ByteArray(8 + z.size)
        putLe32(out, 0, cmd)
        putLe32(out, 4, z.size)
        z.copyInto(out, 8)
        return out
    }

    fun packets(message: ByteArray, flag: Int = FLAG_DATA): List<ByteArray> {
        if (message.size >= 1 shl 14) throw IllegalArgumentException(
            "message of ${message.size} bytes does not fit the 14-bit length field")
        val out = ArrayList<ByteArray>()
        var off = 0
        while (off < message.size) {
            val part = message.copyOfRange(off, minOf(off + CHUNK, message.size))
            val nib = ByteArray(part.size * 2)
            for (i in part.indices) {
                val b = part[i].toInt() and 0xFF
                nib[2 * i] = (b ushr 4).toByte()
                nib[2 * i + 1] = (b and 15).toByte()
            }
            val cs = (nib.sumOf { it.toInt() and 0x7F } and 0x7F).toByte()
            val packet = ByteArray(1 + HDR.size + 6 + nib.size + 1)
            packet[0] = 0xF0.toByte()
            HDR.copyInto(packet, 1)
            var at = 1 + HDR.size
            packet[at++] = cs
            packet[at++] = flag.toByte()
            packet[at++] = (message.size and 0x7F).toByte()
            packet[at++] = (message.size ushr 7).toByte()
            packet[at++] = (off and 0x7F).toByte()
            packet[at++] = (off ushr 7).toByte()
            nib.copyInto(packet, at)
            packet[packet.lastIndex] = 0xF7.toByte()
            out += packet
            off += CHUNK
        }
        return out
    }

    class Reassembler {
        private var buf = ByteArray(0)
        private var total = 0
        private var got = 0

        fun feed(p: ByteArray): Frame? {
            if (p.size < 14 || u(p[0]) != 0xF0 || u(p[p.lastIndex]) != 0xF7 ||
                u(p[3]) != 'M'.code || u(p[4]) != 'P'.code) return null
            val flag = p[8].toInt() and 0xFF
            val total = u(p[9]) or (u(p[10]) shl 7)
            val off = u(p[11]) or (u(p[12]) shl 7)
            val nib = p.copyOfRange(13, p.size - 1)
            val data = ByteArray(nib.size / 2)
            for (i in data.indices) data[i] = ((u(nib[2 * i]) shl 4) or u(nib[2 * i + 1])).toByte()
            if (flag == FLAG_NAK) return Frame(flag, 0, ByteArray(0), off)
            if (off == 0) {
                buf = ByteArray(total)
                this.total = total
                got = 0
            }
            if (off != got || off + data.size > this.total) {
                got = -1
                return null
            }
            data.copyInto(buf, off)
            got += data.size
            if (got != this.total || this.total < 8) return null
            val cmd = le32(buf, 0)
            val n = le32(buf, 4)
            if (n < 0 || 8 + n > buf.size) return null
            val body = buf.copyOfRange(8, 8 + n)
            val payload = if (n == 0) body else try {
                Lzo.decompress(body)
            } catch (_: IndexOutOfBoundsException) {
                body
            } catch (_: IllegalArgumentException) {
                body
            }
            return Frame(flag, cmd, payload)
        }

        private fun u(b: Byte) = b.toInt() and 0xFF
    }

    private fun putLe32(a: ByteArray, at: Int, v: Int) {
        a[at] = v.toByte(); a[at + 1] = (v ushr 8).toByte()
        a[at + 2] = (v ushr 16).toByte(); a[at + 3] = (v ushr 24).toByte()
    }

    private fun le32(a: ByteArray, at: Int): Int =
        (a[at].toInt() and 0xFF) or ((a[at + 1].toInt() and 0xFF) shl 8) or
        ((a[at + 2].toInt() and 0xFF) shl 16) or ((a[at + 3].toInt() and 0xFF) shl 24)
}
