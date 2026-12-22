package com.pedrocamargo.waveod.core.protocol

import java.util.Base64
import kotlinx.serialization.json.Json
import kotlinx.serialization.json.int
import kotlinx.serialization.json.jsonArray
import kotlinx.serialization.json.jsonObject
import kotlinx.serialization.json.jsonPrimitive
import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test

/** The capture record against the Studio's own tcap.py (the golden in resources/golden/tcap.json). */
class TcapCodecTest {
    private val golden = Json.parseToJsonElement(
        checkNotNull(TcapCodecTest::class.java.getResourceAsStream("/golden/tcap.json")) { "tcap.json missing" }
            .readBytes().toString(Charsets.UTF_8),
    ).jsonObject

    private fun bytes(key: String) = Base64.getDecoder().decode(golden[key]!!.jsonPrimitive.content)

    private val record get() = bytes("record_b64")

    @Test fun unpacksThePythonGolden() {
        val r = TcapCodec.unpack(record)
        val f = golden["fields"]!!.jsonObject
        assertEquals(f["mode"]!!.jsonPrimitive.int, r.mode)
        assertEquals("Golden Lead", r.name)
        assertEquals("Plexi 100", r.sourceName)
        assertEquals(f["source_id"]!!.jsonPrimitive.int.toLong(), r.sourceId)
        assertEquals(-3.5f, r.levelDb, 0.0001f)
        assertEquals(6f, r.maxBoostDb, 0.0001f)
        assertEquals(-9f, r.maxCutDb, 0.0001f)
        assertEquals(44100, r.sampleRate)
        assertTrue(r.sourceOn)
        assertEquals(TcapCodec.TAPS, r.taps.size)
        val first = f["first_taps"]!!.jsonArray.map { it.jsonPrimitive.int }
        assertEquals(first, r.taps.take(first.size))
        assertEquals(f["last_tap"]!!.jsonPrimitive.int, r.taps.last())
        assertEquals(0.1f, r.knobs[0], 0.000001f)
        assertEquals(0.15f, r.knobs[1], 0.000001f)
        assertEquals(0.2f, r.knobs[2], 0.000001f)
        assertEquals(f["crc"]!!.jsonPrimitive.content.toLong(), r.crc)
        assertEquals(11.61, r.tapsMs, 0.01)
        assertEquals(0.389465, r.peak, 0.000001)
    }

    @Test fun theGoldenIsAValidCaptureAndDamageIsRefused() {
        assertNull(TcapCodec.check(record))
        assertTrue(TcapCodec.isValid(record))

        val tapDamage = record.copyOf()
        tapDamage[TcapCodec.HEADER + 10] = (tapDamage[TcapCodec.HEADER + 10].toInt() xor 1).toByte()
        assertNotNull(TcapCodec.check(tapDamage))

        val magic = record.copyOf()
        magic[0] = 'X'.code.toByte()
        assertNotNull(TcapCodec.check(magic))

        val version = record.copyOf()
        version[4] = 2
        assertNotNull(TcapCodec.check(version))

        val mode = record.copyOf()
        mode[TcapCodec.OFF_MODE] = 3
        assertNotNull(TcapCodec.check(mode))

        val taps = record.copyOf()
        taps[6] = 8
        assertNotNull(TcapCodec.check(taps))

        assertNotNull(TcapCodec.check(record.copyOf(TcapCodec.RECORD - 1)))
    }

    @Test fun unpackRefusesWhatCheckRefuses() {
        val broken = record.copyOf()
        broken[TcapCodec.HEADER] = (broken[TcapCodec.HEADER].toInt() xor 0x10).toByte()
        var refused = false
        try { TcapCodec.unpack(broken) } catch (_: PedalError) { refused = true }
        assertTrue("a damaged record must throw", refused)
    }

    @Test fun renameRecomputesTheCrcLikeThePython() {
        val renamed = TcapCodec.withName(record, "Café Renamed")
        assertArrayEquals(bytes("renamed_b64"), renamed)
        assertNull(TcapCodec.check(renamed))
        assertEquals("Café Renamed", TcapCodec.unpack(renamed).name)
        // the rest of the record is the same capture
        val before = TcapCodec.unpack(record)
        val after = TcapCodec.unpack(renamed)
        assertEquals(before.taps, after.taps)
        assertEquals(before.sourceName, after.sourceName)
        assertEquals(before.levelDb, after.levelDb, 0f)
        assertTrue("the CRC follows the name", before.crc != after.crc)
    }

    @Test fun aNameIsTrimmedToTheRecordsSeventeenCharacters() {
        val named = TcapCodec.unpack(TcapCodec.withName(record, "  um nome bem comprido demais  "))
        assertEquals("um nome bem compr", named.name)
        assertEquals(TcapCodec.NAME_LEN, named.name.length)
    }

    @Test fun packOfTheUnpackedRecordIsTheSameBytes() {
        assertArrayEquals(record, TcapCodec.pack(TcapCodec.unpack(record)))
    }

    @Test fun aRecordWithoutItsFiveHundredAndTwelveTapsIsNotPacked() {
        val r = TcapCodec.unpack(record)
        var refused = false
        try { TcapCodec.pack(r, taps = r.taps.dropLast(1)) } catch (_: PedalError) { refused = true }
        assertTrue("pack must refuse a record that is not 512 taps", refused)
        var extra = false
        try { TcapCodec.pack(r, taps = r.taps + listOf(0)) } catch (_: PedalError) { extra = true }
        assertTrue("pack must refuse more than 512 taps", extra)
    }

    @Test fun theWavMatchesThePython() {
        assertArrayEquals(bytes("wav_b64"), TcapCodec.wav(record))
        assertEquals(44 + TcapCodec.TAP_BYTES, TcapCodec.wav(record).size)
        assertEquals(TcapCodec.RATE, java.nio.ByteBuffer.wrap(TcapCodec.wav(record))
            .order(java.nio.ByteOrder.LITTLE_ENDIAN).getInt(24))
    }
}
