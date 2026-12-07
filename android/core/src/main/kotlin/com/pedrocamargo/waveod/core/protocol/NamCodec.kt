package com.pedrocamargo.waveod.core.protocol

import java.io.ByteArrayOutputStream
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.util.zip.CRC32
import kotlinx.serialization.json.Json
import kotlinx.serialization.json.JsonArray
import kotlinx.serialization.json.JsonElement
import kotlinx.serialization.json.JsonNull
import kotlinx.serialization.json.JsonObject
import kotlinx.serialization.json.JsonPrimitive
import kotlinx.serialization.json.boolean
import kotlinx.serialization.json.double
import kotlinx.serialization.json.float
import kotlinx.serialization.json.int
import kotlinx.serialization.json.jsonArray
import kotlinx.serialization.json.jsonObject
import kotlinx.serialization.json.jsonPrimitive

/** NAM captures for the Clone slots (studio/waveod_studio/nam.py, src/nam/capture.h). */
object NamCodec {
    const val C = 3
    val KERNELS = listOf(6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 15, 15, 6, 6, 6, 6, 6, 6, 6)
    val DILATIONS = listOf(1, 3, 7, 17, 41, 101, 239, 1, 3, 7, 17, 41, 101, 239, 1, 13, 1, 3, 7, 17, 41, 101, 239)
    const val HEAD_K = 16
    const val NUM_WEIGHTS = C + 1871 - C // computed below to make the intent explicit
    const val MAGIC = 0x324D414E
    const val VERSION = 1
    const val HEADER = 0x88
    const val SLOT_BYTES = 0x2000
    const val NAME_MAX = 16

    data class Info(
        val weights: Int, val loudness: Double?, val sampleRate: Double, val bytes: Int,
        val rate48: Boolean, val arch: String = "WaveNet A2-Lite",
    )

    fun isA2Lite(cfg: JsonObject): Boolean {
        val layers = cfg["layers"]?.jsonArray ?: return false
        if (layers.size != 1) return false
        if (cfg["head"] != null && cfg["head"] !is JsonNull) return false
        if (cfg["condition_dsp"] != null && cfg["condition_dsp"] !is JsonNull) return false
        if ((cfg["in_channels"]?.jsonPrimitive?.int ?: 1) != 1) return false
        val la = layers[0].jsonObject
        val ks = la["kernel_sizes"]?.jsonArray?.map { it.jsonPrimitive.int } ?: return false
        val dil = la["dilations"]?.jsonArray?.map { it.jsonPrimitive.int } ?: return false
        if (ks != KERNELS || dil != DILATIONS) return false
        if ((la["input_size"]?.jsonPrimitive?.int ?: 0) != 1) return false
        if ((la["condition_size"]?.jsonPrimitive?.int ?: 0) != 1) return false
        if ((la["channels"]?.jsonPrimitive?.int ?: 0) != C) return false
        if ((la["bottleneck"]?.jsonPrimitive?.int ?: 0) != C) return false
        val acts = la["activation"]?.jsonArray ?: return false
        if (acts.size != KERNELS.size) return false
        for (a in acts) {
            val o = a.jsonObject
            if (o["type"]?.jsonPrimitive?.content != "LeakyReLU") return false
            if (Math.abs((o["negative_slope"]?.jsonPrimitive?.double ?: 0.0) - 0.01) > 1e-7) return false
        }
        val gating = la["gating_mode"]?.jsonArray
        if (gating != null && gating.any { it.jsonPrimitive.content != "none" }) return false
        if (la["gated"]?.jsonPrimitive?.boolean == true) return false
        val sec = la["secondary_activation"]?.jsonArray
        if (sec != null && sec.any { it !is JsonNull }) return false
        val h1 = la["head1x1"]?.jsonObject
        if ((h1?.get("active") as? JsonPrimitive)?.boolean == true) return false
        val l1 = la["layer1x1"]?.jsonObject ?: return false
        if ((l1["active"] as? JsonPrimitive)?.boolean != true) return false
        if ((l1["groups"]?.jsonPrimitive?.int ?: 1) != 1) return false
        val h = la["head"]?.jsonObject ?: return false
        if ((h["out_channels"]?.jsonPrimitive?.int ?: 0) != 1) return false
        if ((h["kernel_size"]?.jsonPrimitive?.int ?: 0) != HEAD_K) return false
        if ((h["bias"] as? JsonPrimitive)?.boolean != true) return false
        if ((h["head_dilation"]?.jsonPrimitive?.int ?: 1) != 1) return false
        for (k in listOf("conv_pre_film", "conv_post_film", "input_mixin_pre_film", "input_mixin_post_film",
            "activation_pre_film", "activation_post_film", "layer1x1_post_film", "head1x1_post_film")) {
            val f = la[k]
            if ((f as? JsonPrimitive)?.boolean == true || ((f as? JsonObject)?.get("active") as? JsonPrimitive)?.boolean == true)
                return false
        }
        if ((la["groups_input"]?.jsonPrimitive?.int ?: 1) != 1) return false
        if ((la["groups_input_mixin"]?.jsonPrimitive?.int ?: 1) != 1) return false
        if (la["slimmable"] != null && la["slimmable"] !is JsonNull) return false
        return true
    }

    fun findLite(model: JsonObject): JsonObject? {
        if (model["architecture"]?.jsonPrimitive?.content == "WaveNet") {
            val cfg = model["config"]?.jsonObject
            if (cfg != null && isA2Lite(cfg)) return model
        }
        if (model["architecture"]?.jsonPrimitive?.content == "SlimmableContainer") {
            for (sub in model["config"]?.jsonObject?.get("submodels")?.jsonArray ?: emptyList()) {
                val m = sub.jsonObject["model"]?.jsonObject ?: continue
                findLite(m)?.let { return it }
            }
        }
        return null
    }

    fun pack(weights: List<Double>): List<Float> {
        if (weights.size != NUM_WEIGHTS) throw PedalError("expected $NUM_WEIGHTS weights, the file has ${weights.size}")
        var at = 0
        fun next() = weights[at++].toFloat()
        val out = ArrayList<Float>(NUM_WEIGHTS)
        repeat(C) { out += next() }
        for (kernel in KERNELS) {
            val conv = FloatArray(kernel * 9)
            for (i in 0 until C) for (j in 0 until C) for (k in 0 until kernel)
                conv[k * 9 + j * C + i] = next()
            conv.forEach { out += it }
            repeat(C) { out += next() }
            repeat(C) { out += next() }
            val l1 = FloatArray(9)
            for (i in 0 until C) for (j in 0 until C) l1[j * C + i] = next()
            l1.forEach { out += it }
            repeat(C) { out += next() }
        }
        val head = FloatArray(HEAD_K * C)
        for (j in 0 until C) for (k in 0 until HEAD_K) head[k * C + j] = next()
        head.forEach { out += it }
        out += next()
        out += next()
        return out
    }

    fun capture(jsonText: String, nativeRate: Boolean = false): Pair<ByteArray, Info> {
        val model = try {
            Json.parseToJsonElement(jsonText).jsonObject
        } catch (e: Exception) {
            throw PedalError("not a .nam capture (the file is not a model's JSON)")
        }
        val lite = findLite(model) ?: throw PedalError("it has no A2-Lite network (3-channel WaveNet A2)")
        val arr = lite["weights"]?.jsonArray ?: throw PedalError("the model has no weights")
        val weights = arr.map { it.jsonPrimitive.double }
        val w = pack(weights)
        val meta = (lite["metadata"] as? JsonObject) ?: (model["metadata"] as? JsonObject)
        val loud = (meta?.get("loudness") as? JsonPrimitive)?.double
        val fs = (lite["sample_rate"]?.jsonPrimitive?.double) ?: (model["sample_rate"]?.jsonPrimitive?.double) ?: 48000.0
        val wb = ByteArray(w.size * 4)
        val bb = ByteBuffer.wrap(wb).order(ByteOrder.LITTLE_ENDIAN)
        w.forEach { bb.putFloat(it) }
        val crc = CRC32().apply { update(wb) }.value.toInt()
        val head = ByteBuffer.allocate(HEADER).order(ByteOrder.LITTLE_ENDIAN)
        head.putInt(MAGIC).putShort(VERSION.toShort()).putShort(w.size.toShort())
        head.putFloat((loud ?: -18.0).toFloat()).putFloat(fs.toFloat()).putInt(crc)
        head.putInt(if (nativeRate) 1 else 0)
        val data = head.array() + wb
        if (data.size > SLOT_BYTES - 48) throw PedalError("the capture does not fit a Clone slot")
        return data to Info(w.size, loud, fs, data.size, fs > 47000 && fs < 49000 && !nativeRate)
    }

    fun isCapture(data: ByteArray): Boolean {
        if (data.size < HEADER + NUM_WEIGHTS * 4) return false
        val b = ByteBuffer.wrap(data).order(ByteOrder.LITTLE_ENDIAN)
        if (b.getInt(0) != MAGIC || (b.getShort(4).toInt() and 0xFFFF) != VERSION) return false
        if ((b.getShort(6).toInt() and 0xFFFF) != NUM_WEIGHTS) return false
        val crc = b.getInt(0x10)
        val body = data.copyOfRange(HEADER, HEADER + NUM_WEIGHTS * 4)
        return CRC32().apply { update(body) }.value.toInt() == crc
    }

    fun defaultName(path: String): String =
        path.substringAfterLast('/').substringAfterLast('\\').substringBeforeLast('.').take(NAME_MAX)

    private fun computeWeights(): Int {
        var n = C
        for (k in KERNELS) n += 9 * k + 3 + 3 + 9 + 3
        return n + HEAD_K * C + 2
    }
}
