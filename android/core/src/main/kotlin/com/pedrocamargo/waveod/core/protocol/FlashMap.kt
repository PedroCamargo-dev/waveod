package com.pedrocamargo.waveod.core.protocol

/**
 * What an 8 MB dump of the QME-200 flash holds where (studio/waveod_studio/flashmap.py, src/fw/flash_map.h).
 * The names and notes are i18n keys (py.area_<id> / py.area_<id>_note) the page translates.
 */
object FlashMap {
    const val FLASH = 0x800000
    const val BOOTLOADER = 0x20000
    const val APP_END = 0x20000

    data class Area(val id: String, val start: Int, val end: Int)
    data class Stat(val area: Area, val used: Int, val last: Int?)

    val AREAS = listOf(
        Area("boot", 0x000000, 0x020000),
        Area("app", 0x020000, 0x2A0000),
        Area("wvlib", 0x2A0000, 0x3A3000),
        Area("wvpresets", 0x3A3000, 0x40A000),
        Area("clone", 0x40A000, 0x440000),
        Area("factory", 0x440000, 0x480000),
        Area("effects", 0x480000, 0x700000),
        Area("factory_irs", 0x700000, 0x753000),
        Area("user_irs", 0x753000, 0x780000),
        Area("records", 0x780000, 0x800000),
    )

    fun name(area: String) = "py.area_$area"
    fun note(area: String) = "py.area_${area}_note"

    fun areas(data: ByteArray): List<Stat> {
        if (data.size != FLASH) throw PedalError("a whole-flash dump is 8 MB (this one is ${data.size} bytes)")
        return AREAS.map { a ->
            var used = 0
            var last = -1
            for (i in a.start until a.end) {
                if ((data[i].toInt() and 0xFF) != 0xFF) {
                    used++
                    last = i
                }
            }
            Stat(a, used, if (used > 0) last else null)
        }
    }

    /** where the application image in the dump ends (the bootloader's pairs at 0x20010) */
    fun appEnd(data: ByteArray): Int {
        var end = APP_END
        for (k in 0 until 2) {
            val at = 0x20010 + 12 * k
            if (at + 8 > data.size) break
            val fa = u32(data, at).toLong() and 0xFFFF_FFFFL
            val n = u32(data, at + 4).toLong() and 0xFFFF_FFFFL
            if (fa >= 0x20000 && fa + n < 0x40A000) end = maxOf(end, (fa + n).toInt())
        }
        return end
    }

    /** a word on what some areas hold: {area id: text}, in the page's words where it can be a key */
    fun details(data: ByteArray): Map<String, String> {
        val out = HashMap<String, String>()
        val end = appEnd(data)
        if (end > APP_END) {
            val kb = (end - APP_END + 1023) / 1024
            out["app"] = "image ends at ${"%06X".format(end)} ($kb KB)"
        }
        val lib = data.copyOfRange(0x2A0000, 0x3A3000)
        if (lib.size >= 4 && lib[0] == 'W'.code.toByte() && lib[1] == 'V'.code.toByte() &&
            lib[2] == 'L'.code.toByte() && lib[3] == 'B'.code.toByte()) {
            out["wvlib"] = try {
                val n = Wvlib.parse(lib).size
                if (n == 1) "1 module" else "$n modules"
            } catch (_: Exception) {
                "py.area_lib_broken"
            }
        } else if (lib.any { (it.toInt() and 0xFF) != 0xFF }) {
            out["wvlib"] = "py.area_lib_leftovers"
        }
        return out
    }

    private fun u32(a: ByteArray, at: Int): Int =
        (a[at].toInt() and 0xFF) or ((a[at + 1].toInt() and 0xFF) shl 8) or
            ((a[at + 2].toInt() and 0xFF) shl 16) or ((a[at + 3].toInt() and 0xFF) shl 24)
}
