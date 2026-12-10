package com.pedrocamargo.waveod.audio

import android.Manifest
import android.app.Activity
import android.content.Context
import android.content.pm.PackageManager
import android.media.AudioDeviceInfo
import android.media.AudioFormat
import android.media.AudioManager
import android.media.AudioRecord
import android.media.AudioTrack
import com.pedrocamargo.waveod.core.audio.Level
import com.pedrocamargo.waveod.core.audio.UsbAudio
import java.io.ByteArrayOutputStream
import java.io.File
import java.nio.ByteBuffer
import java.nio.ByteOrder
import kotlin.math.abs
import kotlin.math.ceil
import kotlin.math.max
import kotlin.math.min
import kotlin.math.pow
import kotlin.math.round
import kotlinx.serialization.json.Json
import kotlinx.serialization.json.JsonArray
import kotlinx.serialization.json.JsonObject
import kotlinx.serialization.json.JsonPrimitive
import kotlinx.serialization.json.buildJsonObject
import kotlinx.serialization.json.double
import kotlinx.serialization.json.int
import kotlinx.serialization.json.jsonObject
import kotlinx.serialization.json.jsonPrimitive
import kotlinx.serialization.json.put

/**
 * The pedal's USB audio on Android: playback 3 (of four channels) into the chain with AudioTrack, and the chain's
 * recording 3 / 4 (of six) back with AudioRecord for the loudness meter. In 2-in/2-out mode the 4-channel output
 * and the 6-channel input are not there, and every call answers with the reason instead of opening anything.
 */
class AndroidUsbAudio(context: Context, private val dir: File) : UsbAudio {
    private companion object {
        const val FADE = 220
        const val BLOCK = Level.BLOCK
        const val LIMIT = 0.999
        const val DECAY = 0.85
        const val MIN_REGION = Level.RATE / 10
        const val MAX_SECONDS = 300
        const val IN_5POINT1 = 0xFC            // AUDIO_CHANNEL_IN_5POINT1, not in the public AudioFormat
        const val RECORD_REQUEST = 4901
        val HINTS = listOf("matribox", "qme", "sonicake", "waveod")
    }

    private val appContext = context.applicationContext
    private val activity = context as? Activity
    private val manager = context.getSystemService(AudioManager::class.java)
    private val lock = Any()
    private val capture = Level.MeterCapture()

    private var mono = FloatArray(0)
    private var name = ""
    private var start = 0
    private var end = 0
    private var pos = 0
    private var gainDb = 0.0
    private var gain = 1.0
    private var peakFile = 0.0
    private var level = 0.0
    private var error = ""
    private var restored = false
    private var upload: Upload? = null

    private var track: AudioTrack? = null
    private var playback: Thread? = null
    @Volatile private var playing = false

    private var record: AudioRecord? = null
    private var captureThread: Thread? = null
    @Volatile private var captureError = ""

    private data class Upload(val name: String, val frames: Int, val bytes: ByteArrayOutputStream)
    private data class Devices(val out: AudioDeviceInfo?, val input: AudioDeviceInfo?, val seen: Boolean)

    private fun isPedal(d: AudioDeviceInfo): Boolean {
        val n = d.productName.toString().lowercase()
        return HINTS.any { n.contains(it) }
    }

    private fun devices(): Devices {
        val outs = manager.getDevices(AudioManager.GET_DEVICES_OUTPUTS)
        val ins = manager.getDevices(AudioManager.GET_DEVICES_INPUTS)
        val pedalOuts = outs.filter { isPedal(it) }
        val out = pedalOuts.firstOrNull { it.channelCounts.contains(4) }
            ?: outs.firstOrNull { it.type == AudioDeviceInfo.TYPE_USB_DEVICE && it.channelCounts.contains(4) }
        val input = ins.filter { isPedal(it) }.firstOrNull { it.channelCounts.contains(6) }
            ?: ins.firstOrNull {
                (it.type == AudioDeviceInfo.TYPE_USB_DEVICE || it.type == AudioDeviceInfo.TYPE_USB_HEADSET) &&
                    it.channelCounts.contains(6)
            }
        val seen = pedalOuts.isNotEmpty() || ins.any { isPedal(it) }
        return Devices(out, input, seen)
    }

    private fun noOutput(): String = if (devices().seen) "studio.reamp.two_two" else "py.reamp_no_port"

    // ------------------------------------------------------------------ what the page reads
    override fun state(): JsonObject {
        restore()
        val d = devices()
        val msg = when {
            d.out == null -> if (error.isEmpty()) noOutput() else error
            else -> error
        }
        return buildJsonObject {
            put("available", JsonPrimitive(d.out != null))
            put("playing", JsonPrimitive(playing))
            put("pos", JsonPrimitive(pos))
            put("level", JsonPrimitive(round(level * 10_000) / 10_000.0))
            put("error", JsonPrimitive(msg))
            put("out", outJson())
        }
    }

    private fun outJson(): JsonObject {
        val short = capture.shortTerm()
        val mom = capture.momentary()
        val peak = capture.peakDb()
        return buildJsonObject {
            put("on", JsonPrimitive(record != null))
            put("short", short?.let { JsonPrimitive(round(it * 10) / 10) } ?: kotlinx.serialization.json.JsonNull)
            put("momentary", mom?.let { JsonPrimitive(round(it * 10) / 10) } ?: kotlinx.serialization.json.JsonNull)
            put("peak", peak?.let { JsonPrimitive(round(it * 10) / 10) } ?: kotlinx.serialization.json.JsonNull)
            put("error", JsonPrimitive(captureError))
        }
    }

    override fun info(): JsonObject {
        restore()
        val n = mono.size
        val step = if (n == 0) 1 else max(1, ceil(n / 800.0).toInt())
        var overview = mutableListOf<JsonArray>()
        var a = 0
        while (a < n) {
            val to = min(n, a + step)
            var lo = mono[a].toDouble()
            var hi = lo
            for (i in a until to) {
                lo = min(lo, mono[i].toDouble())
                hi = max(hi, mono[i].toDouble())
            }
            overview += JsonArray(listOf(
                JsonPrimitive(round(lo * 1000) / 1000), JsonPrimitive(round(hi * 1000) / 1000),
            ))
            a = to
        }
        return buildJsonObject {
            put("available", JsonPrimitive(devices().out != null))
            put("playing", JsonPrimitive(playing))
            put("pos", JsonPrimitive(pos))
            put("level", JsonPrimitive(round(level * 10_000) / 10_000.0))
            put("error", JsonPrimitive(error))
            put("out", outJson())
            put("name", JsonPrimitive(name))
            put("frames", JsonPrimitive(n))
            put("rate", JsonPrimitive(Level.RATE))
            put("start", JsonPrimitive(start))
            put("end", JsonPrimitive(end))
            put("gain_db", JsonPrimitive(gainDb))
            put("peak", JsonPrimitive(round(peakFile * 1000) / 1000))
            put("overview", JsonArray(overview))
        }
    }

    // ------------------------------------------------------------------ the file, sent by the page
    override fun begin(name: String, frames: Int) {
        if (frames <= 0) throw IllegalArgumentException("py.reamp_empty")
        if (frames > MAX_SECONDS * Level.RATE) throw IllegalArgumentException("py.reamp_too_long")
        upload = Upload(name.take(120), frames, ByteArrayOutputStream(frames * 4))
    }

    override fun chunk(base64: String) {
        val up = upload ?: throw IllegalStateException("py.reamp_empty")
        val bytes = android.util.Base64.decode(base64, android.util.Base64.DEFAULT)
        synchronized(up) { up.bytes.write(bytes) }
    }

    override fun end(): JsonObject {
        val up = upload ?: throw IllegalStateException("py.reamp_empty")
        upload = null
        val bytes = up.bytes.toByteArray()
        if (bytes.size != up.frames * 4) throw IllegalArgumentException("py.reamp_empty")
        val buf = ByteBuffer.wrap(bytes).order(ByteOrder.LITTLE_ENDIAN)
        val samples = FloatArray(up.frames) { buf.getFloat() }
        setFile(up.name, samples)
        save(samples = true)
        return info()
    }

    private fun setFile(name: String, samples: FloatArray) {
        var peak = 0.0
        for (v in samples) peak = max(peak, abs(v.toDouble()))
        synchronized(lock) {
            mono = samples
            this.name = name
            peakFile = peak
            start = 0
            end = samples.size
            pos = 0
        }
    }

    // ------------------------------------------------------------------ the loop
    override fun play(on: Boolean): JsonObject {
        restore()
        if (!on) {
            closeTrack()
            return state()
        }
        if (playing) return state()
        if (mono.isEmpty()) throw IllegalStateException("py.reamp_empty")
        val dev = devices().out ?: throw IllegalStateException(noOutput())
        val trk = openTrack(dev)
        error = ""
        level = 0.0
        synchronized(lock) { pos = start }
        track = trk
        playing = true
        try {
            trk.play()
        } catch (e: Exception) {
            playing = false
            trk.release()
            track = null
            throw IllegalStateException("py.reamp_open")
        }
        playback = Thread {
            val buf = FloatArray(BLOCK * 4)
            try {
                while (playing) {
                    val seg = take(BLOCK)
                    java.util.Arrays.fill(buf, 0f)
                    for (i in 0 until BLOCK) buf[i * 4 + 2] = seg[i]
                    val n = trk.write(buf, 0, buf.size, AudioTrack.WRITE_BLOCKING)
                    if (n < 0) {
                        error = "py.reamp_lost"
                        break
                    }
                }
            } catch (_: Exception) {
                error = "py.reamp_lost"
            }
        }.apply { name = "waveod-reamp"; start() }
        return state()
    }

    private fun openTrack(dev: AudioDeviceInfo): AudioTrack {
        val format = AudioFormat.Builder()
            .setEncoding(AudioFormat.ENCODING_PCM_FLOAT)
            .setSampleRate(Level.RATE)
            .setChannelMask(AudioFormat.CHANNEL_OUT_QUAD)
            .build()
        val size = max(BLOCK * 4 * 4 * 4, 64 * 1024)
        val trk = AudioTrack.Builder()
            .setAudioFormat(format)
            .setBufferSizeInBytes(size)
            .setTransferMode(AudioTrack.MODE_STREAM)
            .build()
        if (trk.state != AudioTrack.STATE_INITIALIZED) {
            trk.release()
            throw IllegalStateException("py.reamp_open")
        }
        if (!trk.setPreferredDevice(dev)) {
            trk.release()
            throw IllegalStateException("py.reamp_no_port")
        }
        return trk
    }

    private fun closeTrack() {
        playing = false
        val trk = track
        track = null
        if (trk != null) {
            try { trk.pause() } catch (_: Exception) {}
            try { trk.flush() } catch (_: Exception) {}
            try { trk.stop() } catch (_: Exception) {}
            try { trk.release() } catch (_: Exception) {}
        }
        try { playback?.join(500) } catch (_: InterruptedException) {}
        playback = null
        level = 0.0
    }

    /** the next frames of the loop, faded at its ends, times the gain, clipped; the meter follows */
    private fun take(frames: Int): FloatArray {
        val out = FloatArray(frames)
        synchronized(lock) {
            val a = start
            val b = end
            var p = pos
            var n = 0
            while (n < frames && b > a) {
                val k = min(frames - n, b - p)
                for (i in 0 until k) {
                    var v = mono[p + i]
                    if (p < a + FADE || p + k > b - FADE) {
                        val f = minOf(1.0, (p + i - a + 1).toDouble() / FADE, (b - p - i).toDouble() / FADE)
                        v = (v * f).toFloat()
                    }
                    out[n + i] = v
                }
                p += k
                n += k
                if (p >= b) p = a
            }
            pos = p
        }
        val g = gain
        if (g != 1.0 || peakFile > LIMIT) {
            for (i in out.indices) out[i] = (g * out[i]).coerceIn(-LIMIT, LIMIT).toFloat()
        }
        var peak = 0.0
        for (v in out) peak = max(peak, abs(v.toDouble()))
        level = max(peak, level * DECAY)
        return out
    }

    override fun seek(pos: Int): JsonObject {
        synchronized(lock) { this.pos = pos.coerceIn(start, end - 1) }
        return state()
    }

    override fun region(start: Int, end: Int): JsonObject {
        synchronized(lock) {
            val n = mono.size
            if (n > 0) {
                this.start = if (n <= MIN_REGION) 0 else start.coerceIn(0, n - MIN_REGION)
                this.end = if (n <= MIN_REGION) n else end.coerceIn(this.start + MIN_REGION, n)
                if (this.pos !in this.start until this.end) this.pos = this.start
            }
        }
        save()
        return info()
    }

    override fun gain(db: Double): JsonObject {
        gainDb = db.coerceIn(-30.0, 12.0)
        gain = 10.0.pow(gainDb / 20)
        save()
        return state()
    }

    // ------------------------------------------------------------------ the recording and the meter
    override fun startCapture() {
        if (record != null) return
        val d = devices()
        val dev = d.input ?: throw IllegalStateException(if (d.seen) "studio.reamp.two_two" else "py.level_no_input")
        // Since Android 6 the recording permission is granted at run time, not by the manifest alone. Ask for it and
        // say why the meter did not open; the next tap goes through once the user allows it.
        if (appContext.checkSelfPermission(Manifest.permission.RECORD_AUDIO) != PackageManager.PERMISSION_GRANTED) {
            activity?.runOnUiThread {
                activity.requestPermissions(arrayOf(Manifest.permission.RECORD_AUDIO), RECORD_REQUEST)
            }
            throw IllegalStateException("py.level_perm")
        }
        val rec = try {
            val format = AudioFormat.Builder()
                .setEncoding(AudioFormat.ENCODING_PCM_FLOAT)
                .setSampleRate(Level.RATE)
                .setChannelMask(IN_5POINT1)
                .build()
            val min = AudioRecord.getMinBufferSize(Level.RATE, IN_5POINT1, AudioFormat.ENCODING_PCM_FLOAT)
            AudioRecord.Builder()
                .setAudioFormat(format)
                .setBufferSizeInBytes(max(if (min > 0) min else 0, BLOCK * 6 * 4 * 4))
                .build()
        } catch (e: Exception) {
            throw IllegalStateException("py.level_open")
        }
        if (rec.state != AudioRecord.STATE_INITIALIZED) {
            rec.release()
            throw IllegalStateException("py.level_open")
        }
        if (!rec.setPreferredDevice(dev)) {
            rec.release()
            throw IllegalStateException("studio.reamp.two_two")
        }
        captureError = ""
        record = rec
        try {
            rec.startRecording()
        } catch (e: Exception) {
            record = null
            rec.release()
            throw IllegalStateException("py.level_open")
        }
        captureThread = Thread {
            val buf = FloatArray(BLOCK * Level.REC_CHANNELS)
            while (record === rec) {
                val n = rec.read(buf, 0, buf.size, AudioRecord.READ_BLOCKING)
                if (n <= 0) {
                    if (n < 0) captureError = "py.level_lost"
                    break
                }
                val frames = n / Level.REC_CHANNELS
                if (frames <= 0) continue
                val left = FloatArray(frames)
                val right = FloatArray(frames)
                for (i in 0 until frames) {
                    left[i] = buf[i * Level.REC_CHANNELS + Level.TAP[0]]
                    right[i] = buf[i * Level.REC_CHANNELS + Level.TAP[1]]
                }
                capture.feed(left, right)
            }
        }.apply { name = "waveod-capture"; start() }
    }

    override fun closeCapture() {
        val rec = record
        record = null
        if (rec != null) {
            try { rec.stop() } catch (_: Exception) {}
            try { rec.release() } catch (_: Exception) {}
        }
        try { captureThread?.join(500) } catch (_: InterruptedException) {}
        captureThread = null
    }

    override fun capturing(): Boolean = record != null

    override fun meter(): Level.MeterCapture = capture

    override fun reampInfo(): Level.ReampInfo {
        restore()
        return Level.ReampInfo(mono.size, start, end)
    }

    fun close() {
        closeTrack()
        closeCapture()
    }

    // ------------------------------------------------------------------ kept between runs
    private fun meta() = File(dir, "reamp.json")
    private fun raw() = File(dir, "reamp.f32")

    private fun save(samples: Boolean = false) {
        try {
            dir.mkdirs()
            if (samples) {
                val tmp = File(dir, "reamp.f32.tmp")
                ByteBuffer.allocate(mono.size * 4).order(ByteOrder.LITTLE_ENDIAN).apply {
                    for (v in mono) putFloat(v)
                }.array().let { tmp.writeBytes(it) }
                tmp.renameTo(raw())
            }
            val json = buildJsonObject {
                put("name", JsonPrimitive(name)); put("frames", JsonPrimitive(mono.size))
                put("start", JsonPrimitive(start)); put("end", JsonPrimitive(end))
                put("gain_db", JsonPrimitive(gainDb))
            }
            val tmp = File(dir, "reamp.json.tmp")
            tmp.writeText(json.toString())
            if (meta().exists()) meta().delete()
            tmp.renameTo(meta())
        } catch (_: Exception) {
            // only a convenience: the file can be loaded again
        }
    }

    private fun restore() {
        if (restored) return
        restored = true
        try {
            val m = Json.parseToJsonElement(meta().readText()).jsonObject
            val frames = m["frames"]!!.jsonPrimitive.int
            val bytes = raw().readBytes()
            if (frames <= 0 || bytes.size != frames * 4) return
            val buf = ByteBuffer.wrap(bytes).order(ByteOrder.LITTLE_ENDIAN)
            val samples = FloatArray(frames) { buf.getFloat() }
            setFile((m["name"] as? JsonPrimitive)?.content ?: "", samples)
            val s = (m["start"] as? JsonPrimitive)?.int ?: 0
            val e = (m["end"] as? JsonPrimitive)?.int ?: frames
            synchronized(lock) {
                start = s.coerceIn(0, frames - 1)
                end = e.coerceIn(start + 1, frames)
            }
            gainDb = ((m["gain_db"] as? JsonPrimitive)?.double ?: 0.0).coerceIn(-30.0, 12.0)
            gain = 10.0.pow(gainDb / 20)
        } catch (_: Exception) {
            // nothing kept, or a file that does not match: start empty
        }
    }

}
