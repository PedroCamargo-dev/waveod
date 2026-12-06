package com.pedrocamargo.waveod.app.bridge

import kotlinx.serialization.encodeToString
import kotlinx.serialization.json.Json
import kotlinx.serialization.json.JsonArray
import kotlinx.serialization.json.JsonNull
import kotlinx.serialization.json.JsonPrimitive
import kotlinx.serialization.json.float
import kotlinx.serialization.json.int
import kotlinx.serialization.json.jsonArray
import kotlinx.serialization.json.jsonPrimitive

/** The page's calls (snake_case, positional JSON arguments) to the Android backend. */
class MethodRouter(private val backend: Backend, private val settings: Settings, private val json: Json) {
    fun route(method: String, argsJson: String): String {
        val a = args(argsJson)
        return when (method) {
            "prefs" -> settings.prefsJson()
            "set_prefs" -> { settings.setPrefsJson(a.getOrNull(0)?.toString() ?: "{}"); "null" }
            "set_language" -> { settings.setLanguage(str(a, 0)); "null" }
            "status" -> json.encodeToString(backend.status())
            "retry" -> { backend.retry(); "null" }
            "hello" -> json.encodeToString(backend.hello())
            "rig" -> json.encodeToString(backend.rig())
            "block" -> json.encodeToString(backend.block(num(a, 0)))
            "catalog" -> json.encodeToString(backend.catalog(num(a, 0)))
            "edit" -> json.encodeToString(backend.edit(
                num(a, 0), num(a, 1), num(a, 2), num(a, 3), flt(a, 4), strOrNull(a, 5)))
            "presets" -> json.encodeToString(backend.presets())
            "load" -> { backend.load(num(a, 0)); "null" }
            else -> throw IllegalArgumentException("not implemented on Android yet: $method")
        }
    }

    private fun args(s: String): JsonArray =
        if (s.isBlank()) JsonArray(emptyList()) else json.parseToJsonElement(s).jsonArray

    private fun num(a: JsonArray, i: Int, default: Int = 0): Int =
        (a.getOrNull(i) as? JsonPrimitive)?.int ?: default

    private fun flt(a: JsonArray, i: Int, default: Float = 0f): Float =
        (a.getOrNull(i) as? JsonPrimitive)?.float ?: default

    private fun str(a: JsonArray, i: Int): String =
        (a.getOrNull(i) as? JsonPrimitive)?.content ?: ""

    private fun strOrNull(a: JsonArray, i: Int): String? {
        val e = a.getOrNull(i) ?: return null
        if (e is JsonNull) return null
        return (e as? JsonPrimitive)?.content
    }
}
