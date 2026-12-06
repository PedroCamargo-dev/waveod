package com.pedrocamargo.waveod

import android.app.Activity
import android.os.Bundle
import android.widget.TextView
import android.webkit.WebResourceRequest
import android.webkit.WebResourceResponse
import android.webkit.WebView
import android.webkit.WebViewClient
import androidx.webkit.WebViewAssetLoader
import androidx.webkit.WebViewCompat
import com.pedrocamargo.waveod.app.bridge.AppBridge
import com.pedrocamargo.waveod.app.bridge.MethodRouter
import com.pedrocamargo.waveod.app.session.PedalSession
import com.pedrocamargo.waveod.usb.AndroidMidiPorts
import com.pedrocamargo.waveod.usb.WebViewGate
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.cancel
import kotlinx.serialization.json.Json

class MainActivity : Activity() {
    private val scope = CoroutineScope(SupervisorJob() + Dispatchers.IO)
    private val json = Json { ignoreUnknownKeys = true; encodeDefaults = true }
    private lateinit var webView: WebView
    private lateinit var session: PedalSession

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        val current = WebViewCompat.getCurrentWebViewPackage(this)
        if (!WebViewGate.supported(current?.versionName)) {
            setContentView(TextView(this).apply {
                text = "waveod Studio needs Android System WebView 105 or newer (installed: ${current?.versionName ?: "none"})."
                textSize = 18f
                setPadding(48, 48, 48, 48)
            })
            return
        }

        session = PedalSession(AndroidMidiPorts(this), scope)
        session.start()

        webView = WebView(this).apply {
            settings.javaScriptEnabled = true
            settings.domStorageEnabled = true
            settings.allowFileAccess = false
            settings.allowContentAccess = false
            settings.builtInZoomControls = true
            settings.displayZoomControls = false
            settings.mediaPlaybackRequiresUserGesture = false
            settings.useWideViewPort = true
            settings.loadWithOverviewMode = true
        }
        val loader = WebViewAssetLoader.Builder()
            .addPathHandler("/assets/", WebViewAssetLoader.AssetsPathHandler(this))
            .build()
        webView.webViewClient = object : WebViewClient() {
            override fun shouldInterceptRequest(view: WebView, request: WebResourceRequest): WebResourceResponse? =
                loader.shouldInterceptRequest(request.url)
            override fun shouldOverrideUrlLoading(view: WebView, request: WebResourceRequest): Boolean =
                !request.url.toString().startsWith("https://appassets.androidplatform.net/")
        }
        val router = MethodRouter(session, Prefs(this), json)
        webView.addJavascriptInterface(AppBridge(webView, router, json, scope), "WaveodAndroid")
        setContentView(webView)
        webView.loadUrl("https://appassets.androidplatform.net/assets/web/index.html")
    }

    override fun onPause() {
        if (::webView.isInitialized) webView.onPause()
        if (::session.isInitialized) session.pause()
        super.onPause()
    }

    override fun onResume() {
        super.onResume()
        if (::webView.isInitialized) webView.onResume()
        if (::session.isInitialized) session.resume()
    }

    override fun onDestroy() {
        if (::session.isInitialized) session.close()
        if (::webView.isInitialized) webView.destroy()
        scope.cancel()
        super.onDestroy()
    }
}
