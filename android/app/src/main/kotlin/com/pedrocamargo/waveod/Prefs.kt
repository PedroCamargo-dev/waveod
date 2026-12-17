package com.pedrocamargo.waveod

import android.content.Context
import com.pedrocamargo.waveod.app.bridge.Settings
import com.pedrocamargo.waveod.core.update.FirmwareRelease
import kotlinx.serialization.json.Json
import kotlinx.serialization.json.jsonObject

class Prefs(context: Context) : Settings {
    private val sp = context.getSharedPreferences("waveod", Context.MODE_PRIVATE)
    private val json = Json { ignoreUnknownKeys = true }

    override fun prefsJson(): String = sp.getString("prefs", "{}") ?: "{}"

    override fun setPrefsJson(changesJson: String) {
        val base = try { json.parseToJsonElement(prefsJson()).jsonObject } catch (_: Exception) { emptyMap() }
        val changes = try { json.parseToJsonElement(changesJson).jsonObject } catch (_: Exception) { emptyMap() }
        val obj = kotlinx.serialization.json.buildJsonObject {
            (base + changes).forEach { (k, v) -> put(k, v) }
        }
        sp.edit().putString("prefs", obj.toString()).apply()
    }

    override fun language(): String = sp.getString("language", "en") ?: "en"

    override fun setLanguage(code: String) {
        sp.edit().putString("language", code).apply()
        val change = kotlinx.serialization.json.buildJsonObject {
            put("language", kotlinx.serialization.json.JsonPrimitive(code))
        }
        setPrefsJson(change.toString())
    }

    /** the build the firmware card offers: official/lite unless the person chose the full one */
    fun firmwareBuild(): FirmwareRelease.Build =
        FirmwareRelease.Build.entries.firstOrNull { it.wire == sp.getString("firmwareBuild", null) }
            ?: FirmwareRelease.Build.LITE

    fun setFirmwareBuild(build: FirmwareRelease.Build) {
        sp.edit().putString("firmwareBuild", build.wire).apply()
    }
}
