package com.pedrocamargo.waveod.core.protocol

import java.io.File

/** A QME-200 firmware .bin (studio/waveod_studio/usb/qmeupdate.py, Image). */
class FirmwareImage(data0: ByteArray, val path: String = "") {
    class FirmwareException(message: String) : RuntimeException(message)

    val raw: ByteArray = data0.copyOf()
    val release: Int
    val version: String
    val sections: Map<Int, ByteArray>

    init {
        val data = raw
        if (data.size < 0x60 || String(data, 0, 4, Charsets.ISO_8859_1) != "FRMW")
            throw FirmwareException("py.fw_no_header")
        val device = String(data, 16, 16, Charsets.ISO_8859_1).substringBefore('\u0000')
        if (!device.startsWith(DEVICE))
            throw FirmwareException("py.fw_other_device")
        val n = u32(data, 4)
        if (n < 0 || n > data.size - 0x30)
            throw FirmwareException("py.fw_size")
        var sum = 0
        for (i in 0x30 until 0x30 + n) sum += data[i].toInt() and 0xFF
        if ((sum and 0xFF) != (data[0x0E].toInt() and 0xFF))
            throw FirmwareException("py.fw_checksum")
        release = u16(data, 8)
        val out = HashMap<Int, ByteArray>()
        for ((k, loc) in FILE_ORDER.withIndex()) {
            val off = u32(data, 0x30 + 8 * k)
            val size = u32(data, 0x30 + 8 * k + 4)
            if (off < 0 || size < 0 || off + 0x30 + size > data.size)
                throw FirmwareException("py.fw_section")
            out[loc] = data.copyOfRange(0x30 + off, 0x30 + off + size)
        }
        sections = out
        version = "%s%d%d%d".format(
            if (release == 3) "V" else "B",
            data[0x0B].toInt() and 0xFF, data[0x0A].toInt() and 0xFF, data[0x21].toInt() and 0xFF,
        )
    }

    data class Section(val loc: Int, val name: String, val size: Int)

    fun describe(): List<Section> = ORDER.map { Section(it, locName(it), sections[it]?.size ?: 0) }

    companion object {
        const val DEVICE = "QME-200"
        const val LOC_MCU = 0
        const val LOC_IR = 1
        const val LOC_BANK = 2
        const val LOC_DSP = 0x10
        const val LOC_DONE = 0x83
        val ORDER = intArrayOf(LOC_MCU, LOC_IR, LOC_BANK, LOC_DSP)
        val FILE_ORDER = intArrayOf(LOC_MCU, LOC_DSP, LOC_IR, LOC_BANK)

        fun locName(loc: Int) = "py.loc_${when (loc) {
            LOC_MCU -> "mcu"; LOC_IR -> "ir"; LOC_BANK -> "bank"; LOC_DSP -> "dsp"; else -> "done"
        }}"

        fun load(path: String): FirmwareImage = FirmwareImage(File(path).readBytes(), path)

        private fun u16(a: ByteArray, at: Int) = (a[at].toInt() and 0xFF) or ((a[at + 1].toInt() and 0xFF) shl 8)
        private fun u32(a: ByteArray, at: Int) =
            (a[at].toInt() and 0xFF) or ((a[at + 1].toInt() and 0xFF) shl 8) or
                ((a[at + 2].toInt() and 0xFF) shl 16) or ((a[at + 3].toInt() and 0xFF) shl 24)
    }
}
