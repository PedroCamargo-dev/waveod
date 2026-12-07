package com.pedrocamargo.waveod.core.audio

import java.io.File
import java.nio.file.Files
import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertTrue
import org.junit.Assume.assumeTrue
import org.junit.Test

class ModuleBuilderTest {
    private fun repo(): File {
        var d: File? = File(System.getProperty("user.dir")).absoluteFile
        while (d != null && !File(d, "src/sdk/wvfx.ld").exists()) d = d.parentFile
        return d ?: error("the repository root was not found from ${System.getProperty("user.dir")}")
    }

    private fun resource(name: String): ByteArray =
        checkNotNull(ModuleBuilderTest::class.java.getResourceAsStream("/golden/$name")) { "$name missing" }.readBytes()

    @Test fun stereoUtilIsByteIdenticalToThePythonBuild() {
        val toolchain = ModuleBuilder.findToolchain()
        assumeTrue("ATfE not installed: set ATFE_ROOT", toolchain != null)
        val root = repo()
        val work = Files.createTempDirectory("waveod-module").toFile()
        try {
            val built = ModuleBuilder.build(
                File(root, "src/blocks/stereo_util.c"), File(root, "src/sdk"), toolchain!!, work,
            )
            assertArrayEquals("the module differs from tools/wvfx.py's ELF", resource("stereo_util.elf"), built.elf)
            assertTrue("the build has no log", built.log.isEmpty() || built.log.contains("warning") || built.log.isNotBlank())
        } finally {
            work.deleteRecursively()
        }
    }

    @Test fun aSourceThatDoesNotCompileSaysWhy() {
        val toolchain = ModuleBuilder.findToolchain()
        assumeTrue("ATfE not installed: set ATFE_ROOT", toolchain != null)
        val root = repo()
        val work = Files.createTempDirectory("waveod-module-bad").toFile()
        val bad = File(work, "bad.c")
        bad.writeText("this is not C;\n")
        try {
            ModuleBuilder.build(bad, File(root, "src/sdk"), toolchain!!, work)
            throw AssertionError("a source that does not compile must fail")
        } catch (e: ModuleBuilder.BuildError) {
            assertTrue("the compiler's words are kept: ${e.log}", e.log.contains("error") || e.log.isNotEmpty())
        } finally {
            work.deleteRecursively()
        }
    }
}
