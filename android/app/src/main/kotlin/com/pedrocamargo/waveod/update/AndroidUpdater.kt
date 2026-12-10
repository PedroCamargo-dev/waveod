package com.pedrocamargo.waveod.update

import android.app.Activity
import android.content.Intent
import android.content.pm.PackageManager
import android.net.Uri
import android.provider.Settings
import androidx.core.content.FileProvider
import com.pedrocamargo.waveod.app.bridge.AppUpdates
import com.pedrocamargo.waveod.core.update.AppUpdate
import java.io.File
import java.security.MessageDigest
import kotlinx.serialization.json.JsonObject
import kotlinx.serialization.json.JsonPrimitive
import kotlinx.serialization.json.buildJsonObject
import kotlinx.serialization.json.put

/**
 * The app's update on Android: the GitHub feed through [AppUpdate], the APK verified by SHA-256 and the system
 * installer (one more touch), as G5 asks. The page calls it through the bridge; nothing runs silently.
 */
class AndroidUpdater(
    private val activity: Activity,
    private val dir: File,
    private val currentVersion: String,
    private val feedUrl: String = AppUpdate.RELEASES,
    private val http: AppUpdate.Http = AppUpdate.Http(),
) : AppUpdates {
    @Volatile private var found: AppUpdate.Release? = null
    @Volatile private var progressJson: JsonObject? = null

    override fun check(): JsonObject? {
        val feed = http.getText(feedUrl, "application/vnd.github+json")
        val release = AppUpdate.select(feed, currentVersion) ?: return null
        found = release
        return buildJsonObject {
            put("tag", JsonPrimitive(release.tag))
            put("version", JsonPrimitive(release.tag.removePrefix("v")))
            put("notes", JsonPrimitive(release.notes.take(4000)))
            put("page", JsonPrimitive(release.page))
            put("apk", JsonPrimitive(release.apk.name))
            put("size", JsonPrimitive(release.apk.size))
            put("checksum", JsonPrimitive(release.apk.sha != null || release.sums != null))
        }
    }

    override fun install(): JsonObject {
        val release = found ?: throw IllegalStateException("studio.update.check_failed")
        val sums = release.sums?.let { http.getText(it.url) }
        val sha = AppUpdate.expectedHash(release, sums) ?: throw IllegalStateException("studio.update.no_checksum")
        dir.mkdirs()
        val apk = File(dir, "waveod-studio-${release.version.joinToString(".")}.apk")
        progressJson = buildJsonObject {
            put("label", JsonPrimitive("studio.update.downloading")); put("done", JsonPrimitive(0))
            put("total", JsonPrimitive(0)); put("unit", JsonPrimitive("KB"))
        }
        try {
            http.download(release.apk.url, apk, sha, release.apk.size) { done, total ->
                progressJson = buildJsonObject {
                    put("label", JsonPrimitive("studio.update.downloading")); put("done", JsonPrimitive(done / 1024))
                    put("total", JsonPrimitive(total / 1024)); put("unit", JsonPrimitive("KB"))
                }
            }
        } finally {
            progressJson = null
        }
        checkKey(apk)
        startInstaller(apk)
        return buildJsonObject {
            put("version", JsonPrimitive(release.tag.removePrefix("v")))
            put("file", JsonPrimitive(apk.name))
            put("size", JsonPrimitive(apk.length()))
        }
    }

    override fun progress(): JsonObject? = progressJson

    /**
     * The downloaded APK must carry this app's signing key: Android only installs an update over the app already
     * there when both are signed alike, and otherwise answers "the package conflicts with an existing package by the
     * same name". Finding that here, before the installer opens, turns a dead end into a message that says what to
     * do (uninstall this once, install the new APK).
     */
    private fun checkKey(apk: File) {
        val pm = activity.packageManager
        // GET_SIGNING_CERTIFICATES and SigningInfo are API 28; on Android 6 to 8 the old `signatures` field is the
        // one that answers.
        val flags = if (android.os.Build.VERSION.SDK_INT >= 28) PackageManager.GET_SIGNING_CERTIFICATES else 0
        fun keys(info: android.content.pm.PackageInfo?): Set<String> {
            val signers = if (android.os.Build.VERSION.SDK_INT >= 28) {
                info?.signingInfo?.apkContentsSigners.orEmpty()
            } else {
                @Suppress("DEPRECATION") info?.signatures.orEmpty()
            }
            return signers.map { signer ->
                MessageDigest.getInstance("SHA-256").digest(signer.toByteArray())
                    .joinToString("") { "%02x".format(it) }
            }.toSet()
        }

        val mine = keys(pm.getPackageInfo(activity.packageName, flags))
        val theirs = keys(pm.getPackageArchiveInfo(apk.absolutePath, flags))
        if (mine.isNotEmpty() && theirs.isNotEmpty() && mine != theirs) {
            throw IllegalStateException("update.other_key")
        }
    }

    /** open the system installer; from Android 8 on, without the per-app unknown-sources permission, its settings first */
    private fun startInstaller(apk: File) {
        if (android.os.Build.VERSION.SDK_INT >= android.os.Build.VERSION_CODES.O &&
            !activity.packageManager.canRequestPackageInstalls()
        ) {
            activity.runOnUiThread {
                activity.startActivity(
                    Intent(Settings.ACTION_MANAGE_UNKNOWN_APP_SOURCES, Uri.parse("package:${activity.packageName}")),
                )
            }
            throw IllegalStateException("studio.update.allow")
        }
        val uri = FileProvider.getUriForFile(activity, "${activity.packageName}.updates", apk)
        activity.runOnUiThread {
            activity.startActivity(
                Intent(Intent.ACTION_VIEW)
                    .setDataAndType(uri, "application/vnd.android.package-archive")
                    .addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION or Intent.FLAG_ACTIVITY_NEW_TASK),
            )
        }
    }
}
