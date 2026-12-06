package com.pedrocamargo.waveod.app.bridge

import com.pedrocamargo.waveod.core.link.LinkStatus
import com.pedrocamargo.waveod.core.protocol.CatalogItem
import com.pedrocamargo.waveod.core.protocol.EditResult
import com.pedrocamargo.waveod.core.protocol.Param
import com.pedrocamargo.waveod.core.protocol.PresetEntry
import com.pedrocamargo.waveod.core.protocol.Rig
import kotlinx.serialization.Serializable

@Serializable data class Hello(
    val connected: Boolean,
    val transport: String = "usb",
    val name: String = "",
    val version: String = "",
    val protocol: Int = 0,
    val error: String? = null,
)

interface Backend {
    fun status(): LinkStatus
    fun retry()
    fun hello(): Hello
    fun rig(): Rig
    fun block(slot: Int): List<Param>
    fun catalog(menu: Int): List<CatalogItem>
    fun edit(op: Int, a: Int, b: Int, c: Int, value: Float, text: String?): EditResult
    fun presets(): List<PresetEntry>
    fun load(index: Int)
}

interface Settings {
    fun prefsJson(): String
    fun setPrefsJson(changesJson: String)
    fun language(): String
    fun setLanguage(code: String)
}
