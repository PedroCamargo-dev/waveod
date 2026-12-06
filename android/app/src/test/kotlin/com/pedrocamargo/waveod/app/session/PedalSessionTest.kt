package com.pedrocamargo.waveod.app.session

import com.pedrocamargo.waveod.core.protocol.Commands
import com.pedrocamargo.waveod.core.link.MidiPorts
import com.pedrocamargo.waveod.core.transport.PortError
import com.pedrocamargo.waveod.core.transport.Sysex
import com.pedrocamargo.waveod.core.transport.Transport
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.async
import kotlinx.coroutines.cancel
import kotlinx.coroutines.delay
import kotlinx.coroutines.runBlocking
import kotlinx.coroutines.withContext
import kotlinx.coroutines.withTimeout
import org.junit.Assert.assertEquals
import org.junit.Assert.assertThrows
import org.junit.Assert.assertTrue
import org.junit.Test
import java.nio.ByteBuffer
import java.nio.ByteOrder
import kotlin.system.measureTimeMillis

private class QueueTransport(vararg packets: ByteArray) : Transport {
    private val queue = ArrayDeque(packets.toList())
    var failSend = false
    var slow = false
    override val name = "fake"
    override fun send(packet: ByteArray) { if (failSend) throw PortError("the cable is gone") }
    override fun receive(timeoutMs: Long): ByteArray? {
        if (timeoutMs == 0L) return null
        if (slow) Thread.sleep(300)
        return queue.removeFirstOrNull()
    }
    override fun close() {}
}

private fun infoPackets(): List<ByteArray> {
    val d = ByteArray(52)
    "WVOD".toByteArray().copyInto(d)
    ByteBuffer.wrap(d).order(ByteOrder.LITTLE_ENDIAN)
        .putShort(4, 17).putShort(6, 240).putShort(8, 0).put(10, 0)
        .putInt(12, 103).putInt(16, 100).putInt(20, 3).putInt(24, 1)
    "v0.3.0".toByteArray().copyInto(d, 28)
    return Sysex.packets(Sysex.message(Commands.INFO, d))
}

private class SessionPorts(var names: List<String>) : MidiPorts {
    var last: QueueTransport? = null
    var failSend = false
    var slow = false
    override fun listOutputs() = names
    override fun open(name: String): Transport =
        QueueTransport(*infoPackets().toTypedArray()).also {
            it.failSend = failSend
            it.slow = slow
            last = it
        }
}

private suspend fun waitConnected(session: PedalSession) = withTimeout(2000) {
    while (session.status().phase != "connected") delay(10)
}

class PedalSessionTest {
    @Test fun timeoutDuringRigMarksLostAndReconnects() = runBlocking {
        val ports = SessionPorts(listOf("QME-200"))
        val scope = CoroutineScope(SupervisorJob() + Dispatchers.IO)
        val session = PedalSession(ports, scope, timeoutMs = 20)
        try {
            session.start()
            waitConnected(session)
            ports.names = emptyList()
            withContext(Dispatchers.IO) { assertThrows(RuntimeException::class.java) { session.rig() } }
            assertEquals("searching", session.status().phase)
            ports.names = listOf("QME-200")
            waitConnected(session)
            assertEquals(2, session.status().connections)
        } finally {
            session.close()
            scope.cancel()
        }
    }

    @Test fun sendFailureMarksLost() = runBlocking {
        val ports = SessionPorts(listOf("QME-200"))
        val scope = CoroutineScope(SupervisorJob() + Dispatchers.IO)
        val session = PedalSession(ports, scope, timeoutMs = 20)
        try {
            session.start()
            waitConnected(session)
            ports.last!!.failSend = true
            withContext(Dispatchers.IO) { assertThrows(PortError::class.java) { session.rig() } }
            assertEquals("searching", session.status().phase)
        } finally {
            session.close()
            scope.cancel()
        }
    }

    @Test fun statusDoesNotWaitForASlowCall() = runBlocking {
        val ports = SessionPorts(listOf("QME-200"))
        val scope = CoroutineScope(SupervisorJob() + Dispatchers.IO)
        val session = PedalSession(ports, scope, timeoutMs = 20)
        try {
            session.start()
            waitConnected(session)
            ports.last!!.slow = true
            val call = async(Dispatchers.IO) { runCatching { session.rig() } }
            delay(50)
            val ms = measureTimeMillis { session.status() }
            assertTrue("status took ${ms}ms", ms < 50)
            call.await()
            Unit
        } finally {
            session.close()
            scope.cancel()
        }
    }
}
