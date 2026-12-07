package com.pedrocamargo.waveod.usb

import android.media.midi.MidiDevice
import android.media.midi.MidiDeviceInfo
import android.media.midi.MidiInputPort
import android.media.midi.MidiManager
import android.media.midi.MidiOutputPort
import android.media.midi.MidiReceiver
import com.pedrocamargo.waveod.core.link.PortBusyException
import com.pedrocamargo.waveod.core.transport.PortError
import com.pedrocamargo.waveod.core.transport.Transport
import android.util.Log
import java.io.IOException
import java.util.concurrent.ArrayBlockingQueue
import java.util.concurrent.CountDownLatch
import java.util.concurrent.TimeUnit

/** SysEx over one Android MIDI device (android.media.midi): input port sends, output port receives. */
class UsbMidiTransport(private val manager: MidiManager, private val info: MidiDeviceInfo) : Transport {
    private val queue = ArrayBlockingQueue<ByteArray>(64)
    private val stream = SysexStream()
    private val latch = CountDownLatch(1)
    private var device: MidiDevice? = null
    private var input: MidiInputPort? = null
    private var output: MidiOutputPort? = null
    @Volatile private var cancelled = false

    private val receiver = object : MidiReceiver() {
        override fun onSend(msg: ByteArray, offset: Int, count: Int, timestamp: Long) {
            for (packet in stream.feed(msg, offset, count)) queue.offer(packet)
        }
    }

    override val name: String =
        info.properties.getString(MidiDeviceInfo.PROPERTY_NAME) ?: info.toString()

    init {
        manager.openDevice(info, { d ->
            if (d == null || cancelled) {
                try { d?.close() } catch (_: Exception) {}
                latch.countDown()
                return@openDevice
            }
            try {
                device = d
                input = d.openInputPort(0)
                output = d.openOutputPort(0)
                output?.connect(receiver)
            } catch (e: Exception) {
                close()
            } finally {
                latch.countDown()
            }
        }, null)
        val opened = latch.await(3, TimeUnit.SECONDS)
        if (!opened || device == null || input == null || output == null) {
            Log.i("waveod", "midi open failed name=$name opened=$opened device=${device != null} in=${input != null} out=${output != null}")
            close()
            throw PortBusyException("cannot open MIDI device $name")
        }
        Log.i("waveod", "midi open ok name=$name")
    }

    override fun send(packet: ByteArray) {
        try {
            Log.i("waveod", "midi send ${packet.size} bytes")
            input?.onSend(packet, 0, packet.size, -1)
        } catch (e: Exception) {
            throw PortError("cannot send to $name: ${e.message}", e)
        }
    }

    override fun receive(timeoutMs: Long): ByteArray? {
        val packet = if (timeoutMs == 0L) queue.poll() else queue.poll(timeoutMs, TimeUnit.MILLISECONDS)
        if (packet != null) Log.i("waveod", "midi recv ${packet.size} bytes")
        return packet
    }

    override fun close() {
        cancelled = true
        try { output?.disconnect(receiver) } catch (_: Exception) {}
        try { input?.close() } catch (_: Exception) {}
        try { output?.close() } catch (_: Exception) {}
        try { device?.close() } catch (_: IOException) {} catch (_: Exception) {}
        device = null
        input = null
        output = null
    }
}
