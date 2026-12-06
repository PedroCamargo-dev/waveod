package com.pedrocamargo.waveod.core.transport

class TimeoutException(message: String) : RuntimeException(message)

/** Send one message and return the payload of the first reply with the wanted command (htmidi.transact). */
fun transact(
    t: Transport,
    cmd: Int,
    payload: ByteArray = ByteArray(0),
    flag: Int = Sysex.FLAG_REQ,
    want: Int? = null,
    timeoutMs: Long = 8000,
    gapMs: Long = 0,
): ByteArray? {
    while (t.receive(0) != null) { /* drop what the pedal queued while no app was reading */ }
    val pk = Sysex.packets(Sysex.message(cmd, payload), flag)
    for (p in pk) {
        t.send(p)
        if (gapMs > 0) Thread.sleep(gapMs)
    }
    if (want == null) return null
    val rx = Sysex.Reassembler()
    val deadline = System.nanoTime() + timeoutMs * 1_000_000
    while (true) {
        val left = (deadline - System.nanoTime()) / 1_000_000
        if (left <= 0) throw TimeoutException("no reply %#010x from the pedal".format(want))
        val p = t.receive(left)
        if (p != null) {
            val f = rx.feed(p) ?: continue
            if (f.flag == Sysex.FLAG_NAK) throw IllegalStateException(
                "pedal rejected the packet at offset ${f.offset} (NAK)")
            if (f.cmd == want) return f.payload
        } else {
            Thread.sleep(1)
        }
    }
}
