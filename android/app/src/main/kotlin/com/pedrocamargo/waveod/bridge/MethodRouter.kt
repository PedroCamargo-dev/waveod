package com.pedrocamargo.waveod.app.bridge

import com.pedrocamargo.waveod.core.protocol.PresetCodec
import com.pedrocamargo.waveod.core.protocol.Wvlib
import com.pedrocamargo.waveod.core.protocol.NamCodec
import com.pedrocamargo.waveod.core.protocol.IrCodec
import com.pedrocamargo.waveod.core.protocol.TcapCodec
import com.pedrocamargo.waveod.core.protocol.FlashMap
import com.pedrocamargo.waveod.core.protocol.BenchCodec
import com.pedrocamargo.waveod.i18n.AppLang
import com.pedrocamargo.waveod.i18n.Lang
import com.pedrocamargo.waveod.i18n.tcapModeText
import java.io.File
import java.util.zip.ZipInputStream
import kotlinx.serialization.encodeToString
import kotlinx.serialization.json.Json
import kotlinx.serialization.json.JsonArray
import kotlinx.serialization.json.JsonElement
import kotlinx.serialization.json.JsonNull
import kotlinx.serialization.json.JsonObject
import kotlinx.serialization.json.JsonPrimitive
import kotlinx.serialization.json.boolean
import kotlinx.serialization.json.buildJsonObject
import kotlinx.serialization.json.float
import kotlinx.serialization.json.int
import kotlinx.serialization.json.jsonArray
import kotlinx.serialization.json.jsonObject
import kotlinx.serialization.json.jsonPrimitive
import kotlinx.serialization.json.long
import kotlinx.serialization.json.put

/** The page's calls (snake_case, positional JSON arguments) to the Android backend. */
class MethodRouter(
    private val backend: Backend,
    private val settings: Settings,
    private val files: Files,
    private val json: Json,
    private val updates: AppUpdates? = null,
    private val moduleBuilder: com.pedrocamargo.waveod.audio.AndroidModuleBuilder? = null,
) {
    fun route(method: String, argsJson: String): String {
        val a = args(argsJson)
        return when (method) {
            "prefs" -> settings.prefsJson()
            "set_prefs" -> { settings.setPrefsJson(a.getOrNull(0)?.toString() ?: "{}"); "null" }
            "set_language" -> { settings.setLanguage(str(a, 0)); "null" }
            "status" -> json.encodeToString(backend.status())
            "retry" -> { backend.retry(); "null" }
            "hello" -> json.encodeToString(backend.hello())
            "rig" -> json.encodeToString(backend.rig())
            "block" -> json.encodeToString(backend.block(num(a, 0)))
            "catalog" -> json.encodeToString(backend.catalog(num(a, 0)))
            "edit" -> json.encodeToString(backend.edit(
                num(a, 0), num(a, 1), num(a, 2), num(a, 3), flt(a, 4), strOrNull(a, 5)))
            "presets" -> json.encodeToString(backend.presets())
            "preset" -> backend.preset(num(a, 0)).toString()
            "rename" -> json.encodeToString(backend.rename(num(a, 0), str(a, 1)))
            "move" -> { backend.move(num(a, 0), num(a, 1)); "null" }
            "copy" -> { backend.copy(num(a, 0), num(a, 1)); "null" }
            "load" -> { backend.load(num(a, 0)); "null" }
            "export_preset" -> exportPreset(num(a, 0))
            "pick_preset" -> pickPreset()
            "import_preset" -> { importPreset(num(a, 0), str(a, 1)); "null" }
            "backup" -> backup()
            "pick_backup" -> pickBackup()
            "restore" -> restore(str(a, 0)).toString()
            "settings" -> backend.settings().toString()
            "set_settings" -> backend.setSettings(
                a.getOrNull(0)?.jsonObject ?: JsonObject(emptyMap())).toString()
            "drums" -> backend.drums().toString()
            "drum_pattern" -> backend.drumPattern(num(a, 0)).toString()
            "drum_play" -> backend.drumPlay(
                if (a.getOrNull(0) is JsonNull) null else num(a, 0), bool(a, 1, true)).toString()
            "drum_rename" -> backend.drumRename(num(a, 0), str(a, 1)).toString()
            "drum_empty" -> backend.drumEmpty(num(a, 0)).toString()
            "controls" -> backend.controls(num(a, 0)).toString()
            "write_controls" -> backend.writeControls(num(a, 0),
                a.getOrNull(1)?.jsonObject ?: JsonObject(emptyMap()),
                a.getOrNull(2) as? JsonArray).toString()
            "global_controls" -> backend.globalControls().toString()
            "write_global_controls" -> backend.writeGlobalControls(
                a.getOrNull(0)?.jsonObject ?: JsonObject(emptyMap())).toString()
            "clones" -> clones()
            "pick_nam" -> pickNam()
            "write_nam" -> { writeNam(a); clones() }
            "write_clone_fit" -> { writeCloneFit(a); clones() }
            "tcaps" -> tcaps()
            // tcap_read and tcap_rename are Android-only aliases: the Studio calls tcap_slot, and it renames a
            // capture by re-importing the record (api.ts has no rename); the app uses them in its own screens
            "tcap_slot", "tcap_read" -> tcapSlot(num(a, 0))
            "pick_tcap" -> pickTcap()
            "tcap_import" -> { importTcap(num(a, 0), str(a, 1), str(a, 2)); tcaps() }
            "tcap_rename" -> { if (backend.canTcap()) backend.tcapRename(num(a, 0), str(a, 1)); tcaps() }
            "tcap_delete" -> { if (backend.canTcap()) backend.tcapDelete(num(a, 0)); tcaps() }
            "tcap_export" -> exportTcap(num(a, 0), false)
            "tcap_export_wav" -> exportTcap(num(a, 0), true)
            "irs" -> irs()
            "pick_ir" -> pickIr(a)
            "ir_preview" -> irPreview(a)
            "write_ir" -> { writeIr(a); irs() }
            "rename_ir" -> { renameIr(a); irs() }
            "pedal_info" -> backend.pedalInfo().toString()
            "latency" -> backend.latency().toString()
            "measure_latency" -> backend.measureLatency(num(a, 0)).toString()
            "dump_flash" -> dumpFlash(str(a, 0))
            "pick_dump" -> pickDump()
            "cancel_task" -> { backend.cancelTask(); "null" }
            "progress" -> (backend.progress() ?: updates?.progress())?.toString() ?: "null"
            "app_update_check" -> updates?.check()?.toString() ?: "null"
            "app_update_install" -> (updates ?: throw IllegalStateException("not implemented on Android yet: app_update_install")).install().toString()
            "perf_profile" -> backend.profile(bool(a, 0, true)).toString()
            "perf_bench" -> perfBench(a)
            "bench_module" -> benchModule(str(a, 0))
            "pick_bench_module" -> pickBenchModule()
            "bench_stamp" -> JsonPrimitive(benchStamp(str(a, 0))).toString()
            "pick_firmware" -> pickFirmware()
            "update_firmware" -> backend.updateFirmware(str(a, 0)).toString()
            "cancel_update" -> { backend.cancelUpdate(); "null" }
            "pack_plan" -> backend.packPlan(num(a, 0), str(a, 1),
                a.getOrNull(2)?.jsonObject ?: JsonObject(emptyMap()), bool(a, 3, false)).toString()
            "import_pack" -> backend.importPack(num(a, 0), str(a, 1),
                a.getOrNull(2)?.jsonObject ?: JsonObject(emptyMap())).toString()
            "reamp_state" -> backend.reampState().toString()
            "reamp_info" -> backend.reampInfo().toString()
            "reamp_begin" -> { backend.reampBegin(str(a, 0), num(a, 1)); "null" }
            "reamp_chunk" -> { backend.reampChunk(str(a, 0)); "null" }
            "reamp_end" -> backend.reampEnd().toString()
            "reamp_play" -> backend.reampPlay(bool(a, 0, true)).toString()
            "reamp_seek" -> backend.reampSeek(num(a, 0)).toString()
            "reamp_region" -> backend.reampRegion(num(a, 0), num(a, 1)).toString()
            "reamp_gain" -> backend.reampGain(flt(a, 0).toDouble()).toString()
            "level_plan" -> backend.levelPlan(num(a, 0)).toString()
            "level_measure" -> backend.levelMeasure(
                (a.getOrNull(0) as? JsonArray)?.mapNotNull { (it as? JsonPrimitive)?.content?.toIntOrNull() }
                    ?: emptyList(), bool(a, 1)).toString()
            "level_apply" -> backend.levelApply(
                (a.getOrNull(0) as? JsonArray)?.mapNotNull { el ->
                    val o = el.jsonObject
                    val index = o["index"]?.jsonPrimitive?.int ?: return@mapNotNull null
                    val volume = o["volume"]?.jsonPrimitive?.int ?: return@mapNotNull null
                    index to volume
                } ?: emptyList(), bool(a, 1)).toString()
            "level_undo_info" -> backend.levelUndoInfo()?.toString() ?: "null"
            "level_undo" -> backend.levelUndo(bool(a, 0)).toString()
            "library" -> backend.library().toString()
            "pick_modules" -> pickModules()
            "install_modules" -> installModules(a)
            "remove_modules" -> removeModules(a)
            else -> throw IllegalArgumentException("not implemented on Android yet: $method")
        }
    }

    private fun pickFirmware(): String {
        val picked = files.pick("*/*") ?: return "null"
        return backend.firmwareInfo(picked.path).toString()
    }

    private fun flashView(data: ByteArray): JsonArray {
        val details = FlashMap.details(data)
        return JsonArray(FlashMap.areas(data).map { st ->
            buildJsonObject {
                put("name", JsonPrimitive(FlashMap.name(st.area.id)))
                put("note", JsonPrimitive(FlashMap.note(st.area.id)))
                put("start", JsonPrimitive(st.area.start)); put("end", JsonPrimitive(st.area.end))
                put("used", JsonPrimitive(st.used))
                put("last", st.last?.let { JsonPrimitive(it) } ?: JsonNull)
                put("detail", JsonPrimitive(details[st.area.id] ?: ""))
            }
        })
    }

    private fun dumpFlash(kind: String): String {
        val (start, length, name) = if (kind == "boot") Triple(0, FlashMap.BOOTLOADER, "waveod bootloader.bin")
        else Triple(0, FlashMap.FLASH, "waveod flash.bin")
        val t0 = System.nanoTime()
        val data = backend.dump(start, length)
        val seconds = Math.round((System.nanoTime() - t0) / 1e9 * 10) / 10.0
        val summary = if (data.size == FlashMap.FLASH) flashView(data) else null
        val file = files.save(name, "application/octet-stream", data) ?: return "null"
        return buildJsonObject {
            put("file", JsonPrimitive(file)); put("size", JsonPrimitive(data.size))
            put("seconds", JsonPrimitive(seconds)); put("summary", summary ?: JsonNull)
        }.toString()
    }

    private fun pickDump(): String {
        val picked = files.pick("*/*") ?: return "null"
        val data = File(picked.path).readBytes()
        if (data.size != FlashMap.FLASH)
            throw IllegalArgumentException("${picked.name}: the dump is ${data.size / 1024} KB, not 8 MB")
        return buildJsonObject {
            put("file", JsonPrimitive(picked.name)); put("size", JsonPrimitive(data.size))
            put("seconds", JsonPrimitive(0)); put("summary", flashView(data))
        }.toString()
    }

    private fun moduleJson(m: Wvlib.Module): JsonObject = buildJsonObject {
        put("id", JsonPrimitive(m.id)); put("hex", JsonPrimitive("%08X".format(m.id)))
        put("menu", JsonPrimitive(m.menu)); put("name", JsonPrimitive(m.name ?: ""))
        put("category", JsonPrimitive(m.category)); put("flags", JsonPrimitive(m.flags))
        put("state", JsonPrimitive(m.state)); put("buffer", JsonPrimitive(m.buffer))
        put("size", JsonPrimitive(m.elf.size))
        put("params", JsonArray(m.params.map { q ->
            buildJsonObject {
                put("name", JsonPrimitive(q.name ?: "")); put("min", JsonPrimitive(q.min))
                put("max", JsonPrimitive(q.max)); put("step", JsonPrimitive(q.step)); put("default", JsonPrimitive(q.default))
                put("unit", JsonPrimitive(q.unit ?: "")); put("options", JsonArray((q.options ?: emptyList()).map { JsonPrimitive(it) }))
                put("knob", JsonPrimitive(q.knob)); put("sync", JsonPrimitive(q.sync != 0))
            }
        }))
    }

    private fun benchModule(path: String): String {
        val file = File(path)
        val source = path.lowercase().endsWith(".c")
        val base = buildJsonObject {
            put("path", JsonPrimitive(path)); put("file", JsonPrimitive(file.name))
            put("source", JsonPrimitive(source)); put("modified", JsonPrimitive(benchStamp(path)))
            put("seconds", JsonPrimitive(0.0)); put("log", JsonPrimitive(""))
        }.toMutableMap()
        val elf: ByteArray
        if (source) {
            val builder = moduleBuilder ?: run {
                base["error"] = JsonPrimitive("py.sdk_missing")
                return JsonObject(base).toString()
            }
            val built = try {
                builder.build(file)
            } catch (e: com.pedrocamargo.waveod.core.audio.ModuleBuilder.BuildError) {
                base["error"] = JsonPrimitive("py.build_failed")
                base["log"] = JsonPrimitive(e.log.ifBlank { e.message.orEmpty() })
                return JsonObject(base).toString()
            }
            elf = built.elf
            base["seconds"] = JsonPrimitive(built.seconds)
            base["log"] = JsonPrimitive(built.log)
        } else {
            elf = try {
                file.readBytes()
            } catch (e: Exception) {
                base["error"] = JsonPrimitive("${file.name}: ${e.message}")
                return JsonObject(base).toString()
            }
        }
        return try {
            JsonObject(base + moduleJson(Wvlib.describe(elf))).toString()
        } catch (e: Exception) {
            base["error"] = JsonPrimitive("${file.name}: ${e.message}")
            JsonObject(base).toString()
        }
    }

    private fun builtForBench(path: String): Triple<ByteArray, String, Double>? {
        val file = File(path)
        if (!path.lowercase().endsWith(".c")) return Triple(file.readBytes(), "", 0.0)
        val builder = moduleBuilder ?: return null
        return try {
            val built = builder.build(file)
            Triple(built.elf, built.log, built.seconds)
        } catch (e: com.pedrocamargo.waveod.core.audio.ModuleBuilder.BuildError) {
            throw IllegalArgumentException(e.log.ifBlank { e.message.orEmpty() })
        }
    }

    private fun pickBenchModule(): String {
        val picked = files.pick("*/*") ?: return "null"
        return benchModule(picked.path)
    }

    private fun benchStamp(path: String): Double {
        val f = File(path)
        return if (!path.lowercase().endsWith(".c")) f.lastModified() / 1000.0
        else (f.parentFile?.listFiles()?.filter { it.isFile && (it.name.endsWith(".c") || it.name.endsWith(".h")) }
            ?.maxOfOrNull { it.lastModified() } ?: f.lastModified()) / 1000.0
    }

    private fun perfBench(a: JsonArray): String {
        val target = a.getOrNull(0)?.jsonObject ?: JsonObject(emptyMap())
        val opts = a.getOrNull(1)?.jsonObject ?: JsonObject(emptyMap())
        val blocks = opts["blocks"]?.jsonPrimitive?.int ?: 1000
        val skip = opts["skip"]?.jsonPrimitive?.int ?: 50
        val cold = opts["cold"]?.jsonPrimitive?.boolean ?: false
        val bypass = opts["bypass"]?.jsonPrimitive?.boolean ?: false
        val kind = (target["kind"] as? JsonPrimitive)?.content ?: "catalog"
        if (kind == "file") {
            val path = (target["path"] as? JsonPrimitive)?.content ?: throw IllegalArgumentException("no module path")
            val built = try {
                builtForBench(path)
            } catch (e: Exception) {
                return buildJsonObject {
                    put("status", JsonPrimitive(-100)); put("status_text", JsonPrimitive("py.bench_not_built"))
                    put("error", JsonPrimitive(e.message.orEmpty())); put("log", JsonPrimitive(e.message.orEmpty()))
                    put("modified", JsonPrimitive(benchStamp(path)))
                }.toString()
            } ?: return buildJsonObject {
                put("status", JsonPrimitive(-100)); put("status_text", JsonPrimitive("py.bench_not_built"))
                put("error", JsonPrimitive("py.sdk_missing")); put("log", JsonPrimitive(""))
                put("modified", JsonPrimitive(benchStamp(path)))
            }.toString()
            val (elf, log, seconds) = built
            val m = Wvlib.describe(elf)
            val result = backend.benchElf(elf, blocks, skip, cold, bypass).toMutableMap()
            result["modified"] = JsonPrimitive(benchStamp(path)); result["size"] = JsonPrimitive(elf.size)
            result["name"] = JsonPrimitive(m.name ?: ""); result["log"] = JsonPrimitive(log)
            result["build_s"] = JsonPrimitive(seconds)
            return JsonObject(result).toString()
        }
        val menu = target["menu"]?.jsonPrimitive?.int ?: 0
        val index = target["index"]?.jsonPrimitive?.int ?: 0
        return backend.benchCatalog(menu, index, blocks, skip, cold, bypass).toString()
    }

    private fun exportPreset(index: Int): String {
        val data = backend.presetData(index)
        val view = backend.preset(index)
        val name = (view["name"] as? JsonPrimitive)?.content?.trim().orEmpty().ifBlank { "preset" }
        val pack = arrayOfNulls<JsonObject>(1)
        val file = files.saveAs("$name.wvpack", "application/octet-stream") { chosen ->
            if (chosen.lowercase().endsWith(".wvp")) {
                pack[0] = null
                data
            } else {
                val (bytes, manifest) = backend.exportPack(index)
                pack[0] = manifest
                bytes
            }
        } ?: return "null"
        val manifest = pack[0] ?: return buildJsonObject {
            put("file", JsonPrimitive(file)); put("pack", JsonPrimitive(false))
            put("clones", JsonPrimitive(0)); put("irs", JsonPrimitive(0)); put("modules", JsonPrimitive(0))
            put("missing", JsonArray(emptyList()))
        }.toString()
        fun count(group: String) = (manifest[group] as? JsonArray)?.count {
            (it.jsonObject["file"] as? JsonPrimitive) != null
        } ?: 0
        val missing = (manifest["modules"] as? JsonArray)?.mapNotNull { el ->
            val o = el.jsonObject
            if ((o["kind"] as? JsonPrimitive)?.content != "missing") null
            else (o["name"] as? JsonPrimitive)?.content?.takeIf { it.isNotEmpty() }
                ?: "0x%08x".format(o["id"]!!.jsonPrimitive.long)
        } ?: emptyList()
        return buildJsonObject {
            put("file", JsonPrimitive(file)); put("pack", JsonPrimitive(true))
            put("clones", JsonPrimitive(count("clones"))); put("irs", JsonPrimitive(count("irs")))
            put("modules", JsonPrimitive(count("modules")))
            put("missing", JsonArray(missing.map { JsonPrimitive(it) }))
        }.toString()
    }

    private fun pickPreset(): String {
        val picked = files.pick("*/*") ?: return "null"
        val data = File(picked.path).readBytes()
        if (data.size >= 2 && data[0] == 'P'.code.toByte() && data[1] == 'K'.code.toByte())
            return backend.packInfo(picked.path).toString()
        val p = PresetCodec.decode(data)
        return buildJsonObject {
            put("path", JsonPrimitive(picked.path)); put("file", JsonPrimitive(picked.name))
            put("name", JsonPrimitive(p.name)); put("blocks", JsonPrimitive(p.chain().size))
            put("pack", JsonPrimitive(false))
        }.toString()
    }

    private fun importPreset(index: Int, path: String) {
        val data = File(path).readBytes()
        PresetCodec.decode(data)
        backend.putPreset(index, data)
    }

    private fun backup(): String {
        val built = BackupArchive.build(backend)
        val file = files.save("waveod presets.wvbak", "application/zip", built.data) ?: return "null"
        return buildJsonObject {
            put("file", JsonPrimitive(file)); put("presets", JsonPrimitive(built.presets))
            put("global", JsonPrimitive(built.global))
        }.toString()
    }

    private fun pickBackup(): String {
        val picked = files.pick("*/*") ?: return "null"
        val (manifest, data) = readBackup(picked.path)
        return buildJsonObject {
            put("path", JsonPrimitive(picked.path)); put("file", JsonPrimitive(picked.name))
            put("presets", JsonPrimitive(data.size))
            put("created", JsonPrimitive(manifest["created"]?.jsonPrimitive?.content ?: ""))
            put("firmware", JsonPrimitive(manifest["firmware"]?.jsonPrimitive?.content ?: ""))
            put("global", JsonPrimitive(manifest["global_controls"] != null))
        }.toString()
    }

    private fun restore(path: String): Int =
        BackupArchive.restore(backend, File(path).readBytes())

    private fun readBackup(path: String): Pair<JsonObject, Map<Int, ByteArray>> {
        val entries = mutableMapOf<String, ByteArray>()
        ZipInputStream(File(path).inputStream()).use { z ->
            while (true) {
                val e = z.nextEntry ?: break
                entries[e.name] = z.readBytes()
            }
        }
        val manifest = entries["manifest.json"]?.let { json.parseToJsonElement(it.toString(Charsets.UTF_8)).jsonObject }
            ?: throw IllegalArgumentException("not a waveod backup (manifest.json is missing)")
        if ((manifest["format"] as? JsonPrimitive)?.content != "waveod-backup")
            throw IllegalArgumentException("not a waveod backup")
        val data = mutableMapOf<Int, ByteArray>()
        for (e in (manifest["presets"] as? JsonArray).orEmpty()) {
            val o = e.jsonObject
            val index = o["index"]!!.jsonPrimitive.int
            val file = o["file"]!!.jsonPrimitive.content
            val body = entries[file] ?: throw IllegalArgumentException("backup entry $file is missing")
            PresetCodec.decode(body)
            data[index] = body
        }
        return manifest to data
    }

    private fun clones(): String = buildJsonArray(backend.clones().map { e ->
        val o = e.jsonObject
        buildJsonObject {
            put("slot", o["slot"]!!)
            put("kind", o["kind"]!!)
            put("kind_text", JsonPrimitive(cloneKind(o["kind"]!!.jsonPrimitive.int)))
            put("named", o["named"]!!); put("name", o["name"]!!)
            o["sample_rate"]?.let { put("sample_rate", it) }
            o["loudness"]?.let { put("loudness", it) }
            o["crc"]?.let { put("crc", it) }
        }
    }).toString()

    private fun cloneKind(kind: Int) = when (kind) {
        0 -> "py.empty"; 1 -> "py.clone_original"; 2 -> "py.clone_nam"
        3 -> "py.clone_nam48"; 4 -> "py.clone_broken"; 5 -> "py.clone_long"; else -> "?"
    }

    private fun writeCloneFit(a: JsonArray) {
        backend.writeCloneFit(num(a, 0), str(a, 1), str(a, 2))
    }

    private fun pickNam(): String {
        val picked = files.pick("*/*") ?: return "null"
        return try {
            val (data, info) = NamCodec.capture(File(picked.path).readText(), false)
            buildJsonObject {
                put("path", JsonPrimitive(picked.path)); put("file", JsonPrimitive(picked.name))
                put("name", JsonPrimitive(NamCodec.defaultName(picked.name)))
                put("arch", JsonPrimitive(info.arch)); put("lite", JsonPrimitive(true))
                put("convert", JsonPrimitive(backend.canCloneFit())); put("di", JsonPrimitive("builtin"))
                put("weights", JsonPrimitive(info.weights))
                put("loudness", info.loudness?.let { JsonPrimitive(it) } ?: JsonNull)
                put("sample_rate", JsonPrimitive(info.sampleRate)); put("bytes", JsonPrimitive(data.size))
                put("rate48", JsonPrimitive(info.rate48))
            }.toString()
        } catch (e: Exception) {
            throw IllegalArgumentException("${picked.name}: ${e.message}")
        }
    }

    private fun writeNam(a: JsonArray) {
        val picked = str(a, 1)
        val name = str(a, 2).ifBlank { NamCodec.defaultName(picked) }
        val native = bool(a, 3)
        val (data, _) = NamCodec.capture(File(picked).readText(), native)
        backend.writeClone(num(a, 0), name.take(NamCodec.NAME_MAX), data)
    }

    private fun irs(): String {
        val names = backend.irNames()
        val slots = backend.userIrs()
        return buildJsonArray((0 until IrCodec.SLOTS).map { i ->
            val s = slots.getOrNull(i)
            buildJsonObject {
                put("slot", JsonPrimitive(i))
                put("name", JsonPrimitive(s?.name ?: names.getOrElse(i) { "User IR ${i + 1}" }))
                put("used", JsonPrimitive(s != null))
                put("samples", if (s == null) JsonNull else JsonArray(
                    IrCodec.unpack(s.data).map { JsonPrimitive(round6(it)) }))
            }
        }).toString()
    }

    private fun pickIr(a: JsonArray): String {
        val picked = files.pick("*/*") ?: return "null"
        return irFileJson(picked, bool(a, 1, false)).toString()
    }

    private fun irPreview(a: JsonArray): String {
        val path = str(a, 0)
        return irFileJson(Files.Picked(path, File(path).name), bool(a, 1, false)).toString()
    }

    private fun irFileJson(picked: Files.Picked, normalize: Boolean): JsonObject {
        val (samples, info) = IrCodec.convert(File(picked.path).readBytes(), normalize)
        return buildJsonObject {
            put("path", JsonPrimitive(picked.path)); put("file", JsonPrimitive(picked.name))
            put("name", JsonPrimitive(IrCodec.defaultName(picked.name)))
            put("samples", JsonArray(samples.map { JsonPrimitive(round6(it)) }))
            put("rate", JsonPrimitive(info.rate)); put("channels", JsonPrimitive(info.channels))
            put("bits", JsonPrimitive(info.bits)); put("fmt", JsonPrimitive(info.fmt))
            put("frames", JsonPrimitive(info.frames)); put("ms", JsonPrimitive(info.ms))
            put("peak_db", JsonPrimitive(info.peakDb)); put("kept", JsonPrimitive(info.kept))
            put("resampled", JsonPrimitive(info.resampled)); put("cut", JsonPrimitive(info.cut))
            put("normalized", JsonPrimitive(info.normalized)); put("gain_db", JsonPrimitive(info.gainDb))
            put("clipped", JsonPrimitive(info.clipped))
        }
    }

    private fun writeIr(a: JsonArray) {
        val slot = num(a, 0); val path = str(a, 1); val normalize = bool(a, 3)
        val (samples, _) = IrCodec.convert(File(path).readBytes(), normalize)
        val name = str(a, 2).ifBlank { IrCodec.defaultName(path) }.take(IrCodec.NAME_MAX)
        backend.writeIr(slot, name, IrCodec.pack(samples))
    }

    private fun renameIr(a: JsonArray) {
        backend.renameIr(num(a, 0), str(a, 1).take(IrCodec.NAME_MAX))
        Thread.sleep(150)
    }

    // ------------------------------------------------------------------ the Tone Capture screen (protocol 27)
    /** the WebView's own language (its prefs), for the capture mode's words */
    private fun captureLang(): Lang = AppLang.forCode(settings.language()) ?: Lang.EN

    private fun tcaps(): String = buildJsonArray(backend.tcaps().map { e ->
        buildJsonObject {
            put("slot", JsonPrimitive(e.slot)); put("used", JsonPrimitive(e.used))
            put("mode", JsonPrimitive(e.mode))
            put("mode_text", JsonPrimitive(
                if (e.used && e.mode in 0 until TcapCodec.MODES) tcapModeText(e.mode, captureLang()) else ""))
            put("name", JsonPrimitive(e.name))
        }
    }).toString()

    /** a record as the screen shows it (webapp.tcap_view): its fields, its mode in words and the 512 taps */
    private fun captureView(slot: Int, rec: TcapCodec.Record): JsonObject = buildJsonObject {
        put("slot", JsonPrimitive(slot)); put("mode", JsonPrimitive(rec.mode))
        put("mode_text", JsonPrimitive(tcapModeText(rec.mode, captureLang())))
        put("name", JsonPrimitive(rec.name)); put("source_name", JsonPrimitive(rec.sourceName))
        put("source_id", JsonPrimitive(rec.sourceId))
        put("level_db", JsonPrimitive(round2(rec.levelDb.toDouble())))
        put("max_boost", JsonPrimitive(round2(rec.maxBoostDb.toDouble())))
        put("max_cut", JsonPrimitive(round2(rec.maxCutDb.toDouble())))
        put("sample_rate", JsonPrimitive(if (rec.sampleRate != 0) rec.sampleRate else TcapCodec.RATE))
        put("source_on", JsonPrimitive(if (rec.sourceOn) 1 else 0))
        put("taps", JsonPrimitive(rec.taps.size)); put("ms", JsonPrimitive(round2(rec.tapsMs)))
        put("peak", JsonPrimitive(round6(rec.peak)))
        put("samples", JsonArray(rec.samples().map { JsonPrimitive(round6(it)) }))
    }

    private fun tcapSlot(slot: Int): String {
        val rec = backend.tcapRecord(slot) ?: return "null"      // an empty slot, or a damaged record
        return captureView(slot, rec).toString()
    }

    private fun pickTcap(): String {
        val picked = files.pick("*/*") ?: return "null"
        val raw = try {
            File(picked.path).readBytes()
        } catch (e: Exception) {
            throw IllegalArgumentException("${picked.name}: ${e.message}")
        }
        TcapCodec.check(raw)?.let { throw IllegalArgumentException("${picked.name}: $it") }
        return JsonObject(captureView(-1, TcapCodec.unpack(raw)) + mapOf(
            "path" to JsonPrimitive(picked.path), "file" to JsonPrimitive(picked.name))).toString()
    }

    private fun importTcap(slot: Int, path: String, name: String) {
        val file = File(path)
        val raw = try {
            file.readBytes()
        } catch (e: Exception) {
            throw IllegalArgumentException("${file.name}: ${e.message}")
        }
        TcapCodec.check(raw)?.let { throw IllegalArgumentException("${file.name}: $it") }
        val rec = TcapCodec.unpack(raw)
        val chosen = name.trim().take(TcapCodec.NAME_LEN)
            .ifBlank { rec.name.ifBlank { TcapCodec.defaultName(path) } }
        backend.tcapWrite(slot, TcapCodec.pack(rec, name = chosen))
    }

    private fun exportTcap(slot: Int, wav: Boolean): String {
        val raw = backend.tcapRaw(slot) ?: throw IllegalArgumentException("there is no capture in slot ${slot + 1}")
        val base = fileName(TcapCodec.unpack(raw).name.ifBlank { "capture" })
        val suggested = if (wav) "$base IR.wav" else "$base${TcapCodec.EXT}"
        val file = files.save(suggested, if (wav) "audio/wav" else "application/octet-stream",
            if (wav) TcapCodec.wav(raw) else raw) ?: return "null"
        return buildJsonObject { put("file", JsonPrimitive(file)) }.toString()
    }

    private fun fileName(name: String): String =
        name.replace(Regex("[^A-Za-z0-9._ -]"), "_").trim().ifBlank { "capture" }

    private fun round2(v: Double): Double = Math.round(v * 100.0) / 100.0

    private fun round6(v: Double) = Math.round(v * 1_000_000.0) / 1_000_000.0

    private fun buildJsonArray(items: List<kotlinx.serialization.json.JsonElement>) = JsonArray(items)

    private fun pickModules(): String {
        val picked = files.pick("*/*") ?: return "null"
        return try {
            val m = Wvlib.describe(File(picked.path).readBytes())
            JsonArray(listOf(buildJsonObject {
                put("path", JsonPrimitive(picked.path)); put("file", JsonPrimitive(picked.name))
                put("error", JsonPrimitive(""))
                put("id", JsonPrimitive(m.id)); put("hex", JsonPrimitive("%08X".format(m.id)))
                put("menu", JsonPrimitive(m.menu)); put("name", JsonPrimitive(m.name ?: ""))
                put("category", JsonPrimitive(m.category)); put("flags", JsonPrimitive(m.flags))
                put("state", JsonPrimitive(m.state)); put("buffer", JsonPrimitive(m.buffer))
                put("size", JsonPrimitive(m.elf.size))
                put("params", JsonArray(m.params.map { p ->
                    buildJsonObject {
                        put("name", JsonPrimitive(p.name ?: "")); put("min", JsonPrimitive(p.min))
                        put("max", JsonPrimitive(p.max)); put("step", JsonPrimitive(p.step))
                        put("default", JsonPrimitive(p.default)); put("unit", JsonPrimitive(p.unit ?: ""))
                        put("options", JsonArray((p.options ?: emptyList()).map { JsonPrimitive(it) }))
                        put("knob", JsonPrimitive(p.knob)); put("sync", JsonPrimitive(p.sync != 0))
                    }
                }))
            })).toString()
        } catch (e: Exception) {
            JsonArray(listOf(buildJsonObject {
                put("path", JsonPrimitive(picked.path)); put("file", JsonPrimitive(picked.name))
                put("error", JsonPrimitive(e.message ?: "invalid module"))
            })).toString()
        }
    }

    private fun installModules(a: JsonArray): String {
        val paths = (a.getOrNull(0) as? JsonArray)?.map { it.jsonPrimitive.content } ?: emptyList()
        if (paths.isEmpty()) return "null"
        return backend.installModules(paths.map { File(it).readBytes() }).toString()
    }

    private fun removeModules(a: JsonArray): String {
        val ids = (a.getOrNull(0) as? JsonArray)?.map { it.jsonPrimitive.long } ?: emptyList()
        return backend.removeModules(ids).toString()
    }

    private fun args(s: String): JsonArray =
        if (s.isBlank()) JsonArray(emptyList()) else json.parseToJsonElement(s).jsonArray

    private fun num(a: JsonArray, i: Int, default: Int = 0): Int =
        (a.getOrNull(i) as? JsonPrimitive)?.int ?: default

    private fun flt(a: JsonArray, i: Int, default: Float = 0f): Float =
        (a.getOrNull(i) as? JsonPrimitive)?.float ?: default

    private fun bool(a: JsonArray, i: Int, default: Boolean = false): Boolean =
        (a.getOrNull(i) as? JsonPrimitive)?.boolean ?: default

    private fun str(a: JsonArray, i: Int): String =
        (a.getOrNull(i) as? JsonPrimitive)?.content ?: ""

    private fun strOrNull(a: JsonArray, i: Int): String? {
        val e = a.getOrNull(i) ?: return null
        if (e is JsonNull) return null
        return (e as? JsonPrimitive)?.content
    }
}
