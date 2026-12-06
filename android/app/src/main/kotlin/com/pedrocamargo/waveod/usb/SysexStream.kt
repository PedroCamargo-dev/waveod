package com.pedrocamargo.waveod.usb

/** Reassembles MIDI messages from USB transfers that may split a SysEx. */
class SysexStream {
    private var buf: ArrayList<Byte>? = null

    fun feed(bytes: ByteArray, offset: Int = 0, count: Int = bytes.size): List<ByteArray> {
        val out = ArrayList<ByteArray>()
        var i = offset
        val end = minOf(offset + count, bytes.size)
        while (i < end) {
            val b = bytes[i].toInt() and 0xFF
            if (b == 0xF0) {
                buf = ArrayList()
                buf!!.add(bytes[i])
            } else if (b == 0xF7) {
                val cur = buf
                if (cur != null) {
                    cur.add(bytes[i])
                    out += ByteArray(cur.size) { cur[it] }
                    buf = null
                }
            } else {
                buf?.add(bytes[i])
            }
            i++
        }
        return out
    }
}
