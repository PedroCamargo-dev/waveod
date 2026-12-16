package com.pedrocamargo.waveod.core.protocol

import com.pedrocamargo.waveod.core.FakeTransport
import com.pedrocamargo.waveod.core.transport.Sysex
import kotlinx.serialization.json.Json
import kotlinx.serialization.json.int
import kotlinx.serialization.json.jsonArray
import kotlinx.serialization.json.jsonObject
import kotlinx.serialization.json.jsonPrimitive
import org.junit.Assert.assertEquals
import org.junit.Assert.assertThrows
import org.junit.Assert.assertTrue
import org.junit.Test

class FirmwareUpdateTest {
    private fun resource(name: String): ByteArray =
        checkNotNull(FirmwareUpdateTest::class.java.getResourceAsStream("/golden/$name")) { "$name missing" }.readBytes()

    private fun hex(b: ByteArray) = b.joinToString("") { "%02x".format(it) }

    private fun queryAnswer(pkt: Int): ByteArray {
        val m = ByteArray(39)
        m[0] = 0xF0.toByte(); m[1] = 0x7E; m[2] = 0x48; m[3] = 0
        "QME-200".toByteArray().copyInto(m, 4)
        "V1.0.0".toByteArray().copyInto(m, 0x14)
        m[0x24] = (pkt shr 4).toByte(); m[0x25] = (pkt and 15).toByte(); m[38] = 0xF7.toByte()
        return m
    }

    private fun mcuidAnswer(): ByteArray {
        val body = byteArrayOf(0x07, 0x1, 0x2, 0x3, 0x4, 0x5, 0x6, 0x7, 0x8)
        return byteArrayOf(0xF0.toByte(), 0x7E, 0x48) + body + byteArrayOf(0xF7.toByte())
    }

    private fun reply(m: ByteArray): List<ByteArray> {
        if (m.size < 3 || (m[0].toInt() and 0xFF) != 0xF0 || (m[1].toInt() and 0xFF) != 0x7E ||
            (m[2].toInt() and 0xFF) != 0x48) return emptyList()
        return when {
            m.contentEquals(FirmwareUpdate.MSG_QUERY) -> listOf(queryAnswer(4))
            m.contentEquals(FirmwareUpdate.MSG_MCUID) -> listOf(mcuidAnswer())
            m.contentEquals(FirmwareUpdate.MSG_JUMP) -> emptyList()
            m.size > 3 && (m[3].toInt() and 0xFF) == 0x0B -> emptyList()
            else -> listOf(FirmwareUpdate.MSG_ACK)
        }
    }

    @Test fun theImageMatchesThePythonGolden() {
        val img = FirmwareImage(resource("firmware.bin"))
        val want = Json.parseToJsonElement(resource("firmware.json").toString(Charsets.UTF_8)).jsonObject
        assertEquals(want["version"]!!.jsonPrimitive.content, img.version)
        assertEquals(listOf(8, 8, 8, 8), FirmwareImage.ORDER.map { img.sections[it]!!.size })
        assertEquals(listOf("py.loc_mcu", "py.loc_ir", "py.loc_bank", "py.loc_dsp"), img.describe().map { it.name })
    }

    @Test fun theUpdaterSendsWhatPythonSends() {
        val want = Json.parseToJsonElement(resource("firmware.json").toString(Charsets.UTF_8)).jsonObject
        val img = FirmwareImage(resource("firmware.bin"))
        val sent = mutableListOf<ByteArray>()
        val queue = ArrayDeque<ByteArray>()
        val up = FirmwareUpdate.Updater(img, send0 = { sent += it; queue.add(it) }, sleep = {})
        up.start()
        var guard = 0
        while (!up.finished && !up.failed) {
            while (queue.isNotEmpty()) {
                val m = queue.removeFirst()
                for (r in reply(m)) up.onMessage(r)
            }
            if (up.finished || up.failed) break
            up.tick()
            check(guard++ < 5000) { "the update did not end" }
        }
        assertEquals(want["state"]!!.jsonPrimitive.int, up.state)
        assertEquals(want["total"]!!.jsonPrimitive.int, up.total)
        assertEquals(want["mcuid"]!!.jsonPrimitive.content, up.mcuid!!.joinToString("") { "%02x".format(it) })
        val expected = want["sent"]!!.jsonArray.map { it.jsonPrimitive.content }
        val got = sent.map { hex(it) }
        assertEquals("count", expected.size, got.size)
        for (i in expected.indices) if (expected[i] != got[i]) {
            throw AssertionError("message $i\nwant ${expected[i]}\ngot  ${got[i]}")
        }
    }

    @Test fun aBrokenChecksumIsRefused() {
        val data = resource("firmware.bin")
        data[0x40] = (data[0x40].toInt() xor 1).toByte()
        assertThrows(FirmwareImage.FirmwareException::class.java) { FirmwareImage(data) }
    }

    @Test fun aDeviceThatIsNotTheQme200IsRefused() {
        val data = resource("firmware.bin")
        "OTHER-01".toByteArray().copyInto(data, 16)
        assertThrows(FirmwareImage.FirmwareException::class.java) { FirmwareImage(data) }
    }

    @Test fun probeAcceptsTheBootloaderAnswer() {
        val t = FakeTransport(queryAnswer(4))
        assertTrue(FirmwareUpdate.probe(t, tries = 1, gapMs = 50))
        assertEquals(false, FirmwareUpdate.probe(FakeTransport(), tries = 1, gapMs = 10))
    }

    @Test fun probeIgnoresTheAppsEditorReplies() {
        // an app answer queued from the backup (INFO/LIST/GET...) arrives on the new port: it is not the bootloader
        val reply = Sysex.packets(Sysex.message(Commands.INFO, ByteArray(52)))
        assertEquals(false, FirmwareUpdate.probe(FakeTransport(reply), tries = 1, gapMs = 50))
    }

    @Test fun probeAcceptsTheBootloaderStateAnswer() {
        // the bootloader's answer to the software-state request carries that same command
        val reply = Sysex.packets(Sysex.message(FirmwareUpdate.ADDR_SOFTWARE_STATE, byteArrayOf(1)))
        assertTrue(FirmwareUpdate.probe(FakeTransport(reply), tries = 1, gapMs = 50))
    }

    @Test fun theJumpIsTheEditorsMessage() {
        val t = FakeTransport()
        FirmwareUpdate.requestJump(t)
        val frame = Sysex.Reassembler().feed(t.sent.first())
        assertEquals(FirmwareUpdate.CMD_SYS_JUMP, frame!!.cmd)
        assertEquals(Sysex.FLAG_DATA, frame.flag)
    }
}
