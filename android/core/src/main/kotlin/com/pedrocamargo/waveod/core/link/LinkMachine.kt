package com.pedrocamargo.waveod.core.link

import com.pedrocamargo.waveod.core.protocol.Commands
import com.pedrocamargo.waveod.core.protocol.FirmwareUpdate
import com.pedrocamargo.waveod.core.protocol.Pedal

/**
 * The connection state machine of webapp.Api._try / _present / _lost, with the bootloader phase: when the pedal's
 * app does not answer, a read-only probe tells whether it is in update mode (`boot`), so the app can finish an
 * interrupted flash (see docs/superpowers/specs/2026-12-15-firmware-pelo-app-design.md).
 */
class LinkMachine(
    private val ports: MidiPorts,
    private val timeoutMs: Long = 4000,
    private val demo: com.pedrocamargo.waveod.core.transport.Transport? = null,
) {
    @Volatile var status: LinkStatus = LinkStatus("starting")
        private set

    private var current: Pedal? = null
    private var attempts = 0
    private var connections = 0

    fun pedal(): Pedal? = current

    /** the waiting screen's "try again": the next tick looks now */
    fun retry() { /* tick() is the retry */ }

    fun tick(): LinkStatus {
        // the demonstration's pedal: no ports, its recorded answers
        demo?.let { transport ->
            if (current == null) {
                val pedal = Pedal(transport, timeoutMs)
                val info = try {
                    pedal.info()
                } catch (e: Exception) {
                    set("silent", "py.link_silent", e.message ?: "")
                    return status
                }
                current = pedal
                connections++
                set("connected", "", "", name = "Demo", version = info.version, protocol = info.protocol)
            }
            return status
        }
        val pedal = current
        if (pedal != null) {
            val present = try {
                ports.listOutputs().any { it == status.name }
            } catch (_: Exception) {
                true
            }
            if (!present) lost("py.link_lost")
            return status
        }

        attempts++
        val names = try {
            ports.listOutputs()
        } catch (e: Exception) {
            return set("searching", "py.link_no_ports", e.message ?: "no MIDI ports")
        }
        val outs = names.filter(PortMatch::isPedal)
        if (outs.isEmpty()) return set("searching", "py.link_none", "")
        if (outs.size > 1) return set("searching", "py.link_many",
            "more than one port looks like the pedal's: " + outs.joinToString(", "))

        val name = outs[0]
        val transport = try {
            ports.open(name)
        } catch (e: PortBusyException) {
            return set("busy", "py.link_busy", "the pedal's MIDI port is open in another program")
        } catch (e: Exception) {
            return set("searching", "", e.message ?: "cannot open $name")
        }

        val pedal2 = Pedal(transport, timeoutMs)
        val info = try {
            pedal2.info()
        } catch (_: Exception) {
            val boot = try {
                FirmwareUpdate.probe(transport, tries = 1, gapMs = 300)
            } catch (_: Exception) {
                false
            }
            transport.close()
            return if (boot) set("boot", "py.link_boot", "the pedal is in update mode", name = name)
            else set("silent", "py.link_silent", "the pedal is connected but did not answer")
        }
        if (info.protocol < Commands.NEEDS) {
            transport.close()
            return set("old", "py.link_old",
                "the pedal's waveod (protocol ${info.protocol}) is older than this interface (protocol ${Commands.NEEDS})",
                name = name, version = info.version, protocol = info.protocol)
        }
        current = pedal2
        connections++
        return set("connected", "", "", name = name, version = info.version, protocol = info.protocol)
    }

    fun lost(reason: String) {
        try {
            current?.transport?.close()
        } catch (_: Exception) {
            /* handles may be gone with the device */
        }
        current = null
        set("searching", reason, "")
    }

    private fun set(
        phase: String,
        code: String,
        message: String,
        name: String = "",
        version: String = "",
        protocol: Int = 0,
    ): LinkStatus {
        status = LinkStatus(
            phase = phase, message = message, code = code, transport = "usb",
            attempts = attempts, connections = connections,
            name = name, version = version, protocol = protocol,
        )
        return status
    }
}
