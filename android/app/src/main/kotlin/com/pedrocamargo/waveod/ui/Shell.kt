package com.pedrocamargo.waveod.ui

import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.horizontalScroll
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.RowScope
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.pedrocamargo.waveod.core.link.LinkStatus
import com.pedrocamargo.waveod.i18n.t
import com.pedrocamargo.waveod.i18n.tr

/**
 * The app's chrome, one system for every screen: the nine tabs on top (as waveod Studio's top bar), a screen
 * header with the title and its actions, then the content. The connection is the only thing in the status bar.
 */
@Composable
fun WvTabs(state: PedalState) {
    Box(Modifier.fillMaxWidth().height(42.dp).background(Wv.bg)) {
        Row(
            Modifier.fillMaxWidth().horizontalScroll(rememberScrollState()).padding(horizontal = 10.dp),
        ) {
            WvScreen.entries.forEach { screen ->
                if (screen == WvScreen.Controls) return@forEach   // the preset's controls open from the preset
                val on = state.screen == screen
                Column(
                    Modifier.clickable { state.screen = screen }.padding(horizontal = 11.dp),
                    horizontalAlignment = Alignment.CenterHorizontally,
                ) {
                    Spacer(Modifier.height(10.dp))
                    Text(
                        t(screen.tabKey), color = if (on) Wv.text else Wv.label,
                        style = MaterialTheme.typography.labelLarge.copy(fontSize = 12.sp, letterSpacing = 0.7.sp),
                        maxLines = 1,
                    )
                    Spacer(Modifier.height(9.dp))
                    Box(
                        Modifier.height(2.dp).width(if (on) 18.dp else 0.dp)
                            .clip(RoundedCornerShape(2.dp)).background(Wv.accent),
                    )
                }
            }
        }
        // the tabs scroll: the fade says there are more to the right
        Box(
            Modifier.align(Alignment.CenterEnd).width(26.dp).fillMaxHeight()
                .background(Brush.horizontalGradient(listOf(Color.Transparent, Wv.bg))),
        )
    }
    HorizontalDivider(color = Wv.line)
}

/** Every screen starts the same way: what it is on the left, what you can do on the right. */
@Composable
fun ScreenHeader(
    title: String,
    subtitle: String? = null,
    actions: @Composable RowScope.() -> Unit = {},
    second: (@Composable RowScope.() -> Unit)? = null,
) {
    Column(Modifier.fillMaxWidth().background(Wv.bg)) {
        BoxWithConstraints {
            val narrow = maxWidth < 600.dp
            Column {
                Row(
                    Modifier.fillMaxWidth().padding(start = 20.dp, end = 12.dp, top = 14.dp,
                        bottom = if (narrow) 6.dp else 12.dp),
                    verticalAlignment = Alignment.CenterVertically,
                ) {
                    Column(Modifier.weight(1f)) {
                        Text(title, color = Wv.text, style = MaterialTheme.typography.headlineMedium,
                            maxLines = 1, overflow = TextOverflow.Ellipsis)
                        if (subtitle != null) {
                            Spacer(Modifier.height(2.dp))
                            Text(subtitle, color = Wv.label, style = MaterialTheme.typography.bodySmall,
                                maxLines = 1, overflow = TextOverflow.Ellipsis)
                        }
                    }
                    if (!narrow) {
                        Spacer(Modifier.width(12.dp))
                        Row(horizontalArrangement = Arrangement.spacedBy(6.dp), verticalAlignment = Alignment.CenterVertically) {
                            actions()
                        }
                    }
                }
                if (narrow) {
                    // the actions get their own row and scroll: the title keeps its width
                    Row(
                        Modifier.fillMaxWidth().horizontalScroll(rememberScrollState())
                            .padding(start = 20.dp, end = 12.dp, bottom = 10.dp),
                        horizontalArrangement = Arrangement.spacedBy(6.dp),
                        verticalAlignment = Alignment.CenterVertically,
                    ) { actions() }
                }
            }
        }
        if (second != null) {
            Row(
                Modifier.fillMaxWidth().padding(start = 20.dp, end = 12.dp, bottom = 10.dp)
                    .horizontalScroll(rememberScrollState()),
                horizontalArrangement = Arrangement.spacedBy(6.dp),
                verticalAlignment = Alignment.CenterVertically,
            ) { second() }
        }
        HorizontalDivider(color = Wv.line)
    }
}

/** a group inside a screen: "Pedal", "Ferramentas", "Cenas" (one step below the screen header) */
@Composable
fun SectionTitle(text: String, trailing: @Composable RowScope.() -> Unit = {}) {
    Row(
        Modifier.fillMaxWidth().padding(start = 20.dp, end = 12.dp, top = 18.dp, bottom = 8.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Box(Modifier.size(3.dp, 16.dp).clip(RoundedCornerShape(2.dp)).background(Wv.accent))
        Spacer(Modifier.width(9.dp))
        Text(tr(text).uppercase(), color = Wv.text, style = MaterialTheme.typography.titleLarge,
            letterSpacing = 0.6.sp, modifier = Modifier.weight(1f))
        trailing()
    }
}

/** a filter/choice chip, the same everywhere */
@Composable
fun WvChip(label: String, selected: Boolean, onClick: () -> Unit) {
    Box(
        Modifier.clip(RoundedCornerShape(6.dp))
            .background(if (selected) Wv.accent else Wv.raised)
            .clickable { onClick() }
            .padding(horizontal = 9.dp, vertical = 5.dp),
    ) {
        Text(
            label, color = if (selected) Wv.accentInk else Wv.label,
            style = MaterialTheme.typography.labelSmall, maxLines = 1,
        )
    }
}

/** the connection pill: the only indicator the chrome carries */
@Composable
fun ConnectionChip(status: LinkStatus?) {
    val ok = status?.phase == "connected"
    Row(
        Modifier.clip(RoundedCornerShape(999.dp)).background(Wv.surface)
            .padding(horizontal = 10.dp, vertical = 6.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Box(Modifier.size(7.dp).clip(CircleShape).background(if (ok) Wv.ok else Wv.accent))
        Spacer(Modifier.width(7.dp))
        Text(
            if (ok) status?.version.orEmpty() else phaseText(status),
            color = if (ok) Wv.text else Wv.label,
            style = MaterialTheme.typography.labelSmall, maxLines = 1,
        )
    }
}

internal fun phaseText(s: LinkStatus?): String = when (s?.phase) {
    "connected" -> tr("conectado")
    "starting" -> tr("iniciando…")
    "searching" -> if (s.code == "py.link_busy") tr("porta MIDI em uso") else tr("procurando o pedal…")
    "busy" -> tr("porta MIDI em uso")
    "silent" -> tr("o pedal não respondeu")
    "old" -> tr("firmware antigo (protocolo %d)").format(s.protocol)
    "boot" -> tr("modo de atualização")
    "updating" -> tr("gravando firmware…")
    else -> s?.message?.ifBlank { tr("procurando o pedal…") } ?: tr("iniciando…")
}
