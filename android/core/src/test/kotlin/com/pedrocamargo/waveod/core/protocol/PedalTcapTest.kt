package com.pedrocamargo.waveod.core.protocol

import com.pedrocamargo.waveod.core.FakeTransport
import com.pedrocamargo.waveod.core.transport.Sysex
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.util.Base64
import kotlinx.serialization.json.Json
import kotlinx.serialization.json.jsonObject
import kotlinx.serialization.json.jsonPrimitive
import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Assert.assertThrows
import org.junit.Assert.assertTrue
import org.junit.Test

/** The capture bank over a fake transport: list 950, read 1184, write 1200, delete 8 (wv_tcap_msgs.c). */
class PedalTcapTest {
    private val golden = Json.parseToJsonElement(
        checkNotNull(PedalTcapTest::class.java.getResourceAsStream("/golden/tcap.json")) { "tcap.json missing" }
            .readBytes().toString(Charsets.UTF_8),
    ).jsonObject
    private val record = Base64.getDecoder().decode(golden["record_b64"]!!.jsonPrimitive.content)

    private fun answer(cmd: Int, body: ByteArray): List<ByteArray> = Sysex.packets(Sysex.message(cmd, body))

    private fun le32(vararg values: Int): ByteArray =
        ByteBuffer.allocate(4 * values.size).order(ByteOrder.LITTLE_ENDIAN).apply {
            values.forEach { putInt(it) }
        }.array()

    private fun entry(used: Boolean, mode: Int, name: String): ByteArray {
        val e = ByteArray(TcapCodec.ENTRY)
        e[0] = (if (used) 1 else 0).toByte()
        e[1] = mode.toByte()
        name.toByteArray(Charsets.ISO_8859_1).copyInto(e, 2, 0, minOf(TcapCodec.NAME_LEN, name.length))
        return e
    }

    /** the 50 entries: slot 0 empty, slot 1 the golden stomp, slot 49 a guitar, the rest empty */
    private fun listAnswer(): ByteArray {
        val body = ByteArray(TcapCodec.SLOTS * TcapCodec.ENTRY)
        entry(false, 0, "").copyInto(body, 0)
        entry(true, TcapCodec.STOMP, "Golden Lead").copyInto(body, TcapCodec.ENTRY)
        entry(true, TcapCodec.GUIT, "Acoustic").copyInto(body, 49 * TcapCodec.ENTRY)
        return body
    }

    private fun readAnswer(slot: Int): ByteArray {
        val body = ByteArray(8 + record.size)
        le32(slot, record.size).copyInto(body)
        record.copyInto(body, 8)
        return body
    }

    private fun messages(t: FakeTransport): List<Sysex.Frame> {
        val r = Sysex.Reassembler()
        return t.sent.mapNotNull { r.feed(it) }
    }

    @Test fun listsTheFiftySlots() {
        val t = FakeTransport(answer(Commands.TCAP_LIST, listAnswer()))
        val slots = Pedal(t).tcapList()
        assertEquals(TcapCodec.SLOTS, slots.size)
        assertTrue(!slots[0].used)
        assertEquals(0, slots[0].mode)
        assertEquals("", slots[0].name)
        assertTrue(slots[1].used)
        assertEquals(TcapCodec.STOMP, slots[1].mode)
        assertEquals("Golden Lead", slots[1].name)
        assertTrue(slots[49].used)
        assertEquals(TcapCodec.GUIT, slots[49].mode)
        assertEquals("Acoustic", slots[49].name)
        assertTrue(!slots[25].used)
    }

    @Test fun aShortListAnswersWhatItHas() {
        val body = listAnswer().copyOf(TcapCodec.ENTRY * 2)
        val slots = Pedal(FakeTransport(answer(Commands.TCAP_LIST, body))).tcapList()
        assertEquals(2, slots.size)
    }

    @Test fun readsTheRecordOfASlot() {
        val t = FakeTransport(answer(Commands.TCAP_READ, readAnswer(1)))
        assertArrayEquals(record, Pedal(t).tcapRead(1))
        val frame = messages(t).single()
        assertEquals(Commands.TCAP_READ, frame.cmd)
        assertEquals(1, ByteBuffer.wrap(frame.payload).order(ByteOrder.LITTLE_ENDIAN).getInt(0))
    }

    @Test fun anEmptySlotReadsAsNull() {
        val body = le32(3, 0)
        assertNull(Pedal(FakeTransport(answer(Commands.TCAP_READ, body))).tcapRead(3))
    }

    @Test fun aReadThatEchoesAnotherSlotOrIsCutIsNull() {
        val other = FakeTransport(answer(Commands.TCAP_READ, readAnswer(2)))
        assertNull(Pedal(other).tcapRead(1))
        val cut = FakeTransport(answer(Commands.TCAP_READ, readAnswer(1).copyOf(600)))
        assertNull(Pedal(cut).tcapRead(1))
        val damaged = readAnswer(1)
        damaged[8 + TcapCodec.HEADER] = (damaged[8 + TcapCodec.HEADER].toInt() xor 1).toByte()
        assertNull(Pedal(FakeTransport(answer(Commands.TCAP_READ, damaged))).tcapRead(1))
    }

    @Test fun aSlotOutOfTheBankIsRefusedBeforeSending() {
        val t = FakeTransport(answer(Commands.TCAP_READ, readAnswer(0)))
        assertThrows(PedalError::class.java) { Pedal(t).tcapRead(50) }
        assertThrows(PedalError::class.java) { Pedal(t).tcapRead(-1) }
        assertTrue(t.sent.isEmpty())
    }

    @Test fun writesTheRecordAsADataMessage() {
        val t = FakeTransport(answer(Commands.TCAP_WRITE, le32(1, 0)))
        Pedal(t).tcapWrite(1, record)
        val frame = messages(t).single()
        assertEquals(Commands.TCAP_WRITE, frame.cmd)
        val b = ByteBuffer.wrap(frame.payload).order(ByteOrder.LITTLE_ENDIAN)
        assertEquals(1, b.getInt(0))
        assertEquals(TcapCodec.RECORD, b.getInt(4))
        assertEquals(8 + TcapCodec.RECORD, frame.payload.size)
        assertArrayEquals(record, frame.payload.copyOfRange(8, frame.payload.size))
        // the record went as the data flag, as the Python's transact does
        assertEquals(Sysex.FLAG_DATA, t.sent.first()[8].toInt() and 0xFF)
    }

    @Test fun aBadRecordIsNeverSent() {
        val t = FakeTransport(answer(Commands.TCAP_WRITE, le32(1, 0)))
        assertThrows(PedalError::class.java) { Pedal(t).tcapWrite(1, record.copyOf(TcapCodec.RECORD - 1)) }
        val damaged = record.copyOf()
        damaged[TcapCodec.HEADER + 2] = (damaged[TcapCodec.HEADER + 2].toInt() xor 4).toByte()
        assertThrows(PedalError::class.java) { Pedal(t).tcapWrite(1, damaged) }
        assertTrue(t.sent.isEmpty())
    }

    @Test fun writeAndDeleteMapTheErrors() {
        val noSlot = FakeTransport(answer(Commands.TCAP_WRITE, le32(1, -10)))
        assertEquals("the pedal has no such slot", assertThrows(PedalError::class.java) {
            Pedal(noSlot).tcapWrite(1, record)
        }.message)
        val flash = FakeTransport(answer(Commands.TCAP_WRITE, le32(1, -11)))
        assertEquals("the flash refused the record", assertThrows(PedalError::class.java) {
            Pedal(flash).tcapWrite(1, record)
        }.message)
        val bad = FakeTransport(answer(Commands.TCAP_WRITE, le32(1, -12)))
        assertEquals("the pedal refused the record: its header, its tap count or its CRC is wrong",
            assertThrows(PedalError::class.java) { Pedal(bad).tcapWrite(1, record) }.message)
        val cutWrite = FakeTransport(answer(Commands.TCAP_WRITE, ByteArray(6)))
        assertEquals("the pedal did not answer the capture write", assertThrows(PedalError::class.java) {
            Pedal(cutWrite).tcapWrite(1, record)
        }.message)
        val other = FakeTransport(answer(Commands.TCAP_DELETE, le32(2, 0)))
        assertEquals("the pedal answered about slot 3, not 2", assertThrows(PedalError::class.java) {
            Pedal(other).tcapDelete(1)
        }.message)
        val noSlotDelete = FakeTransport(answer(Commands.TCAP_DELETE, le32(1, -10)))
        assertEquals("the pedal has no such slot", assertThrows(PedalError::class.java) {
            Pedal(noSlotDelete).tcapDelete(1)
        }.message)
        val gone = FakeTransport(answer(Commands.TCAP_DELETE, le32(1, -11)))
        assertEquals("the flash refused the record", assertThrows(PedalError::class.java) {
            Pedal(gone).tcapDelete(1)
        }.message)
        val cutDelete = FakeTransport(answer(Commands.TCAP_DELETE, ByteArray(7)))
        assertEquals("the pedal did not answer the capture delete", assertThrows(PedalError::class.java) {
            Pedal(cutDelete).tcapDelete(1)
        }.message)
    }

    @Test fun deleteSendsTheSlot() {
        val t = FakeTransport(answer(Commands.TCAP_DELETE, le32(7, 0)))
        Pedal(t).tcapDelete(7)
        val frame = messages(t).single()
        assertEquals(Commands.TCAP_DELETE, frame.cmd)
        assertEquals(7, ByteBuffer.wrap(frame.payload).order(ByteOrder.LITTLE_ENDIAN).getInt(0))
        assertEquals(4, frame.payload.size)
    }

    @Test fun renameReadsWritesAndListsAgain() {
        val t = FakeTransport(listOf(
            answer(Commands.TCAP_READ, readAnswer(1)),
            answer(Commands.TCAP_WRITE, le32(1, 0)),
            answer(Commands.TCAP_LIST, listAnswer()),
        ).flatten())
        val slots = Pedal(t).tcapRename(1, "Novo nome")
        assertEquals(TcapCodec.SLOTS, slots.size)
        val msgs = messages(t)
        assertEquals(3, msgs.size)
        assertEquals(Commands.TCAP_READ, msgs[0].cmd)
        assertEquals(Commands.TCAP_WRITE, msgs[1].cmd)
        assertEquals(Commands.TCAP_LIST, msgs[2].cmd)
        val written = msgs[1].payload.copyOfRange(8, msgs[1].payload.size)
        assertEquals("Novo nome", TcapCodec.unpack(written).name)
        assertNull(TcapCodec.check(written))
        // the rest of the capture came through the rename untouched
        assertEquals(TcapCodec.unpack(record).taps, TcapCodec.unpack(written).taps)
        assertEquals(TcapCodec.unpack(record).sourceName, TcapCodec.unpack(written).sourceName)
    }

    @Test fun renamingAnEmptySlotFails() {
        val t = FakeTransport(answer(Commands.TCAP_READ, le32(1, 0)))
        assertThrows(PedalError::class.java) { Pedal(t).tcapRename(1, "x") }
        assertEquals(1, messages(t).size)
    }
}
