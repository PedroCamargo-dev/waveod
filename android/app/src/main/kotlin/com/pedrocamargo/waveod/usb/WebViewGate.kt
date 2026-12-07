package com.pedrocamargo.waveod.usb

/** The page is ES2022/ESM; older WebViews cannot run it. Android 13's updated WebView is 108+. */
object WebViewGate {
    fun supported(versionName: String?): Boolean {
        val major = versionName?.substringBefore('.')?.toIntOrNull() ?: return false
        return major >= 105
    }
}
