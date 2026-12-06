package com.pedrocamargo.waveod.app.session

import com.pedrocamargo.waveod.app.bridge.Backend
import com.pedrocamargo.waveod.app.bridge.Hello
import com.pedrocamargo.waveod.core.link.LinkMachine
import com.pedrocamargo.waveod.core.link.LinkStatus
import com.pedrocamargo.waveod.core.link.MidiPorts
import com.pedrocamargo.waveod.core.protocol.CatalogItem
import com.pedrocamargo.waveod.core.protocol.EditResult
import com.pedrocamargo.waveod.core.protocol.NotWaveod
import com.pedrocamargo.waveod.core.protocol.Param
import com.pedrocamargo.waveod.core.protocol.Pedal
import com.pedrocamargo.waveod.core.protocol.PedalError
import com.pedrocamargo.waveod.core.protocol.PresetEntry
import com.pedrocamargo.waveod.core.protocol.Rig
import com.pedrocamargo.waveod.core.transport.PortError
import com.pedrocamargo.waveod.core.transport.TimeoutException
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Job
import kotlinx.coroutines.delay
import kotlinx.coroutines.isActive
import kotlinx.coroutines.launch

/** The one pedal session: the link loop plus one call at a time, as webapp.Api does on the PC. */
class PedalSession(
    private val ports: MidiPorts,
    private val scope: CoroutineScope,
    private val timeoutMs: Long = 4000,
) : Backend {
    private val machine = LinkMachine(ports, timeoutMs)
    private val lock = Any()
    private var job: Job? = null
    @Volatile private var paused = false

    fun start() {
        if (job != null) return
        job = scope.launch {
            while (isActive) {
                if (paused) { delay(500); continue }
                val s = synchronized(lock) { machine.tick() }
                delay(when (s.phase) {
                    "connected" -> 2000L
                    "busy", "old", "silent" -> 3000L
                    else -> 1500L
                })
            }
        }
    }

    fun pause() { paused = true }
    fun resume() { paused = false }

    fun close() {
        job?.cancel()
        job = null
        // do not wait for a call in flight on the UI/teardown path: drop the link now
        machine.lost("py.link_lost")
    }

    override fun status(): LinkStatus = machine.status

    override fun retry() { machine.retry() }

    override fun hello(): Hello {
        val s = status()
        return Hello(
            connected = s.phase == "connected",
            transport = s.transport,
            name = s.name,
            version = s.version,
            protocol = s.protocol,
            error = if (s.phase == "connected") null else s.message.ifBlank { null },
        )
    }

    private fun <T> call(fn: (Pedal) -> T): T = synchronized(lock) {
        val pedal = machine.pedal() ?: throw PedalError("the pedal is disconnected")
        try {
            fn(pedal)
        } catch (e: TimeoutException) {
            if (!present()) machine.lost("py.link_lost")
            throw e
        } catch (e: NotWaveod) {
            if (!present()) machine.lost("py.link_lost")
            throw e
        } catch (e: PortError) {
            machine.lost("py.link_lost")
            throw e
        }
    }

    private fun present(): Boolean = try {
        ports.listOutputs().any { it == machine.status.name }
    } catch (_: Exception) {
        false
    }

    override fun rig(): Rig = call { it.rig() }
    override fun block(slot: Int): List<Param> = call { it.block(slot) }
    override fun catalog(menu: Int): List<CatalogItem> = call { it.catalog(menu) }
    override fun edit(op: Int, a: Int, b: Int, c: Int, value: Float, text: String?): EditResult =
        call { it.edit(op, a, b, c, value, text) }
    override fun presets(): List<PresetEntry> = call { it.presets() }
    override fun load(index: Int) = call { it.load(index) }
}
