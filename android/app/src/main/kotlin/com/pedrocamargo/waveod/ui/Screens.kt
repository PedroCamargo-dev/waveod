package com.pedrocamargo.waveod.ui

import androidx.compose.runtime.key
import androidx.compose.foundation.background
import androidx.compose.foundation.gestures.detectDragGesturesAfterLongPress
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.horizontalScroll
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.heightIn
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
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Slider
import androidx.compose.material3.SliderDefaults
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.outlined.MoreVert
import androidx.compose.material.icons.outlined.Add
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.ExperimentalMaterial3Api
import androidx.compose.material3.ModalBottomSheet
import androidx.compose.material3.rememberModalBottomSheetState
import androidx.compose.material3.CircularProgressIndicator
import androidx.compose.material3.DropdownMenu
import androidx.compose.material3.DropdownMenuItem
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Switch
import androidx.compose.material3.SwitchDefaults
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.setValue
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.layout.onSizeChanged
import androidx.compose.ui.unit.IntSize
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.pedrocamargo.waveod.app.session.PedalSession
import com.pedrocamargo.waveod.core.protocol.Param
import com.pedrocamargo.waveod.core.protocol.PresetCodec
import com.pedrocamargo.waveod.i18n.t
import com.pedrocamargo.waveod.i18n.tr
import com.pedrocamargo.waveod.core.protocol.PresetEntry
import com.pedrocamargo.waveod.core.protocol.Rig
import com.pedrocamargo.waveod.core.protocol.RigBlock
import com.pedrocamargo.waveod.core.protocol.Lanes
import kotlin.math.roundToInt
import kotlinx.serialization.json.JsonArray
import kotlinx.serialization.json.JsonObject
import kotlinx.serialization.json.JsonPrimitive
import kotlinx.serialization.json.int
import kotlinx.serialization.json.contentOrNull
import kotlinx.serialization.json.jsonObject
import kotlinx.serialization.json.jsonPrimitive

@Composable
fun GradeScreen(state: PedalState) {
    val rig = state.rig
    var browser by remember { mutableStateOf(false) }
    var moving by remember { mutableStateOf(false) }
    var routing by remember { mutableStateOf(false) }
    var tempoOpen by remember { mutableStateOf(false) }
    var scenesOpen by remember { mutableStateOf(false) }
    var pendingLoad by remember { mutableStateOf<Int?>(null) }
    var joint by remember { mutableStateOf<Int?>(null) }
    var saveOpen by remember { mutableStateOf(false) }
    var presetList by remember { mutableStateOf(false) }
    if (rig == null) {
        Box(Modifier.fillMaxSize(), contentAlignment = Alignment.Center) {
            Text(tr("Lendo o preset…"), color = Wv.label)
        }
        return
    }
    BoxWithConstraints(Modifier.fillMaxSize()) {
        // um celular deitado cabe lado a lado como o tablet, mesmo com menos de 900dp de largura
        val landscape = maxWidth > maxHeight
        val wide = maxWidth >= 900.dp || (landscape && maxWidth >= 560.dp)
        val panelWidth = if (maxWidth >= 900.dp) 350.dp else 300.dp
        Column(Modifier.fillMaxSize()) {
            PresetBar(state, rig, onAdd = { browser = true }, onMove = { moving = true }, onRoute = { routing = true },
                onTempo = { tempoOpen = true }, onScenes = { scenesOpen = true },
                onSave = { saveOpen = true },
                onPreset = { presetList = true },
                onPrev = { val i = rig.index - 1; if (i >= 0) { if (rig.dirty) pendingLoad = i else state.loadPreset(i) } },
                onNext = { val i = rig.index + 1; if (i < 240) { if (rig.dirty) pendingLoad = i else state.loadPreset(i) } })
            if (wide) {
                Row(Modifier.fillMaxSize()) {
                    BlockGrid(state, rig, Modifier.weight(1f).fillMaxHeight(),
                        onAdd = { cell -> joint = null; state.select(null, cell); browser = true },
                        onBlock = { slot, cell -> joint = null; state.select(slot, cell) },
                        onJoint = { joint = it })
                    if (joint != null) JointPanel(state, joint!!, onClose = { joint = null }, modifier = Modifier.width(panelWidth).fillMaxHeight())
                    else if (state.selectedSlot != null) ParamPanel(state, Modifier.width(panelWidth).fillMaxHeight())
                }
            } else {
                Column(Modifier.fillMaxSize()) {
                    BlockGrid(state, rig, Modifier.weight(if (state.selectedSlot != null || joint != null) 1.15f else 1f).fillMaxWidth(),
                        onAdd = { cell -> joint = null; state.select(null, cell); browser = true },
                        onBlock = { slot, cell -> joint = null; state.select(slot, cell) },
                        onJoint = { joint = it })
                    when {
                        joint != null -> JointPanel(state, joint!!, onClose = { joint = null }, modifier = Modifier.weight(1f).fillMaxWidth())
                        state.selectedSlot != null -> ParamPanel(state, Modifier.weight(1f).fillMaxWidth())
                        else -> PresetPanel(state, rig, Modifier.fillMaxWidth())
                    }
                }
            }
        }
    }
    if (browser) BlockBrowser(state, onClose = { browser = false })
    if (moving) MoveDialog(state, rig, onClose = { moving = false })
    if (routing) RoutingSheet(state, rig, onClose = { routing = false })
    if (tempoOpen) TempoDialog(state, rig, onClose = { tempoOpen = false })
    if (scenesOpen) ScenesSheet(state, rig, onClose = { scenesOpen = false })
    if (saveOpen) SaveDialog(state, rig, onClose = { saveOpen = false })
    if (presetList) PresetListSheet(state, rig.index, onClose = { presetList = false },
        onPick = { index ->
            presetList = false
            if (rig.dirty) pendingLoad = index else state.loadPreset(index)
        })
    pendingLoad?.let { index ->
        AlertDialog(
            onDismissRequest = { pendingLoad = null },
            title = { Text(t("discard.title")) },
            text = { Text(t("discard.text").format(PresetCodec.label(index))) },
            confirmButton = {
                TextButton(onClick = { pendingLoad = null; state.loadPreset(index) }) { Text(tr("Descartar e carregar"), color = Wv.error) }
            },
            dismissButton = { TextButton(onClick = { pendingLoad = null }) { Text(tr("Cancelar")) } },
            containerColor = Wv.surface, textContentColor = Wv.text, titleContentColor = Wv.text,
        )
    }
}

@Composable
private fun PresetBar(state: PedalState, rig: Rig, onAdd: () -> Unit, onMove: () -> Unit, onRoute: () -> Unit,
                      onTempo: () -> Unit, onScenes: () -> Unit, onPrev: () -> Unit, onNext: () -> Unit,
                      onSave: () -> Unit, onPreset: () -> Unit) {
    BoxWithConstraints(Modifier.fillMaxWidth().background(Wv.bg)) {
        val narrow = maxWidth < 600.dp
        Column(Modifier.fillMaxWidth().padding(horizontal = 14.dp, vertical = 8.dp)) {
            Row(verticalAlignment = Alignment.CenterVertically) {
                OutlinedButton(onClick = onPrev, enabled = rig.index > 0, shape = RoundedCornerShape(7.dp),
                    contentPadding = PaddingValues(horizontal = 8.dp, vertical = 6.dp)) {
                    Text("‹", style = MaterialTheme.typography.titleLarge, color = Wv.label)
                }
                Spacer(Modifier.width(6.dp))
                Text(PresetCodec.label(rig.index), color = Wv.accent, style = MaterialTheme.typography.titleLarge,
                    maxLines = 1,
                    modifier = Modifier.clip(RoundedCornerShape(5.dp)).clickable { onPreset() }
                        .padding(horizontal = 4.dp, vertical = 2.dp))
                Spacer(Modifier.width(8.dp))
                Text(rig.name, color = Wv.text, style = MaterialTheme.typography.titleLarge, maxLines = 1,
                    overflow = TextOverflow.Ellipsis, modifier = Modifier.weight(1f))
                if (rig.dirty) {
                    Spacer(Modifier.width(6.dp))
                    Box(Modifier.size(7.dp).clip(CircleShape).background(Wv.accent))
                }
                Spacer(Modifier.width(6.dp))
                OutlinedButton(onClick = onNext, enabled = rig.index < 239, shape = RoundedCornerShape(7.dp),
                    contentPadding = PaddingValues(horizontal = 8.dp, vertical = 6.dp)) {
                    Text("›", style = MaterialTheme.typography.titleLarge, color = Wv.label)
                }
                if (!narrow) {
                    Spacer(Modifier.width(6.dp))
                    if (state.selectedSlot != null || state.clip != null) {
                        BlockMenuButton(state, onMove)
                        Spacer(Modifier.width(6.dp))
                    }
                    AddBlockButton(state.selectedSlot != null, onAdd)
                    Spacer(Modifier.width(6.dp))
                    SavePresetButton(rig.dirty && !state.busy, onSave)
                }
            }
            Spacer(Modifier.height(6.dp))
            if (narrow) {
                Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                    SceneChips(state, rig.scene.names)
                    Spacer(Modifier.weight(1f))
                    PresetMenu(state, onScenes, onRoute, onTempo)
                }
                Spacer(Modifier.height(6.dp))
                // a barra de roteamento inteira numa linha só, com os quatro chips (inclusive a Linha 3)
                Row(Modifier.fillMaxWidth().horizontalScroll(rememberScrollState())) {
                    RouteSegmenter(rig.route.mode, rig.lanes,
                        onPick = { state.setRoute(it) }, onRow3 = { state.setRow3(it) })
                }
            } else {
                Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                    SceneChips(state, rig.scene.names)
                    Spacer(Modifier.weight(1f))
                    RouteSegmenter(rig.route.mode, rig.lanes,
                        onPick = { state.setRoute(it) }, onRow3 = { state.setRow3(it) })
                    PresetMenu(state, onScenes, onRoute, onTempo)
                }
            }
            if (narrow) {
                Spacer(Modifier.height(6.dp))
                Row(verticalAlignment = Alignment.CenterVertically) {
                    if (state.selectedSlot != null || state.clip != null) {
                        BlockMenuButton(state, onMove)
                        Spacer(Modifier.width(6.dp))
                    }
                    AddBlockButton(state.selectedSlot != null, onAdd)
                    Spacer(Modifier.weight(1f))
                    SavePresetButton(rig.dirty && !state.busy, onSave)
                }
            }
        }
    }
    HorizontalDivider(color = Wv.line)
}

/** os C1..C4 das cenas, iguais na barra larga e na estreita */
@Composable
private fun SceneChips(state: PedalState, names: List<String>) {
    names.forEachIndexed { i, _ ->
        val on = state.rig?.scene?.active == i
        Box(
            Modifier.clip(RoundedCornerShape(6.dp))
                .background(if (on) Wv.accent else Wv.surface)
                .border(1.dp, if (on) Wv.accent else Wv.line, RoundedCornerShape(6.dp))
                .clickable { state.scene(i) }
                .padding(horizontal = 10.dp, vertical = 5.dp),
        ) {
            Text("C${i + 1}", color = if (on) Wv.accentInk else Wv.label,
                style = MaterialTheme.typography.labelSmall)
        }
    }
}

/** o menu do preset (controles, cenas, roteamento, tempo e volume) */
@Composable
private fun PresetMenu(state: PedalState, onScenes: () -> Unit, onRoute: () -> Unit, onTempo: () -> Unit) {
    var open by remember { mutableStateOf(false) }
    Box {
        IconButton(onClick = { open = true }, modifier = Modifier.size(30.dp)) {
            Icon(Icons.Outlined.MoreVert, "Mais do preset", tint = Wv.off, modifier = Modifier.size(16.dp))
        }
        DropdownMenu(expanded = open, onDismissRequest = { open = false }, containerColor = Wv.raised) {
            DropdownMenuItem(text = { Text(tr("Controles do preset…")) }, onClick = {
                open = false
                state.controlsIndex = null
                state.controlsGlobal = false
                state.controlsOpen = true
            })
            DropdownMenuItem(text = { Text(tr("Cenas…")) }, onClick = { open = false; onScenes() })
            DropdownMenuItem(text = { Text(tr("Roteamento…")) }, onClick = { open = false; onRoute() })
            DropdownMenuItem(text = { Text(tr("Tempo e volume…")) }, onClick = { open = false; onTempo() })
        }
    }
}

/** the selected block's actions (move/insert, copy, paste, remove) */
@Composable
private fun BlockMenuButton(state: PedalState, onMove: () -> Unit) {
    var blockMenu by remember { mutableStateOf(false) }
    Box {
        OutlinedButton(onClick = { blockMenu = true }, shape = RoundedCornerShape(7.dp),
            contentPadding = PaddingValues(horizontal = 10.dp, vertical = 6.dp)) {
            Icon(Icons.Outlined.MoreVert, "Bloco", Modifier.size(15.dp))
            Spacer(Modifier.width(4.dp))
            Text(t("bar.block"), style = MaterialTheme.typography.labelLarge, maxLines = 1)
        }
        DropdownMenu(expanded = blockMenu, onDismissRequest = { blockMenu = false }, containerColor = Wv.raised) {
            if (state.selectedSlot != null) {
                DropdownMenuItem(text = { Text(tr("Mover ou inserir…")) }, onClick = { blockMenu = false; onMove() })
                DropdownMenuItem(text = { Text(tr("Copiar bloco")) }, onClick = { blockMenu = false; state.copySelected() })
            }
            if (state.clip != null) {
                DropdownMenuItem(text = { Text(tr("Colar %s").format(state.clip?.name ?: "")) },
                    onClick = { blockMenu = false; state.pasteClipboard() })
            }
            if (state.selectedSlot != null) {
                DropdownMenuItem(text = { Text(tr("Remover bloco"), color = Wv.error) },
                    onClick = { blockMenu = false; state.removeSelected() })
            }
        }
    }
}

@Composable
private fun AddBlockButton(replacing: Boolean, onAdd: () -> Unit) {
    OutlinedButton(onClick = onAdd, shape = RoundedCornerShape(7.dp),
        contentPadding = PaddingValues(horizontal = 12.dp, vertical = 6.dp)) {
        Icon(Icons.Outlined.Add, null, Modifier.size(15.dp))
        Spacer(Modifier.width(5.dp))
        Text(if (replacing) t("bar.swap") else t("bar.block"), style = MaterialTheme.typography.labelLarge, maxLines = 1)
    }
}

@Composable
private fun SavePresetButton(enabled: Boolean, onSave: () -> Unit) {
    Button(
        onClick = onSave,
        enabled = enabled,
        colors = ButtonDefaults.buttonColors(
            containerColor = Wv.raised, contentColor = Wv.text,
            disabledContainerColor = Wv.surface, disabledContentColor = Wv.off,
        ),
        shape = RoundedCornerShape(7.dp),
        contentPadding = PaddingValues(horizontal = 14.dp, vertical = 7.dp),
    ) { Text(t("bar.save"), style = MaterialTheme.typography.labelLarge, maxLines = 1) }
}

@OptIn(ExperimentalMaterial3Api::class)
@Composable
private fun ParamPanel(state: PedalState, modifier: Modifier) {
    val slot = state.selectedSlot
    val block = state.rig?.blocks?.firstOrNull { it.slot == slot }
    var micOpen by remember { mutableStateOf(false) }
    val micParams = remember(state.params) {
        state.params.filter { p ->
            val n = p.name.lowercase()
            n.contains("mic") || n.contains("mix") || n.contains("phase") || n.contains("fase") ||
                n.contains("distance") || n.contains("angle") || n.contains("position")
        }
    }
    Column(modifier.background(Wv.surface)) {
        HorizontalDivider(color = Wv.line)
        Row(Modifier.fillMaxWidth().padding(horizontal = 14.dp, vertical = 10.dp), verticalAlignment = Alignment.CenterVertically) {
            Column(Modifier.weight(1f)) {
                Text(block?.name ?: "Knobs", color = Wv.text, style = MaterialTheme.typography.titleMedium, maxLines = 1,
                    overflow = TextOverflow.Ellipsis)
                Text(
                    if (block == null) "toque num bloco" else "${Wv.menuNames.getOrElse(block.menu) { "" }} · ${block.type}",
                    color = Wv.label, style = MaterialTheme.typography.bodySmall,
                )
            }
            if (block != null && block.menu in 5..6 && micParams.isNotEmpty()) {
                TextButton(onClick = { micOpen = true }) { Text(t("param.mic"), color = Wv.off) }
            }
            if (block != null) {
                // the ON / OFF switch lives here, where a tap cannot be confused with selecting the block
                Box(
                    Modifier.clip(RoundedCornerShape(5.dp))
                        .background(if (block.on) Wv.menu.getOrElse(block.menu) { Wv.dim } else Wv.raised)
                        .border(1.dp, if (block.on) Wv.menu.getOrElse(block.menu) { Wv.dim } else Wv.borderOff,
                            RoundedCornerShape(5.dp))
                        .clickable { state.toggleBlock(block.slot) }
                        .padding(horizontal = 10.dp, vertical = 4.dp),
                ) {
                    Text(if (block.on) t("param.on") else t("param.off"), color = if (block.on) Wv.bg else Wv.off,
                        style = MaterialTheme.typography.labelSmall)
                }
            }
        }
        if (micOpen) {
            ModalBottomSheet(
                onDismissRequest = { micOpen = false },
                sheetState = rememberModalBottomSheetState(skipPartiallyExpanded = true),
                containerColor = Wv.surface, contentColor = Wv.text) {
                Column(Modifier.fillMaxWidth().padding(16.dp)) {
                    Text(tr("Microfone do gabinete"), style = MaterialTheme.typography.headlineMedium)
                    Text(tr("O Microfone A, o Microfone B e a mistura entre eles."), color = Wv.label,
                        style = MaterialTheme.typography.bodySmall)
                    Spacer(Modifier.height(8.dp))
                    Column(Modifier.heightIn(max = 420.dp).verticalScroll(rememberScrollState())) {
                        micParams.forEach { p ->
                            val idx = state.params.indexOfFirst { it.k == p.k }
                            if (idx >= 0) key(p.k) { ParamRow(idx, state) }
                        }
                    }
                    TextButton(onClick = { micOpen = false }, modifier = Modifier.fillMaxWidth()) { Text(tr("Fechar")) }
                }
            }
        }
        if (block == null || state.params.isEmpty()) {
            Box(Modifier.fillMaxSize(), contentAlignment = Alignment.Center) {
                Text(
                    when {
                        block == null -> tr("Toque num bloco para ver os parâmetros")
                        state.paramsFailed -> tr("Não foi possível ler os parâmetros deste bloco")
                        else -> tr("Lendo os parâmetros…")
                    },
                    color = Wv.off, style = MaterialTheme.typography.bodySmall,
                )
            }
        } else {
            Column(Modifier.fillMaxSize().verticalScroll(rememberScrollState()).padding(horizontal = 14.dp, vertical = 4.dp)) {
                state.params.forEachIndexed { i, p -> key(p.k) { ParamRow(i, state) } }
                Spacer(Modifier.height(16.dp))
            }
        }
    }
}

@Composable
private fun ParamRow(index: Int, state: PedalState) {
    // Read directly from state on every recomposition instead of caching in a local val,
    // so the text and slider reflect the latest value during drag (Compose's Slider has
    // internal drag state that can mask prop updates when value is captured once).
    val p = state.params[index]
    val liveValue = state.params[index].value
    Column(Modifier.fillMaxWidth().padding(vertical = 5.dp)) {
        Row(verticalAlignment = Alignment.CenterVertically) {
            Text(p.name, color = Wv.label, style = MaterialTheme.typography.bodyMedium,
                maxLines = 1, overflow = TextOverflow.Ellipsis, modifier = Modifier.weight(1f))
            if (state.canScenes) {
                val slot = state.selectedSlot
                Box(
                    Modifier.padding(end = 8.dp).clip(RoundedCornerShape(4.dp))
                        .border(1.dp, if (p.scene) Wv.accent else Wv.borderOff, RoundedCornerShape(4.dp))
                        .clickable { if (slot != null) state.sceneParam(slot, p.k) }
                        .padding(horizontal = 5.dp, vertical = 2.dp),
                ) {
                    Text(if (p.scene) t("param.scene_on") else t("param.scene_off"), color = if (p.scene) Wv.accent else Wv.off,
                        style = MaterialTheme.typography.labelSmall)
                }
            }
            Text(p.text.ifBlank { formatValue(liveValue, p) }, color = Wv.text,
                style = MaterialTheme.typography.bodyMedium, fontFamily = Wv.mono)
        }
        if (p.options.isNotEmpty()) {
            var open by remember(p.k) { mutableStateOf(false) }
            val optIndex = (liveValue - p.min).let { if (p.step > 0f) (it / p.step).roundToInt() else it.roundToInt() }
                .coerceIn(0, p.options.lastIndex)
            Box {
                OutlinedButton(onClick = { open = true }, shape = RoundedCornerShape(7.dp),
                    contentPadding = PaddingValues(horizontal = 10.dp, vertical = 4.dp)) {
                    Text(p.options.getOrNull(optIndex) ?: p.text, color = Wv.text,
                        style = MaterialTheme.typography.bodyMedium)
                }
                DropdownMenu(expanded = open, onDismissRequest = { open = false }, containerColor = Wv.raised) {
                    p.options.forEachIndexed { i, name ->
                        DropdownMenuItem(text = { Text(name, color = if (i == optIndex) Wv.accent else Wv.text) },
                            onClick = { open = false; state.setParam(p.k, p.min + i * p.step) })
                    }
                }
            }
        } else if (p.min == 0f && p.max == 1f && p.step == 1f) {
            Switch(checked = liveValue > 0.5f, onCheckedChange = { state.setParam(p.k, if (it) 1f else 0f) },
                colors = SwitchDefaults.colors(checkedThumbColor = Wv.bg, checkedTrackColor = Wv.accent))
        } else Slider(
            value = liveValue.coerceIn(p.min, p.max),
            onValueChange = { state.drag(true); state.setParam(p.k, it) },
            onValueChangeFinished = {
                state.drag(false)
                // the pedal steps the value; snap so the readout matches what it will take (no tick marks on the track)
                if (p.step > 0f) {
                    val cur = state.params[index].value
                    val snapped = (p.min + ((cur - p.min) / p.step).roundToInt() * p.step).coerceIn(p.min, p.max)
                    if (snapped != cur) state.setParam(p.k, snapped)
                }
                // re-read params from the pedal once after drag ends so the UI shows the real
                // quantized value (e.g. 45 vs 51). Done here, not inside setParam, to avoid a
                // Compose recomposition feedback loop that causes oscillation.
                state.syncParams()
            },
            valueRange = p.min..p.max,
            steps = 0,
            colors = SliderDefaults.colors(
                thumbColor = Wv.accent,
                activeTrackColor = Wv.accent,
                inactiveTrackColor = Wv.track,
            ),
        )
    }
}

private fun formatValue(v: Float, p: Param): String =
    if (p.step >= 1f) v.roundToInt().toString() else String.format("%.1f", v)

@Composable
fun PresetsScreen(session: PedalSession, state: PedalState) {
    var dialog by remember { mutableStateOf<Pair<String, PresetEntry>?>(null) }
    val context = androidx.compose.ui.platform.LocalContext.current
    val scope = rememberCoroutineScope()
    var busy by remember { mutableStateOf(false) }
    var message by remember { mutableStateOf<String?>(null) }
    var restoring by remember { mutableStateOf<ByteArray?>(null) }
    var packFile by remember { mutableStateOf<Pair<Int, String>?>(null) }
    var packError by remember { mutableStateOf<String?>(null) }
    var packTarget by remember { mutableStateOf(0) }
    var menu by remember { mutableStateOf(false) }
    var favoritesOpen by remember { mutableStateOf(false) }
    var detail by remember { mutableStateOf<PresetEntry?>(null) }
    var filter by remember { mutableStateOf("") }
    val save = rememberSaveFile("waveod presets.wvbak", "application/zip") { uri ->
        busy = true
        scope.launch(Dispatchers.IO) {
            try {
                val built = com.pedrocamargo.waveod.app.bridge.BackupArchive.build(session)
                context.contentResolver.openOutputStream(uri, "wt")?.use { it.write(built.data) }
                withContext(Dispatchers.Main) {
                    busy = false; message = "Backup: ${built.presets} presets" + if (built.global) " + tabela global" else ""
                }
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { busy = false; message = e.message }
            }
        }
    }
    val savePack = rememberSaveFile("preset.wvpack", "application/zip") { uri ->
        busy = true
        scope.launch(Dispatchers.IO) {
            try {
                val (bytes, _) = session.exportPack(packTarget)
                context.contentResolver.openOutputStream(uri, "wt")?.use { it.write(bytes) }
                withContext(Dispatchers.Main) { busy = false; message = "Pack exportado" }
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { busy = false; message = e.message }
            }
        }
    }
    val pickPack = rememberFilePicker(arrayOf("*/*")) { p ->
        busy = true
        packError = null
        scope.launch(Dispatchers.IO) {
            try {
                withContext(Dispatchers.Main) {
                    packFile = packTarget to p.path
                    busy = false
                }
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { packError = e.message; busy = false }
            }
        }
    }
    val pickBackup = rememberFilePicker(arrayOf("*/*")) { p ->
        scope.launch(Dispatchers.IO) {
            try {
                val bytes = java.io.File(p.path).readBytes()
                withContext(Dispatchers.Main) { restoring = bytes }
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { message = e.message }
            }
        }
    }
    Column(Modifier.fillMaxSize()) {
        ScreenHeader(t("title.presets"), t("presets.count").format(state.presets.size)) {
            TextButton(onClick = {
                state.controlsIndex = null
                state.controlsGlobal = true
                state.controlsOpen = true
            }) { Text(t("presets.controls_global")) }
            TextButton(onClick = { favoritesOpen = true }) { Text(t("presets.favorites")) }
            Box {
                TextButton(onClick = { menu = true }) { Text(t("presets.data")) }
                DropdownMenu(expanded = menu, onDismissRequest = { menu = false }, containerColor = Wv.raised) {
                    DropdownMenuItem(text = { Text(t("presets.backup")) }, onClick = { menu = false; save() })
                    DropdownMenuItem(text = { Text(t("presets.restore")) }, onClick = { menu = false; pickBackup() })
                    DropdownMenuItem(text = { Text(t("presets.export_pack")) }, onClick = {
                        menu = false; packTarget = state.rig?.index ?: 0; savePack()
                    })
                    DropdownMenuItem(text = { Text(t("presets.import_pack")) }, onClick = {
                        menu = false; packTarget = state.rig?.index ?: 0; pickPack()
                    })
                }
            }
        }
        OutlinedTextField(
            value = filter, onValueChange = { filter = it },
            singleLine = true, placeholder = { Text(tr("Buscar por nome ou banco")) },
            modifier = Modifier.fillMaxWidth().padding(horizontal = 16.dp, vertical = 8.dp),
        )
        if (state.presets.isEmpty()) {
            Box(Modifier.fillMaxSize(), contentAlignment = Alignment.Center) { Text(tr("Lendo presets…"), color = Wv.label) }
        } else {
            val q = filter.trim().lowercase()
            val shown = state.presets.filter {
                q.isEmpty() || it.name.lowercase().contains(q) || PresetCodec.label(it.index).lowercase().contains(q)
            }
            LazyColumn(Modifier.fillMaxSize()) {
                if (shown.isEmpty()) item { Text(tr("Nenhum preset para “%s”.").format(filter), color = Wv.off,
                    style = MaterialTheme.typography.bodyMedium, modifier = Modifier.padding(20.dp)) }
                items(shown, key = { it.index }) { p ->
                    PresetRow(p, state,
                        onDetails = { detail = p },
                        onRename = { dialog = "rename" to p },
                        onCopy = { dialog = "copy" to p },
                        onMove = { dialog = "move" to p },
                        onDuplicate = {
                            val target = state.presets.firstOrNull { it.place == 2 && it.index != p.index }?.index
                            if (target == null) message = "Não há preset vazio para duplicar"
                            else {
                                busy = true
                                scope.launch(Dispatchers.IO) {
                                    try {
                                        session.copy(p.index, target)
                                        val list = session.presets()
                                        withContext(Dispatchers.Main) { state.presets = list; busy = false; message = "Duplicado em ${PresetCodec.label(target)}" }
                                    } catch (e: Exception) {
                                        withContext(Dispatchers.Main) { busy = false; message = e.message }
                                    }
                                }
                            }
                        })
                }
            }
        }
    }
    detail?.let { p ->
        PresetDetailSheet(session, state, p, onClose = { detail = null }, onControls = {
            detail = null
            state.controlsIndex = p.index
            state.controlsGlobal = false
            state.controlsOpen = true
        })
    }
    if (busy) {
        Row(Modifier.fillMaxWidth().background(Wv.surface).padding(horizontal = 16.dp, vertical = 6.dp),
            verticalAlignment = Alignment.CenterVertically) {
            CircularProgressIndicator(Modifier.size(14.dp), color = Wv.accent, strokeWidth = 2.dp)
            Spacer(Modifier.width(8.dp))
            Text(tr("Lendo o backup…"), color = Wv.label, style = MaterialTheme.typography.bodySmall)
        }
    }
    message?.let {
        Row(Modifier.fillMaxWidth().background(Wv.surface).padding(horizontal = 16.dp, vertical = 6.dp),
            verticalAlignment = Alignment.CenterVertically) {
            Text(it, color = Wv.ok, style = MaterialTheme.typography.bodySmall, modifier = Modifier.weight(1f))
            TextButton(onClick = { message = null }) { Text("OK") }
        }
    }
    restoring?.let { bytes ->
        AlertDialog(
            onDismissRequest = { restoring = null },
            title = { Text(t("restore.title")) },
            text = { Text(t("restore.text")) },
            confirmButton = {
                TextButton(onClick = {
                    restoring = null
                    busy = true
                    scope.launch(Dispatchers.IO) {
                        try {
                            val n = com.pedrocamargo.waveod.app.bridge.BackupArchive.restore(session, bytes)
                            withContext(Dispatchers.Main) { busy = false; message = "$n presets restaurados" }
                            state.refreshAll()
                        } catch (e: Exception) {
                            withContext(Dispatchers.Main) { busy = false; message = e.message }
                        }
                    }
                }) { Text(t("restore.confirm"), color = Wv.accent) }
            },
            dismissButton = { TextButton(onClick = { restoring = null }) { Text(tr("Cancelar")) } },
            containerColor = Wv.surface, textContentColor = Wv.text, titleContentColor = Wv.text,
        )
    }
    if (favoritesOpen) FavoritesSheet(session, state, onClose = { favoritesOpen = false })
    packFile?.let { (target, path) ->
        PackSheet(session, state, target, path, onClose = { packFile = null }) { message = "Pack importado" }
    }
    packError?.let {
        AlertDialog(onDismissRequest = { packError = null }, title = { Text(tr("Pack")) }, text = { Text(it) },
            confirmButton = { TextButton(onClick = { packError = null }) { Text(tr("Fechar")) } },
            containerColor = Wv.surface, textContentColor = Wv.text, titleContentColor = Wv.text)
    }
    dialog?.let { pair ->
        val action = pair.first
        val item = pair.second
        var text by remember(action, item.index) { mutableStateOf(if (action == "rename") item.name else "") }
        AlertDialog(
            onDismissRequest = { dialog = null },
            title = {
                Text(when (action) {
                    "rename" -> t("preset.rename_title"); "copy" -> t("preset.copy_title"); else -> t("preset.move_title")
                })
            },
            text = {
                OutlinedTextField(
                    value = text,
                    onValueChange = { text = it.take(if (action == "rename") 17 else 3) },
                    label = { Text(if (action == "rename") t("preset.name") else t("preset.dest")) },
                    singleLine = true,
                )
            },
            confirmButton = {
                TextButton(onClick = {
                    if (action == "rename" && text.isNotBlank()) state.renamePreset(item.index, text.trim())
                    else if (action != "rename") {
                        val dst = text.toIntOrNull()?.minus(1)
                        if (dst != null && dst in 0 until 240) {
                            if (action == "copy") state.copyPreset(item.index, dst) else state.movePreset(item.index, dst)
                        }
                    }
                    dialog = null
                }) { Text(if (action == "rename") t("preset.save") else "OK") }
            },
            dismissButton = { TextButton(onClick = { dialog = null }) { Text(tr("Cancelar")) } },
            containerColor = Wv.surface, textContentColor = Wv.text, titleContentColor = Wv.text,
        )
    }
}

private fun JsonObject.jInt(k: String): Int = (this[k] as? JsonPrimitive)?.contentOrNull?.toIntOrNull() ?: 0
private fun JsonObject.jStr(k: String): String = (this[k] as? JsonPrimitive)?.contentOrNull.orEmpty()

/** The preset's details as waveod Studio's PresetDetail: its chain, scenes, controls and modulators. */
@OptIn(ExperimentalMaterial3Api::class)
@Composable
private fun PresetDetailSheet(
    session: PedalSession, state: PedalState, p: PresetEntry,
    onClose: () -> Unit, onControls: () -> Unit,
) {
    var info by remember { mutableStateOf<JsonObject?>(null) }
    var error by remember { mutableStateOf<String?>(null) }
    LaunchedEffect(p.index) {
        try {
            info = withContext(Dispatchers.IO) { session.controls(p.index) }
        } catch (e: Exception) {
            error = e.message
        }
    }
    ModalBottomSheet(onDismissRequest = onClose, containerColor = Wv.surface, contentColor = Wv.text) {
        Column(Modifier.fillMaxWidth().padding(horizontal = 20.dp).padding(bottom = 24.dp)) {
            Text(PresetCodec.label(p.index), color = Wv.accent, style = MaterialTheme.typography.labelLarge)
            Text(p.name.ifBlank { "—" }, style = MaterialTheme.typography.headlineMedium, maxLines = 1,
                overflow = TextOverflow.Ellipsis)
            Text(
                when (p.place) { 0 -> "waveod"; 1 -> "original"; else -> tr("vazio") } +
                    if (state.rig?.index == p.index) " · " + tr("ATUAL") else "",
                color = Wv.label, style = MaterialTheme.typography.bodySmall,
            )
            val c = info
            if (c == null) {
                Spacer(Modifier.height(14.dp))
                if (error != null) Text(error!!, color = Wv.error, style = MaterialTheme.typography.bodySmall)
                else Row(verticalAlignment = Alignment.CenterVertically) {
                    CircularProgressIndicator(Modifier.size(16.dp), color = Wv.accent, strokeWidth = 2.dp)
                    Spacer(Modifier.width(8.dp)); Text(tr("Lendo o preset…"), color = Wv.label,
                        style = MaterialTheme.typography.bodySmall)
                }
            } else {
                val blocks: List<JsonObject> =
                    ((c["blocks"] as? JsonArray) ?: JsonArray(emptyList())).map { it.jsonObject }
                val scenes = (c["scenes"] as? JsonArray)?.map { (it as? JsonPrimitive)?.content.orEmpty() } ?: emptyList()
                val mods = (c["mods"] as? JsonArray)?.filter {
                    ((it as? JsonObject)?.get("type") as? JsonPrimitive)?.content != "off"
                }?.size ?: 0
                Spacer(Modifier.height(14.dp))
                Text(tr("CADEIA · %d blocos").format(blocks.size), color = Wv.off, style = MaterialTheme.typography.labelSmall)
                Column(Modifier.padding(top = 4.dp)) {
                    blocks.forEach { b ->
                        Row(Modifier.fillMaxWidth().padding(vertical = 2.dp), verticalAlignment = Alignment.CenterVertically) {
                            Box(Modifier.size(7.dp).clip(CircleShape).background(
                                Wv.menu.getOrElse(b.jInt("menu")) { Wv.dim }))
                            Spacer(Modifier.width(8.dp))
                            Text(b.jStr("name"), color = Wv.text, style = MaterialTheme.typography.bodyMedium,
                                maxLines = 1, overflow = TextOverflow.Ellipsis)
                        }
                    }
                }
                Spacer(Modifier.height(12.dp))
                Text(tr("CENAS"), color = Wv.off, style = MaterialTheme.typography.labelSmall)
                Text(scenes.mapIndexed { i, n -> "C${i + 1} " + n.ifBlank { "—" } }.joinToString("   "),
                    color = Wv.text, style = MaterialTheme.typography.bodySmall)
                Spacer(Modifier.height(12.dp))
                Text(tr("CONTROLES"), color = Wv.off, style = MaterialTheme.typography.labelSmall)
                Text(
                    tr(if (c["own"] == JsonPrimitive(true)) "tabela própria" else "usa a tabela global") +
                        " · " + tr("%d modulador(es)").format(mods),
                    color = Wv.text, style = MaterialTheme.typography.bodySmall,
                )
                Spacer(Modifier.height(18.dp))
                Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                    Button(onClick = { onClose(); state.loadPreset(p.index) }, modifier = Modifier.weight(1f),
                        shape = RoundedCornerShape(8.dp)) { Text(t("common.load"), maxLines = 1) }
                    OutlinedButton(onClick = onControls, modifier = Modifier.weight(1f),
                        shape = RoundedCornerShape(8.dp)) { Text(t("bar.controls"), maxLines = 1) }
                }
            }
            Spacer(Modifier.height(10.dp))
            TextButton(onClick = onClose, modifier = Modifier.fillMaxWidth()) { Text(tr("Fechar")) }
        }
    }
}

@Composable
private fun PresetRow(p: PresetEntry, state: PedalState, onDetails: () -> Unit, onRename: () -> Unit,
                      onCopy: () -> Unit, onMove: () -> Unit, onDuplicate: () -> Unit) {
    val live = state.rig?.index == p.index
    var menu by remember { mutableStateOf(false) }
    Row(
        Modifier.fillMaxWidth()
            .background(if (live) Wv.raised else Color.Transparent)
            .clickable { state.loadPreset(p.index) }
            .padding(start = 16.dp, top = 4.dp, end = 4.dp, bottom = 4.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Text(PresetCodec.label(p.index), color = if (live) Wv.accent else Wv.label,
            style = MaterialTheme.typography.titleMedium, modifier = Modifier.width(48.dp))
        Column(Modifier.weight(1f).padding(vertical = 7.dp)) {
            Text(p.name, color = if (p.place == 2) Wv.off else Wv.text, style = MaterialTheme.typography.titleMedium,
                maxLines = 1, overflow = TextOverflow.Ellipsis)
            Text(
                when (p.place) { 0 -> "waveod"; 1 -> "original"; else -> tr("vazio") } + if (live) " · " + tr("ATUAL") else "",
                color = if (live) Wv.accent else Wv.off, style = MaterialTheme.typography.bodySmall,
            )
        }
        Box {
            IconButton(onClick = { menu = true }) { Icon(Icons.Outlined.MoreVert, "Ações", tint = Wv.off) }
            DropdownMenu(expanded = menu, onDismissRequest = { menu = false }, containerColor = Wv.raised) {
                DropdownMenuItem(text = { Text(t("common.details")) }, onClick = { menu = false; onDetails() })
                DropdownMenuItem(text = { Text(t("common.load")) }, onClick = { menu = false; state.loadPreset(p.index) })
                DropdownMenuItem(text = { Text(t("common.rename")) }, onClick = { menu = false; onRename() })
                DropdownMenuItem(text = { Text(t("row.copy_to")) }, onClick = { menu = false; onCopy() })
                DropdownMenuItem(text = { Text(t("row.move_to")) }, onClick = { menu = false; onMove() })
                DropdownMenuItem(text = { Text(t("common.duplicate")) }, onClick = { menu = false; onDuplicate() })
                DropdownMenuItem(text = { Text(t("bar.controls")) }, onClick = {
                    menu = false
                    state.controlsIndex = p.index
                    state.controlsGlobal = false
                    state.controlsOpen = true
                })
            }
        }
    }
    HorizontalDivider(color = Wv.line.copy(alpha = 0.45f))
}

@OptIn(ExperimentalMaterial3Api::class)
@Composable
private fun BlockBrowser(state: PedalState, onClose: () -> Unit) {
    val scope = rememberCoroutineScope()
    var menu by remember { mutableIntStateOf(0) }
    var items by remember { mutableStateOf<List<com.pedrocamargo.waveod.core.protocol.CatalogItem>>(emptyList()) }
    var loading by remember { mutableStateOf(true) }
    LaunchedEffect(menu) {
        loading = true
        try {
            val list = withContext(Dispatchers.IO) { state.catalog(menu) }
            items = list
        } catch (_: Exception) {
        }
        loading = false
    }
    ModalBottomSheet(onDismissRequest = onClose, containerColor = Wv.surface, contentColor = Wv.text) {
        Column(Modifier.fillMaxWidth().padding(16.dp)) {
            Text(if (state.selectedSlot != null) "Trocar o bloco" else "Adicionar bloco",
                style = MaterialTheme.typography.headlineMedium)
            Spacer(Modifier.height(8.dp))
            LazyRow(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                items(13) { i ->
                    val on = menu == i
                    Box(Modifier.clip(RoundedCornerShape(6.dp))
                        .background(if (on) Wv.accent else Wv.raised)
                        .clickable { menu = i }
                        .padding(horizontal = 9.dp, vertical = 5.dp)) {
                        Text(Wv.menuNames.getOrElse(i) { "" }, color = if (on) Wv.accentInk else Wv.label,
                            style = MaterialTheme.typography.labelSmall)
                    }
                }
            }
            Spacer(Modifier.height(8.dp))
            if (loading) Box(Modifier.fillMaxWidth().height(120.dp), contentAlignment = Alignment.Center) {
                CircularProgressIndicator(color = Wv.accent)
            } else {
                LazyColumn(Modifier.height(300.dp)) {
                    items(items, key = { it.id }) { item ->
                        Row(Modifier.fillMaxWidth().clickable {
                            state.chooseModel(menu, item.index) { onClose() }
                        }.padding(vertical = 9.dp), verticalAlignment = Alignment.CenterVertically) {
                            Box(Modifier.size(8.dp).clip(CircleShape)
                                .background(Wv.menu.getOrElse(menu) { Wv.dim }))
                            Spacer(Modifier.width(10.dp))
                            Column(Modifier.weight(1f)) {
                                Text(item.name, color = Wv.text, style = MaterialTheme.typography.titleMedium)
                                Text(item.type, color = Wv.label, style = MaterialTheme.typography.bodySmall)
                            }
                        }
                        HorizontalDivider(color = Wv.line.copy(alpha = 0.4f))
                    }
                }
            }
        }
    }
}

@Composable
private fun MoveDialog(state: PedalState, rig: Rig, onClose: () -> Unit) {
    val lanes = rig.lanes?.rows ?: 2
    var text by remember { mutableStateOf("") }
    var insert by remember { mutableStateOf(false) }
    val cell = text.toIntOrNull()?.minus(1)?.takeIf { it in 0 until lanes * 6 }
    val point = if (insert && cell != null)
        com.pedrocamargo.waveod.core.protocol.Chain.insertPoint(
            rig.route.mode, rig.route.split, rig.route.merge, rig.lanes?.cells, cell,
        ) else null
    AlertDialog(
        onDismissRequest = onClose,
        title = { Text(tr("Mover ou inserir")) },
        text = {
            Column {
                Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                    listOf(false to "Mover", true to "Inserir").forEach { (v, label) ->
                        val on = insert == v
                        Box(Modifier.clip(RoundedCornerShape(6.dp))
                            .background(if (on) Wv.accent else Wv.raised)
                            .clickable { insert = v }
                            .padding(horizontal = 10.dp, vertical = 5.dp)) {
                            Text(label, color = if (on) Wv.accentInk else Wv.label,
                                style = MaterialTheme.typography.labelSmall)
                        }
                    }
                }
                Spacer(Modifier.height(8.dp))
                OutlinedTextField(value = text, onValueChange = { text = it.take(2) },
                    label = { Text(if (insert) "Inserir antes da célula (1–${lanes * 6})" else "Célula de destino (1–${lanes * 6})") },
                    singleLine = true)
                if (insert) {
                    Spacer(Modifier.height(6.dp))
                    Text(
                        point?.let { (lane, at) -> "Vai para ${com.pedrocamargo.waveod.core.protocol.Chain.laneName(lane)}, posição ${at + 1}" }
                            ?: "Escolha a célula que vai ficar depois do bloco",
                        color = Wv.off, style = MaterialTheme.typography.bodySmall,
                    )
                } else {
                    Spacer(Modifier.height(6.dp))
                    Text(tr("Se a célula estiver ocupada, os dois blocos trocam."), color = Wv.off,
                        style = MaterialTheme.typography.bodySmall)
                }
            }
        },
        confirmButton = {
            TextButton(onClick = {
                val c = cell
                val slot = state.selectedSlot
                if (c != null && slot != null) {
                    if (insert && point != null) state.insertBlock(slot, point.first, point.second)
                    else state.moveBlock(slot, c)
                }
                onClose()
            }, enabled = cell != null && state.selectedSlot != null) { Text(if (insert) "Inserir" else "Mover") }
        },
        dismissButton = { TextButton(onClick = onClose) { Text(tr("Cancelar")) } },
        containerColor = Wv.surface, textContentColor = Wv.text, titleContentColor = Wv.text,
    )
}

@Composable
fun PedalScreen(
    session: PedalSession,
    state: PedalState,
    onReamp: () -> Unit = {},
    onLevel: () -> Unit = {},
) {
    val info = state.info
    val latency = state.latency
    val scope = rememberCoroutineScope()
    var fw by remember { mutableStateOf<Pair<String, JsonObject>?>(null) }
    var latencyRoute by remember { mutableStateOf(3) }
    val pickFw = rememberFilePicker(arrayOf("*/*")) { p ->
        scope.launch(Dispatchers.IO) {
            try {
                val info = session.firmwareInfo(p.path)
                withContext(Dispatchers.Main) { fw = p.path to info }
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { state.firmwareError = e.message }
            }
        }
    }
    Column(Modifier.fillMaxSize()) {
        ScreenHeader(t("title.pedal"), tr("Memória, flash e firmware")) {
            OutlinedButton(onClick = onReamp, shape = RoundedCornerShape(7.dp)) { Text(tr("Reamp")) }
            OutlinedButton(onClick = onLevel, shape = RoundedCornerShape(7.dp)) { Text(tr("Level")) }
        }
        Column(Modifier.weight(1f).verticalScroll(rememberScrollState()).padding(16.dp)) {
        Card2 {
            if (info == null) {
                Text(tr("Lendo o pedal…"), color = Wv.label)
            } else {
                val store = (info["store"] as? JsonObject)?.let { s ->
                    tr("setores %d · usados %d · livres %d").format(
                        s.num("sectors"), s.num("sectors") - s.num("free"), s.num("free"))
                } ?: ""
                Key("Modelo", info.str("name"))
                Key("Firmware", "waveod ${info.str("version")}")
                Key("Protocolo", info.int("protocol").toString())
                Key("Preset ativo", PresetCodec.label(info.int("active")))
                Key("Presets", tr("%d waveod · %d originais · %d vazios").format(
                    info.int("own"), info.int("original"), info.int("vacant")))
                if (store.isNotEmpty()) Key("Memória", store)
            }
        }
        SectionTitle(tr("Flash"))
        Card2 {
            var dumpBusy by remember { mutableStateOf(false) }
            var dumpMsg by remember { mutableStateOf<String?>(null) }
            val ctx = androidx.compose.ui.platform.LocalContext.current
            val saveDump = rememberSaveFile("waveod-flash.bin", "application/octet-stream") { uri ->
                dumpBusy = true
                scope.launch(Dispatchers.IO) {
                    try {
                        val bytes = session.dump(0, 0x800000)
                        ctx.contentResolver.openOutputStream(uri, "wt")?.use { it.write(bytes) }
                        withContext(Dispatchers.Main) { dumpBusy = false; dumpMsg = "Dump de 8 MB gravado" }
                    } catch (e: Exception) {
                        withContext(Dispatchers.Main) { dumpBusy = false; dumpMsg = e.message }
                    }
                }
            }
            Row(verticalAlignment = Alignment.CenterVertically) {
                Text(tr("Cópia somente leitura dos 8 MB do flash."), color = Wv.label,
                    style = MaterialTheme.typography.bodyMedium, modifier = Modifier.weight(1f))
                OutlinedButton(onClick = { saveDump() }, enabled = !dumpBusy, shape = RoundedCornerShape(7.dp)) {
                    if (dumpBusy) CircularProgressIndicator(Modifier.size(16.dp), color = Wv.accent, strokeWidth = 2.dp)
                    else Text(tr("Dump de 8 MB"))
                }
            }
            dumpMsg?.let { Text(it, color = Wv.ok, style = MaterialTheme.typography.bodySmall) }
        }
        SectionTitle(tr("Firmware"))
        Card2 {
            val selected = fw
            if (selected == null) {
                Text(tr("Nenhum .bin escolhido. O update faz backup dos presets e restaura depois."), color = Wv.label,
                    style = MaterialTheme.typography.bodyMedium)
                Spacer(Modifier.height(10.dp))
                OutlinedButton(onClick = { pickFw() }, shape = RoundedCornerShape(7.dp)) { Text(tr("Escolher firmware .bin")) }
            } else {
                val (path, fi) = selected
                Key("Arquivo", (fi["file"] as? JsonPrimitive)?.content ?: path.substringAfterLast('/'))
                Key("Versão", (fi["version"] as? JsonPrimitive)?.content ?: "")
                Key("Tamanho", "${((fi["size"] as? JsonPrimitive)?.content?.toLongOrNull() ?: 0L) / 1024} KB")
                Spacer(Modifier.height(10.dp))
                Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                    Button(onClick = {
                        state.updateFirmware(path)
                    }, enabled = !state.firmwareBusy, shape = RoundedCornerShape(7.dp)) {
                        if (state.firmwareBusy) CircularProgressIndicator(Modifier.size(16.dp), color = Wv.accentInk, strokeWidth = 2.dp)
                        else Text(tr("Gravar no pedal"))
                    }
                    OutlinedButton(onClick = { if (state.firmwareBusy) state.cancelFirmware() else fw = null },
                        shape = RoundedCornerShape(7.dp)) {
                        Text(if (state.firmwareBusy) "Cancelar gravação" else "Cancelar")
                    }
                }
                if (state.firmwareBusy) Text(tr("Gravando e restaurando os presets… não desconecte o pedal."), color = Wv.accent,
                    style = MaterialTheme.typography.bodySmall, modifier = Modifier.padding(top = 8.dp))
            }
            state.firmwareResult?.let {
                Spacer(Modifier.height(8.dp))
                Text(tr("Firmware %s gravado em %s s.").format(it["version"]?.jsonPrimitive?.content ?: "", it["seconds"]?.jsonPrimitive?.content ?: "?"),
                    color = Wv.ok, style = MaterialTheme.typography.bodyMedium)
            }
            state.firmwareError?.let {
                Spacer(Modifier.height(8.dp))
                Text(it, color = Wv.error, style = MaterialTheme.typography.bodySmall)
            }
        }
        SectionTitle(tr("Latência"))
        Card2 {
            Row(verticalAlignment = Alignment.CenterVertically) {
                Text(
                    latency?.let { "${"%.2f".format(it.dbl("ms"))} ms · ${it.str("status_text")}" } ?: "sem medição",
                    color = if (latency != null) Wv.text else Wv.label, style = MaterialTheme.typography.bodyLarge,
                    modifier = Modifier.weight(1f),
                )
                OutlinedButton(onClick = { state.measureLatency() }, shape = RoundedCornerShape(7.dp)) {
                    Text(tr("Medir"))
                }
            }
        }
        }
    }
}

@Composable
private fun Card2(content: @Composable () -> Unit) {
    Column(
        Modifier.fillMaxWidth().clip(RoundedCornerShape(10.dp)).background(Wv.surface)
            .border(1.dp, Wv.line, RoundedCornerShape(10.dp)).padding(16.dp),
    ) { content() }
}

@Composable
private fun Key(label: String, value: String) {
    Row(Modifier.fillMaxWidth().padding(vertical = 4.dp)) {
        Text(tr(label), color = Wv.label, style = MaterialTheme.typography.bodyMedium, modifier = Modifier.width(120.dp))
        Text(value, color = Wv.text, style = MaterialTheme.typography.bodyLarge)
    }
}

private fun JsonObject.str(key: String): String = (this[key] as? JsonPrimitive)?.content ?: ""
private fun JsonObject.int(key: String): Int = (this[key] as? JsonPrimitive)?.int ?: 0
private fun JsonObject.num(key: String): Int = (this[key] as? JsonPrimitive)?.int ?: 0
private fun JsonObject.dbl(key: String): Double = (this[key] as? JsonPrimitive)?.content?.toDoubleOrNull() ?: 0.0

/** The routing's lanes (protocol 18): each row's source and destination, levels and pan, as the MOD's Dual L/R. */
@OptIn(ExperimentalMaterial3Api::class)
@Composable
private fun RoutingSheet(state: PedalState, rig: Rig, onClose: () -> Unit) {
    val lanes = rig.lanes
    val rowIn = listOf(0 to "Ligado", 1 to "IN", 2 to "Retorno", 3 to "Aux", 4 to "Split")
    val rowOut = listOf(0 to "Ligado", 1 to "Out", 2 to "Send", 3 to "Merge")
    val srcNames = listOf("Desligado", "Anterior", "IN", "Retorno", "Aux", "Split")
    val dstNames = listOf("Próxima", "Out", "Send", "Merge")
    ModalBottomSheet(onDismissRequest = onClose, containerColor = Wv.surface, contentColor = Wv.text) {
        Column(Modifier.fillMaxWidth().padding(16.dp).verticalScroll(rememberScrollState())) {
            Text(tr("Roteamento"), style = MaterialTheme.typography.headlineMedium)
            Text(if (lanes == null) "Este pedal não expõe as linhas; só o modo." else
                "${lanes.rows} linha(s) · ${if (lanes.holds) "segura" else "livre"} · o sinal pode entrar e sair por linha",
                color = Wv.label, style = MaterialTheme.typography.bodySmall)
            Spacer(Modifier.height(8.dp))
            Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                listOf(t("routing.serie"), t("routing.paralelo"), t("routing.dual")).forEachIndexed { i, label ->
                    val on = rig.route.mode == i && (lanes?.holds ?: true)
                    Box(Modifier.clip(RoundedCornerShape(6.dp))
                        .background(if (on) Wv.accent else Wv.raised)
                        .clickable { state.setRoute(i) }
                        .padding(horizontal = 10.dp, vertical = 5.dp)) {
                        Text(label, color = if (on) Wv.accentInk else Wv.label,
                            style = MaterialTheme.typography.labelSmall)
                    }
                }
            }
            if (lanes != null) {
                Spacer(Modifier.height(8.dp))
                Row(verticalAlignment = Alignment.CenterVertically) {
                    Switch(checked = lanes.rows >= 3, onCheckedChange = { state.setRow3(it) },
                        colors = SwitchDefaults.colors(checkedThumbColor = Wv.bg, checkedTrackColor = Wv.accent))
                    Spacer(Modifier.width(8.dp))
                    Column {
                        Text(tr("Terceira linha"), color = Wv.text, style = MaterialTheme.typography.bodyMedium)
                        Text(tr("Uma cópia do sinal, mixada no fim (não entra em laço)"), color = Wv.off,
                            style = MaterialTheme.typography.bodySmall)
                    }
                }
                lanes.row.take(lanes.rows).forEachIndexed { row, r ->
                    Spacer(Modifier.height(10.dp))
                    HorizontalDivider(color = Wv.line)
                    Text(tr("Linha %d").format(row + 1), color = Wv.text, style = MaterialTheme.typography.titleMedium,
                        modifier = Modifier.padding(top = 8.dp))
                    Text(tr("Começa em %s · termina em %s").format(srcNames.getOrElse(r.src) { "?" }, dstNames.getOrElse(r.dst) { "?" }),
                        color = Wv.label, style = MaterialTheme.typography.bodySmall)
                    Row(verticalAlignment = Alignment.CenterVertically, modifier = Modifier.padding(top = 6.dp)) {
                        Text(tr("Entrada"), color = Wv.label, style = MaterialTheme.typography.bodySmall,
                            modifier = Modifier.width(80.dp))
                        RoutePicker(rowIn, r.inEnd.kind, "Entrada", enabled = true) { kind ->
                            if (row == 2) state.setRowEnd(2, false, kind, r.inEnd.row, r.inEnd.col)
                            else state.setRowEnd(row, false, kind)
                        }
                    }
                    if (row == 2 && r.inEnd.kind == 4) {
                        Row(verticalAlignment = Alignment.CenterVertically) {
                            Text(tr("Copia a linha %d antes da coluna %d").format(r.inEnd.row + 1, r.inEnd.col), color = Wv.off,
                                style = MaterialTheme.typography.bodySmall, modifier = Modifier.weight(1f))
                            Row(horizontalArrangement = Arrangement.spacedBy(3.dp)) {
                                (0..6).forEach { col ->
                                    val on = r.inEnd.col == col
                                    Box(Modifier.clip(RoundedCornerShape(4.dp))
                                        .background(if (on) Wv.accent else Wv.raised)
                                        .clickable { state.setRowEnd(2, false, 4, r.inEnd.row, col) }
                                        .padding(horizontal = 6.dp, vertical = 2.dp)) {
                                        Text(col.toString(), color = if (on) Wv.accentInk else Wv.label,
                                            style = MaterialTheme.typography.labelSmall)
                                    }
                                }
                            }
                        }
                    }
                    Row(verticalAlignment = Alignment.CenterVertically, modifier = Modifier.padding(top = 4.dp)) {
                        Text(tr("Saída"), color = Wv.label, style = MaterialTheme.typography.bodySmall,
                            modifier = Modifier.width(80.dp))
                        RoutePicker(rowOut, r.outEnd.kind, "Saída", enabled = true) { kind ->
                            if (row == 2) state.setRowEnd(2, true, kind, r.outEnd.row, r.outEnd.col)
                            else state.setRowEnd(row, true, kind)
                        }
                    }
                    if (row == 2 && r.outEnd.kind == 3) {
                        Row(verticalAlignment = Alignment.CenterVertically) {
                            Text(tr("Mistura na linha %d antes da coluna %d").format(r.outEnd.row + 1, r.outEnd.col), color = Wv.off,
                                style = MaterialTheme.typography.bodySmall, modifier = Modifier.weight(1f))
                            Row(horizontalArrangement = Arrangement.spacedBy(3.dp)) {
                                (0..6).forEach { col ->
                                    val on = r.outEnd.col == col
                                    Box(Modifier.clip(RoundedCornerShape(4.dp))
                                        .background(if (on) Wv.accent else Wv.raised)
                                        .clickable { state.setRowEnd(2, true, 3, r.outEnd.row, col) }
                                        .padding(horizontal = 6.dp, vertical = 2.dp)) {
                                        Text(col.toString(), color = if (on) Wv.accentInk else Wv.label,
                                            style = MaterialTheme.typography.labelSmall)
                                    }
                                }
                            }
                        }
                    }
                    LevelSlider(tr("Nível de entrada"), r.inEnd.level, r.liveIn) { state.setJoint(12 + row, it) }
                    LevelSlider("Nível de saída", r.outEnd.level, r.liveOut) { state.setJoint(15 + row, it) }
                    LevelSlider("Pan (Out A/B)", r.outEnd.pan, r.livePan) { state.setJoint(18 + row, it) }
                }
                if (lanes.rows >= 3) {
                    Spacer(Modifier.height(10.dp))
                    Text(tr("Split e merge da terceira linha"), color = Wv.text,
                        style = MaterialTheme.typography.titleMedium)
                    lanes.joint3.forEachIndexed { i, v ->
                        LevelSlider(if (i < 3) "Split ${i + 1}" else "Merge ${i - 2}", v, true) {
                            state.setJoint(6 + i, it)
                        }
                    }
                }
            }
            Spacer(Modifier.height(10.dp))
            TextButton(onClick = onClose, modifier = Modifier.fillMaxWidth()) { Text(tr("Fechar")) }
        }
    }
}

@Composable
private fun LevelSlider(label: String, value: Int, live: Boolean, onChange: (Int) -> Unit) {
    var v by remember(value) { mutableFloatStateOf(value.toFloat()) }
    Column(Modifier.fillMaxWidth().padding(top = 4.dp)) {
        Row {
            Text(label, color = if (live) Wv.label else Wv.off, style = MaterialTheme.typography.bodySmall,
                modifier = Modifier.weight(1f))
            Text(v.roundToInt().toString(), color = Wv.text, style = MaterialTheme.typography.bodySmall,
                fontFamily = Wv.mono)
        }
        Slider(value = v, onValueChange = { v = it }, onValueChangeFinished = { onChange(v.roundToInt()) },
            valueRange = 0f..100f, enabled = live,
            colors = SliderDefaults.colors(thumbColor = Wv.accent, activeTrackColor = Wv.accent,
                inactiveTrackColor = Wv.track, disabledThumbColor = Wv.dim, disabledActiveTrackColor = Wv.dim,
                disabledInactiveTrackColor = Wv.track))
    }
}

@Composable
private fun RoutePicker(
    options: List<Pair<Int, String>>,
    current: Int,
    label: String,
    enabled: Boolean,
    onChange: (Int) -> Unit,
) {
    var open by remember { mutableStateOf(false) }
    Box {
        OutlinedButton(onClick = { open = true }, enabled = enabled, shape = RoundedCornerShape(6.dp),
            contentPadding = PaddingValues(horizontal = 10.dp, vertical = 2.dp)) {
            Text(options.firstOrNull { it.first == current }?.second ?: "—",
                style = MaterialTheme.typography.bodySmall)
        }
        DropdownMenu(expanded = open, onDismissRequest = { open = false }, containerColor = Wv.raised) {
            options.forEach { (v, name) ->
                DropdownMenuItem(text = { Text(name, color = if (v == current) Wv.accent else Wv.text) },
                    onClick = { open = false; onChange(v) })
            }
        }
    }
}

/** Volume and the preset's tempo, with a tap tempo; the global tempo belongs to GLOBAL › Presets. */
@Composable
private fun TempoDialog(state: PedalState, rig: Rig, onClose: () -> Unit) {
    var volume by remember(rig.volume) { mutableFloatStateOf(rig.volume.toFloat()) }
    var bpm by remember(rig.bpm) {
        mutableFloatStateOf((rig.bpm.takeIf { it in 40..300 } ?: rig.tempo).coerceIn(40, 300).toFloat())
    }
    var taps by remember { mutableStateOf<List<Long>>(emptyList()) }
    AlertDialog(
        onDismissRequest = onClose,
        title = { Text(tr("Tempo e volume")) },
        text = {
            Column {
                Row {
                    Text(tr("Volume"), color = Wv.label, style = MaterialTheme.typography.bodyMedium,
                        modifier = Modifier.weight(1f))
                    Text(volume.roundToInt().toString(), color = Wv.text, style = MaterialTheme.typography.bodyMedium,
                        fontFamily = Wv.mono)
                }
                Slider(value = volume, onValueChange = { volume = it }, valueRange = 0f..100f,
                    onValueChangeFinished = { state.setVolume(volume.roundToInt()) },
                    colors = SliderDefaults.colors(thumbColor = Wv.accent, activeTrackColor = Wv.accent,
                        inactiveTrackColor = Wv.track))
                Spacer(Modifier.height(6.dp))
                Row {
                    Text(tr("Tempo do preset"), color = Wv.label, style = MaterialTheme.typography.bodyMedium,
                        modifier = Modifier.weight(1f))
                    Text("${bpm.roundToInt()} BPM", color = Wv.text, style = MaterialTheme.typography.bodyMedium,
                        fontFamily = Wv.mono)
                }
                Text(
                    if (rig.globalTempo > 0) "Global: ${rig.globalTempo} BPM (manda no pedal)" else "Global desligado: vale o tempo do preset",
                    color = Wv.off, style = MaterialTheme.typography.bodySmall,
                )
                Slider(value = bpm, onValueChange = { bpm = it }, valueRange = 40f..300f,
                    onValueChangeFinished = { state.setBpm(bpm.roundToInt()) },
                    colors = SliderDefaults.colors(thumbColor = Wv.accent, activeTrackColor = Wv.accent,
                        inactiveTrackColor = Wv.track))
                Row(horizontalArrangement = Arrangement.spacedBy(8.dp), verticalAlignment = Alignment.CenterVertically) {
                    OutlinedButton(onClick = {
                        val now = System.currentTimeMillis()
                        val list = (taps + now).let { if (it.size > 6) it.takeLast(6) else it }
                        taps = list
                        if (list.size >= 2) {
                            val gaps = list.zipWithNext { a, b -> b - a }.filter { it in 120..2000 }
                            if (gaps.isNotEmpty()) {
                                val avg = gaps.average()
                                val v = (60000.0 / avg).roundToInt().coerceIn(40, 300)
                                bpm = v.toFloat()
                                state.setBpm(v)
                            }
                        }
                    }, shape = RoundedCornerShape(7.dp)) { Text(tr("TAP TEMPO")) }
                    Text(tr("%d toque(s)").format(taps.size), color = Wv.off, style = MaterialTheme.typography.bodySmall)
                }
            }
        },
        confirmButton = { TextButton(onClick = onClose) { Text(tr("Fechar")) } },
        containerColor = Wv.surface, textContentColor = Wv.text, titleContentColor = Wv.text,
    )
}

/** The four scenes: rename, copy one over another, and go back to what was saved. */
@Composable
private fun ScenesSheet(state: PedalState, rig: Rig, onClose: () -> Unit) {
    var names by remember(rig.scene.names) { mutableStateOf(rig.scene.names) }
    var copyFrom by remember { mutableStateOf(0) }
    var copyTo by remember { mutableStateOf(1) }
    AlertDialog(
        onDismissRequest = onClose,
        title = { Text(tr("Cenas")) },
        text = {
            Column(Modifier.heightIn(max = 460.dp).verticalScroll(rememberScrollState())) {
                names.forEachIndexed { i, name ->
                    Row(verticalAlignment = Alignment.CenterVertically, modifier = Modifier.padding(vertical = 3.dp)) {
                        Text("C${i + 1}", color = if (rig.scene.active == i) Wv.accent else Wv.label,
                            style = MaterialTheme.typography.titleMedium, modifier = Modifier.width(30.dp))
                        OutlinedTextField(value = name, onValueChange = { v -> names = names.toMutableList().also { it[i] = v.take(10) } },
                            singleLine = true, modifier = Modifier.weight(1f),
                            textStyle = MaterialTheme.typography.bodyMedium)
                        Spacer(Modifier.width(4.dp))
                        TextButton(onClick = { state.renameScene(i, name) }, enabled = name.isNotBlank()) { Text("OK") }
                        TextButton(onClick = { state.revertScene(i) }) { Text(tr("Voltar"), color = Wv.off) }
                    }
                }
                Spacer(Modifier.height(8.dp))
                HorizontalDivider(color = Wv.line)
                Spacer(Modifier.height(8.dp))
                Text(tr("Copiar uma cena para outra"), color = Wv.text, style = MaterialTheme.typography.bodyMedium)
                Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(4.dp)) {
                    (0..3).forEach { i ->
                        Box(Modifier.clip(RoundedCornerShape(5.dp))
                            .background(if (copyFrom == i) Wv.accent else Wv.raised)
                            .clickable { copyFrom = i }.padding(horizontal = 7.dp, vertical = 4.dp)) {
                            Text("C${i + 1}", color = if (copyFrom == i) Wv.accentInk else Wv.label,
                                style = MaterialTheme.typography.labelSmall)
                        }
                    }
                    Text("→", color = Wv.off)
                    (0..3).forEach { i ->
                        Box(Modifier.clip(RoundedCornerShape(5.dp))
                            .background(if (copyTo == i) Wv.accent else Wv.raised)
                            .clickable { copyTo = i }.padding(horizontal = 7.dp, vertical = 4.dp)) {
                            Text("C${i + 1}", color = if (copyTo == i) Wv.accentInk else Wv.label,
                                style = MaterialTheme.typography.labelSmall)
                        }
                    }
                    Spacer(Modifier.weight(1f))
                    Button(onClick = { if (copyFrom != copyTo) state.copyScene(copyFrom, copyTo) },
                        enabled = copyFrom != copyTo, shape = RoundedCornerShape(7.dp)) { Text(tr("Copiar")) }
                }
            }
        },
        confirmButton = { TextButton(onClick = onClose) { Text(tr("Fechar")) } },
        containerColor = Wv.surface, textContentColor = Wv.text, titleContentColor = Wv.text,
    )
}


/**
 * What the preset itself holds, while no block is picked: its size and routing, its volume, its tempo. The
 * controls of the preset open from here (they belong to the preset, not to a tab).
 */
@Composable
private fun PresetPanel(state: PedalState, rig: Rig, modifier: Modifier) {
    val routing = when (rig.route.mode) { 0 -> t("routing.serie"); 1 -> t("routing.paralelo"); else -> t("routing.dual") }
    Column(modifier.background(Wv.surface)) {
        HorizontalDivider(color = Wv.line)
        Row(Modifier.fillMaxWidth().padding(start = 16.dp, end = 10.dp, top = 10.dp, bottom = 10.dp),
            verticalAlignment = Alignment.CenterVertically) {
            Column(Modifier.weight(1f)) {
                Text(t("panel.blocks").format(rig.blocks.size, routing), color = Wv.text,
                    style = MaterialTheme.typography.titleMedium, maxLines = 1)
                Text(t("panel.hint"), color = Wv.off,
                    style = MaterialTheme.typography.bodySmall, maxLines = 1, overflow = TextOverflow.Ellipsis)
            }
            OutlinedButton(
                onClick = {
                    state.controlsIndex = null
                    state.controlsGlobal = false
                    state.controlsOpen = true
                },
                shape = RoundedCornerShape(7.dp),
                contentPadding = PaddingValues(horizontal = 12.dp, vertical = 6.dp),
            ) { Text(t("bar.controls"), style = MaterialTheme.typography.labelLarge, maxLines = 1) }
        }
    }
}

@Composable
private fun RouteSegmenter(mode: Int, lanes: Lanes?, onPick: (Int) -> Unit, onRow3: (Boolean) -> Unit) {
    Row(
        Modifier.clip(RoundedCornerShape(8.dp)).background(Wv.surface)
            .border(1.dp, Wv.line, RoundedCornerShape(8.dp)).padding(2.dp),
        horizontalArrangement = Arrangement.spacedBy(1.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        listOf(t("routing.serie"), t("routing.paralelo"), t("routing.dual")).forEachIndexed { i, label ->
            val on = mode == i && (lanes?.holds ?: true)
            Box(
                Modifier.heightIn(min = 34.dp).clip(RoundedCornerShape(6.dp))
                    .background(if (on) Wv.accent else Color.Transparent)
                    .clickable { onPick(i) }
                    .padding(horizontal = 12.dp, vertical = 4.dp),
                contentAlignment = Alignment.Center,
            ) {
                Text(label, color = if (on) Wv.accentInk else Wv.label,
                    style = MaterialTheme.typography.labelSmall.copy(fontSize = 11.sp), maxLines = 1)
            }
        }
        // o quarto chip do Studio (PresetBar.svelte: .row3, com 6px à esquerda): a terceira linha
        if (lanes != null) {
            Spacer(Modifier.width(6.dp))
            val on = lanes.rows >= 3
            Box(
                Modifier.heightIn(min = 34.dp).clip(RoundedCornerShape(6.dp))
                    .background(if (on) Wv.accent else Color.Transparent)
                    .clickable { onRow3(!on) }
                    .padding(horizontal = 12.dp, vertical = 4.dp),
                contentAlignment = Alignment.Center,
            ) {
                Text(t("routing.row3"), color = if (on) Wv.accentInk else Wv.label,
                    style = MaterialTheme.typography.labelSmall.copy(fontSize = 11.sp), maxLines = 1)
            }
        }
    }
}


/** the Studio's ROTEAMENTO panel: the three parameters of the selected split or merge (the third row has its own) */
@Composable
private fun JointPanel(state: PedalState, joint: Int, onClose: () -> Unit, modifier: Modifier) {
    val third = joint >= 2
    val split = joint == 0 || joint == 2
    val names = if (split) listOf("Equilíbrio", "Nível A", "Nível B")
    else listOf("Mistura", "Pan A", "Pan B")
    val base = if (third) { if (split) 6 else 9 } else if (split) 0 else 3
    Column(modifier.background(Wv.surface)) {
        HorizontalDivider(color = Wv.line)
        SectionTitle(
            when {
                third && split -> "Roteamento · Divisão · Linha 3"
                third -> "Roteamento · Junção · Linha 3"
                split -> "Roteamento · Divisão"
                else -> "Roteamento · Junção"
            },
        ) {
            TextButton(onClick = onClose) { Text(tr("Fechar"), color = Wv.off) }
        }
        Column(Modifier.verticalScroll(rememberScrollState()).padding(horizontal = 16.dp)) {
            names.forEachIndexed { i, name ->
                val current = if (third) state.rig?.lanes?.joint3?.getOrNull((base - 6) + i) ?: 50
                              else state.rig?.route?.joints?.getOrNull(base + i) ?: 50
                var v by remember(current) { mutableFloatStateOf(current.toFloat()) }
                Row(Modifier.fillMaxWidth().padding(top = 8.dp)) {
                    Text(name, color = Wv.label, style = MaterialTheme.typography.bodyMedium,
                        modifier = Modifier.weight(1f))
                    Text(v.roundToInt().toString(), color = Wv.text,
                        style = MaterialTheme.typography.bodyMedium, fontFamily = Wv.mono)
                }
                Slider(value = v, onValueChange = { v = it }, onValueChangeFinished = { state.setJoint(base + i, v.roundToInt()) },
                    valueRange = 0f..100f,
                    colors = SliderDefaults.colors(thumbColor = Wv.accent, activeTrackColor = Wv.accent,
                        inactiveTrackColor = Wv.track))
            }
            Spacer(Modifier.height(16.dp))
        }
    }
}


/** the Studio's save sheet: the name and where it goes (EDIT_NAME + EDIT_SAVE) */
@Composable
private fun SaveDialog(state: PedalState, rig: Rig, onClose: () -> Unit) {
    var name by remember(rig.index) { mutableStateOf(rig.name) }
    var dest by remember(rig.index) { mutableStateOf(rig.index.toString()) }
    val destIndex = dest.toIntOrNull()?.minus(1)?.takeIf { it in 0..239 }
    AlertDialog(
        onDismissRequest = onClose,
        title = { Text(t("save.title")) },
        text = {
            Column {
                OutlinedTextField(value = name, onValueChange = { name = it.take(17) }, singleLine = true,
                    label = { Text(t("save.name")) }, modifier = Modifier.fillMaxWidth())
                Spacer(Modifier.height(8.dp))
                OutlinedTextField(value = dest, onValueChange = { dest = it.filter { c -> c.isDigit() }.take(3) },
                    singleLine = true, label = { Text(t("save.dest")) }, modifier = Modifier.fillMaxWidth())
                Spacer(Modifier.height(6.dp))
                Text(
                    destIndex?.let { t("save.goes").format(PresetCodec.label(it)) }
                        ?: t("save.type_dest"),
                    color = if (destIndex != null) Wv.label else Wv.error,
                    style = MaterialTheme.typography.bodySmall,
                )
                if (rig.dirty) Text(t("save.unsaved"), color = Wv.off,
                    style = MaterialTheme.typography.bodySmall)
            }
        },
        confirmButton = {
            TextButton(onClick = {
                val d = destIndex
                if (d != null) { state.saveAs(d, name); onClose() }
            }, enabled = destIndex != null && name.isNotBlank()) { Text(t("save.confirm")) }
        },
        dismissButton = { TextButton(onClick = onClose) { Text(tr("Cancelar")) } },
        containerColor = Wv.surface, textContentColor = Wv.text, titleContentColor = Wv.text,
    )
}


/** the Studio's preset list in the bar: search by name or bank, load on tap */
@OptIn(ExperimentalMaterial3Api::class)
@Composable
private fun PresetListSheet(state: PedalState, current: Int, onClose: () -> Unit, onPick: (Int) -> Unit) {
    var filter by remember { mutableStateOf("") }
    androidx.compose.material3.ModalBottomSheet(
        onDismissRequest = onClose, containerColor = Wv.surface, contentColor = Wv.text,
    ) {
        Column(Modifier.fillMaxWidth().padding(horizontal = 16.dp, vertical = 12.dp)) {
            Text(t("title.presets"), style = MaterialTheme.typography.headlineMedium)
            Spacer(Modifier.height(8.dp))
            OutlinedTextField(value = filter, onValueChange = { filter = it }, singleLine = true,
                placeholder = { Text(t("presets.search")) }, modifier = Modifier.fillMaxWidth())
            Spacer(Modifier.height(8.dp))
            val q = filter.trim().lowercase()
            val shown = state.presets.filter {
                q.isEmpty() || it.name.lowercase().contains(q) ||
                    PresetCodec.label(it.index).lowercase().contains(q)
            }
            LazyColumn(Modifier.height(420.dp)) {
                items(shown, key = { it.index }) { p ->
                    Row(Modifier.fillMaxWidth()
                        .background(if (p.index == current) Wv.raised else Color.Transparent)
                        .clickable { onPick(p.index) }.padding(horizontal = 8.dp, vertical = 10.dp),
                        verticalAlignment = Alignment.CenterVertically) {
                        Text(PresetCodec.label(p.index), color = if (p.index == current) Wv.accent else Wv.label,
                            style = MaterialTheme.typography.titleMedium, modifier = Modifier.width(52.dp))
                        Text(p.name.ifBlank { t("presets.no_name") }, color = if (p.place == 2) Wv.off else Wv.text,
                            style = MaterialTheme.typography.bodyLarge, modifier = Modifier.weight(1f),
                            maxLines = 1, overflow = TextOverflow.Ellipsis)
                        if (p.place == 1) Text(t("presets.original"), color = Wv.off,
                            style = MaterialTheme.typography.labelSmall)
                    }
                    HorizontalDivider(color = Wv.line.copy(alpha = 0.4f))
                }
            }
        }
    }
}
