package com.pedrocamargo.waveod.usb

import android.content.Context
import android.media.midi.MidiDeviceInfo
import android.media.midi.MidiManager
import com.pedrocamargo.waveod.core.link.MidiPorts
import com.pedrocamargo.waveod.core.link.PortBusyException
import com.pedrocamargo.waveod.core.transport.Transport

@Suppress("DEPRECATION")
class AndroidMidiPorts(context: Context) : MidiPorts {
    private val manager = context.getSystemService(Context.MIDI_SERVICE) as? MidiManager

    override fun listOutputs(): List<String> {
        val m = manager ?: return emptyList()
        return m.devices.filter { it.outputPortCount > 0 }
            .mapNotNull { it.properties.getString(MidiDeviceInfo.PROPERTY_NAME) }
    }

    override fun open(name: String): Transport {
        val m = manager ?: throw PortBusyException("MIDI is not available on this device")
        val info = m.devices.firstOrNull {
            it.outputPortCount > 0 && it.properties.getString(MidiDeviceInfo.PROPERTY_NAME) == name
        } ?: throw PortBusyException("MIDI device not found: $name")
        return UsbMidiTransport(m, info)
    }
}
