package com.pedrocamargo.waveod.ui

import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.outlined.Refresh
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Button
import androidx.compose.material3.CircularProgressIndicator
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.Icon
import androidx.compose.material3.LinearProgressIndicator
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.unit.dp
import com.pedrocamargo.waveod.app.session.PedalSession
import com.pedrocamargo.waveod.core.protocol.Commands
import com.pedrocamargo.waveod.core.protocol.LevelsCodec
import com.pedrocamargo.waveod.i18n.t
import com.pedrocamargo.waveod.i18n.tr
import kotlin.math.absoluteValue
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.delay
import kotlinx.coroutines.isActive
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import kotlinx.serialization.json.JsonArray
import kotlinx.serialization.json.JsonObject
import kotlinx.serialization.json.JsonPrimitive
import kotlinx.serialization.json.contentOrNull

/**
 * The pedal's Levels screen (protocol 29): what each block of the edited preset does to the level. The
 * reading is polled a few times a second; the pedal only measures while it is asked (model/levels_live.h).
 */
@Composable
fun LevelsScreen(session: PedalSession, state: PedalState) {
    var reading by remember { mutableStateOf<LevelsCodec.Reading?>(null) }
    var error by remember { mutableStateOf<String?>(null) }

    LaunchedEffect(Unit) {
        while (isActive) {
            try {
                val r = withContext(Dispatchers.IO) { session.levels() }
                withContext(Dispatchers.Main) { reading = r; error = null }
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { error = e.message }
            }
            delay(500)
        }
    }

    Column(Modifier.fillMaxSize()) {
        ScreenHeader(t("title.levels"), tr("O que cada bloco faz ao nível"))
        val r = reading
        if (r == null) {
            Box(Modifier.fillMaxSize(), contentAlignment = Alignment.Center) {
                CircularProgressIndicator(color = Wv.accent)
            }
        } else {
            val stateText = when (r.state) {
                LevelsCodec.STATE_LIVE -> tr("ao vivo")
                LevelsCodec.STATE_HELD -> tr("segurado")
                else -> tr("nada tocado ainda")
            }
            Row(
                Modifier.fillMaxWidth().padding(horizontal = 16.dp, vertical = 8.dp),
                verticalAlignment = Alignment.CenterVertically,
            ) {
                Text(stateText, color = if (r.state == LevelsCodec.STATE_LIVE) Wv.accent else Wv.label,
                    style = MaterialTheme.typography.bodyMedium)
                Spacer(Modifier.weight(1f))
                Text(tr("entrada %.1f dB").format(r.inputDb), color = Wv.label,
                    style = MaterialTheme.typography.bodyMedium, fontFamily = Wv.mono)
                Spacer(Modifier.width(12.dp))
                Text(tr("preset %.1f dB").format(r.presetDb), color = Wv.label,
                    style = MaterialTheme.typography.bodyMedium, fontFamily = Wv.mono)
            }
            HorizontalDivider(color = Wv.line)
            LazyColumn(Modifier.fillMaxSize()) {
                items(r.columns, key = { "${it.kind}-${it.slot}-${it.merge}-${it.group}" }) { col ->
                    LevelRow(col, r.scale)
                    HorizontalDivider(color = Wv.line.copy(alpha = 0.45f))
                }
            }
        }
    }
    error?.let {
        AlertDialog(onDismissRequest = { error = null }, title = { Text(t("title.levels")) },
            text = { Text(it) },
            confirmButton = { TextButton(onClick = { error = null }) { Text(t("common.close")) } },
            containerColor = Wv.surface, textContentColor = Wv.text, titleContentColor = Wv.text)
    }
}

@Composable
private fun LevelRow(col: LevelsCodec.Column, scale: Int) {
    val name = when (col.kind) {
        LevelsCodec.KIND_BLOCK -> tr("bloco %d").format(col.slot + 1)
        LevelsCodec.KIND_MIX -> tr("mistura %d").format(col.merge + 1)
        else -> tr("saídas")
    }
    val change = if (col.known) col.changeDb else 0f
    val frac = if (scale > 0) (change.toDouble() / scale).coerceIn(-1.0, 1.0) else 0.0
    Row(
        Modifier.fillMaxWidth().padding(horizontal = 16.dp, vertical = 8.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Column(Modifier.width(96.dp)) {
            Text(name, color = if (col.on) Wv.text else Wv.off,
                style = MaterialTheme.typography.bodyMedium, maxLines = 1)
            Text(if (col.known) tr("entrada %.1f dB").format(col.inputDb) else tr("sem leitura"),
                color = Wv.label, style = MaterialTheme.typography.bodySmall, fontFamily = Wv.mono)
        }
        // the change, drawn from the centre: right for a gain, left for a cut
        Box(Modifier.weight(1f).height(14.dp).background(Wv.track, RoundedCornerShape(4.dp))) {
            val barW = (frac.absoluteValue * 0.5).toFloat()
            Box(
                Modifier.align(if (frac >= 0) Alignment.CenterEnd else Alignment.CenterStart)
                    .fillMaxWidth(barW * 2f)
                    .fillMaxHeight()
                    .background(if (frac >= 0) Wv.accent else Wv.label, RoundedCornerShape(4.dp)),
            )
        }
        Text(
            if (col.known) "%+.1f dB".format(change) else "—",
            color = if (col.known) Wv.text else Wv.off,
            style = MaterialTheme.typography.bodyMedium, fontFamily = Wv.mono,
            modifier = Modifier.width(72.dp).padding(start = 10.dp),
        )
    }
}

/**
 * A device in the FX loop (an amp, a preamp, a drive) captured into a Clone slot (protocol 28, op 5/6/7):
 * the test signal out of FX SEND, the device's answer recorded from FX RETURN, the analysis and the
 * tuning, the slot written. About five minutes, the audio silent.
 */
@Composable
fun DeviceCaptureScreen(session: PedalSession, state: PedalState) {
    val scope = rememberCoroutineScope()
    var clones by remember { mutableStateOf<JsonArray?>(null) }
    var slot by remember { mutableStateOf(0) }
    var cab by remember { mutableStateOf(0) }
    var status by remember { mutableStateOf<com.pedrocamargo.waveod.core.protocol.CaptureStatus?>(null) }
    var error by remember { mutableStateOf<String?>(null) }
    var busy by remember { mutableStateOf(false) }

    suspend fun reload() {
        try {
            val data = withContext(Dispatchers.IO) { session.clones() }
            withContext(Dispatchers.Main) { clones = data }
        } catch (e: Exception) {
            withContext(Dispatchers.Main) { error = e.message }
        }
    }
    LaunchedEffect(Unit) { reload() }

    // while a capture runs, poll its status a few times a second
    LaunchedEffect(status?.running) {
        if (status?.running != true) return@LaunchedEffect
        while (isActive) {
            try {
                val s = withContext(Dispatchers.IO) { session.captureStatus() }
                withContext(Dispatchers.Main) { status = s }
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { error = e.message }
            }
            delay(500)
        }
    }

    Column(Modifier.fillMaxSize()) {
        ScreenHeader(t("title.device_capture"), tr("Um dispositivo no loop de efeito, capturado num slot Clone")) {
            OutlinedButton(onClick = { scope.launch { reload() } }, shape = RoundedCornerShape(7.dp)) {
                Icon(Icons.Outlined.Refresh, null, Modifier.size(15.dp))
            }
        }
        val list = clones
        if (list == null) {
            Box(Modifier.fillMaxSize(), contentAlignment = Alignment.Center) {
                CircularProgressIndicator(color = Wv.accent)
            }
        } else {
            val bySlot = list.associateBy { (it as JsonObject)["slot"]?.let { p -> (p as JsonPrimitive).contentOrNull?.toIntOrNull() } }
            LazyColumn(Modifier.fillMaxSize().padding(horizontal = 12.dp)) {
                item(key = "pick") {
                    Text(tr("Slot Clone"), color = Wv.label, style = MaterialTheme.typography.bodyMedium,
                        modifier = Modifier.padding(horizontal = 4.dp, vertical = 6.dp))
                    LazyColumn(Modifier.height(220.dp)) {
                        items((0 until Commands.CLONE_SLOTS).toList(), key = { it }) { s ->
                            val e = bySlot[s] as? JsonObject
                            val kind = e?.let { (it["kind"] as? JsonPrimitive)?.contentOrNull?.toIntOrNull() } ?: 0
                            val name = e?.let { (it["name"] as? JsonPrimitive)?.contentOrNull } ?: ""
                            Row(
                                Modifier.fillMaxWidth().clip(RoundedCornerShape(6.dp))
                                    .background(if (s == slot) Wv.accent else Wv.raised)
                                    .clickable { slot = s }
                                    .padding(horizontal = 10.dp, vertical = 8.dp),
                                verticalAlignment = Alignment.CenterVertically,
                            ) {
                                Text("%02d".format(s + 1), color = if (s == slot) Wv.accentInk else Wv.label,
                                    style = MaterialTheme.typography.titleMedium, modifier = Modifier.width(40.dp))
                                Column(Modifier.weight(1f)) {
                                    Text(name.ifBlank { tr("vazio") },
                                        color = if (s == slot) Wv.accentInk else Wv.text,
                                        style = MaterialTheme.typography.bodyMedium, maxLines = 1)
                                    Text(tr(kindText(kind)), color = if (s == slot) Wv.accentInk else Wv.label,
                                        style = MaterialTheme.typography.bodySmall)
                                }
                            }
                        }
                    }
                }
                item(key = "type") {
                    Text(tr("Tipo de dispositivo"), color = Wv.label,
                        style = MaterialTheme.typography.bodyMedium,
                        modifier = Modifier.padding(horizontal = 4.dp, vertical = 10.dp))
                    Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                        for ((v, label) in listOf(0 to tr("Amp"), 1 to tr("Amp + gabinete"))) {
                            Box(Modifier.clip(RoundedCornerShape(6.dp))
                                .background(if (cab == v) Wv.accent else Wv.raised)
                                .clickable { cab = v }
                                .padding(horizontal = 12.dp, vertical = 8.dp)) {
                                Text(label, color = if (cab == v) Wv.accentInk else Wv.label,
                                    style = MaterialTheme.typography.bodyMedium)
                            }
                        }
                    }
                }
                item(key = "action") {
                    val running = status?.running == true
                    val done = status?.done == true
                    val failed = status?.failed == true
                    val cancelled = status?.cancelled == true
                    Column(Modifier.padding(horizontal = 4.dp, vertical = 12.dp)) {
                        if (running) {
                            val st = status!!
                            val stageText = when (st.stage) {
                                1 -> tr("reservado")
                                2 -> tr("gravando")
                                3 -> tr("analisando")
                                4 -> tr("ajustando")
                                5 -> tr("salvando")
                                else -> tr("capturando")
                            }
                            Text(tr("%s — %d%%").format(stageText, (st.permille / 10).coerceIn(0, 100)),
                                color = Wv.text, style = MaterialTheme.typography.bodyMedium)
                            LinearProgressIndicator(
                                progress = { (st.permille / 1000f).coerceIn(0f, 1f) },
                                color = Wv.accent, trackColor = Wv.track,
                                modifier = Modifier.fillMaxWidth().padding(top = 6.dp),
                            )
                            Text(tr("decorridos %d s").format(st.ms / 1000),
                                color = Wv.label, style = MaterialTheme.typography.bodySmall,
                                modifier = Modifier.padding(top = 4.dp))
                            OutlinedButton(onClick = {
                                scope.launch(Dispatchers.IO) {
                                    runCatching { session.captureCancel() }
                                    withContext(Dispatchers.Main) { status = null }
                                }
                            }, shape = RoundedCornerShape(7.dp)) { Text(tr("Parar")) }
                        } else if (done) {
                            val st = status!!
                            Text(tr("Captura pronta"), color = Wv.accent,
                                style = MaterialTheme.typography.titleMedium)
                            Text(tr("correspondência %.0f%%").format(st.match * 100f),
                                color = Wv.text, style = MaterialTheme.typography.bodyMedium)
                            Text(tr("pico %.1f dB").format(st.peakDb), color = Wv.label,
                                style = MaterialTheme.typography.bodySmall, fontFamily = Wv.mono)
                            if (st.tuned >= 0) {
                                Text(tr("antes %.1f dB, depois %.1f dB").format(st.checkBefore, st.checkAfter),
                                    color = Wv.label, style = MaterialTheme.typography.bodySmall, fontFamily = Wv.mono)
                            }
                        } else if (failed) {
                            Text(tr("A captura falhou (resultado %d)").format(status!!.result),
                                color = Wv.accent, style = MaterialTheme.typography.bodyMedium)
                        } else if (cancelled) {
                            Text(tr("Captura cancelada"), color = Wv.label,
                                style = MaterialTheme.typography.bodyMedium)
                        } else {
                            Button(onClick = {
                                busy = true
                                scope.launch(Dispatchers.IO) {
                                    try {
                                        val r = session.captureBook(slot, cab, "CAPTURE %02d".format(slot + 1))
                                        withContext(Dispatchers.Main) {
                                            if (r == 0) {
                                                status = runCatching { session.captureStatus() }.getOrNull()
                                            } else {
                                                error = tr("Já há uma captura em andamento")
                                            }
                                        }
                                    } catch (e: Exception) {
                                        withContext(Dispatchers.Main) { error = e.message }
                                    }
                                    withContext(Dispatchers.Main) { busy = false }
                                }
                            }, enabled = !busy, shape = RoundedCornerShape(7.dp)) {
                                Text(tr("Capturar"))
                            }
                        }
                    }
                }
            }
        }
    }
    error?.let {
        AlertDialog(onDismissRequest = { error = null }, title = { Text(t("title.device_capture")) },
            text = { Text(it) },
            confirmButton = { TextButton(onClick = { error = null }) { Text(t("common.close")) } },
            containerColor = Wv.surface, textContentColor = Wv.text, titleContentColor = Wv.text)
    }
}
