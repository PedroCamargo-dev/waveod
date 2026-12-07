package com.pedrocamargo.waveod.core.protocol

import java.io.ByteArrayOutputStream
import java.nio.ByteBuffer
import java.nio.ByteOrder
import kotlinx.serialization.json.Json
import kotlinx.serialization.json.JsonArray
import kotlinx.serialization.json.JsonObject
import kotlinx.serialization.json.JsonPrimitive
import kotlinx.serialization.json.buildJsonObject
import kotlinx.serialization.json.jsonArray
import kotlinx.serialization.json.jsonObject
import kotlinx.serialization.json.jsonPrimitive
import kotlinx.serialization.json.put

/**
 * waveod's favorites (studio/waveod_studio/favorites.py, src/fw/wv_favorite.h): a block saved by name, its model
 * and knob values; also the .wvfav JSON file.
 */
object FavoriteCodec {
    const val VERSION = 1
    const val NAME_LEN = 16
    const val KNOBS = 32
    const val PNAME_LEN = 15
    const val DEFAULT = 1
    const val TAG_NAME = 1
    const val TAG_MODEL = 2
    const val TAG_KNOBS = 3
    const val TAG_NAMES = 4
    const val FILE_FORMAT = "waveod-favorites"
    const val FILE_VERSION = 1
    const val FAV_NEW = 0xFFFF_FFFFL

    data class Knob(val value: Float, val param: String = "")
    data class Favorite(
        val name: String, val default: Boolean = false, val menu: Int = -1, val index: Int = 0,
        val id: Long = 0, val knobs: List<Knob> = emptyList(),
    )

    fun encode(f: Favorite): ByteArray {
        val name = cut(f.name.trim(), NAME_LEN)
        if (name.isEmpty() || f.menu < 0) throw PedalError("a favorite needs a name and a model")
        val knobs = f.knobs.take(KNOBS)
        val out = ByteArrayOutputStream()
        out.write(byteArrayOf('W'.code.toByte(), 'F'.code.toByte(), VERSION.toByte(),
            (if (f.default) DEFAULT else 0).toByte()))
        fun chunk(tag: Int, body: ByteArray) {
            out.write(tag)
            out.write(body.size and 0xFF); out.write((body.size ushr 8) and 0xFF)
            out.write(body)
        }
        chunk(TAG_NAME, name)
        chunk(TAG_MODEL, ByteBuffer.allocate(7).order(ByteOrder.LITTLE_ENDIAN)
            .put(f.menu.toByte()).putShort(f.index.toShort()).putInt(f.id.toInt()).array())
        val kb = ByteBuffer.allocate(1 + 4 * knobs.size).order(ByteOrder.LITTLE_ENDIAN)
        kb.put(knobs.size.toByte())
        for (k in knobs) kb.putFloat(k.value)
        chunk(TAG_KNOBS, kb.array())
        val nb = ByteArrayOutputStream().apply {
            for (k in knobs) {
                val p = cut(k.param, PNAME_LEN)
                write(p.size); write(p)
            }
        }
        chunk(TAG_NAMES, nb.toByteArray())
        return out.toByteArray()
    }

    fun decode(rec0: ByteArray): Favorite {
        val rec = rec0
        if (rec.size < 4 || rec[0] != 'W'.code.toByte() || rec[1] != 'F'.code.toByte() ||
            (rec[2].toInt() and 0xFF) != VERSION) throw PedalError("not a favorite")
        var name = ""
        var default = (rec[3].toInt() and DEFAULT) != 0
        var menu = -1
        var index = 0
        var id = 0L
        var knobs = mutableListOf<Knob>()
        val names = mutableListOf<String>()
        var at = 4
        while (at + 3 <= rec.size) {
            val tag = rec[at].toInt() and 0xFF
            val n = (rec[at + 1].toInt() and 0xFF) or ((rec[at + 2].toInt() and 0xFF) shl 8)
            if (at + 3 + n > rec.size) break
            val body = rec.copyOfRange(at + 3, at + 3 + n)
            at += 3 + n
            when {
                tag == TAG_NAME && n in 1..NAME_LEN -> name = String(body, Charsets.UTF_8)
                tag == TAG_MODEL && n >= 7 -> {
                    val b = ByteBuffer.wrap(body).order(ByteOrder.LITTLE_ENDIAN)
                    menu = b.get(0).toInt(); index = b.getShort(1).toInt(); id = b.getInt(3).toLong() and 0xFFFF_FFFFL
                }
                tag == TAG_KNOBS && n >= 1 && (body[0].toInt() and 0xFF) <= KNOBS && n >= 1 + 4 * (body[0].toInt() and 0xFF) -> {
                    val count = body[0].toInt() and 0xFF
                    val b = ByteBuffer.wrap(body).order(ByteOrder.LITTLE_ENDIAN)
                    knobs = MutableList(count) { Knob(b.getFloat(1 + 4 * it)) }
                }
                tag == TAG_NAMES -> {
                    var p = 0
                    while (p < n && names.size < KNOBS) {
                        val k = body[p].toInt() and 0xFF
                        if (p + 1 + k > n) break
                        names += String(body, p + 1, minOf(k, PNAME_LEN), Charsets.UTF_8)
                        p += 1 + k
                    }
                }
            }
        }
        if (name.isEmpty() || menu < 0) throw PedalError("not a favorite")
        knobs = knobs.mapIndexed { i, k -> k.copy(param = names.getOrElse(i) { "" }) }.toMutableList()
        return Favorite(name, default, menu, index, id, knobs)
    }

    fun fileBytes(favorites: List<Favorite>): ByteArray = buildJsonObject {
        put("format", JsonPrimitive(FILE_FORMAT)); put("version", JsonPrimitive(FILE_VERSION))
        put("favorites", JsonArray(favorites.map { f ->
            buildJsonObject {
                put("name", JsonPrimitive(f.name)); put("default", JsonPrimitive(f.default))
                put("menu", JsonPrimitive(f.menu)); put("index", JsonPrimitive(f.index))
                put("id", JsonPrimitive(f.id))
                put("knobs", JsonArray(f.knobs.map { k ->
                    buildJsonObject {
                        put("value", JsonPrimitive(k.value)); put("param", JsonPrimitive(k.param))
                    }
                }))
            }
        }))
    }.toString().toByteArray(Charsets.UTF_8)

    fun readFile(data: ByteArray): List<Favorite> {
        val doc = try {
            Json.parseToJsonElement(data.toString(Charsets.UTF_8)).jsonObject
        } catch (e: Exception) {
            throw PedalError("not a favorites file")
        }
        if ((doc["format"] as? JsonPrimitive)?.content != FILE_FORMAT ||
            (doc["version"] as? JsonPrimitive)?.content?.toIntOrNull() != FILE_VERSION)
            throw PedalError("not a favorites file")
        return (doc["favorites"] as? JsonArray).orEmpty().map { el ->
            val o = el.jsonObject
            val f = Favorite(
                name = (o["name"] as? JsonPrimitive)?.content ?: throw PedalError("a favorite is damaged"),
                default = (o["default"] as? JsonPrimitive)?.content == "true",
                menu = (o["menu"] as? JsonPrimitive)?.content?.toIntOrNull() ?: -1,
                index = (o["index"] as? JsonPrimitive)?.content?.toIntOrNull() ?: 0,
                id = (o["id"] as? JsonPrimitive)?.content?.toLongOrNull() ?: 0L,
                knobs = (o["knobs"] as? JsonArray).orEmpty().map { k ->
                    val ko = k.jsonObject
                    Knob((ko["value"] as? JsonPrimitive)?.content?.toFloatOrNull() ?: 0f,
                        (ko["param"] as? JsonPrimitive)?.content ?: "")
                },
            )
            encode(f)   // checked the way the Python file reader checks it
            f
        }
    }

    fun view(f: Favorite): JsonObject = buildJsonObject {
        put("name", JsonPrimitive(f.name)); put("default", JsonPrimitive(f.default))
        put("menu", JsonPrimitive(f.menu)); put("index", JsonPrimitive(f.index)); put("id", JsonPrimitive(f.id))
        put("knobs", JsonArray(f.knobs.map { k ->
            buildJsonObject { put("value", JsonPrimitive(k.value)); put("param", JsonPrimitive(k.param)) }
        }))
    }

    private fun cut(text: String, n: Int): ByteArray {
        val bytes = text.toByteArray(Charsets.UTF_8).take(n)
        return String(bytes.toByteArray(), Charsets.UTF_8).toByteArray(Charsets.UTF_8)
    }
}
