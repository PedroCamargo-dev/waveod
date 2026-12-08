package com.pedrocamargo.waveod

import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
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

/** The Android app: native Kotlin, a Compose interface, the pedal on USB MIDI/audio. */
class MainActivity : ComponentActivity() {
    private val scope = CoroutineScope(SupervisorJob() + Dispatchers.IO)
    private lateinit var session: PedalSession
    private var audio: AndroidUsbAudio? = null

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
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
        val builder = prepareSdk()?.let { root ->
            AndroidToolchain.find(this)?.let { AndroidModuleBuilder(root, it, java.io.File(cacheDir, "modules")) }
        }
        setContent { WaveodTheme { WaveodApp(session, updater, builder) } }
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
