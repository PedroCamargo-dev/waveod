package com.pedrocamargo.waveod.usb

import android.content.Context
import android.media.midi.MidiDeviceInfo
import android.media.midi.MidiManager
import android.util.Log
import com.pedrocamargo.waveod.core.link.MidiPorts
import com.pedrocamargo.waveod.core.link.PortBusyException
import com.pedrocamargo.waveod.core.transport.Transport

@Suppress("DEPRECATION")
class AndroidMidiPorts(context: Context) : MidiPorts {
    private val manager = context.getSystemService(Context.MIDI_SERVICE) as? MidiManager

    private fun nameOf(info: MidiDeviceInfo): String? {
        val p = info.properties
        return p.getString(MidiDeviceInfo.PROPERTY_NAME)
            ?: p.getString(MidiDeviceInfo.PROPERTY_PRODUCT)
            ?: p.getString(MidiDeviceInfo.PROPERTY_MANUFACTURER)
    }

    override fun listOutputs(): List<String> {
        val m = manager ?: run { Log.i("waveod", "midi manager is null"); return emptyList() }
        val devices = m.devices
        Log.i("waveod", "midi devices ${devices.size}: " + devices.joinToString {
            "${nameOf(it)} out=${it.outputPortCount} in=${it.inputPortCount}"
        })
        return devices.filter { it.outputPortCount > 0 }
            .mapNotNull { nameOf(it) }
    }

    override fun open(name: String): Transport {
        val m = manager ?: throw PortBusyException("MIDI is not available on this device")
        val info = m.devices.firstOrNull { it.outputPortCount > 0 && nameOf(it) == name }
            ?: throw PortBusyException("MIDI device not found: $name")
        return UsbMidiTransport(m, info)
    }
}
