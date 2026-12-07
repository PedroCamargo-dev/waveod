package com.pedrocamargo.waveod.core.protocol

import java.io.IOException
import java.net.HttpURLConnection
import java.net.URL
import java.net.URLEncoder
import kotlinx.serialization.json.Json
import kotlinx.serialization.json.JsonArray
import kotlinx.serialization.json.JsonElement
import kotlinx.serialization.json.JsonObject
import kotlinx.serialization.json.JsonPrimitive
import kotlinx.serialization.json.buildJsonObject
import kotlinx.serialization.json.jsonArray
import kotlinx.serialization.json.jsonObject
import kotlinx.serialization.json.jsonPrimitive
import kotlinx.serialization.json.put

/**
 * The community's library (wvlib) through its read API, as waveod Studio's wvstore.py does: the list of effects and
 * the .elf itself. Network only — nothing here touches the pedal.
 */
object WvlibStore {
    const val DEFAULT_URL = "https://wvlib.vercel.app"
    const val TIMEOUT_MS = 8000
    const val MAX_ELF = 512 * 1024
    const val MAX_JSON = 1024 * 1024

    private val SLUG = Regex("^[a-z0-9][a-z0-9-]{0,79}$")
    private val MENU = Regex("^[A-Z]{2,8}$")

    class StoreError(message: String) : Exception(message)

    data class Item(
        val slug: String, val name: String, val menu: String, val description: String,
        val fileName: String, val fileSize: Int, val abi: Int, val downloads: Int,
        val ratingAvg: Double?, val ratingCount: Int, val authorHandle: String, val authorName: String,
        val createdAt: String, val download: String,
    )

    fun list(q: String = "", menu: String = "", base: String = DEFAULT_URL): JsonObject {
        val params = mutableListOf<String>()
        val query = q.trim().take(80)
        val tag = menu.trim()
        if (query.isNotEmpty()) params += "q=" + URLEncoder.encode(query, "UTF-8")
        if (tag.isNotEmpty()) params += "menu=" + URLEncoder.encode(tag, "UTF-8")
        val path = "/api/effects" + if (params.isEmpty()) "" else "?" + params.joinToString("&")
        val doc = try {
            Json.parseToJsonElement(get(base, path, MAX_JSON, "A resposta do wvlib é grande demais").toString(Charsets.UTF_8))
        } catch (e: StoreError) {
            throw e
        } catch (e: Exception) {
            throw StoreError("O wvlib respondeu algo que o app não entende")
        }
        return normalize(doc)
    }

    fun normalize(doc: JsonElement): JsonObject {
        val o = doc as? JsonObject ?: throw StoreError("O wvlib respondeu algo que o app não entende")
        if ((o["v"] as? JsonPrimitive)?.content?.toIntOrNull() != 1 || o["items"] !is JsonArray)
            throw StoreError("O wvlib respondeu algo que o app não entende")
        val items = o["items"]!!.jsonArray.mapNotNull { item(it) }
        val total = number(o["total"], Int.MAX_VALUE)
        val menus = buildJsonObject {
            (o["menus"] as? JsonObject)?.forEach { (k, v) ->
                val t = k.trim().uppercase().take(8)
                val n = number(v, Int.MAX_VALUE)
                if (MENU.matches(t) && n > 0) put(t, JsonPrimitive(n))
            }
        }
        return buildJsonObject {
            put("v", JsonPrimitive(1))
            put("total", JsonPrimitive(if (total >= items.size) total else items.size))
            put("menus", menus)
            put("items", JsonArray(items.map { view(it) }))
        }
    }

    fun view(i: Item): JsonObject = buildJsonObject {
        put("slug", JsonPrimitive(i.slug)); put("name", JsonPrimitive(i.name))
        put("menu", JsonPrimitive(i.menu)); put("description", JsonPrimitive(i.description))
        put("fileName", JsonPrimitive(i.fileName)); put("fileSize", JsonPrimitive(i.fileSize))
        put("abi", JsonPrimitive(i.abi)); put("downloads", JsonPrimitive(i.downloads))
        put("ratingCount", JsonPrimitive(i.ratingCount))
        if (i.ratingAvg != null) put("ratingAvg", JsonPrimitive(i.ratingAvg))
        put("authorHandle", JsonPrimitive(i.authorHandle)); put("authorName", JsonPrimitive(i.authorName))
        put("createdAt", JsonPrimitive(i.createdAt)); put("download", JsonPrimitive(i.download))
    }

    fun download(slug: String, base: String = DEFAULT_URL): ByteArray {
        val clean = slug.trim()
        if (!SLUG.matches(clean)) throw StoreError("Endereço de efeito inválido")
        return get(base, "/api/fx/" + URLEncoder.encode(clean, "UTF-8") + "/download", MAX_ELF,
            "O .elf passa de 512 KB")
    }

    /** the module's descriptor, or a JSON with `error` when the file is not a block (as the Studio's preview does) */
    fun describe(elf: ByteArray, slug: String, file: String): JsonObject {
        val module = try {
            Wvlib.describe(elf)
        } catch (e: Exception) {
            return buildJsonObject {
                put("slug", JsonPrimitive(slug)); put("file", JsonPrimitive(file))
                put("error", JsonPrimitive(e.message ?: "não é um módulo do waveod"))
            }
        }
        return buildJsonObject {
            put("slug", JsonPrimitive(slug)); put("file", JsonPrimitive(file)); put("error", JsonPrimitive(""))
            put("id", JsonPrimitive(module.id)); put("menu", JsonPrimitive(module.menu))
            put("name", JsonPrimitive(module.name.orEmpty())); put("category", JsonPrimitive(module.category))
            put("knobs", JsonPrimitive(module.params.size))
            put("params", JsonArray(module.params.map { p ->
                buildJsonObject {
                    put("name", JsonPrimitive(p.name.orEmpty())); put("min", JsonPrimitive(p.min))
                    put("max", JsonPrimitive(p.max)); put("default", JsonPrimitive(p.default))
                    if (!p.options.isNullOrEmpty()) put("options", JsonArray(p.options.map { JsonPrimitive(it) }))
                }
            }))
        }
    }

    fun item(raw: JsonElement): Item? {
        val o = raw as? JsonObject ?: return null
        val slug = text(o["slug"], 80)
        if (!SLUG.matches(slug)) return null
        val menu = text(o["menu"], 8).uppercase()
        val name = text(o["name"], 80)
        if (!MENU.matches(menu) || name.isEmpty()) return null
        val rating = o["rating"] as? JsonObject
        val author = o["author"] as? JsonObject
        val count = number(rating?.get("count"), Int.MAX_VALUE)
        return Item(
            slug = slug, name = name, menu = menu, description = text(o["description"], 600),
            fileName = text(o["fileName"], 120), fileSize = number(o["fileSize"], Int.MAX_VALUE),
            abi = number(o["abi"], Int.MAX_VALUE), downloads = number(o["downloads"], Int.MAX_VALUE),
            ratingAvg = if (count > 0) decimal(rating?.get("avg")) else null, ratingCount = count,
            authorHandle = text(author?.get("handle"), 60), authorName = text(author?.get("name"), 80),
            createdAt = text(o["createdAt"], 40),
            download = text(o["download"], 200).ifEmpty { "/api/fx/$slug/download" },
        )
    }

    private fun text(v: JsonElement?, limit: Int): String =
        ((v as? JsonPrimitive)?.takeIf { it.isString }?.content ?: "").trim().take(limit)

    private fun number(v: JsonElement?, hi: Int): Int {
        val d = decimal(v) ?: return 0
        return d.toInt().coerceIn(0, hi)
    }

    private fun decimal(v: JsonElement?): Double? {
        val p = v as? JsonPrimitive ?: return null
        if (p.isString) return null
        return p.content.toDoubleOrNull()?.takeIf { it.isFinite() }
    }

    private fun get(base: String, path: String, limit: Int, tooBig: String): ByteArray {
        val url = URL(base.trimEnd('/') + path)
        var c: HttpURLConnection? = null
        try {
            c = url.openConnection() as HttpURLConnection
            c.connectTimeout = TIMEOUT_MS
            c.readTimeout = TIMEOUT_MS
            c.setRequestProperty("Accept", "application/json")
            c.setRequestProperty("User-Agent", "waveod-android")
            val code = c.responseCode
            if (code !in 200..299) throw StoreError("O wvlib respondeu HTTP $code")
            val out = java.io.ByteArrayOutputStream()
            c.inputStream.use { input ->
                val buf = ByteArray(16 * 1024)
                while (true) {
                    val n = input.read(buf)
                    if (n < 0) break
                    out.write(buf, 0, n)
                    if (out.size() > limit) throw StoreError(tooBig)
                }
            }
            return out.toByteArray()
        } catch (e: StoreError) {
            throw e
        } catch (e: IOException) {
            throw StoreError("O wvlib não respondeu. Confira a conexão.")
        } finally {
            c?.disconnect()
        }
    }
}
