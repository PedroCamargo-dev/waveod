package com.pedrocamargo.waveod

import android.content.Context
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import com.pedrocamargo.waveod.audio.AndroidModuleBuilder
import com.pedrocamargo.waveod.audio.AndroidToolchain
import com.pedrocamargo.waveod.core.protocol.Wvlib
import java.io.File
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNotNull
import org.junit.Assume.assumeNotNull
import org.junit.Test
import org.junit.runner.RunWith

/** On the device/emulator: the packaged clang compiles a real block into a module the loader accepts. */
@RunWith(AndroidJUnit4::class)
class ModuleToolchainTest {
    private fun extract(context: Context, assetDir: String, out: File) {
        for (n in context.assets.list(assetDir).orEmpty()) {
            val to = File(out, n)
            to.parentFile?.mkdirs()
            context.assets.open("$assetDir/$n").use { input -> to.outputStream().use { input.copyTo(it) } }
        }
    }

    @Test fun aBlockIsCompiledWithThePackagedToolchain() {
        val instrumentation = InstrumentationRegistry.getInstrumentation()
        val context = instrumentation.targetContext
        val toolchain = AndroidToolchain.find(context)
        assumeNotNull(toolchain)
        val sdkRoot = File(context.cacheDir, "sdk-test")
        extract(context, "sdk", File(sdkRoot, "sdk"))
        val source = File(context.cacheDir, "stereo_util.c")
        instrumentation.context.assets.open("stereo_util.c").use { input -> source.outputStream().use { input.copyTo(it) } }
        val built = try {
            AndroidModuleBuilder(sdkRoot, toolchain!!, File(context.cacheDir, "modules")).build(source)
        } catch (e: com.pedrocamargo.waveod.core.audio.ModuleBuilder.BuildError) {
            throw AssertionError("${e.message}\n${e.log}", e)
        }
        val module = Wvlib.describe(built.elf)
        assertNotNull(module)
        assertEquals(0x570f0001L, module.id)
        assertEquals("Stereo Util", module.name)
        assertEquals(15, module.menu)
        assertEquals(5, module.params.size)
        assertEquals(16, module.state)
    }
}
