package com.pedrocamargo.waveod.ui

import android.content.Context
import android.net.Uri
import android.provider.OpenableColumns
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.runtime.Composable
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.ui.platform.LocalContext
import java.io.File
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext

data class Picked(val path: String, val name: String)

/** The system document picker; the chosen document is copied into the app's cache and its path given back. */
@Composable
fun rememberFilePicker(mime: Array<String>, onPicked: (Picked) -> Unit): () -> Unit {
    val context = LocalContext.current
    val scope = rememberCoroutineScope()
    val callback = rememberUpdatedState(onPicked)
    val launcher = rememberLauncherForActivityResult(ActivityResultContracts.OpenDocument()) { uri ->
        if (uri == null) return@rememberLauncherForActivityResult
        scope.launch(Dispatchers.IO) {
            val picked = copyToCache(context, uri) ?: return@launch
            withContext(Dispatchers.Main) { callback.value(picked) }
        }
    }
    return { launcher.launch(mime) }
}

private fun copyToCache(context: Context, uri: Uri): Picked? {
    val name = displayName(context, uri) ?: "import"
    val dir = File(context.cacheDir, "imports").apply { mkdirs() }
    val out = File(dir, safe(name))
    return try {
        context.contentResolver.openInputStream(uri)?.use { input ->
            out.outputStream().use { output -> input.copyTo(output) }
        } ?: return null
        Picked(out.absolutePath, name)
    } catch (_: Exception) {
        null
    }
}

private fun displayName(context: Context, uri: Uri): String? =
    context.contentResolver.query(uri, arrayOf(OpenableColumns.DISPLAY_NAME), null, null, null)?.use { c ->
        if (c.moveToFirst()) c.getString(0) else null
    }

private fun safe(name: String) = name.replace(Regex("[^A-Za-z0-9._ -]"), "_").ifBlank { "import" }

/** The system "create document" picker; gives the URI back to write the bytes when the user chooses a place. */
@Composable
fun rememberSaveFile(suggestedName: String, mime: String, onReady: (Uri) -> Unit): () -> Unit {
    val callback = rememberUpdatedState(onReady)
    val launcher = rememberLauncherForActivityResult(ActivityResultContracts.CreateDocument(mime)) { uri ->
        if (uri != null) callback.value(uri)
    }
    return { launcher.launch(suggestedName) }
}
