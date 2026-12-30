package com.pedrocamargo.waveod.ui

import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import com.pedrocamargo.waveod.Prefs
import com.pedrocamargo.waveod.app.session.PedalSession
import com.pedrocamargo.waveod.core.link.LinkStatus
import com.pedrocamargo.waveod.core.protocol.Commands
import com.pedrocamargo.waveod.core.protocol.Param
import com.pedrocamargo.waveod.core.protocol.PedalError
import com.pedrocamargo.waveod.core.protocol.PresetEntry
import com.pedrocamargo.waveod.core.protocol.Rig
import com.pedrocamargo.waveod.core.update.AppUpdate
import com.pedrocamargo.waveod.core.update.FirmwarePending
import com.pedrocamargo.waveod.core.update.FirmwareRelease
import java.io.File
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.delay
import kotlinx.coroutines.isActive
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import kotlinx.serialization.json.JsonObject

enum class WvScreen(val titleKey: String, val tabKey: String) {
    Grid("title.grade", "tab.grade"), Presets("title.presets", "tab.presets"),
    Effects("title.effects", "tab.effects"), Nam("title.nam", "tab.nam"), Irs("title.irs", "tab.irs"),
    Captures("title.captures", "tab.captures"),
    Levels("title.levels", "tab.levels"),
    DeviceCapture("title.device_capture", "tab.device_capture"),
    Drums("title.drums", "tab.drums"), Global("title.global", "tab.global"),
    Controls("title.controls", "tab.controls"), Perf("title.perf", "tab.perf"), Pedal("title.pedal", "tab.pedal"),
}

/** the status bar's meters (protocol 21): IN, PRESET (when the firmware sends it) and OUT, 0..1 on the dB scale */
data class MeterUi(
    val level: List<Float> = listOf(0f, 0f, 0f),
    val peak: List<Float> = listOf(0f, 0f, 0f),
    val preset: Boolean = false,
    val dsp: Float = 0f,
    val live: Boolean = false,
)

/** The native UI's one state: the link, the active preset and the selected block. */
class PedalState(
    private val session: PedalSession,
    private val scope: CoroutineScope,
    private val prefs: Prefs? = null,
    private val cacheDir: File? = null,
) {
    var screen by mutableStateOf(WvScreen.Grid)
    /** the CONTROLES editor replaces the screen it was opened from (there is no tab for it) */
    var controlsOpen by mutableStateOf(false)
    var controlsGlobal by mutableStateOf(false)
    /** the preset whose table is open (null: the live preset) */
    var controlsIndex by mutableStateOf<Int?>(null)
    var status by mutableStateOf<LinkStatus?>(null)
    var midiDevices by mutableStateOf<List<String>>(emptyList())
    var rig by mutableStateOf<Rig?>(null)
    var presets by mutableStateOf<List<PresetEntry>>(emptyList())
    var selectedSlot by mutableStateOf<Int?>(null)
    var selectedCell by mutableStateOf<Int?>(null)
    var params by mutableStateOf<List<Param>>(emptyList())
    var paramsFailed by mutableStateOf(false)
    var busy by mutableStateOf(false)
    var error by mutableStateOf<String?>(null)
    var info by mutableStateOf<JsonObject?>(null)
    var latency by mutableStateOf<JsonObject?>(null)
    var firmwareBusy by mutableStateOf(false)
    var firmwareProgress by mutableStateOf<JsonObject?>(null)
    var firmwareResult by mutableStateOf<JsonObject?>(null)
    var firmwareError by mutableStateOf<String?>(null)
    var fwRelease by mutableStateOf<FirmwareRelease.Release?>(null)
    var fwChecking by mutableStateOf(false)
    var fwCheckError by mutableStateOf<String?>(null)
    var fwBuild by mutableStateOf(prefs?.firmwareBuild() ?: FirmwareRelease.Build.LITE)
        private set
    var meters by mutableStateOf(MeterUi())
    var fwDownload by mutableStateOf<Pair<Long, Long>?>(null)
    var fwFile by mutableStateOf<FirmwareFile?>(null)
    var fwPending by mutableStateOf<FirmwarePending.Pending?>(null)
    private var downloadCancel = false

    /** the .bin chosen by the person: a release's (version + build) or a local file (version = file name) */
    data class FirmwareFile(
        val path: String,
        val version: String,
        val build: FirmwareRelease.Build?,
        val info: JsonObject,
    )

    private var loadedFor = -1
    private var dragging = false

    val connected get() = status?.phase == "connected"

    fun start() {
        scope.launch(Dispatchers.IO) {
            val pending = session.pendingFirmware()
            withContext(Dispatchers.Main) { fwPending = pending }
            while (isActive) {
                try {
                    refresh()
                } catch (e: Exception) {
                    withContext(Dispatchers.Main) { error = e.message }
                }
                delay(700)
            }
        }
        scope.launch(Dispatchers.IO) { meterLoop() }
    }

    private suspend fun meterLoop() {
        val fall = 0.85f * 0.85f
        val peakFall = 0.024f
        val dspFall = 0.9f * 0.9f
        fun pos(peak: Double): Float =
            if (peak <= 0) 0f else ((20 * Math.log10(peak) + 48) / 48).coerceIn(0.0, 1.0).toFloat()
        fun num(m: JsonObject, k: String): Double? =
            (m[k] as? kotlinx.serialization.json.JsonPrimitive)?.content?.toDoubleOrNull()
        var prev = MeterUi()
        while (kotlin.coroutines.coroutineContext.isActive) {
            val s = status
            if (s?.phase == "connected" && (s.protocol ?: 0) >= Commands.METERS_PROTOCOL) {
                try {
                    val m = session.meters()
                    val hasPreset = m["preset_rms"] is kotlinx.serialization.json.JsonPrimitive &&
                        num(m, "preset_rms") != null
                    val v = listOf(pos(num(m, "in_peak") ?: 0.0),
                        if (hasPreset) pos(num(m, "preset_rms") ?: 0.0) else 0f,
                        pos(num(m, "out_peak") ?: 0.0))
                    val level = prev.level.mapIndexed { i, old -> maxOf(v[i], old * fall) }
                    val peak = prev.peak.mapIndexed { i, old -> maxOf(level[i], old - peakFall) }
                    val worst = num(m, "worst_ms") ?: 0.0
                    val period = num(m, "period_ms") ?: 0.0
                    val load = if (period > 0) (100.0 * worst / period).toFloat() else 0f
                    val dsp = maxOf(load.coerceIn(0f, 100f), prev.dsp * dspFall)
                    val next = MeterUi(level, peak, hasPreset, dsp, true)
                    prev = next
                    withContext(Dispatchers.Main) { meters = next }
                } catch (_: Exception) {
                    // the link's own status reports a pedal that went away; keep the last reading decaying
                }
            } else if (prev != MeterUi()) {
                prev = MeterUi()
                withContext(Dispatchers.Main) { meters = prev }
            }
            delay(100)
        }
    }

    private suspend fun refresh() {
        val s = session.status()
        val midi = session.midiDevices()
        withContext(Dispatchers.Main) { status = s; midiDevices = midi }
        if (s.phase != "connected") return
        if (loadedFor != s.connections) {
            loadedFor = s.connections
            val r = session.rig()
            val list = session.presets()
            val info = session.pedalInfo()
            withContext(Dispatchers.Main) {
                rig = r
                presets = list
                this@PedalState.info = info
                error = null
            }
            selectedSlot?.let { loadParams(it) }
        } else if (!dragging) {
            val r = session.rig()
            withContext(Dispatchers.Main) { rig = r }
        }
    }

    fun select(slot: Int?, cell: Int) {
        selectedSlot = slot
        selectedCell = cell
        paramsFailed = false
        if (slot == null) {
            params = emptyList()
        } else {
            scope.launch(Dispatchers.IO) { loadParams(slot) }
        }
    }

    private suspend fun loadParams(slot: Int) {
        try {
            val list = session.block(slot)
            withContext(Dispatchers.Main) { params = list; paramsFailed = false }
        } catch (e: Exception) {
            withContext(Dispatchers.Main) { params = emptyList(); paramsFailed = true }
        }
    }

    /** protocol 10+: the pedal marks a parameter as per-scene (its value then follows the active scene) */
    val canScenes get() = (status?.protocol ?: 0) >= 10

    /** protocol 16+: the pedal inserts into a lane, moving the blocks along it (EDIT_INSERT) */
    val canInsert get() = (status?.protocol ?: 0) >= 16

    fun sceneParam(slot: Int, k: Int) {
        scope.launch(Dispatchers.IO) {
            try {
                val r = session.edit(Commands.EDIT_SCENE_PARAM, slot, k, 0, 0f, null)
                if (r.result < 0) throw PedalError("O pedal não aceitou marcar este parâmetro por cena")
                loadParams(slot)
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { error = e.message }
            }
        }
    }

    fun setParam(k: Int, value: Float) {
        val list = params.map { if (it.k == k) it.copy(value = value) else it }
        params = list
        val slot = selectedSlot ?: return
        scope.launch(Dispatchers.IO) {
            try {
                val r = session.edit(0, slot, k, 0, value, null)
                // the edit reply carries the quantized param from the pedal; update only that
                // field so the UI tracks the real value during drag without replacing the whole
                // list (which would trigger a Slider recomposition and oscillation).
                r.param?.let { qp ->
                    withContext(Dispatchers.Main) {
                        params = params.map { if (it.k == qp.k) qp else it }
                    }
                }
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { error = e.message }
            }
        }
    }

    /** Re-read params from the pedal after a drag ends so the UI shows the real quantized value.
     *  Called separately from setParam to avoid a feedback loop: setParam updates the local state
     *  immediately for responsive dragging; calling loadParams inside it would trigger a Compose
     *  recomposition that fires onValueChangeFinished again, causing oscillation. */
    fun syncParams() {
        val slot = selectedSlot ?: return
        scope.launch(Dispatchers.IO) { loadParams(slot) }
    }

    fun drag(on: Boolean) { dragging = on }

    private fun firstFreeCell(): Int {
        val used = rig?.blocks?.map { it.cell }?.toSet() ?: emptySet()
        val cells = (rig?.lanes?.rows ?: 2) * 6
        return (0 until cells).firstOrNull { it !in used } ?: -1
    }

    private suspend fun reloadRig() {
        val r = session.rig()
        withContext(Dispatchers.Main) { rig = r }
    }

    fun chooseModel(menu: Int, index: Int, onDone: () -> Unit = {}) {
        scope.launch(Dispatchers.IO) {
            try {
                val slot = selectedSlot
                val result = if (slot != null) {
                    session.edit(5, slot, menu, index, 0f, null)
                } else {
                    val cell = selectedCell?.takeIf { c -> rig?.blocks?.none { it.cell == c } == true } ?: firstFreeCell()
                    if (cell < 0) throw IllegalStateException("a cadeia está cheia")
                    session.edit(2, cell, menu, index, 0f, null)
                }
                val newSlot = result.result.takeIf { it >= 0 }
                if (newSlot != null) selectedSlot = newSlot
                reloadRig()
                newSlot?.let { loadParams(it) }
                withContext(Dispatchers.Main) { onDone() }
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { error = e.message; onDone() }
            }
        }
    }

    fun removeSelected() {
        val slot = selectedSlot ?: return
        scope.launch(Dispatchers.IO) {
            try {
                session.edit(4, slot, 0, 0, 0f, null)
                selectedSlot = null
                params = emptyList()
                reloadRig()
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { error = e.message }
            }
        }
    }

    fun moveSelected(cell: Int) {
        val slot = selectedSlot ?: return
        if (cell !in 0..11) return
        scope.launch(Dispatchers.IO) {
            try {
                session.edit(3, slot, cell, 0, 0f, null)
                selectedCell = cell
                reloadRig()
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { error = e.message }
            }
        }
    }

    fun setRoute(mode: Int) {
        val r = rig ?: return
        scope.launch(Dispatchers.IO) {
            try {
                if (r.lanes != null) session.setMode(mode)
                else session.edit(6, mode, r.route.split, r.route.merge, 0f, null)
                reloadRig()
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { error = e.message }
            }
        }
    }

    /** move a divisão/junção: the Studio's EDIT_ROUTE, with the same mode and the other joint kept */
    fun setRoute(mode: Int, split: Int, merge: Int) {
        scope.launch(Dispatchers.IO) {
            try {
                val r = session.edit(Commands.EDIT_ROUTE, mode, split, merge, 0f, null)
                if (r.result < 0) throw PedalError("O pedal recusou esse roteamento")
                reloadRig()
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { error = e.message }
            }
        }
    }

    fun setRow3(on: Boolean) {
        scope.launch(Dispatchers.IO) {
            try {
                val r = session.setRow3(on)
                if (r.result <= 0) throw PedalError(if (on) "O pedal não conseguiu ligar a terceira linha agora" else "A terceira linha ainda está em uso")
                reloadRig()
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { error = e.message }
            }
        }
    }

    fun setRowEnd(row: Int, out: Boolean, kind: Int, at: Int = 0, col: Int = 0) {
        scope.launch(Dispatchers.IO) {
            try {
                val r = session.setRowEnd(row, out, kind, at, col)
                if (r.result <= 0) throw PedalError("O pedal recusou essa ligação (um laço, talvez)")
                reloadRig()
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { error = e.message }
            }
        }
    }

    fun setJoint(k: Int, value: Int) {
        scope.launch(Dispatchers.IO) {
            try {
                session.setJoint(k, value)
                reloadRig()
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { error = e.message }
            }
        }
    }

    fun setVolume(value: Int) {
        scope.launch(Dispatchers.IO) {
            try {
                session.edit(Commands.EDIT_VOLUME, value.coerceIn(0, 100), 0, 0, 0f, null)
                reloadRig()
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { error = e.message }
            }
        }
    }

    fun setBpm(bpm: Int) {
        if (bpm !in 40..300) return
        scope.launch(Dispatchers.IO) {
            try {
                session.edit(Commands.EDIT_BPM, bpm, 0, 0, 0f, null)
                reloadRig()
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { error = e.message }
            }
        }
    }

    data class BlockClip(
        val menu: Int, val index: Int, val id: Long, val name: String, val on: Boolean, val params: List<Param>,
    )

    var clip by mutableStateOf<BlockClip?>(null)
        private set

    fun copySelected() {
        val slot = selectedSlot ?: return
        val block = rig?.blocks?.firstOrNull { it.slot == slot } ?: return
        scope.launch(Dispatchers.IO) {
            try {
                val ps = session.block(slot)
                withContext(Dispatchers.Main) {
                    clip = BlockClip(block.menu, block.index, block.id, block.name, block.on, ps)
                }
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { error = e.message }
            }
        }
    }

    /** the clipboard's block into the selected block, or into the selected (or first free) cell */
    fun pasteClipboard() {
        val c = clip ?: return
        val slot = selectedSlot
        val cell = selectedCell
        scope.launch(Dispatchers.IO) {
            try {
                val newSlot: Int
                if (slot != null) {
                    val r = session.edit(Commands.EDIT_REPLACE, slot, c.menu, c.index, 0f, null)
                    if (r.result < 0) throw PedalError("o pedal recusou o bloco")
                    newSlot = slot
                } else {
                    val target = cell?.takeIf { cd -> rig?.blocks?.none { b -> b.cell == cd } == true }
                        ?: firstFreeCell()
                    if (target < 0) throw PedalError("a cadeia está cheia")
                    val r = session.edit(Commands.EDIT_PLACE, target, c.menu, c.index, 0f, null)
                    if (r.result < 0) throw PedalError("o pedal recusou o bloco")
                    newSlot = r.result
                }
                val targetParams = session.block(newSlot)
                for (p in c.params) {
                    val tp = targetParams.firstOrNull { it.name == p.name && it.knob == p.knob }
                        ?: targetParams.firstOrNull { it.name == p.name } ?: continue
                    session.edit(Commands.EDIT_PARAM, newSlot, tp.k, 0, p.value, null)
                }
                session.edit(Commands.EDIT_ON, newSlot, if (c.on) 1 else 0, 0, 0f, null)
                withContext(Dispatchers.Main) {
                    selectedSlot = newSlot
                    selectedCell = null
                }
                reloadRig()
                loadParams(newSlot)
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { error = e.message }
            }
        }
    }

    fun moveBlock(slot: Int, cell: Int) {
        scope.launch(Dispatchers.IO) {
            try {
                session.edit(Commands.EDIT_MOVE, slot, cell, 0, 0f, null)
                withContext(Dispatchers.Main) { selectedCell = cell }
                reloadRig()
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { error = e.message }
            }
        }
    }

    fun insertBlock(slot: Int, lane: Int, at: Int) {
        scope.launch(Dispatchers.IO) {
            try {
                val r = session.edit(Commands.EDIT_INSERT, slot, lane, at, 0f, null)
                if (r.result < 0) throw PedalError("Sem espaço nessa linha para inserir")
                reloadRig()
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { error = e.message }
            }
        }
    }

    fun copyScene(from: Int, to: Int) {
        scope.launch(Dispatchers.IO) {
            try {
                session.edit(Commands.EDIT_SCENE_COPY, from, to, 0, 0f, null)
                reloadRig()
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { error = e.message }
            }
        }
    }

    fun revertScene(index: Int) {
        scope.launch(Dispatchers.IO) {
            try {
                val r = session.edit(Commands.EDIT_SCENE_REVERT, index, 0, 0, 0f, null)
                if (r.result < 0) throw PedalError("Esta cena não tem valores gravados para voltar")
                reloadRig()
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { error = e.message }
            }
        }
    }

    fun renameScene(index: Int, name: String) {
        scope.launch(Dispatchers.IO) {
            try {
                session.edit(15, index, 0, 0, 0f, name.trim().uppercase().take(10))
                reloadRig()
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { error = e.message }
            }
        }
    }

    fun toggleBlock(slot: Int) {
        val block = rig?.blocks?.firstOrNull { it.slot == slot } ?: return
        scope.launch(Dispatchers.IO) {
            try {
                session.edit(1, slot, if (block.on) 0 else 1, 0, 0f, null)
                val r = session.rig()
                withContext(Dispatchers.Main) { rig = r }
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { error = e.message }
            }
        }
    }

    fun saveAs(destination: Int, name: String) {
        if (destination !in 0..239) return
        scope.launch(Dispatchers.IO) {
            withContext(Dispatchers.Main) { busy = true }
            try {
                val nm = name.trim().take(17).ifBlank { rig?.name.orEmpty() }
                session.edit(Commands.EDIT_NAME, 0, 0, 0, 0f, nm)
                session.edit(Commands.EDIT_SAVE, destination, 0, 0, 0f, null)
                val r = session.rig()
                val list = session.presets()
                withContext(Dispatchers.Main) { rig = r; presets = list; busy = false }
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { error = e.message; busy = false }
            }
        }
    }

    fun save() {
        val index = rig?.index ?: return
        scope.launch(Dispatchers.IO) {
            withContext(Dispatchers.Main) { busy = true }
            try {
                session.edit(11, index, 0, 0, 0f, null)
                val r = session.rig()
                val list = session.presets()
                withContext(Dispatchers.Main) { rig = r; presets = list; busy = false }
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { error = e.message; busy = false }
            }
        }
    }

    fun loadPreset(index: Int) {
        scope.launch(Dispatchers.IO) {
            withContext(Dispatchers.Main) { busy = true }
            try {
                session.load(index)
                val r = session.rig()
                val list = session.presets()
                withContext(Dispatchers.Main) {
                    rig = r
                    presets = list
                    selectedSlot = null
                    params = emptyList()
                    busy = false
                }
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { error = e.message; busy = false }
            }
        }
    }

    fun scene(index: Int) {
        scope.launch(Dispatchers.IO) {
            try {
                val op = if ((status?.protocol ?: 0) >= 10) 12 else 8
                session.edit(op, index, 0, 0, 0f, null)
                val r = session.rig()
                withContext(Dispatchers.Main) { rig = r }
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { error = e.message }
            }
        }
    }

    fun cancelFirmware() { session.cancelUpdate() }

    private fun firmwareJob(block: suspend () -> JsonObject) {
        firmwareBusy = true
        firmwareProgress = null
        firmwareError = null
        firmwareResult = null
        // the session exposes the updater's packets (done/total): poll it while the write runs
        val poll = scope.launch(Dispatchers.IO) {
            while (isActive) {
                val p = session.progress()
                withContext(Dispatchers.Main) { firmwareProgress = p }
                delay(250)
            }
        }
        scope.launch(Dispatchers.IO) {
            try {
                val r = block()
                withContext(Dispatchers.Main) {
                    firmwareResult = r
                    firmwareBusy = false
                    refreshPending()
                }
            } catch (e: Exception) {
                withContext(Dispatchers.Main) {
                    firmwareError = e.message
                    firmwareBusy = false
                    refreshPending()
                }
            } finally {
                poll.cancel()
                withContext(Dispatchers.Main) { firmwareProgress = null }
            }
        }
    }

    /** the normal path: a fresh backup, the jump, the four sections and the restore */
    fun updateFirmware(path: String) {
        firmwareJob { session.updateFirmware(path) }
    }

    fun flashSelected() {
        fwFile?.let { updateFirmware(it.path) }
    }

    /** the pending record's flash: from the bootloader, or the restore when the pedal already came back */
    fun retryFirmware() {
        firmwareJob { session.retryFirmware() }
    }

    fun flashWithoutBackup(path: String) {
        firmwareJob { session.flashWithoutBackup(path) }
    }

    /** a new file in recovery keeps the backup taken before the jump (the bootloader cannot take a new one) */
    fun flashWithSavedBackup(path: String) {
        firmwareJob { session.flashWithSavedBackup(path) }
    }

    fun checkFirmware() {
        if (fwChecking) return
        fwChecking = true
        fwCheckError = null
        scope.launch(Dispatchers.IO) {
            try {
                val feed = AppUpdate.Http().getText(AppUpdate.RELEASES, "application/vnd.github+json")
                val release = FirmwareRelease.select(feed)
                withContext(Dispatchers.Main) {
                    fwRelease = release
                    if (release == null) fwCheckError = "no release"
                }
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { fwCheckError = e.message ?: e.javaClass.simpleName }
            } finally {
                withContext(Dispatchers.Main) { fwChecking = false }
            }
        }
    }

    fun chooseFirmwareBuild(build: FirmwareRelease.Build) {
        fwBuild = build
        prefs?.setFirmwareBuild(build)
    }

    fun selectFirmware(path: String) {
        scope.launch(Dispatchers.IO) {
            try {
                val info = session.firmwareInfo(path)
                withContext(Dispatchers.Main) {
                    fwFile = FirmwareFile(path, File(path).name, null, info)
                    firmwareError = null
                    firmwareResult = null
                }
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { firmwareError = e.message }
            }
        }
    }

    fun downloadFirmware() {
        val release = fwRelease ?: return
        val cache = cacheDir ?: run { firmwareError = "py.no_storage"; return }
        if (fwDownload != null || firmwareBusy) return
        val build = fwBuild
        downloadCancel = false
        fwDownload = 0L to 0L
        firmwareError = null
        firmwareResult = null
        scope.launch(Dispatchers.IO) {
            try {
                val sums = release.sums?.let { AppUpdate.Http().getText(it.url, "text/plain") }
                    ?: throw IllegalStateException("py.upd_missing")
                val target = FirmwareRelease.target(release, build, sums)
                    ?: throw IllegalStateException("py.upd_missing")
                val dir = File(cache, "updates").apply { mkdirs() }
                val dest = File(dir, target.asset.name)
                FirmwareRelease.download(
                    target, dest,
                    progress = { done, total -> fwDownload = done to total },
                    cancel = { downloadCancel },
                )
                val info = session.firmwareInfo(dest.path)
                withContext(Dispatchers.Main) {
                    fwFile = FirmwareFile(dest.path, release.tag.removePrefix("v"), build, info)
                    fwDownload = null
                }
            } catch (_: FirmwareRelease.CancelledException) {
                withContext(Dispatchers.Main) { fwDownload = null }
            } catch (e: Exception) {
                withContext(Dispatchers.Main) {
                    fwDownload = null
                    firmwareError = e.message
                }
            }
        }
    }

    fun cancelDownload() { downloadCancel = true }

    fun refreshPending() {
        scope.launch(Dispatchers.IO) {
            val pending = session.pendingFirmware()
            withContext(Dispatchers.Main) { fwPending = pending }
        }
    }

    fun measureLatency(route: Int = 3) {
        scope.launch(Dispatchers.IO) {
            try {
                val r = session.measureLatency(route)
                withContext(Dispatchers.Main) { latency = r }
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { error = e.message }
            }
        }
    }

    fun renamePreset(index: Int, name: String) {
        scope.launch(Dispatchers.IO) {
            try {
                session.rename(index, name)
                val list = session.presets()
                withContext(Dispatchers.Main) { presets = list }
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { error = e.message }
            }
        }
    }

    fun copyPreset(src: Int, dst: Int) {
        scope.launch(Dispatchers.IO) {
            try {
                session.copy(src, dst)
                val list = session.presets()
                val r = session.rig()
                withContext(Dispatchers.Main) { presets = list; rig = r }
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { error = e.message }
            }
        }
    }

    fun movePreset(src: Int, dst: Int) {
        scope.launch(Dispatchers.IO) {
            try {
                session.move(src, dst)
                val list = session.presets()
                val r = session.rig()
                withContext(Dispatchers.Main) { presets = list; rig = r }
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { error = e.message }
            }
        }
    }

    fun refreshAll() {
        scope.launch(Dispatchers.IO) {
            try {
                val r = session.rig()
                val list = session.presets()
                val info = session.pedalInfo()
                withContext(Dispatchers.Main) { rig = r; presets = list; this@PedalState.info = info }
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { error = e.message }
            }
        }
    }

    suspend fun catalog(menu: Int): List<com.pedrocamargo.waveod.core.protocol.CatalogItem> =
        withContext(Dispatchers.IO) { session.catalog(menu) }

    fun retry() { session.retry() }
    fun clearError() { error = null }
}
