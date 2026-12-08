package com.pedrocamargo.waveod.ui

import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Shapes
import androidx.compose.material3.Typography
import androidx.compose.material3.darkColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.Font
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.pedrocamargo.waveod.R

/** The pedal's identity (DESIGN.md): near-black, amber, one colour per effect menu. */
object Wv {
    val bg = Color(0xFF0A0A09)
    val surface = Color(0xFF121210)
    val raised = Color(0xFF1A1917)
    val line = Color(0xFF1F1E1C)
    val track = Color(0xFF22211F)
    val wire = Color(0xFF3A3936)
    val borderOff = Color(0xFF2E2D2A)
    val dim = Color(0xFF4A4844)
    val off = Color(0xFF5E5C57)
    val label = Color(0xFF8A8780)
    val text = Color(0xFFEDEBE6)
    val accent = Color(0xFFF2AF48)
    val accentInk = Color(0xFF1B1305)
    val ok = Color(0xFF75DF8F)
    val error = Color(0xFFFB5855)
    // the pedal's 16 menus, exactly as src/ui/theme.c and studio/ui/src/lib/menus.ts list them
    val menu = listOf(
        Color(0xFF17D0D8),   // 0 DYN
        Color(0xFFE698DF),   // 1 FX
        Color(0xFFFE93A4),   // 2 WAH
        Color(0xFFFF958D),   // 3 DRV
        Color(0xFFF4A25C),   // 4 AMP
        Color(0xFFD1B64A),   // 5 CAB
        Color(0xFFD1B64A),   // 6 IR
        Color(0xFF80CD82),   // 7 EQ
        Color(0xFFC4A4FE),   // 8 MOD
        Color(0xFF73BDFF),   // 9 DLY
        Color(0xFF36D2BA),   // 10 RVB
        Color(0xFFFD9976),   // 11 CLONE
        Color(0xFF9FB0FF),   // 12 LOOP
        Color(0xFF9FB0FF),   // 13 SEND
        Color(0xFF9FB0FF),   // 14 RETURN
        Color(0xFFB5C159),   // 15 VOL
    )
    // the fill of a selected block: the same per-menu darks as studio/ui/src/lib/menus.ts
    val menuDark = listOf(
        Color(0xFF002528),   // 0 DYN
        Color(0xFF2B1729),   // 1 FX
        Color(0xFF31151A),   // 2 WAH
        Color(0xFF321614),   // 3 DRV
        Color(0xFF2F1A07),   // 4 AMP
        Color(0xFF261F03),   // 5 CAB
        Color(0xFF261F03),   // 6 IR
        Color(0xFF102511),   // 7 EQ
        Color(0xFF231A31),   // 8 MOD
        Color(0xFF0D2034),   // 9 DLY
        Color(0xFF002620),   // 10 RVB
        Color(0xFF31170E),   // 11 CLONE
        Color(0xFF191D34),   // 12 LOOP
        Color(0xFF191D34),   // 13 SEND
        Color(0xFF191D34),   // 14 RETURN
        Color(0xFF1F2206),   // 15 VOL
    )
    val menuNames = listOf("DYN", "FX", "WAH", "DRV", "AMP", "CAB", "IR", "EQ", "MOD", "DLY", "RVB", "CLONE",
        "LOOP", "SND", "RTN", "VOL")

    val display = FontFamily(
        Font(R.font.barlow_medium, FontWeight.Medium),
        Font(R.font.barlow_semibold, FontWeight.SemiBold),
        Font(R.font.barlow_bold, FontWeight.Bold),
    )
    val body = FontFamily(
        Font(R.font.plex_regular, FontWeight.Normal),
        Font(R.font.plex_medium, FontWeight.Medium),
    )
    val mono = FontFamily(Font(R.font.plex_mono, FontWeight.Medium))
}

private val colors = darkColorScheme(
    primary = Wv.accent,
    onPrimary = Wv.accentInk,
    background = Wv.bg,
    onBackground = Wv.text,
    surface = Wv.surface,
    onSurface = Wv.text,
    surfaceVariant = Wv.raised,
    onSurfaceVariant = Wv.label,
    outline = Wv.borderOff,
    error = Wv.error,
)

private val type = Typography(
    displayLarge = TextStyle(fontFamily = Wv.display, fontSize = 30.sp, fontWeight = FontWeight.Bold, lineHeight = 32.sp),
    headlineMedium = TextStyle(fontFamily = Wv.display, fontSize = 24.sp, fontWeight = FontWeight.SemiBold, lineHeight = 28.sp),
    titleLarge = TextStyle(fontFamily = Wv.display, fontSize = 20.sp, fontWeight = FontWeight.SemiBold, lineHeight = 24.sp),
    titleMedium = TextStyle(fontFamily = Wv.display, fontSize = 16.sp, fontWeight = FontWeight.SemiBold, lineHeight = 20.sp),
    labelLarge = TextStyle(fontFamily = Wv.display, fontSize = 14.sp, fontWeight = FontWeight.SemiBold, letterSpacing = 0.4.sp),
    bodyLarge = TextStyle(fontFamily = Wv.body, fontSize = 15.sp, lineHeight = 21.sp),
    bodyMedium = TextStyle(fontFamily = Wv.body, fontSize = 13.5.sp, lineHeight = 19.sp),
    bodySmall = TextStyle(fontFamily = Wv.body, fontSize = 12.sp, lineHeight = 16.sp),
    labelSmall = TextStyle(fontFamily = Wv.display, fontSize = 11.sp, fontWeight = FontWeight.SemiBold, letterSpacing = 0.8.sp),
)

@Composable
fun WaveodTheme(content: @Composable () -> Unit) {
    MaterialTheme(
        colorScheme = colors,
        typography = type,
        shapes = Shapes(
            extraSmall = RoundedCornerShape(4.dp),
            small = RoundedCornerShape(6.dp),
            medium = RoundedCornerShape(10.dp),
            large = RoundedCornerShape(14.dp),
        ),
        content = content,
    )
}
