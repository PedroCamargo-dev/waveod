package com.pedrocamargo.waveod.core.protocol

import com.pedrocamargo.waveod.core.transport.Sysex
import com.pedrocamargo.waveod.core.transport.TimeoutException
import com.pedrocamargo.waveod.core.transport.Transport
import com.pedrocamargo.waveod.core.transport.transact
import java.nio.charset.StandardCharsets
import java.nio.ByteBuffer
import java.nio.ByteOrder

/** The pedal over an abstract transport (studio/waveod_studio/protocol.py). */
class Pedal(val transport: Transport, val timeoutMs: Long = 4000) {
    fun request(
        cmd: Int,
        payload: ByteArray = ByteArray(0),
        timeoutMs: Long = this.timeoutMs,
        retries: Int = 0,
    ): ByteArray {
        var attempt = 0
        while (true) {
            try {
                return transact(transport, cmd, payload, Sysex.FLAG_REQ, cmd, timeoutMs)!!
            } catch (_: TimeoutException) {
                if (attempt++ >= retries) {
                    throw NotWaveod("the pedal did not answer (0x%08x): does it run the waveod firmware?"
                        .format(cmd))
                }
            }
        }
    }

    fun info(): PedalInfo {
        val r = request(Commands.INFO, retries = 1)
        if (r.size < 52 || r[0] != 'W'.code.toByte() || r[1] != 'V'.code.toByte() ||
            r[2] != 'O'.code.toByte() || r[3] != 'D'.code.toByte()) {
            throw NotWaveod("unexpected answer to the information request")
        }
        val b = ByteBuffer.wrap(r).order(ByteOrder.LITTLE_ENDIAN)
        val protocol = b.getShort(4).toInt() and 0xFFFF
        val presets = b.getShort(6).toInt() and 0xFFFF
        val active = b.getShort(8).toInt() and 0xFFFF
        val dirty = b.get(10).toInt() != 0
        val sectors = b.getInt(12).toLong() and 0xFFFF_FFFFL
        val used = b.getInt(16).toLong() and 0xFFFF_FFFFL
        val free = b.getInt(20).toLong() and 0xFFFF_FFFFL
        val live = b.getInt(24).toLong() and 0xFFFF_FFFFL
        val version = String(r.copyOfRange(28, 52), StandardCharsets.ISO_8859_1).substringBefore('\u0000')
        return PedalInfo(protocol, presets, active, dirty, StoreInfo(sectors, used, free, live), version)
    }

    fun presets(): List<PresetEntry> {
        val r = request(Commands.LIST)
        val b = ByteBuffer.wrap(r).order(ByteOrder.LITTLE_ENDIAN)
        val count = b.getShort(0).toInt() and 0xFFFF
        val active = b.getShort(2).toInt() and 0xFFFF
        return (0 until count).map { i ->
            val e = r.copyOfRange(4 + 19 * i, 4 + 19 * (i + 1))
            PresetEntry(
                index = i,
                origin = e[0].toInt() and 0xFF,
                place = e[1].toInt() and 0xFF,
                name = String(e.copyOfRange(2, e.size), StandardCharsets.ISO_8859_1).substringBefore('\u0000'),
                active = i == active,
            )
        }
    }
}
