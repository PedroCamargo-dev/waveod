package com.pedrocamargo.waveod.ui

import androidx.compose.foundation.Canvas
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.geometry.Offset
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.horizontalScroll
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.LazyRow
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.outlined.Add
import androidx.compose.material.icons.outlined.Delete
import androidx.compose.material.icons.outlined.PlayArrow
import androidx.compose.material.icons.outlined.Refresh
import androidx.compose.material.icons.outlined.Close
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.CircularProgressIndicator
import androidx.compose.material3.ExperimentalMaterial3Api
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.DropdownMenu
import androidx.compose.material3.DropdownMenuItem
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.ModalBottomSheet
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.SheetValue
import androidx.compose.material3.Slider
import androidx.compose.material3.SliderDefaults
import androidx.compose.material3.Switch
import androidx.compose.material3.SwitchDefaults
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.material3.rememberModalBottomSheetState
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
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import com.pedrocamargo.waveod.app.session.PedalSession
import com.pedrocamargo.waveod.core.protocol.Commands
import com.pedrocamargo.waveod.core.protocol.PresetCodec
import com.pedrocamargo.waveod.core.protocol.TcapCodec
import com.pedrocamargo.waveod.i18n.t
import com.pedrocamargo.waveod.i18n.tcapModeText
import com.pedrocamargo.waveod.i18n.tr
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import kotlinx.serialization.json.JsonArray
import kotlinx.serialization.json.JsonElement
import kotlinx.serialization.json.JsonNull
import kotlinx.serialization.json.JsonObject
import kotlinx.serialization.json.JsonPrimitive
import kotlinx.serialization.json.buildJsonObject
import kotlinx.serialization.json.contentOrNull
import kotlinx.serialization.json.float
import kotlinx.serialization.json.int
import kotlinx.serialization.json.jsonArray
import kotlinx.serialization.json.jsonObject
import kotlinx.serialization.json.jsonPrimitive
import kotlinx.serialization.json.jsonPrimitive
import kotlinx.serialization.json.long
import kotlinx.serialization.json.put
import kotlin.math.roundToInt
import com.pedrocamargo.waveod.core.protocol.GlobalSet.Ctl.Exp
import com.pedrocamargo.waveod.core.protocol.GlobalSet.Ctl.Tempo
import com.pedrocamargo.waveod.core.protocol.GlobalSet.Ctl.Picker
import com.pedrocamargo.waveod.core.protocol.GlobalSet.Ctl.Range
import com.pedrocamargo.waveod.core.protocol.GlobalSet.Ctl.Switch
import com.pedrocamargo.waveod.core.protocol.GlobalSet.Ctl.Choice


private fun JsonObject.jStr(k: String): String = (this[k] as? JsonPrimitive)?.contentOrNull.orEmpty()
private fun JsonObject.jInt(k: String): Int = (this[k] as? JsonPrimitive)?.contentOrNull?.toIntOrNull() ?: 0
private fun JsonObject.jLong(k: String): Long = (this[k] as? JsonPrimitive)?.contentOrNull?.toLongOrNull() ?: 0L
private fun JsonObject.jFloat(k: String): Float = (this[k] as? JsonPrimitive)?.contentOrNull?.toFloatOrNull() ?: 0f
private fun JsonObject.jBool(k: String): Boolean = (this[k] as? JsonPrimitive)?.contentOrNull == "true"
private fun JsonObject.jArr(k: String): JsonArray = (this[k] as? JsonArray) ?: JsonArray(emptyList())

private fun pretty(key: String): String =
    key.replace('_', ' ').replaceFirstChar { if (it.isLowerCase()) it.titlecase() else it.toString() }

internal fun kindText(kind: Int) = when (kind) {
    0 -> "vazio"; 1 -> "Clone original"; 2 -> "NAM 44,1 kHz"; 3 -> "NAM 48 kHz"; 4 -> "captura quebrada"; 5 -> "Clone longo"
    else -> "?"
}

@Composable
fun EffectsScreen(session: PedalSession, state: PedalState) {
    val scope = rememberCoroutineScope()
    var lib by remember { mutableStateOf<JsonObject?>(null) }
    var busy by remember { mutableStateOf(false) }
    var selected by remember { mutableStateOf<JsonObject?>(null) }
    var confirmRemove by remember { mutableStateOf<JsonObject?>(null) }
    var error by remember { mutableStateOf<String?>(null) }
    var source by remember { mutableStateOf("pedal") }        // the pedal's own library or the community's (wvlib)

    suspend fun reload() {
        try {
            val data = withContext(Dispatchers.IO) { session.library() }
            withContext(Dispatchers.Main) { lib = data }
        } catch (e: Exception) {
            withContext(Dispatchers.Main) { error = e.message }
        }
    }
    LaunchedEffect(Unit) { reload() }

    val pick = rememberFilePicker(arrayOf("*/*")) { file ->
        busy = true
        scope.launch(Dispatchers.IO) {
            try {
                val bytes = java.io.File(file.path).readBytes()
                val data = session.installModules(listOf(bytes))
                withContext(Dispatchers.Main) { lib = data; busy = false }
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { error = e.message; busy = false }
            }
        }
    }

    Column(Modifier.fillMaxSize()) {
        val used = lib?.jInt("used") ?: 0
        val cap = lib?.jInt("capacity") ?: 0
        ScreenHeader(
            t("title.effects"),
            tr("%d módulos").format(lib?.jArr("modules")?.size ?: 0) + "  ·  $used / $cap bytes",
            actions = {
                if (source == "pedal") {
                    OutlinedButton(onClick = { pick() }, enabled = !busy, shape = RoundedCornerShape(7.dp)) {
                        Icon(Icons.Outlined.Add, null, Modifier.size(16.dp))
                        Spacer(Modifier.width(5.dp))
                        Text(t("effects.install"))
                    }
                }
            },
            second = {
                WvChip(tr("Pedal"), source == "pedal") { source = "pedal" }
                WvChip(tr("wvlib"), source == "wvlib") { source = "wvlib" }
            },
        )
        if (source == "wvlib") {
            WvlibPanel(session, state) { data -> lib = data }
        } else if (lib == null) {
            Box(Modifier.fillMaxSize(), contentAlignment = Alignment.Center) { CircularProgressIndicator(color = Wv.accent) }
        } else {
            LazyColumn(Modifier.fillMaxSize()) {
                items(lib!!.jArr("modules").map { it.jsonObject }, key = { it.jLong("id") }) { m ->
                    EffectRow(m, onClick = { selected = m }, onRemove = { confirmRemove = m })
                }
            }
        }
    }

    selected?.let { m -> ModuleSheet(m) { selected = null } }
    confirmRemove?.let { m ->
        AlertDialog(
            onDismissRequest = { confirmRemove = null },
            title = { Text(tr("Remover módulo?")) },
            text = { Text("${m.jStr("name")} será removido da biblioteca do pedal.") },
            confirmButton = {
                TextButton(onClick = {
                    val id = m.jLong("id")
                    confirmRemove = null
                    busy = true
                    scope.launch(Dispatchers.IO) {
                        try {
                            val data = session.removeModules(listOf(id))
                            withContext(Dispatchers.Main) { lib = data; busy = false }
                        } catch (e: Exception) {
                            withContext(Dispatchers.Main) { error = e.message; busy = false }
                        }
                    }
                }) { Text(t("effects.remove"), color = Wv.error) }
            },
            dismissButton = { TextButton(onClick = { confirmRemove = null }) { Text(tr("Cancelar")) } },
            containerColor = Wv.surface, textContentColor = Wv.text, titleContentColor = Wv.text,
        )
    }
    error?.let {
        AlertDialog(onDismissRequest = { error = null }, title = { Text(tr("Efeitos")) },
            text = { Text(it) }, confirmButton = { TextButton(onClick = { error = null }) { Text(t("common.close")) } },
            containerColor = Wv.surface, textContentColor = Wv.text, titleContentColor = Wv.text)
    }
}

@Composable
private fun EffectRow(m: JsonObject, onClick: () -> Unit, onRemove: () -> Unit) {
    val menu = m.jInt("menu")
    val color = Wv.menu.getOrElse(menu) { Wv.dim }
    Row(Modifier.fillMaxWidth().clickable { onClick() }.padding(horizontal = 16.dp, vertical = 10.dp),
        verticalAlignment = Alignment.CenterVertically) {
        Box(Modifier.size(9.dp).clip(CircleShape).background(color))
        Spacer(Modifier.width(10.dp))
        Column(Modifier.weight(1f)) {
            Text(m.jStr("name"), color = Wv.text, style = MaterialTheme.typography.titleMedium, maxLines = 1,
                overflow = TextOverflow.Ellipsis)
            Text("${m.jStr("category")}  ·  ${Wv.menuNames.getOrElse(menu) { "" }}  ·  ${m.jArr("params").size} parâmetros",
                color = Wv.label, style = MaterialTheme.typography.bodySmall, maxLines = 1, overflow = TextOverflow.Ellipsis)
        }
        Text("${m.jInt("size") / 1024} KB", color = Wv.off, style = MaterialTheme.typography.bodySmall)
        IconButton(onClick = onRemove) { Icon(Icons.Outlined.Delete, "Remover", tint = Wv.off) }
    }
    HorizontalDivider(color = Wv.line.copy(alpha = 0.5f))
}

@OptIn(ExperimentalMaterial3Api::class)
@Composable
private fun ModuleSheet(m: JsonObject, onClose: () -> Unit) {
    androidx.compose.material3.ModalBottomSheet(
        onDismissRequest = onClose,
        containerColor = Wv.surface,
        contentColor = Wv.text,
    ) {
        Column(Modifier.fillMaxWidth().padding(20.dp)) {
            Text(m.jStr("name"), style = MaterialTheme.typography.headlineMedium)
            Text("${m.jStr("category")} · ${m.jStr("hex")} · ${m.jInt("size") / 1024} KB", color = Wv.label,
                style = MaterialTheme.typography.bodySmall)
            Spacer(Modifier.height(12.dp))
            val params = m.jArr("params").map { it.jsonObject }
            fun fmt(v: Float, step: Float) = if (step >= 1f) v.roundToInt().toString() else "%.1f".format(v)
            Row(Modifier.fillMaxWidth().padding(bottom = 4.dp)) {
                Text(t("effects.param"), color = Wv.off, style = MaterialTheme.typography.labelSmall,
                    modifier = Modifier.weight(1f))
                Text(t("effects.range"), color = Wv.off, style = MaterialTheme.typography.labelSmall, modifier = Modifier.width(104.dp))
                Text(t("effects.default"), color = Wv.off, style = MaterialTheme.typography.labelSmall,
                    modifier = Modifier.width(54.dp), textAlign = androidx.compose.ui.text.style.TextAlign.End)
            }
            params.forEach { p ->
                val step = p.jFloat("step")
                Row(Modifier.fillMaxWidth().padding(vertical = 3.dp), verticalAlignment = Alignment.CenterVertically) {
                    Text(p.jStr("name"), color = Wv.text, style = MaterialTheme.typography.bodyMedium,
                        maxLines = 1, overflow = TextOverflow.Ellipsis, modifier = Modifier.weight(1f))
                    Text("${fmt(p.jFloat("min"), step)}–${fmt(p.jFloat("max"), step)}", color = Wv.off,
                        style = MaterialTheme.typography.bodySmall, fontFamily = Wv.mono, modifier = Modifier.width(104.dp))
                    Text(fmt(p.jFloat("default"), step), color = Wv.text, style = MaterialTheme.typography.bodyMedium,
                        fontFamily = Wv.mono, modifier = Modifier.width(54.dp),
                        textAlign = androidx.compose.ui.text.style.TextAlign.End)
                }
            }
            Spacer(Modifier.height(16.dp))
            Button(onClick = onClose, modifier = Modifier.fillMaxWidth(), shape = RoundedCornerShape(8.dp)) {
                Text(t("common.close"))
            }
        }
    }
}

@Composable
fun NamScreen(session: PedalSession, state: PedalState) {
    val scope = rememberCoroutineScope()
    var clones by remember { mutableStateOf<JsonArray?>(null) }
    var selected by remember { mutableStateOf<Int?>(null) }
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

    Column(Modifier.fillMaxSize()) {
        ScreenHeader(t("title.nam"), tr("Capturas de NAM e do Clone original nos 20 slots")) {
            OutlinedButton(onClick = { scope.launch { reload() } }, shape = RoundedCornerShape(7.dp)) {
                Icon(Icons.Outlined.Refresh, null, Modifier.size(15.dp))
            }
        }
        if (clones == null) {
            Box(Modifier.fillMaxSize(), contentAlignment = Alignment.Center) { CircularProgressIndicator(color = Wv.accent) }
        } else {
            LazyColumn(Modifier.fillMaxSize()) {
                items((0 until 20).toList(), key = { it }) { slot ->
                    val o = clones!!.getOrNull(slot)?.jsonObject
                    val kind = o?.jInt("kind") ?: 0
                    val name = o?.jStr("name").orEmpty().ifBlank { "Slot ${slot + 1}" }
                    Row(Modifier.fillMaxWidth().clickable { selected = slot }.padding(horizontal = 16.dp, vertical = 10.dp),
                        verticalAlignment = Alignment.CenterVertically) {
                        Text("%02d".format(slot + 1), color = Wv.label, style = MaterialTheme.typography.titleMedium,
                            modifier = Modifier.width(40.dp))
                        Column(Modifier.weight(1f)) {
                            Text(name, color = if (kind == 0) Wv.off else Wv.text,
                                style = MaterialTheme.typography.titleMedium)
                            Text(tr(kindText(kind)), color = if (kind == 0) Wv.off else Wv.label,
                                style = MaterialTheme.typography.bodySmall)
                        }
                        if (kind in 2..3) Text("%.1f kHz".format(o?.jFloat("sample_rate")?.div(1000f) ?: 0f),
                            color = Wv.off, style = MaterialTheme.typography.bodySmall)
                    }
                    HorizontalDivider(color = Wv.line.copy(alpha = 0.45f))
                }
            }
        }
    }

    selected?.let { slot ->
        val o = clones?.getOrNull(slot)?.jsonObject
        NamSheet(session, slot, o, canConvert = session.canCloneFit(), busy = busy,
            onBusy = { busy = it }, onClose = { selected = null }, onDone = {
                selected = null
                scope.launch { reload() }
            }, onError = { error = it })
    }
    error?.let {
        AlertDialog(onDismissRequest = { error = null }, title = { Text(tr("NAM / Clone")) }, text = { Text(it) },
            confirmButton = { TextButton(onClick = { error = null }) { Text(t("common.close")) } },
            containerColor = Wv.surface, textContentColor = Wv.text, titleContentColor = Wv.text)
    }
}

@OptIn(ExperimentalMaterial3Api::class)
@Composable
private fun NamSheet(
    session: PedalSession, slot: Int, existing: JsonObject?, canConvert: Boolean, busy: Boolean,
    onBusy: (Boolean) -> Unit, onClose: () -> Unit, onDone: () -> Unit, onError: (String) -> Unit,
) {
    val scope = rememberCoroutineScope()
    var picked by remember { mutableStateOf<Picked?>(null) }
    var name by remember { mutableStateOf(existing?.jStr("name").orEmpty()) }
    var clone by remember { mutableStateOf(false) }
    var progress by remember { mutableStateOf<JsonObject?>(null) }
    LaunchedEffect(busy) {
        while (busy) {
            progress = session.progress()
            kotlinx.coroutines.delay(250)
        }
        progress = null
    }
    val pick = rememberFilePicker(arrayOf("*/*")) { picked = it }

    androidx.compose.material3.ModalBottomSheet(onDismissRequest = onClose, containerColor = Wv.surface, contentColor = Wv.text) {
        Column(Modifier.fillMaxWidth().padding(20.dp)) {
            Text(tr("Slot %d").format(slot + 1), style = MaterialTheme.typography.headlineMedium)
            Text(existing?.let { tr(kindText(it.jInt("kind"))) } ?: tr("vazio"), color = Wv.label,
                style = MaterialTheme.typography.bodySmall)
            Spacer(Modifier.height(14.dp))
            OutlinedButton(onClick = { pick() }, modifier = Modifier.fillMaxWidth(), shape = RoundedCornerShape(7.dp)) {
                Text(picked?.name ?: "Escolher um .nam")
            }
            Spacer(Modifier.height(10.dp))
            OutlinedTextField(value = name, onValueChange = { name = it.take(16) }, label = { Text(tr("Nome")) },
                singleLine = true, modifier = Modifier.fillMaxWidth())
            if (canConvert) {
                Spacer(Modifier.height(8.dp))
                Row(verticalAlignment = Alignment.CenterVertically) {
                    Switch(checked = clone, onCheckedChange = { clone = it },
                        colors = SwitchDefaults.colors(checkedThumbColor = Wv.bg, checkedTrackColor = Wv.accent))
                    Spacer(Modifier.width(8.dp))
                    Text(if (clone) "Converter para o Clone original" else "NAM A2-Lite nativo",
                        color = Wv.label, style = MaterialTheme.typography.bodyMedium)
                }
            }
            Spacer(Modifier.height(16.dp))
            Button(
                onClick = {
                    val p = picked ?: return@Button
                    onBusy(true)
                    scope.launch(Dispatchers.IO) {
                        try {
                            if (clone) session.writeCloneFit(slot, p.path, name)
                            else session.writeNam(slot, p.path, name, false)
                            withContext(Dispatchers.Main) { onBusy(false); onDone() }
                        } catch (e: Exception) {
                            withContext(Dispatchers.Main) { onBusy(false); onError(e.message ?: "falhou") }
                        }
                    }
                },
                enabled = picked != null && !busy,
                modifier = Modifier.fillMaxWidth(), shape = RoundedCornerShape(8.dp),
            ) {
                if (busy) CircularProgressIndicator(Modifier.size(18.dp), color = Wv.accentInk, strokeWidth = 2.dp)
                else Text(if (clone) "Converter e gravar" else "Gravar no slot")
            }
            progress?.let { pg ->
                val done = (pg["done"] as? JsonPrimitive)?.content?.toFloatOrNull() ?: 0f
                val total = (pg["total"] as? JsonPrimitive)?.content?.toFloatOrNull() ?: 0f
                Spacer(Modifier.height(8.dp))
                androidx.compose.material3.LinearProgressIndicator(
                    progress = { if (total > 0f) (done / total).coerceIn(0f, 1f) else 0f },
                    modifier = Modifier.fillMaxWidth(), color = Wv.accent, trackColor = Wv.track,
                )
                Spacer(Modifier.height(4.dp))
                Text("${done.roundToInt()} / ${total.roundToInt()} " + ((pg["unit"] as? JsonPrimitive)?.content ?: ""),
                    color = Wv.off, style = MaterialTheme.typography.bodySmall, fontFamily = Wv.mono)
            }
            if (existing != null && name.isNotBlank() && name != existing.jStr("name")) {
                Spacer(Modifier.height(6.dp))
                OutlinedButton(onClick = {
                    onBusy(true)
                    scope.launch(Dispatchers.IO) {
                        try {
                            session.renameClone(slot, name)
                            withContext(Dispatchers.Main) { onBusy(false); onDone() }
                        } catch (e: Exception) {
                            withContext(Dispatchers.Main) { onBusy(false); onError(e.message ?: "falhou") }
                        }
                    }
                }, enabled = !busy, modifier = Modifier.fillMaxWidth(), shape = RoundedCornerShape(7.dp)) {
                    Text(tr("Só renomear"))
                }
            }
            if (existing != null && existing.jInt("kind") != 0) {
                Spacer(Modifier.height(6.dp))
                var confirm by remember { mutableStateOf(false) }
                TextButton(onClick = { confirm = true }, enabled = !busy, modifier = Modifier.fillMaxWidth()) {
                    Text(tr("Apagar slot"), color = Wv.off)
                }
                if (confirm) AlertDialog(
                    onDismissRequest = { confirm = false },
                    title = { Text(tr("Apagar o slot %d?").format(slot + 1)) },
                    text = { Text(tr("O clone é removido do pedal; presets que usam este slot ficam sem ele.")) },
                    confirmButton = {
                        TextButton(onClick = {
                            confirm = false
                            onBusy(true)
                            scope.launch(Dispatchers.IO) {
                                try {
                                    session.deleteClone(slot)
                                    withContext(Dispatchers.Main) { onBusy(false); onDone() }
                                } catch (e: Exception) {
                                    withContext(Dispatchers.Main) { onBusy(false); onError(e.message ?: "falhou") }
                                }
                            }
                        }) { Text(tr("Apagar"), color = Wv.error) }
                    },
                    dismissButton = { TextButton(onClick = { confirm = false }) { Text(tr("Cancelar")) } },
                    containerColor = Wv.surface, textContentColor = Wv.text, titleContentColor = Wv.text,
                )
            }
            Spacer(Modifier.height(8.dp))
            TextButton(onClick = onClose, modifier = Modifier.fillMaxWidth()) { Text(tr("Cancelar")) }
        }
    }
}

@Composable
fun IrsScreen(session: PedalSession, state: PedalState) {
    val scope = rememberCoroutineScope()
    var irs by remember { mutableStateOf<JsonArray?>(null) }
    var selected by remember { mutableStateOf<Int?>(null) }
    var error by remember { mutableStateOf<String?>(null) }

    suspend fun reload() {
        try {
            val data = withContext(Dispatchers.IO) { session.irs() }
            withContext(Dispatchers.Main) { irs = data }
        } catch (e: Exception) {
            withContext(Dispatchers.Main) { error = e.message }
        }
    }
    LaunchedEffect(Unit) { reload() }

    Column(Modifier.fillMaxSize()) {
        ScreenHeader(t("title.irs"), tr("20 slots de resposta de impulso")) {
            OutlinedButton(onClick = { scope.launch { reload() } }, shape = RoundedCornerShape(7.dp)) {
                Icon(Icons.Outlined.Refresh, null, Modifier.size(15.dp))
            }
        }
        if (irs == null) {
            Box(Modifier.fillMaxSize(), contentAlignment = Alignment.Center) { CircularProgressIndicator(color = Wv.accent) }
        } else {
            LazyColumn(Modifier.fillMaxSize()) {
                items(irs!!.map { it.jsonObject }, key = { it.jInt("slot") }) { s ->
                    val used = s.jBool("used")
                    Row(Modifier.fillMaxWidth().clickable { selected = s.jInt("slot") }.padding(horizontal = 16.dp, vertical = 10.dp),
                        verticalAlignment = Alignment.CenterVertically) {
                        Text("%02d".format(s.jInt("slot") + 1), color = Wv.label,
                            style = MaterialTheme.typography.titleMedium, modifier = Modifier.width(40.dp))
                        Column(Modifier.weight(1f)) {
                            Text(s.jStr("name"), color = if (used) Wv.text else Wv.off,
                                style = MaterialTheme.typography.titleMedium)
                            Text(if (used) tr("IR gravada") else tr("vazio"), color = if (used) Wv.label else Wv.off,
                                style = MaterialTheme.typography.bodySmall)
                        }
                        val samples = (s["samples"] as? JsonArray)
                        if (samples != null) {
                            Waveform(samples.map { it.jsonPrimitive.contentOrNull?.toFloatOrNull() ?: 0f })
                        }
                    }
                    HorizontalDivider(color = Wv.line.copy(alpha = 0.45f))
                }
            }
        }
    }
    selected?.let { slot ->
        val s = irs?.getOrNull(slot)?.jsonObject
        IrSheet(session, slot, s, onClose = { selected = null }, onDone = { selected = null; scope.launch { reload() } },
            onError = { error = it })
    }
    error?.let {
        AlertDialog(onDismissRequest = { error = null }, title = { Text(tr("IRs")) }, text = { Text(it) },
            confirmButton = { TextButton(onClick = { error = null }) { Text(t("common.close")) } },
            containerColor = Wv.surface, textContentColor = Wv.text, titleContentColor = Wv.text)
    }
}

@Composable
private fun Waveform(samples: List<Float>) {
    Canvas(Modifier.width(90.dp).height(28.dp)) {
        if (samples.isEmpty()) return@Canvas
        val mid = size.height / 2
        val step = samples.size.toFloat() / size.width
        for (x in 0 until size.width.toInt()) {
            val i = (x * step).toInt().coerceIn(0, samples.lastIndex)
            val v = samples[i].coerceIn(-1f, 1f)
            drawLine(Wv.accent.copy(alpha = 0.85f), androidx.compose.ui.geometry.Offset(x.toFloat(), mid - v * mid),
                androidx.compose.ui.geometry.Offset(x.toFloat(), mid + v * mid), strokeWidth = 1.2f)
        }
    }
}

@OptIn(ExperimentalMaterial3Api::class)
@Composable
private fun IrSheet(session: PedalSession, slot: Int, existing: JsonObject?, onClose: () -> Unit, onDone: () -> Unit, onError: (String) -> Unit) {
    val scope = rememberCoroutineScope()
    var picked by remember { mutableStateOf<Picked?>(null) }
    var name by remember { mutableStateOf(existing?.jStr("name").orEmpty()) }
    var normalize by remember { mutableStateOf(false) }
    var busy by remember { mutableStateOf(false) }
    var preview by remember { mutableStateOf<JsonObject?>(null) }
    var previewError by remember { mutableStateOf<String?>(null) }
    val pick = rememberFilePicker(arrayOf("*/*")) { it -> picked = it }
    LaunchedEffect(picked?.path, normalize) {
        val f = picked ?: run { preview = null; return@LaunchedEffect }
        try {
            val p = withContext(Dispatchers.IO) { session.irPreview(f.path, normalize) }
            withContext(Dispatchers.Main) {
                preview = p
                previewError = null
                if (name.isBlank()) name = p.jStr("name")
            }
        } catch (e: Exception) {
            withContext(Dispatchers.Main) { previewError = e.message; preview = null }
        }
    }

    androidx.compose.material3.ModalBottomSheet(onDismissRequest = onClose, containerColor = Wv.surface, contentColor = Wv.text) {
        Column(Modifier.fillMaxWidth().padding(20.dp)) {
            Text(tr("Slot %d").format(slot + 1), style = MaterialTheme.typography.headlineMedium)
            Row(verticalAlignment = Alignment.CenterVertically) {
                Text(existing?.let { if (it.jBool("used")) tr("IR gravada") else tr("vazio") } ?: tr("vazio"), color = Wv.label,
                    style = MaterialTheme.typography.bodySmall, modifier = Modifier.weight(1f))
                if (existing?.jBool("used") == true) {
                    var confirm by remember { mutableStateOf(false) }
                    TextButton(onClick = { confirm = true }, enabled = !busy) { Text(tr("Apagar"), color = Wv.off) }
                    if (confirm) AlertDialog(
                        onDismissRequest = { confirm = false },
                        title = { Text(tr("Apagar a IR do slot %d?").format(slot + 1)) },
                        text = { Text(tr("O slot fica vazio; presets que usam esta IR deixam de ter o filtro.")) },
                        confirmButton = {
                            TextButton(onClick = {
                                confirm = false
                                busy = true
                                scope.launch(Dispatchers.IO) {
                                    try {
                                        session.deleteIrSlot(slot)
                                        withContext(Dispatchers.Main) { busy = false; onDone() }
                                    } catch (e: Exception) {
                                        withContext(Dispatchers.Main) { busy = false; onError(e.message ?: "falhou") }
                                    }
                                }
                            }) { Text(tr("Apagar"), color = Wv.error) }
                        },
                        dismissButton = { TextButton(onClick = { confirm = false }) { Text(tr("Cancelar")) } },
                        containerColor = Wv.surface, textContentColor = Wv.text, titleContentColor = Wv.text,
                    )
                }
            }
            Spacer(Modifier.height(14.dp))
            OutlinedButton(onClick = { pick() }, modifier = Modifier.fillMaxWidth(), shape = RoundedCornerShape(7.dp)) {
                Text(picked?.name ?: "Escolher um .wav")
            }
            preview?.let { p ->
                Spacer(Modifier.height(8.dp))
                CardBox {
                    val samples = (p["samples"] as? JsonArray)?.map { it.jsonPrimitive.contentOrNull?.toFloatOrNull() ?: 0f }
                        ?: emptyList()
                    Row(verticalAlignment = Alignment.CenterVertically) {
                        Waveform(samples)
                        Spacer(Modifier.width(10.dp))
                        Column {
                            Text("${p.jStr("fmt")} ${p.jInt("bits")} bits · ${p.jInt("rate") / 1000} kHz · ${p.jInt("channels")} ch",
                                color = Wv.text, style = MaterialTheme.typography.bodySmall)
                            Text("${p.jInt("frames")} quadros · ${"%.1f".format((p["ms"] as JsonPrimitive).content.toDouble())} ms",
                                color = Wv.label, style = MaterialTheme.typography.bodySmall)
                        }
                    }
                    Text(
                        (if (p.jBool("resampled")) "Reamostrada para 44,1 kHz · " else "") +
                            (if (p.jBool("cut")) "cortada em ${p.jInt("kept")} quadros · " else "") +
                            (if (p.jBool("normalized")) "normalizada ${"%.1f".format((p["gain_db"] as JsonPrimitive).content.toDouble())} dB" else
                                "pico ${"%.1f".format((p["peak_db"] as JsonPrimitive).content.toDouble())} dBFS"),
                        color = if (p.jBool("clipped")) Wv.error else Wv.off,
                        style = MaterialTheme.typography.bodySmall,
                    )
                    if (p.jBool("clipped")) Text(tr("O arquivo estoura; vai ser limitado."), color = Wv.error,
                        style = MaterialTheme.typography.bodySmall)
                    Spacer(Modifier.height(8.dp))
                    IrResponse(samples)
                }
            }
            previewError?.let { Text(it, color = Wv.error, style = MaterialTheme.typography.bodySmall) }
            Spacer(Modifier.height(10.dp))
            OutlinedTextField(value = name, onValueChange = { name = it.take(16) }, label = { Text(tr("Nome")) },
                singleLine = true, modifier = Modifier.fillMaxWidth())
            Row(verticalAlignment = Alignment.CenterVertically, modifier = Modifier.padding(vertical = 8.dp)) {
                Switch(checked = normalize, onCheckedChange = { normalize = it },
                    colors = SwitchDefaults.colors(checkedThumbColor = Wv.bg, checkedTrackColor = Wv.accent))
                Spacer(Modifier.width(8.dp))
                Text(tr("Normalizar ao padrão de fábrica"), color = Wv.label, style = MaterialTheme.typography.bodyMedium)
            }
            Button(
                onClick = {
                    val p = picked
                    if (p == null) {
                        if (name.isNotBlank()) {
                            busy = true
                            scope.launch(Dispatchers.IO) {
                                try {
                                    session.renameIrSlot(slot, name)
                                    withContext(Dispatchers.Main) { busy = false; onDone() }
                                } catch (e: Exception) {
                                    withContext(Dispatchers.Main) { busy = false; onError(e.message ?: "falhou") }
                                }
                            }
                        }
                        return@Button
                    }
                    busy = true
                    scope.launch(Dispatchers.IO) {
                        try {
                            session.writeIrFile(slot, p.path, name, normalize)
                            withContext(Dispatchers.Main) { busy = false; onDone() }
                        } catch (e: Exception) {
                            withContext(Dispatchers.Main) { busy = false; onError(e.message ?: "falhou") }
                        }
                    }
                },
                enabled = !busy && (picked != null || name.isNotBlank()),
                modifier = Modifier.fillMaxWidth(), shape = RoundedCornerShape(8.dp),
            ) {
                if (busy) CircularProgressIndicator(Modifier.size(18.dp), color = Wv.accentInk, strokeWidth = 2.dp)
                else Text(if (picked != null) "Converter e gravar" else "Renomear")
            }
            Spacer(Modifier.height(8.dp))
            TextButton(onClick = onClose, modifier = Modifier.fillMaxWidth()) { Text(tr("Cancelar")) }
        }
    }
}

/** the three capture modes (TcapCodec), capitalised as the screen's other labels */
private fun captureMode(mode: Int): String =
    tcapModeText(mode).replaceFirstChar { if (it.isLowerCase()) it.titlecase() else it.toString() }

/**
 * The pedal's 50 tone capture memories (protocol 27). The capture itself stays on the pedal: here the list, what the
 * picked slot holds, and a rename or a delete. The Studio on the PC (Tone Capture) writes and exports them.
 */
@Composable
fun CapturesScreen(session: PedalSession, state: PedalState) {
    val scope = rememberCoroutineScope()
    var slots by remember { mutableStateOf<List<TcapCodec.Entry>?>(null) }
    var selected by remember { mutableStateOf<Int?>(null) }
    var error by remember { mutableStateOf<String?>(null) }
    val canTcap = (state.status?.protocol ?: 0) >= Commands.TCAP_PROTOCOL

    suspend fun reload() {
        try {
            val data = withContext(Dispatchers.IO) { session.tcaps() }
            withContext(Dispatchers.Main) { slots = data }
        } catch (e: Exception) {
            withContext(Dispatchers.Main) { error = e.message }
        }
    }
    LaunchedEffect(canTcap) { if (canTcap && slots == null) reload() }

    Column(Modifier.fillMaxSize()) {
        ScreenHeader(t("title.captures"), tr("As 50 capturas de timbre do pedal")) {
            if (canTcap) {
                OutlinedButton(onClick = { scope.launch { reload() } }, shape = RoundedCornerShape(7.dp)) {
                    Icon(Icons.Outlined.Refresh, null, Modifier.size(15.dp))
                }
            }
        }
        when {
            !canTcap && state.status != null -> Box(Modifier.fillMaxSize().padding(20.dp)) {
                Text(tr("O pedal não tem o banco de capturas (protocolo %d).").format(state.status?.protocol ?: 0),
                    color = Wv.label, style = MaterialTheme.typography.bodyMedium)
            }
            slots == null -> Box(Modifier.fillMaxSize(), contentAlignment = Alignment.Center) {
                CircularProgressIndicator(color = Wv.accent)
            }
            else -> {
                val bySlot = slots!!.associateBy { it.slot }
                LazyColumn(Modifier.fillMaxSize()) {
                    items((0 until TcapCodec.SLOTS).toList(), key = { it }) { slot ->
                        val e = bySlot[slot]
                        val used = e?.used == true
                        Row(
                            Modifier.fillMaxWidth()
                                .clickable(enabled = used) { selected = slot }
                                .padding(horizontal = 16.dp, vertical = 10.dp),
                            verticalAlignment = Alignment.CenterVertically,
                        ) {
                            Text("%02d".format(slot + 1), color = Wv.label,
                                style = MaterialTheme.typography.titleMedium, modifier = Modifier.width(40.dp))
                            Column(Modifier.weight(1f)) {
                                Text(if (used) e?.name.orEmpty().ifBlank { "Slot ${slot + 1}" } else tr("vazio"),
                                    color = if (used) Wv.text else Wv.off,
                                    style = MaterialTheme.typography.titleMedium)
                                Text(if (used) captureMode(e!!.mode) else "",
                                    color = if (used) Wv.label else Wv.off,
                                    style = MaterialTheme.typography.bodySmall)
                            }
                        }
                        HorizontalDivider(color = Wv.line.copy(alpha = 0.45f))
                    }
                }
            }
        }
    }
    selected?.let { slot ->
        CaptureSheet(session, slot, onClose = { selected = null },
            onDone = { list -> selected = null; slots = list }, onError = { error = it })
    }
    error?.let {
        AlertDialog(onDismissRequest = { error = null }, title = { Text(t("title.captures")) },
            text = { Text(it) },
            confirmButton = { TextButton(onClick = { error = null }) { Text(t("common.close")) } },
            containerColor = Wv.surface, textContentColor = Wv.text, titleContentColor = Wv.text)
    }
}

@Composable
private fun CaptureDetail(label: String, value: String) {
    Row(Modifier.fillMaxWidth().padding(vertical = 3.dp), verticalAlignment = Alignment.Top) {
        Text(label, color = Wv.label, style = MaterialTheme.typography.bodySmall, modifier = Modifier.width(84.dp))
        Text(value, color = Wv.text, style = MaterialTheme.typography.bodyMedium, modifier = Modifier.weight(1f))
    }
}

@OptIn(ExperimentalMaterial3Api::class)
@Composable
private fun CaptureSheet(
    session: PedalSession, slot: Int, onClose: () -> Unit, onDone: (List<TcapCodec.Entry>) -> Unit,
    onError: (String) -> Unit,
) {
    val scope = rememberCoroutineScope()
    var rec by remember { mutableStateOf<TcapCodec.Record?>(null) }
    var failed by remember { mutableStateOf(false) }
    var name by remember { mutableStateOf("") }
    var busy by remember { mutableStateOf(false) }
    var confirm by remember { mutableStateOf(false) }
    // A swipe-down (or the back gesture) while a rename or delete is in flight must not hide the sheet and leave
    // it invisible: the state refuses to reach Hidden while busy. `remember` keeps the lambda's identity stable —
    // rememberModalBottomSheetState uses it as a key, and a new lambda every frame would recreate the state.
    val confirmHide = remember { { value: SheetValue -> value != SheetValue.Hidden || !busy } }
    val sheetState = rememberModalBottomSheetState(confirmValueChange = confirmHide)
    LaunchedEffect(slot) {
        try {
            val r = withContext(Dispatchers.IO) { session.tcapRecord(slot) }
            withContext(Dispatchers.Main) {
                rec = r
                failed = r == null
                if (r != null) name = r.name
            }
        } catch (e: Exception) {
            withContext(Dispatchers.Main) { failed = true }
        }
    }

    ModalBottomSheet(onDismissRequest = { if (!busy) onClose() }, sheetState = sheetState,
        containerColor = Wv.surface, contentColor = Wv.text) {
        Column(Modifier.fillMaxWidth().padding(20.dp)) {
            Text(tr("Slot %d").format(slot + 1), style = MaterialTheme.typography.headlineMedium)
            val r = rec
            when {
                failed -> Text(tr("A captura não pôde ser lida."), color = Wv.error,
                    style = MaterialTheme.typography.bodyMedium)
                r == null -> Box(Modifier.fillMaxWidth().padding(vertical = 18.dp), contentAlignment = Alignment.Center) {
                    CircularProgressIndicator(color = Wv.accent)
                }
                else -> {
                    Text(captureMode(r.mode), color = Wv.label, style = MaterialTheme.typography.bodySmall)
                    Spacer(Modifier.height(12.dp))
                    CardBox {
                        CaptureDetail(tr("Fonte"), r.sourceName.ifBlank { "—" } +
                            if (r.sourceId != 0L) " · 0x%08X".format(r.sourceId) else "")
                        CaptureDetail(tr("Nível"), "%+.1f dB".format(r.levelDb))
                        Text("${r.taps.size} taps · %.1f ms · %.1f kHz".format(r.tapsMs,
                            (if (r.sampleRate != 0) r.sampleRate else TcapCodec.RATE) / 1000f),
                            color = Wv.off, style = MaterialTheme.typography.bodySmall)
                    }
                    Spacer(Modifier.height(14.dp))
                    OutlinedTextField(value = name, onValueChange = { name = it.take(TcapCodec.NAME_LEN) },
                        label = { Text(tr("Nome")) }, singleLine = true, modifier = Modifier.fillMaxWidth())
                    Spacer(Modifier.height(10.dp))
                    Button(
                        onClick = {
                            busy = true
                            scope.launch(Dispatchers.IO) {
                                try {
                                    val list = session.tcapRename(slot, name)
                                    withContext(Dispatchers.Main) { busy = false; onDone(list) }
                                } catch (e: Exception) {
                                    withContext(Dispatchers.Main) { busy = false; onError(e.message ?: "falhou") }
                                }
                            }
                        },
                        enabled = !busy && name.isNotBlank() && name != r.name,
                        modifier = Modifier.fillMaxWidth(), shape = RoundedCornerShape(8.dp),
                    ) {
                        if (busy) CircularProgressIndicator(Modifier.size(18.dp), color = Wv.accentInk, strokeWidth = 2.dp)
                        else Text(tr("Renomear"))
                    }
                    TextButton(onClick = { confirm = true }, enabled = !busy, modifier = Modifier.fillMaxWidth()) {
                        Text(tr("Apagar captura"), color = Wv.off)
                    }
                }
            }
            Spacer(Modifier.height(8.dp))
            TextButton(onClick = onClose, enabled = !busy, modifier = Modifier.fillMaxWidth()) { Text(tr("Cancelar")) }
        }
    }
    if (confirm) AlertDialog(
        onDismissRequest = { confirm = false },
        title = { Text(tr("Apagar a captura do slot %d?").format(slot + 1)) },
        text = {
            Text(tr("A captura é removida do pedal e o slot fica vazio. Um preset que usa este slot mantém o bloco, que passa o sinal."))
        },
        confirmButton = {
            TextButton(onClick = {
                confirm = false
                busy = true
                scope.launch(Dispatchers.IO) {
                    try {
                        val list = session.tcapDelete(slot)
                        withContext(Dispatchers.Main) { busy = false; onDone(list) }
                    } catch (e: Exception) {
                        withContext(Dispatchers.Main) { busy = false; onError(e.message ?: "falhou") }
                    }
                }
            }) { Text(tr("Apagar"), color = Wv.error) }
        },
        dismissButton = { TextButton(onClick = { confirm = false }) { Text(tr("Cancelar")) } },
        containerColor = Wv.surface, textContentColor = Wv.text, titleContentColor = Wv.text,
    )
}

@Composable
fun DrumsScreen(session: PedalSession, state: PedalState) {
    val scope = rememberCoroutineScope()
    var drums by remember { mutableStateOf<JsonObject?>(null) }
    var pattern by remember { mutableStateOf<JsonObject?>(null) }
    var selected by remember { mutableStateOf<Int?>(null) }
    var renaming by remember { mutableStateOf<Int?>(null) }
    var importing by remember { mutableStateOf(false) }
    var error by remember { mutableStateOf<String?>(null) }

    suspend fun reload() {
        try {
            val d = withContext(Dispatchers.IO) { session.drums() }
            withContext(Dispatchers.Main) { drums = d }
        } catch (e: Exception) {
            withContext(Dispatchers.Main) { error = e.message }
        }
    }
    LaunchedEffect(Unit) { reload() }

    Column(Modifier.fillMaxSize()) {
        val d = drums
        ScreenHeader(
            t("title.drums"),
            tr("%d lugares · %d sons · até %d eventos").format(
                d?.jInt("places") ?: 0, d?.jInt("sounds") ?: 0, d?.jInt("max_events") ?: 0),
        ) {
            TextButton(onClick = { importing = true }) { Text(tr("Importar .mid")) }
            OutlinedButton(onClick = { scope.launch { reload() } }, shape = RoundedCornerShape(7.dp)) {
                Icon(Icons.Outlined.Refresh, null, Modifier.size(15.dp))
            }
        }
        if (drums == null) {
            Box(Modifier.fillMaxSize(), contentAlignment = Alignment.Center) { CircularProgressIndicator(color = Wv.accent) }
        } else {
            val slots = drums!!.jArr("slots")
            LazyColumn(Modifier.fillMaxSize()) {
                items((0 until slots.size).toList(), key = { it }) { i ->
                    val o = slots.getOrNull(i) as? JsonObject
                    val playingHere = drums!!.jInt("playing_place") == i && drums!!.jBool("playing")
                    Row(Modifier.fillMaxWidth().clickable {
                        selected = i
                        if (o != null) scope.launch(Dispatchers.IO) {
                            try {
                                val p = session.drumPattern(i)
                                withContext(Dispatchers.Main) { pattern = p }
                            } catch (e: Exception) {
                                withContext(Dispatchers.Main) { pattern = null }
                            }
                        } else pattern = null
                    }.padding(horizontal = 16.dp, vertical = 9.dp), verticalAlignment = Alignment.CenterVertically) {
                        Text("%02d".format(i + 1), color = Wv.label, style = MaterialTheme.typography.titleMedium,
                            modifier = Modifier.width(40.dp))
                        Column(Modifier.weight(1f)) {
                            Text(o?.jStr("name")?.ifBlank { tr("Padrão %d").format(i + 1) } ?: tr("vazio"),
                                color = if (o == null) Wv.off else Wv.text, style = MaterialTheme.typography.titleMedium)
                            if (o != null) Text("${o.jInt("bpm")} BPM · " + tr("%d eventos").format(o.jInt("events")) + if (o.jBool("once")) " · " + tr("uma vez") else "",
                                color = Wv.label, style = MaterialTheme.typography.bodySmall)
                        }
                        if (o != null) {
                            IconButton(onClick = {
                                scope.launch(Dispatchers.IO) {
                                    try {
                                        val d = session.drumPlay(i, !playingHere)
                                        withContext(Dispatchers.Main) { drums = d }
                                    } catch (e: Exception) {
                                        withContext(Dispatchers.Main) { error = e.message }
                                    }
                                }
                            }) {
                                Icon(if (playingHere) Icons.Outlined.Close else Icons.Outlined.PlayArrow,
                                    if (playingHere) "Parar" else "Tocar", tint = if (playingHere) Wv.accent else Wv.text)
                            }
                            IconButton(onClick = { renaming = i }) { Icon(Icons.Outlined.Add, "Renomear", tint = Wv.off) }
                            IconButton(onClick = {
                                scope.launch(Dispatchers.IO) {
                                    try {
                                        val d = session.drumEmpty(i)
                                        withContext(Dispatchers.Main) { drums = d; pattern = null }
                                    } catch (e: Exception) {
                                        withContext(Dispatchers.Main) { error = e.message }
                                    }
                                }
                            }) { Icon(Icons.Outlined.Delete, "Esvaziar", tint = Wv.off) }
                        }
                    }
                    HorizontalDivider(color = Wv.line.copy(alpha = 0.45f))
                }
            }
        }
        pattern?.let { p ->
            Row(Modifier.fillMaxWidth().background(Wv.surface).padding(horizontal = 16.dp, vertical = 10.dp),
                verticalAlignment = Alignment.CenterVertically) {
                Text(p.jStr("name"), color = Wv.text, style = MaterialTheme.typography.titleMedium, modifier = Modifier.weight(1f))
                Text("${p.jInt("events")} eventos · ${"%.1f".format(p.jInt("length") / 1000.0)} s",
                    color = Wv.label, style = MaterialTheme.typography.bodySmall)
            }
        }
    }

    if (importing) MidiImportDialog(session, drums, selected, onClose = { importing = false }) { updated ->
        drums = updated
        pattern = null
    }
    renaming?.let { place ->
        var name by remember(place) { mutableStateOf("") }
        AlertDialog(onDismissRequest = { renaming = null }, title = { Text(tr("Renomear padrão")) },
            text = { OutlinedTextField(value = name, onValueChange = { name = it.take(16) }, label = { Text(tr("Nome")) }, singleLine = true) },
            confirmButton = {
                TextButton(onClick = {
                    val n = name.trim()
                    renaming = null
                    if (n.isNotEmpty()) scope.launch(Dispatchers.IO) {
                        try {
                            val d = session.drumRename(place, n)
                            withContext(Dispatchers.Main) { drums = d }
                        } catch (e: Exception) {
                            withContext(Dispatchers.Main) { error = e.message }
                        }
                    }
                }) { Text(tr("Salvar")) }
            },
            dismissButton = { TextButton(onClick = { renaming = null }) { Text(tr("Cancelar")) } },
            containerColor = Wv.surface, textContentColor = Wv.text, titleContentColor = Wv.text)
    }
    error?.let {
        AlertDialog(onDismissRequest = { error = null }, title = { Text(tr("Bateria")) }, text = { Text(it) },
            confirmButton = { TextButton(onClick = { error = null }) { Text(t("common.close")) } },
            containerColor = Wv.surface, textContentColor = Wv.text, titleContentColor = Wv.text)
    }
}

@Composable
fun GlobalScreen(session: PedalSession, state: PedalState) {
    val scope = rememberCoroutineScope()
    var settings by remember { mutableStateOf<JsonObject?>(null) }
    var profiles by remember { mutableStateOf<JsonObject?>(null) }
    var error by remember { mutableStateOf<String?>(null) }
    var busy by remember { mutableStateOf(false) }
    var renamingProfile by remember { mutableStateOf<Int?>(null) }
    var copyingProfile by remember { mutableStateOf(false) }

    suspend fun reload() {
        try {
            val s = withContext(Dispatchers.IO) { session.settings() }
            val p = withContext(Dispatchers.IO) { runCatching { session.eqProfiles() }.getOrNull() }
            withContext(Dispatchers.Main) { settings = s; profiles = p }
        } catch (e: Exception) {
            withContext(Dispatchers.Main) { error = e.message }
        }
    }
    LaunchedEffect(Unit) { reload() }

    fun set(name: String, value: Float, alsoProfiles: Boolean = false) {
        busy = true
        scope.launch(Dispatchers.IO) {
            try {
                val out = session.setSettings(buildJsonObject { put(name, JsonPrimitive(value)) })
                val p = if (alsoProfiles) runCatching { session.eqProfiles() }.getOrNull() else null
                withContext(Dispatchers.Main) {
                    settings = out
                    if (p != null) profiles = p
                    busy = false
                }
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { error = e.message; busy = false }
            }
        }
    }

    fun setEq(i: Int, value: Float) {
        busy = true
        scope.launch(Dispatchers.IO) {
            try {
                val out = session.setSettings(buildJsonObject {
                    put("eq", buildJsonObject { put(i.toString(), JsonPrimitive(value)) })
                })
                withContext(Dispatchers.Main) { settings = out; busy = false }
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { error = e.message; busy = false }
            }
        }
    }

    fun renameProfile(i: Int, name: String) {
        busy = true
        scope.launch(Dispatchers.IO) {
            try {
                val p = session.eqProfiles(1, i, name)
                withContext(Dispatchers.Main) { profiles = p; busy = false }
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { error = e.message; busy = false }
            }
        }
    }

    fun copyProfile(to: Int) {
        busy = true
        scope.launch(Dispatchers.IO) {
            try {
                val p = session.eqProfiles(2, to)
                withContext(Dispatchers.Main) { profiles = p; busy = false }
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { error = e.message; busy = false }
            }
        }
    }

    Column(Modifier.fillMaxSize()) {
        ScreenHeader(t("title.global"), t("subtitle.global")) {
            TextButton(onClick = {
                state.controlsIndex = null
                state.controlsGlobal = true
                state.controlsOpen = true
            }) { Text(tr("Controles globais")) }
            if (busy) {
                CircularProgressIndicator(Modifier.size(16.dp), color = Wv.accent, strokeWidth = 2.dp)
            }
            OutlinedButton(onClick = { scope.launch { reload() } }, shape = RoundedCornerShape(7.dp)) {
                Icon(Icons.Outlined.Refresh, null, Modifier.size(15.dp))
            }
        }
        if (settings == null) {
            Box(Modifier.fillMaxSize(), contentAlignment = Alignment.Center) { CircularProgressIndicator(color = Wv.accent) }
        } else {
            val s = settings!!
            LazyColumn(Modifier.fillMaxSize().padding(horizontal = 12.dp)) {
                for (card in com.pedrocamargo.waveod.core.protocol.GlobalSet.CARDS) {
                    val rows = card.rows.filter { s[it.name] is JsonObject }
                    if (rows.isEmpty()) continue
                    item(key = "card_" + card.id) {
                        SectionTitle(tr(card.title))
                    }
                    items(rows, key = { it.name }) { r ->
                        val o = s[r.name] as JsonObject
                        GlobalRow(r, o, s, enabled = !busy) { v -> set(r.name, v) }
                    }
                    item(key = "gap_" + card.id) { Spacer(Modifier.height(6.dp)) }
                }
                item {
                    Spacer(Modifier.height(10.dp))
                    SectionTitle(tr("EQ global"))
                    val eq = s["eq"] as? JsonArray
                    val prof = profiles
                    val playingProfile = com.pedrocamargo.waveod.core.protocol.GlobalSet.value(s, "eq_profile")?.toInt()
                        ?: prof?.jInt("playing") ?: 0
                    if (prof != null) {
                        val plist = prof.jArr("profiles").mapNotNull { it as? JsonObject }
                        Text(tr("Perfis de EQ"), color = Wv.label, style = MaterialTheme.typography.labelSmall)
                        Spacer(Modifier.height(4.dp))
                        Row(Modifier.fillMaxWidth().horizontalScroll(rememberScrollState()),
                            horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                            plist.forEachIndexed { i, pr ->
                                WvChip("${i + 1} · ${pr.jStr("name")}", playingProfile == i) {
                                    if (!busy) set("eq_profile", i.toFloat(), alsoProfiles = true)
                                }
                            }
                        }
                        Spacer(Modifier.height(6.dp))
                        Row(verticalAlignment = Alignment.CenterVertically,
                            horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                            OutlinedButton(onClick = { renamingProfile = playingProfile }, enabled = !busy,
                                shape = RoundedCornerShape(7.dp),
                                contentPadding = PaddingValues(horizontal = 10.dp, vertical = 4.dp)) {
                                Text(tr("Renomear"), style = MaterialTheme.typography.labelSmall)
                            }
                            Box {
                                OutlinedButton(onClick = { copyingProfile = true }, enabled = !busy,
                                    shape = RoundedCornerShape(7.dp),
                                    contentPadding = PaddingValues(horizontal = 10.dp, vertical = 4.dp)) {
                                    Text(tr("Copiar para…"), style = MaterialTheme.typography.labelSmall)
                                }
                                DropdownMenu(expanded = copyingProfile, onDismissRequest = { copyingProfile = false },
                                    containerColor = Wv.raised) {
                                    plist.forEachIndexed { i, pr ->
                                        if (i != playingProfile) DropdownMenuItem(
                                            text = { Text("${i + 1} · ${pr.jStr("name")}") },
                                            onClick = { copyingProfile = false; copyProfile(i) },
                                        )
                                    }
                                }
                            }
                        }
                        Spacer(Modifier.height(8.dp))
                        Row(verticalAlignment = Alignment.CenterVertically,
                            horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                            Text(tr("Saídas"), color = Wv.label, style = MaterialTheme.typography.labelSmall)
                            val outs = com.pedrocamargo.waveod.core.protocol.GlobalSet.value(s, "eq_outs")?.toInt() ?: 0
                            listOf(1 to "L", 2 to "R", 4 to "FX send").forEach { (bit, name) ->
                                WvChip(tr(name), outs and bit != 0) {
                                    if (!busy) {
                                        val v = outs xor bit
                                        if (v and 7 != 0) set("eq_outs", v.toFloat())
                                    }
                                }
                            }
                        }
                        Spacer(Modifier.height(8.dp))
                    }
                    if (eq == null) Text(tr("sem EQ"), color = Wv.off)
                    else {
                        val vals = eq.mapNotNull { (it as? JsonObject)?.let { o -> (o["value"] as? JsonPrimitive)?.content?.toFloatOrNull() } }.toFloatArray()
                        if (vals.size >= 30) EqGraph(vals)
                    }
                    eq?.forEachIndexed { i, el ->
                        val o = el as? JsonObject ?: return@forEachIndexed
                        val names = listOf(
                            "Corte baixo", "Shelf baixo", "Banda 1", "Banda 2", "Banda 3", "Banda 4",
                            "Shelf alto", "Corte alto",
                        )
                        GlobalRow(
                            com.pedrocamargo.waveod.core.protocol.GlobalSet.Row(
                                "eq_$i", names.getOrElse(i / 4) { "Banda ${i + 1}" }, eqCtl(i)),
                            o, s, enabled = !busy,
                        ) { v -> setEq(i, v) }
                    }
                }
                item { Spacer(Modifier.height(20.dp)) }
            }
        }
    }
    error?.let {
        AlertDialog(onDismissRequest = { error = null }, title = { Text(tr("Global")) }, text = { Text(it) },
            confirmButton = { TextButton(onClick = { error = null }) { Text(t("common.close")) } },
            containerColor = Wv.surface, textContentColor = Wv.text, titleContentColor = Wv.text)
    }
    renamingProfile?.let { i ->
        val cur = (profiles?.jArr("profiles")?.getOrNull(i) as? JsonObject)?.jStr("name") ?: ""
        var draft by remember(i, cur) { mutableStateOf(cur) }
        AlertDialog(
            onDismissRequest = { renamingProfile = null },
            title = { Text(tr("Renomear")) },
            text = {
                OutlinedTextField(value = draft, onValueChange = { draft = it.take(12) }, singleLine = true,
                    label = { Text(tr("Nome")) }, modifier = Modifier.fillMaxWidth())
            },
            confirmButton = {
                TextButton(onClick = { renamingProfile = null; renameProfile(i, draft.ifBlank { cur }) },
                    enabled = !busy) { Text(t("common.save")) }
            },
            dismissButton = { TextButton(onClick = { renamingProfile = null }) { Text(t("common.cancel")) } },
            containerColor = Wv.surface, textContentColor = Wv.text, titleContentColor = Wv.text,
        )
    }
}

/** each EQ stage is on/f, q or gain; the parameter follows its position in the 31-value list */
private fun eqCtl(i: Int): com.pedrocamargo.waveod.core.protocol.GlobalSet.Ctl {
    return when (i % 4) {
        0 -> Switch("Ligado", "Desligado")
        1 -> Range("Hz")
        2 -> Range()
        else -> Range("dB", signed = true)
    }
}

@Composable
private fun GlobalRow(
    r: com.pedrocamargo.waveod.core.protocol.GlobalSet.Row,
    o: JsonObject,
    settings: JsonObject,
    enabled: Boolean,
    onChange: (Float) -> Unit,
) {
    val lo = o.jFloat("min")
    val hi = o.jFloat("max")
    val step = o.jFloat("step")
    val raw = (o["value"] as? JsonPrimitive)?.contentOrNull?.toFloatOrNull()
    val masterOut = com.pedrocamargo.waveod.core.protocol.GlobalSet.value(settings, "master_out")?.toInt()
    val ro = o.jBool("ro") || com.pedrocamargo.waveod.core.protocol.GlobalSet.knobOnly(r.name, masterOut)
    val ctl = r.ctl
    Column(Modifier.fillMaxWidth().padding(horizontal = 4.dp, vertical = 5.dp)) {
        Row(verticalAlignment = Alignment.CenterVertically) {
            Text(tr(r.title), color = if (ro) Wv.off else Wv.label, style = MaterialTheme.typography.bodyMedium,
                modifier = Modifier.weight(1f), maxLines = 1, overflow = TextOverflow.Ellipsis)
            Text(tr(com.pedrocamargo.waveod.core.protocol.GlobalSet.text(settings, r)),
                color = Wv.text, style = MaterialTheme.typography.bodyMedium, fontFamily = Wv.mono)
        }
        r.hint?.let { Text(tr(it), color = Wv.off, style = MaterialTheme.typography.bodySmall) }
        when (ctl) {
            is Choice -> {
                if (ctl.options.size <= 4) {
                    Spacer(Modifier.height(5.dp))
                    Row(horizontalArrangement = Arrangement.spacedBy(4.dp)) {
                        ctl.options.forEachIndexed { i, name ->
                            val on = raw?.toInt() == i
                            Box(Modifier.clip(RoundedCornerShape(5.dp))
                                .background(if (on) Wv.accent else Wv.raised)
                                .clickable(enabled = enabled && !ro) { onChange(i.toFloat()) }
                                .padding(horizontal = 8.dp, vertical = 4.dp)) {
                                Text(tr(name), color = if (on) Wv.accentInk else Wv.label,
                                    style = MaterialTheme.typography.labelSmall)
                            }
                        }
                    }
                } else {
                    Spacer(Modifier.height(4.dp))
                    CompactPicker(ctl.options.mapIndexed { i, n -> i to n }, raw?.toInt(), enabled && !ro, onChange)
                }
            }
            is Switch -> Switch(
                checked = (raw ?: 0f) > 0.5f,
                onCheckedChange = { if (enabled && !ro) onChange(if (it) 1f else 0f) },
                enabled = enabled && !ro,
                colors = SwitchDefaults.colors(checkedThumbColor = Wv.bg, checkedTrackColor = Wv.accent),
            )
            is Picker -> {
                Spacer(Modifier.height(4.dp))
                CompactPicker(ctl.options, raw?.toInt(), enabled && !ro, onChange)
            }
            Tempo -> {
                if ((raw ?: 0f) <= 0f) {
                    Row(verticalAlignment = Alignment.CenterVertically) {
                        Text(tr("Desligado"), color = Wv.off, style = MaterialTheme.typography.bodyMedium)
                        Spacer(Modifier.width(8.dp))
                        TextButton(onClick = { if (enabled) onChange(120f) }, enabled = enabled) { Text(tr("Usar 120")) }
                    }
                } else {
                    var value by remember(o) { mutableStateOf(raw ?: 120f) }
                    Row(verticalAlignment = Alignment.CenterVertically) {
                        Slider(value = value.coerceIn(40f, 300f), onValueChange = { value = it },
                            onValueChangeFinished = { if (enabled) onChange(value) },
                            valueRange = 40f..300f, enabled = enabled,
                            colors = SliderDefaults.colors(thumbColor = Wv.accent, activeTrackColor = Wv.accent,
                                inactiveTrackColor = Wv.track), modifier = Modifier.weight(1f))
                        TextButton(onClick = { if (enabled) onChange(0f) }, enabled = enabled) { Text(tr("Desligar")) }
                    }
                }
            }
            is Exp -> {
                Text(tr("Calibração do %s").format(ctl.pedal), color = Wv.off, style = MaterialTheme.typography.bodySmall)
            }
            is Range -> {
                if (raw != null && hi > lo && !ro) {
                    var value by remember(o) { mutableStateOf(raw) }
                    Slider(
                        value = value.coerceIn(lo, hi),
                        onValueChange = { value = it },
                        onValueChangeFinished = { if (enabled) onChange(value) },
                        valueRange = lo..hi,
                        enabled = enabled,
                        colors = SliderDefaults.colors(thumbColor = Wv.accent, activeTrackColor = Wv.accent,
                            inactiveTrackColor = Wv.track),
                    )
                }
            }
        }
    }
}

@Composable
private fun CompactPicker(
    options: List<Pair<Int, String>>,
    current: Int?,
    enabled: Boolean,
    onChange: (Float) -> Unit,
) {
    var open by remember { mutableStateOf(false) }
    Box {
        OutlinedButton(onClick = { open = true }, enabled = enabled, shape = RoundedCornerShape(6.dp),
            contentPadding = androidx.compose.foundation.layout.PaddingValues(horizontal = 10.dp, vertical = 2.dp)) {
            Text(tr(options.firstOrNull { it.first == current }?.second ?: "—"), style = MaterialTheme.typography.bodyMedium)
        }
        DropdownMenu(expanded = open, onDismissRequest = { open = false }, containerColor = Wv.raised) {
            options.forEach { (v, name) ->
                DropdownMenuItem(text = { Text(tr(name), color = if (v == current) Wv.accent else Wv.text) },
                    onClick = { open = false; onChange(v.toFloat()) })
            }
        }
    }
}

@Composable
fun PerfScreen(session: PedalSession, state: PedalState, builder: com.pedrocamargo.waveod.audio.AndroidModuleBuilder? = null) {
    val scope = rememberCoroutineScope()
    var profile by remember { mutableStateOf<JsonObject?>(null) }
    var catalog by remember { mutableStateOf<List<com.pedrocamargo.waveod.core.protocol.CatalogItem>>(emptyList()) }
    var selectedAmp by remember { mutableStateOf(0) }
    var bench by remember { mutableStateOf<JsonObject?>(null) }
    var busy by remember { mutableStateOf(false) }
    var error by remember { mutableStateOf<String?>(null) }
    var cResult by remember { mutableStateOf<JsonObject?>(null) }
    var cBusy by remember { mutableStateOf(false) }
    var cLog by remember { mutableStateOf<String?>(null) }
    var live by remember { mutableStateOf(false) }
    var history by remember { mutableStateOf<List<Float>>(emptyList()) }
    LaunchedEffect(live) {
        while (live) {
            try {
                val p = withContext(Dispatchers.IO) { session.profile(false) }
                withContext(Dispatchers.Main) {
                    profile = p
                    history = (history + p.jFloat("block_ms")).takeLast(120)
                }
            } catch (_: Exception) {
            }
            delay(1000)
        }
    }
    val pickC = rememberFilePicker(arrayOf("*/*")) { pick ->
        val b = builder ?: run { error = "Compilador indisponível neste APK"; return@rememberFilePicker }
        cBusy = true
        cLog = null
        cResult = null
        scope.launch(Dispatchers.IO) {
            try {
                val built = b.build(java.io.File(pick.path))
                val r = session.benchElf(built.elf, 300, 50, false, false)
                withContext(Dispatchers.Main) {
                    cResult = r
                    cLog = built.log.ifBlank { "compilado em ${"%.2f".format(built.seconds)} s" }
                    cBusy = false
                }
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { error = e.message; cBusy = false }
            }
        }
    }

    suspend fun readProfile() {
        try {
            val p = withContext(Dispatchers.IO) { session.profile(true) }
            withContext(Dispatchers.Main) {
                profile = p
                history = (history + p.jFloat("block_ms")).takeLast(120)
            }
        } catch (e: Exception) {
            withContext(Dispatchers.Main) { error = e.message }
        }
    }
    LaunchedEffect(Unit) {
        readProfile()
        try {
            val c = withContext(Dispatchers.IO) { session.catalog(4) }
            withContext(Dispatchers.Main) { catalog = c; selectedAmp = c.firstOrNull()?.index ?: 0 }
        } catch (_: Exception) {
        }
    }

    Column(Modifier.fillMaxSize()) {
        ScreenHeader(t("title.perf"), tr("Perfil do pedal e bench de amps")) {
            OutlinedButton(onClick = { live = !live }, shape = RoundedCornerShape(7.dp)) {
                Text(if (live) tr("Parar") else tr("Ao vivo"))
            }
            OutlinedButton(onClick = { scope.launch { readProfile() } }, shape = RoundedCornerShape(7.dp)) {
                Icon(Icons.Outlined.Refresh, null, Modifier.size(15.dp))
                Spacer(Modifier.width(5.dp))
                Text(tr("Ler perfil"))
            }
        }
        Column(Modifier.weight(1f).verticalScroll(rememberScrollState()).padding(16.dp)) {
        val p = profile
        if (p == null) Text(tr("Lendo o perfil…"), color = Wv.label)
        else {
            Row(horizontalArrangement = Arrangement.spacedBy(10.dp)) {
                Metric("Bloco", "%.2f ms".format(p.jFloat("block_ms")), Modifier.weight(1f))
                Metric("Pior", "%.2f ms".format(p.jFloat("worst_ms")), Modifier.weight(1f))
                Metric("Orçamento", "${p.jLong("budget") / 1000} k", Modifier.weight(1f))
            }
            Spacer(Modifier.height(10.dp))
            Text(tr("Histórico (ms por bloco)"), color = Wv.label, style = MaterialTheme.typography.bodySmall)
            PerfHistory(history)
            Spacer(Modifier.height(12.dp))
            Text(tr("Slots"), color = Wv.text, style = MaterialTheme.typography.titleLarge)
            val slots = p.jArr("slots")
            slots.forEach { el ->
                val s = el.jsonObject
                val name = state.rig?.blocks?.firstOrNull { it.slot == s.jInt("slot") }?.name ?: "Slot ${s.jInt("slot") + 1}"
                Row(Modifier.fillMaxWidth().padding(vertical = 3.dp)) {
                    Text("%02d".format(s.jInt("slot") + 1), color = Wv.label, style = MaterialTheme.typography.bodySmall,
                        modifier = Modifier.width(32.dp))
                    Text(name, color = Wv.text, style = MaterialTheme.typography.bodyMedium, modifier = Modifier.weight(1f),
                        maxLines = 1, overflow = TextOverflow.Ellipsis)
                    Text("${s.jLong("mean")} c", color = Wv.label, style = MaterialTheme.typography.bodySmall,
                        fontFamily = Wv.mono)
                }
            }
        }
        Spacer(Modifier.height(18.dp))
        Text(tr("Bench de um amp"), color = Wv.text, style = MaterialTheme.typography.titleLarge)
        Spacer(Modifier.height(6.dp))
        if (catalog.isEmpty()) Text(tr("Sem catálogo de amps (protocolo 8+)."), color = Wv.off)
        else {
            LazyRow(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                items(catalog.size) { i ->
                    val item = catalog[i]
                    val on = item.index == selectedAmp
                    Box(Modifier.clip(RoundedCornerShape(6.dp))
                        .background(if (on) Wv.accent else Wv.surface)
                        .border(1.dp, if (on) Wv.accent else Wv.line, RoundedCornerShape(6.dp))
                        .clickable { selectedAmp = item.index }
                        .padding(horizontal = 10.dp, vertical = 6.dp)) {
                        Text(item.name, color = if (on) Wv.accentInk else Wv.label,
                            style = MaterialTheme.typography.labelSmall)
                    }
                }
            }
            Spacer(Modifier.height(8.dp))
            Button(onClick = {
                busy = true
                scope.launch(Dispatchers.IO) {
                    try {
                        val r = session.benchCatalog(4, selectedAmp, 300, 50, false, false)
                        withContext(Dispatchers.Main) { bench = r; busy = false }
                    } catch (e: Exception) {
                        withContext(Dispatchers.Main) { error = e.message; busy = false }
                    }
                }
            }, enabled = !busy, shape = RoundedCornerShape(7.dp)) {
                if (busy) CircularProgressIndicator(Modifier.size(16.dp), color = Wv.accentInk, strokeWidth = 2.dp)
                else Text(tr("Medir"))
            }
            bench?.let { b ->
                Spacer(Modifier.height(10.dp))
                CardBox {
                    Text(b.jStr("status_text"), color = if (b.jInt("status") == 0) Wv.ok else Wv.error,
                        style = MaterialTheme.typography.titleMedium)
                    Text(tr("média %s · p99 %s c · máx %s c · load %s c · crc %s").format(
                        "%.1f".format(b.jFloat("mean")), b.jInt("p99"), b.jInt("max"), b.jInt("load"), b.jStr("crc")),
                        color = Wv.label, style = MaterialTheme.typography.bodySmall)
                }
            }
        }
        Spacer(Modifier.height(18.dp))
        Text(tr("Bench de um .c"), color = Wv.text, style = MaterialTheme.typography.titleLarge)
        Spacer(Modifier.height(6.dp))
        Row(verticalAlignment = Alignment.CenterVertically) {
            OutlinedButton(onClick = { pickC() }, enabled = !cBusy && builder != null, shape = RoundedCornerShape(7.dp)) {
                Text(if (builder == null) "Compilador indisponível" else "Escolher .c e medir")
            }
            if (cBusy) {
                Spacer(Modifier.width(10.dp))
                CircularProgressIndicator(Modifier.size(18.dp), color = Wv.accent, strokeWidth = 2.dp)
                Spacer(Modifier.width(8.dp))
                Text(tr("Compilando e medindo…"), color = Wv.label, style = MaterialTheme.typography.bodySmall)
            }
        }
        cResult?.let { b ->
            Spacer(Modifier.height(8.dp))
            CardBox {
                Text(b.jStr("status_text"), color = if (b.jInt("status") == 0) Wv.ok else Wv.error,
                    style = MaterialTheme.typography.titleMedium)
                Text(tr("média %s · máx %s c · load %s c · crc %s").format(
                    "%.1f".format(b.jFloat("mean")), b.jInt("max"), b.jInt("load"), b.jStr("crc")),
                    color = Wv.label, style = MaterialTheme.typography.bodySmall)
                cLog?.let { Text(it.take(800), color = Wv.off, style = MaterialTheme.typography.bodySmall) }
            }
        }
        error?.let {
            Spacer(Modifier.height(10.dp))
            Text(it, color = Wv.error, style = MaterialTheme.typography.bodySmall)
        }
        Spacer(Modifier.height(20.dp))
    }
        }
}

@Composable
private fun Metric(label: String, value: String, modifier: Modifier = Modifier) {
    Column(modifier.clip(RoundedCornerShape(8.dp)).background(Wv.surface).padding(10.dp)) {
        Text(tr(label).uppercase(), color = Wv.label, style = MaterialTheme.typography.labelSmall)
        Text(value, color = Wv.text, style = MaterialTheme.typography.titleLarge)
    }
}

@Composable
private fun CardBox(content: @Composable () -> Unit) {
    Column(Modifier.fillMaxWidth().clip(RoundedCornerShape(10.dp)).background(Wv.surface)
        .border(1.dp, Wv.line, RoundedCornerShape(10.dp)).padding(14.dp)) { content() }
}

/** Re-amping: a WAV looped into the pedal's USB playback 3 (the native side decodes WAV at 44.1 kHz). */
@OptIn(ExperimentalMaterial3Api::class)
@Composable
fun ReampSheet(session: PedalSession, onClose: () -> Unit) {
    val scope = rememberCoroutineScope()
    var info by remember { mutableStateOf<JsonObject?>(null) }
    var state by remember { mutableStateOf<JsonObject?>(null) }
    var loading by remember { mutableStateOf(false) }
    var gain by remember { mutableStateOf(0f) }
    var error by remember { mutableStateOf<String?>(null) }
    val pick = rememberFilePicker(arrayOf("*/*")) { file ->
        loading = true
        scope.launch(Dispatchers.IO) {
            try {
                val wav = com.pedrocamargo.waveod.core.protocol.IrCodec.readWav(java.io.File(file.path).readBytes())
                val mono = com.pedrocamargo.waveod.core.protocol.IrCodec.resample(wav.samples, wav.rate, 44100)
                val samples = FloatArray(mono.size) { mono[it].toFloat() }
                session.reampBegin(file.name, samples.size)
                var i = 0
                while (i < samples.size) {
                    val n = minOf(1 shl 18, samples.size - i)
                    val bytes = java.nio.ByteBuffer.allocate(n * 4).order(java.nio.ByteOrder.LITTLE_ENDIAN)
                        .apply { for (k in 0 until n) putFloat(samples[i + k]) }.array()
                    session.reampChunk(android.util.Base64.encodeToString(bytes, android.util.Base64.NO_WRAP))
                    i += n
                }
                val out = session.reampEnd()
                withContext(Dispatchers.Main) {
                    info = out
                    gain = ((out["gain_db"] as? JsonPrimitive)?.content?.toFloatOrNull() ?: 0f)
                    loading = false
                }
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { error = e.message; loading = false }
            }
        }
    }
    LaunchedEffect(Unit) {
        try {
            val i = withContext(Dispatchers.IO) { session.reampInfo() }
            withContext(Dispatchers.Main) {
                info = i
                gain = ((i["gain_db"] as? JsonPrimitive)?.content?.toFloatOrNull() ?: 0f)
            }
        } catch (e: Exception) {
            error = e.message
        }
    }
    LaunchedEffect(Unit) {
        while (true) {
            try {
                val s = withContext(Dispatchers.IO) { session.reampState() }
                withContext(Dispatchers.Main) { state = s }
            } catch (_: Exception) {
            }
            kotlinx.coroutines.delay(400)
        }
    }

    ModalBottomSheet(onDismissRequest = onClose, containerColor = Wv.surface, contentColor = Wv.text) {
        Column(Modifier.fillMaxWidth().padding(20.dp)) {
            Text(tr("Reamp"), style = MaterialTheme.typography.headlineMedium)
            Text(tr("Um WAV entra na cadeia pela reprodução 3 do USB (pedal em 6-in/4-out)."), color = Wv.label,
                style = MaterialTheme.typography.bodySmall)
            Spacer(Modifier.height(12.dp))
            val i = info
            val st = state
            if (i == null || ((i["frames"] as? JsonPrimitive)?.content?.toLongOrNull() ?: 0L) == 0L) {
                Text(tr("Nenhum som carregado."), color = Wv.off, style = MaterialTheme.typography.bodyMedium)
            } else {
                Text((i["name"] as? JsonPrimitive)?.content ?: "", color = Wv.text,
                    style = MaterialTheme.typography.titleMedium)
                Text("${(i["frames"] as? JsonPrimitive)?.content?.toLongOrNull()?.div(44100)} s · ${(i["gain_db"] as? JsonPrimitive)?.content} dB",
                    color = Wv.label, style = MaterialTheme.typography.bodySmall)
            }
            Spacer(Modifier.height(10.dp))
            Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                OutlinedButton(onClick = { pick() }, enabled = !loading, shape = RoundedCornerShape(7.dp)) {
                    Text(if (loading) "Lendo…" else "Carregar .wav")
                }
                val playing = (st?.get("playing") as? JsonPrimitive)?.content == "true"
                Button(onClick = {
                    scope.launch(Dispatchers.IO) {
                        try {
                            val s = session.reampPlay(!playing)
                            withContext(Dispatchers.Main) { state = s }
                        } catch (e: Exception) {
                            withContext(Dispatchers.Main) { error = e.message }
                        }
                    }
                }, enabled = !loading, shape = RoundedCornerShape(7.dp)) {
                    Text(if (playing) "Parar" else "Tocar")
                }
            }
            Spacer(Modifier.height(10.dp))
            Text(tr("Ganho %s").format((if (gain >= 0) "+" else "") + "%.1f".format(gain) + " dB"), color = Wv.label,
                style = MaterialTheme.typography.bodySmall)
            Slider(value = gain, onValueChange = { gain = it }, onValueChangeFinished = {
                scope.launch(Dispatchers.IO) {
                    try {
                        val s = session.reampGain(gain.toDouble())
                        withContext(Dispatchers.Main) { state = s }
                    } catch (e: Exception) {
                        withContext(Dispatchers.Main) { error = e.message }
                    }
                }
            }, valueRange = -30f..12f,
                colors = SliderDefaults.colors(thumbColor = Wv.accent, activeTrackColor = Wv.accent,
                    inactiveTrackColor = Wv.track))
            st?.let { s ->
                val level = (s["level"] as? JsonPrimitive)?.content?.toFloatOrNull() ?: 0f
                Text(tr("Saída: %s").format("%.0f".format(level * 100) + "%  ·  " + s["error"]?.jsonPrimitive?.contentOrNull.orEmpty()),
                    color = if (level > 0.99f) Wv.error else Wv.label, style = MaterialTheme.typography.bodySmall)
            }
            error?.let {
                Spacer(Modifier.height(8.dp))
                Text(it, color = Wv.error, style = MaterialTheme.typography.bodySmall)
            }
            Spacer(Modifier.height(10.dp))
            TextButton(onClick = onClose, modifier = Modifier.fillMaxWidth()) { Text(t("common.close")) }
        }
    }
}

/** Preset levelling: measures the picked presets with the re-amp loop and proposes volumes for one target. */
@OptIn(ExperimentalMaterial3Api::class)
@Composable
fun LevelSheet(session: PedalSession, state: PedalState, onClose: () -> Unit) {
    val scope = rememberCoroutineScope()
    val candidates = remember(state.presets) {
        state.presets.filter { it.place != 2 }.map { it.index }
    }
    var picked by remember(candidates) { mutableStateOf(candidates.take(4).toSet()) }
    var rows by remember { mutableStateOf<List<JsonObject>>(emptyList()) }
    var busy by remember { mutableStateOf(false) }
    var error by remember { mutableStateOf<String?>(null) }
    var target by remember { mutableStateOf(-20f) }
    var applied by remember { mutableStateOf<String?>(null) }
    var undo by remember { mutableStateOf<JsonObject?>(null) }
    var window by remember { mutableStateOf(0.0) }

    LaunchedEffect(Unit) {
        try {
            val u = withContext(Dispatchers.IO) { session.levelUndoInfo() }
            withContext(Dispatchers.Main) { undo = u }
        } catch (_: Exception) {
        }
    }

    fun measure() {
        if (picked.isEmpty()) return
        busy = true
        error = null
        applied = null
        scope.launch(Dispatchers.IO) {
            try {
                val plan = session.levelPlan(picked.size)
                val r = session.levelMeasure(picked.sorted(), false)
                val list = (r["rows"] as? JsonArray)?.map { it.jsonObject } ?: emptyList()
                val loud = list.mapNotNull { (it["lufs"] as? JsonPrimitive)?.content?.toFloatOrNull() }
                    .filter { it >= -60f }.sorted()
                val mid = if (loud.isEmpty()) -20f else if (loud.size % 2 == 1) loud[loud.size / 2]
                    else (loud[loud.size / 2 - 1] + loud[loud.size / 2]) / 2
                withContext(Dispatchers.Main) {
                    rows = list
                    target = mid
                    window = (plan["window"] as? JsonPrimitive)?.content?.toDoubleOrNull() ?: 0.0
                    busy = false
                }
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { error = e.message; busy = false }
            }
        }
    }

    fun next(row: JsonObject): Int {
        val lufs = (row["lufs"] as? JsonPrimitive)?.content?.toFloatOrNull() ?: return 0
        val volume = (row["volume"] as? JsonPrimitive)?.content?.toIntOrNull() ?: 0
        if (lufs < -60f || volume <= 0) return volume
        return (volume * Math.pow(10.0, (target - lufs) / 20.0)).roundToInt().coerceIn(1, 100)
    }

    ModalBottomSheet(onDismissRequest = onClose, containerColor = Wv.surface, contentColor = Wv.text) {
        Column(Modifier.fillMaxWidth().padding(16.dp)) {
            Text(tr("Level"), style = MaterialTheme.typography.headlineMedium)
            Text(tr("Toca o loop em cada preset e mede o que volta do USB; o volume é ajustado para um alvo só."),
                color = Wv.label, style = MaterialTheme.typography.bodySmall)
            Spacer(Modifier.height(8.dp))
            if (picked.isEmpty()) {
                Text(tr("Escolha ao menos um preset abaixo."), color = Wv.off)
            } else {
                Text(tr("%d presets · janela %s s").format(picked.size, "%.1f".format(window)), color = Wv.label,
                    style = MaterialTheme.typography.bodySmall)
            }
            Spacer(Modifier.height(6.dp))
            LazyRow(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                items(candidates.size) { i ->
                    val index = candidates[i]
                    val on = index in picked
                    Box(Modifier.clip(RoundedCornerShape(6.dp))
                        .background(if (on) Wv.accent else Wv.raised)
                        .clickable {
                            picked = if (on) picked - index else picked + index
                        }
                        .padding(horizontal = 8.dp, vertical = 5.dp)) {
                        Text(PresetCodec.label(index), color = if (on) Wv.accentInk else Wv.label,
                            style = MaterialTheme.typography.labelSmall)
                    }
                }
            }
            Spacer(Modifier.height(8.dp))
            Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                Button(onClick = { measure() }, enabled = !busy && picked.isNotEmpty(), shape = RoundedCornerShape(7.dp)) {
                    if (busy) CircularProgressIndicator(Modifier.size(16.dp), color = Wv.accentInk, strokeWidth = 2.dp)
                    else Text(tr("Medir"))
                }
                OutlinedButton(onClick = {
                    val changes = rows.mapNotNull { r ->
                        val idx = (r["index"] as? JsonPrimitive)?.content?.toIntOrNull() ?: return@mapNotNull null
                        val v = next(r)
                        val old = (r["volume"] as? JsonPrimitive)?.content?.toIntOrNull() ?: return@mapNotNull null
                        if (v != old) idx to v else null
                    }
                    if (changes.isEmpty()) return@OutlinedButton
                    busy = true
                    scope.launch(Dispatchers.IO) {
                        try {
                            val n = session.levelApply(changes, false)
                            withContext(Dispatchers.Main) { applied = "$n volumes gravados"; busy = false }
                            state.refreshAll()
                        } catch (e: Exception) {
                            withContext(Dispatchers.Main) { error = e.message; busy = false }
                        }
                    }
                }, enabled = !busy && rows.isNotEmpty(), shape = RoundedCornerShape(7.dp)) { Text(tr("Aplicar")) }
                if (undo != null) OutlinedButton(onClick = {
                    scope.launch(Dispatchers.IO) {
                        try {
                            val r = session.levelUndo(false)
                            withContext(Dispatchers.Main) {
                                applied = "${(r["restored"] as? JsonPrimitive)?.content ?: "?"} restaurados"
                                undo = null
                            }
                            state.refreshAll()
                        } catch (e: Exception) {
                            withContext(Dispatchers.Main) { error = e.message }
                        }
                    }
                }, shape = RoundedCornerShape(7.dp)) { Text(tr("Desfazer")) }
            }
            if (rows.isNotEmpty()) {
                Spacer(Modifier.height(6.dp))
                Text(tr("Alvo %s").format("%.1f".format(target) + " LUFS"), color = Wv.label, style = MaterialTheme.typography.bodySmall)
                Slider(value = target, onValueChange = { target = it }, valueRange = -30f..-6f,
                    colors = SliderDefaults.colors(thumbColor = Wv.accent, activeTrackColor = Wv.accent,
                        inactiveTrackColor = Wv.track))
                LazyColumn(Modifier.height(180.dp)) {
                    items(rows) { r ->
                        val lufs = (r["lufs"] as? JsonPrimitive)?.content?.toFloatOrNull()
                        val volume = (r["volume"] as? JsonPrimitive)?.content?.toIntOrNull() ?: 0
                        val n = next(r)
                        Row(Modifier.fillMaxWidth().padding(vertical = 4.dp), verticalAlignment = Alignment.CenterVertically) {
                            Text(PresetCodec.label((r["index"] as? JsonPrimitive)?.content?.toIntOrNull() ?: 0),
                                color = Wv.label, style = MaterialTheme.typography.bodySmall, modifier = Modifier.width(42.dp))
                            Text((r["name"] as? JsonPrimitive)?.content ?: "", color = Wv.text,
                                style = MaterialTheme.typography.bodyMedium, modifier = Modifier.weight(1f), maxLines = 1,
                                overflow = TextOverflow.Ellipsis)
                            Text(if (lufs == null) "—" else "${"%.1f".format(lufs)} LUFS", color = Wv.label,
                                style = MaterialTheme.typography.bodySmall, modifier = Modifier.width(78.dp))
                            Text("$volume → $n", color = if (n != volume) Wv.accent else Wv.off,
                                style = MaterialTheme.typography.bodySmall, fontFamily = Wv.mono)
                        }
                    }
                }
            }
            applied?.let { Text(it, color = Wv.ok, style = MaterialTheme.typography.bodySmall) }
            // a backend key (`py.*`) gets the app's language; a plain sentence passes through
            error?.let { Text(t(it), color = Wv.error, style = MaterialTheme.typography.bodySmall) }
            TextButton(onClick = onClose, modifier = Modifier.fillMaxWidth()) { Text(t("common.close")) }
        }
    }
}

/** Favorites: a block's model and knob values saved by name (protocol 17). */
@OptIn(ExperimentalMaterial3Api::class)
@Composable
fun FavoritesSheet(session: PedalSession, state: PedalState, onClose: () -> Unit) {
    val scope = rememberCoroutineScope()
    var list by remember { mutableStateOf<JsonArray?>(null) }
    var busy by remember { mutableStateOf(false) }
    var error by remember { mutableStateOf<String?>(null) }
    var saving by remember { mutableStateOf(false) }
    var saveName by remember { mutableStateOf("") }
    var renaming by remember { mutableStateOf<Pair<Long, String>?>(null) }
    val ctx = androidx.compose.ui.platform.LocalContext.current

    suspend fun reload() {
        try {
            val r = withContext(Dispatchers.IO) { session.favorites() }
            withContext(Dispatchers.Main) { list = r }
        } catch (e: Exception) {
            withContext(Dispatchers.Main) { error = e.message }
        }
    }
    LaunchedEffect(Unit) { reload() }

    val export = rememberSaveFile("waveod favorites.wvfav", "application/json") { uri ->
        busy = true
        scope.launch(Dispatchers.IO) {
            try {
                val keys = (list ?: JsonArray(emptyList())).mapNotNull {
                    (it.jsonObject["key"] as? JsonPrimitive)?.content?.toLongOrNull()
                }
                val bytes = session.favoriteExport(keys)
                ctx.contentResolver.openOutputStream(uri, "wt")?.use { it.write(bytes) }
                withContext(Dispatchers.Main) { busy = false }
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { busy = false; error = e.message }
            }
        }
    }
    val import = rememberFilePicker(arrayOf("*/*")) { p ->
        busy = true
        scope.launch(Dispatchers.IO) {
            try {
                val r = session.favoriteImport(java.io.File(p.path).readBytes())
                withContext(Dispatchers.Main) { list = r; busy = false }
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { busy = false; error = e.message }
            }
        }
    }

    ModalBottomSheet(onDismissRequest = onClose, containerColor = Wv.surface, contentColor = Wv.text) {
        Column(Modifier.fillMaxWidth().padding(16.dp)) {
            Text(tr("Favoritos"), style = MaterialTheme.typography.headlineMedium)
            Text(tr("Um bloco salvo por nome; toque para aplicar no preset atual."), color = Wv.label,
                style = MaterialTheme.typography.bodySmall)
            Spacer(Modifier.height(8.dp))
            Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                OutlinedButton(onClick = { pickFavorites@ run { saving = true; saveName = "" } },
                    enabled = state.selectedSlot != null && !busy, shape = RoundedCornerShape(7.dp)) {
                    Text(tr("Salvar bloco"))
                }
                OutlinedButton(onClick = { import() }, enabled = !busy, shape = RoundedCornerShape(7.dp)) { Text(tr("Importar .wvfav")) }
                OutlinedButton(onClick = { export() }, enabled = !busy, shape = RoundedCornerShape(7.dp)) { Text(tr("Exportar")) }
            }
            Spacer(Modifier.height(6.dp))
            if (busy) Row(verticalAlignment = Alignment.CenterVertically) {
                CircularProgressIndicator(Modifier.size(16.dp), color = Wv.accent, strokeWidth = 2.dp)
                Spacer(Modifier.width(8.dp)); Text(tr("Trabalhando…"), color = Wv.label)
            }
            if (list == null) Box(Modifier.fillMaxWidth().height(120.dp), contentAlignment = Alignment.Center) {
                CircularProgressIndicator(color = Wv.accent)
            } else if (list!!.isEmpty()) {
                Text(tr("Nenhum favorito no pedal."), color = Wv.off, style = MaterialTheme.typography.bodyMedium)
            } else {
                LazyColumn(Modifier.height(320.dp)) {
                    items(list!!.size) { i ->
                        val f = list!![i].jsonObject
                        val key = f.jLong("key")
                        val menu = f.jInt("menu")
                        Row(Modifier.fillMaxWidth().clickable {
                            val used = state.rig?.blocks?.map { it.cell }?.toSet() ?: emptySet()
                            val cell = (0 until 12).firstOrNull { it !in used } ?: -1
                            busy = true
                            scope.launch(Dispatchers.IO) {
                                try {
                                    session.favoriteApply(key, state.selectedSlot ?: -1, cell)
                                    state.refreshAll()
                                    withContext(Dispatchers.Main) { busy = false }
                                } catch (e: Exception) {
                                    withContext(Dispatchers.Main) { busy = false; error = e.message }
                                }
                            }
                        }.padding(vertical = 7.dp), verticalAlignment = Alignment.CenterVertically) {
                            Box(Modifier.size(8.dp).clip(CircleShape).background(Wv.menu.getOrElse(menu) { Wv.dim }))
                            Spacer(Modifier.width(10.dp))
                            Column(Modifier.weight(1f)) {
                                Text(f.jStr("name"), color = if (f.jBool("missing")) Wv.off else Wv.text,
                                    style = MaterialTheme.typography.titleMedium, maxLines = 1, overflow = TextOverflow.Ellipsis)
                                Text(
                                    (Wv.menuNames.getOrElse(menu) { "" }) + if (f.jBool("default")) " · padrão" else "" +
                                        if (f.jBool("missing")) " · modelo ausente" else "",
                                    color = Wv.label, style = MaterialTheme.typography.bodySmall,
                                )
                            }
                            IconButton(onClick = { renaming = key to f.jStr("name") }) {
                                Icon(Icons.Outlined.Add, "Renomear", tint = Wv.off)
                            }
                            IconButton(onClick = {
                                scope.launch(Dispatchers.IO) {
                                    try {
                                        val r = session.favoriteDelete(key)
                                        withContext(Dispatchers.Main) { list = r }
                                    } catch (e: Exception) {
                                        withContext(Dispatchers.Main) { error = e.message }
                                    }
                                }
                            }) { Icon(Icons.Outlined.Delete, "Apagar", tint = Wv.off) }
                        }
                        HorizontalDivider(color = Wv.line.copy(alpha = 0.4f))
                    }
                }
            }
            error?.let { Text(it, color = Wv.error, style = MaterialTheme.typography.bodySmall) }
            Spacer(Modifier.height(8.dp))
            TextButton(onClick = onClose, modifier = Modifier.fillMaxWidth()) { Text(t("common.close")) }
        }
    }

    if (saving) {
        AlertDialog(onDismissRequest = { saving = false }, title = { Text(tr("Salvar como favorito")) },
            text = { OutlinedTextField(value = saveName, onValueChange = { saveName = it.take(16) },
                label = { Text(tr("Nome")) }, singleLine = true) },
            confirmButton = {
                TextButton(onClick = {
                    val slot = state.selectedSlot
                    val n = saveName.trim()
                    saving = false
                    if (slot != null && n.isNotEmpty()) {
                        busy = true
                        scope.launch(Dispatchers.IO) {
                            try {
                                val r = session.favoriteSave(slot, n)
                                withContext(Dispatchers.Main) { list = r; busy = false }
                            } catch (e: Exception) {
                                withContext(Dispatchers.Main) { error = e.message; busy = false }
                            }
                        }
                    }
                }) { Text(tr("Salvar")) }
            },
            dismissButton = { TextButton(onClick = { saving = false }) { Text(tr("Cancelar")) } },
            containerColor = Wv.surface, textContentColor = Wv.text, titleContentColor = Wv.text)
    }
    renaming?.let { pair ->
        val key = pair.first
        var text by remember(key) { mutableStateOf(pair.second) }
        AlertDialog(onDismissRequest = { renaming = null }, title = { Text(tr("Renomear favorito")) },
            text = { OutlinedTextField(value = text, onValueChange = { text = it.take(16) },
                label = { Text(tr("Nome")) }, singleLine = true) },
            confirmButton = {
                TextButton(onClick = {
                    renaming = null
                    scope.launch(Dispatchers.IO) {
                        try {
                            val r = session.favoriteRename(key, text)
                            withContext(Dispatchers.Main) { list = r }
                        } catch (e: Exception) {
                            withContext(Dispatchers.Main) { error = e.message }
                        }
                    }
                }) { Text(tr("Salvar")) }
            },
            dismissButton = { TextButton(onClick = { renaming = null }) { Text(tr("Cancelar")) } },
            containerColor = Wv.surface, textContentColor = Wv.text, titleContentColor = Wv.text)
    }
}

/** A Standard MIDI file into a drum pattern: the kit mapping, the preview and the place to write. */
@Composable
private fun MidiImportDialog(
    session: PedalSession,
    drums: JsonObject?,
    selected: Int?,
    onClose: () -> Unit,
    onDone: (JsonObject) -> Unit,
) {
    val scope = rememberCoroutineScope()
    var kit by remember { mutableStateOf("acustico") }
    var once by remember { mutableStateOf(false) }
    var name by remember { mutableStateOf("") }
    var preview by remember { mutableStateOf<JsonObject?>(null) }
    var record by remember { mutableStateOf<ByteArray?>(null) }
    var busy by remember { mutableStateOf(false) }
    var error by remember { mutableStateOf<String?>(null) }
    var place by remember { mutableStateOf(selected ?: 0) }

    fun choose(path: String) {
        busy = true
        error = null
        preview = null
        record = null
        scope.launch(Dispatchers.IO) {
            try {
                val data = java.io.File(path).readBytes()
                val r = session.drumConvert(data, kit, once, name.ifBlank { DrumsMidiName(path) })
                val rec = android.util.Base64.decode(r.jStr("record"), android.util.Base64.NO_WRAP)
                withContext(Dispatchers.Main) {
                    preview = r
                    record = rec
                    name = r.jStr("name")
                    busy = false
                }
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { error = e.message; busy = false }
            }
        }
    }

    val pick = rememberFilePicker(arrayOf("*/*")) { p -> choose(p.path) }

    AlertDialog(
        onDismissRequest = onClose,
        title = { Text(tr("Importar MIDI")) },
        text = {
            Column(Modifier.heightIn(max = 460.dp).verticalScroll(rememberScrollState())) {
                Text(tr("Um arquivo MIDI vira um padrão da bateria; só os sons do pedal entram."), color = Wv.label,
                    style = MaterialTheme.typography.bodySmall)
                Spacer(Modifier.height(10.dp))
                Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                    com.pedrocamargo.waveod.core.protocol.DrumsMidi.KITS.keys.forEach { k ->
                        val on = kit == k
                        Box(Modifier.clip(RoundedCornerShape(6.dp))
                            .background(if (on) Wv.accent else Wv.raised)
                            .clickable {
                                if (!busy) {
                                    kit = k; preview = null; record = null
                                }
                            }
                            .padding(horizontal = 9.dp, vertical = 5.dp)) {
                            Text(com.pedrocamargo.waveod.core.protocol.DrumsMidi.KIT_NAMES[k] ?: k,
                                color = if (on) Wv.accentInk else Wv.label,
                                style = MaterialTheme.typography.labelSmall)
                        }
                    }
                }
                Spacer(Modifier.height(8.dp))
                Row(verticalAlignment = Alignment.CenterVertically) {
                    Switch(checked = once, onCheckedChange = { once = it; preview = null; record = null },
                        colors = SwitchDefaults.colors(checkedThumbColor = Wv.accentInk, checkedTrackColor = Wv.accent))
                    Spacer(Modifier.width(8.dp))
                    Text(tr("Tocar uma vez (não repete)"), color = Wv.text, style = MaterialTheme.typography.bodyMedium)
                }
                Spacer(Modifier.height(8.dp))
                OutlinedTextField(value = name, onValueChange = { name = it.take(16) },
                    label = { Text(tr("Nome (até 16)")) }, singleLine = true, modifier = Modifier.fillMaxWidth())
                Spacer(Modifier.height(8.dp))
                Row(horizontalArrangement = Arrangement.spacedBy(8.dp), verticalAlignment = Alignment.CenterVertically) {
                    OutlinedButton(onClick = { pick() }, enabled = !busy, shape = RoundedCornerShape(7.dp)) {
                        Text(tr("Escolher .mid"))
                    }
                    if (busy) {
                        CircularProgressIndicator(Modifier.size(16.dp), color = Wv.accent, strokeWidth = 2.dp)
                        Spacer(Modifier.width(8.dp))
                        Text(tr("Lendo…"), color = Wv.label, style = MaterialTheme.typography.bodySmall)
                    }
                }
                preview?.let { p ->
                    Spacer(Modifier.height(8.dp))
                    CardBox {
                        Text("${p.jInt("bars")} compassos · ${p.jInt("hits")} toques · ${p.jInt("bpm")} BPM",
                            color = Wv.text, style = MaterialTheme.typography.titleMedium)
                        Text("${"%.1f".format((p["beats"] as JsonPrimitive).content.toDouble())} tempos · " +
                            "${p.jInt("events")} eventos" + if (p.jInt("cut") > 0) " · ${p.jInt("cut")} compassos cortados" else "",
                            color = Wv.label, style = MaterialTheme.typography.bodySmall)
                        if (p.jBool("all_channels")) Text(tr("O arquivo não tem o canal 10; usei todos os canais."),
                            color = Wv.off, style = MaterialTheme.typography.bodySmall)
                        val dropped = p.jStr("dropped")
                        if (dropped.isNotBlank()) Text(tr("Fora do banco: %s").format(dropped), color = Wv.off,
                            style = MaterialTheme.typography.bodySmall)
                    }
                    Spacer(Modifier.height(8.dp))
                    Text(tr("Gravar no lugar"), color = Wv.label, style = MaterialTheme.typography.bodySmall)
                    LazyRow(horizontalArrangement = Arrangement.spacedBy(5.dp)) {
                        items(20) { i ->
                            val slot = (drums?.jArr("slots")?.getOrNull(i)) as? JsonObject
                            val on = place == i
                            Box(Modifier.clip(RoundedCornerShape(5.dp))
                                .background(if (on) Wv.accent else Wv.raised)
                                .clickable { place = i }
                                .padding(horizontal = 7.dp, vertical = 4.dp)) {
                                Text("%02d".format(i + 1) + if (slot == null) "" else "*",
                                    color = if (on) Wv.accentInk else if (slot == null) Wv.off else Wv.text,
                                    style = MaterialTheme.typography.labelSmall)
                            }
                        }
                    }
                }
                error?.let {
                    Spacer(Modifier.height(8.dp))
                    Text(it, color = Wv.error, style = MaterialTheme.typography.bodySmall)
                }
            }
        },
        confirmButton = {
            TextButton(onClick = {
                val rec = record ?: return@TextButton
                busy = true
                scope.launch(Dispatchers.IO) {
                    try {
                        val d = session.drumWrite(place, rec)
                        withContext(Dispatchers.Main) {
                            busy = false
                            onDone(d)
                            onClose()
                        }
                    } catch (e: Exception) {
                        withContext(Dispatchers.Main) { error = e.message; busy = false }
                    }
                }
            }, enabled = record != null && !busy) { Text(tr("Gravar")) }
        },
        dismissButton = { TextButton(onClick = onClose) { Text(tr("Cancelar")) } },
        containerColor = Wv.surface, textContentColor = Wv.text, titleContentColor = Wv.text,
    )
}

private fun DrumsMidiName(path: String): String =
    com.pedrocamargo.waveod.core.protocol.DrumsMidi.nameFromPath(path)

/** A .wvpack: where each capture, IR and module goes; the user picks the slots a pack cannot decide alone. */
@OptIn(ExperimentalMaterial3Api::class)
@Composable
fun PackSheet(
    session: PedalSession,
    state: PedalState,
    target: Int,
    path: String,
    onClose: () -> Unit,
    onDone: () -> Unit,
) {
    val scope = rememberCoroutineScope()
    var choices by remember { mutableStateOf<Map<String, String>>(emptyMap()) }
    var plan by remember { mutableStateOf<JsonObject?>(null) }
    var busy by remember { mutableStateOf(false) }
    var error by remember { mutableStateOf<String?>(null) }

    fun choicesJson(): JsonObject = buildJsonObject {
        for ((k, v) in choices) {
            val n = v.toIntOrNull()
            if (n != null) put(k, n) else put(k, v)
        }
    }

    fun replan(next: Map<String, String> = choices) {
        busy = true
        error = null
        scope.launch(Dispatchers.IO) {
            try {
                val p = session.packPlan(target, path, buildJsonObject {
                    for ((k, v) in next) {
                        val n = v.toIntOrNull()
                        if (n != null) put(k, n) else put(k, v)
                    }
                }, true)
                withContext(Dispatchers.Main) {
                    plan = p
                    choices = next
                    busy = false
                }
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { error = e.message; busy = false }
            }
        }
    }
    LaunchedEffect(Unit) { replan(emptyMap()) }

    ModalBottomSheet(onDismissRequest = onClose, containerColor = Wv.surface, contentColor = Wv.text) {
        Column(Modifier.fillMaxWidth().padding(16.dp)) {
            Text(tr("Importar pack"), style = MaterialTheme.typography.headlineMedium)
            val p = plan
            if (p == null) {
                Box(Modifier.fillMaxWidth().height(120.dp), contentAlignment = Alignment.Center) {
                    CircularProgressIndicator(color = Wv.accent)
                }
            } else {
                Text((p["name"] as? JsonPrimitive)?.content ?: "pack", color = Wv.text,
                    style = MaterialTheme.typography.titleMedium)
                Text(tr("Para o preset %s").format(PresetCodec.label(target)), color = Wv.label,
                    style = MaterialTheme.typography.bodySmall)
                val items = (p["items"] as? JsonArray)?.map { it.jsonObject } ?: emptyList()
                val ready = (p["ready"] as? JsonPrimitive)?.content == "true"
                Text(tr("%d itens · %d já estão no pedal").format(items.size,
                    items.count { it.jStr("action") in setOf("reuse", "installed", "firmware") }),
                    color = Wv.label, style = MaterialTheme.typography.bodySmall)

                val blocking = items.filter { it.jStr("action") in setOf("pick", "conflict", "no_room") }
                val modules = items.filter { it.jStr("type") == "module" && it.jStr("action") in setOf("skip", "install", "keep", "replace", "missing") }
                LazyColumn(Modifier.heightIn(max = 420.dp)) {
                    if (blocking.isNotEmpty()) {
                        item {
                            Text(tr("Escolha os slots"), color = Wv.text, style = MaterialTheme.typography.titleMedium,
                                modifier = Modifier.padding(vertical = 6.dp))
                        }
                    }
                    items(blocking, key = { it.jStr("key") }) { it ->
                        val key = it.jStr("key")
                        val action = it.jStr("action")
                        val options = (it["options"] as? JsonArray)?.mapNotNull { o ->
                            (o as? JsonObject)?.let { opt -> opt.jInt("slot") to opt.jStr("name") }
                        } ?: emptyList()
                        Column(Modifier.fillMaxWidth().padding(vertical = 5.dp)) {
                            Text("${it.jStr("name")} (${if (it.jStr("type") == "clone") "captura" else "IR"})",
                                color = Wv.text, style = MaterialTheme.typography.bodyMedium)
                            if (action == "no_room") {
                                Text(tr("A biblioteca de módulos não tem espaço para este pack."), color = Wv.error,
                                    style = MaterialTheme.typography.bodySmall)
                            } else {
                                if (action == "conflict") Text(tr("Duas coisas para o mesmo slot; escolha outro."),
                                    color = Wv.error, style = MaterialTheme.typography.bodySmall)
                                LazyRow(horizontalArrangement = Arrangement.spacedBy(4.dp)) {
                                    items(options) { (slot, name) ->
                                        val on = choices[key] == slot.toString()
                                        Box(Modifier.clip(RoundedCornerShape(5.dp))
                                            .background(if (on) Wv.accent else Wv.raised)
                                            .clickable { replan(choices + (key to slot.toString())) }
                                            .padding(horizontal = 7.dp, vertical = 4.dp)) {
                                            Text("%02d %s".format(slot + 1, name.take(10)),
                                                color = if (on) Wv.accentInk else Wv.label,
                                                style = MaterialTheme.typography.labelSmall)
                                        }
                                    }
                                    if (it.jStr("type") != "module") {
                                        item {
                                            val on = choices[key] == "skip"
                                            Box(Modifier.clip(RoundedCornerShape(5.dp))
                                                .background(if (on) Wv.error else Wv.raised)
                                                .clickable { replan(choices + (key to "skip")) }
                                                .padding(horizontal = 7.dp, vertical = 4.dp)) {
                                                Text(tr("Pular"), color = if (on) Wv.bg else Wv.off,
                                                    style = MaterialTheme.typography.labelSmall)
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                    if (modules.isNotEmpty()) {
                        item {
                            Text(tr("Módulos de efeito"), color = Wv.text, style = MaterialTheme.typography.titleMedium,
                                modifier = Modifier.padding(top = 10.dp, bottom = 4.dp))
                        }
                        items(modules, key = { it.jStr("key") }) { it ->
                            val key = it.jStr("key")
                            val action = it.jStr("action")
                            Row(Modifier.fillMaxWidth().padding(vertical = 3.dp), verticalAlignment = Alignment.CenterVertically) {
                                Column(Modifier.weight(1f)) {
                                    Text(it.jStr("name").ifBlank { "módulo" }, color = Wv.text,
                                        style = MaterialTheme.typography.bodyMedium)
                                    Text(it.jStr("category"), color = Wv.off, style = MaterialTheme.typography.bodySmall)
                                }
                                listOf("install" to "Instalar", "keep" to "Manter", "skip" to "Pular",
                                    "replace" to "Trocar").forEach { (value, label) ->
                                    val on = choices[key] == value || (choices[key] == null && action == value)
                                    if (value == "skip" && action == "missing") return@forEach
                                    Box(Modifier.clip(RoundedCornerShape(4.dp))
                                        .background(if (on) Wv.accent else Wv.raised)
                                        .clickable { replan(choices + (key to value)) }
                                        .padding(horizontal = 6.dp, vertical = 3.dp)) {
                                        Text(label, color = if (on) Wv.accentInk else Wv.label,
                                            style = MaterialTheme.typography.labelSmall)
                                    }
                                }
                            }
                        }
                    }
                }
                Spacer(Modifier.height(8.dp))
                Row(verticalAlignment = Alignment.CenterVertically) {
                    Text(tr("Destino do preset: %s").format(PresetCodec.label(target)), color = Wv.label,
                        style = MaterialTheme.typography.bodySmall, modifier = Modifier.weight(1f))
                    Button(
                        onClick = {
                            busy = true
                            scope.launch(Dispatchers.IO) {
                                try {
                                    session.importPack(target, path, choicesJson())
                                    withContext(Dispatchers.Main) { busy = false; onDone(); onClose() }
                                    state.refreshAll()
                                } catch (e: Exception) {
                                    withContext(Dispatchers.Main) { busy = false; error = e.message }
                                }
                            }
                        },
                        enabled = ready && !busy, shape = RoundedCornerShape(7.dp),
                    ) {
                        if (busy) CircularProgressIndicator(Modifier.size(16.dp), color = Wv.accentInk, strokeWidth = 2.dp)
                        else Text(if (ready) "Importar" else "Faltam escolhas")
                    }
                }
            }
            error?.let {
                Spacer(Modifier.height(6.dp))
                Text(it, color = Wv.error, style = MaterialTheme.typography.bodySmall)
            }
            TextButton(onClick = onClose, modifier = Modifier.fillMaxWidth()) { Text(tr("Cancelar")) }
        }
    }
}

/** The community's library (wvlib), under the pedal's own in Efeitos: the list, the search and the install. */
@Composable
private fun WvlibPanel(session: PedalSession, state: PedalState, onLibrary: (JsonObject) -> Unit) {
    val scope = rememberCoroutineScope()
    var r by remember { mutableStateOf<JsonObject?>(null) }
    var q by remember { mutableStateOf("") }
    var menu by remember { mutableStateOf("") }
    var loading by remember { mutableStateOf(true) }
    var error by remember { mutableStateOf<String?>(null) }
    var detail by remember { mutableStateOf<JsonObject?>(null) }      // the item picked in the list
    var preview by remember { mutableStateOf<JsonObject?>(null) }     // its checked .elf
    var busy by remember { mutableStateOf(false) }
    var message by remember { mutableStateOf<String?>(null) }

    suspend fun load() {
        loading = true
        error = null
        try {
            val out = withContext(Dispatchers.IO) { session.wvlibList(q, menu) }
            withContext(Dispatchers.Main) { r = out; loading = false }
        } catch (e: Exception) {
            withContext(Dispatchers.Main) { error = e.message; r = null; loading = false }
        }
    }
    LaunchedEffect(q, menu) {
        delay(300)                     // a typed search follows a moment after the last key
        load()
    }

    fun open(item: JsonObject) {
        detail = item
        preview = null
        val slug = item.jStr("slug")
        scope.launch(Dispatchers.IO) {
            try {
                val p = withContext(Dispatchers.IO) { session.wvlibPreview(slug, item.jStr("fileName")) }
                withContext(Dispatchers.Main) { if (detail?.jStr("slug") == slug) preview = p }
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { error = e.message }
            }
        }
    }

    fun install(item: JsonObject, test: Boolean) {
        val slug = item.jStr("slug")
        busy = true
        message = null
        scope.launch(Dispatchers.IO) {
            try {
                val res = session.wvlibInstall(slug)
                val libJson = res["library"] as? JsonObject
                var placed = false
                if (test) {
                    val id = res.jLong("id")
                    val m = res.jInt("menu")
                    val hit = session.catalog(m).firstOrNull { it.id == id }
                    if (hit != null) {
                        withContext(Dispatchers.Main) { state.chooseModel(m, hit.index) }
                        placed = true
                    }
                }
                withContext(Dispatchers.Main) {
                    busy = false
                    detail = null
                    preview = null
                    libJson?.let(onLibrary)
                    message = if (placed) "${item.jStr("name")}: instalado e colocado na cadeia"
                    else "${item.jStr("name")}: instalado no pedal"
                }
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { busy = false; error = e.message }
            }
        }
    }

    Column(Modifier.fillMaxSize()) {
        Row(Modifier.fillMaxWidth().padding(horizontal = 16.dp, vertical = 8.dp),
            verticalAlignment = Alignment.CenterVertically) {
            OutlinedTextField(value = q, onValueChange = { q = it.take(80) }, singleLine = true,
                placeholder = { Text(tr("Buscar no wvlib")) }, modifier = Modifier.weight(1f),
                leadingIcon = if (loading) {
                    { CircularProgressIndicator(Modifier.size(16.dp), color = Wv.accent, strokeWidth = 2.dp) }
                } else null)
            Spacer(Modifier.width(6.dp))
            OutlinedButton(onClick = { scope.launch { load() } }, shape = RoundedCornerShape(7.dp)) {
                Icon(Icons.Outlined.Refresh, null, Modifier.size(16.dp))
            }
        }
        val rr = r
        if (rr != null && rr.jArr("menus").isNotEmpty()) {
            LazyRow(Modifier.fillMaxWidth().padding(horizontal = 16.dp),
                horizontalArrangement = Arrangement.spacedBy(4.dp)) {
                item {
                    val on = menu.isEmpty()
                    Box(Modifier.clip(RoundedCornerShape(5.dp))
                        .background(if (on) Wv.accent else Wv.raised)
                        .clickable { menu = "" }.padding(horizontal = 8.dp, vertical = 4.dp)) {
                        Text(tr("Todos (%d)").format(rr.jInt("total")), color = if (on) Wv.accentInk else Wv.label,
                            style = MaterialTheme.typography.labelSmall)
                    }
                }
                items((rr["menus"] as JsonObject).entries.toList()) { e ->
                    val on = menu == e.key
                    Box(Modifier.clip(RoundedCornerShape(5.dp))
                        .background(if (on) Wv.accent else Wv.raised)
                        .clickable { menu = e.key }.padding(horizontal = 8.dp, vertical = 4.dp)) {
                        Text("${e.key} ${(e.value as JsonPrimitive).content}", color = if (on) Wv.accentInk else Wv.label,
                            style = MaterialTheme.typography.labelSmall)
                    }
                }
            }
        }
        message?.let {
            Text(it, color = Wv.ok, style = MaterialTheme.typography.bodySmall,
                modifier = Modifier.padding(horizontal = 16.dp, vertical = 4.dp))
        }
        error?.let {
            Text(it, color = Wv.error, style = MaterialTheme.typography.bodySmall,
                modifier = Modifier.padding(horizontal = 16.dp, vertical = 4.dp))
        }
        if (loading && r == null) {
            Box(Modifier.fillMaxSize(), contentAlignment = Alignment.Center) {
                CircularProgressIndicator(color = Wv.accent)
            }
        } else if (r != null && r!!.jArr("items").isEmpty()) {
            Box(Modifier.fillMaxSize(), contentAlignment = Alignment.Center) {
                Text(tr("Nenhum efeito para esta busca."), color = Wv.off)
            }
        } else {
            LazyColumn(Modifier.fillMaxSize()) {
                items(r?.jArr("items")?.map { it.jsonObject } ?: emptyList(), key = { it.jStr("slug") }) { item ->
                    Row(Modifier.fillMaxWidth().clickable { open(item) }
                        .padding(horizontal = 16.dp, vertical = 10.dp), verticalAlignment = Alignment.CenterVertically) {
                        Box(Modifier.size(9.dp).clip(CircleShape).background(Wv.accent))
                        Spacer(Modifier.width(10.dp))
                        Column(Modifier.weight(1f)) {
                            Text(item.jStr("name"), color = Wv.text, style = MaterialTheme.typography.titleMedium,
                                maxLines = 1, overflow = TextOverflow.Ellipsis)
                            Text(
                                "${item.jStr("menu")}  ·  ${item.jInt("fileSize") / 1024} KB" +
                                    (if (item.jInt("downloads") > 0) "  ·  ${item.jInt("downloads")} downloads" else ""),
                                color = Wv.label, style = MaterialTheme.typography.bodySmall,
                                maxLines = 1, overflow = TextOverflow.Ellipsis,
                            )
                        }
                    }
                    HorizontalDivider(color = Wv.line.copy(alpha = 0.4f))
                }
            }
        }
    }

    detail?.let { item ->
        AlertDialog(
            onDismissRequest = { if (!busy) { detail = null; preview = null } },
            title = { Text(item.jStr("name")) },
            text = {
                Column {
                    Text("${item.jStr("menu")}  ·  ${item.jInt("fileSize") / 1024} KB" +
                        (if (item.jStr("authorHandle").isNotEmpty()) "  ·  por ${item.jStr("authorHandle")}" else ""),
                        color = Wv.label, style = MaterialTheme.typography.bodySmall)
                    item.jStr("description").takeIf { it.isNotEmpty() }?.let {
                        Spacer(Modifier.height(6.dp))
                        Text(it, color = Wv.text, style = MaterialTheme.typography.bodyMedium)
                    }
                    val p = preview
                    Spacer(Modifier.height(8.dp))
                    when {
                        p == null -> Row(verticalAlignment = Alignment.CenterVertically) {
                            CircularProgressIndicator(Modifier.size(16.dp), color = Wv.accent, strokeWidth = 2.dp)
                            Spacer(Modifier.width(8.dp))
                            Text(tr("Lendo o módulo…"), color = Wv.label, style = MaterialTheme.typography.bodySmall)
                        }
                        p.jStr("error").isNotEmpty() -> Text(p.jStr("error"), color = Wv.error,
                            style = MaterialTheme.typography.bodySmall)
                        else -> {
                            Text("${Wv.menuNames.getOrElse(p.jInt("menu")) { item.jStr("menu") }}  ·  " +
                                "${p.jInt("knobs")} parâmetros  ·  id ${p.jLong("id").toString(16).uppercase()}",
                                color = Wv.text, style = MaterialTheme.typography.bodySmall)
                            val params = p.jArr("params")
                            params.take(5).forEach { el ->
                                val o = el.jsonObject
                                Text("• ${o.jStr("name")}  (${"%.0f".format(o.jFloat("min"))}..${"%.0f".format(o.jFloat("max"))})",
                                    color = Wv.off, style = MaterialTheme.typography.bodySmall)
                            }
                        }
                    }
                    if (busy) {
                        Spacer(Modifier.height(8.dp))
                        Row(verticalAlignment = Alignment.CenterVertically) {
                            CircularProgressIndicator(Modifier.size(16.dp), color = Wv.accent, strokeWidth = 2.dp)
                            Spacer(Modifier.width(8.dp))
                            Text(tr("Instalando no pedal…"), color = Wv.label, style = MaterialTheme.typography.bodySmall)
                        }
                    }
                }
            },
            confirmButton = {
                Row {
                    TextButton(onClick = { install(item, false) },
                        enabled = preview?.jStr("error")?.isEmpty() == true && !busy) { Text(tr("Instalar")) }
                    TextButton(onClick = { install(item, true) },
                        enabled = preview?.jStr("error")?.isEmpty() == true && !busy && state.rig != null) {
                        Text(tr("Instalar e testar"))
                    }
                }
            },
            dismissButton = { TextButton(onClick = { if (!busy) { detail = null; preview = null } }) { Text(tr("Cancelar")) } },
            containerColor = Wv.surface, textContentColor = Wv.text, titleContentColor = Wv.text,
        )
    }
}


// ---------------------------------------------------------------- the global EQ's response (studio globalset.ts)

private data class EqStage(val on: Int, val f: Int, val q: Int, val g: Int, val kind: Int)   // 0 cut low, 1 shelf low, 2 peak, 3 shelf high, 4 cut high

private val EQ_STAGES = listOf(
    EqStage(0, 1, 2, 3, 0),
    EqStage(3, 4, 5, 6, 1),
    EqStage(7, 8, 9, 10, 2), EqStage(11, 12, 13, 14, 2), EqStage(15, 16, 17, 18, 2), EqStage(19, 20, 21, 22, 2),
    EqStage(23, 24, 25, 26, 3),
    EqStage(27, 28, 29, 30, 4),
)
private const val EQ_LEVEL = 30
private const val EQ_FS = 44100f

private fun eqMagDb(kind: Int, hz: Float, q: Float, db: Float): Double {
    val w = (hz * 2.0 * Math.PI / EQ_FS).toDouble()
    val alpha = Math.sin(w) / (q.toDouble() * 2.0)
    val cs = Math.cos(w)
    val a = Math.pow(10.0, db.toDouble() / 40.0)
    val coef: DoubleArray = when (kind) {
        0 -> doubleArrayOf((cs + 1) / 2, -1 - cs, (cs + 1) / 2, alpha + 1, -2 * cs, 1 - alpha)
        4 -> doubleArrayOf((1 - cs) / 2, 1 - cs, (1 - cs) / 2, alpha + 1, -2 * cs, 1 - alpha)
        2 -> doubleArrayOf(1 + alpha * a, -2 * cs, 1 - alpha * a, 1 + alpha / a, -2 * cs, 1 - alpha / a)
        else -> {
            val k = 2 * Math.sqrt(a) * alpha
            val p = a + 1
            val m = a - 1
            if (kind == 1) doubleArrayOf(
                (p - m * cs + k) * a, 2 * a * (m - p * cs), (p - m * cs - k) * a,
                p + m * cs + k, -2 * (m + p * cs), p + m * cs - k,
            ) else doubleArrayOf(
                (p + m * cs + k) * a, -2 * a * (m + p * cs), (p + m * cs - k) * a,
                p - m * cs + k, 2 * (m - p * cs), p - m * cs - k,
            )
        }
    }
    val c1 = Math.cos(w); val c2 = Math.cos(2 * w); val s1 = Math.sin(w); val s2 = Math.sin(2 * w)
    val nr = coef[0] + coef[1] * c1 + coef[2] * c2
    val ni = -(coef[1] * s1 + coef[2] * s2)
    val dr = coef[3] + coef[4] * c1 + coef[5] * c2
    val di = -(coef[4] * s1 + coef[5] * s2)
    val den = dr * dr + di * di
    return if (den > 0) 10 * Math.log10(Math.max((nr * nr + ni * ni) / den, 1e-12)) else 0.0
}

private fun eqResponse(p: FloatArray, hz: Float): Double {
    var db = 20 * Math.log10(Math.max(p[EQ_LEVEL] * 0.02, 1e-6))
    for (s in EQ_STAGES) if (p[s.on] > 0.5f) db += eqMagDb(s.kind, p[s.f], p[s.q], if (p[s.g] >= 0) p[s.g] else 0f)
    return db
}

@Composable
private fun EqGraph(p: FloatArray) {
    Canvas(Modifier.fillMaxWidth().height(150.dp).padding(top = 8.dp)) {
        val left = 6.dp.toPx(); val right = size.width - 6.dp.toPx()
        val top = 6.dp.toPx(); val bottom = size.height - 6.dp.toPx()
        fun x(hz: Float): Float {
            val t = (Math.log10((hz / 20.0).toDouble()) / 3.0).toFloat().coerceIn(0f, 1f)
            return left + t * (right - left)
        }
        fun y(db: Double): Float = top + ((24.0 - db.coerceIn(-24.0, 24.0)) / 48.0).toFloat() * (bottom - top)
        // grid: 100 Hz, 1 kHz, 10 kHz and 0 dB
        for (hz in listOf(100f, 1000f, 10000f)) {
            drawLine(Wv.line, Offset(x(hz), top), Offset(x(hz), bottom), strokeWidth = 1.dp.toPx())
        }
        drawLine(Wv.track, Offset(left, y(0.0)), Offset(right, y(0.0)), strokeWidth = 1.dp.toPx())
        // the response
        val path = Path()
        var first = true
        val steps = 160
        for (i in 0..steps) {
            val t = i.toFloat() / steps
            val hz = (20.0 * Math.pow(10.0, 3.0 * t)).toFloat()
            val px = x(hz); val py = y(eqResponse(p, hz))
            if (first) { path.moveTo(px, py); first = false } else path.lineTo(px, py)
        }
        drawPath(path, Wv.accent, style = Stroke(width = 1.8.dp.toPx()))
        // the stage markers on the 0 dB line, as the Studio's LS/B1..HS
        val labels = listOf("LS", "B1", "B2", "B3", "B4", "HS")
        for ((i, label) in listOf(EQ_STAGES[1], EQ_STAGES[2], EQ_STAGES[3], EQ_STAGES[4], EQ_STAGES[5], EQ_STAGES[6]).withIndex()) {
            val cx = x(p[label.f].coerceIn(20f, 20000f))
            drawCircle(Wv.accent, radius = 3.dp.toPx(), center = Offset(cx, y(0.0)))
        }
    }
}


/** the drum pattern as the Studio's roll: one row per sound, a dot per hit, time along the width */
@Composable
private fun DrumRollCard(p: JsonObject) {
    val hits = p.jArr("hits").mapNotNull { el ->
        (el as? JsonArray)?.let { a ->
            val t = (a.getOrNull(0) as? JsonPrimitive)?.content?.toIntOrNull() ?: return@let null
            val s = (a.getOrNull(1) as? JsonPrimitive)?.content?.toIntOrNull() ?: return@let null
            val v = (a.getOrNull(2) as? JsonPrimitive)?.content?.toIntOrNull() ?: 64
            Triple(t, s, v)
        }
    }
    val length = p.jInt("length").coerceAtLeast(1)
    Column(Modifier.fillMaxWidth().background(Wv.surface).padding(horizontal = 16.dp, vertical = 10.dp)) {
        Row(verticalAlignment = Alignment.CenterVertically) {
            Text(tr("Padrão: %s").format(p.jStr("name")), color = Wv.text, style = MaterialTheme.typography.titleMedium,
                modifier = Modifier.weight(1f))
            Text("${p.jInt("bpm")} BPM · ${p.jInt("events")} eventos", color = Wv.label,
                style = MaterialTheme.typography.bodySmall)
        }
        Spacer(Modifier.height(6.dp))
        Canvas(Modifier.fillMaxWidth().height(120.dp)) {
            val rows = 13
            val rowH = size.height / rows
            for (r in 0 until rows) {
                drawLine(Wv.line.copy(alpha = 0.5f), Offset(0f, r * rowH + rowH / 2),
                    Offset(size.width, r * rowH + rowH / 2), strokeWidth = 0.7.dp.toPx())
            }
            for ((t, snd, vel) in hits) {
                val x = (t.toFloat() / length).coerceIn(0f, 1f) * size.width
                val y = (snd.coerceIn(0, rows - 1) + 0.5f) * rowH
                drawCircle(Wv.menu.getOrElse(snd) { Wv.accent }, radius = 2.4.dp.toPx(),
                    center = Offset(x, y), alpha = 0.35f + 0.65f * (vel / 127f))
            }
        }
    }
}


// ---------------------------------------------------------------- the IR's frequency response (Studio IrsScreen's Qm)

private fun fft(re: FloatArray, im: FloatArray) {
    val n = re.size
    var j = 0
    for (i in 1 until n) {
        var bit = n shr 1
        while (j and bit != 0) { j = j xor bit; bit = bit shr 1 }
        j = j xor bit
        if (i < j) { val t = re[i]; re[i] = re[j]; re[j] = t; val u = im[i]; im[i] = im[j]; im[j] = u }
    }
    var len = 2
    while (len <= n) {
        val ang = -2.0 * Math.PI / len
        val wr = Math.cos(ang).toFloat(); val wi = Math.sin(ang).toFloat()
        var i = 0
        while (i < n) {
            var ur = 1f; var ui = 0f
            for (k in 0 until len / 2) {
                val a = i + k; val b = a + len / 2
                val vr = re[b] * ur - im[b] * ui
                val vi = re[b] * ui + im[b] * ur
                re[b] = re[a] - vr; im[b] = im[a] - vi
                re[a] += vr; im[a] += vi
                val nur = ur * wr - ui * wi
                ui = ur * wi + ui * wr
                ur = nur
            }
            i += len
        }
        len = len shl 1
    }
}

/** 160 log-spaced bands of the IR's magnitude, in dB (as Studio's irs screen draws) */
private fun irResponse(samples: List<Float>): List<Float> {
    val n = 4096
    val re = FloatArray(n)
    val im = FloatArray(n)
    for (i in 0 until minOf(samples.size, n)) re[i] = samples[i]
    fft(re, im)
    val half = n / 2
    val power = FloatArray(half + 1)
    for (i in 0..half) power[i] = re[i] * re[i] + im[i] * im[i]
    val bin = 44100f / n
    val out = ArrayList<Float>(160)
    for (i in 0 until 160) {
        val hz = 20.0 * Math.pow(1000.0, i / 159.0)            // 20 Hz .. 20 kHz
        val lo = Math.max(0, Math.floor(hz * Math.pow(2.0, -1.0 / 12) / bin).toInt())
        val hi = Math.min(half, Math.max(lo, Math.ceil(hz * Math.pow(2.0, 1.0 / 12) / bin).toInt()))
        var sum = 0.0
        for (k in lo..hi) sum += power[k]
        val mean = sum / (hi - lo + 1)
        out += if (mean > 1e-20) (10 * Math.log10(mean)).toFloat() else -120f
    }
    return out
}

@Composable
private fun IrResponse(samples: List<Float>) {
    val curve = remember(samples) { irResponse(samples) }
    Canvas(Modifier.fillMaxWidth().height(110.dp)) {
        val left = 4.dp.toPx(); val right = size.width - 4.dp.toPx()
        val top = 4.dp.toPx(); val bottom = size.height - 4.dp.toPx()
        val maxDb = (curve.maxOrNull() ?: 0f).coerceAtLeast(6f)
        val minDb = maxDb - 60f
        fun x(i: Int): Float = left + i.toFloat() / (curve.size - 1) * (right - left)
        fun y(db: Float): Float = top + (maxDb - db.coerceIn(minDb, maxDb)) / (maxDb - minDb) * (bottom - top)
        for (hzIdx in listOf(0, 53, 106, 159)) {
            drawLine(Wv.line, Offset(x(hzIdx), top), Offset(x(hzIdx), bottom), strokeWidth = 1.dp.toPx())
        }
        drawLine(Wv.track, Offset(left, y(0f)), Offset(right, y(0f)), strokeWidth = 1.dp.toPx())
        val path = Path()
        curve.forEachIndexed { i, db ->
            if (i == 0) path.moveTo(x(i), y(db)) else path.lineTo(x(i), y(db))
        }
        drawPath(path, Wv.accent, style = Stroke(width = 1.6.dp.toPx()))
    }
}


@Composable
private fun PerfHistory(values: List<Float>) {
    Canvas(Modifier.fillMaxWidth().height(64.dp).padding(top = 4.dp)) {
        val hi = (values.maxOrNull() ?: 1f).coerceAtLeast(1f)
        val path = Path()
        values.forEachIndexed { i, v ->
            val x = if (values.size <= 1) 0f else i.toFloat() / (values.size - 1) * size.width
            val y = size.height - (v / hi).coerceIn(0f, 1f) * size.height
            if (i == 0) path.moveTo(x, y) else path.lineTo(x, y)
        }
        drawLine(Wv.track, Offset(0f, size.height - 1.dp.toPx()), Offset(size.width, size.height - 1.dp.toPx()),
            strokeWidth = 1.dp.toPx())
        drawPath(path, Wv.accent, style = Stroke(width = 1.6.dp.toPx()))
        if (values.size > 1) {
            val last = values.last()
            drawCircle(Wv.accent, radius = 2.dp.toPx(),
                center = Offset(size.width - 1.dp.toPx(), size.height - (last / hi).coerceIn(0f, 1f) * size.height))
        }
    }
}
