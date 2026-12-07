package com.pedrocamargo.waveod.app.bridge

import kotlinx.serialization.json.JsonObject

/** The app's own update (G5): the release found by the last check, its download and the installer. */
interface AppUpdates {
    /** the newest release newer than this app, or null when there is none (or the feed cannot be read) */
    fun check(): JsonObject?

    /** download the APK found by check(), verify its SHA-256 and open the system installer */
    fun install(): JsonObject

    /** the download's progress for the page's box, or null when idle */
    fun progress(): JsonObject?
}
