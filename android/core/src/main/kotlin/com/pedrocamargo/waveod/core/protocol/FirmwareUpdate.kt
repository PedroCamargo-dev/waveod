package com.pedrocamargo.waveod.core.protocol

import com.pedrocamargo.waveod.core.link.MidiPorts
import com.pedrocamargo.waveod.core.transport.Sysex
import com.pedrocamargo.waveod.core.transport.Transport

/**
 * The bootloader update of the QME-200 over USB-MIDI (studio/waveod_studio/usb/qmeupdate.py): the editor's
 * HTFirmware state machine, its four sections and the SysEx it exchanges with the bootloader.
 */
object FirmwareUpdate {
    const val ADDR_SOFTWARE_STATE = 0x12000000
    const val CMD_SYS_JUMP = 0x0500000E
    const val TICK = 0.5
    const val QUERY_EVERY = 10
    const val TICKS_MAX = 100
    const val VERSION_SLEEP = 0.2
    const val MAX_NAKS = 20
    const val PACE = 0.010
    const val S_QUERY = 0
    const val S_LOCATION = 1
    const val S_HEADER = 2
    const val S_DATA = 3
    const val S_SECTION_END = 4
    const val S_MCUID = 5
    const val S_JUMPED = 7
    const val S_FAILED = 9

    class UpdateException(message: String) : RuntimeException(message)

    fun sysex(vararg body: Int): ByteArray = framed(ByteArray(body.size) { body[it].toByte() })
    fun framed(body: ByteArray): ByteArray = byteArrayOf(0xF0.toByte(), 0x7E, 0x48) + body + byteArrayOf(0xF7.toByte())
    val MSG_QUERY = sysex(0x01)
    val MSG_EOF = sysex(0x05, 0x7B)
    val MSG_MCUID = sysex(0x07)
    val MSG_JUMP = sysex(0x09)
    val MSG_ACK = sysex(0x03, 0x7F)
    val MSG_NAK = sysex(0x03, 0x7E)

    /** each byte as two bytes: high nibble, low nibble */
    fun nibbles(data: ByteArray): ByteArray =
        ByteArray(data.size * 2) {
            val b = data[it / 2].toInt() and 0xFF
            (if (it % 2 == 0) b ushr 4 else b and 15).toByte()
        }

    fun nib32(v: Int): ByteArray = ByteArray(8) { ((v ushr (28 - 4 * it)) and 15).toByte() }

    fun msgVersion(img: FirmwareImage): ByteArray {
        val v = img.version.toByteArray(Charsets.ISO_8859_1)
        val body = ByteArray(3 + v.size)
        body[0] = 0x0B; body[1] = 0x01
        v.copyInto(body, 2)
        body[2 + v.size] = 0x00
        return byteArrayOf(0xF0.toByte(), 0x7E, 0x48, *body, 0xF7.toByte())
    }

    fun msgLocation(loc: Int) = sysex(0x7F, loc)
    fun msgHeader(size: Int, count: Int): ByteArray {
        val body = ByteArray(17)
        body[0] = 0x02
        nib32(size).copyInto(body, 1)
        nib32(count).copyInto(body, 9)
        return framed(body)
    }

    /** packet idx of a section: 2*pkt nibbles of the image (0x0F past the end) and their 8-bit sum */
    fun msgData(enc: ByteArray, pkt: Int, idx: Int): ByteArray {
        val n = 2 * pkt
        val chunk = ByteArray(n) { 0x0F }
        val from = idx * n
        if (from < enc.size) enc.copyInto(chunk, 0, from, minOf(from + n, enc.size))
        val cs = chunk.sumOf { it.toInt() and 0xFF } and 0xFF
        val body = ByteArray(4 + chunk.size)
        body[0] = 0x04
        body[1] = (idx and 0x7F).toByte()
        chunk.copyInto(body, 2)
        body[2 + chunk.size] = (cs ushr 4).toByte()
        body[3 + chunk.size] = (cs and 15).toByte()
        return framed(body)
    }

    fun isAck(m: ByteArray) = m.size > 4 && (m[0].toInt() and 0xFF) == 0xF0 &&
        (m[3].toInt() and 0xFF) == 0x03 && (m[4].toInt() and 0xFF) == 0x7F

    fun ceilDiv(a: Int, b: Int) = (a + b - 1) / b

    /** the editor's HTFirmware: send(bytes), feed each SysEx to onMessage and call tick() every 500 ms */
    class Updater(
        val img: FirmwareImage,
        private val send0: (ByteArray) -> Unit,
        private val progress: (Int, Int) -> Unit = { _, _ -> },
        private val log: (String) -> Unit = {},
        private val sleep: (Double) -> Unit = { Thread.sleep((it * 1000).toLong()) },
    ) {
        val enc: Map<Int, ByteArray> = FirmwareImage.ORDER.associateWith { nibbles(img.sections[it]!!) }
        val count = HashMap<Int, Int>()
        var state = S_QUERY
        var loc = FirmwareImage.LOC_MCU
        var idx = 0
        var pkt = 0
        var idle = 0
        var qtick = 0
        var done = 0
        var naks = 0
        var pending = false
        var error: String? = null
        var deviceName: String? = null
        var deviceVersion: String? = null
        var mcuid: ByteArray? = null

        val finished get() = state == S_JUMPED
        val failed get() = state == S_FAILED
        val total get() = count.values.sum()

        fun cancel() { if (state != S_JUMPED) fail("py.cancelled") }

        fun start() {
            loc = FirmwareImage.LOC_MCU
            version()
            state = S_QUERY
        }

        fun tick() {
            if (state == S_FAILED || state == S_JUMPED) return
            if (state == S_QUERY) {
                if (qtick > TICKS_MAX - 1) return fail("py.up_no_answer")
                if (qtick % QUERY_EVERY == 0) send(MSG_QUERY, "query")
                qtick++
            } else if (idle < TICKS_MAX) {
                idle++
                if (pending && state == S_DATA) {
                    pending = false
                    data()
                }
            } else {
                fail("py.up_stopped")
            }
        }

        fun onMessage(m: ByteArray) {
            if (m.size < 3 || (m[0].toInt() and 0xFF) != 0xF0 || (m[2].toInt() and 0xFF) != 0x48) return
            idle = 0
            val st = state
            if (st != S_DATA || !isAck(m)) log("<- " + hex(m.copyOfRange(0, minOf(40, m.size))))
            when (st) {
                S_QUERY -> {
                    val accepted = m.size - 2 >= 0x25 || (m.size > 4 && (m[4].toInt() and 0xFF) == 1)
                    if (!accepted || m.size < 0x26) {
                        log("short answer to the query ignored: " + hex(m))
                        return
                    }
                    deviceName = text(m.copyOfRange(4, 0x14))
                    deviceVersion = text(m.copyOfRange(0x14, 0x24))
                    pkt = ((m[0x24].toInt() and 0xFF) shl 4) or (m[0x25].toInt() and 0x0F)
                    if (pkt == 0) return fail("py.up_packet_zero")
                    for (l in FirmwareImage.ORDER) count[l] = ceilDiv(enc[l]!!.size, 2 * pkt)
                    log("pedal: $deviceName, bootloader $deviceVersion, $pkt bytes per packet, $total packets")
                    loc = FirmwareImage.LOC_MCU
                    location()
                }
                S_LOCATION -> {
                    if (m.size > 5 && (m[5].toInt() and 0xFF) == 0x7E) return fail("py.up_section_refused")
                    header()
                }
                S_HEADER -> {
                    if (!isAck(m)) return fail("py.up_header_refused")
                    version()
                    data()
                }
                S_DATA -> {
                    if (isAck(m)) {
                        idx++
                        naks = 0
                        done = idx + FirmwareImage.ORDER.takeWhile { it != loc }.sumOf { count[it] ?: 0 }
                        progress(done, total)
                        data()
                    } else {
                        idle = 1
                        naks++
                        pending = true
                        log("NAK on packet $idx of $loc: resending on the next tick")
                        if (naks > MAX_NAKS) fail("py.up_naks")
                    }
                }
                S_SECTION_END -> {
                    if (!isAck(m)) return fail("py.up_end_refused")
                    if (loc != FirmwareImage.LOC_DONE) location() else {
                        state = S_MCUID
                        send(MSG_MCUID, "mcuid")
                    }
                }
                S_MCUID -> {
                    if (m.size > 3 && (m[3].toInt() and 0xFF) == 0x07) {
                        val body = m.copyOfRange(4, m.size - 1)
                        mcuid = ByteArray(body.size / 2) { i ->
                            (((body[2 * i].toInt() and 0xFF) shl 4) or (body[2 * i + 1].toInt() and 0x0F)).toByte()
                        }
                        log("MCU id " + hex(mcuid!!))
                        jump()
                    } else fail("py.up_mcuid")
                }
            }
        }

        private fun send(msg: ByteArray, what: String) {
            log("-> $what " + if (msg.size <= 24) hex(msg) else "(${msg.size} bytes)")
            send0(msg)
        }

        private fun version() {
            send(msgVersion(img), "version")
            sleep(VERSION_SLEEP)
        }

        private fun location() {
            state = S_LOCATION
            send(msgLocation(loc), "location $loc")
        }

        private fun header() {
            state = S_HEADER; idx = 0
            for (l in FirmwareImage.ORDER) {
                if (loc != l) continue
                if ((count[l] ?: 0) > 0)
                    return send(msgHeader(img.sections[l]!!.size, count[l]!!), "header")
                loc = next(l)
            }
            loc = FirmwareImage.LOC_DONE; state = S_SECTION_END
            send(MSG_EOF, "end")
        }

        private fun data() {
            state = S_DATA
            val l = loc
            if (idx == (count[l] ?: 0)) {
                idx = 0; state = S_SECTION_END; loc = next(l)
                send(MSG_EOF, "end $l")
                version()
                return
            }
            val m = msgData(enc[l]!!, pkt, idx)
            sleep(PACE)
            send0(m)
        }

        private fun jump() {
            state = S_JUMPED
            send(MSG_JUMP, "jump")
            progress(total, total)
        }

        private fun fail(why: String) {
            state = S_FAILED; error = why
            log("failed: $why")
        }

        private fun next(l: Int) = when (l) {
            FirmwareImage.LOC_MCU -> FirmwareImage.LOC_IR
            FirmwareImage.LOC_IR -> FirmwareImage.LOC_BANK
            FirmwareImage.LOC_BANK -> FirmwareImage.LOC_DSP
            else -> FirmwareImage.LOC_DONE
        }

        private fun text(b: ByteArray) = b.toString(Charsets.ISO_8859_1).substringBefore('\u0000')
        private fun hex(b: ByteArray) = b.joinToString(" ") { "%02x".format(it) }
    }

    /**
     * True when the pedal is in update mode. The bootloader answers the device query (raw F0 7E 48) or the
     * software-state request (an editor frame whose command is [ADDR_SOFTWARE_STATE]); the app answers neither.
     * Any other editor frame is a queued app reply (INFO/LIST/GET...) and must not count.
     */
    fun probe(transport: Transport, tries: Int = 3, gapMs: Long = 250, log: (String) -> Unit = {}): Boolean {
        val query = Sysex.packets(Sysex.message(ADDR_SOFTWARE_STATE), Sysex.FLAG_REQ)
        val rx = Sysex.Reassembler()
        repeat(tries) {
            for (p in query) transport.send(p)
            transport.send(MSG_QUERY)
            val deadline = System.currentTimeMillis() + gapMs
            while (System.currentTimeMillis() < deadline) {
                val m = transport.receive(20) ?: continue
                if (m.size >= 3 && (m[0].toInt() and 0xFF) == 0xF0 && (m[1].toInt() and 0xFF) == 0x7E &&
                    (m[2].toInt() and 0xFF) == 0x48) return true
                rx.feed(m)?.let { if (it.cmd == ADDR_SOFTWARE_STATE) return true }
            }
        }
        return false
    }

    /** app -> bootloader: the editor's "update firmware", the pedal reboots */
    fun requestJump(transport: Transport) {
        for (p in Sysex.packets(Sysex.message(CMD_SYS_JUMP), Sysex.FLAG_DATA)) transport.send(p)
    }

    /** after a jump: reopen the port until the bootloader answers (the pedal re-enumerates) */
    fun waitBootloader(
        ports: MidiPorts,
        name: String,
        timeoutMs: Long = 25_000,
        cancel: () -> Boolean = { false },
        log: (String) -> Unit = {},
        sleep: (Long) -> Unit = { Thread.sleep(it) },
    ): Transport? {
        val t0 = System.currentTimeMillis()
        sleep(1000)
        while (System.currentTimeMillis() - t0 < timeoutMs) {
            if (cancel()) return null
            val transport = try {
                ports.open(name)
            } catch (e: Exception) {
                log("port still unavailable: ${e.message}")
                sleep(500)
                continue
            }
            try {
                if (probe(transport, log = log)) return transport
                log("$name opened but did not answer as the bootloader")
            } catch (_: Exception) {
            }
            transport.close()
            sleep(500)
        }
        throw UpdateException("py.up_not_back")
    }

    /** drives an Updater on an open port: the pedal's messages as they come, the timer every 500 ms */
    fun run(
        transport: Transport,
        up: Updater,
        cancel: () -> Boolean = { false },
        clock: () -> Long = { System.currentTimeMillis() },
    ): Updater {
        up.start()
        var nextTick = clock() + (TICK * 1000).toLong()
        while (!(up.finished || up.failed)) {
            if (cancel()) {
                up.cancel()
                break
            }
            var got = false
            while (true) {
                val m = transport.receive(5) ?: break
                got = true
                up.onMessage(m)
                if (up.finished || up.failed) break
            }
            val now = clock()
            if (now >= nextTick) {
                up.tick()
                nextTick = maxOf(nextTick + (TICK * 1000).toLong(), now)
            }
            if (!got) Thread.sleep(1)
        }
        if (up.failed) throw UpdateException(up.error ?: "the update failed")
        return up
    }
}
