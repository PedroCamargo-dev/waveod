package com.pedrocamargo.waveod.core.audio

import java.io.File
import java.nio.file.Files
import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assume.assumeTrue
import org.junit.Test

class CloneFitRunnerTest {
    private fun repo(): File {
        var d: File? = File(System.getProperty("user.dir")).absoluteFile
        while (d != null && !File(d, "src/sdk/wvfx.ld").exists()) d = d.parentFile
        return d ?: error("the repository root was not found")
    }

    private fun resource(name: String): ByteArray =
        checkNotNull(CloneFitRunnerTest::class.java.getResourceAsStream("/golden/$name")) { "$name missing" }.readBytes()

    @Test fun theTestNamBecomesThePythonCapture() {
        val root = repo()
        val exe = File(root, "out/clonefit/clonefit")
        assumeTrue("clonefit not built: python tools/wvbuild.py clonefit", exe.isFile)
        val work = Files.createTempDirectory("waveod-clonefit").toFile()
        var steps = 0
        try {
            val data = CloneFitRunner(exe, work).convert(
                File(root, "android/core/src/test/resources/golden/test.nam"),
            ) { done, total -> steps = done }
            assertEquals(0x2288, data.size)
            assertEquals("VTSI", String(data, 0, 4, Charsets.ISO_8859_1))
            assertArrayEquals("the capture differs from clonefit.py's", resource("test.clo"), data)
            assertEquals(CloneFitRunner.STEPS, steps)
        } finally {
            work.deleteRecursively()
        }
    }
}
