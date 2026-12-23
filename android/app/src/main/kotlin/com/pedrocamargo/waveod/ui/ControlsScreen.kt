package com.pedrocamargo.waveod.ui

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.ui.draw.clip
import androidx.compose.foundation.clickable
import androidx.compose.foundation.horizontalScroll
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.foundation.gestures.detectDragGestures
import androidx.compose.ui.input.pointer.pointerInput
import kotlin.math.roundToInt
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Button
import androidx.compose.material3.CircularProgressIndicator
import androidx.compose.material3.ExperimentalMaterial3Api
import androidx.compose.material3.DropdownMenu
import androidx.compose.material3.DropdownMenuItem
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.ModalBottomSheet
import androidx.compose.material3.OutlinedTextField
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
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.outlined.ArrowBack
import androidx.compose.material.icons.outlined.MoreVert
import androidx.compose.material3.IconButton
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.pedrocamargo.waveod.app.session.PedalSession
import com.pedrocamargo.waveod.core.protocol.PresetCodec
import com.pedrocamargo.waveod.i18n.t
import com.pedrocamargo.waveod.i18n.tr
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import kotlinx.serialization.json.JsonArray
import kotlinx.serialization.json.JsonObject
import kotlinx.serialization.json.JsonPrimitive
import kotlinx.serialization.json.buildJsonObject
import kotlinx.serialization.json.contentOrNull
import kotlinx.serialization.json.jsonObject
import kotlinx.serialization.json.put

/**
 * O CONTROLES do waveod Studio (ControlsEditor.svelte + controls.py): as ligações "tecla -> o quê" do preset,
 * por modo. O app edita as ligações de função (as mais usadas); bloco/parâmetro/cena/MIDI aparecem com o nome.
 */
private val KEY_NAMES = listOf(
    "A", "B", "C", "D", "BANK −", "BANK +", "A + B", "B + C", "C + D", "BANK − E +", "PRESET ATIVO",
    "BICO DO EXP 1", "EXP 1A", "EXP 1B", "EXP 2", "MOD 1", "MOD 2", "MOD 3", "MOD 4", "FS EXT. 1", "FS EXT. 2",
)
private val WHEN_NAMES = listOf("Apertar", "Segurar", "Pisando")
private val FUNCTIONS = listOf(
    8 to "TAP", 7 to "Afinador", 5 to "Looper", 6 to "Bateria", 19 to "Ritmo −", 18 to "Ritmo +",
    12 to "Preset −", 11 to "Preset +", 10 to "Banco −", 9 to "Banco +", 17 to "Bancos",
    13 to "Preset A", 14 to "Preset B", 15 to "Preset C", 16 to "Preset D",
    1 to "CTRL 1", 2 to "CTRL 2", 3 to "CTRL 3", 4 to "CTRL 4", 21 to "CTRL 5", 22 to "CTRL 6",
    20 to "EXP A/B", 23 to "Modo", 0 to "—",
)
private val MODE_NAMES = listOf(1 to "PRESET", 2 to "STOMP", 4 to "CENAS")

private fun JsonObject.jInt(k: String): Int = (this[k] as? JsonPrimitive)?.contentOrNull?.toIntOrNull() ?: 0
private fun JsonObject.jStr(k: String): String = (this[k] as? JsonPrimitive)?.contentOrNull.orEmpty()

private fun fnName(code: Int): String = FUNCTIONS.firstOrNull { it.first == code }?.second ?: "Função $code"

@Composable
fun ControlsScreen(session: PedalSession, state: PedalState, onClose: () -> Unit = {}) {
    val scope = rememberCoroutineScope()
    var data by remember { mutableStateOf<JsonObject?>(null) }
    var links by remember { mutableStateOf<List<JsonObject>>(emptyList()) }
    var mode by remember { mutableStateOf(1) }
    var global by remember { mutableStateOf(state.controlsGlobal) }
    var loading by remember { mutableStateOf(true) }
    var error by remember { mutableStateOf<String?>(null) }
    var message by remember { mutableStateOf<String?>(null) }
    var dirty by remember { mutableStateOf(false) }
    var busy by remember { mutableStateOf(false) }
    var editing by remember { mutableStateOf<JsonObject?>(null) }
    var adding by remember { mutableStateOf(false) }
    var mods by remember { mutableStateOf<List<JsonObject>>(emptyList()) }
    var modSheet by remember { mutableStateOf(false) }
    var blocks by remember { mutableStateOf<List<JsonObject>>(emptyList()) }
    var sceneNames by remember { mutableStateOf<List<String>>(emptyList()) }
    var keysOpen by remember { mutableStateOf(false) }

    suspend fun load() {
        val index = state.controlsIndex ?: state.rig?.index ?: 0
        loading = true
        error = null
        try {
            if (global) {
                val t = withContext(Dispatchers.IO) { session.globalControls() }
                withContext(Dispatchers.Main) {
                    data = buildJsonObject { put("index", 0); put("table", t) }
                    links = (t["links"] as? JsonArray)?.map { it.jsonObject } ?: emptyList()
                    blocks = emptyList(); sceneNames = emptyList()
                    dirty = false
                    loading = false
                }
            } else {
                val c = withContext(Dispatchers.IO) { session.controls(index) }
                val t = c["table"] as? JsonObject
                withContext(Dispatchers.Main) {
                    data = c
                    links = (t?.get("links") as? JsonArray)?.map { it.jsonObject } ?: emptyList()
                    mods = (c["mods"] as? JsonArray)?.map { it.jsonObject } ?: emptyList()
                    blocks = (c["blocks"] as? JsonArray)?.map { it.jsonObject } ?: emptyList()
                    sceneNames = (c["scenes"] as? JsonArray)?.map { (it as? JsonPrimitive)?.content ?: "" } ?: emptyList()
                    dirty = false
                    loading = false
                }
            }
        } catch (e: Exception) {
            withContext(Dispatchers.Main) { error = e.message; loading = false }
        }
    }
    LaunchedEffect(state.rig?.index, global) { load() }

    fun save() {
        val c = data ?: return
        val t = c["table"] as? JsonObject ?: return
        busy = true
        scope.launch(Dispatchers.IO) {
            try {
                val table = buildJsonObject {
                    for ((k, v) in t) if (k != "links") put(k, v)
                    put("links", JsonArray(links))
                }
                if (global) session.writeGlobalControls(table)
                else session.writeControls(c.jInt("index"), table, if (mods.isEmpty()) null else JsonArray(mods))
                val fresh = if (global) buildJsonObject { put("index", 0); put("table", session.globalControls()) }
                else session.controls(c.jInt("index"))
                val ft = fresh["table"] as? JsonObject
                withContext(Dispatchers.Main) {
                    data = fresh
                    links = (ft?.get("links") as? JsonArray)?.map { it.jsonObject } ?: emptyList()
                    blocks = (fresh["blocks"] as? JsonArray)?.map { it.jsonObject } ?: emptyList()
                    sceneNames = (fresh["scenes"] as? JsonArray)?.map { (it as? JsonPrimitive)?.content ?: "" } ?: emptyList()
                    dirty = false
                    busy = false
                    message = "Gravado no pedal"
                }
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { busy = false; error = e.message }
            }
        }
    }

    Column(Modifier.fillMaxSize()) {
        val rig = state.rig
        val shown = state.controlsIndex ?: rig?.index ?: 0
        val shownName = state.presets.firstOrNull { it.index == shown }?.name ?: rig?.name
        ScreenHeader(
            t("title.controls"),
            if (global) "Tabela global de controles · todos os presets"
            else if (shownName != null) "Ligações do preset ${PresetCodec.label(shown)} · $shownName"
            else "Ligações do preset",
            actions = {
                TextButton(onClick = onClose, contentPadding = PaddingValues(horizontal = 8.dp, vertical = 6.dp)) {
                    Icon(Icons.Outlined.ArrowBack, "Voltar", Modifier.size(17.dp))
                    Spacer(Modifier.width(4.dp))
                    Text(t("common.back"), maxLines = 1)
                }
                if (busy) CircularProgressIndicator(Modifier.height(18.dp).width(18.dp), color = Wv.accent, strokeWidth = 2.dp)
                // the primary action first: the row scrolls, and "Gravar" must never hide
                Button(onClick = { save() }, enabled = dirty && !busy && data?.get("table") != null,
                    shape = RoundedCornerShape(7.dp)) { Text(t("controls.grabar"), maxLines = 1) }
                OutlinedButton(onClick = { adding = true }, shape = RoundedCornerShape(7.dp)) {
                    Text(t("controls.new"), maxLines = 1)
                }
                var tools by remember { mutableStateOf(false) }
                Box {
                    IconButton(onClick = { tools = true }, modifier = Modifier.size(36.dp)) {
                        Icon(Icons.Outlined.MoreVert, "Mais", tint = Wv.off, modifier = Modifier.size(18.dp))
                    }
                    DropdownMenu(expanded = tools, onDismissRequest = { tools = false }, containerColor = Wv.raised) {
                        DropdownMenuItem(text = { Text(t("controls.reler")) }, onClick = { tools = false; scope.launch { load() } })
                        DropdownMenuItem(text = { Text(t("controls.keys")) }, onClick = { tools = false; keysOpen = true })
                        if (!global) {
                            DropdownMenuItem(text = { Text(t("controls.mods")) }, onClick = { tools = false; modSheet = true })
                        }
                    }
                }
            },
            second = {
                WvChip(tr("Preset"), !global) { global = false; state.controlsGlobal = false }
                WvChip(tr("Global"), global) { global = true; state.controlsGlobal = true }
                Box(Modifier.padding(horizontal = 4.dp).width(1.dp).height(20.dp).background(Wv.line))
                MODE_NAMES.forEach { (bit, name) ->
                    WvChip(name, mode == bit) { mode = bit }
                }
            },
        )
        if (loading) {
            Box(Modifier.fillMaxSize(), contentAlignment = Alignment.Center) {
                CircularProgressIndicator(color = Wv.accent)
            }
            return@Column
        }
        val controls = data
        if (controls == null || controls["table"] == null) {
            Box(Modifier.fillMaxSize(), contentAlignment = Alignment.Center) {
                Text(tr("Este preset não tem tabela de controles própria."), color = Wv.off)
            }
            return@Column
        }
        val blocks = (controls["blocks"] as? JsonArray)?.map { it.jsonObject } ?: emptyList()
        val scenes = (controls["scenes"] as? JsonArray)?.map { (it as? JsonPrimitive)?.content ?: "" } ?: emptyList()

        fun actionText(l: JsonObject): String {
            val action = l.jInt("action")
            return when (action) {
                1 -> fnName(l.jInt("arg"))
                2 -> blocks.firstOrNull { it.jInt("slot") == l.jInt("slot") }?.jStr("name") ?: "Bloco ${l.jInt("slot") + 1}"
                3 -> {
                    val b = blocks.firstOrNull { it.jInt("slot") == l.jInt("slot") }
                    val p = (b?.get("params") as? JsonArray)?.getOrNull(l.jInt("arg"))?.jsonObject
                    "${b?.jStr("name") ?: "Bloco"}: ${p?.jStr("name") ?: "parâmetro ${l.jInt("arg") + 1}"}"
                }
                4 -> when (l.jInt("arg")) {
                    0xFE -> "Cena seguinte"
                    0xFD -> "Cena anterior"
                    else -> scenes.getOrNull(l.jInt("arg"))?.ifBlank { "Cena ${l.jInt("arg") + 1}" } ?: "Cena ${l.jInt("arg") + 1}"
                }
                5 -> "MIDI CC ${l.jInt("arg")}"
                6 -> "Nada"
                7 -> "MOD ${l.jInt("arg") + 1}"
                else -> "—"
            }
        }

        val visible = links.filter { l ->
            l.jInt("key") >= 10 || (l.jInt("modes") and mode) != 0
        }
        LazyColumn(Modifier.fillMaxSize()) {
            if (visible.isEmpty()) {
                item {
                    Text(tr("Nenhuma ligação neste modo. Use “Nova ligação”."), color = Wv.off,
                        style = MaterialTheme.typography.bodyMedium,
                        modifier = Modifier.padding(20.dp))
                }
            }
            for (key in 0..20) {
                val rows = visible.filter { it.jInt("key") == key }
                if (rows.isEmpty()) continue
                item(key = "k$key") {
                    Row(Modifier.fillMaxWidth().padding(start = 20.dp, end = 16.dp, top = 14.dp, bottom = 4.dp),
                        verticalAlignment = Alignment.CenterVertically) {
                        Box(Modifier.width(3.dp).height(14.dp).background(Wv.accent, RoundedCornerShape(2.dp)))
                        Spacer(Modifier.width(8.dp))
                        Text(KEY_NAMES.getOrElse(key) { "Tecla $key" }, color = Wv.label,
                            style = MaterialTheme.typography.labelSmall.copy(fontWeight = FontWeight.SemiBold,
                                letterSpacing = 0.6.sp))
                    }
                }
                items(rows, key = { l -> "$key-${links.indexOf(l)}" }) { l ->
                    Row(Modifier.fillMaxWidth().clickable(enabled = l.jInt("action") in 1..5) { editing = l }
                        .padding(horizontal = 20.dp, vertical = 8.dp), verticalAlignment = Alignment.CenterVertically) {
                        Text(WHEN_NAMES.getOrElse(l.jInt("when")) { "?" }, color = Wv.off,
                            style = MaterialTheme.typography.bodySmall, modifier = Modifier.width(72.dp))
                        Text(actionText(l), color = Wv.text, style = MaterialTheme.typography.bodyMedium,
                            maxLines = 1, overflow = TextOverflow.Ellipsis, modifier = Modifier.weight(1f))
                        if (l.jInt("action") in 1..5) {
                            Text(tr("editar"), color = Wv.accent, style = MaterialTheme.typography.labelSmall)
                        }
                        Spacer(Modifier.width(10.dp))
                        TextButton(onClick = {
                            links = links - l
                            dirty = true
                        }) { Text(tr("Remover"), color = Wv.off, style = MaterialTheme.typography.labelSmall) }
                    }
                    HorizontalDivider(color = Wv.line.copy(alpha = 0.4f))
                }
            }
            item { Spacer(Modifier.height(20.dp)) }
        }
        message?.let {
            Row(Modifier.fillMaxWidth().padding(horizontal = 20.dp, vertical = 6.dp)) {
                Text(it, color = Wv.ok, style = MaterialTheme.typography.bodySmall, modifier = Modifier.weight(1f))
                TextButton(onClick = { message = null }) { Text("OK") }
            }
        }
        error?.let { Text(it, color = Wv.error, style = MaterialTheme.typography.bodySmall, modifier = Modifier.padding(20.dp)) }
    }

    editing?.let { l ->
        LinkDialog(
            existing = l, blocks = blocks, scenes = sceneNames, mode = mode,
            allowed = if (global) listOf(1, 4, 5) else listOf(1, 2, 3, 4, 5),
            onClose = { editing = null },
            onSave = { add ->
                editing = null
                val merged = JsonObject(l + add)
                links = links.map { if (it === l) merged else it }
                dirty = true
            },
        )
    }
    if (keysOpen) {
        val t = data?.get("table") as? JsonObject
        if (t != null) {
            KeysSheet(t, mode, global, onDismiss = { keysOpen = false }) { merged ->
                data = JsonObject((data ?: JsonObject(emptyMap())) + ("table" to merged))
                dirty = true
                keysOpen = false
            }
        } else keysOpen = false
    }
    if (modSheet) {
        ModSheet(mods, onApply = { updated ->
            mods = updated
            dirty = true
            modSheet = false
        }, onDismiss = { modSheet = false })
    }
    if (adding) {
        LinkDialog(
            existing = null, blocks = blocks, scenes = sceneNames, mode = mode,
            allowed = if (global) listOf(1, 4, 5) else listOf(1, 2, 3, 4, 5),
            onClose = { adding = false },
            onSave = { add ->
                val link = JsonObject(add + ("modes" to JsonPrimitive(mode)) +
                    ("curve" to JsonPrimitive(0)) + ("flags" to JsonPrimitive(0)))
                links = links + link
                dirty = true
                adding = false
            },
        )
    }
}

private val LINK_ACTIONS = listOf(1 to "links.fn", 2 to "links.block", 3 to "links.param", 4 to "links.scene", 5 to "links.midi")
private val SCENE_CODES = listOf(0xFE, 0xFD, 0, 1, 2, 3)

/**
 * One link of a key: what it does (function, block, parameter, scene or MIDI CC), when, and for a parameter the two
 * values (released/pressed). The mode (preset/stomp/scenes) belongs to the table, not to the link.
 */
@OptIn(ExperimentalMaterial3Api::class)
@Composable
private fun LinkDialog(
    existing: JsonObject?, blocks: List<JsonObject>, scenes: List<String>, mode: Int,
    allowed: List<Int>, onClose: () -> Unit, onSave: (JsonObject) -> Unit,
) {
    var key by remember { mutableStateOf(existing?.jInt("key") ?: 0) }
    var whenKind by remember { mutableStateOf(existing?.jInt("when") ?: 0) }
    var action by remember { mutableStateOf(existing?.jInt("action")?.takeIf { it in allowed } ?: allowed.first()) }
    var fnCode by remember { mutableStateOf(existing?.takeIf { it.jInt("action") == 1 }?.jInt("arg") ?: 8) }
    var blockIndex by remember {
        mutableStateOf(
            blocks.indexOfFirst {
                it.jInt("slot") == (existing?.takeIf { l -> l.jInt("action") == 2 || l.jInt("action") == 3 }?.jInt("slot") ?: -2)
            }.coerceAtLeast(0),
        )
    }
    var paramIndex by remember { mutableStateOf(existing?.takeIf { it.jInt("action") == 3 }?.jInt("arg") ?: 0) }
    var sceneChoice by remember {
        mutableStateOf(
            (existing?.takeIf { it.jInt("action") == 4 }?.jInt("arg"))
                ?.let { a -> SCENE_CODES.indexOf(a).takeIf { it >= 0 } } ?: 2,
        )
    }
    var midiText by remember {
        mutableStateOf((existing?.takeIf { it.jInt("action") == 5 }?.jInt("arg") ?: 1).toString())
    }
    var offText by remember {
        mutableStateOf((existing?.takeIf { it.jInt("action") == 3 }?.get("off") as? JsonPrimitive)?.contentOrNull ?: "0")
    }
    var onText by remember {
        mutableStateOf((existing?.takeIf { it.jInt("action") == 3 }?.get("on") as? JsonPrimitive)?.contentOrNull ?: "100")
    }
    val block = blocks.getOrNull(blockIndex)
    val params = (block?.get("params") as? JsonArray)?.map { it.jsonObject } ?: emptyList()
    val fnIndex = FUNCTIONS.indexOfFirst { it.first == fnCode }.coerceAtLeast(0)
    val sceneLabels = listOf("Próxima", "Anterior") + (0 until 4).map { n ->
        "C${n + 1}" + scenes.getOrNull(n)?.takeIf { it.isNotBlank() }?.let { " · $it" }.orEmpty()
    }
    val cc = midiText.toIntOrNull()?.takeIf { it in 1..127 && it != 68 && it != 69 }
    val valid = when (action) {
        2 -> blocks.isNotEmpty()
        3 -> block != null && paramIndex in params.indices
        5 -> cc != null
        else -> true
    }

    ModalBottomSheet(
        onDismissRequest = onClose,
        sheetState = androidx.compose.material3.rememberModalBottomSheetState(skipPartiallyExpanded = true),
        containerColor = Wv.surface, contentColor = Wv.text,
    ) {
        Column(Modifier.fillMaxWidth().verticalScroll(rememberScrollState()).padding(horizontal = 20.dp).padding(bottom = 24.dp)) {
            Text(if (existing == null) t("links.new") else t("links.edit"),
                style = MaterialTheme.typography.headlineMedium)
            Text(t("links.subtitle"), color = Wv.label,
                style = MaterialTheme.typography.bodySmall)
            Spacer(Modifier.height(16.dp))
            Text(t("links.key"), color = Wv.label, style = MaterialTheme.typography.labelSmall)
            Spacer(Modifier.height(4.dp))
            PickerField(KEY_NAMES.getOrElse(key) { "?" }, KEY_NAMES, key) { key = it }
            Spacer(Modifier.height(14.dp))
            Text(t("links.when"), color = Wv.label, style = MaterialTheme.typography.labelSmall)
            Spacer(Modifier.height(4.dp))
            Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                WHEN_NAMES.forEachIndexed { i, name -> WvChip(name, whenKind == i) { whenKind = i } }
            }
            Spacer(Modifier.height(14.dp))
            Text(t("links.what"), color = Wv.label, style = MaterialTheme.typography.labelSmall)
            Spacer(Modifier.height(4.dp))
            Row(Modifier.horizontalScroll(rememberScrollState()), horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                LINK_ACTIONS.forEach { (code, name) ->
                    if (code in allowed) WvChip(t(name), action == code) { action = code }
                }
            }
            Spacer(Modifier.height(10.dp))
            when (action) {
                1 -> PickerField(FUNCTIONS[fnIndex].second, FUNCTIONS.map { it.second }, fnIndex) { fnCode = FUNCTIONS[it].first }
                2 -> PickerField(block?.jStr("name") ?: "—", blocks.map { it.jStr("name") }, blockIndex) { blockIndex = it }
                3 -> {
                    PickerField(block?.jStr("name") ?: "—", blocks.map { it.jStr("name") }, blockIndex) {
                        blockIndex = it
                        paramIndex = 0
                    }
                    Spacer(Modifier.height(6.dp))
                    PickerField(params.getOrNull(paramIndex)?.jStr("name") ?: "—", params.map { it.jStr("name") }, paramIndex) {
                        paramIndex = it
                    }
                    Spacer(Modifier.height(6.dp))
                    Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                        OutlinedTextField(
                            value = offText, onValueChange = { offText = it.take(8) },
                            label = { Text(t("links.released"), style = MaterialTheme.typography.labelSmall) }, singleLine = true,
                            modifier = Modifier.weight(1f),
                        )
                        OutlinedTextField(
                            value = onText, onValueChange = { onText = it.take(8) },
                            label = { Text(t("links.pressed"), style = MaterialTheme.typography.labelSmall) }, singleLine = true,
                            modifier = Modifier.weight(1f),
                        )
                    }
                }
                4 -> PickerField(sceneLabels.getOrElse(sceneChoice) { "—" }, sceneLabels, sceneChoice) { sceneChoice = it }
                5 -> OutlinedTextField(
                    value = midiText,
                    onValueChange = { midiText = it.filter { c -> c.isDigit() }.take(3) },
                    label = { Text(t("links.cc")) }, singleLine = true,
                    modifier = Modifier.fillMaxWidth(),
                )
            }
            if (!valid) {
                Spacer(Modifier.height(6.dp))
                Text(
                    when (action) {
                        2, 3 -> t("links.invalid_blocks")
                        5 -> t("links.invalid_cc")
                        else -> t("links.choose")
                    },
                    color = Wv.error, style = MaterialTheme.typography.bodySmall,
                )
            }
            Spacer(Modifier.height(18.dp))
            Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                OutlinedButton(onClick = onClose, shape = RoundedCornerShape(8.dp),
                    modifier = Modifier.weight(1f), contentPadding = PaddingValues(vertical = 11.dp)) {
                    Text(t("common.cancel"), maxLines = 1)
                }
                Button(
                    onClick = {
                        val (slot, arg) = when (action) {
                            1 -> -1 to fnCode
                            2 -> (block?.jInt("slot") ?: 0) to 0
                            3 -> (block?.jInt("slot") ?: 0) to paramIndex
                            4 -> -1 to SCENE_CODES[sceneChoice]
                            else -> 0 to (cc ?: 1)
                        }
                        onSave(buildJsonObject {
                            put("key", key); put("when", whenKind); put("action", action)
                            put("slot", slot); put("arg", arg)
                            put("off", if (action == 3) (offText.toDoubleOrNull() ?: 0.0) else 0.0)
                            put("on", if (action == 3) (onText.toDoubleOrNull() ?: 0.0) else 0.0)
                        })
                    },
                    enabled = valid, shape = RoundedCornerShape(8.dp),
                    modifier = Modifier.weight(1f), contentPadding = PaddingValues(vertical = 11.dp),
                ) { Text(if (existing == null) t("common.add") else t("common.save"), maxLines = 1) }
            }
        }
    }
}

private val LED_CSS = listOf("#00000000", "#ff4d4a", "#39d36b", "#ffd53d", "#3d8bff", "#ff4dd2", "#3de0ff", "#f2f2f2")
private val LED_NAMES = listOf("Auto", "Vermelho", "Verde", "Amarelo", "Azul", "Magenta", "Ciano", "Branco")
private val KEY_LABELS = listOf("A", "B", "C", "D", "BANK −", "BANK +")

/**
 * The six footswitches' card/LED: colour and name, the LED colour in scene mode and the key's mode (free or
 * alternate) in the current footswitch mode. The mode's set bit means the preset sets it (KM_SET).
 */
@OptIn(ExperimentalMaterial3Api::class)
@Composable
private fun KeysSheet(
    table: JsonObject, mode: Int, global: Boolean,
    onDismiss: () -> Unit, onApply: (JsonObject) -> Unit,
) {
    fun ints(key: String): List<Int> = (table[key] as? JsonArray)?.map { (it as? JsonPrimitive)?.contentOrNull?.toIntOrNull() ?: 0 }
        ?: List(6) { 0 }
    var colour by remember { mutableStateOf(ints("colour")) }
    var sceneColour by remember { mutableStateOf(ints("sceneColour")) }
    var labels by remember {
        mutableStateOf((table["label"] as? JsonArray)?.map { (it as? JsonPrimitive)?.contentOrNull.orEmpty() } ?: List(6) { "" })
    }
    var altColour by remember { mutableStateOf(ints("altColour")) }
    var altSceneColour by remember { mutableStateOf(ints("altSceneColour")) }
    var altLabels by remember {
        mutableStateOf((table["altLabel"] as? JsonArray)?.map { (it as? JsonPrimitive)?.contentOrNull.orEmpty() }
            ?: List(6) { "" })
    }
    var keymode by remember { mutableStateOf(ints("keymode")) }
    var key by remember { mutableStateOf(0) }
    val setBit = mode shl 4
    val modeValue = if (!global && keymode[key] and setBit == 0) -1
                    else if (keymode[key] and mode != 0) 1 else 0
    fun setKeyMode(value: Int) {
        val clear = (mode or setBit).inv()
        val m = keymode[key] and clear
        keymode = keymode.toMutableList().also {
            it[key] = if (value < 0) m else m or setBit or (if (value > 0) mode else 0)
        }
    }

    ModalBottomSheet(
        onDismissRequest = onDismiss,
        sheetState = androidx.compose.material3.rememberModalBottomSheetState(skipPartiallyExpanded = true),
        containerColor = Wv.surface, contentColor = Wv.text,
    ) {
        Column(Modifier.fillMaxWidth().verticalScroll(rememberScrollState()).padding(horizontal = 20.dp).padding(bottom = 24.dp)) {
            Text(t("keys.title"), style = MaterialTheme.typography.headlineMedium)
            Text(t("keys.subtitle"), color = Wv.label,
                style = MaterialTheme.typography.bodySmall)
            Spacer(Modifier.height(14.dp))
            Row(Modifier.horizontalScroll(rememberScrollState()), horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                KEY_LABELS.forEachIndexed { i, name -> WvChip(name, key == i) { key = i } }
            }
            Spacer(Modifier.height(14.dp))
            Text(t("keys.name"), color = Wv.label, style = MaterialTheme.typography.labelSmall)
            OutlinedTextField(
                value = labels.getOrElse(key) { "" },
                onValueChange = { v ->
                    labels = labels.toMutableList().also { it[key] = v.uppercase().take(8) }
                },
                singleLine = true, modifier = Modifier.fillMaxWidth(),
            )
            Spacer(Modifier.height(12.dp))
            Text(t("keys.led"), color = Wv.label, style = MaterialTheme.typography.labelSmall)
            Swatches(colour[key]) { v -> colour = colour.toMutableList().also { it[key] = v } }
            Spacer(Modifier.height(12.dp))
            Text(t("keys.scene_colour"), color = Wv.label, style = MaterialTheme.typography.labelSmall)
            Swatches(sceneColour[key]) { v -> sceneColour = sceneColour.toMutableList().also { it[key] = v } }
            Spacer(Modifier.height(14.dp))
            HorizontalDivider(color = Wv.line.copy(alpha = 0.5f))
            Spacer(Modifier.height(12.dp))
            Text(t("keys.alt_name"), color = Wv.label, style = MaterialTheme.typography.labelSmall)
            OutlinedTextField(
                value = altLabels.getOrElse(key) { "" },
                onValueChange = { v ->
                    altLabels = altLabels.toMutableList().also { it[key] = v.uppercase().take(8) }
                },
                singleLine = true, modifier = Modifier.fillMaxWidth(),
            )
            Spacer(Modifier.height(12.dp))
            Text(t("keys.alt_led"), color = Wv.label, style = MaterialTheme.typography.labelSmall)
            Swatches(altColour[key]) { v -> altColour = altColour.toMutableList().also { it[key] = v } }
            Spacer(Modifier.height(12.dp))
            Text(t("keys.alt_scene_colour"), color = Wv.label, style = MaterialTheme.typography.labelSmall)
            Swatches(altSceneColour[key]) { v -> altSceneColour = altSceneColour.toMutableList().also { it[key] = v } }
            Spacer(Modifier.height(14.dp))
            Text(t("keys.mode").format(when (mode) { 1 -> t("tab.presets"); 2 -> t("tab.global"); else -> t("links.scene") }),
                color = Wv.label, style = MaterialTheme.typography.labelSmall)
            Spacer(Modifier.height(4.dp))
            Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                if (!global) WvChip(t("keys.global"), modeValue == -1) { setKeyMode(-1) }
                WvChip(t("keys.free"), modeValue == 0) { setKeyMode(0) }
                WvChip(t("keys.alternate"), modeValue == 1) { setKeyMode(1) }
            }
            Spacer(Modifier.height(20.dp))
            Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                OutlinedButton(onClick = onDismiss, modifier = Modifier.weight(1f), shape = RoundedCornerShape(8.dp),
                    contentPadding = PaddingValues(vertical = 11.dp)) { Text(t("common.cancel"), maxLines = 1) }
                Button(
                    onClick = {
                        onApply(buildJsonObject {
                            for ((k, v) in table) put(k, v)
                            put("colour", JsonArray(colour.map { JsonPrimitive(it) }))
                            put("sceneColour", JsonArray(sceneColour.map { JsonPrimitive(it) }))
                            put("label", JsonArray(labels.map { JsonPrimitive(it) }))
                            put("keymode", JsonArray(keymode.map { JsonPrimitive(it and 0x77) }))
                            put("altColour", JsonArray(altColour.map { JsonPrimitive(it and 7) }))
                            put("altSceneColour", JsonArray(altSceneColour.map { JsonPrimitive(it and 7) }))
                            put("altLabel", JsonArray(altLabels.map { JsonPrimitive(it) }))
                        })
                    },
                    modifier = Modifier.weight(1f), shape = RoundedCornerShape(8.dp),
                    contentPadding = PaddingValues(vertical = 11.dp),
                ) { Text(t("keys.apply"), maxLines = 1) }
            }
        }
    }
}

/** a colour of the pedal's LED palette (0 = automatic) */
@Composable
private fun Swatches(selected: Int, onPick: (Int) -> Unit) {
    Row(Modifier.horizontalScroll(rememberScrollState()), horizontalArrangement = Arrangement.spacedBy(6.dp)) {
        LED_CSS.forEachIndexed { i, css ->
            val on = selected == i
            Box(
                Modifier.size(30.dp).clip(RoundedCornerShape(6.dp))
                    .background(androidx.compose.ui.graphics.Color(android.graphics.Color.parseColor(if (i == 0) "#33322f" else css)))
                    .border(if (on) 2.dp else 1.dp, if (on) Wv.accent else Wv.borderOff, RoundedCornerShape(6.dp))
                    .clickable { onPick(i) },
                contentAlignment = Alignment.Center,
            ) {
                if (i == 0) Text("A", color = Wv.off, style = MaterialTheme.typography.labelSmall)
            }
        }
    }
}

/** a full-width field that opens its options: the one control a form needs here */
@Composable
private fun PickerField(text: String, options: List<String>, selected: Int, onPick: (Int) -> Unit) {
    var open by remember { mutableStateOf(false) }
    Box(Modifier.fillMaxWidth()) {
        OutlinedButton(onClick = { open = true }, shape = RoundedCornerShape(8.dp),
            modifier = Modifier.fillMaxWidth(),
            contentPadding = PaddingValues(start = 12.dp, end = 12.dp, top = 10.dp, bottom = 10.dp)) {
            Text(options.getOrElse(selected) { text }, color = Wv.text, maxLines = 1,
                overflow = TextOverflow.Ellipsis, modifier = Modifier.weight(1f))
            Text("▾", color = Wv.off)
        }
        DropdownMenu(expanded = open, onDismissRequest = { open = false }, containerColor = Wv.raised) {
            options.forEachIndexed { i, name ->
                DropdownMenuItem(text = { Text(name, color = if (i == selected) Wv.accent else Wv.text) },
                    onClick = { open = false; onPick(i) })
            }
        }
    }
}


// ---------------------------------------------------------------- modulators (Studio ModKnobs)

private val MOD_TYPES = listOf("off", "lfo", "env", "seq", "adsr")
private val MOD_TYPE_NAMES = mapOf("off" to "Desligado", "lfo" to "LFO", "env" to "Envelope", "seq" to "Sequência", "adsr" to "ADSR")
private val MOD_SHAPES = listOf("sine", "triangle", "square", "saw up", "saw down", "random", "smooth")
private val MOD_SHAPE_NAMES = listOf("Seno", "Triângulo", "Quadrada", "Serra ↑", "Serra ↓", "Aleatória", "Suave")
private val DIVISIONS = listOf("Livre", "1/1", "1/2", "1/2D", "1/2T", "1/4", "1/4D", "1/4T", "1/8", "1/8D", "1/8T", "1/16")
private val MOD_TRIGS = listOf("hold", "latch", "shot", "pick")
private val MOD_TRIG_NAMES = mapOf("hold" to "Segurar", "latch" to "Travar", "shot" to "Uma vez", "pick" to "Palhetada")

private fun defaultMod(type: String): JsonObject = buildJsonObject {
    val adsr = type == "adsr"
    put("type", type); put("shape", "sine"); put("sync", 0); put("rate", 1.0); put("steps", 8)
    put("phase", 0); put("glide", 0); put("sens", 0)
    put("attack", if (adsr) 50 else 10); put("release", if (adsr) 400 else 200)
    put("decay", 250); put("hold", 0); put("sustain", 60); put("trig", "hold"); put("retrig", 0)
    put("curve", JsonArray(listOf(JsonPrimitive(0), JsonPrimitive(0), JsonPrimitive(0))))
    put("thresh", -40)
}

private fun JsonObject.mInt(k: String): Int = (this[k] as? JsonPrimitive)?.contentOrNull?.toIntOrNull() ?: 0
private fun JsonObject.mFloat(k: String): Float = (this[k] as? JsonPrimitive)?.contentOrNull?.toFloatOrNull() ?: 0f
private fun JsonObject.mType(): String = (this["type"] as? JsonPrimitive)?.contentOrNull ?: "off"

@OptIn(ExperimentalMaterial3Api::class)
@Composable
private fun ModSheet(mods: List<JsonObject>, onApply: (List<JsonObject>) -> Unit, onDismiss: () -> Unit) {
    var list by remember(mods) {
        mutableStateOf(List(4) { i -> mods.getOrNull(i) ?: defaultMod("off") })
    }
    fun set(i: Int, key: String, value: kotlinx.serialization.json.JsonElement) {
        list = list.toMutableList().also { it[i] = JsonObject(it[i] + (key to value)) }
    }
    androidx.compose.material3.ModalBottomSheet(
        onDismissRequest = onDismiss,
        sheetState = androidx.compose.material3.rememberModalBottomSheetState(skipPartiallyExpanded = true),
        containerColor = Wv.surface, contentColor = Wv.text) {
        Column(Modifier.fillMaxWidth().fillMaxHeight().padding(16.dp)) {
            Text(t("mods.title"), style = MaterialTheme.typography.headlineMedium)
            Text(t("mods.subtitle"), color = Wv.label,
                style = MaterialTheme.typography.bodySmall)
            Spacer(Modifier.height(8.dp))
            LazyColumn(Modifier.weight(1f)) {
                items(4) { i ->
                    val m = list[i]
                    val type = m.mType()
                    Column(Modifier.fillMaxWidth().padding(vertical = 8.dp)) {
                        Row(verticalAlignment = Alignment.CenterVertically) {
                            Text("MOD ${i + 1}", color = Wv.text, style = MaterialTheme.typography.titleMedium,
                                modifier = Modifier.width(64.dp))
                            var open by remember(i) { mutableStateOf(false) }
                            Box {
                                OutlinedButton(onClick = { open = true }, shape = RoundedCornerShape(7.dp)) {
                                    Text(tr(MOD_TYPE_NAMES[type] ?: type))
                                }
                                DropdownMenu(expanded = open, onDismissRequest = { open = false }, containerColor = Wv.raised) {
                                    MOD_TYPES.forEach { t ->
                                        DropdownMenuItem(text = { Text(tr(MOD_TYPE_NAMES[t] ?: t)) }, onClick = {
                                            open = false
                                            val cur = list[i]
                                            val base = if (cur.mType() == "off" || cur.mType() != t) defaultMod(t) else cur
                                            list = list.toMutableList().also { it[i] = JsonObject(base + ("type" to JsonPrimitive(t))) }
                                        })
                                    }
                                }
                            }
                        }
                        if (type != "off") {
                            when (type) {
                                "lfo" -> {
                                    ModChoice("Forma", MOD_SHAPE_NAMES, MOD_SHAPES.indexOf((m["shape"] as? JsonPrimitive)?.content ?: "sine")) { idx ->
                                        set(i, "shape", JsonPrimitive(MOD_SHAPES[idx]))
                                    }
                                    ModSlider("Sincronia", DIVISIONS, m.mInt("sync"), 0, DIVISIONS.lastIndex) { v ->
                                        set(i, "sync", JsonPrimitive(v.toInt()))
                                    }
                                    ModSlider("Velocidade (Hz ×100)", null, (m.mFloat("rate") * 100).toInt(), 5, 2000) { v ->
                                        set(i, "rate", JsonPrimitive(v / 100.0))
                                    }
                                    ModSlider("Fase (%)", null, m.mInt("phase"), 0, 95) { v -> set(i, "phase", JsonPrimitive(v.toInt())) }
                                }
                                "env" -> {
                                    ModSlider("Sensibilidade (dB)", null, m.mInt("sens"), -20, 40) { v -> set(i, "sens", JsonPrimitive(v.toInt())) }
                                    ModSlider("Ataque (ms)", null, m.mInt("attack"), 1, 2000) { v -> set(i, "attack", JsonPrimitive(v.toInt())) }
                                    ModSlider("Retorno (ms)", null, m.mInt("release"), 10, 5000) { v -> set(i, "release", JsonPrimitive(v.toInt())) }
                                }
                                "seq" -> {
                                    ModSlider("Sincronia", DIVISIONS, m.mInt("sync"), 0, DIVISIONS.lastIndex) { v -> set(i, "sync", JsonPrimitive(v.toInt())) }
                                    ModSlider("Velocidade (Hz ×100)", null, (m.mFloat("rate") * 100).toInt(), 5, 2000) { v ->
                                        set(i, "rate", JsonPrimitive(v / 100.0))
                                    }
                                    ModSlider("Passos", null, m.mInt("steps"), 1, 16) { v -> set(i, "steps", JsonPrimitive(v.toInt())) }
                                    ModSlider("Deslize (%)", null, m.mInt("glide"), 0, 100) { v -> set(i, "glide", JsonPrimitive(v.toInt())) }
                                    Text(t("mods.steps"), color = Wv.label,
                                        style = MaterialTheme.typography.bodySmall, modifier = Modifier.padding(top = 8.dp))
                                    val steps = (m["step"] as? JsonArray)?.map { (it as? JsonPrimitive)?.contentOrNull?.toIntOrNull() ?: 0 }
                                        ?: List(16) { 0 }
                                    StepBars(steps) { idx, value ->
                                        val arr = steps.toMutableList()
                                        arr[idx] = value
                                        set(i, "step", JsonArray(arr.map { JsonPrimitive(it) }))
                                    }
                                }
                                "adsr" -> {
                                    ModSlider("Ataque (ms)", null, m.mInt("attack"), 0, 10000) { v -> set(i, "attack", JsonPrimitive(v.toInt())) }
                                    ModSlider("Decaimento (ms)", null, m.mInt("decay"), 0, 10000) { v -> set(i, "decay", JsonPrimitive(v.toInt())) }
                                    ModSlider("Sustentação (%)", null, m.mInt("sustain"), 0, 100) { v -> set(i, "sustain", JsonPrimitive(v.toInt())) }
                                    ModSlider("Retorno (ms)", null, m.mInt("release"), 0, 10000) { v -> set(i, "release", JsonPrimitive(v.toInt())) }
                                    ModChoice("Disparo", MOD_TRIGS.map { MOD_TRIG_NAMES[it] ?: it }, MOD_TRIGS.indexOf((m["trig"] as? JsonPrimitive)?.content ?: "hold")) { idx ->
                                        set(i, "trig", JsonPrimitive(MOD_TRIGS[idx]))
                                    }
                                    if ((m["trig"] as? JsonPrimitive)?.content == "pick") {
                                        val thresh = (m["thresh"] as? JsonPrimitive)?.contentOrNull?.toIntOrNull() ?: -40
                                        ModSlider("Nível da palhetada", null, thresh, -60, 0) { v ->
                                            set(i, "thresh", JsonPrimitive(v.toInt()))
                                        }
                                    }
                                    val curve = (m["curve"] as? JsonArray)?.map { (it as? JsonPrimitive)?.contentOrNull?.toIntOrNull() ?: 0 }
                                        ?: List(3) { 0 }
                                    fun setCurve(at: Int, v: Float) {
                                        val c = curve.toMutableList()
                                        c[at] = v.toInt().coerceIn(-100, 100)
                                        set(i, "curve", JsonArray(c.map { JsonPrimitive(it) }))
                                    }
                                    Text(t("mods.curves"), color = Wv.label,
                                        style = MaterialTheme.typography.bodySmall, modifier = Modifier.padding(top = 8.dp))
                                    ModSlider(t("mods.attack_curve"), null, curve.getOrElse(0) { 0 }, -100, 100) { setCurve(0, it) }
                                    ModSlider(t("mods.decay_curve"), null, curve.getOrElse(1) { 0 }, -100, 100) { setCurve(1, it) }
                                    ModSlider(t("mods.release_curve"), null, curve.getOrElse(2) { 0 }, -100, 100) { setCurve(2, it) }
                                }
                            }
                        }
                    }
                    HorizontalDivider(color = Wv.line.copy(alpha = 0.4f))
                }
            }
            Spacer(Modifier.height(8.dp))
            Button(onClick = { onApply(list) }, modifier = Modifier.fillMaxWidth(), shape = RoundedCornerShape(8.dp)) {
                Text(t("mods.apply"))
            }
        }
    }
}

/** the 16 step values of a sequence: a bar per step, drag across to paint them */
@Composable
private fun StepBars(values: List<Int>, onChange: (Int, Int) -> Unit) {
    Canvas(
        Modifier.fillMaxWidth().height(104.dp).padding(top = 6.dp)
            .pointerInput(Unit) {
                fun paint(p: androidx.compose.ui.geometry.Offset) {
                    if (values.isEmpty()) return
                    val i = (p.x / size.width * values.size).toInt().coerceIn(0, values.size - 1)
                    val v = ((1f - p.y / size.height) * 100f).roundToInt().coerceIn(0, 100)
                    onChange(i, v)
                }
                detectDragGestures(
                    onDragStart = { paint(it) },
                    onDrag = { change, _ -> change.consume(); paint(change.position) },
                )
            },
    ) {
        val n = values.size
        if (n == 0) return@Canvas
        val w = size.width / n
        val bar = 3.dp.toPx()
        drawLine(Wv.line, androidx.compose.ui.geometry.Offset(0f, size.height - 1f),
            androidx.compose.ui.geometry.Offset(size.width, size.height - 1f), 1.dp.toPx())
        for (i in 0 until n) {
            val v = values.getOrElse(i) { 0 }.coerceIn(0, 100)
            val h = (size.height - 2.dp.toPx()) * v / 100f
            drawRoundRect(
                color = if (i % 4 == 0) Wv.accent else Wv.label,
                topLeft = androidx.compose.ui.geometry.Offset(i * w + (w - bar) / 2f, size.height - h),
                size = androidx.compose.ui.geometry.Size(bar, h),
                cornerRadius = androidx.compose.ui.geometry.CornerRadius(2.dp.toPx()),
            )
        }
    }
}

@Composable
private fun ModSlider(label: String, options: List<String>?, value: Int, min: Int, max: Int, onChange: (Float) -> Unit) {
    var v by remember(value) { mutableStateOf(value.coerceIn(min, max).toFloat()) }
    Column(Modifier.fillMaxWidth().padding(top = 4.dp)) {
        Row {
            Text(tr(label), color = Wv.label, style = MaterialTheme.typography.bodySmall, modifier = Modifier.weight(1f))
            Text(options?.getOrNull(v.toInt()) ?: v.toInt().toString(), color = Wv.text,
                style = MaterialTheme.typography.bodySmall, fontFamily = Wv.mono)
        }
        androidx.compose.material3.Slider(value = v, onValueChange = { v = it }, onValueChangeFinished = { onChange(v) },
            valueRange = min.toFloat()..max.toFloat(), steps = if (options == null) 0 else options.size - 2,
            colors = androidx.compose.material3.SliderDefaults.colors(thumbColor = Wv.accent, activeTrackColor = Wv.accent,
                inactiveTrackColor = Wv.track))
    }
}

@Composable
private fun ModChoice(label: String, options: List<String>, index: Int, onPick: (Int) -> Unit) {
    var open by remember { mutableStateOf(false) }
    Row(Modifier.fillMaxWidth().padding(top = 4.dp), verticalAlignment = Alignment.CenterVertically) {
        Text(tr(label), color = Wv.label, style = MaterialTheme.typography.bodySmall, modifier = Modifier.weight(1f))
        Box {
            OutlinedButton(onClick = { open = true }, shape = RoundedCornerShape(7.dp)) {
                Text(tr(options.getOrNull(index) ?: "—"))
            }
            DropdownMenu(expanded = open, onDismissRequest = { open = false }, containerColor = Wv.raised) {
                options.forEachIndexed { i, name ->
                    DropdownMenuItem(text = { Text(tr(name)) }, onClick = { open = false; onPick(i) })
                }
            }
        }
    }
}
