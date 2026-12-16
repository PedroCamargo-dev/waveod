package com.pedrocamargo.waveod.app.session

import com.pedrocamargo.waveod.core.link.MidiPorts
import com.pedrocamargo.waveod.core.protocol.Commands
import com.pedrocamargo.waveod.core.protocol.FirmwareUpdate
import com.pedrocamargo.waveod.core.protocol.PedalError
import com.pedrocamargo.waveod.core.transport.PortError
import com.pedrocamargo.waveod.core.transport.Sysex
import com.pedrocamargo.waveod.core.transport.Transport
import com.pedrocamargo.waveod.core.update.FirmwarePending
import java.io.File
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.nio.file.Files
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.cancel
import kotlinx.coroutines.delay
import kotlinx.coroutines.runBlocking
import kotlinx.coroutines.withTimeout
import org.junit.Assert.assertEquals
import org.junit.Assert.assertThrows
import org.junit.Assert.assertTrue
import org.junit.Test

private fun infoPackets(): List<ByteArray> {
    val d = ByteArray(52)
    "WVOD".toByteArray().copyInto(d)
    ByteBuffer.wrap(d).order(ByteOrder.LITTLE_ENDIAN)
        .putShort(4, 17).putShort(6, 240).putShort(8, 0).put(10, 0)
        .putInt(12, 103).putInt(16, 100).putInt(20, 3).putInt(24, 1)
    "v0.3.0".toByteArray().copyInto(d, 28)
    return Sysex.packets(Sysex.message(Commands.INFO, d))
}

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

/** a whole small firmware image (4 sections of 8 bytes each) as the app's FirmwareImage reads it */
private fun tinyFirmware(): ByteArray {
    val secSize = 8
    val total = 0x50 + 4 * secSize
    val d = ByteArray(total)
    "FRMW".toByteArray().copyInto(d)
    ByteBuffer.wrap(d).order(ByteOrder.LITTLE_ENDIAN).putInt(4, total - 0x30).putShort(8, 3)
    "QME-200".toByteArray().copyInto(d, 16)
    d[0x0B] = 1; d[0x0A] = 2; d[0x21] = 2
    for (k in 0 until 4) ByteBuffer.wrap(d).order(ByteOrder.LITTLE_ENDIAN)
        .putInt(0x30 + 8 * k, 0x20 + k * secSize).putInt(0x30 + 8 * k + 4, secSize)
    var sum = 0
    for (i in 0x30 until total) sum += d[i].toInt() and 0xFF
    d[0x0E] = (sum and 0xFF).toByte()
    return d
}

private class UpdatePorts(var mode: String = "app", var failData: Boolean = false) : MidiPorts {
    var opens = 0
    val frames = mutableListOf<Sysex.Frame>()
    override fun listOutputs() = listOf("QME-200")
    override fun open(name: String): Transport {
        opens++
        return if (mode == "app") AppTransport(this) else BootTransport(this)
    }
}

private class AppTransport(private val ports: UpdatePorts) : Transport {
    private val rx = Sysex.Reassembler()
    private val out = ArrayDeque<ByteArray>()
    override val name = "QME-200"
    override fun send(packet: ByteArray) {
        val frame = rx.feed(packet) ?: return
        ports.frames += frame
        when (frame.cmd) {
            Commands.INFO -> out.addAll(infoPackets())
            Commands.LIST -> out.addAll(Sysex.packets(Sysex.message(Commands.LIST, ByteArray(4))))
            FirmwareUpdate.CMD_SYS_JUMP -> ports.mode = "boot"
        }
    }
    override fun receive(timeoutMs: Long): ByteArray? = if (timeoutMs == 0L) null else out.removeFirstOrNull()
    override fun close() {}
}

private class BootTransport(private val ports: UpdatePorts) : Transport {
    private val out = ArrayDeque<ByteArray>()
    override val name = "QME-200"
    override fun send(packet: ByteArray) {
        if (packet.size > 4 && (packet[3].toInt() and 0xFF) == 'M'.code) return   // editor frame: not the bootloader
        if (packet.contentEquals(FirmwareUpdate.MSG_QUERY)) { out.add(queryAnswer(4)); return }
        if (packet.contentEquals(FirmwareUpdate.MSG_MCUID)) { out.add(mcuidAnswer()); return }
        if (packet.contentEquals(FirmwareUpdate.MSG_JUMP)) { ports.mode = "app"; return }
        val at = if (packet.size > 3) packet[3].toInt() and 0xFF else -1
        if (at == 0x0B) return
        if (ports.failData && at == 0x04) throw PortError("the cable is gone")
        out.add(FirmwareUpdate.MSG_ACK)
    }
    override fun receive(timeoutMs: Long): ByteArray? = if (timeoutMs == 0L) null else out.removeFirstOrNull()
    override fun close() {}
}

private suspend fun waitPhase(session: PedalSession, phase: String) = withTimeout(15_000) {
    while (session.status().phase != phase) delay(10)
}

class PedalSessionUpdateTest {
    private fun tempDir(): File = Files.createTempDirectory("waveod-upd").toFile()

    @Test fun retryWithoutARecordIsRefused() = runBlocking {
        val dir = tempDir()
        val ports = UpdatePorts()
        val scope = CoroutineScope(SupervisorJob() + Dispatchers.IO)
        val session = PedalSession(ports, scope, timeoutMs = 50, dataDir = dir)
        try {
            val e = assertThrows(PedalError::class.java) { session.retryFirmware() }
            assertEquals("py.upd_no_pending", e.message)
            assertEquals(0, ports.opens)
        } finally {
            session.close()
            scope.cancel()
            dir.deleteRecursively()
        }
    }

    @Test fun aFailedFlashKeepsTheRecordAndItsBackup() = runBlocking {
        val dir = tempDir()
        val ports = UpdatePorts(failData = true)
        val scope = CoroutineScope(SupervisorJob() + Dispatchers.IO)
        val session = PedalSession(ports, scope, timeoutMs = 50, dataDir = dir)
        try {
            session.start()
            waitPhase(session, "connected")
            val file = File(dir, "waveod-full-v0.6.9.bin").apply { writeBytes(tinyFirmware()) }
            assertThrows(Throwable::class.java) { session.updateFirmware(file.path) }
            val p = FirmwarePending.load(File(dir, "updates"))!!
            assertTrue(FirmwarePending.hasFile(p))
            assertTrue(FirmwarePending.hasBackup(p))
        } finally {
            session.close()
            scope.cancel()
            dir.deleteRecursively()
        }
    }

    @Test fun retryFinishesTheJob() = runBlocking {
        val dir = tempDir()
        val ports = UpdatePorts(failData = true)
        val scope = CoroutineScope(SupervisorJob() + Dispatchers.IO)
        val session = PedalSession(ports, scope, timeoutMs = 50, dataDir = dir)
        try {
            session.start()
            waitPhase(session, "connected")
            val file = File(dir, "waveod-full-v0.6.9.bin").apply { writeBytes(tinyFirmware()) }
            assertThrows(Throwable::class.java) { session.updateFirmware(file.path) }
            waitPhase(session, "boot")
            ports.failData = false
            val r = session.retryFirmware()
            assertEquals(true, r["backup"]?.toString()?.toBoolean())
            assertEquals(null, FirmwarePending.load(File(dir, "updates")))
        } finally {
            session.close()
            scope.cancel()
            dir.deleteRecursively()
        }
    }

    @Test fun flashWithoutBackupNeverBuildsOne() = runBlocking {
        val dir = tempDir()
        val ports = UpdatePorts(mode = "boot")
        val scope = CoroutineScope(SupervisorJob() + Dispatchers.IO)
        val session = PedalSession(ports, scope, timeoutMs = 50, dataDir = dir)
        try {
            session.start()
            waitPhase(session, "boot")
            ports.frames.clear()
            val file = File(dir, "waveod-v0.6.9.bin").apply { writeBytes(tinyFirmware()) }
            val r = session.flashWithoutBackup(file.path)
            assertEquals(false, r["backup"]?.toString()?.toBoolean())
            assertEquals(0, ports.frames.count { it.cmd == Commands.LIST || it.cmd == Commands.GLOBAL })
            assertEquals(null, FirmwarePending.load(File(dir, "updates")))
        } finally {
            session.close()
            scope.cancel()
            dir.deleteRecursively()
        }
    }
}
