package com.pedrocamargo.waveod

import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.compose.animation.Crossfade
import androidx.compose.animation.core.tween
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.res.painterResource
import androidx.core.view.WindowCompat
import com.pedrocamargo.waveod.app.session.PedalSession
import com.pedrocamargo.waveod.audio.AndroidCloneFit
import com.pedrocamargo.waveod.audio.AndroidUsbAudio
import com.pedrocamargo.waveod.audio.AndroidModuleBuilder
import com.pedrocamargo.waveod.audio.AndroidToolchain
import com.pedrocamargo.waveod.update.AndroidUpdater
import com.pedrocamargo.waveod.ui.WaveodApp
import com.pedrocamargo.waveod.ui.WaveodTheme
import com.pedrocamargo.waveod.usb.AndroidMidiPorts
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.cancel
import kotlinx.coroutines.delay

/** The Android app: native Kotlin, a Compose interface, the pedal on USB MIDI/audio. */
class MainActivity : ComponentActivity() {
    private val scope = CoroutineScope(SupervisorJob() + Dispatchers.IO)
    private lateinit var session: PedalSession
    private var audio: AndroidUsbAudio? = null

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        // o app é de tablet: no celular a tela fica no retrato, o tablet continua girando
        if (resources.configuration.smallestScreenWidthDp < 600) {
            requestedOrientation = android.content.pm.ActivityInfo.SCREEN_ORIENTATION_PORTRAIT
        }
        WindowCompat.setDecorFitsSystemWindows(window, false)
        com.pedrocamargo.waveod.i18n.AppLang.load(this)
        val demo = com.pedrocamargo.waveod.demo.DemoMode.enabled(this)
        if (!demo) audio = AndroidUsbAudio(this, filesDir)
        session = PedalSession(
            AndroidMidiPorts(this), scope,
            audio = audio, dataDir = filesDir, cloneFit = AndroidCloneFit.find(this),
            demo = if (demo) com.pedrocamargo.waveod.demo.DemoTransport(this) else null,
        )
        session.start()
        val version = packageManager.getPackageInfo(packageName, 0).versionName ?: "0.0.0"
        val updater = AndroidUpdater(this, java.io.File(cacheDir, "updates"), version)
        val prefs = Prefs(this)
        val builder = prepareSdk()?.let { root ->
            AndroidToolchain.find(this)?.let { AndroidModuleBuilder(root, it, java.io.File(cacheDir, "modules")) }
        }
        setContent {
            WaveodTheme {
                var splash by remember { mutableStateOf(true) }
                LaunchedEffect(Unit) {
                    delay(900)
                    splash = false
                }
                Crossfade(targetState = splash, animationSpec = tween(350), label = "splash") { show ->
                    if (show) SplashScreen() else WaveodApp(session, updater, builder, prefs)
                }
            }
        }
    }

    /** a marca da splash: o logo completo sobre o fundo preto, antes da interface */
    @Composable
    private fun SplashScreen() {
        Box(
            Modifier.fillMaxSize().background(Color(0xFF0A0A09)),
            contentAlignment = Alignment.Center,
        ) {
            Image(
                painter = painterResource(R.drawable.splash_full),
                contentDescription = null,
                modifier = Modifier.fillMaxWidth(0.72f),
            )
        }
    }

    /** the SDK's headers, sources and linker script, from the APK's assets into the cache */
    private fun prepareSdk(): java.io.File? {
        val root = java.io.File(cacheDir, "sdk-src")
        return try {
            val names = assets.list("sdk") ?: return null
            for (n in names) {
                val out = java.io.File(root, "sdk/$n")
                out.parentFile?.mkdirs()
                assets.open("sdk/$n").use { input -> out.outputStream().use { input.copyTo(it) } }
            }
            if (java.io.File(root, "sdk/wvfx.ld").exists()) root else null
        } catch (_: Exception) {
            null
        }
    }

    override fun onPause() {
        if (::session.isInitialized) session.pause()
        super.onPause()
    }

    override fun onResume() {
        super.onResume()
        if (::session.isInitialized) session.resume()
    }

    override fun onDestroy() {
        audio?.close()
        if (::session.isInitialized) session.close()
        scope.cancel()
        super.onDestroy()
    }
}
