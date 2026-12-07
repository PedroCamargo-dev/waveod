package com.pedrocamargo.waveod.core.audio

import com.pedrocamargo.waveod.core.protocol.PresetCodec
import kotlin.math.abs
import kotlin.math.log10
import kotlin.math.pow
import kotlin.math.sin
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test

class LevelTest {
    private fun near(a: Double?, b: Double, tol: Double) = a != null && abs(a - b) <= tol

    private fun tone(db: Double, seconds: Double, f: Double = 997.0): FloatArray {
        val a = 10.0.pow(db / 20)
        return FloatArray((seconds * Level.RATE).toInt()) { i ->
            (a * sin(2 * Math.PI * f * i / Level.RATE)).toFloat()
        }
    }

    private fun loudness(left: FloatArray, right: FloatArray): Double? {
        val m = Level.KMeter()
        var i = 0
        while (i < left.size) {
            val n = minOf(4410, left.size - i)
            m.feed(left.copyOfRange(i, i + n), right.copyOfRange(i, i + n))
            i += n
        }
        return Level.integrated(m.subs)
    }

    @Test fun theFiltersAreBS1770sAt48kHz() {
        val (shelf, hp) = Level.kweight(48000)
        val wantS = doubleArrayOf(1.53512485958697, -2.69169618940638, 1.19839281085285, 1.0, -1.69065929318241, 0.73248077421585)
        val wantH = doubleArrayOf(1.0, -2.0, 1.0, 1.0, -1.99004745483398, 0.99007225036621)
        val gotS = shelf.b + shelf.a
        val gotH = hp.b + hp.a
        for (i in wantS.indices) assertEquals("shelf $i", wantS[i], gotS[i], 1e-8)
        for (i in wantH.indices) assertEquals("hp $i", wantH[i], gotH[i], 1e-8)
    }

    @Test fun knownTonesGiveTheStandardLoudness() {
        val x = tone(-20.0, 5.0)
        val z = FloatArray(x.size)
        assertTrue("one channel: ${loudness(x, z)}", near(loudness(x, z), -23.0, 0.05))
        assertTrue("both channels: ${loudness(x, x)}", near(loudness(x, x), -20.0, 0.05))
        assertNull(Level.integrated(List(50) { 0.0 }))
    }

    @Test fun theRelativeGateLeavesQuietPartsOut() {
        val x = tone(-20.0, 5.0)
        val z = FloatArray(x.size)
        val one = loudness(x, z)!!
        val edge = one + 10 * log10(48.5 / 50)
        assertTrue("silence after it: ${loudness(x + z, z + z)}", near(loudness(x + z, z + z), edge, 0.01))
        val quiet = tone(-50.0, 5.0)
        assertTrue("30 dB under: ${loudness(x + quiet, z + z)}", near(loudness(x + quiet, z + z), edge, 0.01))
        val close = tone(-24.0, 5.0)
        val both = loudness(x + close, z + z)
        val want = -0.691 + 10 * log10((10.0.pow((one + 0.691) / 10) + 10.0.pow((one - 4 + 0.691) / 10)) / 2)
        assertTrue("4 dB under counts: $both (want $want)", near(both, want, 0.05))
    }

    @Test fun theCaptureWindowMeasuresWhatWasFed() {
        val x = tone(-20.0, 5.0)
        val z = FloatArray(44100)
        val cap = Level.MeterCapture()
        cap.feed(z, z)
        cap.begin()
        var i = 0
        while (i < x.size) {
            val n = minOf(1024, x.size - i)
            cap.feed(x.copyOfRange(i, i + n), x.copyOfRange(i, i + n))
            i += n
        }
        val (loud, peak) = cap.end()
        assertTrue("window $loud", near(loud, -20.0, 0.05))
        assertTrue("peak $peak", near(peak, -20.0, 0.01))
        val short = cap.momentary()
        assertTrue("short-term $short", near(short, -20.0, 0.05))
        repeat(5) { i ->
            cap.feed(x, x)
        }
        assertTrue("outside a window only the last seconds are kept (${cap.meter.subs.size})",
            cap.meter.subs.size <= 4 * Level.SHORT)
    }

    @Test fun aLongWindowAndTheWaitForQuiet() {
        val cap = Level.MeterCapture()
        val loud26 = tone(-20.0, 26.0)
        cap.begin()
        var i = 0
        while (i < loud26.size) {
            val n = minOf(1024, loud26.size - i)
            cap.feed(loud26.copyOfRange(i, i + n), loud26.copyOfRange(i, i + n))
            i += n
        }
        val (loud, _) = cap.end()
        assertTrue("26 s window: $loud", near(loud, -20.0, 0.05))
        var slept = 0.0
        val silence = FloatArray(4410)
        val quiet = cap.waitQuiet { s ->
            slept += s
            cap.feed(silence, silence)
        }
        assertTrue("quiet seen after $slept s", quiet && slept < 1.0)
    }

    @Test fun planSecondsMatchesThePythonPlan() {
        val p = Level.planSeconds(Level.ReampInfo(44100 * 2, 0, 44100 * 2), 3)
        assertEquals(2.0, p.loop, 0.001)
        assertEquals(4.0, p.window, 0.001)
        assertEquals(20.4, p.total, 0.001)
    }

    @Test fun thePresetVolumeIsReadAndWritten() {
        val p = PresetCodec.decode(
            PresetCodec(1, 0, mutableListOf(PresetCodec.MAIN to byteArrayOf(50, 0, 120, 0, 0, 0, 0) + ByteArray(12))).encode()
        )
        assertEquals(50, p.volume)
        p.volume = 44
        assertEquals(44, p.volume)
        p.volume = 250
        assertEquals(100, p.volume)
    }
}
