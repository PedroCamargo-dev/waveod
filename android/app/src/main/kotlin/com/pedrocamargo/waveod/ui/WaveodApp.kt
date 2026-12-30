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
import androidx.compose.foundation.layout.statusBarsPadding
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
import androidx.compose.material.icons.outlined.MoreVert
import androidx.compose.material.icons.outlined.Refresh
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.DropdownMenu
import androidx.compose.material3.DropdownMenuItem
import androidx.compose.ui.platform.LocalContext
import com.pedrocamargo.waveod.i18n.AppLang
import com.pedrocamargo.waveod.i18n.Lang
import com.pedrocamargo.waveod.i18n.t
import com.pedrocamargo.waveod.demo.DemoMode
import com.pedrocamargo.waveod.i18n.tr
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
import kotlinx.serialization.json.JsonObject
import kotlinx.serialization.json.JsonPrimitive
import com.pedrocamargo.waveod.core.protocol.Commands
import com.pedrocamargo.waveod.core.protocol.Param
import com.pedrocamargo.waveod.core.protocol.PresetEntry
import com.pedrocamargo.waveod.core.protocol.PresetCodec
import com.pedrocamargo.waveod.core.protocol.Rig
import com.pedrocamargo.waveod.core.protocol.RigBlock
import kotlin.math.roundToInt
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import androidx.compose.foundation.Image

@OptIn(androidx.compose.material3.ExperimentalMaterial3Api::class)
@Composable
fun WaveodApp(
    session: PedalSession,
    updater: AppUpdates? = null,
    builder: com.pedrocamargo.waveod.audio.AndroidModuleBuilder? = null,
    prefs: com.pedrocamargo.waveod.Prefs? = null,
) {
    val scope = rememberCoroutineScope()
    val cacheDir = LocalContext.current.cacheDir
    val state = remember { PedalState(session, scope, prefs, cacheDir).also { it.start() } }
    var updateOpen by remember { mutableStateOf(false) }
    var available by remember { mutableStateOf<JsonObject?>(null) }
    LaunchedEffect(updater) {
        state.checkFirmware()
        if (updater != null) {
            available = withContext(Dispatchers.IO) { runCatching { updater.check() }.getOrNull() }
        }
    }
    var reampOpen by remember { mutableStateOf(false) }
    var levelOpen by remember { mutableStateOf(false) }
    Scaffold(
        containerColor = Wv.bg,
        contentWindowInsets = androidx.compose.foundation.layout.WindowInsets(0, 0, 0, 0),
        topBar = { WaveodTopBar(state, available) { updateOpen = true } },
        bottomBar = { StatusBar(state) },
    ) { pad ->
        Box(Modifier.padding(pad).fillMaxSize()) {
            if (!state.connected) {
                ConnectScreen(state)
            } else if (state.controlsOpen) {
                // CONTROLES belongs to the preset (or the global table): it opens over the screen it came from
                ControlsScreen(session, state) {
                    state.controlsOpen = false
                    state.controlsIndex = null
                }
            } else when (state.screen) {
                WvScreen.Grid -> GradeScreen(state)
                WvScreen.Presets -> PresetsScreen(session, state)
                WvScreen.Effects -> EffectsScreen(session, state)
                WvScreen.Nam -> NamScreen(session, state)
                WvScreen.Irs -> IrsScreen(session, state)
                WvScreen.Captures -> CapturesScreen(session, state)
                WvScreen.Levels -> LevelsScreen(session, state)
                WvScreen.DeviceCapture -> DeviceCaptureScreen(session, state)
                WvScreen.Drums -> DrumsScreen(session, state)
                WvScreen.Global -> GlobalScreen(session, state)
                WvScreen.Controls -> ControlsScreen(session, state)
                WvScreen.Perf -> PerfScreen(session, state, builder)
                WvScreen.Pedal -> PedalScreen(session, state, onReamp = { reampOpen = true }, onLevel = { levelOpen = true })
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
private fun WaveodTopBar(state: PedalState, update: JsonObject?, onUpdate: () -> Unit) {
    var menu by remember { mutableStateOf(false) }
    var languageOpen by remember { mutableStateOf(false) }
    val context = LocalContext.current
    Column(Modifier.fillMaxWidth().background(Wv.bg).statusBarsPadding()) {
        Row(
            Modifier.fillMaxWidth().padding(start = 16.dp, end = 8.dp, top = 6.dp, bottom = 2.dp),
            verticalAlignment = Alignment.CenterVertically,
        ) {
            Image(painterResource(R.drawable.mark), null, Modifier.height(22.dp))
            Spacer(Modifier.width(9.dp))
            Text(tr("waveod"), color = Wv.text, style = androidx.compose.material3.MaterialTheme.typography.titleLarge)
            Spacer(Modifier.width(4.dp))
            Text("Studio", color = Wv.label, style = androidx.compose.material3.MaterialTheme.typography.titleLarge)
            Spacer(Modifier.weight(1f))
            ConnectionChip(state.status)
            Box {
                IconButton(onClick = { menu = true }) {
                    Icon(Icons.Outlined.MoreVert, "Mais", tint = Wv.label, modifier = Modifier.size(20.dp))
                }
                if (update != null) {
                    Box(
                        Modifier.align(Alignment.TopEnd).padding(top = 6.dp, end = 6.dp).size(7.dp)
                            .clip(CircleShape).background(Wv.accent),
                    )
                }
                DropdownMenu(expanded = menu, onDismissRequest = { menu = false }, containerColor = Wv.raised) {
                    val v = (update?.get("version") as? JsonPrimitive)?.content
                    DropdownMenuItem(text = { Text(t("update.menu") + (v?.let { " (v$it)" } ?: "")) },
                        onClick = { menu = false; onUpdate() })
                    DropdownMenuItem(text = { Text(t("title.language") + "…") },
                        onClick = { menu = false; languageOpen = true })
                    if (DemoMode.enabled(context)) {
                        DropdownMenuItem(text = { Text(t("demo.exit")) }, onClick = {
                            menu = false
                            DemoMode.set(context, false)
                            (context as? android.app.Activity)?.recreate()
                        })
                    }
                }
            }
        }
        WvTabs(state)
    }
    if (languageOpen) LanguageDialog(onClose = { languageOpen = false })
}

/** the app's own language: the system's or one of the five of the shared catalog */
@Composable
private fun LanguageDialog(onClose: () -> Unit) {
    val context = LocalContext.current
    AlertDialog(
        onDismissRequest = onClose,
        title = { Text(t("title.language")) },
        text = {
            Column {
                @Composable
                fun row(label: String, value: Lang?, current: Boolean) {
                    Row(
                        Modifier.fillMaxWidth().clickable {
                            AppLang.set(context, value)
                            onClose()
                        }.padding(vertical = 10.dp),
                        verticalAlignment = Alignment.CenterVertically,
                    ) {
                        Text(label, color = if (current) Wv.accent else Wv.text,
                            style = androidx.compose.material3.MaterialTheme.typography.bodyLarge,
                            modifier = Modifier.weight(1f))
                        if (current) Text("✓", color = Wv.accent)
                    }
                }
                row(t("language.system"), null, AppLang.choice == null)
                Lang.entries.forEach { l -> row(l.label, l, AppLang.choice == l) }
            }
        },
        confirmButton = { TextButton(onClick = onClose) { Text(t("common.close")) } },
        containerColor = Wv.surface, textContentColor = Wv.text, titleContentColor = Wv.text,
    )
}

@Composable
private fun StatusBar(state: PedalState) {
    val m = state.meters
    val metering = state.connected && (state.status?.protocol ?: 0) >= Commands.METERS_PROTOCOL && m.live
    Column(
        Modifier.fillMaxWidth().background(Wv.surface).navigationBarsPadding()
            .padding(horizontal = 16.dp, vertical = 7.dp),
    ) {
        Row(verticalAlignment = Alignment.CenterVertically) {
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
                modifier = Modifier.weight(1f),
            )
            state.error?.let {
                Text(it, color = Wv.error, style = androidx.compose.material3.MaterialTheme.typography.bodySmall,
                    maxLines = 1, overflow = TextOverflow.Ellipsis)
            }
        }
        if (metering) {
            Spacer(Modifier.height(5.dp))
            Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(10.dp)) {
                BarMeter("IN", m.level[0], m.peak[0])
                if (m.preset) BarMeter("PRESET", m.level[1], m.peak[1])
                BarMeter("OUT", m.level[2], m.peak[2])
                Text("DSP ${Math.round(m.dsp)}%", color = Wv.label,
                    style = androidx.compose.material3.MaterialTheme.typography.labelSmall, maxLines = 1)
            }
        }
    }
}

/** the pedal's top-bar meter ballistics on the status bar: 12 segments, 4 dB each (-48..0 dBFS) */
@Composable
private fun BarMeter(label: String, level: Float, peak: Float) {
    Row(verticalAlignment = Alignment.CenterVertically) {
        Text(label, color = Wv.label, style = androidx.compose.material3.MaterialTheme.typography.labelSmall,
            maxLines = 1)
        Spacer(Modifier.width(4.dp))
        val lit = Math.round(level * 12)
        val pk = Math.min(11, Math.round(peak * 12) - 1)
        Row(horizontalArrangement = Arrangement.spacedBy(1.5.dp)) {
            for (k in 0 until 12) {
                val on = k < lit || k == pk
                val color = when {
                    k >= 10 -> if (on) Wv.error else Wv.track
                    k >= 8 -> if (on) Color(0xFFE0A030) else Wv.track
                    else -> if (on) Wv.ok else Wv.track
                }
                Box(Modifier.width(2.5.dp).height(8.dp).clip(RoundedCornerShape(1.dp)).background(color))
            }
        }
    }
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
                "silent" -> t("connect.title_silent")
                "busy" -> t("connect.title_busy")
                "old" -> t("connect.title_old")
                "boot" -> tr("Pedal no modo de atualização")
                else -> t("connect.title_search")
            },
            style = androidx.compose.material3.MaterialTheme.typography.displayLarge,
        )
        Spacer(Modifier.height(10.dp))
        Text(
            when (s?.phase) {
                "silent" -> t("connect.hint_silent")
                "busy" -> t("connect.hint_busy")
                "old" -> t("connect.hint_old").format(s.protocol)
                "boot" -> tr("A gravação anterior não terminou.")
                else -> t("connect.hint_search")
            },
            color = Wv.label,
            style = androidx.compose.material3.MaterialTheme.typography.bodyLarge,
        )
        if (s?.phase == "boot") {
            Spacer(Modifier.height(18.dp))
            FirmwareCard(state, recovery = true)
        }
        if (state.firmwareBusy) {
            Spacer(Modifier.height(18.dp))
            Text(
                tr("Gravando e restaurando os presets… não desconecte o pedal."),
                color = Wv.accent,
                style = androidx.compose.material3.MaterialTheme.typography.bodyMedium,
            )
            Spacer(Modifier.height(8.dp))
            FirmwareProgressBar(state)
            Spacer(Modifier.height(8.dp))
            OutlinedButton(onClick = { state.cancelFirmware() }) { Text(tr("Cancelar gravação")) }
        }
        state.firmwareError?.let {
            Spacer(Modifier.height(12.dp))
            Text(it, color = Wv.error, style = androidx.compose.material3.MaterialTheme.typography.bodySmall)
        }
        Spacer(Modifier.height(22.dp))
        Step("1", t("connect.step1"))
        Step("2", t("connect.step2"))
        Step("3", t("connect.step3"))
        Spacer(Modifier.height(20.dp))
        Row(verticalAlignment = Alignment.CenterVertically) {
            Text(t("connect.attempt").format(s?.attempts ?: 0), color = Wv.off, style = androidx.compose.material3.MaterialTheme.typography.bodySmall)
            Spacer(Modifier.width(16.dp))
            Button(
                onClick = { state.retry() },
                colors = ButtonDefaults.buttonColors(containerColor = Wv.raised, contentColor = Wv.text),
                shape = RoundedCornerShape(8.dp),
            ) {
                Icon(Icons.Outlined.Refresh, null, Modifier.size(16.dp))
                Spacer(Modifier.width(8.dp))
                Text(t("connect.try"))
            }
        }
        Spacer(Modifier.height(12.dp))
        val context = LocalContext.current
        OutlinedButton(
            onClick = {
                DemoMode.set(context, true)
                (context as? android.app.Activity)?.recreate()
            },
            shape = RoundedCornerShape(8.dp),
        ) { Text(t("demo.enter")) }
        Spacer(Modifier.height(10.dp))
        Text(
            if (state.midiDevices.isEmpty()) t("connect.midi_none")
            else t("connect.midi").format(state.midiDevices.joinToString(" · ")),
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
            Text(t("title.update"), style = androidx.compose.material3.MaterialTheme.typography.headlineMedium)
            Spacer(Modifier.height(8.dp))
            when {
                checking -> Row(verticalAlignment = Alignment.CenterVertically) {
                    CircularProgressIndicator(Modifier.size(18.dp), color = Wv.accent, strokeWidth = 2.dp)
                    Spacer(Modifier.width(10.dp)); Text(t("update.checking"), color = Wv.label)
                }
                info == null -> Text(t("update.none"), color = Wv.label)
                else -> {
                    val v = (info!!["version"] as? kotlinx.serialization.json.JsonPrimitive)?.content ?: ""
                    val size = ((info!!["size"] as? kotlinx.serialization.json.JsonPrimitive)?.content?.toLongOrNull() ?: 0L) / 1048576
                    Text(t("update.available").format(v, size), color = Wv.text,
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
                        else Text(t("update.download"))
                    }
                    Spacer(Modifier.height(8.dp))
                    Text(t("update.notes"), color = Wv.off,
                        style = androidx.compose.material3.MaterialTheme.typography.bodySmall)
                }
            }
            done?.let {
                Spacer(Modifier.height(10.dp))
                Text(t("update.installer_open"), color = Wv.ok,
                    style = androidx.compose.material3.MaterialTheme.typography.bodyMedium)
            }
            error?.let {
                Spacer(Modifier.height(10.dp))
                val message = if (it == "update.other_key") t("update.other_key") else it
                Text(message, color = Wv.error, style = androidx.compose.material3.MaterialTheme.typography.bodySmall)
            }
            Spacer(Modifier.height(10.dp))
            TextButton(onClick = onClose, modifier = Modifier.fillMaxWidth()) { Text(t("common.close")) }
        }
    }
}
