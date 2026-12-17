package com.pedrocamargo.waveod.app.bridge

import com.pedrocamargo.waveod.core.link.LinkStatus
import com.pedrocamargo.waveod.core.protocol.CatalogItem
import com.pedrocamargo.waveod.core.protocol.EditResult
import com.pedrocamargo.waveod.core.protocol.Param
import com.pedrocamargo.waveod.core.protocol.PresetEntry
import com.pedrocamargo.waveod.core.protocol.Rig
import kotlinx.serialization.Serializable
import kotlinx.serialization.json.JsonObject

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
    fun midiDevices(): List<String> = emptyList()
    fun retry()
    fun hello(): Hello
    fun rig(): Rig
    fun block(slot: Int): List<Param>
    fun catalog(menu: Int): List<CatalogItem>
    fun edit(op: Int, a: Int, b: Int, c: Int, value: Float, text: String?): EditResult
    fun setMode(mode: Int): EditResult = EditResult(-1, 0)
    fun setRow3(on: Boolean): EditResult = EditResult(-1, 0)
    fun setRowEnd(row: Int, out: Boolean, kind: Int, at: Int, col: Int): EditResult = EditResult(-1, 0)
    fun setJoint(k: Int, value: Int): EditResult = EditResult(-1, 0)
    fun presets(): List<PresetEntry>
    fun preset(index: Int): JsonObject
    fun presetData(index: Int): ByteArray
    fun putPreset(index: Int, data: ByteArray)
    fun rename(index: Int, name: String): String
    fun move(src: Int, dst: Int)
    fun copy(src: Int, dst: Int)
    fun load(index: Int)
    fun settings(): JsonObject
    fun setSettings(changes: JsonObject): JsonObject
    fun drums(): JsonObject
    fun drumPattern(place: Int): JsonObject
    fun drumPlay(place: Int?, on: Boolean): JsonObject
    fun drumRename(place: Int, name: String): JsonObject
    fun drumEmpty(place: Int): JsonObject
    fun drumConvert(data: ByteArray, kit: String, once: Boolean, name: String): JsonObject =
        kotlinx.serialization.json.JsonObject(emptyMap())
    fun drumWrite(place: Int, record: ByteArray): JsonObject = kotlinx.serialization.json.JsonObject(emptyMap())
    fun controls(index: Int): JsonObject
    fun writeControls(index: Int, table: JsonObject, mods: kotlinx.serialization.json.JsonArray?): Int
    fun globalControls(): JsonObject
    fun writeGlobalControls(table: JsonObject): Int
    fun globalControlsChunk(): ByteArray
    fun writeGlobalControlsChunk(bytes: ByteArray)
    fun clones(): kotlinx.serialization.json.JsonArray
    fun writeNam(slot: Int, path: String, name: String, native: Boolean): kotlinx.serialization.json.JsonArray =
        kotlinx.serialization.json.JsonArray(emptyList())
    fun renameClone(slot: Int, name: String): kotlinx.serialization.json.JsonArray =
        kotlinx.serialization.json.JsonArray(emptyList())
    fun deleteClone(slot: Int): kotlinx.serialization.json.JsonArray =
        kotlinx.serialization.json.JsonArray(emptyList())
    fun writeClone(slot: Int, name: String, data: ByteArray)
    fun canCloneFit(): Boolean
    fun writeCloneFit(slot: Int, path: String, name: String): kotlinx.serialization.json.JsonArray
    fun irs(): kotlinx.serialization.json.JsonArray = kotlinx.serialization.json.JsonArray(emptyList())
    fun irPreview(path: String, normalize: Boolean): JsonObject = JsonObject(emptyMap())
    fun writeIrFile(slot: Int, path: String, name: String, normalize: Boolean): kotlinx.serialization.json.JsonArray =
        kotlinx.serialization.json.JsonArray(emptyList())
    fun renameIrSlot(slot: Int, name: String): kotlinx.serialization.json.JsonArray =
        kotlinx.serialization.json.JsonArray(emptyList())
    fun deleteIrSlot(slot: Int): kotlinx.serialization.json.JsonArray =
        kotlinx.serialization.json.JsonArray(emptyList())
    fun irNames(): List<String>
    fun userIrs(): List<com.pedrocamargo.waveod.core.protocol.IrCodec.Slot?>
    fun writeIr(slot: Int, name: String, data: ByteArray)
    fun renameIr(slot: Int, name: String)
    // the tone capture bank (protocol 25: the pedal's 50 capture memories)
    fun canTcap(): Boolean = false
    fun tcaps(): List<com.pedrocamargo.waveod.core.protocol.TcapCodec.Entry> = emptyList()
    fun tcapRaw(slot: Int): ByteArray? = null
    fun tcapRecord(slot: Int): com.pedrocamargo.waveod.core.protocol.TcapCodec.Record? =
        tcapRaw(slot)?.let { com.pedrocamargo.waveod.core.protocol.TcapCodec.unpack(it) }
    fun tcapWrite(slot: Int, record: ByteArray) {}
    fun tcapRename(slot: Int, name: String): List<com.pedrocamargo.waveod.core.protocol.TcapCodec.Entry> = emptyList()
    fun tcapDelete(slot: Int): List<com.pedrocamargo.waveod.core.protocol.TcapCodec.Entry> = emptyList()
    fun library(): JsonObject
    fun wvlibList(q: String, menu: String): JsonObject = JsonObject(emptyMap())
    fun wvlibPreview(slug: String, file: String): JsonObject = JsonObject(emptyMap())
    fun wvlibInstall(slug: String): JsonObject = JsonObject(emptyMap())
    fun installModules(elfs: List<ByteArray>): JsonObject
    fun favorites(): kotlinx.serialization.json.JsonArray = kotlinx.serialization.json.JsonArray(emptyList())
    fun favoriteSave(slot: Int, name: String): kotlinx.serialization.json.JsonArray =
        kotlinx.serialization.json.JsonArray(emptyList())
    fun favoriteApply(key: Long, slot: Int, cell: Int): Int = -1
    fun favoriteDelete(key: Long): kotlinx.serialization.json.JsonArray =
        kotlinx.serialization.json.JsonArray(emptyList())
    fun favoriteRename(key: Long, name: String): kotlinx.serialization.json.JsonArray =
        kotlinx.serialization.json.JsonArray(emptyList())
    fun favoriteDefault(key: Long, on: Boolean): kotlinx.serialization.json.JsonArray =
        kotlinx.serialization.json.JsonArray(emptyList())
    fun favoriteExport(keys: List<Long>): ByteArray = ByteArray(0)
    fun favoriteImport(data: ByteArray): kotlinx.serialization.json.JsonArray =
        kotlinx.serialization.json.JsonArray(emptyList())
    fun removeModules(ids: List<Long>): JsonObject
    fun pedalInfo(): JsonObject
    fun latency(): JsonObject
    fun measureLatency(route: Int): JsonObject
    fun dump(start: Int, length: Int): ByteArray
    fun progress(): JsonObject?
    fun cancelTask()
    fun profile(reset: Boolean): JsonObject
    fun benchCatalog(menu: Int, index: Int, blocks: Int, skip: Int, cold: Boolean, bypass: Boolean): JsonObject
    fun benchElf(elf: ByteArray, blocks: Int, skip: Int, cold: Boolean, bypass: Boolean): JsonObject
    fun firmwareInfo(path: String): JsonObject
    fun updateFirmware(path: String): JsonObject
    fun cancelUpdate()
    fun exportPack(index: Int): Pair<ByteArray, JsonObject>
    fun packInfo(path: String): JsonObject
    fun packPlan(index: Int, path: String, choices: JsonObject, fresh: Boolean): JsonObject
    fun importPack(index: Int, path: String, choices: JsonObject): JsonObject
    // the pedal's USB audio: re-amping and the levelling
    fun reampState(): JsonObject
    fun reampInfo(): JsonObject
    fun reampBegin(name: String, frames: Int)
    fun reampChunk(data: String)
    fun reampEnd(): JsonObject
    fun reampPlay(on: Boolean): JsonObject
    fun reampSeek(pos: Int): JsonObject
    fun reampRegion(start: Int, end: Int): JsonObject
    fun reampGain(db: Double): JsonObject
    fun levelPlan(count: Int): JsonObject
    fun levelMeasure(indices: List<Int>, discard: Boolean): JsonObject
    fun levelApply(changes: List<Pair<Int, Int>>, discard: Boolean): Int
    fun levelUndoInfo(): JsonObject?
    fun levelUndo(discard: Boolean): JsonObject
}

interface Settings {
    fun prefsJson(): String
    fun setPrefsJson(changesJson: String)
    fun language(): String
    fun setLanguage(code: String)
}
