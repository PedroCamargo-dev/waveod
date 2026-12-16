package com.pedrocamargo.waveod.ui

import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Button
import androidx.compose.material3.Checkbox
import androidx.compose.material3.CircularProgressIndicator
import androidx.compose.material3.LinearProgressIndicator
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.RadioButton
import androidx.compose.material3.RadioButtonDefaults
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.unit.dp
import com.pedrocamargo.waveod.core.update.FirmwarePending
import com.pedrocamargo.waveod.core.update.FirmwareRelease
import com.pedrocamargo.waveod.i18n.tr
import java.io.File
import kotlinx.serialization.json.JsonPrimitive
import kotlinx.serialization.json.contentOrNull

/**
 * The firmware update's card (docs/superpowers/specs/2026-12-15-firmware-pelo-app-design.md): the pedal's version,
 * the latest release, the lite/full choice, the download with SHA-256, the confirmation, and — in recovery
 * mode — the pending update the bootloader is waiting for.
 */
@Composable
fun FirmwareCard(state: PedalState, recovery: Boolean = false) {
    val pick = rememberFilePicker(arrayOf("*/*")) { picked -> state.selectFirmware(picked.path) }
    var confirm by remember { mutableStateOf(false) }
    var accepted by remember { mutableStateOf(false) }
    val pedal = (state.info?.get("version") as? JsonPrimitive)?.content ?: ""
    val release = state.fwRelease
    val file = state.fwFile
    val pending = state.fwPending
    val pendingBackup = remember(pending) { pending?.let { FirmwarePending.hasBackup(it) } == true }
    val pendingFile = pending?.let { FirmwarePending.hasFile(it) } == true
    val local = pedal.isNotBlank() && FirmwareRelease.isLocalBuild(pedal)
    val newer = release != null && pedal.isNotBlank() && FirmwareRelease.isNewer(pedal, release)
    val same = release != null && pedal.isNotBlank() && FirmwareRelease.isSameVersion(pedal, release)
    val pedalAhead = release != null && pedal.isNotBlank() && !local && !newer && !same
    val target = release?.let { if (state.fwBuild == FirmwareRelease.Build.FULL) it.full else it.lite }
    val canDownload = release != null && target != null && release.sums != null && !local &&
        (recovery || newer || same) && state.fwDownload == null && !state.firmwareBusy
    val action = when {
        release == null -> tr("Baixar %s e gravar").format("—")
        newer -> tr("Baixar %s e gravar").format(release.tag.removePrefix("v"))
        same -> if (state.fwBuild == FirmwareRelease.Build.FULL) {
            tr("Trocar para a completa")
        } else {
            tr("Regravar a oficial")
        }
        else -> tr("Baixar %s e gravar").format(release.tag.removePrefix("v"))
    }
    Card2 {
        Row(verticalAlignment = Alignment.CenterVertically) {
            Column(Modifier.weight(1f)) {
                Text(
                    if (release == null && state.fwCheckError != null) tr("última versão indisponível")
                    else tr("Pedal %s · Última %s").format(
                        pedal.ifBlank { "—" }, release?.tag?.removePrefix("v") ?: "—",
                    ),
                    color = Wv.text, style = MaterialTheme.typography.bodyLarge,
                )
                if (local) Text(tr("build local"), color = Wv.accent, style = MaterialTheme.typography.bodySmall)
                if (pedalAhead) Text(tr("build mais novo que a última release"), color = Wv.accent,
                    style = MaterialTheme.typography.bodySmall)
            }
            TextButton(enabled = !state.fwChecking, onClick = { state.checkFirmware() }) {
                if (state.fwChecking) CircularProgressIndicator(Modifier.size(14.dp), color = Wv.accent, strokeWidth = 2.dp)
                else Text(tr("Verificar"))
            }
        }
        Spacer(Modifier.height(6.dp))
        Row(verticalAlignment = Alignment.CenterVertically) {
            RadioButton(
                selected = state.fwBuild == FirmwareRelease.Build.LITE,
                onClick = { state.chooseFirmwareBuild(FirmwareRelease.Build.LITE) },
                colors = RadioButtonDefaults.colors(selectedColor = Wv.accent, unselectedColor = Wv.label),
            )
            Text(
                "${tr("Oficial")} · ${tr("sem looper/bateria")} · ${fwSize(release?.lite?.size)}",
                color = Wv.text, style = MaterialTheme.typography.bodyMedium,
            )
        }
        Row(verticalAlignment = Alignment.CenterVertically) {
            RadioButton(
                selected = state.fwBuild == FirmwareRelease.Build.FULL,
                onClick = { state.chooseFirmwareBuild(FirmwareRelease.Build.FULL) },
                colors = RadioButtonDefaults.colors(selectedColor = Wv.accent, unselectedColor = Wv.label),
            )
            Text(
                "${tr("Completa")} · ${tr("com looper + bateria")} · ${fwSize(release?.full?.size)}",
                color = Wv.text, style = MaterialTheme.typography.bodyMedium,
            )
        }
        if (release != null && !local && (target == null || release.sums == null)) {
            Text(tr("a release ainda não tem os arquivos"), color = Wv.label,
                style = MaterialTheme.typography.bodySmall, modifier = Modifier.padding(top = 4.dp))
        }
        if (recovery && pending != null && file == null) {
            Spacer(Modifier.height(8.dp))
            Text(File(pending.file).name, color = Wv.text, style = MaterialTheme.typography.bodyLarge)
            Text(
                if (pendingBackup) tr("Seus presets serão restaurados do backup de %s").format(pending.created)
                else tr("Sem backup: os presets do pedal serão substituídos."),
                color = if (pendingBackup) Wv.ok else Wv.accent,
                style = MaterialTheme.typography.bodySmall,
            )
            Spacer(Modifier.height(8.dp))
            if (pendingFile) {
                Button(
                    onClick = { confirm = true },
                    enabled = !state.firmwareBusy,
                    shape = RoundedCornerShape(7.dp),
                ) { Text(tr("Gravar de novo")) }
            } else {
                Text(tr("O arquivo do registro não está mais aqui."), color = Wv.accent,
                    style = MaterialTheme.typography.bodySmall)
            }
            Spacer(Modifier.height(8.dp))
        }
        if (recovery && pending == null && file == null) {
            Text(tr("Nenhuma gravação pendente."), color = Wv.label,
                style = MaterialTheme.typography.bodySmall, modifier = Modifier.padding(top = 4.dp))
        }
        Spacer(Modifier.height(10.dp))
        val download = state.fwDownload
        when {
            download != null -> {
                val pct = if (download.second > 0) ((download.first * 100) / download.second).toInt() else 0
                Text(tr("Baixando… %d%%").format(pct), color = Wv.accent,
                    style = MaterialTheme.typography.bodyMedium)
                LinearProgressIndicator(
                    progress = { pct / 100f }, modifier = Modifier.fillMaxWidth(),
                    color = Wv.accent, trackColor = Wv.track,
                )
                TextButton(onClick = { state.cancelDownload() }) { Text(tr("Cancelar")) }
            }
            file != null -> {
                Key("Arquivo", File(file.path).name)
                Key("Versão", if (file.build != null) file.version
                else ((file.info["version"] as? JsonPrimitive)?.content ?: ""))
                Key("Tamanho", fwSize((file.info["size"] as? JsonPrimitive)?.content?.toLongOrNull()))
                Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                    Button(
                        onClick = { confirm = true },
                        enabled = !state.firmwareBusy,
                        shape = RoundedCornerShape(7.dp),
                    ) {
                        if (state.firmwareBusy) CircularProgressIndicator(Modifier.size(16.dp), color = Wv.accentInk, strokeWidth = 2.dp)
                        else Text(tr("Gravar no pedal"))
                    }
                    OutlinedButton(
                        onClick = { if (state.firmwareBusy) state.cancelFirmware() else state.fwFile = null },
                        shape = RoundedCornerShape(7.dp),
                    ) { Text(if (state.firmwareBusy) tr("Cancelar gravação") else tr("Cancelar")) }
                }
                if (state.firmwareBusy) {
                    Spacer(Modifier.height(8.dp))
                    FirmwareProgressBar(state)
                    Text(
                        tr("Gravando e restaurando os presets… não desconecte o pedal."),
                        color = Wv.accent, style = MaterialTheme.typography.bodySmall,
                        modifier = Modifier.padding(top = 6.dp),
                    )
                }
            }
            else -> {
                Button(
                    onClick = { state.downloadFirmware() },
                    enabled = canDownload,
                    shape = RoundedCornerShape(7.dp),
                    modifier = Modifier.fillMaxWidth(),
                ) { Text(if (recovery) tr("Baixar a última") else action) }
                Spacer(Modifier.height(8.dp))
                OutlinedButton(
                    onClick = pick, shape = RoundedCornerShape(7.dp),
                    modifier = Modifier.fillMaxWidth(),
                ) { Text(tr("Escolher .bin do celular")) }
            }
        }
        if (!recovery && pending != null) {
            Spacer(Modifier.height(10.dp))
            Row(verticalAlignment = Alignment.CenterVertically) {
                Text(
                    tr("Backup pendente de %s — restaurar").format(pending.created),
                    color = Wv.accent, style = MaterialTheme.typography.bodySmall,
                    modifier = Modifier.weight(1f),
                )
                TextButton(enabled = !state.firmwareBusy, onClick = { state.retryFirmware() }) {
                    Text(tr("Restaurar"))
                }
            }
        }
        state.firmwareResult?.let { result ->
            val seconds = (result["seconds"] as? JsonPrimitive)?.content ?: "?"
            val restoreError = (result["restore_error"] as? JsonPrimitive)?.contentOrNull
            val restore = (result["restore"] as? JsonPrimitive)?.content ?: "none"
            val label = file?.let { fileLabel(it) } ?: pending?.let { File(it.file).name } ?: ""
            val text = when {
                restore == "failed" -> tr("Firmware %s gravado, mas o backup não foi restaurado: %s")
                    .format(label, restoreError ?: "?")
                restore == "timeout" -> tr("Firmware %s gravado; o pedal não voltou a tempo de restaurar os presets.")
                    .format(label)
                restore == "missing" -> tr("Firmware %s gravado; o backup do registro não está mais aqui.")
                    .format(label)
                restore == "none" -> tr("Firmware %s gravado em %s s; sem backup para restaurar").format(label, seconds)
                else -> tr("Firmware %s gravado em %s s; presets restaurados").format(label, seconds)
            }
            Text(
                text,
                color = when (restore) {
                    "failed" -> Wv.error
                    "timeout", "missing" -> Wv.accent
                    else -> Wv.ok
                },
                style = MaterialTheme.typography.bodyMedium, modifier = Modifier.padding(top = 8.dp),
            )
        }
        state.firmwareError?.let {
            Text(it, color = Wv.error, style = MaterialTheme.typography.bodySmall,
                modifier = Modifier.padding(top = 8.dp))
        }
    }

    val flashPath = file?.path ?: pending?.file
    if (confirm && flashPath != null) {
        val flashLabel = file?.let { fileLabel(it) } ?: File(flashPath).name
        val savedBackup = recovery && pending != null && FirmwarePending.hasBackup(pending)
        val needsAccept = recovery && !savedBackup
        val current = if (recovery) pending?.pedalVersion ?: pedal else pedal
        AlertDialog(
            onDismissRequest = { confirm = false; accepted = false },
            title = { Text(tr("Gravar %s no pedal?").format(flashLabel)) },
            text = {
                Column {
                    Text(
                        tr("Versão atual %s. Seus presets são salvos num backup e restaurados depois do reboot. Não desconecte o pedal.")
                            .format(current.ifBlank { "—" }),
                    )
                    if (needsAccept) {
                        Row(verticalAlignment = Alignment.CenterVertically) {
                            Checkbox(checked = accepted, onCheckedChange = { accepted = it })
                            Text(tr("Entendi: os presets do pedal serão substituídos (sem backup)."))
                        }
                    }
                }
            },
            confirmButton = {
                TextButton(
                    enabled = !needsAccept || accepted,
                    onClick = {
                        confirm = false
                        accepted = false
                        when {
                            !recovery -> state.flashSelected()
                            savedBackup && pending?.file == flashPath -> state.retryFirmware()
                            savedBackup -> state.flashWithSavedBackup(flashPath)
                            else -> state.flashWithoutBackup(flashPath)
                        }
                    },
                ) { Text(tr("Gravar")) }
            },
            dismissButton = {
                TextButton(onClick = { confirm = false; accepted = false }) { Text(tr("Cancelar")) }
            },
            containerColor = Wv.surface, textContentColor = Wv.text, titleContentColor = Wv.text,
        )
    }
}

/** the updater's packet progress (the session's progress()), on the card and on the connect screen */
@Composable
fun FirmwareProgressBar(state: PedalState) {
    val progress = state.firmwareProgress ?: return
    val done = (progress["done"] as? JsonPrimitive)?.content?.toIntOrNull() ?: 0
    val total = (progress["total"] as? JsonPrimitive)?.content?.toIntOrNull() ?: 0
    val fraction = if (total > 0) (done.toFloat() / total).coerceIn(0f, 1f) else 0f
    val pct = (fraction * 100).toInt()
    LinearProgressIndicator(
        progress = { fraction }, modifier = Modifier.fillMaxWidth(),
        color = Wv.accent, trackColor = Wv.track,
    )
    Text(
        if (total > 0) "$done / $total ${tr("pacotes")} · $pct%" else tr("preparando…"),
        color = Wv.label, style = MaterialTheme.typography.bodySmall,
        modifier = Modifier.padding(top = 4.dp),
    )
}

private fun fwSize(bytes: Long?): String = when {
    bytes == null || bytes <= 0 -> "—"
    bytes >= 1_048_576 -> "%.1f MB".format(bytes / 1_048_576.0)
    else -> "${bytes / 1024} KB"
}

private fun fileLabel(file: PedalState.FirmwareFile): String {
    val build = file.build ?: return file.version
    return "${file.version} ${tr(if (build == FirmwareRelease.Build.FULL) "Completa" else "Oficial")}"
}
