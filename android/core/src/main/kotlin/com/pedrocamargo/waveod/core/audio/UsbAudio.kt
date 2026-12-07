package com.pedrocamargo.waveod.core.audio

import kotlinx.serialization.json.JsonObject

/**
 * The pedal's USB audio: playback 3 into the chain (4 channels) and recording 3 / 4 back (6 channels). The app
 * implements it with AudioTrack/AudioRecord; the backend uses it for re-amping and for the levelling.
 */
interface UsbAudio {
    /** available (a 4-channel output was found), playing, pos, level, error, and the capture's out state */
    fun state(): JsonObject

    /** state plus the loaded file: name, frames, rate, start, end, gain_db, peak, overview */
    fun info(): JsonObject

    fun begin(name: String, frames: Int)
    fun chunk(base64: String)
    fun end(): JsonObject
    fun play(on: Boolean): JsonObject
    fun seek(pos: Int): JsonObject
    fun region(start: Int, end: Int): JsonObject
    fun gain(db: Double): JsonObject

    /** open/close the pedal's recording (the levelling's meter); idempotent */
    fun startCapture()
    fun closeCapture()
    fun capturing(): Boolean
    fun meter(): Level.MeterCapture
    fun reampInfo(): Level.ReampInfo
}
