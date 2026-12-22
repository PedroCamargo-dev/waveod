package com.pedrocamargo.waveod.app.bridge

import com.pedrocamargo.waveod.core.link.LinkStatus
import com.pedrocamargo.waveod.core.protocol.CatalogItem
import com.pedrocamargo.waveod.core.protocol.EditResult
import com.pedrocamargo.waveod.core.protocol.Param
import com.pedrocamargo.waveod.core.protocol.PresetEntry
import com.pedrocamargo.waveod.core.protocol.Rig
import com.pedrocamargo.waveod.core.protocol.Route
import com.pedrocamargo.waveod.core.protocol.Scene
import kotlinx.serialization.json.Json
import kotlinx.serialization.json.JsonObject
import kotlinx.serialization.json.buildJsonObject
import kotlinx.serialization.json.put
import kotlinx.serialization.json.int
import kotlinx.serialization.json.jsonObject
import kotlinx.serialization.json.jsonPrimitive
import org.junit.Assert.assertEquals
import org.junit.Assert.assertThrows
import org.junit.Assert.assertTrue
import org.junit.Test

private val TestJson = Json { ignoreUnknownKeys = true; encodeDefaults = true }

private class FakeSettings : Settings {
    private var prefs = "{}"
    private var lang = "en"
    override fun prefsJson() = prefs
    override fun setPrefsJson(changesJson: String) { prefs = changesJson }
    override fun language() = lang
    override fun setLanguage(code: String) { lang = code }
}

private class FakeFiles : Files {
    var picked: Files.Picked? = null
    var lastSave: Pair<String, ByteArray>? = null
    override fun pick(mime: String) = picked
    override fun save(suggestedName: String, mime: String, bytes: ByteArray): String {
        lastSave = suggestedName to bytes
        return suggestedName
    }
}

private class FakeBackend : Backend {
    var lastEdit: List<Any?>? = null
    override fun status() = LinkStatus("starting")
    override fun retry() {}
    override fun hello() = Hello(false)
    override fun rig() = Rig(1, 0, 0, false, 50, 120, Route(0, 1, 4, List(6) { 50 }),
        Scene(0, false, List(4) { "C" }), "X", emptyList(), emptyList())
    override fun block(slot: Int) = emptyList<Param>()
    override fun catalog(menu: Int) = emptyList<CatalogItem>()
    override fun edit(op: Int, a: Int, b: Int, c: Int, value: Float, text: String?): EditResult {
        lastEdit = listOf(op, a, b, c, value, text)
        return EditResult(0, 1)
    }
    override fun presets() = listOf(PresetEntry(3, 0, 0, "Meu", false))
    override fun preset(index: Int) = buildJsonObject { put("name", "Teste") }
    override fun presetData(index: Int) = com.pedrocamargo.waveod.core.protocol.PresetCodec().encode()
    val restored = mutableListOf<Int>()
    override fun putPreset(index: Int, data: ByteArray) { restored += index }
    override fun rename(index: Int, name: String) = name
    override fun move(src: Int, dst: Int) {}
    override fun copy(src: Int, dst: Int) {}
    override fun load(index: Int) {}
    var lastSettings: JsonObject? = null
    override fun settings() = buildJsonObject { put("eq", kotlinx.serialization.json.JsonArray(emptyList())) }
    override fun setSettings(changes: JsonObject): JsonObject { lastSettings = changes; return settings() }
    override fun drums() = buildJsonObject { put("places", 20); put("eq", kotlinx.serialization.json.JsonArray(emptyList())) }
    override fun drumPattern(place: Int) = buildJsonObject { put("name", "Teste") }
    override fun drumPlay(place: Int?, on: Boolean) = drums()
    override fun drumRename(place: Int, name: String) = drums()
    override fun drumEmpty(place: Int) = drums()
    override fun controls(index: Int) = buildJsonObject { put("name", "Teste") }
    override fun writeControls(index: Int, table: JsonObject, mods: kotlinx.serialization.json.JsonArray?) = 0
    override fun globalControls() = buildJsonObject { put("links", kotlinx.serialization.json.JsonArray(emptyList())) }
    override fun writeGlobalControls(table: JsonObject) = 0
    override fun globalControlsChunk() = com.pedrocamargo.waveod.core.protocol.ControlsCodec.Table().chunk()
    override fun writeGlobalControlsChunk(bytes: ByteArray) {}
    override fun clones() = kotlinx.serialization.json.JsonArray(emptyList())
    override fun writeClone(slot: Int, name: String, data: ByteArray) {}
    override fun canCloneFit() = false
    override fun writeCloneFit(slot: Int, path: String, name: String) = kotlinx.serialization.json.JsonArray(emptyList())
    override fun irNames() = emptyList<String>()
    override fun userIrs() = emptyList<com.pedrocamargo.waveod.core.protocol.IrCodec.Slot?>()
    override fun writeIr(slot: Int, name: String, data: ByteArray) {}
    override fun renameIr(slot: Int, name: String) {}
    override fun library() = buildJsonObject { put("capacity", 1036); put("used", 0); put("modules", kotlinx.serialization.json.JsonArray(emptyList())) }
    override fun pedalInfo() = buildJsonObject { put("name", "Teste"); put("version", "0.1") }
    override fun latency() = buildJsonObject { put("status", 0); put("status_text", "py.lat_none") }
    override fun measureLatency(route: Int) = latency()
    override fun dump(start: Int, length: Int) = ByteArray(length)
    override fun progress() = null
    override fun cancelTask() {}
    override fun profile(reset: Boolean) = buildJsonObject { put("blocks", 3) }
    override fun benchCatalog(menu: Int, index: Int, blocks: Int, skip: Int, cold: Boolean, bypass: Boolean) =
        buildJsonObject { put("status", 0); put("status_text", "py.bench_ok") }
    override fun benchElf(elf: ByteArray, blocks: Int, skip: Int, cold: Boolean, bypass: Boolean) = benchCatalog(0, 0, blocks, skip, cold, bypass)
    override fun firmwareInfo(path: String) = buildJsonObject { put("version", "V127") }
    override fun updateFirmware(path: String) = buildJsonObject { put("version", "V127") }
    override fun cancelUpdate() {}
    override fun exportPack(index: Int) = com.pedrocamargo.waveod.core.protocol.PresetCodec().encode() to buildJsonObject {
        put("preset", buildJsonObject { put("name", "Teste") })
        put("clones", kotlinx.serialization.json.JsonArray(emptyList()))
        put("irs", kotlinx.serialization.json.JsonArray(emptyList()))
        put("modules", kotlinx.serialization.json.JsonArray(listOf(buildJsonObject {
            put("id", 0x570f0001L); put("menu", 15); put("name", ""); put("kind", "missing")
        })))
    }
    override fun packInfo(path: String) = buildJsonObject {
        put("path", path); put("file", "test.wvpack"); put("name", "Teste")
        put("blocks", 0); put("pack", true)
    }
    override fun packPlan(index: Int, path: String, choices: JsonObject, fresh: Boolean) = buildJsonObject {
        put("file", "test.wvpack"); put("name", "Teste"); put("label", "01A"); put("created", "")
        put("firmware", ""); put("items", kotlinx.serialization.json.JsonArray(emptyList())); put("ready", true)
    }
    override fun importPack(index: Int, path: String, choices: JsonObject) = buildJsonObject {
        put("items", kotlinx.serialization.json.JsonArray(emptyList()))
    }
    override fun reampState() = buildJsonObject {
        put("available", false); put("playing", false); put("pos", 0); put("level", 0.0)
        put("error", "py.reamp_no_audio")
    }
    override fun reampInfo() = reampState()
    override fun reampBegin(name: String, frames: Int) {}
    override fun reampChunk(data: String) {}
    override fun reampEnd() = reampState()
    override fun reampPlay(on: Boolean) = reampState()
    override fun reampSeek(pos: Int) = reampState()
    override fun reampRegion(start: Int, end: Int) = reampState()
    override fun reampGain(db: Double) = reampState()
    var lastLevelChanges: List<Pair<Int, Int>>? = null
    override fun levelPlan(count: Int) = buildJsonObject { put("loop", 2.0); put("window", 4.0); put("total", 20.4) }
    override fun levelMeasure(indices: List<Int>, discard: Boolean) = buildJsonObject {
        put("rows", kotlinx.serialization.json.JsonArray(emptyList())); put("cancelled", false)
    }
    override fun levelApply(changes: List<Pair<Int, Int>>, discard: Boolean): Int {
        lastLevelChanges = changes
        return changes.size
    }
    override fun levelUndoInfo(): JsonObject? = null
    override fun levelUndo(discard: Boolean) = buildJsonObject { put("restored", 0); put("skipped", 0) }
    override fun installModules(elfs: List<ByteArray>) = library()
    override fun removeModules(ids: List<Long>) = library()
    // the tone capture bank (protocol 27)
    var canTcap = true
    val tcapSlots = mutableListOf(
        com.pedrocamargo.waveod.core.protocol.TcapCodec.Entry(0, true, com.pedrocamargo.waveod.core.protocol.TcapCodec.STOMP, "Golden Lead"),
        com.pedrocamargo.waveod.core.protocol.TcapCodec.Entry(1, false, 0, ""),
        com.pedrocamargo.waveod.core.protocol.TcapCodec.Entry(2, true, com.pedrocamargo.waveod.core.protocol.TcapCodec.GUIT, "Acoustic"),
    )
    var tcapLastRename: Pair<Int, String>? = null
    var tcapLastWrite: Pair<Int, ByteArray>? = null
    var tcapDeleted = -1
    override fun canTcap() = canTcap
    override fun tcaps() = if (canTcap) tcapSlots.toList() else emptyList()
    override fun tcapRaw(slot: Int) = if (canTcap && slot == 0) tcapRecord() else null
    override fun tcapWrite(slot: Int, record: ByteArray) { tcapLastWrite = slot to record }
    override fun tcapRename(slot: Int, name: String): List<com.pedrocamargo.waveod.core.protocol.TcapCodec.Entry> {
        tcapLastRename = slot to name
        tcapSlots[slot] = tcapSlots[slot].copy(name = name)
        return tcaps()
    }
    override fun tcapDelete(slot: Int): List<com.pedrocamargo.waveod.core.protocol.TcapCodec.Entry> {
        tcapDeleted = slot
        tcapSlots[slot] = tcapSlots[slot].copy(used = false, mode = 0, name = "")
        return tcaps()
    }
}

/** a valid 1184-byte capture record, as tcap.pack builds one */
private fun tcapRecord(name: String = "Golden Lead") = com.pedrocamargo.waveod.core.protocol.TcapCodec.pack(
    com.pedrocamargo.waveod.core.protocol.TcapCodec.Record(
        mode = com.pedrocamargo.waveod.core.protocol.TcapCodec.STOMP, name = name,
        sourceName = "Plexi 100", sourceId = 0x00570F01L,
        levelDb = -3.5f, maxBoostDb = 6f, maxCutDb = -9f, sampleRate = 44100, sourceOn = true,
        knobs = List(com.pedrocamargo.waveod.core.protocol.TcapCodec.KNOBS) { 0f },
        taps = List(com.pedrocamargo.waveod.core.protocol.TcapCodec.TAPS) { 0 },
        crc = 0,
    ),
)

private class FakeUpdates : AppUpdates {
    var installed = false
    override fun check() = buildJsonObject { put("version", "0.5.0"); put("tag", "v0.5.0") }
    override fun install(): JsonObject { installed = true; return buildJsonObject { put("version", "0.5.0") } }
    override fun progress() = buildJsonObject { put("done", 7) }
}

private fun router(
    backend: Backend = FakeBackend(),
    files: Files = FakeFiles(),
    updates: AppUpdates? = null,
) = MethodRouter(backend, FakeSettings(), files, TestJson, updates)

class MethodRouterTest {
    @Test fun statusSerializesTheLinkStatus() {
        val out = TestJson.parseToJsonElement(router().route("status", "[]")).jsonObject
        assertEquals("starting", out["phase"]!!.jsonPrimitive.content)
        assertEquals("usb", out["transport"]!!.jsonPrimitive.content)
    }

    @Test fun editMapsArgumentsInOrder() {
        val b = FakeBackend()
        router(b).route("edit", "[0,1,2,3,12.5,\"x\"]")
        assertEquals(listOf(0, 1, 2, 3, 12.5f, "x"), b.lastEdit)
    }

    @Test fun setSettingsPassesTheObject() {
        val b = FakeBackend()
        router(b).route("set_settings", "[{\"tuner_mute\":1}]")
        assertEquals(1, b.lastSettings!!["tuner_mute"]!!.jsonPrimitive.int)
    }

    @Test fun exportWritesThePackAndReportsWhatItBrings() {
        val files = FakeFiles()
        val out = TestJson.parseToJsonElement(router(files = files).route("export_preset", "[0]")).jsonObject
        assertEquals("Teste.wvpack", out["file"]!!.jsonPrimitive.content)
        assertEquals("Teste.wvpack", files.lastSave!!.first)
        assertEquals(true, out["pack"]!!.jsonPrimitive.content.toBoolean())
        assertEquals(0, out["clones"]!!.jsonPrimitive.int)
        assertEquals("0x570f0001", (out["missing"]!! as kotlinx.serialization.json.JsonArray)[0].jsonPrimitive.content)
    }

    @Test fun pickPresetReadsAWvp() {
        val tmp = java.io.File.createTempFile("test", ".wvp")
        tmp.writeBytes(com.pedrocamargo.waveod.core.protocol.PresetCodec().encode())
        val files = FakeFiles().also { it.picked = Files.Picked(tmp.absolutePath, "test.wvp") }
        val out = TestJson.parseToJsonElement(router(files = files).route("pick_preset", "[]")).jsonObject
        assertEquals("test.wvp", out["file"]!!.jsonPrimitive.content)
        assertEquals(0, out["blocks"]!!.jsonPrimitive.int)
        tmp.delete()
    }

    @Test fun pickPresetReadsAPackByItsZipSignature() {
        val tmp = java.io.File.createTempFile("test", ".wvpack")
        tmp.writeBytes(byteArrayOf(0x50, 0x4B, 3, 4, 0))
        val files = FakeFiles().also { it.picked = Files.Picked(tmp.absolutePath, "test.wvpack") }
        val out = TestJson.parseToJsonElement(router(files = files).route("pick_preset", "[]")).jsonObject
        assertEquals(true, out["pack"]!!.jsonPrimitive.content.toBoolean())
        assertEquals("Teste", out["name"]!!.jsonPrimitive.content)
        tmp.delete()
    }

    @Test fun backupWritesAZipWithAManifest() {
        val files = FakeFiles()
        val out = TestJson.parseToJsonElement(router(files = files).route("backup", "[]")).jsonObject
        assertEquals(1, out["presets"]!!.jsonPrimitive.int)
        assertTrue(files.lastSave!!.second.isNotEmpty())
    }

    @Test fun backupCarriesTheGlobalControlTable() {
        val files = FakeFiles()
        router(files = files).route("backup", "[]")
        val names = mutableListOf<String>()
        java.util.zip.ZipInputStream(files.lastSave!!.second.inputStream()).use { z ->
            while (true) { val e = z.nextEntry ?: break; names += e.name }
        }
        assertTrue(names.contains("global_controls.wvc"))
        assertTrue(names.contains("manifest.json"))
    }

    @Test fun dumpFlashSavesTheImageAndSummarisesIt() {
        val files = FakeFiles()
        val out = TestJson.parseToJsonElement(router(files = files).route("dump_flash", "[\"all\"]")).jsonObject
        assertEquals("waveod flash.bin", files.lastSave!!.first)
        assertEquals(0x800000, files.lastSave!!.second.size)
        assertEquals(0x800000, out["size"]!!.jsonPrimitive.int)
        assertEquals(10, out["summary"]!!.let { it as kotlinx.serialization.json.JsonArray }.size)
    }

    @Test fun aDumpWithAnotherSizeIsRefused() {
        val files = FakeFiles()
        val bytes = ByteArray(1024)
        // Files.pick returns a path the router reads; use a real file in the runner's temporary directory
        val dir = java.nio.file.Files.createTempDirectory("waveod-dump").toFile()
        try {
            val path = java.io.File(dir, "not-a-dump.bin")
            path.writeBytes(bytes)
            files.picked = Files.Picked(path.absolutePath, path.name)
            val e = assertThrows(IllegalArgumentException::class.java) { router(files = files).route("pick_dump", "[]") }
            assertTrue(e.message!!.contains("not 8 MB"))
        } finally {
            dir.deleteRecursively()
        }
    }

    @Test fun perfBenchPassesTheCatalogTarget() {
        val out = TestJson.parseToJsonElement(router().route("perf_bench",
            "[{\"kind\":\"catalog\",\"menu\":4,\"index\":1},{\"blocks\":100,\"skip\":5,\"cold\":true,\"bypass\":false}]")).jsonObject
        assertEquals(0, out["status"]!!.jsonPrimitive.int)
        assertEquals("py.bench_ok", out["status_text"]!!.jsonPrimitive.content)
    }

    @Test fun firmwarePickAndUpdateGoThroughTheBackend() {
        val files = FakeFiles()
        files.picked = Files.Picked("/tmp/opencode/fw.bin", "fw.bin")
        val picked = TestJson.parseToJsonElement(router(files = files).route("pick_firmware", "[]")).jsonObject
        assertEquals("V127", picked["version"]!!.jsonPrimitive.content)
        val done = TestJson.parseToJsonElement(router().route("update_firmware", "[\"/tmp/opencode/fw.bin\"]")).jsonObject
        assertEquals("V127", done["version"]!!.jsonPrimitive.content)
    }

    @Test fun theBackupRestoresWhatItHeld() {
        val source = FakeBackend()
        val built = BackupArchive.build(source)
        assertEquals(1, built.presets)
        val target = FakeBackend()
        assertEquals(1, BackupArchive.restore(target, built.data))
        assertEquals(listOf(3), target.restored)
    }

    @Test fun theAppUpdateCheckAndInstallGoThroughTheUpdater() {
        val updates = FakeUpdates()
        val check = TestJson.parseToJsonElement(router(updates = updates).route("app_update_check", "[]")).jsonObject
        assertEquals("0.5.0", check["version"]!!.jsonPrimitive.content)
        val done = TestJson.parseToJsonElement(router(updates = updates).route("app_update_install", "[]")).jsonObject
        assertEquals("0.5.0", done["version"]!!.jsonPrimitive.content)
        assertTrue(updates.installed)
    }

    @Test fun progressFallsBackToTheUpdateDownload() {
        val progress = TestJson.parseToJsonElement(router(updates = FakeUpdates()).route("progress", "[]")).jsonObject
        assertEquals(7, progress["done"]!!.jsonPrimitive.int)
    }

    @Test fun levelApplyReadsTheChangesInOrder() {
        val b = FakeBackend()
        val out = router(b).route("level_apply", "[[{\"index\":3,\"volume\":44},{\"index\":4,\"volume\":50}],true]")
        assertEquals("2", out)
        assertEquals(listOf(3 to 44, 4 to 50), b.lastLevelChanges)
    }

    @Test fun reampStateGoesThroughTheBackend() {
        val out = TestJson.parseToJsonElement(router().route("reamp_state", "[]")).jsonObject
        assertEquals(false, out["available"]!!.jsonPrimitive.content.toBoolean())
        assertEquals("py.reamp_no_audio", out["error"]!!.jsonPrimitive.content)
    }

    @Test fun aSourceWithoutTheToolchainSaysTheSdkIsMissing() {
        val tmp = java.io.File.createTempFile("block", ".c")
        tmp.writeText("int wvfx_process(void) { return 0; }\n")
        val out = TestJson.parseToJsonElement(router().route("bench_module", "[\"${tmp.absolutePath}\"]")).jsonObject
        assertEquals("py.sdk_missing", out["error"]!!.jsonPrimitive.content)
        tmp.delete()
    }

    @Test fun unknownMethodIsAnError() {
        val e = assertThrows(IllegalArgumentException::class.java) { router().route("nope", "[]") }
        assertTrue(e.message!!.contains("nope"))
    }

    // ------------------------------------------------------------------ the Tone Capture screen (protocol 27)
    private fun tcapJson(method: String, args: String) = TestJson.parseToJsonElement(router().route(method, args))

    @Test fun tcapsGiveTheScreenItsSlotsAndModes() {
        val out = tcapJson("tcaps", "[]") as kotlinx.serialization.json.JsonArray
        assertEquals(3, out.size)
        val first = out[0].jsonObject
        assertEquals(0, first["slot"]!!.jsonPrimitive.int)
        assertEquals(true, first["used"]!!.jsonPrimitive.content.toBoolean())
        assertEquals(1, first["mode"]!!.jsonPrimitive.int)
        assertEquals("Stomp", first["mode_text"]!!.jsonPrimitive.content)
        assertEquals("Golden Lead", first["name"]!!.jsonPrimitive.content)
        val empty = out[1].jsonObject
        assertEquals(false, empty["used"]!!.jsonPrimitive.content.toBoolean())
        assertEquals("", empty["mode_text"]!!.jsonPrimitive.content)
        assertEquals("Guitar / acoustic", out[2].jsonObject["mode_text"]!!.jsonPrimitive.content)
    }

    @Test fun tcapSlotGivesTheRecordTheScreenShows() {
        val out = tcapJson("tcap_slot", "[0]").jsonObject
        assertEquals(0, out["slot"]!!.jsonPrimitive.int)
        assertEquals("Golden Lead", out["name"]!!.jsonPrimitive.content)
        assertEquals("Plexi 100", out["source_name"]!!.jsonPrimitive.content)
        assertEquals(0x00570F01, out["source_id"]!!.jsonPrimitive.int)
        assertEquals(-3.5, out["level_db"]!!.jsonPrimitive.content.toDouble(), 0.001)
        assertEquals(44100, out["sample_rate"]!!.jsonPrimitive.int)
        assertEquals(1, out["source_on"]!!.jsonPrimitive.int)
        assertEquals(512, out["taps"]!!.jsonPrimitive.int)
        assertEquals(11.61, out["ms"]!!.jsonPrimitive.content.toDouble(), 0.01)
        assertEquals(512, (out["samples"] as kotlinx.serialization.json.JsonArray).size)
        // the Studio's own name for the command reads the same record
        assertEquals(out, tcapJson("tcap_read", "[0]").jsonObject)
    }

    @Test fun anEmptySlotReadsAsNull() {
        assertEquals("null", router().route("tcap_slot", "[1]"))
        assertEquals("null", router().route("tcap_slot", "[40]"))
    }

    @Test fun tcapRenameGoesThroughTheBackend() {
        val b = FakeBackend()
        val out = TestJson.parseToJsonElement(router(b).route("tcap_rename", "[2,\"Novo nome\"]"))
            as kotlinx.serialization.json.JsonArray
        assertEquals(2 to "Novo nome", b.tcapLastRename)
        assertEquals("Novo nome", out[2].jsonObject["name"]!!.jsonPrimitive.content)
    }

    @Test fun tcapDeleteEmptiesTheSlotAndGivesTheList() {
        val b = FakeBackend()
        val files = FakeFiles()
        val out = TestJson.parseToJsonElement(router(b, files).route("tcap_delete", "[0]"))
            as kotlinx.serialization.json.JsonArray
        assertEquals(0, b.tcapDeleted)
        assertEquals(false, out[0].jsonObject["used"]!!.jsonPrimitive.content.toBoolean())
        assertEquals("", out[0].jsonObject["name"]!!.jsonPrimitive.content)
    }

    @Test fun tcapExportWritesTheRecordAndItsWav() {
        val files = FakeFiles()
        val out = TestJson.parseToJsonElement(router(files = files).route("tcap_export", "[0]")).jsonObject
        assertEquals("Golden Lead.tcap", out["file"]!!.jsonPrimitive.content)
        assertEquals("Golden Lead.tcap", files.lastSave!!.first)
        assertEquals(1184, files.lastSave!!.second.size)
        assertEquals("TCAP", String(files.lastSave!!.second, 0, 4, Charsets.ISO_8859_1))

        val wav = TestJson.parseToJsonElement(router(files = files).route("tcap_export_wav", "[0]")).jsonObject
        assertEquals("Golden Lead IR.wav", wav["file"]!!.jsonPrimitive.content)
        assertEquals("Golden Lead IR.wav", files.lastSave!!.first)
        assertEquals(44 + 1024, files.lastSave!!.second.size)
    }

    @Test fun anEmptySlotIsNotExported() {
        val e = assertThrows(IllegalArgumentException::class.java) { router().route("tcap_export", "[1]") }
        assertTrue(e.message!!.contains("no capture"))
    }

    @Test fun pickTcapReadsAndChecksAFile() {
        val tmp = java.io.File.createTempFile("test", ".tcap")
        tmp.writeBytes(tcapRecord())
        val files = FakeFiles().also { it.picked = Files.Picked(tmp.absolutePath, "test.tcap") }
        val out = TestJson.parseToJsonElement(router(files = files).route("pick_tcap", "[]")).jsonObject
        assertEquals(-1, out["slot"]!!.jsonPrimitive.int)
        assertEquals("test.tcap", out["file"]!!.jsonPrimitive.content)
        assertEquals("Golden Lead", out["name"]!!.jsonPrimitive.content)
        assertEquals(512, (out["samples"] as kotlinx.serialization.json.JsonArray).size)

        tmp.writeBytes(ByteArray(1184))
        val e = assertThrows(IllegalArgumentException::class.java) { router(files = files).route("pick_tcap", "[]") }
        assertTrue(e.message!!.contains("TCAP"))
        tmp.delete()
    }

    @Test fun tcapImportWritesTheRecordWithItsName() {
        val tmp = java.io.File.createTempFile("test", ".tcap")
        tmp.writeBytes(tcapRecord())
        val b = FakeBackend()
        // a blank name keeps the record's own
        TestJson.parseToJsonElement(router(b).route("tcap_import", "[0,\"${tmp.absolutePath}\",\"\"]"))
        val kept = com.pedrocamargo.waveod.core.protocol.TcapCodec.unpack(b.tcapLastWrite!!.second)
        assertEquals("Golden Lead", kept.name)

        TestJson.parseToJsonElement(router(b).route("tcap_import", "[0,\"${tmp.absolutePath}\",\"Novo\"]"))
        val renamed = com.pedrocamargo.waveod.core.protocol.TcapCodec.unpack(b.tcapLastWrite!!.second)
        assertEquals("Novo", renamed.name)
        assertEquals(kept.taps, renamed.taps)

        tmp.writeBytes(ByteArray(1184))
        val e = assertThrows(IllegalArgumentException::class.java) {
            router(b).route("tcap_import", "[0,\"${tmp.absolutePath}\",\"\"]")
        }
        assertTrue(e.message!!.contains("TCAP"))
        tmp.delete()
    }

    @Test fun anOldFirmwareShowsTheOldStateInsteadOfAnError() {
        val b = FakeBackend().also { it.canTcap = false }
        assertEquals("[]", router(b).route("tcaps", "[]"))
        assertEquals("null", router(b).route("tcap_slot", "[0]"))
        assertEquals("[]", router(b).route("tcap_delete", "[0]"))
        assertEquals(-1, b.tcapDeleted)
    }
}
