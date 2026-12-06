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


    private val itemKinds = listOf("library", "builtin", "module", "missing", "routing")

    fun rig(): Rig {
        val r = Reader(request(Commands.RIG))
        val gen = r.u32(); val loads = r.u32(); val index = r.u16(); val dirty = r.u8() != 0
        val volume = r.u8(); val tempo = r.u16()
        val route = Route(r.u8(), r.u8(), r.u8(), List(6) { r.u8() })
        val active = r.u8(); val editing = r.u8() != 0
        val name = r.text()
        val scene = Scene(active, editing, List(4) { r.text() })
        val order = List(r.u8()) { r.i8() }
        val blocks = List(r.u8()) {
            val slot = r.u8(); val on = r.u8() != 0; val menu = r.i8(); val idx = r.i16()
            val id = r.u32(); val cell = r.i8(); val kind = r.u8()
            RigBlock(slot, on, menu, idx, id, cell, itemKinds.getOrElse(kind) { "?" },
                r.u8(), r.text(), r.text())
        }
        return Rig(gen, loads, index, dirty, volume, tempo, route, scene, name, order, blocks)
    }

    fun block(slot: Int): List<Param> {
        val payload = ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putInt(slot).array()
        val r = Reader(request(Commands.BLOCK, payload))
        val got = r.u32(); val err = r.i32()
        if (got != slot.toLong() || err != 0) throw PedalError("block $slot is not in the chain")
        return List(r.u8()) { k -> readParam(r, k) }
    }

    private fun readParam(r: Reader, k: Int): Param {
        val knob = r.u8(); val flags = r.u8()
        return Param(k, knob, flags and 1 != 0, flags and 4 != 0,
            r.f32(), r.f32(), r.f32(), r.f32(), r.f32(), r.text(), r.text(),
            List(r.u8()) { r.text() })
    }

    fun edit(op: Int, a: Int = 0, b: Int = 0, c: Int = 0, value: Float = 0f, text: String? = null): EditResult {
        var payload = ByteBuffer.allocate(20).order(ByteOrder.LITTLE_ENDIAN)
            .putInt(op).putInt(a).putInt(b).putInt(c).putFloat(value).array()
        if (text != null) {
            val t = text.toByteArray(StandardCharsets.UTF_8).copyOf(minOf(255, text.toByteArray(StandardCharsets.UTF_8).size))
            payload += byteArrayOf(t.size.toByte()) + t
        }
        val r = Reader(request(Commands.EDIT, payload))
        r.u32()
        val result = r.i32()
        val gen = r.u32()
        val param = if (op == Commands.EDIT_PARAM && result == 0 && r.left() > 0) readParam(r, b) else null
        return EditResult(result, gen, param)
    }

    fun load(index: Int) {
        val payload = ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putInt(index).array()
        request(Commands.LOAD, payload)
    }

    fun catalog(menu: Int): List<CatalogItem> {
        val items = mutableListOf<CatalogItem>()
        var first = 0
        while (true) {
            val payload = ByteBuffer.allocate(8).order(ByteOrder.LITTLE_ENDIAN)
                .putInt(menu).putInt(first).array()
            val r = Reader(request(Commands.CATALOG, payload))
            r.u32(); val count = r.u32(); r.u32()
            val n = r.u8()
            repeat(n) {
                val index = r.u16(); val id = r.u32(); val kind = r.u8()
                items += CatalogItem(index, id, itemKinds.getOrElse(kind) { "?" }, r.text(), r.text())
            }
            if (n == 0 || items.isEmpty() || items.last().index + 1 >= count) return items
            first = items.last().index + 1
        }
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
