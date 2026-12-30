package com.pedrocamargo.waveod.app.session

import com.pedrocamargo.waveod.app.bridge.Backend
import com.pedrocamargo.waveod.app.bridge.BackupArchive
import com.pedrocamargo.waveod.app.bridge.Hello
import com.pedrocamargo.waveod.core.link.LinkMachine
import com.pedrocamargo.waveod.core.link.LinkStatus
import com.pedrocamargo.waveod.core.link.MidiPorts
import com.pedrocamargo.waveod.core.protocol.CatalogItem
import com.pedrocamargo.waveod.core.protocol.Commands
import com.pedrocamargo.waveod.core.protocol.ControlsCodec
import com.pedrocamargo.waveod.core.protocol.EditResult
import com.pedrocamargo.waveod.core.protocol.NotWaveod
import com.pedrocamargo.waveod.core.protocol.Param
import com.pedrocamargo.waveod.core.protocol.Pedal
import com.pedrocamargo.waveod.core.protocol.PedalError
import com.pedrocamargo.waveod.core.protocol.PresetEntry
import com.pedrocamargo.waveod.core.protocol.Rig
import com.pedrocamargo.waveod.core.transport.PortError
import com.pedrocamargo.waveod.core.transport.TimeoutException
import kotlinx.serialization.json.JsonObject
import kotlinx.serialization.json.JsonPrimitive
import kotlinx.serialization.json.buildJsonObject
import kotlinx.serialization.json.put
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Job
import kotlinx.coroutines.delay
import kotlinx.coroutines.isActive
import kotlinx.coroutines.launch

/** The one pedal session: the link loop plus one call at a time, as webapp.Api does on the PC. */
class PedalSession(
    private val ports: MidiPorts,
    private val scope: CoroutineScope,
    private val timeoutMs: Long = 4000,
    private val audio: com.pedrocamargo.waveod.core.audio.UsbAudio? = null,
    private val dataDir: java.io.File? = null,
    private val cloneFit: com.pedrocamargo.waveod.core.audio.CloneFitRunner? = null,
    private val reconnectMs: Long = 30_000,
    demo: com.pedrocamargo.waveod.core.transport.Transport? = null,
) : Backend {
    private val demoMode = demo != null
    private val machine = LinkMachine(ports, timeoutMs, demo)
    private val lock = Any()
    private var job: Job? = null
    @Volatile private var paused = false
    @Volatile private var progressJson: JsonObject? = null
    @Volatile private var cancel = false
    private var lastPhase = ""

    fun start() {
        if (job != null) return
        job = scope.launch {
            while (isActive) {
                // paused (or updating the firmware) is checked under the same lock: no tick can open the port
                val s = synchronized(lock) { if (paused) null else machine.tick() }
                if (s == null) { delay(500); continue }
                if (s.phase != lastPhase) {
                    lastPhase = s.phase
                    android.util.Log.i("waveod", "link ${s.phase} code=${s.code} attempts=${s.attempts} name=${s.name}")
                }
                delay(when (s.phase) {
                    "connected" -> 2000L
                    "busy", "old", "silent" -> 3000L
                    "boot" -> 1500L
                    else -> 1500L
                })
            }
        }
    }

    fun pause() { paused = true }
    fun resume() { paused = false }

    fun close() {
        job?.cancel()
        job = null
        // do not wait for a call in flight on the UI/teardown path: drop the link now
        machine.lost("py.link_lost")
    }

    override fun status(): LinkStatus = machine.status
    override fun midiDevices(): List<String> = try { ports.listOutputs() } catch (_: Exception) { emptyList() }

    override fun retry() { machine.retry() }

    override fun hello(): Hello {
        val s = status()
        return Hello(
            connected = s.phase == "connected",
            transport = s.transport,
            name = s.name,
            version = s.version,
            protocol = s.protocol,
            error = if (s.phase == "connected") null else s.message.ifBlank { null },
        )
    }

    private fun <T> call(fn: (Pedal) -> T): T = synchronized(lock) {
        val pedal = machine.pedal() ?: throw PedalError("the pedal is disconnected")
        try {
            fn(pedal)
        } catch (e: TimeoutException) {
            if (!present()) machine.lost("py.link_lost")
            throw e
        } catch (e: NotWaveod) {
            if (!present()) machine.lost("py.link_lost")
            throw e
        } catch (e: PortError) {
            machine.lost("py.link_lost")
            throw e
        }
    }

    private fun present(): Boolean {
        if (demoMode) return true
        return try {
            ports.listOutputs().any { it == machine.status.name }
        } catch (_: Exception) {
            false
        }
    }

    override fun rig(): Rig = call { it.rig() }
    override fun block(slot: Int): List<Param> = call { it.block(slot) }
    override fun catalog(menu: Int): List<CatalogItem> = call { it.catalog(menu) }
    override fun edit(op: Int, a: Int, b: Int, c: Int, value: Float, text: String?): EditResult =
        call { it.edit(op, a, b, c, value, text) }
    override fun setMode(mode: Int): EditResult = call { it.setMode(mode) }
    override fun setRow3(on: Boolean): EditResult = call { it.setRow3(on) }
    override fun setRowEnd(row: Int, out: Boolean, kind: Int, at: Int, col: Int): EditResult =
        call { it.setRowEnd(row, out, kind, at, col) }
    override fun setJoint(k: Int, value: Int): EditResult = call { it.setJoint(k, value) }
    override fun presets(): List<PresetEntry> = call { it.presets() }
    override fun preset(index: Int): JsonObject = call { it.presetView(index) }
    override fun presetData(index: Int): ByteArray = call { it.get(index).second }
    override fun putPreset(index: Int, data: ByteArray) = call { it.put(index, data) }
    override fun rename(index: Int, name: String): String = call { it.rename(index, name) }
    override fun move(src: Int, dst: Int) = call { it.move(src, dst) }
    override fun copy(src: Int, dst: Int) = call { it.copy(src, dst) }
    override fun load(index: Int) = call { it.load(index) }
    override fun settings(): JsonObject = call { it.settings() }
    override fun setSettings(changes: JsonObject): JsonObject = call { it.setSettings(changes) }
    fun eqProfiles(op: Int = 0, profile: Int = 0, name: String? = null): JsonObject =
        call { it.eqProfiles(op, profile, name) }
    fun meters(): JsonObject = call { it.meters() }
    fun levels(): com.pedrocamargo.waveod.core.protocol.LevelsCodec.Reading = call { it.levels() }
    fun captureBook(slot: Int, cab: Int, name: String): Int = call { it.captureBook(slot, cab, name) }
    fun captureStatus(): com.pedrocamargo.waveod.core.protocol.CaptureStatus = call { it.captureStatus() }
    fun captureCancel() = call { it.captureCancel() }
    override fun drums(): JsonObject = call { it.drums() }
    override fun drumPattern(place: Int): JsonObject = call { it.drumPattern(place) }
    override fun drumPlay(place: Int?, on: Boolean): JsonObject = call { it.drumPlay(place, on) }
    override fun drumRename(place: Int, name: String): JsonObject = call { it.drumRename(place, name) }
    override fun drumEmpty(place: Int): JsonObject = call { it.drumEmpty(place) }
    override fun drumConvert(data: ByteArray, kit: String, once: Boolean, name: String): JsonObject {
        val p = com.pedrocamargo.waveod.core.protocol.DrumsMidi.convert(data, kit, once, name.ifBlank { null })
        val rec = com.pedrocamargo.waveod.core.protocol.DrumsMidi.record(p)
        return buildJsonObject {
            put("name", p.name); put("bpm", p.bpm); put("bars", p.bars); put("beats", p.beats)
            put("hits", p.hits); put("events", p.events.size); put("cut", p.cut)
            put("dropped", com.pedrocamargo.waveod.core.protocol.DrumsMidi.describe(p.dropped))
            put("all_channels", p.channel == null); put("once", p.once); put("kit", p.kit)
            put("record", android.util.Base64.encodeToString(rec, android.util.Base64.NO_WRAP))
            put("roll", buildJsonObject {
                val r = com.pedrocamargo.waveod.core.protocol.DrumsMidi.roll(p.events)
                put("length", r.length); put("once", r.once)
                put("hits", kotlinx.serialization.json.JsonArray(r.hits.map { h ->
                    kotlinx.serialization.json.JsonArray(h.map { kotlinx.serialization.json.JsonPrimitive(it) })
                }))
            })
        }
    }
    override fun drumWrite(place: Int, record: ByteArray): JsonObject {
        call { it.drumPut(place, record) }
        return drums()
    }
    override fun controls(index: Int): JsonObject = call { it.controlsView(index) }
    override fun writeControls(index: Int, table: JsonObject, mods: kotlinx.serialization.json.JsonArray?): Int =
        call { it.writeControls(index, table, mods) }
    override fun globalControls(): JsonObject = call { it.globalControlsView() }
    override fun writeGlobalControls(table: JsonObject): Int = call { it.writeGlobalControls(table) }
    override fun globalControlsChunk(): ByteArray = call { it.globalControls().chunk() }
    override fun writeGlobalControlsChunk(bytes: ByteArray) =
        call { it.setGlobalControls(ControlsCodec.fromChunk(bytes) ?: throw PedalError("invalid global table")) }
    override fun clones(): kotlinx.serialization.json.JsonArray = call { it.clones() }
    override fun writeNam(slot: Int, path: String, name: String, native: Boolean): kotlinx.serialization.json.JsonArray {
        val (data, _) = com.pedrocamargo.waveod.core.protocol.NamCodec.capture(java.io.File(path).readText(), native)
        val nm = name.trim().take(com.pedrocamargo.waveod.core.protocol.NamCodec.NAME_MAX)
            .ifBlank { com.pedrocamargo.waveod.core.protocol.NamCodec.defaultName(path) }
        return call { pedal -> pedal.writeClone(slot, nm, data); pedal.clones() }
    }
    override fun renameClone(slot: Int, name: String): kotlinx.serialization.json.JsonArray = call { pedal ->
        val data = com.pedrocamargo.waveod.core.protocol.IrCodec.cloneSlots(
            { off, n -> pedal.dump(com.pedrocamargo.waveod.core.protocol.IrCodec.CLONE_FS_BASE + off, n) },
            listOf(slot),
        )[slot]?.data ?: throw PedalError("Clone slot ${slot + 1} is empty")
        pedal.writeClone(slot, name.trim().take(com.pedrocamargo.waveod.core.protocol.NamCodec.NAME_MAX), data)
        pedal.clones()
    }
    override fun deleteClone(slot: Int): kotlinx.serialization.json.JsonArray = call { pedal ->
        pedal.writeClone(slot, "", ByteArray(0))
        pedal.clones()
    }
    override fun writeClone(slot: Int, name: String, data: ByteArray) = call { it.writeClone(slot, name, data) }
    override fun canCloneFit(): Boolean = cloneFit != null
    override fun writeCloneFit(slot: Int, path: String, name: String): kotlinx.serialization.json.JsonArray {
        val converter = cloneFit ?: throw PedalError("py.clonefit_missing")
        val nm = name.trim().take(com.pedrocamargo.waveod.core.protocol.NamCodec.NAME_MAX)
            .ifBlank { com.pedrocamargo.waveod.core.protocol.NamCodec.defaultName(path) }
        progressJson = buildJsonObject {
            put("label", JsonPrimitive("py.task_clone_fit")); put("done", JsonPrimitive(0))
            put("total", JsonPrimitive(com.pedrocamargo.waveod.core.audio.CloneFitRunner.STEPS))
            put("unit", JsonPrimitive("steps"))
        }
        val data = try {
            converter.convert(java.io.File(path)) { done, total ->
                progressJson = buildJsonObject {
                    put("label", JsonPrimitive("py.task_clone_fit")); put("done", JsonPrimitive(done))
                    put("total", JsonPrimitive(total)); put("unit", JsonPrimitive("steps"))
                }
            }
        } finally {
            progressJson = null
        }
        val stored = data.copyOf(minOf(data.size, com.pedrocamargo.waveod.core.audio.CloneFitRunner.STORED))
        return call { pedal ->
            pedal.writeClone(slot, nm, stored)
            pedal.clones()
        }
    }
    override fun irNames(): List<String> = call { it.irNames() }
    override fun irs(): kotlinx.serialization.json.JsonArray {
        val names = irNames()
        // the demonstration does not have a flash to read the IRs from: show the names, without audio
        val slots = if (demoMode) emptyList<com.pedrocamargo.waveod.core.protocol.IrCodec.Slot?>() else userIrs()
        return kotlinx.serialization.json.JsonArray((0 until com.pedrocamargo.waveod.core.protocol.IrCodec.SLOTS).map { i ->
            val s = slots.getOrNull(i)
            buildJsonObject {
                put("slot", JsonPrimitive(i))
                put("name", JsonPrimitive(s?.name ?: names.getOrElse(i) { "User IR ${i + 1}" }))
                put("used", JsonPrimitive(s != null))
                put("samples", if (s == null) kotlinx.serialization.json.JsonNull else
                    kotlinx.serialization.json.JsonArray(com.pedrocamargo.waveod.core.protocol.IrCodec.unpack(s.data)
                        .map { JsonPrimitive(Math.round(it * 1_000_000.0) / 1_000_000.0) }))
            }
        })
    }

    override fun irPreview(path: String, normalize: Boolean): JsonObject {
        val (samples, info) = com.pedrocamargo.waveod.core.protocol.IrCodec.convert(
            java.io.File(path).readBytes(), normalize)
        return buildJsonObject {
            put("path", JsonPrimitive(path)); put("file", JsonPrimitive(java.io.File(path).name))
            put("name", JsonPrimitive(com.pedrocamargo.waveod.core.protocol.IrCodec.defaultName(path)))
            put("samples", kotlinx.serialization.json.JsonArray(samples.map {
                JsonPrimitive(Math.round(it * 1_000_000.0) / 1_000_000.0)
            }))
            put("rate", JsonPrimitive(info.rate)); put("channels", JsonPrimitive(info.channels))
            put("bits", JsonPrimitive(info.bits)); put("fmt", JsonPrimitive(info.fmt))
            put("frames", JsonPrimitive(info.frames)); put("ms", JsonPrimitive(info.ms))
            put("peak_db", JsonPrimitive(info.peakDb)); put("kept", JsonPrimitive(info.kept))
            put("resampled", JsonPrimitive(info.resampled)); put("cut", JsonPrimitive(info.cut))
            put("normalized", JsonPrimitive(info.normalized)); put("gain_db", JsonPrimitive(info.gainDb))
            put("clipped", JsonPrimitive(info.clipped))
        }
    }

    override fun writeIrFile(slot: Int, path: String, name: String, normalize: Boolean):
        kotlinx.serialization.json.JsonArray {
        val (samples, _) = com.pedrocamargo.waveod.core.protocol.IrCodec.convert(
            java.io.File(path).readBytes(), normalize)
        val n = name.trim().take(com.pedrocamargo.waveod.core.protocol.IrCodec.NAME_MAX)
            .ifBlank { com.pedrocamargo.waveod.core.protocol.IrCodec.defaultName(path) }
        call { it.writeIr(slot, n, com.pedrocamargo.waveod.core.protocol.IrCodec.pack(samples)) }
        return irs()
    }

    override fun renameIrSlot(slot: Int, name: String): kotlinx.serialization.json.JsonArray {
        call { it.renameIr(slot, name.take(com.pedrocamargo.waveod.core.protocol.IrCodec.NAME_MAX)) }
        Thread.sleep(150)
        return irs()
    }
    override fun deleteIrSlot(slot: Int): kotlinx.serialization.json.JsonArray {
        call { it.writeIr(slot, "", ByteArray(0)) }
        Thread.sleep(150)
        return irs()
    }
    override fun userIrs(): List<com.pedrocamargo.waveod.core.protocol.IrCodec.Slot?> = call { it.userIrs() }
    override fun writeIr(slot: Int, name: String, data: ByteArray) = call { it.writeIr(slot, name, data) }
    override fun renameIr(slot: Int, name: String) = call { it.renameIr(slot, name) }
    override fun library(): JsonObject = call { it.libraryJson() }

    // ------------------------------------------------------------------ the tone capture bank (protocol 27)
    /** a waveod before protocol 27 has no capture bank: its screen shows the old state instead of an error */
    override fun canTcap(): Boolean = status().protocol >= Commands.TCAP_PROTOCOL

    private fun tcapOld(): PedalError =
        PedalError("the pedal's firmware has no tone capture bank (protocol ${status().protocol})")

    override fun tcaps(): List<com.pedrocamargo.waveod.core.protocol.TcapCodec.Entry> =
        if (!canTcap()) emptyList() else call { it.tcapList() }

    override fun tcapRaw(slot: Int): ByteArray? = if (!canTcap()) null else call { it.tcapRead(slot) }

    override fun tcapWrite(slot: Int, record: ByteArray) {
        if (!canTcap()) throw tcapOld()
        call { it.tcapWrite(slot, record) }
    }

    override fun tcapRename(slot: Int, name: String): List<com.pedrocamargo.waveod.core.protocol.TcapCodec.Entry> =
        if (!canTcap()) throw tcapOld() else call { it.tcapRename(slot, name) }

    override fun tcapDelete(slot: Int): List<com.pedrocamargo.waveod.core.protocol.TcapCodec.Entry> =
        if (!canTcap()) throw tcapOld() else call { pedal -> pedal.tcapDelete(slot); pedal.tcapList() }

    // ------------------------------------------------------------------ the community's library (wvlib)
    private val wvlibPreviewed = object : LinkedHashMap<String, ByteArray>() {
        override fun removeEldestEntry(eldest: MutableMap.MutableEntry<String, ByteArray>?) = size > 4
    }

    override fun wvlibList(q: String, menu: String): JsonObject = com.pedrocamargo.waveod.core.protocol.WvlibStore.list(q, menu)

    override fun wvlibPreview(slug: String, file: String): JsonObject {
        val elf = wvlibPreviewed[slug] ?: com.pedrocamargo.waveod.core.protocol.WvlibStore.download(slug)
        val view = com.pedrocamargo.waveod.core.protocol.WvlibStore.describe(elf, slug, file)
        if (((view["error"] as? JsonPrimitive)?.content ?: "erro").isEmpty())
            synchronized(wvlibPreviewed) { wvlibPreviewed[slug] = elf }
        return view
    }

    override fun wvlibInstall(slug: String): JsonObject {
        val elf = synchronized(wvlibPreviewed) { wvlibPreviewed[slug] }
            ?: com.pedrocamargo.waveod.core.protocol.WvlibStore.download(slug)
        val module = com.pedrocamargo.waveod.core.protocol.Wvlib.describe(elf)
        val lib = call { it.installModules(listOf(elf)) }
        synchronized(wvlibPreviewed) { wvlibPreviewed[slug] = elf }
        return buildJsonObject {
            put("library", lib)
            put("id", JsonPrimitive(module.id)); put("menu", JsonPrimitive(module.menu))
            put("name", JsonPrimitive(module.name.orEmpty())); put("category", JsonPrimitive(module.category))
            put("knobs", JsonPrimitive(module.params.size))
        }
    }
    override fun installModules(elfs: List<ByteArray>): JsonObject = call { it.installModules(elfs) }
    override fun removeModules(ids: List<Long>): JsonObject = call { it.removeModules(ids) }

    override fun favorites(): kotlinx.serialization.json.JsonArray = call { it.favorites() }
    override fun favoriteSave(slot: Int, name: String): kotlinx.serialization.json.JsonArray {
        call { pedal ->
            val rec = pedal.favoriteOf(slot, name)
            pedal.favoritePut(com.pedrocamargo.waveod.core.protocol.FavoriteCodec.FAV_NEW, rec)
        }
        return favorites()
    }
    override fun favoriteApply(key: Long, slot: Int, cell: Int): Int = call { it.favoriteApply(key, slot, cell) }
    override fun favoriteDelete(key: Long): kotlinx.serialization.json.JsonArray {
        call { it.favoritePut(key, ByteArray(0)) }
        return favorites()
    }
    override fun favoriteRename(key: Long, name: String): kotlinx.serialization.json.JsonArray {
        call { pedal ->
            val f = com.pedrocamargo.waveod.core.protocol.FavoriteCodec.decode(pedal.favoriteGet(key.toInt()))
            pedal.favoritePut(key, com.pedrocamargo.waveod.core.protocol.FavoriteCodec.encode(
                f.copy(name = name.trim().take(com.pedrocamargo.waveod.core.protocol.FavoriteCodec.NAME_LEN))))
        }
        return favorites()
    }
    override fun favoriteDefault(key: Long, on: Boolean): kotlinx.serialization.json.JsonArray {
        call { pedal ->
            val f = com.pedrocamargo.waveod.core.protocol.FavoriteCodec.decode(pedal.favoriteGet(key.toInt()))
            pedal.favoritePut(key, com.pedrocamargo.waveod.core.protocol.FavoriteCodec.encode(f.copy(default = on)))
        }
        return favorites()
    }
    override fun favoriteExport(keys: List<Long>): ByteArray = call { pedal ->
        com.pedrocamargo.waveod.core.protocol.FavoriteCodec.fileBytes(keys.map {
            com.pedrocamargo.waveod.core.protocol.FavoriteCodec.decode(pedal.favoriteGet(it.toInt()))
        })
    }
    override fun favoriteImport(data: ByteArray): kotlinx.serialization.json.JsonArray {
        val list = com.pedrocamargo.waveod.core.protocol.FavoriteCodec.readFile(data)
        call { pedal ->
            for (f in list) pedal.favoritePut(
                com.pedrocamargo.waveod.core.protocol.FavoriteCodec.FAV_NEW,
                com.pedrocamargo.waveod.core.protocol.FavoriteCodec.encode(f),
            )
        }
        return favorites()
    }

    // ------------------------------------------------------------------ the pedal screen and Desempenho
    override fun pedalInfo(): JsonObject = call { it.pedalInfoView(machine.status.name) }
    override fun latency(): JsonObject = call { it.latencyResult() }
    override fun measureLatency(route: Int): JsonObject {
        cancel = false
        progressJson = buildJsonObject {
            put("label", JsonPrimitive("py.task_latency")); put("done", JsonPrimitive(0))
            put("total", JsonPrimitive(0)); put("unit", JsonPrimitive("runs"))
        }
        try {
            return call { pedal ->
                pedal.measureLatency(route, progress = { done, total ->
                    progressJson = buildJsonObject {
                        put("label", JsonPrimitive("py.task_latency")); put("done", JsonPrimitive(done))
                        put("total", JsonPrimitive(total)); put("unit", JsonPrimitive("runs"))
                    }
                }, cancel = { cancel })
            }
        } finally { progressJson = null }
    }

    /** the dump read in 256 KB steps so the page can follow it and stop it */
    override fun dump(start: Int, length: Int): ByteArray {
        val step = 256 * 1024
        val out = java.io.ByteArrayOutputStream()
        cancel = false
        try {
            var off = start
            while (off < start + length) {
                if (cancel) throw PedalError("py.dump_cancelled")
                val n = minOf(step, start + length - off)
                out.write(call { it.dump(off, n) })
                off += n
                progressJson = buildJsonObject {
                    put("label", JsonPrimitive(if (length > com.pedrocamargo.waveod.core.protocol.FlashMap.BOOTLOADER) "py.dump_all" else "py.dump_boot"))
                    put("done", JsonPrimitive((off - start) / 1024)); put("total", JsonPrimitive(length / 1024))
                    put("unit", JsonPrimitive("KB")); put("cancel", JsonPrimitive(true)); put("task", JsonPrimitive("dump"))
                }
            }
        } finally { progressJson = null }
        return out.toByteArray()
    }

    override fun progress(): JsonObject? = progressJson
    override fun cancelTask() { cancel = true }

    override fun profile(reset: Boolean): JsonObject = call { it.profile(reset) }
    override fun benchCatalog(menu: Int, index: Int, blocks: Int, skip: Int, cold: Boolean, bypass: Boolean): JsonObject =
        call { it.benchRequest(com.pedrocamargo.waveod.core.protocol.BenchCodec.SOURCE_CATALOG, menu, index,
            blocks, skip, cold, bypass) }

    // ------------------------------------------------------------------ the firmware
    override fun firmwareInfo(path: String): JsonObject {
        val img = com.pedrocamargo.waveod.core.protocol.FirmwareImage.load(path)
        return buildJsonObject {
            put("path", JsonPrimitive(path)); put("file", JsonPrimitive(java.io.File(path).name))
            put("version", JsonPrimitive(img.version)); put("size", JsonPrimitive(img.raw.size))
            put("sections", kotlinx.serialization.json.JsonArray(img.describe().map { sec ->
                buildJsonObject { put("name", JsonPrimitive(sec.name)); put("size", JsonPrimitive(sec.size)) }
            }))
        }
    }

    private fun updateStep(label: String, done: Int = 0, total: Int = 0) {
        progressJson = buildJsonObject {
            put("label", JsonPrimitive(label)); put("done", JsonPrimitive(done)); put("total", JsonPrimitive(total))
            put("unit", JsonPrimitive("packets")); put("cancel", JsonPrimitive(true)); put("task", JsonPrimitive("update"))
        }
    }

    private fun openPort(name: String): com.pedrocamargo.waveod.core.transport.Transport {
        var last: Exception? = null
        repeat(10) {
            try {
                return ports.open(name)
            } catch (e: Exception) {
                last = e
                Thread.sleep(300)
            }
        }
        throw PedalError("cannot open $name: ${last?.message}")
    }

    /** after a flash the pedal reboots; tick until it answers as the new firmware */
    private fun reconnectAfterUpdate(timeoutMs: Long): Boolean {
        val t0 = System.currentTimeMillis()
        while (System.currentTimeMillis() - t0 < timeoutMs) {
            val s = synchronized(lock) { machine.tick() }
            if (s.phase == "connected") return true
            Thread.sleep(1000)
        }
        return false
    }

    /** the link must not tick while the port belongs to the flash: paused, with the machine told it lost it */
    private fun <T> withLinkPaused(block: () -> T): T {
        val wasPaused = paused
        synchronized(lock) {
            paused = true
            machine.lost("py.link_lost")
        }
        return try {
            block()
        } finally {
            progressJson = null
            synchronized(lock) { paused = wasPaused }
        }
    }

    private fun updatesDir(): java.io.File? =
        dataDir?.let { java.io.File(it, "updates").apply { mkdirs() } }

    private fun stamp(): String = java.text.SimpleDateFormat(
        "yyyy-MM-dd'T'HH:mm:ss", java.util.Locale.US,
    ).format(java.util.Date())

    fun pendingFirmware(): com.pedrocamargo.waveod.core.update.FirmwarePending.Pending? =
        updatesDir()?.let { com.pedrocamargo.waveod.core.update.FirmwarePending.load(it) }

    private fun portName(): String {
        val name = machine.status.name.ifBlank {
            ports.listOutputs().firstOrNull(com.pedrocamargo.waveod.core.link.PortMatch::isPedal).orEmpty()
        }
        if (name.isBlank()) throw PedalError("the pedal is disconnected")
        return name
    }

    private fun elapsed(t0: Long): Double = Math.round((System.nanoTime() - t0) / 1e9 * 10) / 10.0

    /** the .wvbak is taken here, before the jump: a failed flash can be finished with it later */
    private fun prepare(path: String): com.pedrocamargo.waveod.core.update.FirmwarePending.Pending {
        val dir = updatesDir() ?: throw PedalError("py.no_storage")
        com.pedrocamargo.waveod.core.protocol.FirmwareImage.load(path)
        // G6: never flash without a backup; the presets and the global table come back after the reboot
        val built = BackupArchive.build(this)
        val backup = com.pedrocamargo.waveod.core.update.FirmwarePending.backupFile(dir)
        backup.writeBytes(built.data)
        val p = com.pedrocamargo.waveod.core.update.FirmwarePending.Pending(
            path, backup.path, machine.status.version, stamp(),
        )
        com.pedrocamargo.waveod.core.update.FirmwarePending.save(dir, p)
        return p
    }

    override fun updateFirmware(path: String): JsonObject {
        val p = prepare(path)
        return withLinkPaused { runFlash(p) }
    }

    /** recovery without a backup, only after the explicit accept: writes, does not restore */
    fun flashWithoutBackup(path: String): JsonObject {
        val dir = updatesDir() ?: throw PedalError("py.no_storage")
        com.pedrocamargo.waveod.core.protocol.FirmwareImage.load(path)
        val p = com.pedrocamargo.waveod.core.update.FirmwarePending.Pending(
            path, null, machine.status.version, stamp(),
        )
        com.pedrocamargo.waveod.core.update.FirmwarePending.save(dir, p)
        return withLinkPaused { runFlash(p) }
    }

    /** the pending record's flash: works from the app or from the bootloader, restores when it has a backup */
    fun retryFirmware(): JsonObject {
        val dir = updatesDir() ?: throw PedalError("py.no_storage")
        val p = com.pedrocamargo.waveod.core.update.FirmwarePending.load(dir)
            ?: throw PedalError("py.upd_no_pending")
        return withLinkPaused {
            val name = portName()
            val boot = try {
                val port = openPort(name)
                try {
                    com.pedrocamargo.waveod.core.protocol.FirmwareUpdate.probe(port)
                } finally {
                    try { port.close() } catch (_: Exception) {}
                }
            } catch (e: Exception) {
                throw PedalError("cannot open $name: ${e.message}")
            }
            if (boot) {
                if (!com.pedrocamargo.waveod.core.update.FirmwarePending.hasFile(p)) {
                    throw PedalError("py.upd_file_gone")
                }
                runFlash(p)
            } else {
                finishRestore(p, dir)
            }
        }
    }

    /** a new file in recovery reuses the backup taken before the jump: the bootloader cannot produce a new one */
    fun flashWithSavedBackup(path: String): JsonObject {
        val dir = updatesDir() ?: throw PedalError("py.no_storage")
        val previous = com.pedrocamargo.waveod.core.update.FirmwarePending.load(dir)
            ?: throw PedalError("py.upd_no_pending")
        val backup = previous.backup ?: throw PedalError("py.upd_no_backup")
        if (!java.io.File(backup).isFile) throw PedalError("py.upd_no_backup")
        com.pedrocamargo.waveod.core.protocol.FirmwareImage.load(path)
        val p = com.pedrocamargo.waveod.core.update.FirmwarePending.Pending(
            path, backup, machine.status.version, stamp(),
        )
        com.pedrocamargo.waveod.core.update.FirmwarePending.save(dir, p)
        return withLinkPaused { runFlash(p) }
    }

    /** the flash had finished, only the restore is missing: the app is back, restore and clear the record */
    private fun finishRestore(
        p: com.pedrocamargo.waveod.core.update.FirmwarePending.Pending,
        dir: java.io.File,
    ): JsonObject {
        val t0 = System.nanoTime()
        if (!reconnectAfterUpdate(reconnectMs)) throw PedalError("py.up_not_back")
        var restored = 0
        var error: String? = null
        val restore = when {
            p.backup == null -> "none"
            !java.io.File(p.backup).isFile -> "missing"
            else -> try {
                restored = BackupArchive.restore(this, java.io.File(p.backup).readBytes())
                "ok"
            } catch (e: Exception) {
                error = e.message
                "failed"
            }
        }
        if (restore != "failed") com.pedrocamargo.waveod.core.update.FirmwarePending.clear(dir)
        return buildJsonObject {
            put("seconds", JsonPrimitive(elapsed(t0))); put("finished", JsonPrimitive(true))
            put("restore", JsonPrimitive(restore)); put("restored", JsonPrimitive(restored))
            put("restore_error", error?.let { JsonPrimitive(it) } ?: kotlinx.serialization.json.JsonNull)
        }
    }

    private fun runFlash(p: com.pedrocamargo.waveod.core.update.FirmwarePending.Pending): JsonObject {
        val dir = updatesDir() ?: throw PedalError("py.no_storage")
        val img = com.pedrocamargo.waveod.core.protocol.FirmwareImage.load(p.file)
        val name = portName()
        cancel = false
        var port: com.pedrocamargo.waveod.core.transport.Transport? = null
        val t0 = System.nanoTime()
        try {
            updateStep("py.update_looking")
            port = openPort(name)
            if (!com.pedrocamargo.waveod.core.protocol.FirmwareUpdate.probe(port)) {
                updateStep("py.update_rebooting")
                com.pedrocamargo.waveod.core.protocol.FirmwareUpdate.requestJump(port)
                try { port.close() } catch (_: Exception) {}
                port = null
                port = com.pedrocamargo.waveod.core.protocol.FirmwareUpdate.waitBootloader(
                    ports, name, cancel = { cancel },
                ) ?: throw PedalError("py.cancelled")
            }
            updateStep("py.update_query")
            val up = com.pedrocamargo.waveod.core.protocol.FirmwareUpdate.Updater(
                img,
                send0 = { checkNotNull(port).send(it) },
                progress = { done, total ->
                    updateStep(if (done < total) "py.update_section" else "py.update_finishing", done, total)
                },
            )
            com.pedrocamargo.waveod.core.protocol.FirmwareUpdate.run(port, up, cancel = { cancel })
            try { port.close() } catch (_: Exception) {}
            port = null
            val cameBack = reconnectAfterUpdate(reconnectMs)
            var log = "updated from the Android app"
            var restored = 0
            var restoreError: String? = null
            val restore = when {
                p.backup == null -> {
                    log += "; no backup to restore"
                    "none"
                }
                !java.io.File(p.backup).isFile -> {
                    log += "; the backup file is gone"
                    "missing"
                }
                !cameBack -> {
                    log += "; the pedal did not come back in time for the backup restore"
                    "timeout"
                }
                else -> try {
                    restored = BackupArchive.restore(this, java.io.File(p.backup).readBytes())
                    log += "; restored $restored presets"
                    "ok"
                } catch (e: Exception) {
                    restoreError = e.message
                    log += "; the backup could not be restored: ${e.message}"
                    "failed"
                }
            }
            // timeout/failed keep the record and the .wvbak: the card offers "backup pendente — restaurar"
            if (restore == "none" || restore == "ok" || restore == "missing") {
                com.pedrocamargo.waveod.core.update.FirmwarePending.clear(dir)
            }
            return buildJsonObject {
                put("seconds", JsonPrimitive(elapsed(t0))); put("version", JsonPrimitive(img.version))
                put("log", JsonPrimitive(log)); put("restore", JsonPrimitive(restore))
                put("restored", JsonPrimitive(restored))
                put("restore_error", restoreError?.let { JsonPrimitive(it) } ?: kotlinx.serialization.json.JsonNull)
            }
        } finally {
            try { port?.close() } catch (_: Exception) {}
            progressJson = null
        }
    }

    override fun cancelUpdate() { cancel = true }

    // ------------------------------------------------------------------ preset packs (.wvpack)
    private data class PackState(
        val path: String, val modified: Long, val pack: com.pedrocamargo.waveod.core.protocol.PackCodec.Pack,
        val survey: com.pedrocamargo.waveod.core.protocol.PackCodec.Survey,
    )

    private var packState: PackState? = null

    override fun exportPack(index: Int): Pair<ByteArray, JsonObject> {
        val tmp = java.io.File.createTempFile("waveod-pack", ".wvpack")
        progressJson = buildJsonObject {
            put("label", JsonPrimitive("py.task_pack_export")); put("done", JsonPrimitive(0))
            put("total", JsonPrimitive(0)); put("unit", JsonPrimitive("items"))
        }
        try {
            val man = call { pedal ->
                com.pedrocamargo.waveod.core.protocol.PackCodec.export(pedal, index, tmp.path) { done, total ->
                    progressJson = buildJsonObject {
                        put("label", JsonPrimitive("py.task_pack_export")); put("done", JsonPrimitive(done))
                        put("total", JsonPrimitive(total)); put("unit", JsonPrimitive("items"))
                    }
                }
            }
            return tmp.readBytes() to man
        } finally {
            tmp.delete()
            progressJson = null
        }
    }

    override fun packInfo(path: String): JsonObject = com.pedrocamargo.waveod.core.protocol.PackCodec.info(path)

    private fun packState(path: String, fresh: Boolean): PackState {
        val modified = java.io.File(path).lastModified()
        val cached = packState
        if (!fresh && cached != null && cached.path == path && cached.modified == modified) return cached
        val pk = com.pedrocamargo.waveod.core.protocol.PackCodec.read(path)
        progressJson = buildJsonObject {
            put("label", JsonPrimitive("py.task_pack_read")); put("done", JsonPrimitive(0))
            put("total", JsonPrimitive(0)); put("unit", JsonPrimitive("items"))
        }
        val survey = try {
            call { pedal -> com.pedrocamargo.waveod.core.protocol.PackCodec.survey(pedal, pk) }
        } finally {
            progressJson = null
        }
        return PackState(path, modified, pk, survey).also { packState = it }
    }

    override fun packPlan(index: Int, path: String, choices: JsonObject, fresh: Boolean): JsonObject {
        val st = packState(path, fresh)
        val ch = com.pedrocamargo.waveod.core.protocol.PackCodec.choices(choices)
        return com.pedrocamargo.waveod.core.protocol.PackCodec.planJson(
            st.pack, st.survey, ch, java.io.File(path).name,
        )
    }

    // ------------------------------------------------------------------ the pedal's USB audio (Reamp / Level)
    private fun unavailableAudio(): JsonObject = buildJsonObject {
        put("available", JsonPrimitive(false)); put("playing", JsonPrimitive(false)); put("pos", JsonPrimitive(0))
        put("level", JsonPrimitive(0.0)); put("error", JsonPrimitive("py.reamp_no_audio"))
        put("out", buildJsonObject { put("on", JsonPrimitive(false)); put("error", JsonPrimitive("")) })
    }

    override fun reampState(): JsonObject = audio?.state() ?: unavailableAudio()
    override fun reampInfo(): JsonObject = audio?.info() ?: unavailableAudio()
    override fun reampBegin(name: String, frames: Int) {
        (audio ?: throw PedalError("py.reamp_no_audio")).begin(name, frames)
    }
    override fun reampChunk(data: String) {
        (audio ?: throw PedalError("py.reamp_no_audio")).chunk(data)
    }
    override fun reampEnd(): JsonObject = (audio ?: throw PedalError("py.reamp_no_audio")).end()
    override fun reampPlay(on: Boolean): JsonObject = (audio ?: throw PedalError("py.reamp_no_audio")).play(on)
    override fun reampSeek(pos: Int): JsonObject = (audio ?: throw PedalError("py.reamp_no_audio")).seek(pos)
    override fun reampRegion(start: Int, end: Int): JsonObject =
        (audio ?: throw PedalError("py.reamp_no_audio")).region(start, end)
    override fun reampGain(db: Double): JsonObject = (audio ?: throw PedalError("py.reamp_no_audio")).gain(db)

    private fun levelUndoFile(): java.io.File {
        val dir = dataDir ?: throw PedalError("py.level_no_undo")
        return java.io.File(dir, "level_undo.json")
    }

    override fun levelPlan(count: Int): JsonObject {
        val plan = com.pedrocamargo.waveod.core.audio.Level.planSeconds(
            (audio ?: throw PedalError("py.reamp_no_audio")).reampInfo(), count,
        )
        return buildJsonObject {
            put("loop", JsonPrimitive(plan.loop)); put("window", JsonPrimitive(plan.window))
            put("total", JsonPrimitive(plan.total))
        }
    }

    override fun levelMeasure(indices: List<Int>, discard: Boolean): JsonObject {
        val a = audio ?: throw PedalError("py.reamp_no_audio")
        val opened = !a.capturing()
        if (opened) a.startCapture()
        progressJson = buildJsonObject {
            put("label", JsonPrimitive("py.task_level")); put("done", JsonPrimitive(0))
            put("total", JsonPrimitive(indices.size)); put("unit", JsonPrimitive("presets"))
        }
        try {
            val source = object : com.pedrocamargo.waveod.core.audio.Level.ReampSource {
                override fun info() = a.reampInfo()
                override fun play(on: Boolean) { a.play(on) }
                override fun seek(pos: Int) { a.seek(pos) }
            }
            val r = call { pedal ->
                com.pedrocamargo.waveod.core.audio.Level.measure(
                    pedal, source, a.meter(), indices,
                    progress = { done, total, _ ->
                        progressJson = buildJsonObject {
                            put("label", JsonPrimitive("py.task_level")); put("done", JsonPrimitive(done))
                            put("total", JsonPrimitive(total)); put("unit", JsonPrimitive("presets"))
                        }
                    },
                    cancel = { cancel }, discard = discard,
                )
            }
            return buildJsonObject {
                put("rows", kotlinx.serialization.json.JsonArray(r.rows.map { row ->
                    buildJsonObject {
                        put("index", JsonPrimitive(row.index)); put("label", JsonPrimitive(row.label))
                        put("name", JsonPrimitive(row.name)); put("volume", JsonPrimitive(row.volume))
                        put("lufs", row.lufs?.let { JsonPrimitive(it) } ?: kotlinx.serialization.json.JsonNull)
                        put("peak", row.peak?.let { JsonPrimitive(it) } ?: kotlinx.serialization.json.JsonNull)
                    }
                }))
                put("loop", JsonPrimitive(r.loop)); put("window", JsonPrimitive(r.window))
                put("cancelled", JsonPrimitive(r.cancelled))
            }
        } finally {
            if (opened) a.closeCapture()
            progressJson = null
        }
    }

    override fun levelApply(changes: List<Pair<Int, Int>>, discard: Boolean): Int =
        call { com.pedrocamargo.waveod.core.audio.Level.apply(it, changes, levelUndoFile(), discard) }

    override fun levelUndoInfo(): JsonObject? =
        com.pedrocamargo.waveod.core.audio.Level.undoInfo(levelUndoFile())

    override fun levelUndo(discard: Boolean): JsonObject {
        val (restored, skipped) = call {
            com.pedrocamargo.waveod.core.audio.Level.undo(it, levelUndoFile(), discard)
        }
        return buildJsonObject {
            put("restored", JsonPrimitive(restored)); put("skipped", JsonPrimitive(skipped))
        }
    }

    override fun importPack(index: Int, path: String, choices: JsonObject): JsonObject {
        packState = null
        val pk = com.pedrocamargo.waveod.core.protocol.PackCodec.read(path)
        val ch = com.pedrocamargo.waveod.core.protocol.PackCodec.choices(choices)
        progressJson = buildJsonObject {
            put("label", JsonPrimitive("py.task_pack_import")); put("done", JsonPrimitive(0))
            put("total", JsonPrimitive(0)); put("unit", JsonPrimitive("items"))
        }
        try {
            val (items, _) = call { pedal ->
                com.pedrocamargo.waveod.core.protocol.PackCodec.apply(pedal, pk, index, ch) { done, total ->
                    progressJson = buildJsonObject {
                        put("label", JsonPrimitive("py.task_pack_import")); put("done", JsonPrimitive(done))
                        put("total", JsonPrimitive(total)); put("unit", JsonPrimitive("items"))
                    }
                }
            }
            return buildJsonObject {
                put("items", kotlinx.serialization.json.JsonArray(items.map {
                    com.pedrocamargo.waveod.core.protocol.PackCodec.itemJson(it)
                }))
            }
        } finally {
            progressJson = null
        }
    }

    override fun benchElf(elf: ByteArray, blocks: Int, skip: Int, cold: Boolean, bypass: Boolean): JsonObject = call { pedal ->
        pedal.sendElf(elf)
        val m = com.pedrocamargo.waveod.core.protocol.Wvlib.describe(elf)
        val knobs = FloatArray(com.pedrocamargo.waveod.core.protocol.BenchCodec.KNOBS) { com.pedrocamargo.waveod.core.protocol.BenchCodec.NAN }
        for (q in m.params) if (q.knob in 0 until knobs.size) knobs[q.knob] = q.default
        pedal.benchRequest(com.pedrocamargo.waveod.core.protocol.BenchCodec.SOURCE_ELF, m.menu, 0, blocks, skip,
            cold, bypass, knobs = knobs.toList())
    }
}
