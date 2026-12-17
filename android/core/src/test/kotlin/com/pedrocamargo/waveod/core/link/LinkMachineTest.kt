package com.pedrocamargo.waveod.core.link

import com.pedrocamargo.waveod.core.FakeTransport
import com.pedrocamargo.waveod.core.protocol.Commands
import com.pedrocamargo.waveod.core.protocol.FirmwareUpdate
import com.pedrocamargo.waveod.core.transport.Sysex
import com.pedrocamargo.waveod.core.transport.Transport
import java.nio.ByteBuffer
import java.nio.ByteOrder
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Test

private class FakePorts(
    var names: List<String>,
    private val protocol: Int = 17,
    var answer: Boolean = true,
    private val busy: Boolean = false,
    private val malformed: Boolean = false,
    var boot: Boolean = false,
) : MidiPorts {
    override fun listOutputs() = names
    override fun open(name: String): Transport {
        if (busy) throw PortBusyException("the port is open in another program")
        if (malformed) return FakeTransport(Sysex.packets(Sysex.message(Commands.INFO, ByteArray(52))))
        return when {
            answer -> FakeTransport(infoPackets(protocol))
            boot -> BootTransport()
            else -> FakeTransport()
        }
    }
}

/** the bootloader: it answers the update query and nothing else */
private class BootTransport : Transport {
    private val answers = ArrayDeque<ByteArray>()
    override val name = "boot"
    override fun send(packet: ByteArray) {
        if (packet.contentEquals(FirmwareUpdate.MSG_QUERY)) answers.add(FirmwareUpdate.MSG_ACK)
    }
    override fun receive(timeoutMs: Long): ByteArray? =
        if (timeoutMs == 0L) null else answers.removeFirstOrNull()
    override fun close() {}
}

private fun infoPackets(protocol: Int): List<ByteArray> {
    val d = ByteArray(52)
    "WVOD".toByteArray().copyInto(d)
    ByteBuffer.wrap(d).order(ByteOrder.LITTLE_ENDIAN)
        .putShort(4, protocol.toShort())
        .putShort(6, 240)
        .putShort(8, 0)
        .put(10, 0)
        .putInt(12, 103).putInt(16, 100).putInt(20, 3).putInt(24, 1)
    "v0.3.0".toByteArray().copyInto(d, 28)
    return Sysex.packets(Sysex.message(Commands.INFO, d))
}

private fun machine(
    names: List<String>,
    protocol: Int = 17,
    answer: Boolean = true,
    busy: Boolean = false,
    malformed: Boolean = false,
) = LinkMachine(FakePorts(names, protocol, answer, busy, malformed), timeoutMs = 10)

class LinkMachineTest {
    @Test fun noPortsSearches() = assertEquals("searching", machine(emptyList()).tick().phase)

    @Test fun onePortWithWaveodConnects() {
        val m = machine(listOf("Matribox II Pro"))
        val s = m.tick()
        assertEquals("connected", s.phase)
        assertEquals(1, s.connections)
        assertEquals(17, s.protocol)
        assertEquals("v0.3.0", s.version)
    }

    @Test fun oldProtocolIsOldAndNotConnected() {
        val m = machine(listOf("QME-200"), protocol = 7)
        assertEquals("old", m.tick().phase)
        assertNull(m.pedal())
    }

    @Test fun silentPedalIsSilent() {
        val m = machine(listOf("QME-200"), answer = false)
        assertEquals("silent", m.tick().phase)
    }

    @Test fun unpluggedThenRepluggedReconnects() {
        val ports = FakePorts(listOf("QME-200"))
        val m = LinkMachine(ports, timeoutMs = 10)
        m.tick()
        ports.names = emptyList()
        assertEquals("searching", m.tick().phase)
        assertEquals("searching", m.tick().phase)
        ports.names = listOf("QME-200")
        val s = m.tick()
        assertEquals("connected", s.phase)
        assertEquals(2, s.connections)
    }

    @Test fun twoPortsAskWhichOne() {
        val s = machine(listOf("QME-200", "QME-200 B")).tick()
        assertEquals("searching", s.phase)
        assertEquals("py.link_many", s.code)
    }

    @Test fun busyPortIsBusy() {
        assertEquals("busy", machine(listOf("QME-200"), busy = true).tick().phase)
    }

    @Test fun malformedInfoIsSilent() {
        assertEquals("silent", machine(listOf("QME-200"), malformed = true).tick().phase)
    }

    @Test fun aBootloaderIsBootNotSilent() {
        val m = LinkMachine(FakePorts(listOf("QME-200"), answer = false, boot = true), timeoutMs = 10)
        val s = m.tick()
        assertEquals("boot", s.phase)
        assertEquals("py.link_boot", s.code)
        assertEquals("QME-200", s.name)
        assertNull(m.pedal())
    }

    @Test fun aPedalThatAnswersNeitherIsSilent() {
        assertEquals("silent", machine(listOf("QME-200"), answer = false).tick().phase)
    }

    @Test fun theBootloaderThenTheAppConnects() {
        val ports = FakePorts(listOf("QME-200"), answer = false, boot = true)
        val m = LinkMachine(ports, timeoutMs = 10)
        assertEquals("boot", m.tick().phase)
        ports.answer = true
        ports.boot = false
        assertEquals("connected", m.tick().phase)
    }
}
