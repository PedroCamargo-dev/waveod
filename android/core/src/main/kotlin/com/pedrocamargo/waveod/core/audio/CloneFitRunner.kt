package com.pedrocamargo.waveod.core.audio

import java.io.File
import java.util.concurrent.TimeUnit

/**
 * A .nam converted into the original's Clone capture by tools/clonefit (the model renders the reference DI, the
 * Clone model is fitted to it). The app runs the converter it carries; the tests run the one built for the PC.
 */
class CloneFitRunner(private val exe: File, private val workDir: File) {
    companion object {
        const val STORED = 0x2000
        const val STEPS = 14
    }

    fun convert(nam: File, progress: ((Int, Int) -> Unit)? = null): ByteArray {
        if (!exe.isFile) throw IllegalStateException("py.clonefit_missing")
        workDir.mkdirs()
        val out = File(workDir, "clonefit-${System.nanoTime()}.clo")
        var done = 0
        val log = mutableListOf<String>()
        try {
            val process = ProcessBuilder(exe.absolutePath, nam.absolutePath, "builtin", out.absolutePath)
                .redirectErrorStream(true).start()
            process.inputStream.bufferedReader().use { reader ->
                while (true) {
                    val line = reader.readLine() ?: break
                    log += line
                    if (line.startsWith("rendering") || line.startsWith("fitting") || line.startsWith("saturation") ||
                        line.contains("iteration") || line.startsWith("wrote")) {
                        done++
                        progress?.invoke(minOf(done, STEPS), STEPS)
                    }
                }
            }
            if (!process.waitFor(10, TimeUnit.MINUTES)) {
                process.destroyForcibly()
                throw IllegalStateException("py.clonefit_failed")
            }
            if (process.exitValue() != 0) throw IllegalStateException("py.clonefit_failed")
            val data = out.readBytes()
            if (data.size < 0x88 || String(data, 0, 4, Charsets.ISO_8859_1) != "VTSI")
                throw IllegalStateException("py.clonefit_no_capture")
            return data
        } catch (e: IllegalStateException) {
            throw e
        } catch (e: Exception) {
            throw IllegalStateException("py.clonefit_failed")
        } finally {
            out.delete()
        }
    }
}
