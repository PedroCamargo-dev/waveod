package com.pedrocamargo.waveod.core.update

import java.io.File
import kotlinx.serialization.json.Json
import kotlinx.serialization.json.JsonArray
import kotlinx.serialization.json.JsonElement
import kotlinx.serialization.json.JsonObject
import kotlinx.serialization.json.JsonPrimitive
import kotlinx.serialization.json.booleanOrNull
import kotlinx.serialization.json.contentOrNull
import kotlinx.serialization.json.long

/**
 * The pedal's firmware on the GitHub release feed (docs/superpowers/specs/2026-12-15-firmware-pelo-app-design.md):
 * the latest published release, its two builds (official/lite and full) and the SHA-256 the release vouches for.
 * The app's own update is `AppUpdate`; this one is about the .bin that goes into the pedal.
 */
object FirmwareRelease {
    enum class Build(val wire: String) { LITE("lite"), FULL("full") }

    data class Asset(val name: String, val url: String, val size: Long)

    data class Release(
        val tag: String, val version: List<Int>, val page: String,
        val lite: Asset?, val full: Asset?, val sums: Asset?,
    )

    data class Target(val release: Release, val build: Build, val asset: Asset, val sha: String)

    class CancelledException : RuntimeException("py.cancelled")

    private val json = Json { ignoreUnknownKeys = true }

    /** the newest published release (drafts and prereleases never win), even when its files are not there yet */
    fun select(feed: String): Release? {
        val array = try {
            json.parseToJsonElement(feed) as? JsonArray
        } catch (_: Exception) {
            null
        } ?: return null
        return array.mapNotNull { element ->
            val o = element as? JsonObject ?: return@mapNotNull null
            if ((o["draft"] as? JsonPrimitive)?.booleanOrNull == true) return@mapNotNull null
            if ((o["prerelease"] as? JsonPrimitive)?.booleanOrNull == true) return@mapNotNull null
            val tag = (o["tag_name"] as? JsonPrimitive)?.contentOrNull ?: return@mapNotNull null
            val version = AppUpdate.versionOf(tag) ?: return@mapNotNull null
            val assets = (o["assets"] as? JsonArray)?.mapNotNull { asset(it) }.orEmpty()
            Release(
                tag = tag, version = version,
                page = (o["html_url"] as? JsonPrimitive)?.contentOrNull.orEmpty(),
                lite = assets.firstOrNull { it.name.equals(assetName(tag, Build.LITE), true) },
                full = assets.firstOrNull { it.name.equals(assetName(tag, Build.FULL), true) },
                sums = assets.firstOrNull { it.name.equals("SHA256SUMS.txt", true) },
            )
        }.maxWithOrNull(Comparator { a, b -> AppUpdate.compareVersions(a.version, b.version) })
    }

    /** `v0.6.9` -> `waveod-v0.6.9.bin` (lite) or `waveod-full-v0.6.9.bin` */
    fun assetName(tag: String, build: Build): String {
        val v = if (tag.startsWith("v") || tag.startsWith("V")) tag else "v$tag"
        return "waveod-" + (if (build == Build.FULL) "full-" else "") + v + ".bin"
    }

    /** the SHA-256 line for `name` in a SHA256SUMS.txt, or null when it is not there */
    fun sumsHash(sums: String, name: String): String? =
        AppUpdate.parseSums(sums).entries.firstOrNull { it.key.equals(name, true) }?.value

    /** the build's asset and its vouched SHA-256; null when either is missing (never write unverified) */
    fun target(release: Release, build: Build, sums: String): Target? {
        val asset = if (build == Build.FULL) release.full else release.lite
        asset ?: return null
        val sha = sumsHash(sums, asset.name) ?: return null
        return Target(release, build, asset, sha)
    }

    /** a build of its own (`0.6.7+5f4fb22`): the release never replaces it without the person choosing a .bin */
    fun isLocalBuild(pedalVersion: String): Boolean = '+' in pedalVersion

    /** the pedal runs exactly this release (no local suffix), so a write is a build switch, not an upgrade */
    fun isSameVersion(pedalVersion: String, release: Release): Boolean {
        if (isLocalBuild(pedalVersion)) return false
        return AppUpdate.versionOf(pedalVersion) == release.version
    }

    /** the release is newer than the pedal (a local build is never "older") */
    fun isNewer(pedalVersion: String, release: Release): Boolean {
        if (isLocalBuild(pedalVersion)) return false
        val have = AppUpdate.versionOf(pedalVersion) ?: return false
        return AppUpdate.isNewer(release.version, have)
    }

    /** download the release's asset, verified by size and SHA-256; a cancel or a mismatch removes the `.part` */
    fun download(
        t: Target,
        dest: File,
        progress: (Long, Long) -> Unit = { _, _ -> },
        cancel: () -> Boolean = { false },
    ): File {
        try {
            AppUpdate.Http().download(t.asset.url, dest, t.sha, t.asset.size) { done, total ->
                if (cancel()) throw CancelledException()
                progress(done, total)
            }
        } catch (e: Exception) {
            File(dest.path + ".part").delete()
            throw e
        }
        return dest
    }

    private fun asset(element: JsonElement): Asset? {
        val o = element as? JsonObject ?: return null
        val name = (o["name"] as? JsonPrimitive)?.contentOrNull ?: return null
        val url = (o["browser_download_url"] as? JsonPrimitive)?.contentOrNull ?: return null
        val size = (o["size"] as? JsonPrimitive)?.long ?: 0L
        return Asset(name, url, size)
    }
}
