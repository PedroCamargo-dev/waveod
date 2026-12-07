package com.pedrocamargo.waveod.audio

import android.content.Context
import com.pedrocamargo.waveod.core.audio.CloneFitRunner
import java.io.File

/** The Clone converter the APK carries: an executable packed as libclonefit.so (or one in the app's files). */
object AndroidCloneFit {
    fun find(context: Context): CloneFitRunner? {
        val native = File(context.applicationInfo.nativeLibraryDir, "libclonefit.so")
        val files = listOf(
            File(context.filesDir, "clonefit"),
            File(context.filesDir, "clonefit/clonefit"),
        )
        for (exe in listOf(native) + files) {
            if (exe.isFile) {
                exe.setExecutable(true)
                if (exe.canExecute()) return CloneFitRunner(exe, File(context.cacheDir, "clonefit"))
            }
        }
        return null
    }
}
