package com.pedrocamargo.waveod.core.audio

import java.io.ByteArrayOutputStream
import java.io.File
import java.util.concurrent.TimeUnit

/**
 * A block's C source as a waveod module ELF (tools/wvfx.py, src/sdk): compile with the SDK's clang, link with its
 * ld.lld and rewrite the relocations into the loader's form. The compiler is wherever the app put it (the
 * toolchain's bin); on the PC the tests use ATFE_ROOT.
 */
object ModuleBuilder {
    val REGIONS = listOf("ER_IROM", "ER_SROM", "ER_IRAM", "ER_SRAM")
    val FLAGS = mapOf("ER_IROM" to 6, "ER_SROM" to 2, "ER_IRAM" to 3, "ER_SRAM" to 3)
    val ABS32 = setOf(2, 38)
    val PC_REL = setOf(3, 4, 5, 6, 7, 8, 9, 10, 11, 25, 26, 27, 28, 29, 30, 41, 42, 49, 50, 51, 52, 53, 54, 55, 56, 57, 81,
        82, 83, 84, 85, 86, 87, 88, 89, 90, 91, 92, 102, 103)
    const val WVFX_MAGIC = 0x58465657
    const val MODULE_MAGIC = 0xFFAA55AA.toInt()
    const val CFLAGS = "--target=armv7em-none-eabihf -mcpu=cortex-m7 -mfpu=fpv5-d16 -mfloat-abi=hard -mthumb " +
        "-mno-movt -O2 -ffp-contract=off -ffreestanding -nostdlibinc -fno-pic -ffunction-sections -fdata-sections " +
        "-fno-unwind-tables -fno-asynchronous-unwind-tables -fno-exceptions -fno-stack-protector -fno-sanitize=all -Wall"

    data class Toolchain(
        val clang: File, val ld: File,
        val resourceDir: File? = null,          // clang's builtin headers (stddef.h, stdint.h)
        val libraryPath: String? = null,        // LD_LIBRARY_PATH for the compiler's own libraries
        val ldFlavor: Boolean = false,          // the driver is "lld", not "ld.lld": pass -flavor gnu
    )

    class BuildError(message: String, val log: String = "") : RuntimeException(message)

    data class Built(val elf: ByteArray, val log: String, val seconds: Double)

    /** the toolchain of the development machine (the app supplies its own) */
    fun findToolchain(): Toolchain? {
        val roots = mutableListOf<String>()
        System.getenv("ATFE_ROOT")?.let { roots += it }
        val home = System.getProperty("user.home") ?: ""
        for (dir in listOf(File(home, "tools"), File(home), File("/opt"))) {
            dir.listFiles()
                ?.filter { it.isDirectory && it.name.startsWith("ATfE-") && it.name.contains("Linux") }
                ?.sortedBy { it.name }?.lastOrNull()?.let { roots += it.absolutePath }
        }
        for (root in roots.distinct().reversed()) {
            val clang = File(root, "bin/clang")
            val ld = File(root, "bin/ld.lld")
            if (clang.isFile && ld.isFile) return Toolchain(clang, ld)
        }
        return null
    }

    fun build(
        source: File, sdkDir: File, toolchain: Toolchain, workDir: File,
        desc: String? = null, defines: List<String> = emptyList(), timeoutSeconds: Long = 120,
    ): Built {
        val t0 = System.nanoTime()
        val stem = source.name.substringBeforeLast('.')
        val dir = File(workDir, stem).apply { mkdirs() }
        val root = sdkDir.parentFile ?: sdkDir
        val logs = StringBuilder()
        val objs = mutableListOf<File>()
        fun run(vararg args: String) {
            val r = try {
                val pb = ProcessBuilder(*args).directory(root).redirectErrorStream(true)
                toolchain.libraryPath?.let { pb.environment()["LD_LIBRARY_PATH"] = it }
                pb.start()
            } catch (e: Exception) {
                throw BuildError("py.build_failed", args.joinToString(" "))
            }
            val out = r.inputStream.bufferedReader().readText()
            if (!r.waitFor(timeoutSeconds, TimeUnit.SECONDS)) {
                r.destroyForcibly()
                throw BuildError("py.build_failed", logs.append(out).toString())
            }
            logs.append(out)
            if (r.exitValue() != 0) throw BuildError("py.build_failed", logs.toString().trim())
        }
        val sources = listOf(
            source to defines.map { "-D$it" },
            File(sdkDir, "wvfx_module.c") to listOf("-DWVFX_DESC=${desc ?: stem + "_block"}"),
            File(sdkDir, "wvfx_rt.c") to listOf("-fno-builtin"),
        )
        for ((src, extra) in sources) {
            val obj = File(dir, src.name.substringBeforeLast('.') + ".o")
            val args = mutableListOf(toolchain.clang.absolutePath, "-c", src.absolutePath, "-o", obj.absolutePath)
            args += CFLAGS.split(' ')
            args += listOf("-I", root.absolutePath)
            toolchain.resourceDir?.let { args += listOf("-resource-dir", it.absolutePath) }
            args += extra
            run(*args.toTypedArray())
            objs += obj
        }
        val linked = File(dir, "linked.elf")
        val linkArgs = mutableListOf(toolchain.ld.absolutePath)
        if (toolchain.ldFlavor) linkArgs += listOf("-flavor", "gnu")
        linkArgs += listOf(
            "-T", File(sdkDir, "wvfx.ld").absolutePath,
            "--emit-relocs", "--gc-sections", "-static", "-o", linked.absolutePath,
        )
        linkArgs += objs.map { it.absolutePath }
        run(*linkArgs.toTypedArray())
        val elf = convert(linked.readBytes())
        return Built(elf, logs.toString().trim(), (System.nanoTime() - t0) / 1e9)
    }

    // ------------------------------------------------------------------ the loader's form (wvfx.convert)
    private data class Sec(
        val nameOff: Int, val name: String, val type: Int, val flags: Int, val addr: Int,
        val off: Int, val size: Int, val link: Int, val info: Int, val align: Int, val entsize: Int,
    )
    private data class Sym(val name: String, val value: Int, val shndx: Int)

    private fun u16(b: ByteArray, at: Int) = (b[at].toInt() and 0xFF) or ((b[at + 1].toInt() and 0xFF) shl 8)
    private fun u32(b: ByteArray, at: Int) = (b[at].toInt() and 0xFF) or ((b[at + 1].toInt() and 0xFF) shl 8) or
        ((b[at + 2].toInt() and 0xFF) shl 16) or ((b[at + 3].toInt() and 0xFF) shl 24)
    private fun put32(b: ByteArray, at: Int, v: Int) {
        b[at] = v.toByte(); b[at + 1] = (v ushr 8).toByte(); b[at + 2] = (v ushr 16).toByte(); b[at + 3] = (v ushr 24).toByte()
    }

    fun convert(raw: ByteArray): ByteArray {
        if (raw.size < 52 || u32(raw, 0) != 0x464C457F) throw BuildError("not an ELF")
        val shoff = u32(raw, 32)
        val shnum = u16(raw, 48)
        val shstrndx = u16(raw, 50)
        val secs = (0 until shnum).map { i ->
            val at = shoff + 40 * i
            Sec(u32(raw, at), "", u32(raw, at + 4), u32(raw, at + 8), u32(raw, at + 12), u32(raw, at + 16),
                u32(raw, at + 20), u32(raw, at + 24), u32(raw, at + 28), u32(raw, at + 32), u32(raw, at + 36))
        }
        fun cstr(at: Int): String {
            var end = at
            while (end < raw.size && raw[end] != 0.toByte()) end++
            return String(raw, at, end - at, Charsets.ISO_8859_1)
        }
        val so = secs[shstrndx].off
        val named = secs.map { it.copy(name = cstr(so + it.nameOff)) }
        val index = named.mapIndexed { i, s -> s.name to i }.toMap()

        val syms = mutableListOf<Sym>()
        index[".symtab"]?.let { si ->
            val st = named[si]
            val strs = named[st.link]
            for (j in 0 until st.size / 16) {
                val at = st.off + 16 * j
                val nm = u32(raw, at)
                val val0 = u32(raw, at + 4)
                val shndx = u16(raw, at + 14)
                syms += Sym(cstr(strs.off + nm), val0, shndx)
            }
        }
        for (s in syms.drop(1)) {
            if (s.shndx == 0 && s.name.isNotEmpty()) throw BuildError("undefined symbol '${s.name}'")
        }

        data class Region(val sec: Sec, val data: ByteArray?)
        val regions = LinkedHashMap<String, Region>()
        for (n in REGIONS) {
            val i = index[n] ?: continue
            val s = named[i]
            if (s.size == 0) continue
            val data = if (s.type == 8) null else raw.copyOfRange(s.off, s.off + s.size)
            regions[n] = Region(s, data)
        }
        for (n in listOf("ER_IRAM", "ER_SRAM")) {
            regions[n]?.let { throw BuildError("%s has %d bytes: mutable statics".format(n, it.sec.size)) }
        }
        val kept = REGIONS.mapNotNull { index[it] }.toSet()
        named.forEachIndexed { i, s ->
            if (s.type in listOf(1, 8) && (s.flags and 2) != 0 && s.size > 0 && i !in kept)
                throw BuildError("allocated section ${s.name} outside the regions")
        }
        val irom = regions["ER_IROM"] ?: throw BuildError("no code")
        if (u32(irom.data!!, 4) != WVFX_MAGIC || u32(irom.data, 0x24) != MODULE_MAGIC)
            throw BuildError("the header is not first in ER_IROM")

        fun regionOf(addr: Int): String? {
            val n = if (addr ushr 28 < 4) REGIONS[addr ushr 28] else return null
            val r = regions[n] ?: return null
            return if (r.sec.addr <= addr && addr <= r.sec.addr + r.sec.size) n else null
        }

        val rels = mutableListOf<Pair<Int, Int>>()
        for (s in named) {
            if (s.type == 4) throw BuildError("RELA relocations (${s.name}) are not taken")
            if (s.type != 9) continue
            val targetName = named.getOrNull(s.info)?.name ?: continue
            val target = regions[targetName] ?: continue
            val tdata = target.data ?: continue
            for (j in 0 until s.size / 8) {
                val P = u32(raw, s.off + 8 * j)
                val info = u32(raw, s.off + 8 * j + 4)
                val t = info and 0xFF
                val sym = syms[info ushr 8]
                if (t == 0 || t == 40) continue
                if (t in ABS32) {
                    val o = P - target.sec.addr
                    val T = u32(tdata, o)
                    val r = regionOf(T and -2)
                    if (r == null) {
                        if (sym.shndx == 0xFFF1) continue
                        throw BuildError("an address at %#x points outside the module (%#x, %s)".format(P, T, sym.name))
                    }
                    put32(tdata, o, T - (regions[r]!!.sec.addr and 0xF0000000.toInt()))
                    rels += P to REGIONS.indexOf(r)
                } else if (t in PC_REL) {
                    val src = regionOf(P)
                    val dst = if (sym.shndx != 0 && sym.shndx != 0xFFF1) regionOf(sym.value and -2) else src
                    if (dst != src) throw BuildError("a PC-relative reference from $src to $dst (${sym.name})")
                } else {
                    throw BuildError("relocation type $t at %#x (%s)".format(P, sym.name))
                }
            }
        }

        val order = REGIONS.filter { it in regions }
        val body = ByteArrayOutputStream()
        data class OutSec(
            var nameOff: Int, val type: Int, val flags: Int, val addr: Int, val off: Int,
            var size: Int, val link: Int, val info: Int, val align: Int, val entsize: Int,
        )
        val sh = mutableListOf(OutSec(0, 0, 0, 0, 0, 0, 0, 0, 0, 0))
        val shstr = ByteArrayOutputStream().apply { write(0) }
        fun sname(n: String): Int {
            val o = shstr.size()
            shstr.write(n.toByteArray(Charsets.ISO_8859_1)); shstr.write(0)
            return o
        }
        val ehsize = 52
        val phsize = 32
        val start = ehsize + phsize * order.size
        fun pad(align: Int) {
            while ((start + body.size()) % align != 0) body.write(0)
        }
        val ph = mutableListOf<IntArray>()
        for (n in order) {
            val r = regions[n]!!
            pad(8)
            val off = start + body.size()
            r.data?.let { body.write(it) }
            sh += OutSec(sname(n), if (r.data != null) 1 else 8, FLAGS[n]!!, r.sec.addr, off, r.sec.size, 0, 0, 8, 0)
            ph += intArrayOf(1, off, r.sec.addr, r.sec.addr, if (r.data != null) r.sec.size else 0, r.sec.size,
                mapOf(6 to 5, 2 to 4, 3 to 6)[FLAGS[n]!!]!!, 8)
        }
        val symtab = ByteArrayOutputStream().apply { write(ByteArray(16)) }
        val regionSym = HashMap<Int, Int>()
        for (n in order) {
            regionSym[REGIONS.indexOf(n)] = symtab.size() / 16
            val s = regions[n]!!.sec
            val b = ByteArray(16)
            put32(b, 4, s.addr)
            b[12] = 3; b[13] = 0
            val shIndex = 1 + order.indexOf(n)
            b[14] = shIndex.toByte(); b[15] = (shIndex shr 8).toByte()
            symtab.write(b)
        }
        val rel = ByteArrayOutputStream()
        for ((P, r) in rels.sortedBy { it.first }) {
            val b = ByteArray(8)
            put32(b, 0, P); put32(b, 4, (regionSym[r]!! shl 8) or 2)
            rel.write(b)
        }
        fun add(name: String, type: Int, data: ByteArray, link: Int = 0, info: Int = 0, align: Int = 4, entsize: Int = 0): Int {
            pad(4)
            val off = start + body.size()
            body.write(data)
            sh += OutSec(sname(name), type, 0, 0, off, data.size, link, info, align, entsize)
            return sh.size - 1
        }
        val symi = add(".symtab", 2, symtab.toByteArray(), 0, symtab.size() / 16, 4, 16)
        sh[symi].let { /* link is the strtab below */ }
        val stri = add(".strtab", 3, byteArrayOf(0), 0, 0, 1, 0)
        sh[symi] = sh[symi].copy(link = stri)
        val reli = add(".rel.dyn", 9, rel.toByteArray(), symi, 0, 4, 8)
        sh[reli].let { }
        val nameAt = sname(".shstrtab")
        val shstri = add(".shstrtab", 3, shstr.toByteArray(), 0, 0, 1, 0)
        sh[shstri] = sh[shstri].copy(nameOff = nameAt, size = shstr.size())
        val all = shstr.toByteArray()
        val shstrOff = sh[shstri].off
        // the section table is written after the body; the header goes before it
        val need = shstrOff - start + all.size
        var bodyBytes = body.toByteArray().copyOf(maxOf(body.size(), need))
        all.copyInto(bodyBytes, shstrOff - start)
        while ((start + bodyBytes.size) % 4 != 0) bodyBytes = bodyBytes + byteArrayOf(0)
        val shoff2 = start + bodyBytes.size
        val out = ByteArray(shoff2 + 40 * sh.size)
        writeHeader(out, order.size, sh.size, shoff2, shstri)
        var at = ehsize
        for (p in ph) {
            put32(out, at, p[0]); put32(out, at + 4, p[1]); put32(out, at + 8, p[2]); put32(out, at + 12, p[3])
            put32(out, at + 16, p[4]); put32(out, at + 20, p[5]); put32(out, at + 24, p[6]); put32(out, at + 28, p[7])
            at += phsize
        }
        bodyBytes.copyInto(out, start)
        var sat = shoff2
        for (s in sh) {
            put32(out, sat, s.nameOff); put32(out, sat + 4, s.type); put32(out, sat + 8, s.flags)
            put32(out, sat + 12, s.addr); put32(out, sat + 16, s.off); put32(out, sat + 20, s.size)
            put32(out, sat + 24, s.link); put32(out, sat + 28, s.info); put32(out, sat + 32, s.align)
            put32(out, sat + 36, s.entsize)
            sat += 40
        }
        return out
    }

    private fun writeHeader(out: ByteArray, phnum: Int, shnum: Int, shoff: Int, shstrndx: Int) {
        val ident = byteArrayOf(0x7F, 'E'.code.toByte(), 'L'.code.toByte(), 'F'.code.toByte(), 1, 1, 1)
        ident.copyInto(out, 0)
        // header fields
        out[16] = 2; out[17] = 0                 // ET_EXEC
        out[18] = 40; out[19] = 0                // EM_ARM
        put32(out, 20, 1)                        // version
        put32(out, 24, 0)                        // entry
        put32(out, 28, 52)                       // phoff
        put32(out, 32, shoff)
        put32(out, 36, 0x05000400)
        out[40] = 52; out[41] = 0
        out[42] = 32; out[43] = 0
        out[44] = phnum.toByte(); out[45] = (phnum shr 8).toByte()
        out[46] = 40; out[47] = 0
        out[48] = shnum.toByte(); out[49] = (shnum shr 8).toByte()
        out[50] = shstrndx.toByte(); out[51] = (shstrndx shr 8).toByte()
    }
}
