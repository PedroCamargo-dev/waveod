package com.pedrocamargo.waveod.ui

import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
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
            "Controles",
            if (global) "Tabela global de controles · todos os presets"
            else if (shownName != null) "Ligações do preset ${PresetCodec.label(shown)} · $shownName"
            else "Ligações do preset",
            actions = {
                TextButton(onClick = onClose, contentPadding = PaddingValues(horizontal = 8.dp, vertical = 6.dp)) {
                    Icon(Icons.Outlined.ArrowBack, "Voltar", Modifier.size(17.dp))
                    Spacer(Modifier.width(4.dp))
                    Text("Voltar", maxLines = 1)
                }
                if (busy) CircularProgressIndicator(Modifier.height(18.dp).width(18.dp), color = Wv.accent, strokeWidth = 2.dp)
                // the primary action first: the row scrolls, and "Gravar" must never hide
                Button(onClick = { save() }, enabled = dirty && !busy && data?.get("table") != null,
                    shape = RoundedCornerShape(7.dp)) { Text("Gravar", maxLines = 1) }
                OutlinedButton(onClick = { adding = true }, shape = RoundedCornerShape(7.dp)) {
                    Text("Nova ligação", maxLines = 1)
                }
                var tools by remember { mutableStateOf(false) }
                Box {
                    IconButton(onClick = { tools = true }, modifier = Modifier.size(36.dp)) {
                        Icon(Icons.Outlined.MoreVert, "Mais", tint = Wv.off, modifier = Modifier.size(18.dp))
                    }
                    DropdownMenu(expanded = tools, onDismissRequest = { tools = false }, containerColor = Wv.raised) {
                        DropdownMenuItem(text = { Text("Reler") }, onClick = { tools = false; scope.launch { load() } })
                        if (!global) {
                            DropdownMenuItem(text = { Text("Moduladores…") }, onClick = { tools = false; modSheet = true })
                        }
                    }
                }
            },
            second = {
                WvChip("Preset", !global) { global = false; state.controlsGlobal = false }
                WvChip("Global", global) { global = true; state.controlsGlobal = true }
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
                Text("Este preset não tem tabela de controles própria.", color = Wv.off)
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
                    Text("Nenhuma ligação neste modo. Use “Nova ligação”.", color = Wv.off,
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
                    Row(Modifier.fillMaxWidth().clickable(enabled = l.jInt("action") == 1) { editing = l }
                        .padding(horizontal = 20.dp, vertical = 8.dp), verticalAlignment = Alignment.CenterVertically) {
                        Text(WHEN_NAMES.getOrElse(l.jInt("when")) { "?" }, color = Wv.off,
                            style = MaterialTheme.typography.bodySmall, modifier = Modifier.width(72.dp))
                        Text(actionText(l), color = Wv.text, style = MaterialTheme.typography.bodyMedium,
                            maxLines = 1, overflow = TextOverflow.Ellipsis, modifier = Modifier.weight(1f))
                        if (l.jInt("action") == 1) {
                            Text("editar", color = Wv.accent, style = MaterialTheme.typography.labelSmall)
                        }
                        Spacer(Modifier.width(10.dp))
                        TextButton(onClick = {
                            links = links - l
                            dirty = true
                        }) { Text("Remover", color = Wv.off, style = MaterialTheme.typography.labelSmall) }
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
        FunctionDialog(
            title = "Ligação de ${KEY_NAMES.getOrElse(l.jInt("key")) { "?" }}",
            current = l.jInt("arg"),
            onClose = { editing = null },
            onPick = { code ->
                editing = null
                links = links.map { if (it === l) JsonObject(it + ("arg" to JsonPrimitive(code))) else it }
                dirty = true
            },
        )
    }
    if (modSheet) {
        ModSheet(mods, onApply = { updated ->
            mods = updated
            dirty = true
            modSheet = false
        }, onDismiss = { modSheet = false })
    }
    if (adding) {
        AddLinkDialog(
            onClose = { adding = false },
            onAdd = { key, whenKind, fn ->
                val link = buildJsonObject {
                    put("key", key); put("modes", mode); put("when", whenKind); put("action", 1)
                    put("slot", -1); put("arg", fn); put("curve", 0); put("flags", 0)
                    put("off", 0.0); put("on", 0.0)
                }
                links = links + link
                dirty = true
                adding = false
            },
        )
    }
}

@Composable
private fun FunctionDialog(title: String, current: Int, onClose: () -> Unit, onPick: (Int) -> Unit) {
    AlertDialog(
        onDismissRequest = onClose,
        title = { Text(title) },
        text = {
            LazyColumn(Modifier.height(340.dp)) {
                items(FUNCTIONS) { (code, name) ->
                    Row(Modifier.fillMaxWidth().clickable { onPick(code) }.padding(vertical = 9.dp),
                        verticalAlignment = Alignment.CenterVertically) {
                        Text(name, color = if (code == current) Wv.accent else Wv.text,
                            style = MaterialTheme.typography.bodyLarge)
                    }
                }
            }
        },
        confirmButton = { TextButton(onClick = onClose) { Text("Cancelar") } },
        containerColor = Wv.surface, textContentColor = Wv.text, titleContentColor = Wv.text,
    )
}

@OptIn(ExperimentalMaterial3Api::class)
@Composable
private fun AddLinkDialog(onClose: () -> Unit, onAdd: (Int, Int, Int) -> Unit) {
    var key by remember { mutableStateOf(0) }
    var whenKind by remember { mutableStateOf(0) }
    var fnIndex by remember { mutableStateOf(FUNCTIONS.indexOfFirst { it.first == 8 }.coerceAtLeast(0)) }
    ModalBottomSheet(
        onDismissRequest = onClose,
        sheetState = androidx.compose.material3.rememberModalBottomSheetState(skipPartiallyExpanded = true),
        containerColor = Wv.surface, contentColor = Wv.text) {
        Column(Modifier.fillMaxWidth().padding(horizontal = 20.dp).padding(bottom = 24.dp)) {
            Text("Nova ligação", style = MaterialTheme.typography.headlineMedium)
            Text("A tecla, quando ela age e o que ela faz.", color = Wv.label,
                style = MaterialTheme.typography.bodySmall)
            Spacer(Modifier.height(16.dp))
            Text("Tecla", color = Wv.label, style = MaterialTheme.typography.labelSmall)
            Spacer(Modifier.height(4.dp))
            PickerField(KEY_NAMES[key], KEY_NAMES, key) { key = it }
            Spacer(Modifier.height(14.dp))
            Text("Quando", color = Wv.label, style = MaterialTheme.typography.labelSmall)
            Spacer(Modifier.height(4.dp))
            Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                WHEN_NAMES.forEachIndexed { i, name -> WvChip(name, whenKind == i) { whenKind = i } }
            }
            Spacer(Modifier.height(14.dp))
            Text("Função", color = Wv.label, style = MaterialTheme.typography.labelSmall)
            Spacer(Modifier.height(4.dp))
            PickerField(FUNCTIONS[fnIndex].second, FUNCTIONS.map { it.second }, fnIndex) { fnIndex = it }
            Spacer(Modifier.height(22.dp))
            Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                OutlinedButton(onClick = onClose, shape = RoundedCornerShape(8.dp),
                    modifier = Modifier.weight(1f), contentPadding = PaddingValues(vertical = 11.dp)) {
                    Text("Cancelar", maxLines = 1)
                }
                Button(onClick = { onAdd(key, whenKind, FUNCTIONS[fnIndex].first) },
                    modifier = Modifier.weight(1f), shape = RoundedCornerShape(8.dp),
                    contentPadding = PaddingValues(vertical = 11.dp)) {
                    Text("Adicionar", maxLines = 1)
                }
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
private val MOD_TRIGS = listOf("hold", "latch", "shot")
private val MOD_TRIG_NAMES = mapOf("hold" to "Segurar", "latch" to "Travar", "shot" to "Uma vez")

private fun defaultMod(type: String): JsonObject = buildJsonObject {
    val adsr = type == "adsr"
    put("type", type); put("shape", "sine"); put("sync", 0); put("rate", 1.0); put("steps", 8)
    put("phase", 0); put("glide", 0); put("sens", 0)
    put("attack", if (adsr) 50 else 10); put("release", if (adsr) 400 else 200)
    put("decay", 250); put("hold", 0); put("sustain", 60); put("trig", "hold"); put("retrig", 0)
    put("curve", JsonArray(listOf(JsonPrimitive(0), JsonPrimitive(0), JsonPrimitive(0))))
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
            Text("Moduladores", style = MaterialTheme.typography.headlineMedium)
            Text("Os quatro moduladores do preset (LFO, envelope, sequência, ADSR).", color = Wv.label,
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
                                    Text(MOD_TYPE_NAMES[type] ?: type)
                                }
                                DropdownMenu(expanded = open, onDismissRequest = { open = false }, containerColor = Wv.raised) {
                                    MOD_TYPES.forEach { t ->
                                        DropdownMenuItem(text = { Text(MOD_TYPE_NAMES[t] ?: t) }, onClick = {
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
                                }
                                "adsr" -> {
                                    ModSlider("Ataque (ms)", null, m.mInt("attack"), 0, 10000) { v -> set(i, "attack", JsonPrimitive(v.toInt())) }
                                    ModSlider("Decaimento (ms)", null, m.mInt("decay"), 0, 10000) { v -> set(i, "decay", JsonPrimitive(v.toInt())) }
                                    ModSlider("Sustentação (%)", null, m.mInt("sustain"), 0, 100) { v -> set(i, "sustain", JsonPrimitive(v.toInt())) }
                                    ModSlider("Retorno (ms)", null, m.mInt("release"), 0, 10000) { v -> set(i, "release", JsonPrimitive(v.toInt())) }
                                    ModChoice("Disparo", MOD_TRIGS.map { MOD_TRIG_NAMES[it] ?: it }, MOD_TRIGS.indexOf((m["trig"] as? JsonPrimitive)?.content ?: "hold")) { idx ->
                                        set(i, "trig", JsonPrimitive(MOD_TRIGS[idx]))
                                    }
                                }
                            }
                        }
                    }
                    HorizontalDivider(color = Wv.line.copy(alpha = 0.4f))
                }
            }
            Spacer(Modifier.height(8.dp))
            Button(onClick = { onApply(list) }, modifier = Modifier.fillMaxWidth(), shape = RoundedCornerShape(8.dp)) {
                Text("Aplicar ao preset")
            }
        }
    }
}

@Composable
private fun ModSlider(label: String, options: List<String>?, value: Int, min: Int, max: Int, onChange: (Float) -> Unit) {
    var v by remember(value) { mutableStateOf(value.coerceIn(min, max).toFloat()) }
    Column(Modifier.fillMaxWidth().padding(top = 4.dp)) {
        Row {
            Text(label, color = Wv.label, style = MaterialTheme.typography.bodySmall, modifier = Modifier.weight(1f))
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
        Text(label, color = Wv.label, style = MaterialTheme.typography.bodySmall, modifier = Modifier.weight(1f))
        Box {
            OutlinedButton(onClick = { open = true }, shape = RoundedCornerShape(7.dp)) {
                Text(options.getOrNull(index) ?: "—")
            }
            DropdownMenu(expanded = open, onDismissRequest = { open = false }, containerColor = Wv.raised) {
                options.forEachIndexed { i, name ->
                    DropdownMenuItem(text = { Text(name) }, onClick = { open = false; onPick(i) })
                }
            }
        }
    }
}
