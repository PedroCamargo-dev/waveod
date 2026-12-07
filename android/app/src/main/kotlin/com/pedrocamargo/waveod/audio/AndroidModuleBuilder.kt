package com.pedrocamargo.waveod.audio

import android.content.Context
import android.os.Build
import com.pedrocamargo.waveod.core.audio.ModuleBuilder
import java.io.File

/**
 * Where the module compiler lives on the device: clang and ld.lld packaged as libclang.so / libld.lld.so in the
 * APK's native libraries, their builtin headers in the assets, and the libraries they need in the native dir.
 */
object AndroidToolchain {
    fun find(context: Context): ModuleBuilder.Toolchain? {
        val native = File(context.applicationInfo.nativeLibraryDir)
        val clangSrc = File(native, "libclang.so")
        val ldSrc = File(native, "libld.lld.so")
        if (!clangSrc.isFile || !ldSrc.isFile) return null
        // Android 10+ refuses to execute a file written to the app's data; the native dir is executable
        val clang = clangSrc
        val ld = ldSrc
        clang.setExecutable(true)
        ld.setExecutable(true)
        if (!clang.canExecute() || !ld.canExecute()) return null
        val base = File(context.filesDir, "toolchain")
        val abi = Build.SUPPORTED_ABIS.firstOrNull { it == "arm64-v8a" || it == "x86_64" } ?: return null
        extract(context, "toolchain/lib/$abi", File(base, "lib/$abi"))
        extract(context, "toolchain/clang/include", File(base, "lib/clang/21/include"))
        val resource = File(base, "lib/clang/21")
        val lib = File(base, "lib/$abi")
        return ModuleBuilder.Toolchain(
            clang, ld, resource,
            "${native.absolutePath}:${lib.absolutePath}",
            ldFlavor = !ld.name.startsWith("ld.lld"),
        )
    }

    private fun extract(context: Context, assetDir: String, out: File) {
        val names = try {
            context.assets.list(assetDir) ?: return
        } catch (_: Exception) {
            return
        }
        for (n in names) {
            val to = File(out, n)
            if (to.isFile) continue
            try {
                to.parentFile?.mkdirs()
                context.assets.open("$assetDir/$n").use { input -> to.outputStream().use { input.copyTo(it) } }
            } catch (_: Exception) {
            }
        }
    }
}

/**
 * The block builder of the app: the SDK sources extracted from the assets and the toolchain the APK carries (or the
 * user put in the app's files). A block is compiled every time it is measured, as the Studio does.
 */
class AndroidModuleBuilder(
    private val sdkRoot: File,
    private val toolchain: ModuleBuilder.Toolchain,
    private val workDir: File,
) {
    val sdkDir: File get() = File(sdkRoot, "sdk")

    fun build(source: File): ModuleBuilder.Built {
        workDir.mkdirs()
        return ModuleBuilder.build(source, sdkDir, toolchain, workDir)
    }
}
