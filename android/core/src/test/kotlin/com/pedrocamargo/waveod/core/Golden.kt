package com.pedrocamargo.waveod.core

import java.util.Base64
import kotlinx.serialization.json.Json
import kotlinx.serialization.json.JsonElement
import kotlinx.serialization.json.jsonArray
import kotlinx.serialization.json.jsonObject
import kotlinx.serialization.json.jsonPrimitive

data class GoldenCase(
    val packets: List<ByteArray>,
    val requestPackets: List<ByteArray>,
    val decoded: JsonElement,
)

object Golden {
    val json: Json = Json { ignoreUnknownKeys = true }

    private val root: JsonElement by lazy {
        val text = checkNotNull(Golden::class.java.getResourceAsStream("/golden/golden.json")) {
            "golden.json missing: run tools/android_golden.py"
        }.bufferedReader().readText()
        json.parseToJsonElement(text)
    }

    fun case(name: String): GoldenCase {
        val c = root.jsonObject.getValue("cases").jsonObject.getValue(name).jsonObject
        fun bytes(key: String) = c.getValue(key).jsonArray
            .map { Base64.getDecoder().decode(it.jsonPrimitive.content) }
        return GoldenCase(
            packets = bytes("packets_b64"),
            requestPackets = bytes("request_packets_b64"),
            decoded = c.getValue("decoded"),
        )
    }

    fun lzo(): Pair<ByteArray, ByteArray> {
        val l = root.jsonObject.getValue("lzo").jsonObject
        fun one(key: String) = Base64.getDecoder().decode(l.getValue(key).jsonPrimitive.content)
        return one("compressed_b64") to one("plain_b64")
    }
}
