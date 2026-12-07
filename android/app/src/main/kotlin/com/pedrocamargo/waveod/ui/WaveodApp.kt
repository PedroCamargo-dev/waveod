package com.pedrocamargo.waveod.ui

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.navigationBarsPadding
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.outlined.Close
import androidx.compose.material.icons.outlined.Menu
import androidx.compose.material.icons.outlined.Refresh
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.DrawerValue
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.ModalDrawerSheet
import androidx.compose.material3.ModalNavigationDrawer
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Scaffold
import androidx.compose.material3.Slider
import androidx.compose.material3.SliderDefaults
import androidx.compose.material3.Switch
import androidx.compose.material3.SwitchDefaults
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.CircularProgressIndicator
import androidx.compose.material3.ModalBottomSheet
import androidx.compose.material3.TopAppBar
import androidx.compose.material3.TopAppBarDefaults
import androidx.compose.material3.rememberDrawerState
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
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.pedrocamargo.waveod.R
import com.pedrocamargo.waveod.app.bridge.AppUpdates
import com.pedrocamargo.waveod.app.session.PedalSession
import com.pedrocamargo.waveod.core.link.LinkStatus
import com.pedrocamargo.waveod.core.protocol.Param
import com.pedrocamargo.waveod.core.protocol.PresetEntry
import com.pedrocamargo.waveod.core.protocol.PresetCodec
import com.pedrocamargo.waveod.core.protocol.Rig
import com.pedrocamargo.waveod.core.protocol.RigBlock
import kotlin.math.roundToInt
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import androidx.compose.foundation.Image

@OptIn(androidx.compose.material3.ExperimentalMaterial3Api::class)
@Composable
fun WaveodApp(session: PedalSession, updater: AppUpdates? = null, builder: com.pedrocamargo.waveod.audio.AndroidModuleBuilder? = null) {
    val scope = rememberCoroutineScope()
    val state = remember { PedalState(session, scope).also { it.start() } }
    val drawer = rememberDrawerState(DrawerValue.Closed)
    var updateOpen by remember { mutableStateOf(false) }
    var reampOpen by remember { mutableStateOf(false) }
    var levelOpen by remember { mutableStateOf(false) }
    ModalNavigationDrawer(
        drawerState = drawer,
        drawerContent = {
            ModalDrawerSheet(drawerContainerColor = Wv.surface, drawerContentColor = Wv.text) {
                DrawerContent(state, onUpdate = { updateOpen = true }) { scope.launch { drawer.close() } }
            }
        },
    ) {
        Scaffold(
            containerColor = Wv.bg,
            contentWindowInsets = androidx.compose.foundation.layout.WindowInsets(0, 0, 0, 0),
            topBar = {
                TopAppBar(
                    colors = TopAppBarDefaults.topAppBarColors(containerColor = Wv.bg, titleContentColor = Wv.text),
                    navigationIcon = {
                        IconButton(onClick = { scope.launch { drawer.open() } }) {
                            Icon(Icons.Outlined.Menu, contentDescription = "Telas", tint = Wv.text)
                        }
                    },
                    title = {
                        Row(verticalAlignment = Alignment.CenterVertically) {
                            Image(painterResource(R.drawable.mark), null, Modifier.height(22.dp))
                            Spacer(Modifier.width(10.dp))
                            Column {
                                Text("waveod Studio", style = androidx.compose.material3.MaterialTheme.typography.titleMedium)
                                Text(state.screen.title.uppercase(), color = Wv.label, style = androidx.compose.material3.MaterialTheme.typography.labelSmall)
                            }
                        }
                    },
                    actions = {
                        ConnectionChip(state.status)
                    },
                )
            },
            bottomBar = { StatusBar(state, onReamp = { reampOpen = true }, onLevel = { levelOpen = true }) },
        ) { pad ->
            Box(Modifier.padding(pad).fillMaxSize()) {
                if (!state.connected) {
                    ConnectScreen(state)
                } else when (state.screen) {
                    WvScreen.Grid -> GradeScreen(state)
                    WvScreen.Presets -> PresetsScreen(session, state)
                    WvScreen.Effects -> EffectsScreen(session, state)
                    WvScreen.Nam -> NamScreen(session, state)
                    WvScreen.Irs -> IrsScreen(session, state)
                    WvScreen.Drums -> DrumsScreen(session, state)
                    WvScreen.Global -> GlobalScreen(session, state)
                    WvScreen.Perf -> PerfScreen(session, state, builder)
                    WvScreen.Pedal -> PedalScreen(session, state)
                }
            }
        }
    }
    if (updateOpen) UpdateSheet(updater, onClose = { updateOpen = false })
    if (reampOpen) ReampSheet(session, onClose = { reampOpen = false })
    if (levelOpen) LevelSheet(session, state, onClose = { levelOpen = false })
    state.error?.let { message ->
        LaunchedEffect(message) {
            kotlinx.coroutines.delay(4000)
            state.clearError()
        }
    }
}

@Composable
private fun DrawerContent(state: PedalState, onUpdate: () -> Unit, close: () -> Unit) {
    Column(Modifier.fillMaxHeight().padding(vertical = 18.dp)) {
        Row(Modifier.padding(horizontal = 20.dp, vertical = 8.dp), verticalAlignment = Alignment.CenterVertically) {
            Image(painterResource(R.drawable.mark), null, Modifier.height(26.dp))
            Spacer(Modifier.width(10.dp))
            Column {
                Text("waveod Studio", style = androidx.compose.material3.MaterialTheme.typography.titleLarge)
                Text("Android · pedal QME-200", color = Wv.label, style = androidx.compose.material3.MaterialTheme.typography.bodySmall)
            }
        }
        Spacer(Modifier.height(12.dp))
        HorizontalDivider(color = Wv.line)
        WvScreen.entries.forEach { screen ->
            val selected = state.screen == screen
            Row(
                Modifier
                    .fillMaxWidth()
                    .padding(horizontal = 10.dp, vertical = 2.dp)
                    .clip(RoundedCornerShape(8.dp))
                    .background(if (selected) Wv.raised else Color.Transparent)
                    .clickable { state.screen = screen; close() }
                    .padding(horizontal = 12.dp, vertical = 11.dp),
                verticalAlignment = Alignment.CenterVertically,
            ) {
                ScreenTag(screen)
                Spacer(Modifier.width(12.dp))
                Text(
                    screen.title,
                    color = if (selected) Wv.text else Wv.label,
                    style = androidx.compose.material3.MaterialTheme.typography.titleMedium,
                )
                if (selected) {
                    Spacer(Modifier.weight(1f))
                    Box(Modifier.size(6.dp).clip(CircleShape).background(Wv.accent))
                }
            }
        }
        Spacer(Modifier.weight(1f))
        HorizontalDivider(color = Wv.line)
        Row(Modifier.fillMaxWidth().clickable { onUpdate(); close() }.padding(horizontal = 20.dp, vertical = 12.dp),
            verticalAlignment = Alignment.CenterVertically) {
            Text("Atualizar app", color = Wv.text, style = androidx.compose.material3.MaterialTheme.typography.titleMedium,
                modifier = Modifier.weight(1f))
            Text("GitHub", color = Wv.off, style = androidx.compose.material3.MaterialTheme.typography.bodySmall)
        }
        HorizontalDivider(color = Wv.line)
        Text(
            "Firmware waveod  ·  protocolo ${state.status?.protocol ?: 0}",
            color = Wv.off,
            style = androidx.compose.material3.MaterialTheme.typography.labelSmall,
            modifier = Modifier.padding(20.dp),
        )
    }
}

@Composable
fun ScreenTag(screen: WvScreen) {
    val tag = when (screen) {
        WvScreen.Grid -> "GR"; WvScreen.Presets -> "PR"; WvScreen.Effects -> "FX"; WvScreen.Nam -> "NA"
        WvScreen.Irs -> "IR"; WvScreen.Drums -> "DR"; WvScreen.Global -> "GL"; WvScreen.Perf -> "PE"; WvScreen.Pedal -> "PD"
    }
    Box(
        Modifier.size(30.dp).clip(RoundedCornerShape(7.dp)).background(Wv.raised).border(1.dp, Wv.borderOff, RoundedCornerShape(7.dp)),
        contentAlignment = Alignment.Center,
    ) {
        Text(tag, color = Wv.accent, style = androidx.compose.material3.MaterialTheme.typography.labelSmall)
    }
}

@Composable
private fun ConnectionChip(status: LinkStatus?) {
    val ok = status?.phase == "connected"
    Row(
        Modifier.padding(end = 12.dp).clip(RoundedCornerShape(999.dp)).background(Wv.surface)
            .border(1.dp, Wv.line, RoundedCornerShape(999.dp)).padding(horizontal = 10.dp, vertical = 6.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Box(Modifier.size(7.dp).clip(CircleShape).background(if (ok) Wv.ok else Wv.accent))
        Spacer(Modifier.width(7.dp))
        Text(
            if (ok) "${status?.version}" else phaseText(status),
            color = if (ok) Wv.text else Wv.label,
            style = androidx.compose.material3.MaterialTheme.typography.labelSmall,
        )
    }
}

@Composable
private fun StatusBar(state: PedalState, onReamp: () -> Unit, onLevel: () -> Unit) {
    Row(
        Modifier.fillMaxWidth().background(Wv.surface).navigationBarsPadding()
            .padding(horizontal = 14.dp, vertical = 7.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Box(Modifier.size(7.dp).clip(CircleShape).background(if (state.connected) Wv.ok else Wv.accent))
        Spacer(Modifier.width(8.dp))
        val s = state.status
        Text(
            if (state.connected) "${s?.name}  ·  waveod ${s?.version}  ·  protocolo ${s?.protocol}"
            else phaseText(s),
            color = Wv.label,
            style = androidx.compose.material3.MaterialTheme.typography.bodySmall,
            maxLines = 1,
            overflow = TextOverflow.Ellipsis,
        )
        Spacer(Modifier.weight(1f))
        state.error?.let {
            Text(it, color = Wv.error, style = androidx.compose.material3.MaterialTheme.typography.bodySmall,
                maxLines = 1, overflow = TextOverflow.Ellipsis)
        }
        Spacer(Modifier.width(10.dp))
        TextButton(onClick = onLevel, contentPadding = androidx.compose.foundation.layout.PaddingValues(horizontal = 8.dp)) {
            Text("LEVEL", color = Wv.label, style = androidx.compose.material3.MaterialTheme.typography.labelSmall)
        }
        TextButton(onClick = onReamp, contentPadding = androidx.compose.foundation.layout.PaddingValues(horizontal = 8.dp)) {
            Text("REAMP", color = Wv.label, style = androidx.compose.material3.MaterialTheme.typography.labelSmall)
        }
    }
}

private fun phaseText(s: LinkStatus?): String = when (s?.phase) {
    "connected" -> "conectado"
    "starting" -> "iniciando…"
    "searching" -> if (s.code == "py.link_busy") "porta MIDI em uso" else "procurando o pedal…"
    "busy" -> "porta MIDI em uso"
    "silent" -> "o pedal não respondeu"
    "old" -> "firmware antigo (protocolo ${s.protocol})"
    "updating" -> "gravando firmware…"
    else -> s?.message?.ifBlank { "procurando o pedal…" } ?: "iniciando…"
}

@Composable
private fun ConnectScreen(state: PedalState) {
    val s = state.status
    Column(
        Modifier.fillMaxSize().verticalScroll(rememberScrollState()).padding(28.dp),
        horizontalAlignment = Alignment.CenterHorizontally,
        verticalArrangement = Arrangement.Center,
    ) {
        PedalGlyph()
        Spacer(Modifier.height(18.dp))
        Text(
            when (s?.phase) {
                "silent" -> "O pedal não respondeu"
                "busy" -> "A porta MIDI está em uso"
                "old" -> "Firmware antigo"
                else -> "Procurando o pedal…"
            },
            style = androidx.compose.material3.MaterialTheme.typography.displayLarge,
        )
        Spacer(Modifier.height(10.dp))
        Text(
            when (s?.phase) {
                "silent" -> "O pedal aparece no USB mas não fala o protocolo waveod. Ele está com o firmware waveod?"
                "busy" -> "Outro programa está com a porta MIDI do pedal. Feche o editor original ou o Studio clássico."
                "old" -> "O waveod do pedal (protocolo ${s.protocol}) é mais antigo que este app (protocolo 8)."
                else -> "O app conecta sozinho assim que o pedal aparecer. Não precisa fechar o programa."
            },
            color = Wv.label,
            style = androidx.compose.material3.MaterialTheme.typography.bodyLarge,
        )
        Spacer(Modifier.height(22.dp))
        Step("1", "Ligue o pedal na fonte e espere a tela inicial.")
        Step("2", "Conecte o cabo USB no celular: um cabo de dados, não só de carga.")
        Step("3", "Feche outros programas que usam o pedal (o editor original, o Studio clássico).")
        Spacer(Modifier.height(20.dp))
        Row(verticalAlignment = Alignment.CenterVertically) {
            Text("tentativa ${s?.attempts ?: 0}", color = Wv.off, style = androidx.compose.material3.MaterialTheme.typography.bodySmall)
            Spacer(Modifier.width(16.dp))
            Button(
                onClick = { state.retry() },
                colors = ButtonDefaults.buttonColors(containerColor = Wv.raised, contentColor = Wv.text),
                shape = RoundedCornerShape(8.dp),
            ) {
                Icon(Icons.Outlined.Refresh, null, Modifier.size(16.dp))
                Spacer(Modifier.width(8.dp))
                Text("Tentar agora")
            }
        }
        Spacer(Modifier.height(10.dp))
        Text(
            if (state.midiDevices.isEmpty()) "MIDI: nenhum dispositivo visível ao Android"
            else "MIDI: " + state.midiDevices.joinToString(" · "),
            color = Wv.off, style = androidx.compose.material3.MaterialTheme.typography.bodySmall,
            textAlign = androidx.compose.ui.text.style.TextAlign.Center,
        )
        if (s?.message?.isNotBlank() == true) {
            Spacer(Modifier.height(6.dp))
            Text(s.message, color = Wv.off, style = androidx.compose.material3.MaterialTheme.typography.bodySmall)
        }
    }
}

@Composable
private fun Step(n: String, text: String) {
    Row(Modifier.fillMaxWidth().padding(vertical = 9.dp), verticalAlignment = Alignment.Top) {
        Box(Modifier.size(26.dp).clip(CircleShape).border(1.dp, Wv.borderOff, CircleShape), contentAlignment = Alignment.Center) {
            Text(n, color = Wv.label, style = androidx.compose.material3.MaterialTheme.typography.labelSmall)
        }
        Spacer(Modifier.width(12.dp))
        Text(text, color = Wv.text, style = androidx.compose.material3.MaterialTheme.typography.bodyLarge)
    }
}

@Composable
private fun PedalGlyph() {
    Canvas(Modifier.size(120.dp)) {
        val stroke = Stroke(width = 3f)
        val accent = Wv.accent
        drawCircle(accent.copy(alpha = 0.14f), radius = size.minDimension / 2)
        drawCircle(accent, radius = size.minDimension / 2 - 2f, style = stroke)
        val w = size.width * 0.32f
        val h = size.height * 0.42f
        val left = (size.width - w) / 2
        val top = (size.height - h) / 2
        drawRoundRect(accent, Offset(left, top), Size(w, h), cornerRadius = androidx.compose.ui.geometry.CornerRadius(6f, 6f), style = stroke)
        drawCircle(accent, radius = 3.5f, center = Offset(left + w * 0.32f, top + h * 0.28f))
        drawCircle(accent, radius = 3.5f, center = Offset(left + w * 0.68f, top + h * 0.28f))
        drawCircle(accent, radius = 5f, center = Offset(left + w * 0.5f, top + h * 0.68f), style = stroke)
    }
}


@OptIn(androidx.compose.material3.ExperimentalMaterial3Api::class)
@Composable
private fun UpdateSheet(updater: AppUpdates?, onClose: () -> Unit) {
    var info by remember { mutableStateOf<kotlinx.serialization.json.JsonObject?>(null) }
    var error by remember { mutableStateOf<String?>(null) }
    var busy by remember { mutableStateOf(false) }
    var checking by remember { mutableStateOf(true) }
    var done by remember { mutableStateOf<kotlinx.serialization.json.JsonObject?>(null) }
    val scope = rememberCoroutineScope()

    fun check() {
        checking = true
        scope.launch(kotlinx.coroutines.Dispatchers.IO) {
            try {
                val r = updater?.check()
                withContext(kotlinx.coroutines.Dispatchers.Main) { info = r; checking = false }
            } catch (e: Exception) {
                withContext(kotlinx.coroutines.Dispatchers.Main) { error = e.message; checking = false }
            }
        }
    }
    LaunchedEffect(Unit) { check() }

    ModalBottomSheet(onDismissRequest = onClose, containerColor = Wv.surface, contentColor = Wv.text) {
        Column(Modifier.fillMaxWidth().padding(20.dp)) {
            Text("Atualizar o app", style = androidx.compose.material3.MaterialTheme.typography.headlineMedium)
            Spacer(Modifier.height(8.dp))
            when {
                checking -> Row(verticalAlignment = Alignment.CenterVertically) {
                    CircularProgressIndicator(Modifier.size(18.dp), color = Wv.accent, strokeWidth = 2.dp)
                    Spacer(Modifier.width(10.dp)); Text("Consultando as releases…", color = Wv.label)
                }
                info == null -> Text("Você já está na versão mais nova.", color = Wv.label)
                else -> {
                    val v = (info!!["version"] as? kotlinx.serialization.json.JsonPrimitive)?.content ?: ""
                    val size = ((info!!["size"] as? kotlinx.serialization.json.JsonPrimitive)?.content?.toLongOrNull() ?: 0L) / 1048576
                    Text("waveod Studio $v disponível ($size MB).", color = Wv.text,
                        style = androidx.compose.material3.MaterialTheme.typography.bodyLarge)
                    val notes = (info!!["notes"] as? kotlinx.serialization.json.JsonPrimitive)?.content.orEmpty()
                    if (notes.isNotBlank()) {
                        Spacer(Modifier.height(6.dp))
                        Text(notes.take(500), color = Wv.label, style = androidx.compose.material3.MaterialTheme.typography.bodySmall)
                    }
                    Spacer(Modifier.height(14.dp))
                    Button(
                        onClick = {
                            busy = true
                            scope.launch(kotlinx.coroutines.Dispatchers.IO) {
                                try {
                                    val r = updater!!.install()
                                    withContext(kotlinx.coroutines.Dispatchers.Main) { done = r; busy = false }
                                } catch (e: Exception) {
                                    withContext(kotlinx.coroutines.Dispatchers.Main) { error = e.message; busy = false }
                                }
                            }
                        },
                        enabled = !busy, modifier = Modifier.fillMaxWidth(), shape = RoundedCornerShape(8.dp),
                    ) {
                        if (busy) CircularProgressIndicator(Modifier.size(18.dp), color = Wv.accentInk, strokeWidth = 2.dp)
                        else Text("Baixar e instalar")
                    }
                    Spacer(Modifier.height(8.dp))
                    Text("O APK é conferido pelo SHA-256 e o instalador do Android abre no fim.", color = Wv.off,
                        style = androidx.compose.material3.MaterialTheme.typography.bodySmall)
                }
            }
            done?.let {
                Spacer(Modifier.height(10.dp))
                Text("Instalador aberto: confirme a atualização.", color = Wv.ok,
                    style = androidx.compose.material3.MaterialTheme.typography.bodyMedium)
            }
            error?.let {
                Spacer(Modifier.height(10.dp))
                Text(it, color = Wv.error, style = androidx.compose.material3.MaterialTheme.typography.bodySmall)
            }
            Spacer(Modifier.height(10.dp))
            TextButton(onClick = onClose, modifier = Modifier.fillMaxWidth()) { Text("Fechar") }
        }
    }
}
