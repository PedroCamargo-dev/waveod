package com.pedrocamargo.waveod.ui

import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import com.pedrocamargo.waveod.app.session.PedalSession
import com.pedrocamargo.waveod.core.link.LinkStatus
import com.pedrocamargo.waveod.core.protocol.Commands
import com.pedrocamargo.waveod.core.protocol.Param
import com.pedrocamargo.waveod.core.protocol.PedalError
import com.pedrocamargo.waveod.core.protocol.PresetEntry
import com.pedrocamargo.waveod.core.protocol.Rig
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.delay
import kotlinx.coroutines.isActive
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import kotlinx.serialization.json.JsonObject

enum class WvScreen(val title: String) {
    Grid("Grade"), Presets("Presets"), Effects("Efeitos"), Nam("NAM"), Irs("IRs"),
    Drums("Bateria"), Global("Global"), Perf("Desempenho"), Pedal("Pedal"),
}

/** The native UI's one state: the link, the active preset and the selected block. */
class PedalState(private val session: PedalSession, private val scope: CoroutineScope) {
    var screen by mutableStateOf(WvScreen.Grid)
    var status by mutableStateOf<LinkStatus?>(null)
    var midiDevices by mutableStateOf<List<String>>(emptyList())
    var rig by mutableStateOf<Rig?>(null)
    var presets by mutableStateOf<List<PresetEntry>>(emptyList())
    var selectedSlot by mutableStateOf<Int?>(null)
    var selectedCell by mutableStateOf<Int?>(null)
    var params by mutableStateOf<List<Param>>(emptyList())
    var busy by mutableStateOf(false)
    var error by mutableStateOf<String?>(null)
    var info by mutableStateOf<JsonObject?>(null)
    var latency by mutableStateOf<JsonObject?>(null)
    var firmwareBusy by mutableStateOf(false)
    var firmwareResult by mutableStateOf<JsonObject?>(null)
    var firmwareError by mutableStateOf<String?>(null)

    private var loadedFor = -1
    private var dragging = false

    val connected get() = status?.phase == "connected"

    fun start() {
        scope.launch(Dispatchers.IO) {
            while (isActive) {
                try {
                    refresh()
                } catch (e: Exception) {
                    withContext(Dispatchers.Main) { error = e.message }
                }
                delay(700)
            }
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
        if (slot == null) {
            params = emptyList()
        } else {
            scope.launch(Dispatchers.IO) { loadParams(slot) }
        }
    }

    private suspend fun loadParams(slot: Int) {
        try {
            val list = session.block(slot)
            withContext(Dispatchers.Main) { params = list }
        } catch (e: Exception) {
            withContext(Dispatchers.Main) { params = emptyList() }
        }
    }

    fun setParam(k: Int, value: Float) {
        val list = params.map { if (it.k == k) it.copy(value = value) else it }
        params = list
        val slot = selectedSlot ?: return
        scope.launch(Dispatchers.IO) {
            try {
                session.edit(0, slot, k, 0, value, null)
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { error = e.message }
            }
        }
    }

    fun drag(on: Boolean) { dragging = on }

    private fun firstFreeCell(): Int {
        val used = rig?.blocks?.map { it.cell }?.toSet() ?: emptySet()
        return (0 until 12).firstOrNull { it !in used } ?: -1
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

    fun setRow3(on: Boolean) {
        scope.launch(Dispatchers.IO) {
            try {
                val r = session.setRow3(on)
                if (r.result < 0) throw PedalError(if (on) "O pedal não conseguiu ligar a terceira linha agora" else "A terceira linha ainda está em uso")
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
                if (r.result < 0) throw PedalError("O pedal recusou essa ligação (um laço, talvez)")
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

    fun updateFirmware(path: String) {
        firmwareBusy = true
        firmwareError = null
        firmwareResult = null
        scope.launch(Dispatchers.IO) {
            try {
                val r = session.updateFirmware(path)
                withContext(Dispatchers.Main) { firmwareResult = r; firmwareBusy = false }
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { firmwareError = e.message; firmwareBusy = false }
            }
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
