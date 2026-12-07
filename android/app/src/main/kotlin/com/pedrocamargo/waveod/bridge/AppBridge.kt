package com.pedrocamargo.waveod.app.bridge

import android.webkit.JavascriptInterface
import android.webkit.WebView
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import kotlinx.serialization.encodeToString
import kotlinx.serialization.json.Json

/** The asynchronous JavaScript bridge: a call id in, a resolved/rejected Promise in the page. */
class AppBridge(
    private val webView: WebView,
    private val router: MethodRouter,
    private val json: Json,
    private val scope: CoroutineScope,
) {
    @JavascriptInterface
    fun invoke(id: Int, method: String, argsJson: String) {
        scope.launch {
            try {
                val out = router.route(method, argsJson)
                withContext(Dispatchers.Main) {
                    webView.evaluateJavascript("window.__waveodResolve($id, $out)", null)
                }
            } catch (e: Exception) {
                val message = json.encodeToString(e.message ?: e.javaClass.simpleName)
                withContext(Dispatchers.Main) {
                    webView.evaluateJavascript("window.__waveodReject($id, $message)", null)
                }
            }
        }
    }
}
