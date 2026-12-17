package com.pedrocamargo.waveod.core.protocol

import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.util.zip.CRC32
import kotlin.math.abs

/**
 * Tone captures (studio/waveod_studio/tcap.py, src/fw/tcap_format.h): the 1184-byte record the pedal's 50-slot bank
 * keeps — a 160-byte packed header and 512 int16 little-endian taps — and the .tcap file, which is that record as it
 * is. The CRC-32 (zlib's, as fw/crc32.h) covers the header without its crc32 field, then the taps.
 *
 *   +0x000 char magic[4] "TCAP"              +0x030 f32 level_db
 *   +0x004 u8 version 1                      +0x034 f32 max_boost_db
 *   +0x005 u8 mode (0 GUIT, 1 STOMP, 2 AMP)  +0x038 f32 max_cut_db
 *   +0x006 u8 taps_log2 9                    +0x03C u32 sample_rate
 *   +0x007 u8 reserved                       +0x040 u32 crc32
 *   +0x008 u32 source_id                     +0x044 u8 source_on
 *   +0x00C char source_name[16]              +0x045 u8 reserved3[3]
 *   +0x01C char name[17]                     +0x048 f32 source_knobs[15]
 *   +0x02D u8 reserved2[3]                   +0x084 u8 reserved4[28]
 *
 * A capture whose mode is Guitar (0) has no source model: source_id 0, source_on 0, its 15 knobs zero.
 */
object TcapCodec {
    const val MAGIC = "TCAP"
    const val VERSION = 1
    const val GUIT = 0
    const val STOMP = 1
    const val AMP = 2
    const val MODES = 3
    const val TAPS = 512
    const val TAPS_LOG2 = 9
    const val RATE = 44100
    const val HEADER = 160
    const val TAP_BYTES = TAPS * 2
    const val RECORD = HEADER + TAP_BYTES                 // 1184: what the bank stores and the protocol moves
    const val NAME_LEN = 17
    const val SOURCE_NAME_LEN = 16
    const val KNOBS = 15
    const val SLOTS = 50                                  // fw/tcap_store.h
    const val ENTRY = 2 + NAME_LEN                        // 19: a list entry, {u8 used, u8 mode, char name[17]}
    const val EXT = ".tcap"

    // the header's offsets where code reads a record in place (the tests and a list entry)
    const val OFF_MODE = 0x05
    const val OFF_NAME = 0x1C
    const val OFF_CRC = 0x40
    const val OFF_KNOBS = 0x48
    private const val OFF_LEVEL = 0x30
    private const val OFF_BOOST = 0x34
    private const val OFF_CUT = 0x38
    private const val OFF_RATE = 0x3C
    private const val OFF_SOURCE_ON = 0x44
    private const val OFF_SOURCE_ID = 0x08
    private const val OFF_SOURCE_NAME = 0x0C

    /** one of the 50 list entries the pedal answers (slot 0 first) */
    data class Entry(val slot: Int, val used: Boolean, val mode: Int, val name: String)

    /** a record's fields and its 512 taps (tcap.unpack) */
    data class Record(
        val mode: Int,
        val name: String,
        val sourceName: String,
        val sourceId: Long,
        val levelDb: Float,
        val maxBoostDb: Float,
        val maxCutDb: Float,
        val sampleRate: Int,
        val sourceOn: Boolean,
        val knobs: List<Float>,
        val taps: List<Int>,
        val crc: Long,
    ) {
        /** the FIR's length in ms (11.6): always the pedal's 44.1 kHz, whatever the header's sample_rate says */
        val tapsMs: Double get() = TAPS * 1000.0 / RATE

        /** the largest tap, -1..1 */
        val peak: Double get() = (taps.maxOfOrNull { abs(it) } ?: 0) / 32768.0

        /** the 512 taps as the Q15 samples the screen draws (-1..1) */
        fun samples(): List<Double> = taps.map { it / 32768.0 }
    }

    /** the record's refusal: null when it is a capture this codec reads (tcap.valid) */
    fun check(data: ByteArray): String? {
        if (data.size < RECORD) return "the record has ${data.size} bytes: a tone capture has $RECORD"
        if (String(data, 0, 4, Charsets.ISO_8859_1) != MAGIC)
            return "it does not start with TCAP, the capture bank's magic"
        val version = data[4].toInt() and 0xFF
        if (version != VERSION) return "version $version: this app reads and writes version 1"
        val log2 = data[6].toInt() and 0xFF
        if (log2 != TAPS_LOG2) return "the tap count is 2^$log2: the capture bank takes $TAPS (2^$TAPS_LOG2)"
        val mode = data[OFF_MODE].toInt() and 0xFF
        if (mode !in 0 until MODES) return "mode $mode: a capture is guitar / acoustic, stomp or amp"
        val crc = u32(data, OFF_CRC)
        if (crc != crc32(data.copyOfRange(0, HEADER), data.copyOfRange(HEADER, RECORD)))
            return "the CRC is wrong: the record is damaged"
        return null
    }

    fun isValid(data: ByteArray): Boolean = check(data) == null

    /** the record's fields and taps; throws PedalError when it is not a capture (tcap.unpack) */
    fun unpack(data: ByteArray): Record {
        check(data)?.let { throw PedalError(it) }
        val b = ByteBuffer.wrap(data).order(ByteOrder.LITTLE_ENDIAN)
        return Record(
            mode = data[OFF_MODE].toInt() and 0xFF,
            name = text(data, OFF_NAME, NAME_LEN),
            sourceName = text(data, OFF_SOURCE_NAME, SOURCE_NAME_LEN),
            sourceId = b.getInt(OFF_SOURCE_ID).toLong() and 0xFFFF_FFFFL,
            levelDb = b.getFloat(OFF_LEVEL),
            maxBoostDb = b.getFloat(OFF_BOOST),
            maxCutDb = b.getFloat(OFF_CUT),
            sampleRate = b.getInt(OFF_RATE),
            sourceOn = data[OFF_SOURCE_ON].toInt() != 0,
            knobs = List(KNOBS) { b.getFloat(OFF_KNOBS + 4 * it) },
            taps = List(TAPS) { b.getShort(HEADER + 2 * it).toInt() },
            crc = u32(data, OFF_CRC),
        )
    }

    /**
     * the bytes the bank stores for [record] (tcap.pack): the magic, version, tap count and the reserved bytes as the
     * firmware forces them, the name and source_name in their characters, and the CRC over the result. [name] and
     * [taps] replace the record's own when a rename or a fresh record is written.
     */
    fun pack(record: Record, name: String = record.name, taps: List<Int> = record.taps): ByteArray {
        if (taps.size != TAPS) throw PedalError("the record has ${taps.size} taps: a record takes $TAPS")
        val header = ByteArray(HEADER)
        MAGIC.toByteArray(Charsets.ISO_8859_1).copyInto(header, 0)
        header[4] = VERSION.toByte()
        header[5] = (record.mode % MODES).toByte()
        header[6] = TAPS_LOG2.toByte()
        val b = ByteBuffer.wrap(header).order(ByteOrder.LITTLE_ENDIAN)
        b.putInt(OFF_SOURCE_ID, record.sourceId.toInt())
        putText(header, OFF_SOURCE_NAME, record.sourceName, SOURCE_NAME_LEN)
        putText(header, OFF_NAME, name, NAME_LEN)
        b.putFloat(OFF_LEVEL, record.levelDb)
        b.putFloat(OFF_BOOST, record.maxBoostDb)
        b.putFloat(OFF_CUT, record.maxCutDb)
        b.putInt(OFF_RATE, if (record.sampleRate != 0) record.sampleRate else RATE)
        header[OFF_SOURCE_ON] = (if (record.sourceOn) 1 else 0).toByte()
        for (k in 0 until KNOBS) b.putFloat(OFF_KNOBS + 4 * k, record.knobs.getOrElse(k) { 0f })
        val tapBytes = ByteBuffer.allocate(TAP_BYTES).order(ByteOrder.LITTLE_ENDIAN)
        for (k in 0 until TAPS) tapBytes.putShort(taps.getOrElse(k) { 0 }.coerceIn(-32768, 32767).toShort())
        val out = ByteArray(RECORD)
        header.copyInto(out, 0)
        tapBytes.array().copyInto(out, HEADER)
        // the field is still zero here: the CRC covers the header without it, then the taps
        ByteBuffer.wrap(out).order(ByteOrder.LITTLE_ENDIAN).putInt(OFF_CRC, crc32(header, tapBytes.array()).toInt())
        return out
    }

    /** [data] with its name replaced and its CRC recomputed (webapp.tcap_import: trim, then the 17 characters) */
    fun withName(data: ByteArray, name: String): ByteArray =
        pack(unpack(data), name = name.trim().take(NAME_LEN))

    /** the 512 taps as an IR .wav for the IRs screen (tcap.write_wav): 44.1 kHz, mono, 16-bit PCM, as they are */
    fun wav(data: ByteArray): ByteArray {
        val taps = unpack(data).taps
        val pcm = ByteBuffer.allocate(TAP_BYTES).order(ByteOrder.LITTLE_ENDIAN)
        for (k in 0 until TAPS) pcm.putShort(taps.getOrElse(k) { 0 }.coerceIn(-32768, 32767).toShort())
        val out = ByteBuffer.allocate(44 + TAP_BYTES).order(ByteOrder.LITTLE_ENDIAN)
        out.put("RIFF".toByteArray(Charsets.US_ASCII)).putInt(36 + TAP_BYTES)
        out.put("WAVE".toByteArray(Charsets.US_ASCII)).put("fmt ".toByteArray(Charsets.US_ASCII))
        out.putInt(16).putShort(1).putShort(1).putInt(RATE).putInt(RATE * 2).putShort(2).putShort(16)
        out.put("data".toByteArray(Charsets.US_ASCII)).putInt(TAP_BYTES)
        out.put(pcm.array())
        return out.array()
    }

    /** a name as the file suggests it: its stem, in the 17 characters a record keeps (tcap.default_name) */
    fun defaultName(path: String): String =
        path.substringAfterLast('/').substringAfterLast('\\').substringBeforeLast('.').take(NAME_LEN)

    /** the CRC-32 of a record: the header without its crc32 field, then the taps */
    fun crc32(header: ByteArray, taps: ByteArray): Long {
        val crc = CRC32()
        crc.update(header, 0, OFF_CRC)
        crc.update(header, OFF_CRC + 4, HEADER - OFF_CRC - 4)
        crc.update(taps)
        return crc.value
    }

    /** a char[] of the header as text: latin-1 (the pedal's own), cut at the first NUL */
    private fun text(a: ByteArray, at: Int, n: Int): String =
        String(a, at, n, Charsets.ISO_8859_1).substringBefore('\u0000')

    /** a name as the 17 or 16 bytes the header holds (latin-1, cut, NUL-padded) */
    private fun putText(a: ByteArray, at: Int, text: String, n: Int) {
        val bytes = text.toByteArray(Charsets.ISO_8859_1)
        bytes.copyInto(a, at, 0, minOf(n, bytes.size))
    }

    private fun u32(a: ByteArray, at: Int): Long =
        (a[at].toLong() and 0xFF) or ((a[at + 1].toLong() and 0xFF) shl 8) or
            ((a[at + 2].toLong() and 0xFF) shl 16) or ((a[at + 3].toLong() and 0xFF) shl 24)
}
