package com.pedrocamargo.waveod.files

import android.app.Activity
import android.content.Intent
import android.net.Uri
import android.provider.OpenableColumns
import com.pedrocamargo.waveod.app.bridge.Files
import java.io.File
import kotlinx.coroutines.CompletableDeferred
import kotlinx.coroutines.runBlocking

class AndroidFiles(private val activity: Activity) : Files {
    companion object {
        const val REQ_OPEN = 0x5701
        const val REQ_CREATE = 0x5702
    }

    private var openWait: CompletableDeferred<Intent?>? = null
    private var createWait: CompletableDeferred<Intent?>? = null

    fun onResult(requestCode: Int, resultCode: Int, data: Intent?) {
        when (requestCode) {
            REQ_OPEN -> {
                openWait?.complete(if (resultCode == Activity.RESULT_OK) data else null)
                openWait = null
            }
            REQ_CREATE -> {
                createWait?.complete(if (resultCode == Activity.RESULT_OK) data else null)
                createWait = null
            }
        }
    }

    override fun pick(mime: String): Files.Picked? {
        val wait = CompletableDeferred<Intent?>()
        openWait = wait
        activity.runOnUiThread {
            val intent = Intent(Intent.ACTION_OPEN_DOCUMENT).apply {
                addCategory(Intent.CATEGORY_OPENABLE)
                type = mime
                addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION)
            }
            activity.startActivityForResult(intent, REQ_OPEN)
        }
        val uri = runBlocking { wait.await() }?.data ?: return null
        val name = displayName(uri) ?: "import"
        val dir = File(activity.cacheDir, "imports").apply { mkdirs() }
        val out = File(dir, safeName(name))
        activity.contentResolver.openInputStream(uri)?.use { input -> out.outputStream().use { input.copyTo(it) } }
            ?: throw IllegalStateException("cannot read $name")
        return Files.Picked(out.absolutePath, name)
    }

    override fun save(suggestedName: String, mime: String, bytes: ByteArray): String? =
        saveAs(suggestedName, mime) { bytes }

    override fun saveAs(suggestedName: String, mime: String, build: (String) -> ByteArray): String? {
        val wait = CompletableDeferred<Intent?>()
        createWait = wait
        activity.runOnUiThread {
            val intent = Intent(Intent.ACTION_CREATE_DOCUMENT).apply {
                addCategory(Intent.CATEGORY_OPENABLE)
                type = mime
                putExtra(Intent.EXTRA_TITLE, suggestedName)
            }
            activity.startActivityForResult(intent, REQ_CREATE)
        }
        val uri = runBlocking { wait.await() }?.data ?: return null
        val name = displayName(uri) ?: suggestedName
        val bytes = build(name)
        activity.contentResolver.openOutputStream(uri, "wt")?.use { it.write(bytes) }
            ?: throw IllegalStateException("cannot write $name")
        return name
    }

    private fun displayName(uri: Uri): String? =
        activity.contentResolver.query(uri, arrayOf(OpenableColumns.DISPLAY_NAME), null, null, null)?.use { c ->
            if (c.moveToFirst()) c.getString(0) else null
        }

    private fun safeName(name: String): String =
        name.replace(Regex("[^A-Za-z0-9._ -]"), "_").ifBlank { "import" }
}
