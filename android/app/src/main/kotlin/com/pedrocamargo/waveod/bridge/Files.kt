package com.pedrocamargo.waveod.app.bridge

/** The Android document picker/saver (SAF): imports are copied into the cache, exports are written to the URI. */
interface Files {
    data class Picked(val path: String, val name: String)

    fun pick(mime: String = "*/*"): Picked?
    fun save(suggestedName: String, mime: String, bytes: ByteArray): String?

    /** ask where to save, then build the bytes from the chosen name (a .wvp or a .wvpack, by its extension) */
    fun saveAs(suggestedName: String, mime: String, build: (String) -> ByteArray): String? =
        save(suggestedName, mime, build(suggestedName))
}
