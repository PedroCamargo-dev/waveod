package com.pedrocamargo.waveod.core.update

import java.io.File
import java.net.HttpURLConnection
import java.net.URL
import java.security.MessageDigest
import kotlinx.serialization.json.Json
import kotlinx.serialization.json.JsonArray
import kotlinx.serialization.json.JsonObject
import kotlinx.serialization.json.JsonPrimitive
import kotlinx.serialization.json.boolean
import kotlinx.serialization.json.contentOrNull
import kotlinx.serialization.json.jsonArray
import kotlinx.serialization.json.jsonObject
import kotlinx.serialization.json.jsonPrimitive
import kotlinx.serialization.json.long

/**
 * The app's own update: the GitHub release feed, the version comparison, the SHA-256 of the APK and the download
 * (docs/superpowers/specs/2026-12-05-app-android-design.md, G5). The APK is installed by the app module.
 */
object AppUpdate {
    const val RELEASES = "https://api.github.com/repos/PedroCamargo-dev/waveod/releases?per_page=20"
    const val APK_PREFIX = "waveod-studio-android"

    data class Asset(val name: String, val url: String, val size: Long, val sha: String?)
    data class Release(
        val tag: String, val version: List<Int>, val notes: String, val page: String,
        val apk: Asset, val sums: Asset?,
    )

    private val json = Json { ignoreUnknownKeys = true }

    /** "v0.4.2" / "0.4.2" / "0.4.2+build" -> [0, 4, 2]; null when it is not a version */
    fun versionOf(tag: String): List<Int>? {
        val text = tag.trim().removePrefix("v").substringBefore('+').substringBefore('-')
        if (text.isEmpty()) return null
        val parts = text.split('.')
        if (parts.size < 2 || parts.size > 4) return null
        val out = parts.map { it.toIntOrNull() ?: return null }
        return out + List(3 - out.size.coerceAtMost(3)) { 0 }
    }

    fun isNewer(remote: List<Int>, current: List<Int>): Boolean {
        val a = (remote + List(3) { 0 }).take(maxOf(3, remote.size))
        val b = (current + List(3) { 0 }).take(a.size)
        for (i in a.indices) {
            val d = a[i] - (b.getOrElse(i) { 0 })
            if (d != 0) return d > 0
        }
        return false
    }

    /** the newest published release with a `waveod-studio-android*.apk` newer than `current`, or null */
    fun select(feed: String, current: String): Release? {
        val now = versionOf(current) ?: return null
        val array = try {
            json.parseToJsonElement(feed) as? JsonArray ?: return null
        } catch (_: Exception) {
            return null
        }
        return array.mapNotNull { element ->
            val o = element as? JsonObject ?: return@mapNotNull null
            if (o["draft"]?.jsonPrimitive?.boolean == true) return@mapNotNull null
            if (o["prerelease"]?.jsonPrimitive?.boolean == true) return@mapNotNull null
            val tag = (o["tag_name"] as? JsonPrimitive)?.contentOrNull ?: return@mapNotNull null
            val version = versionOf(tag) ?: return@mapNotNull null
            if (!isNewer(version, now)) return@mapNotNull null
            val assets = (o["assets"] as? JsonArray) ?: return@mapNotNull null
            val apk = assets.mapNotNull { a -> asset(a) }.firstOrNull { isApk(it.name) } ?: return@mapNotNull null
            val sums = assets.mapNotNull { a -> asset(a) }.firstOrNull { it.name.equals("SHA256SUMS.txt", true) }
            Release(
                tag = tag, version = version,
                notes = (o["body"] as? JsonPrimitive)?.contentOrNull.orEmpty(),
                page = (o["html_url"] as? JsonPrimitive)?.contentOrNull.orEmpty(),
                apk = apk, sums = sums,
            )
        }.maxWithOrNull { a, b -> compareVersions(a.version, b.version) }
    }

    fun compareVersions(a: List<Int>, b: List<Int>): Int {
        val n = maxOf(a.size, b.size)
        for (i in 0 until n) {
            val d = a.getOrElse(i) { 0 } - b.getOrElse(i) { 0 }
            if (d != 0) return d
        }
        return 0
    }

    private fun asset(element: kotlinx.serialization.json.JsonElement): Asset? {
        val o = element as? JsonObject ?: return null
        val name = (o["name"] as? JsonPrimitive)?.contentOrNull ?: return null
        val url = (o["browser_download_url"] as? JsonPrimitive)?.contentOrNull ?: return null
        val size = (o["size"] as? JsonPrimitive)?.long ?: 0L
        val digest = (o["digest"] as? JsonPrimitive)?.contentOrNull
            ?: (o["sha256"] as? JsonPrimitive)?.contentOrNull
        val sha = digest?.removePrefix("sha256:")?.trim()?.takeIf { it.length == 64 }
        return Asset(name, url, size, sha)
    }

    fun isApk(name: String): Boolean {
        val n = name.lowercase().replace('_', '-')
        return n.startsWith(APK_PREFIX) && n.endsWith(".apk")
    }

    /** SHA256SUMS.txt: "hash  name" (also "hash *name"); lower-case hashes by file name */
    fun parseSums(text: String): Map<String, String> {
        val out = HashMap<String, String>()
        for (line in text.lineSequence()) {
            val parts = line.trim().split(Regex("\\s+"))
            if (parts.size < 2) continue
            val hash = parts[0].lowercase()
            if (hash.length != 64 || hash.any { it !in "0123456789abcdef" }) continue
            out[parts.last().removePrefix("*")] = hash
        }
        return out
    }

    /** the hash the release vouches for this APK: the sums file first, then the asset's own digest */
    fun expectedHash(release: Release, sums: String?): String? {
        val listed = sums?.let { parseSums(it) }
        return listed?.entries?.firstOrNull { it.key.equals(release.apk.name, true) }?.value
            ?: release.apk.sha
    }

    fun sha256(bytes: ByteArray): String = digest().apply { update(bytes) }.digest().toHex()

    fun sha256(file: File): String {
        val digest = digest()
        file.inputStream().use { input ->
            val buf = ByteArray(64 * 1024)
            while (true) {
                val n = input.read(buf)
                if (n < 0) break
                if (n > 0) digest.update(buf, 0, n)
            }
        }
        return digest.digest().toHex()
    }

    private fun digest() = MessageDigest.getInstance("SHA-256")
    private fun ByteArray.toHex() = joinToString("") { "%02x".format(it.toInt() and 0xFF) }

    /** a small HTTP client for the feed and the assets (the app runs it off the UI thread) */
    class Http(private val timeoutMs: Int = 20_000) {
        fun get(url: String, accept: String = "*/*"): ByteArray {
            val conn = open(url, accept)
            try {
                val code = conn.responseCode
                if (code !in 200..299) {
                    val body = conn.errorStream?.bufferedReader()?.use { it.readText() }.orEmpty()
                    throw IllegalStateException(
                        "studio.update.check_failed ($code${if (body.isBlank()) "" else ": ${body.take(200)}"})"
                    )
                }
                return conn.inputStream.use { it.readBytes() }
            } finally {
                conn.disconnect()
            }
        }

        fun getText(url: String, accept: String = "*/*"): String = get(url, accept).toString(Charsets.UTF_8)

        /** download to `dest`, verifying the size and (when given) the SHA-256; returns the hash */
        fun download(
            url: String,
            dest: File,
            expectedSha: String?,
            expectedSize: Long?,
            progress: (Long, Long) -> Unit = { _, _ -> },
        ): String {
            dest.parentFile?.mkdirs()
            val part = File(dest.path + ".part")
            val digest = digest()
            val conn = open(url, "application/octet-stream")
            try {
                val code = conn.responseCode
                if (code !in 200..299) throw IllegalStateException("studio.update.download_failed ($code)")
                val total = expectedSize?.takeIf { it > 0 } ?: conn.contentLengthLong
                conn.inputStream.use { input ->
                    part.outputStream().use { out ->
                        val buf = ByteArray(64 * 1024)
                        var done = 0L
                        while (true) {
                            val n = input.read(buf)
                            if (n < 0) break
                            if (n == 0) continue
                            out.write(buf, 0, n)
                            digest.update(buf, 0, n)
                            done += n
                            progress(done, if (total > 0) total else done)
                        }
                    }
                }
            } finally {
                conn.disconnect()
            }
            val hash = digest.digest().toHex()
            if (expectedSize != null && expectedSize > 0 && part.length() != expectedSize) {
                part.delete()
                throw IllegalStateException("studio.update.bad_size")
            }
            if (expectedSha != null && !hash.equals(expectedSha, true)) {
                part.delete()
                throw IllegalStateException("studio.update.bad_sha")
            }
            if (dest.exists() && !dest.delete()) throw IllegalStateException("studio.update.download_failed")
            if (!part.renameTo(dest)) {
                part.copyTo(dest, overwrite = true)
                part.delete()
            }
            return hash
        }

        private fun open(url: String, accept: String): HttpURLConnection =
            (URL(url).openConnection() as HttpURLConnection).apply {
                connectTimeout = timeoutMs
                readTimeout = timeoutMs
                instanceFollowRedirects = true
                setRequestProperty("User-Agent", "waveod-studio-android")
                setRequestProperty("Accept", accept)
            }
    }
}
