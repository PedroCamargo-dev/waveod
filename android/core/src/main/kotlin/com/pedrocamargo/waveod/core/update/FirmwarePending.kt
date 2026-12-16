package com.pedrocamargo.waveod.core.update

import java.io.File
import kotlinx.serialization.json.Json
import kotlinx.serialization.json.JsonNull
import kotlinx.serialization.json.JsonPrimitive
import kotlinx.serialization.json.buildJsonObject
import kotlinx.serialization.json.contentOrNull
import kotlinx.serialization.json.jsonObject
import kotlinx.serialization.json.put

/**
 * The update that did not finish yet (docs/superpowers/specs/2026-12-15-firmware-pelo-app-design.md): the .bin, the
 * .wvbak taken before the reboot and the pedal's version at that time, written before the jump so the app can
 * finish the job after a failure (even a restart). Lives in the app's `filesDir/updates`.
 */
object FirmwarePending {
    data class Pending(val file: String, val backup: String?, val pedalVersion: String, val created: String)

    const val JSON = "pending.json"
    const val BACKUP = "pending.wvbak"

    private val json = Json { ignoreUnknownKeys = true }

    fun backupFile(dir: File): File = File(dir, BACKUP)

    fun load(dir: File): Pending? {
        val f = File(dir, JSON)
        if (!f.isFile) return null
        return try {
            val o = json.parseToJsonElement(f.readText()).jsonObject
            Pending(
                file = (o["file"] as? JsonPrimitive)?.contentOrNull ?: return null,
                backup = (o["backup"] as? JsonPrimitive)?.contentOrNull,
                pedalVersion = (o["pedal_version"] as? JsonPrimitive)?.contentOrNull.orEmpty(),
                created = (o["created"] as? JsonPrimitive)?.contentOrNull.orEmpty(),
            )
        } catch (_: Exception) {
            null
        }
    }

    fun save(dir: File, p: Pending) {
        dir.mkdirs()
        val text = buildJsonObject {
            put("file", p.file)
            put("backup", p.backup?.let { JsonPrimitive(it) } ?: JsonNull)
            put("pedal_version", p.pedalVersion)
            put("created", p.created)
        }.toString()
        val tmp = File(dir, "$JSON.tmp")
        tmp.writeText(text)
        val dest = File(dir, JSON)
        if (!tmp.renameTo(dest)) {
            tmp.copyTo(dest, overwrite = true)
            tmp.delete()
        }
    }

    /** the flash and its restore are done: the record and the backup go */
    fun clear(dir: File) {
        File(dir, JSON).delete()
        File(dir, "$JSON.tmp").delete()
        backupFile(dir).delete()
    }

    fun hasFile(p: Pending): Boolean = File(p.file).isFile

    fun hasBackup(p: Pending): Boolean = p.backup?.let { File(it).isFile } == true
}
