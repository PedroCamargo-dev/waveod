package com.pedrocamargo.waveod.app.bridge

import com.pedrocamargo.waveod.core.protocol.PresetCodec
import java.io.ByteArrayOutputStream
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale
import java.util.zip.ZipEntry
import java.util.zip.ZipInputStream
import java.util.zip.ZipOutputStream
import kotlinx.serialization.json.Json
import kotlinx.serialization.json.JsonArray
import kotlinx.serialization.json.JsonObject
import kotlinx.serialization.json.JsonPrimitive
import kotlinx.serialization.json.buildJsonObject
import kotlinx.serialization.json.int
import kotlinx.serialization.json.jsonArray
import kotlinx.serialization.json.jsonObject
import kotlinx.serialization.json.jsonPrimitive
import kotlinx.serialization.json.put

/**
 * The `.wvbak` archive: the presets the pedal holds (its own and the original ones) plus the global control table.
 * Used by the backup button and by the firmware update, which backs up before flashing and restores afterwards.
 */
object BackupArchive {
    data class Built(val data: ByteArray, val presets: Int, val global: Boolean)

    /** ISO like the Studio's `LocalDateTime`; `java.time` is API 26 and the app runs from Android 6 (API 23) */
    private fun stamp(): String = SimpleDateFormat("yyyy-MM-dd'T'HH:mm:ss", Locale.US).format(Date())
    private val json = Json { ignoreUnknownKeys = true }

    fun build(backend: Backend): Built {
        val entries = backend.presets().filter { it.place == 0 || (it.place == 1 && it.origin != 2) }
        val out = ByteArrayOutputStream()
        val items = mutableListOf<kotlinx.serialization.json.JsonElement>()
        var global = false
        ZipOutputStream(out).use { z ->
            val glob = try { backend.globalControlsChunk() } catch (_: Exception) { ByteArray(0) }
            if (glob.isNotEmpty()) {
                z.putNextEntry(ZipEntry("global_controls.wvc")); z.write(glob); z.closeEntry()
                global = true
            }
            for (e in entries) {
                val data = backend.presetData(e.index)
                val file = "presets/%03d.wvp".format(e.index)
                z.putNextEntry(ZipEntry(file)); z.write(data); z.closeEntry()
                items += buildJsonObject {
                    put("index", JsonPrimitive(e.index)); put("label", JsonPrimitive(PresetCodec.label(e.index)))
                    put("name", JsonPrimitive(e.name))
                    put("place", JsonPrimitive(if (e.place == 0) "waveod" else "original"))
                    put("file", JsonPrimitive(file))
                }
            }
            val manifest = buildJsonObject {
                put("format", JsonPrimitive("waveod-backup")); put("version", JsonPrimitive(1))
                put("created", JsonPrimitive(stamp()))
                put("firmware", JsonPrimitive(backend.hello().version))
                put("presets", JsonArray(items))
                if (global) put("global_controls", buildJsonObject {
                    put("file", JsonPrimitive("global_controls.wvc"))
                    put("links", JsonPrimitive(0))
                })
            }
            z.putNextEntry(ZipEntry("manifest.json"))
            z.write(manifest.toString().toByteArray())
            z.closeEntry()
        }
        return Built(out.toByteArray(), entries.size, global)
    }

    fun restore(backend: Backend, data: ByteArray): Int {
        val (entries, manifest) = entries(data)
        val m = manifest ?: throw IllegalArgumentException("not a waveod backup (manifest.json is missing)")
        if ((m["format"] as? JsonPrimitive)?.content != "waveod-backup")
            throw IllegalArgumentException("not a waveod backup")
        var count = 0
        for (e in (m["presets"] as? JsonArray).orEmpty()) {
            val o = e.jsonObject
            val index = o["index"]!!.jsonPrimitive.int
            val file = o["file"]!!.jsonPrimitive.content
            val body = entries[file] ?: throw IllegalArgumentException("backup entry $file is missing")
            PresetCodec.decode(body)
            backend.putPreset(index, body)
            count++
        }
        (m["global_controls"] as? JsonObject)?.let { g ->
            val file = (g["file"] as? JsonPrimitive)?.content ?: "global_controls.wvc"
            entries[file]?.let { backend.writeGlobalControlsChunk(it) }
        }
        return count
    }

    private fun entries(data: ByteArray): Pair<Map<String, ByteArray>, JsonObject?> {
        val entries = mutableMapOf<String, ByteArray>()
        ZipInputStream(data.inputStream()).use { z ->
            while (true) {
                val e = z.nextEntry ?: break
                entries[e.name] = z.readBytes()
            }
        }
        val manifest = entries["manifest.json"]?.let {
            json.parseToJsonElement(it.toString(Charsets.UTF_8)).jsonObject
        }
        return entries to manifest
    }
}
