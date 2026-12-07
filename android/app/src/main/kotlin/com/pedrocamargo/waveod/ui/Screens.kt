package com.pedrocamargo.waveod.ui

import androidx.compose.foundation.background
import androidx.compose.foundation.gestures.detectDragGesturesAfterLongPress
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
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
import com.pedrocamargo.waveod.core.protocol.PresetEntry
import com.pedrocamargo.waveod.core.protocol.Rig
import com.pedrocamargo.waveod.core.protocol.RigBlock
import kotlin.math.roundToInt
import kotlinx.serialization.json.JsonArray
import kotlinx.serialization.json.JsonObject
import kotlinx.serialization.json.JsonPrimitive
import kotlinx.serialization.json.int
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
    if (rig == null) {
        Box(Modifier.fillMaxSize(), contentAlignment = Alignment.Center) {
            Text("Lendo o preset…", color = Wv.label)
        }
        return
    }
    BoxWithConstraints(Modifier.fillMaxSize()) {
        val wide = maxWidth >= 900.dp
        Column(Modifier.fillMaxSize()) {
            PresetBar(state, rig, onAdd = { browser = true }, onMove = { moving = true }, onRoute = { routing = true },
                onTempo = { tempoOpen = true }, onScenes = { scenesOpen = true })
            if (wide) {
                Row(Modifier.fillMaxSize()) {
                    BlockGrid(state, rig, Modifier.weight(1f).fillMaxHeight())
                    ParamPanel(state, Modifier.width(350.dp).fillMaxHeight())
                }
            } else {
                Column(Modifier.fillMaxSize()) {
                    BlockGrid(state, rig, Modifier.weight(1.15f).fillMaxWidth())
                    ParamPanel(state, Modifier.weight(1f).fillMaxWidth())
                }
            }
        }
    }
    if (browser) BlockBrowser(state, onClose = { browser = false })
    if (moving) MoveDialog(state, rig, onClose = { moving = false })
    if (routing) RoutingSheet(state, rig, onClose = { routing = false })
    if (tempoOpen) TempoDialog(state, rig, onClose = { tempoOpen = false })
    if (scenesOpen) ScenesSheet(state, rig, onClose = { scenesOpen = false })
}

@Composable
private fun PresetBar(state: PedalState, rig: Rig, onAdd: () -> Unit, onMove: () -> Unit, onRoute: () -> Unit,
                      onTempo: () -> Unit, onScenes: () -> Unit) {
    Column(Modifier.fillMaxWidth().background(Wv.bg).padding(horizontal = 14.dp, vertical = 8.dp)) {
        Row(verticalAlignment = Alignment.CenterVertically) {
            Text(PresetCodec.label(rig.index), color = Wv.accent, style = MaterialTheme.typography.titleLarge)
            Spacer(Modifier.width(10.dp))
            Text(rig.name, color = Wv.text, style = MaterialTheme.typography.titleLarge, maxLines = 1,
                overflow = TextOverflow.Ellipsis, modifier = Modifier.weight(1f, fill = false))
            if (rig.dirty) {
                Spacer(Modifier.width(8.dp))
                Box(Modifier.size(7.dp).clip(CircleShape).background(Wv.accent))
            }
            Spacer(Modifier.weight(1f))
            if (state.selectedSlot != null || state.clip != null) {
                var blockMenu by remember { mutableStateOf(false) }
                Box {
                    OutlinedButton(onClick = { blockMenu = true }, shape = RoundedCornerShape(7.dp),
                        contentPadding = PaddingValues(horizontal = 10.dp, vertical = 6.dp)) {
                        Icon(Icons.Outlined.MoreVert, "Bloco", Modifier.size(15.dp))
                        Spacer(Modifier.width(4.dp))
                        Text("Bloco", style = MaterialTheme.typography.labelLarge)
                    }
                    DropdownMenu(expanded = blockMenu, onDismissRequest = { blockMenu = false }, containerColor = Wv.raised) {
                        if (state.selectedSlot != null) {
                            DropdownMenuItem(text = { Text("Mover ou inserir…") }, onClick = { blockMenu = false; onMove() })
                            DropdownMenuItem(text = { Text("Copiar bloco") }, onClick = { blockMenu = false; state.copySelected() })
                        }
                        if (state.clip != null) {
                            DropdownMenuItem(text = { Text("Colar ${state.clip?.name ?: ""}") },
                                onClick = { blockMenu = false; state.pasteClipboard() })
                        }
                        if (state.selectedSlot != null) {
                            DropdownMenuItem(text = { Text("Remover bloco", color = Wv.error) },
                                onClick = { blockMenu = false; state.removeSelected() })
                        }
                    }
                }
                Spacer(Modifier.width(6.dp))
            }
            OutlinedButton(onClick = onAdd, shape = RoundedCornerShape(7.dp),
                contentPadding = PaddingValues(horizontal = 12.dp, vertical = 6.dp)) {
                Icon(Icons.Outlined.Add, null, Modifier.size(15.dp))
                Spacer(Modifier.width(5.dp))
                Text(if (state.selectedSlot != null) "Trocar" else "+ Bloco", style = MaterialTheme.typography.labelLarge)
            }
            Spacer(Modifier.width(6.dp))
            Button(
                onClick = { state.save() },
                enabled = rig.dirty && !state.busy,
                colors = ButtonDefaults.buttonColors(
                    containerColor = Wv.raised, contentColor = Wv.text,
                    disabledContainerColor = Wv.surface, disabledContentColor = Wv.off,
                ),
                shape = RoundedCornerShape(7.dp),
                contentPadding = androidx.compose.foundation.layout.PaddingValues(horizontal = 14.dp, vertical = 7.dp),
            ) { Text("Salvar", style = MaterialTheme.typography.labelLarge) }
        }
        Spacer(Modifier.height(6.dp))
        Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(6.dp)) {
            val scenes = rig.scene.names
            scenes.forEachIndexed { i, name ->
                val on = rig.scene.active == i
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
            IconButton(onClick = onScenes, modifier = Modifier.size(28.dp)) {
                Icon(Icons.Outlined.MoreVert, "Cenas", tint = Wv.off, modifier = Modifier.size(16.dp))
            }
            Spacer(Modifier.weight(1f))
            Text(
                "${rig.bpm.takeIf { it in 40..300 } ?: rig.tempo} BPM",
                color = Wv.label, style = MaterialTheme.typography.labelSmall,
                modifier = Modifier.clip(RoundedCornerShape(5.dp)).clickable { onTempo() }
                    .padding(horizontal = 7.dp, vertical = 4.dp),
            )
            Text(
                when (rig.route.mode) { 0 -> "Série"; 1 -> "Paralelo"; 2 -> "Dual L/R"; else -> "Rota" },
                color = Wv.label, style = MaterialTheme.typography.labelSmall,
                modifier = Modifier.clip(RoundedCornerShape(5.dp)).clickable { onRoute() }
                    .padding(horizontal = 8.dp, vertical = 4.dp),
            )
        }
    }
    HorizontalDivider(color = Wv.line)
}

@Composable
private fun BlockGrid(state: PedalState, rig: Rig, modifier: Modifier) {
    val lanes = rig.lanes?.rows ?: 2
    var size by remember { mutableStateOf(IntSize.Zero) }
    var drag by remember { mutableStateOf<Pair<Int, Offset>?>(null) }      // the slot and how far the finger went
    Column(modifier.onSizeChanged { size = it }.padding(10.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
        for (lane in 0 until lanes) {
            Row(Modifier.weight(1f).fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                for (col in 0..5) {
                    val cell = lane * 6 + col
                    val block = rig.blocks.firstOrNull { it.cell == cell }
                    Box(
                        Modifier.weight(1f).fillMaxHeight()
                            .pointerInput(block?.slot, cell) {
                                val b = block ?: return@pointerInput
                                detectDragGesturesAfterLongPress(
                                    onDragStart = { drag = b.slot to Offset.Zero },
                                    onDrag = { change, amount ->
                                        change.consume()
                                        drag = drag?.let { it.first to (it.second + amount) }
                                    },
                                    onDragEnd = {
                                        val d = drag
                                        drag = null
                                        if (d != null && size.width > 0 && size.height > 0) {
                                            val cellW = (size.width - 20f - 8f * 5f) / 6f
                                            val cellH = (size.height - 20f - 8f * (lanes - 1)) / lanes.toFloat()
                                            val stepsX = (d.second.x / (cellW * 0.65f)).roundToInt()
                                            val stepsY = (d.second.y / (cellH * 0.65f)).roundToInt()
                                            val targetCol = (cell % 6 + stepsX).coerceIn(0, 5)
                                            val targetRow = (cell / 6 + stepsY).coerceIn(0, lanes - 1)
                                            val target = targetRow * 6 + targetCol
                                            if (target != cell) state.moveBlock(b.slot, target)
                                        }
                                    },
                                    onDragCancel = { drag = null },
                                )
                            },
                    ) {
                        BlockCard(
                            block = block,
                            selected = if (block != null) state.selectedSlot == block.slot else state.selectedCell == cell,
                            onClick = { state.select(block?.slot, cell) },
                            onToggle = { block?.let { state.toggleBlock(it.slot) } },
                            modifier = Modifier.fillMaxSize(),
                        )
                    }
                }
            }
        }
    }
}

@Composable
private fun BlockCard(block: RigBlock?, selected: Boolean, onClick: () -> Unit, onToggle: () -> Unit, modifier: Modifier) {
    val on = block?.on == true
    val color = if (block != null && block.menu in 0..15) Wv.menu[block.menu] else Wv.dim
    Column(
        modifier
            .clip(RoundedCornerShape(9.dp))
            .background(if (block == null) Wv.bg else Wv.surface)
            .border(if (selected) 1.5.dp else 1.dp, if (selected) Wv.accent else Wv.line, RoundedCornerShape(9.dp))
            .clickable(enabled = block != null) { onClick() }
            .padding(8.dp),
    ) {
        Row(verticalAlignment = Alignment.CenterVertically) {
            Box(Modifier.size(7.dp).clip(CircleShape).background(if (on) color else Wv.dim))
            Spacer(Modifier.width(6.dp))
            Text(
                if (block != null && block.menu in 0..15) Wv.menuNames[block.menu] else "—",
                color = if (on) color else Wv.off,
                style = MaterialTheme.typography.labelSmall,
            )
            Spacer(Modifier.weight(1f))
            if (block != null) {
                Box(
                    Modifier.clip(RoundedCornerShape(4.dp))
                        .background(if (on) Wv.raised else Color.Transparent)
                        .border(1.dp, if (on) Wv.borderOff else Wv.line, RoundedCornerShape(4.dp))
                        .clickable { onToggle() }
                        .padding(horizontal = 5.dp, vertical = 2.dp),
                ) {
                    Text(if (on) "ON" else "OFF", color = if (on) Wv.text else Wv.off,
                        style = MaterialTheme.typography.labelSmall)
                }
            }
        }
        Spacer(Modifier.weight(1f))
        Text(
            block?.name ?: "vazio",
            color = if (block == null) Wv.off else if (on) Wv.text else Wv.label,
            style = MaterialTheme.typography.titleMedium,
            maxLines = 2,
            overflow = TextOverflow.Ellipsis,
        )
        if (block != null) {
            Spacer(Modifier.height(2.dp))
            Text(block.type, color = Wv.off, style = MaterialTheme.typography.bodySmall, maxLines = 1)
        }
    }
}

@Composable
private fun ParamPanel(state: PedalState, modifier: Modifier) {
    val slot = state.selectedSlot
    val block = state.rig?.blocks?.firstOrNull { it.slot == slot }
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
            if (block != null) {
                Box(Modifier.clip(RoundedCornerShape(5.dp)).background(Wv.menu.getOrElse(block.menu) { Wv.dim })
                    .padding(horizontal = 8.dp, vertical = 3.dp)) {
                    Text(if (block.on) "ON" else "OFF", color = Wv.bg, style = MaterialTheme.typography.labelSmall)
                }
            }
        }
        if (block == null || state.params.isEmpty()) {
            Box(Modifier.fillMaxSize(), contentAlignment = Alignment.Center) {
                Text("Toque num bloco para ver os parâmetros", color = Wv.off, style = MaterialTheme.typography.bodySmall)
            }
        } else {
            Column(Modifier.fillMaxSize().verticalScroll(rememberScrollState()).padding(horizontal = 14.dp, vertical = 4.dp)) {
                state.params.forEach { p -> ParamRow(p, state) }
                Spacer(Modifier.height(16.dp))
            }
        }
    }
}

@Composable
private fun ParamRow(p: Param, state: PedalState) {
    val value = p.value
    val steps = if (p.step > 0 && p.max > p.min) ((p.max - p.min) / p.step).roundToInt() - 1 else 0
    Column(Modifier.fillMaxWidth().padding(vertical = 5.dp)) {
        Row(verticalAlignment = Alignment.CenterVertically) {
            Text(p.name, color = Wv.label, style = MaterialTheme.typography.bodyMedium,
                maxLines = 1, overflow = TextOverflow.Ellipsis, modifier = Modifier.weight(1f))
            Text(p.text.ifBlank { formatValue(value, p) }, color = Wv.text,
                style = MaterialTheme.typography.bodyMedium, fontFamily = Wv.mono)
        }
        Slider(
            value = value.coerceIn(p.min, p.max),
            onValueChange = { state.drag(true); state.setParam(p.k, it) },
            onValueChangeFinished = { state.drag(false) },
            valueRange = p.min..p.max,
            steps = steps.coerceIn(0, 100),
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
        Row(Modifier.fillMaxWidth().padding(horizontal = 16.dp, vertical = 12.dp), verticalAlignment = Alignment.CenterVertically) {
            Text("Presets", style = MaterialTheme.typography.headlineMedium)
            Spacer(Modifier.weight(1f))
            Text("${state.presets.size} bancos", color = Wv.label, style = MaterialTheme.typography.bodySmall)
            TextButton(onClick = { favoritesOpen = true }) { Text("Favoritos") }
            Box {
                TextButton(onClick = { menu = true }) { Text("Dados") }
                DropdownMenu(expanded = menu, onDismissRequest = { menu = false }, containerColor = Wv.raised) {
                    DropdownMenuItem(text = { Text("Backup .wvbak") }, onClick = { menu = false; save() })
                    DropdownMenuItem(text = { Text("Restaurar .wvbak") }, onClick = { menu = false; pickBackup() })
                    DropdownMenuItem(text = { Text("Exportar pack .wvpack") }, onClick = {
                        menu = false; packTarget = state.rig?.index ?: 0; savePack()
                    })
                    DropdownMenuItem(text = { Text("Importar pack .wvpack") }, onClick = {
                        menu = false; packTarget = state.rig?.index ?: 0; pickPack()
                    })
                }
            }
        }
        HorizontalDivider(color = Wv.line)
        if (state.presets.isEmpty()) {
            Box(Modifier.fillMaxSize(), contentAlignment = Alignment.Center) { Text("Lendo presets…", color = Wv.label) }
        } else {
            LazyColumn(Modifier.fillMaxSize()) {
                items(state.presets, key = { it.index }) { p ->
                    PresetRow(p, state,
                        onRename = { dialog = "rename" to p },
                        onCopy = { dialog = "copy" to p },
                        onMove = { dialog = "move" to p })
                }
            }
        }
    }
    if (busy) {
        Row(Modifier.fillMaxWidth().background(Wv.surface).padding(horizontal = 16.dp, vertical = 6.dp),
            verticalAlignment = Alignment.CenterVertically) {
            CircularProgressIndicator(Modifier.size(14.dp), color = Wv.accent, strokeWidth = 2.dp)
            Spacer(Modifier.width(8.dp))
            Text("Lendo o backup…", color = Wv.label, style = MaterialTheme.typography.bodySmall)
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
            title = { Text("Restaurar backup?") },
            text = { Text("Os presets do arquivo serão escritos por cima dos atuais, e a tabela global será restaurada.") },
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
                }) { Text("Restaurar", color = Wv.accent) }
            },
            dismissButton = { TextButton(onClick = { restoring = null }) { Text("Cancelar") } },
            containerColor = Wv.surface, textContentColor = Wv.text, titleContentColor = Wv.text,
        )
    }
    if (favoritesOpen) FavoritesSheet(session, state, onClose = { favoritesOpen = false })
    packFile?.let { (target, path) ->
        PackSheet(session, state, target, path, onClose = { packFile = null }) { message = "Pack importado" }
    }
    packError?.let {
        AlertDialog(onDismissRequest = { packError = null }, title = { Text("Pack") }, text = { Text(it) },
            confirmButton = { TextButton(onClick = { packError = null }) { Text("Fechar") } },
            containerColor = Wv.surface, textContentColor = Wv.text, titleContentColor = Wv.text)
    }
    dialog?.let { pair ->
        val action = pair.first
        val item = pair.second
        var text by remember(action, item.index) { mutableStateOf(if (action == "rename") item.name else "") }
        AlertDialog(
            onDismissRequest = { dialog = null },
            title = { Text(when (action) { "rename" -> "Renomear preset"; "copy" -> "Copiar para…"; else -> "Mover para…" }) },
            text = {
                OutlinedTextField(
                    value = text,
                    onValueChange = { text = it.take(if (action == "rename") 17 else 3) },
                    label = { Text(if (action == "rename") "Nome" else "Destino (1–240)") },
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
                }) { Text(if (action == "rename") "Salvar" else "OK") }
            },
            dismissButton = { TextButton(onClick = { dialog = null }) { Text("Cancelar") } },
            containerColor = Wv.surface, textContentColor = Wv.text, titleContentColor = Wv.text,
        )
    }
}

@Composable
private fun PresetRow(p: PresetEntry, state: PedalState, onRename: () -> Unit, onCopy: () -> Unit, onMove: () -> Unit) {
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
                when (p.place) { 0 -> "waveod"; 1 -> "original"; else -> "vazio" } + if (live) " · ATUAL" else "",
                color = if (live) Wv.accent else Wv.off, style = MaterialTheme.typography.bodySmall,
            )
        }
        Box {
            IconButton(onClick = { menu = true }) { Icon(Icons.Outlined.MoreVert, "Ações", tint = Wv.off) }
            DropdownMenu(expanded = menu, onDismissRequest = { menu = false }, containerColor = Wv.raised) {
                DropdownMenuItem(text = { Text("Carregar") }, onClick = { menu = false; state.loadPreset(p.index) })
                DropdownMenuItem(text = { Text("Renomear") }, onClick = { menu = false; onRename() })
                DropdownMenuItem(text = { Text("Copiar para…") }, onClick = { menu = false; onCopy() })
                DropdownMenuItem(text = { Text("Mover para…") }, onClick = { menu = false; onMove() })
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
        title = { Text("Mover ou inserir") },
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
                    Text("Se a célula estiver ocupada, os dois blocos trocam.", color = Wv.off,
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
        dismissButton = { TextButton(onClick = onClose) { Text("Cancelar") } },
        containerColor = Wv.surface, textContentColor = Wv.text, titleContentColor = Wv.text,
    )
}

@Composable
fun PedalScreen(session: PedalSession, state: PedalState) {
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
    Column(Modifier.fillMaxSize().verticalScroll(rememberScrollState()).padding(16.dp)) {
        Text("O pedal", style = MaterialTheme.typography.headlineMedium)
        Spacer(Modifier.height(10.dp))
        Card2 {
            if (info == null) {
                Text("Lendo o pedal…", color = Wv.label)
            } else {
                val store = (info["store"] as? JsonObject)?.let { s ->
                    "setores ${s.num("sectors")} · usados ${s.num("sectors") - s.num("free")} · livres ${s.num("free")}"
                } ?: ""
                Key("Modelo", info.str("name"))
                Key("Firmware", "waveod ${info.str("version")}")
                Key("Protocolo", info.int("protocol").toString())
                Key("Preset ativo", PresetCodec.label(info.int("active")))
                Key("Presets", "${info.int("own")} waveod · ${info.int("original")} originais · ${info.int("vacant")} vazios")
                if (store.isNotEmpty()) Key("Memória", store)
            }
        }
        Spacer(Modifier.height(14.dp))
        Text("Flash", style = MaterialTheme.typography.titleLarge)
        Spacer(Modifier.height(8.dp))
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
                Text("Cópia somente leitura dos 8 MB do flash.", color = Wv.label,
                    style = MaterialTheme.typography.bodyMedium, modifier = Modifier.weight(1f))
                OutlinedButton(onClick = { saveDump() }, enabled = !dumpBusy, shape = RoundedCornerShape(7.dp)) {
                    if (dumpBusy) CircularProgressIndicator(Modifier.size(16.dp), color = Wv.accent, strokeWidth = 2.dp)
                    else Text("Dump de 8 MB")
                }
            }
            dumpMsg?.let { Text(it, color = Wv.ok, style = MaterialTheme.typography.bodySmall) }
        }
        Spacer(Modifier.height(14.dp))
        Text("Firmware", style = MaterialTheme.typography.titleLarge)
        Spacer(Modifier.height(8.dp))
        Card2 {
            val selected = fw
            if (selected == null) {
                Text("Nenhum .bin escolhido. O update faz backup dos presets e restaura depois.", color = Wv.label,
                    style = MaterialTheme.typography.bodyMedium)
                Spacer(Modifier.height(10.dp))
                OutlinedButton(onClick = { pickFw() }, shape = RoundedCornerShape(7.dp)) { Text("Escolher firmware .bin") }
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
                        else Text("Gravar no pedal")
                    }
                    OutlinedButton(onClick = { if (state.firmwareBusy) state.cancelFirmware() else fw = null },
                        shape = RoundedCornerShape(7.dp)) {
                        Text(if (state.firmwareBusy) "Cancelar gravação" else "Cancelar")
                    }
                }
                if (state.firmwareBusy) Text("Gravando e restaurando os presets… não desconecte o pedal.", color = Wv.accent,
                    style = MaterialTheme.typography.bodySmall, modifier = Modifier.padding(top = 8.dp))
            }
            state.firmwareResult?.let {
                Spacer(Modifier.height(8.dp))
                Text("Firmware ${it["version"]?.jsonPrimitive?.content ?: ""} gravado em ${it["seconds"]?.jsonPrimitive?.content ?: "?"} s.",
                    color = Wv.ok, style = MaterialTheme.typography.bodyMedium)
            }
            state.firmwareError?.let {
                Spacer(Modifier.height(8.dp))
                Text(it, color = Wv.error, style = MaterialTheme.typography.bodySmall)
            }
        }
        Spacer(Modifier.height(14.dp))
        Text("Latência", style = MaterialTheme.typography.titleLarge)
        Spacer(Modifier.height(8.dp))
        Card2 {
            Row(verticalAlignment = Alignment.CenterVertically) {
                Text(
                    latency?.let { "${"%.2f".format(it.dbl("ms"))} ms · ${it.str("status_text")}" } ?: "sem medição",
                    color = if (latency != null) Wv.text else Wv.label, style = MaterialTheme.typography.bodyLarge,
                    modifier = Modifier.weight(1f),
                )
                OutlinedButton(onClick = { state.measureLatency() }, shape = RoundedCornerShape(7.dp)) {
                    Text("Medir")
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
        Text(label, color = Wv.label, style = MaterialTheme.typography.bodyMedium, modifier = Modifier.width(120.dp))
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
            Text("Roteamento", style = MaterialTheme.typography.headlineMedium)
            Text(if (lanes == null) "Este pedal não expõe as linhas; só o modo." else
                "${lanes.rows} linha(s) · ${if (lanes.holds) "segura" else "livre"} · o sinal pode entrar e sair por linha",
                color = Wv.label, style = MaterialTheme.typography.bodySmall)
            Spacer(Modifier.height(8.dp))
            Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                listOf("Série", "Paralelo", "Dual L/R").forEachIndexed { i, label ->
                    val on = rig.route.mode == i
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
                        Text("Terceira linha", color = Wv.text, style = MaterialTheme.typography.bodyMedium)
                        Text("Uma cópia do sinal, mixada no fim (não entra em laço)", color = Wv.off,
                            style = MaterialTheme.typography.bodySmall)
                    }
                }
                lanes.row.take(lanes.rows).forEachIndexed { row, r ->
                    Spacer(Modifier.height(10.dp))
                    HorizontalDivider(color = Wv.line)
                    Text("Linha ${row + 1}", color = Wv.text, style = MaterialTheme.typography.titleMedium,
                        modifier = Modifier.padding(top = 8.dp))
                    Text("Começa em ${srcNames.getOrElse(r.src) { "?" }} · termina em ${dstNames.getOrElse(r.dst) { "?" }}",
                        color = Wv.label, style = MaterialTheme.typography.bodySmall)
                    Row(verticalAlignment = Alignment.CenterVertically, modifier = Modifier.padding(top = 6.dp)) {
                        Text("Entrada", color = Wv.label, style = MaterialTheme.typography.bodySmall,
                            modifier = Modifier.width(80.dp))
                        RoutePicker(rowIn, r.inEnd.kind, "Entrada", enabled = true) { kind ->
                            if (row == 2) state.setRowEnd(2, false, kind, r.inEnd.row, r.inEnd.col)
                            else state.setRowEnd(row, false, kind)
                        }
                    }
                    if (row == 2 && r.inEnd.kind == 4) {
                        Row(verticalAlignment = Alignment.CenterVertically) {
                            Text("Copia a linha ${r.inEnd.row + 1} antes da coluna ${r.inEnd.col}", color = Wv.off,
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
                        Text("Saída", color = Wv.label, style = MaterialTheme.typography.bodySmall,
                            modifier = Modifier.width(80.dp))
                        RoutePicker(rowOut, r.outEnd.kind, "Saída", enabled = true) { kind ->
                            if (row == 2) state.setRowEnd(2, true, kind, r.outEnd.row, r.outEnd.col)
                            else state.setRowEnd(row, true, kind)
                        }
                    }
                    if (row == 2 && r.outEnd.kind == 3) {
                        Row(verticalAlignment = Alignment.CenterVertically) {
                            Text("Mistura na linha ${r.outEnd.row + 1} antes da coluna ${r.outEnd.col}", color = Wv.off,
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
                    LevelSlider("Nível de entrada", r.inEnd.level, r.liveIn) { state.setJoint(12 + row, it) }
                    LevelSlider("Nível de saída", r.outEnd.level, r.liveOut) { state.setJoint(15 + row, it) }
                    LevelSlider("Pan (Out A/B)", r.outEnd.pan, r.livePan) { state.setJoint(18 + row, it) }
                }
                if (lanes.rows >= 3) {
                    Spacer(Modifier.height(10.dp))
                    Text("Split e merge da terceira linha", color = Wv.text,
                        style = MaterialTheme.typography.titleMedium)
                    lanes.joint3.forEachIndexed { i, v ->
                        LevelSlider(if (i < 3) "Split ${i + 1}" else "Merge ${i - 2}", v, true) {
                            state.setJoint(6 + i, it)
                        }
                    }
                }
            }
            Spacer(Modifier.height(10.dp))
            TextButton(onClick = onClose, modifier = Modifier.fillMaxWidth()) { Text("Fechar") }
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
        title = { Text("Tempo e volume") },
        text = {
            Column {
                Row {
                    Text("Volume", color = Wv.label, style = MaterialTheme.typography.bodyMedium,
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
                    Text("Tempo do preset", color = Wv.label, style = MaterialTheme.typography.bodyMedium,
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
                    }, shape = RoundedCornerShape(7.dp)) { Text("TAP TEMPO") }
                    Text("${taps.size} toque(s)", color = Wv.off, style = MaterialTheme.typography.bodySmall)
                }
            }
        },
        confirmButton = { TextButton(onClick = onClose) { Text("Fechar") } },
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
        title = { Text("Cenas") },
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
                        TextButton(onClick = { state.revertScene(i) }) { Text("Voltar", color = Wv.off) }
                    }
                }
                Spacer(Modifier.height(8.dp))
                HorizontalDivider(color = Wv.line)
                Spacer(Modifier.height(8.dp))
                Text("Copiar uma cena para outra", color = Wv.text, style = MaterialTheme.typography.bodyMedium)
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
                        enabled = copyFrom != copyTo, shape = RoundedCornerShape(7.dp)) { Text("Copiar") }
                }
            }
        },
        confirmButton = { TextButton(onClick = onClose) { Text("Fechar") } },
        containerColor = Wv.surface, textContentColor = Wv.text, titleContentColor = Wv.text,
    )
}
