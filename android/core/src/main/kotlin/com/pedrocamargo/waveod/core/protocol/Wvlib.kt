package com.pedrocamargo.waveod.core.protocol

import java.io.ByteArrayOutputStream
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.util.zip.CRC32

/** waveod's effect library image (studio/waveod_studio/wvlib.py, src/fw/wv_library.h). */
object Wvlib {
    const val MAGIC = 0x424C5657 // "WVLB" little-endian
    const val WVFX_MAGIC = 0x58465657
    const val WVFX_ABI = 1
    const val MENUS = 16
    const val NO_STRING = 0xFFFF
    const val P_OPTIONS = 0x40
    const val P_UNIT = 0x80

    class WvlibError(message: String) : RuntimeException(message)

    data class Param(
        val name: String?, val min: Float, val max: Float, val step: Float, val default: Float,
        val knob: Int, val format: Int, val sync: Int, val options: List<String>?, val unit: String?,
    )

    data class Module(
        val id: Long, val menu: Int, val name: String?, val category: String, val flags: Int,
        val params: List<Param>, val state: Long, val buffer: Long, val elf: ByteArray,
    )

    class Library(val modules: MutableList<Module> = mutableListOf()) : Iterable<Module> {
        override fun iterator() = modules.iterator()
        val size get() = modules.size

        fun find(id: Long): Module? = modules.firstOrNull { it.id == id }

        fun add(elf: ByteArray, id: Long? = null, name: String? = null): Module {
            var m = describe(elf)
            if (id != null) m = m.copy(id = id)
            if (name != null) m = m.copy(name = name)
            if (m.id ushr 24 != 0x57L || ((m.id ushr 16) and 0xFF) != m.menu.toLong() || m.menu >= MENUS)
                throw WvlibError("bad module id ${m.id.toString(16)} for menu ${m.menu}")
            modules.removeAll { it.id == m.id }
            modules += m
            return m
        }

        fun remove(id: Long) { modules.removeAll { it.id == id } }

        fun pack(): ByteArray {
            val blobs = mutableListOf<ByteArray>()
            val byMenu = List(MENUS) { mutableListOf<Int>() }
            for (m in modules) {
                val strings = ByteArrayOutputStream()
                fun s(text: String?): Int {
                    if (text == null) return NO_STRING
                    val o = strings.size()
                    strings.write(text.toByteArray(Charsets.ISO_8859_1))
                    strings.write(0)
                    return o
                }
                val nameAt = s(m.name)
                val catAt = s(m.category)
                val recs = ByteArrayOutputStream()
                for (p in m.params) {
                    var extra = NO_STRING
                    var f1 = 0
                    if (!p.options.isNullOrEmpty()) {
                        extra = strings.size(); f1 = P_OPTIONS
                        for (o in p.options) { strings.write(o.toByteArray(Charsets.ISO_8859_1)); strings.write(0) }
                        strings.write(0)
                    } else if (!p.unit.isNullOrEmpty()) {
                        extra = s(p.unit); f1 = P_UNIT
                    }
                    val r = ByteBuffer.allocate(24).order(ByteOrder.LITTLE_ENDIAN)
                    r.putShort(extra.toShort()).putShort(s(p.name).toShort())
                    r.putFloat(p.min).putFloat(p.max).putFloat(p.step).putFloat(p.default)
                    r.put(p.knob.toByte()).put(f1.toByte()).put(p.sync.toByte())
                    r.put((if (p.format == 0) 0xFF else p.format).toByte())
                    recs.write(r.array())
                }
                val hdr = ByteBuffer.allocate(24).order(ByteOrder.LITTLE_ENDIAN)
                hdr.putInt(0).putInt(0).putInt(m.id.toInt()).putInt(-1)
                hdr.put(m.params.size.toByte()).put(0).put(m.flags.toByte()).put(0)
                hdr.putShort(nameAt.toShort()).putShort(catAt.toShort())
                val head = hdr.array() + recs.toByteArray() + strings.toByteArray()
                var h = head.copyOf((head.size + 7) / 8 * 8)
                for (i in head.size until h.size) h[i] = 0xFF.toByte()
                var blob = h + m.elf
                blob = blob.copyOf((blob.size + 7) / 8 * 8)
                for (i in (h.size + m.elf.size) until blob.size) blob[i] = 0xFF.toByte()
                ByteBuffer.wrap(blob).order(ByteOrder.LITTLE_ENDIAN)
                    .putInt(0, h.size + m.elf.size).putInt(4, h.size)
                byMenu[m.menu] += blobs.size
                blobs += blob
            }
            val head = 0x18 + 4 * MENUS
            val lists = IntArray(MENUS); var at = head
            for (m in 0 until MENUS) { lists[m] = at; at += 4 + 4 * byMenu[m].size }
            val indexSize = (at + 7) and 7.inv()
            val offsets = IntArray(blobs.size); var off = indexSize
            for (i in blobs.indices) { offsets[i] = off; off += blobs[i].size }
            val out = ByteArrayOutputStream()
            val h = ByteBuffer.allocate(24).order(ByteOrder.LITTLE_ENDIAN)
            h.putInt(MAGIC).putInt(head).putInt(indexSize).putInt(off).putInt(0).putInt(MENUS)
            out.write(h.array())
            for (m in 0 until MENUS) {
                out.write(ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putInt(lists[m]).array())
            }
            for (m in 0 until MENUS) {
                out.write(ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putInt(byMenu[m].size).array())
                for (i in byMenu[m]) out.write(ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putInt(offsets[i]).array())
            }
            while (out.size() < indexSize) out.write(0xFF)
            for (b in blobs) out.write(b)
            val img = out.toByteArray()
            val crc = CRC32().apply { update(img, 0x18, img.size - 0x18) }.value.toInt()
            ByteBuffer.wrap(img).order(ByteOrder.LITTLE_ENDIAN).putInt(0x10, crc)
            return img
        }
    }

    fun describe(elf0: ByteArray): Module {
        val elf = elf0.copyOf()
        if (elf.size < 52 || elf[0] != 0x7F.toByte() || elf[1] != 'E'.code.toByte() ||
            elf[2] != 'L'.code.toByte() || elf[3] != 'F'.code.toByte())
            throw WvlibError("not an ELF module")
        val shoff = u32(elf, 32)
        val shnum = u16(elf, 48)
        val shstrndx = u16(elf, 50)
        val secs = (0 until shnum).map { i ->
            val at = shoff + 40 * i
            intArrayOf(
                u32(elf, at), u32(elf, at + 4), u32(elf, at + 8), u32(elf, at + 12), u32(elf, at + 16),
                u32(elf, at + 20), u32(elf, at + 24), u32(elf, at + 28), u32(elf, at + 32), u32(elf, at + 36),
            )
        }
        val so = secs[shstrndx][4]
        val names = secs.map { s -> cstr(elf, so + s[0]) }
        val regions = HashMap<Int, ByteArray>()
        for ((r, n) in listOf("ER_IROM", "ER_SROM", "ER_IRAM", "ER_SRAM").withIndex()) {
            val idx = names.indexOf(n)
            if (idx >= 0) {
                val s = secs[idx]
                regions[r] = if (s[1] == 8) ByteArray(s[5]) else elf.copyOfRange(s[4], s[4] + s[5])
            }
        }
        val relocated = HashMap<Int, Int>()
        val rel = names.indexOf(".rel.dyn")
        val sym = names.indexOf(".symtab")
        if (rel >= 0 && sym >= 0) {
            val s = secs[rel]; val st = secs[sym]
            for (j in 0 until s[5] / 8) {
                val p = u32(elf, s[4] + 8 * j)
                val info = u32(elf, s[4] + 8 * j + 4)
                val value = u32(elf, st[4] + 16 * (info ushr 8) + 4)
                relocated[p] = value ushr 28
            }
        }
        fun word(addr: Int): Int {
            val d = regions[addr ushr 28] ?: throw WvlibError("bad module address ${addr.toString(16)}")
            val o = addr and 0x0FFFFFFF
            if (o + 4 > d.size) throw WvlibError("bad module address ${addr.toString(16)}")
            return ByteBuffer.wrap(d).order(ByteOrder.LITTLE_ENDIAN).getInt(o)
        }
        fun pointer(addr: Int): Int {
            val w = word(addr)
            if (!relocated.containsKey(addr)) {
                if (w != 0) throw WvlibError("missing relocation at ${addr.toString(16)}")
                return 0
            }
            return (relocated[addr]!! shl 28) or w
        }
        fun string(addr: Int): String? {
            if (addr == 0) return null
            val d = regions[addr ushr 28] ?: throw WvlibError("bad string address")
            val o = addr and 0x0FFFFFFF
            val end = indexOfByte(d, 0, o)
            if (end < 0) throw WvlibError("unterminated string")
            return String(d, o, end - o, Charsets.ISO_8859_1)
        }
        fun packed(addr: Int): List<String>? {
            if (addr == 0) return null
            val d = regions[addr ushr 28] ?: throw WvlibError("bad options address")
            val o = addr and 0x0FFFFFFF
            val end = indexOfByte(d, 0, o)
            if (end < 0) throw WvlibError("unterminated options")
            // the list ends at the double NUL
            var at = o
            while (at + 1 < d.size && !(d[at] == 0.toByte() && d[at + 1] == 0.toByte())) at++
            val text = String(d, o, at - o + 1, Charsets.ISO_8859_1)
            return text.split('\u0000').dropLast(1)
        }
        if (!regions.containsKey(0) || word(4) != WVFX_MAGIC)
            throw WvlibError("not a block module")
        val da = pointer(12)
        if (word(da) != WVFX_MAGIC || word(da + 4) != WVFX_ABI)
            throw WvlibError("unsupported block ABI")
        val d = regions[da ushr 28] ?: throw WvlibError("bad descriptor address")
        val o = (da and 0x0FFFFFFF) + 12
        if (o + 3 > d.size) throw WvlibError("truncated descriptor")
        val menu = d[o].toInt() and 0xFF
        val nparams = d[o + 1].toInt() and 0xFF
        val flags = d[o + 2].toInt() and 0xFF
        val pa = pointer(da + 24)
        val params = (0 until nparams).map { k ->
            val p = pa + 32 * k
            val rd = regions[p ushr 28] ?: throw WvlibError("bad parameter address")
            val ro = p and 0x0FFFFFFF
            val bb = ByteBuffer.wrap(rd).order(ByteOrder.LITTLE_ENDIAN)
            Param(
                name = string(pointer(p)), min = bb.getFloat(ro + 4), max = bb.getFloat(ro + 8),
                step = bb.getFloat(ro + 12), default = bb.getFloat(ro + 16),
                knob = rd[ro + 20].toInt() and 0xFF, format = rd[ro + 21].toInt() and 0xFF,
                sync = rd[ro + 22].toInt() and 0xFF,
                options = packed(pointer(p + 24)), unit = string(pointer(p + 28)),
            )
        }
        return Module(
            id = word(da + 8).toLong() and 0xFFFF_FFFFL, menu = menu, flags = flags,
            name = string(pointer(da + 16)), category = string(pointer(da + 20)) ?: "",
            params = params, state = word(da + 28).toLong() and 0xFFFF_FFFFL,
            buffer = word(da + 32).toLong() and 0xFFFF_FFFFL, elf = elf,
        )
    }

    fun parse(img0: ByteArray): Library {
        val img = img0.copyOf()
        if (img.isEmpty()) return Library()
        if (img.size < 0x18 || u32(img, 0) != MAGIC) throw WvlibError("not a waveod library")
        val head = u32(img, 4); val indexSize = u32(img, 8); val total = u32(img, 12)
        val crc = u32(img, 16); val menus = u32(img, 20)
        if (total > img.size) throw WvlibError("library image is cut")
        val c = CRC32().apply { update(img, 0x18, total - 0x18) }.value.toInt()
        if (c != crc) throw WvlibError("library CRC mismatch")
        val lib = Library()
        for (menu in 0 until menus) {
            val list = u32(img, 0x18 + 4 * menu)
            val n = u32(img, list)
            for (i in 0 until n) {
                val off = u32(img, list + 4 + 4 * i)
                val bb = ByteBuffer.wrap(img).order(ByteOrder.LITTLE_ENDIAN)
                val size = bb.getInt(off); val hdr = bb.getInt(off + 4)
                val id = bb.getInt(off + 8).toLong() and 0xFFFF_FFFFL
                val nparams = img[off + 16].toInt() and 0xFF
                val flags = img[off + 18].toInt() and 0xFF
                val nameAt = u16(img, off + 20); val catAt = u16(img, off + 22)
                val strings = off + 24 + 24 * nparams
                fun s(at: Int): String? {
                    if (at == NO_STRING) return null
                    val end = indexOfByte(img, 0, strings + at)
                    if (end < 0) throw WvlibError("unterminated library string")
                    return String(img, strings + at, end - (strings + at), Charsets.ISO_8859_1)
                }
                val params = (0 until nparams).map { k ->
                    val at = off + 24 + 24 * k
                    val extra = u16(img, at); val nm = u16(img, at + 2)
                    val pb = ByteBuffer.wrap(img).order(ByteOrder.LITTLE_ENDIAN)
                    val f1 = img[at + 21].toInt() and 0xFF
                    var options: List<String>? = null
                    var unit: String? = null
                    if (extra != NO_STRING && f1 and P_OPTIONS != 0) {
                        val o = strings + extra
                        var end = o
                        while (end + 1 < img.size && !(img[end] == 0.toByte() && img[end + 1] == 0.toByte())) end++
                        options = String(img, o, end - o + 1, Charsets.ISO_8859_1).split('\u0000').dropLast(1)
                    } else if (extra != NO_STRING && f1 and P_UNIT != 0) {
                        unit = s(extra)
                    }
                    Param(
                        name = s(nm), min = pb.getFloat(at + 4), max = pb.getFloat(at + 8),
                        step = pb.getFloat(at + 12), default = pb.getFloat(at + 16),
                        knob = img[at + 20].toInt() and 0xFF, format = (img[at + 23].toInt() and 0xFF).let { if (it == 0xFF) 0 else it },
                        sync = img[at + 22].toInt() and 0xFF,
                        options = options, unit = unit,
                    )
                }
                val elf = img.copyOfRange(off + hdr, off + size)
                val own = describe(elf)
                lib.modules += Module(
                    id = id, menu = menu, flags = flags, name = s(nameAt), category = s(catAt) ?: "",
                    params = params, state = own.state, buffer = own.buffer, elf = elf,
                )
            }
        }
        return lib
    }

    private fun indexOfByte(a: ByteArray, b: Byte, from: Int): Int {
        for (i in from until a.size) if (a[i] == b) return i
        return -1
    }

    private fun u16(a: ByteArray, at: Int): Int =
        (a[at].toInt() and 0xFF) or ((a[at + 1].toInt() and 0xFF) shl 8)

    private fun u32(a: ByteArray, at: Int): Int =
        (a[at].toInt() and 0xFF) or ((a[at + 1].toInt() and 0xFF) shl 8) or
            ((a[at + 2].toInt() and 0xFF) shl 16) or ((a[at + 3].toInt() and 0xFF) shl 24)

    private fun cstr(a: ByteArray, at: Int): String {
        val end = indexOfByte(a, 0, at)
        return if (end < 0) "" else String(a, at, end - at, Charsets.ISO_8859_1)
    }
}
