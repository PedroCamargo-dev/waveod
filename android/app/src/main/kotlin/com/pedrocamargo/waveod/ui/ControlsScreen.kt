package com.pedrocamargo.waveod.ui

import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Button
import androidx.compose.material3.CircularProgressIndicator
import androidx.compose.material3.DropdownMenu
import androidx.compose.material3.DropdownMenuItem
import androidx.compose.material3.HorizontalDivider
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
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.pedrocamargo.waveod.app.session.PedalSession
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
fun ControlsScreen(session: PedalSession, state: PedalState) {
    val scope = rememberCoroutineScope()
    var data by remember { mutableStateOf<JsonObject?>(null) }
    var links by remember { mutableStateOf<List<JsonObject>>(emptyList()) }
    var mode by remember { mutableStateOf(1) }
    var loading by remember { mutableStateOf(true) }
    var error by remember { mutableStateOf<String?>(null) }
    var message by remember { mutableStateOf<String?>(null) }
    var dirty by remember { mutableStateOf(false) }
    var busy by remember { mutableStateOf(false) }
    var editing by remember { mutableStateOf<JsonObject?>(null) }
    var adding by remember { mutableStateOf(false) }

    suspend fun load() {
        val index = state.rig?.index ?: 0
        loading = true
        error = null
        try {
            val c = withContext(Dispatchers.IO) { session.controls(index) }
            val t = c["table"] as? JsonObject
            withContext(Dispatchers.Main) {
                data = c
                links = (t?.get("links") as? JsonArray)?.map { it.jsonObject } ?: emptyList()
                dirty = false
                loading = false
            }
        } catch (e: Exception) {
            withContext(Dispatchers.Main) { error = e.message; loading = false }
        }
    }
    LaunchedEffect(state.rig?.index) { load() }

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
                session.writeControls(c.jInt("index"), table, null)
                val fresh = session.controls(c.jInt("index"))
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
        ScreenHeader(
            "Controles",
            if (rig != null) "Ligações do preset ${rig.index + 1} · ${rig.name}" else "Ligações do preset",
            actions = {
                if (busy) CircularProgressIndicator(Modifier.height(18.dp).width(18.dp), color = Wv.accent, strokeWidth = 2.dp)
                OutlinedButton(onClick = { scope.launch { load() } }, shape = RoundedCornerShape(7.dp)) {
                    Text("Reler")
                }
                Button(onClick = { save() }, enabled = dirty && !busy && data?.get("table") != null,
                    shape = RoundedCornerShape(7.dp)) { Text("Gravar no pedal") }
            },
            second = {
                MODE_NAMES.forEach { (bit, name) ->
                    WvChip(name, mode == bit) { mode = bit }
                }
                Spacer(Modifier.width(8.dp))
                OutlinedButton(onClick = { adding = true }, shape = RoundedCornerShape(7.dp)) { Text("Nova ligação") }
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

@Composable
private fun AddLinkDialog(onClose: () -> Unit, onAdd: (Int, Int, Int) -> Unit) {
    var key by remember { mutableStateOf(0) }
    var whenKind by remember { mutableStateOf(0) }
    var fn by remember { mutableStateOf(8) }
    AlertDialog(
        onDismissRequest = onClose,
        title = { Text("Nova ligação") },
        text = {
            Column {
                Text("Tecla", color = Wv.label, style = MaterialTheme.typography.bodySmall)
                LazyColumn(Modifier.height(150.dp)) {
                    items(KEY_NAMES.indices.toList()) { k ->
                        Row(Modifier.fillMaxWidth().clickable { key = k }.padding(vertical = 6.dp)) {
                            Text(KEY_NAMES[k], color = if (key == k) Wv.accent else Wv.text,
                                style = MaterialTheme.typography.bodyMedium)
                        }
                    }
                }
                Spacer(Modifier.height(8.dp))
                Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                    WHEN_NAMES.forEachIndexed { i, name -> WvChip(name, whenKind == i) { whenKind = i } }
                }
                Spacer(Modifier.height(10.dp))
                Text("Função", color = Wv.label, style = MaterialTheme.typography.bodySmall)
                LazyColumn(Modifier.height(150.dp)) {
                    items(FUNCTIONS) { (code, name) ->
                        Row(Modifier.fillMaxWidth().clickable { fn = code }.padding(vertical = 6.dp)) {
                            Text(name, color = if (fn == code) Wv.accent else Wv.text,
                                style = MaterialTheme.typography.bodyMedium)
                        }
                    }
                }
            }
        },
        confirmButton = { TextButton(onClick = { onAdd(key, whenKind, fn) }) { Text("Adicionar") } },
        dismissButton = { TextButton(onClick = onClose) { Text("Cancelar") } },
        containerColor = Wv.surface, textContentColor = Wv.text, titleContentColor = Wv.text,
    )
}
