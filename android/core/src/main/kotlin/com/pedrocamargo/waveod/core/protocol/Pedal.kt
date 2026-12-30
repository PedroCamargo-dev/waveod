
package com.pedrocamargo.waveod.core.protocol

import com.pedrocamargo.waveod.core.transport.Sysex
import com.pedrocamargo.waveod.core.transport.TimeoutException
import com.pedrocamargo.waveod.core.transport.Transport
import com.pedrocamargo.waveod.core.transport.transact
import java.nio.charset.StandardCharsets
import java.io.ByteArrayOutputStream
import java.nio.ByteBuffer
import java.nio.ByteOrder
import kotlinx.serialization.json.JsonArray
import kotlinx.serialization.json.JsonElement
import kotlinx.serialization.json.JsonNull
import kotlinx.serialization.json.JsonObject
import kotlinx.serialization.json.JsonPrimitive
import kotlinx.serialization.json.buildJsonObject
import kotlinx.serialization.json.float
import kotlinx.serialization.json.int
import kotlinx.serialization.json.jsonObject
import kotlinx.serialization.json.jsonPrimitive

data class LibraryInfo(val offset: Long, val capacity: Long, val total: Long, val crc: Long)

/** The pedal over an abstract transport (studio/waveod_studio/protocol.py). */
class Pedal(val transport: Transport, val timeoutMs: Long = 4000) {
    fun request(
        cmd: Int,
        payload: ByteArray = ByteArray(0),
        timeoutMs: Long = this.timeoutMs,
        retries: Int = 0,
    ): ByteArray {
        var attempt = 0
        while (true) {
            try {
                return transact(transport, cmd, payload, Sysex.FLAG_REQ, cmd, timeoutMs)!!
            } catch (_: TimeoutException) {
                if (attempt++ >= retries) {
                    throw NotWaveod("the pedal did not answer (0x%08x): does it run the waveod firmware?"
                        .format(cmd))
                }
            }
        }
    }

    fun info(): PedalInfo {
        val r = request(Commands.INFO, retries = 1)
        if (r.size < 52 || r[0] != 'W'.code.toByte() || r[1] != 'V'.code.toByte() ||
            r[2] != 'O'.code.toByte() || r[3] != 'D'.code.toByte()) {
            throw NotWaveod("unexpected answer to the information request")
        }
        val b = ByteBuffer.wrap(r).order(ByteOrder.LITTLE_ENDIAN)
        val protocol = b.getShort(4).toInt() and 0xFFFF
        val presets = b.getShort(6).toInt() and 0xFFFF
        val active = b.getShort(8).toInt() and 0xFFFF
        val dirty = b.get(10).toInt() != 0
        val sectors = b.getInt(12).toLong() and 0xFFFF_FFFFL
        val used = b.getInt(16).toLong() and 0xFFFF_FFFFL
        val free = b.getInt(20).toLong() and 0xFFFF_FFFFL
        val live = b.getInt(24).toLong() and 0xFFFF_FFFFL
        val version = String(r.copyOfRange(28, 52), StandardCharsets.ISO_8859_1).substringBefore('\u0000')
        return PedalInfo(protocol, presets, active, dirty, StoreInfo(sectors, used, free, live), version)
    }


    private val itemKinds = listOf("library", "builtin", "module", "missing", "routing")

    fun rig(): Rig {
        val r = Reader(request(Commands.RIG))
        val gen = r.u32(); val loads = r.u32(); val index = r.u16(); val dirty = r.u8() != 0
        val volume = r.u8(); val tempo = r.u16()
        val route = Route(r.u8(), r.u8(), r.u8(), List(6) { r.u8() })
        val active = r.u8(); val editing = r.u8() != 0
        val name = r.text()
        val scene = Scene(active, editing, List(4) { r.text() })
        val order = List(r.u8()) { r.i8() }
        val blocks = List(r.u8()) {
            val slot = r.u8(); val on = r.u8() != 0; val menu = r.i8(); val idx = r.i16()
            val id = r.u32(); val cell = r.i8(); val kind = r.u8()
            RigBlock(slot, on, menu, idx, id, cell, itemKinds.getOrElse(kind) { "?" },
                r.u8(), r.text(), r.text())
        }
        var bpm = 0
        var globalTempo = 0
        var lanes: Lanes? = null
        var scenes: RigScenes? = null
        while (r.left() > 0) {
            when (r.u8()) {
                1 -> lanes = Lanes(
                    rows = r.u8(), holds = r.u8() != 0, cols = r.u8(),
                    row = List(3) {
                        val inEnd = LaneIn(r.u8(), r.u8(), r.u8(), r.u8())
                        val outEnd = LaneOut(r.u8(), r.u8(), r.u8(), r.u8(), r.u8())
                        val src = r.u8(); val srow = r.u8(); val scol = r.u8()
                        val dst = r.u8(); val drow = r.u8(); val dcol = r.u8()
                        val flags = r.u8()
                        LaneRow(inEnd, outEnd, src, srow, scol, dst, drow, dcol,
                            LaneLive(flags and 1 != 0, flags and 2 != 0, flags and 4 != 0))
                    },
                    joint3 = List(6) { r.u8() },
                    cells = List(36) { r.i8() },
                )
                2 -> {
                    bpm = r.u16()
                    globalTempo = r.u16()
                }
                3 -> {
                    val on = List(4) { r.u16() }
                    val n = r.u8()
                    val params = List(n) {
                        SceneParam(r.u8(), r.u8(), List(4) { r.f32() })
                    }
                    scenes = RigScenes(on, params)
                }
                else -> break
            }
        }
        return Rig(gen, loads, index, dirty, volume, tempo, route, scene, name, order, blocks, bpm, globalTempo,
            lanes, scenes)
    }

    fun block(slot: Int): List<Param> {
        val payload = ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putInt(slot).array()
        val r = Reader(request(Commands.BLOCK, payload))
        val got = r.u32(); val err = r.i32()
        if (got != slot.toLong() || err != 0) throw PedalError("block $slot is not in the chain")
        return List(r.u8()) { k -> readParam(r, k) }
    }

    private fun readParam(r: Reader, k: Int): Param {
        val knob = r.u8(); val flags = r.u8()
        return Param(k, knob, flags and 1 != 0, flags and 4 != 0,
            r.f32(), r.f32(), r.f32(), r.f32(), r.f32(), r.text(), r.text(),
            List(r.u8()) { r.text() })
    }

    fun edit(op: Int, a: Int = 0, b: Int = 0, c: Int = 0, value: Float = 0f, text: String? = null): EditResult {
        var payload = ByteBuffer.allocate(20).order(ByteOrder.LITTLE_ENDIAN)
            .putInt(op).putInt(a).putInt(b).putInt(c).putFloat(value).array()
        if (text != null) {
            val bytes = text.toByteArray(StandardCharsets.UTF_8)
            val t = bytes.copyOf(minOf(255, bytes.size))
            payload += byteArrayOf(t.size.toByte()) + t
        }
        val r = Reader(request(Commands.EDIT, payload))
        r.u32()
        val result = r.i32()
        val gen = r.u32()
        val param = if (op == Commands.EDIT_PARAM && result == 0 && r.left() > 0) readParam(r, b) else null
        return EditResult(result, gen, param)
    }

    // ------------------------------------------------------------------ protocol 18: the routing's lanes
    fun setMode(mode: Int): EditResult = edit(Commands.EDIT_MODE, mode)

    fun setRow3(on: Boolean): EditResult = edit(Commands.EDIT_ROW3, if (on) 1 else 0)

    fun setRowEnd(row: Int, out: Boolean, kind: Int, at: Int = 0, col: Int = 0): EditResult =
        edit(if (out) Commands.EDIT_ROW_OUT else Commands.EDIT_ROW_IN, row, kind, at or (col shl 8))

    fun setJoint(k: Int, value: Int): EditResult = edit(Commands.EDIT_JOINT, k, value)

    fun load(index: Int) {
        val payload = ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putInt(index).array()
        request(Commands.LOAD, payload)
    }

    fun catalog(menu: Int): List<CatalogItem> {
        val items = mutableListOf<CatalogItem>()
        var first = 0
        while (true) {
            val payload = ByteBuffer.allocate(8).order(ByteOrder.LITTLE_ENDIAN)
                .putInt(menu).putInt(first).array()
            val r = Reader(request(Commands.CATALOG, payload))
            r.u32(); val count = r.u32(); r.u32()
            val n = r.u8()
            repeat(n) {
                val index = r.u16(); val id = r.u32(); val kind = r.u8()
                items += CatalogItem(index, id, itemKinds.getOrElse(kind) { "?" }, r.text(), r.text())
            }
            if (n == 0 || items.isEmpty() || items.last().index + 1 >= count) return items
            first = items.last().index + 1
        }
    }



    // ------------------------------------------------------------------ MEUS RITMOS (protocol 7)
    private val drumBank = 0xFFFF_FFFFL

    fun drums(): JsonObject {
        val r = request(Commands.DRUMS)
        val b = ByteBuffer.wrap(r).order(ByteOrder.LITTLE_ENDIAN)
        val places = b.get(0).toInt() and 0xFF
        val sounds = b.get(1).toInt() and 0xFF
        val maxEvents = b.getShort(2).toInt() and 0xFFFF
        val selected = b.get(4).toInt() and 0xFF
        val playing = b.get(5).toInt() != 0
        val slots = (0 until places).map { i ->
            val base = 8 + 22 * i
            val used = b.get(base).toInt() and 0xFF
            if (used == 0) JsonNull else {
                val flags = b.get(base + 1).toInt() and 0xFF
                val bpm = b.getShort(base + 2).toInt() and 0xFFFF
                val count = b.getShort(base + 4).toInt() and 0xFFFF
                val name = r.copyOfRange(base + 6, base + 22).toString(Charsets.ISO_8859_1).substringBefore('\u0000')
                buildJsonObject {
                    put("place", JsonPrimitive(i)); put("once", JsonPrimitive(flags and DrumCodec.ONCE != 0))
                    put("bpm", JsonPrimitive(bpm)); put("events", JsonPrimitive(count)); put("name", JsonPrimitive(name))
                }
            }
        }
        return buildJsonObject {
            put("places", JsonPrimitive(places)); put("sounds", JsonPrimitive(sounds))
            put("max_events", JsonPrimitive(maxEvents))
            put("playing_place", if (selected == 0xFF) JsonNull else JsonPrimitive(selected))
            put("playing", JsonPrimitive(playing))
            put("slots", JsonArray(slots))
        }
    }

    fun drumGet(place: Int): ByteArray {
        val payload = ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putInt(place).array()
        val r = request(Commands.DRUM_GET, payload)
        val b = ByteBuffer.wrap(r).order(ByteOrder.LITTLE_ENDIAN)
        val got = b.getInt(0)
        val n = b.getInt(4)
        if (got != place) throw PedalError("drum pattern ${place + 1} was not returned")
        return r.copyOfRange(8, 8 + n)
    }

    fun drumPut(place: Int, rec: ByteArray) {
        val payload = ByteBuffer.allocate(8 + rec.size).order(ByteOrder.LITTLE_ENDIAN)
            .putInt(place).putInt(rec.size).put(rec).array()
        val r = request(Commands.DRUM_PUT, payload, timeoutMs = 8000)
        val b = ByteBuffer.wrap(r).order(ByteOrder.LITTLE_ENDIAN)
        b.getInt(0)
        val err = b.getInt(4)
        if (err != 0) throw PedalError("drum pattern ${place + 1} not written (error $err)")
    }

    fun drumPlay(place: Int?, on: Boolean): JsonObject {
        val payload = ByteBuffer.allocate(8).order(ByteOrder.LITTLE_ENDIAN)
            .putInt(if (place == null) drumBank.toInt() else place).putInt(if (on) 1 else 0).array()
        val r = request(Commands.DRUM_PLAY, payload)
        val err = ByteBuffer.wrap(r).order(ByteOrder.LITTLE_ENDIAN).getInt(0)
        if (err != 0) throw PedalError("drum pattern ${(place ?: 0) + 1} is empty")
        return drums()
    }

    fun drumPattern(place: Int): JsonObject {
        val rec = DrumCodec.parse(drumGet(place)) ?: throw PedalError("drum pattern ${place + 1} is not readable")
        val roll = DrumCodec.roll(rec.events)
        return buildJsonObject {
            put("name", JsonPrimitive(rec.name)); put("once", JsonPrimitive(rec.once))
            put("bpm", JsonPrimitive(rec.bpm)); put("events", JsonPrimitive(rec.events.size))
            put("hits", JsonArray(roll.hits.map { h -> JsonArray(h.map { JsonPrimitive(it) }) }))
            put("length", JsonPrimitive(roll.length))
        }
    }

    fun drumRename(place: Int, name: String): JsonObject {
        drumPut(place, DrumCodec.renamed(drumGet(place), name))
        return drums()
    }

    fun drumEmpty(place: Int): JsonObject {
        drumPut(place, ByteArray(0))
        return drums()
    }


    // ------------------------------------------------------------------ favorites (protocol 17)
    fun favorites(): JsonArray {
        val out = mutableListOf<JsonElement>()
        var first = 0L
        while (true) {
            val r = request(Commands.FAVORITES, ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN)
                .putInt(first.toInt()).array(), retries = 1)
            val rd = Reader(r)
            rd.u32()
            rd.u32()
            val n = rd.u8()
            repeat(n) {
                val key = rd.u8()
                val flags = rd.u8()
                val menu = rd.i8()
                val index = rd.i16()
                val id = rd.u32()
                val missing = rd.u8() != 0
                out += buildJsonObject {
                    put("key", JsonPrimitive(key)); put("name", JsonPrimitive(rd.text()))
                    put("default", JsonPrimitive(flags and 1 != 0)); put("menu", JsonPrimitive(menu))
                    put("index", JsonPrimitive(index)); put("id", JsonPrimitive(id))
                    put("missing", JsonPrimitive(missing))
                }
            }
            if (n == 0) break
            first += n
        }
        return JsonArray(out)
    }

    fun favoriteGet(key: Int): ByteArray {
        val r = request(Commands.FAV_GET, ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putInt(key).array(), retries = 1)
        val b = ByteBuffer.wrap(r).order(ByteOrder.LITTLE_ENDIAN)
        val n = b.getInt(4)
        return r.copyOfRange(8, 8 + n)
    }

    fun favoritePut(key: Long, rec: ByteArray): Long {
        val payload = ByteBuffer.allocate(8 + rec.size).order(ByteOrder.LITTLE_ENDIAN)
            .putInt(key.toInt()).putInt(rec.size).put(rec).array()
        val r = request(Commands.FAV_PUT, payload, timeoutMs = 8000)
        val b = ByteBuffer.wrap(r).order(ByteOrder.LITTLE_ENDIAN)
        val got = b.getInt(0).toLong() and 0xFFFF_FFFFL
        val err = b.getInt(4)
        if (err != 0) throw PedalError(
            if (err == -2 && key == FavoriteCodec.FAV_NEW) "py.fav_full" else "py.fav_put_failed"
        )
        return got
    }

    fun favoriteOf(slot: Int, name: String): ByteArray {
        val bytes = name.toByteArray(Charsets.UTF_8).copyOf(minOf(16, name.toByteArray(Charsets.UTF_8).size))
        val payload = ByteBuffer.allocate(5 + bytes.size).order(ByteOrder.LITTLE_ENDIAN)
            .putInt(slot).put(bytes.size.toByte()).put(bytes).array()
        val r = request(Commands.FAV_OF, payload, retries = 1)
        val b = ByteBuffer.wrap(r).order(ByteOrder.LITTLE_ENDIAN)
        val err = b.getInt(4)
        val n = b.getInt(8)
        if (err != 0) throw PedalError("py.fav_of_failed")
        return r.copyOfRange(12, 12 + n)
    }

    fun favoriteApply(key: Long, slot: Int = -1, cell: Int = -1): Int {
        val payload = ByteBuffer.allocate(12).order(ByteOrder.LITTLE_ENDIAN)
            .putInt(key.toInt()).putInt(slot).putInt(cell).array()
        val r = request(Commands.FAV_APPLY, payload)
        val b = ByteBuffer.wrap(r).order(ByteOrder.LITTLE_ENDIAN)
        val res = b.getInt(4)
        if (res == -2) throw PedalError("py.fav_missing_model")
        if (res < 0) throw PedalError("py.fav_apply_failed")
        return res
    }

    // ------------------------------------------------------------------ the GLOBAL screen's settings (protocol 9)
    private val settingIds = mapOf(
        "input_mode" to 1, "input_level" to 2, "aux" to 3, "cabs" to 4, "usb_mode" to 5, "usb_rec" to 6,
        "usb_mon" to 7, "usb_wet" to 8, "usb_aux" to 9, "midi_source" to 10, "midi_trs" to 11,
        "midi_usb" to 12, "clock_source" to 13, "clock_out" to 14, "eq_on" to 15, "tempo" to 16,
        "exp2_jack" to 17, "ext1" to 18, "ext2" to 19, "exp1_min" to 20, "exp1_max" to 21,
        "exp2_min" to 22, "exp2_max" to 23, "bank_select" to 24, "standby" to 25, "auto_cab" to 26,
        "a4" to 32, "tuner_mute" to 33, "tuner_strobe" to 34,
        "brightness" to 35, "cursor" to 36, "cab_original" to 37, "spill" to 38, "scene_manual" to 39,
        "language" to 40, "cpu_clock" to 41, "scene_view" to 42,
        "master_out" to 44, "eq_profile" to 45, "eq_outs" to 46, "boot_anim_off" to 47,
        "cpu_temp" to 48, "cpu_temp_max" to 49, "cpu_temp_min" to 50, "stomp_view" to 51,
        "vol_return" to 97, "vol_out_l" to 99, "vol_out_r" to 100, "vol_send" to 101,
    )
    private val settingNames = settingIds.entries.associate { it.value to it.key }
    private val settingFloats = setOf(48, 49, 50)
    private val settingEq = 64
    private val settingEqCount = 31

    private fun settingJson(value: JsonElement, lo: Float, hi: Float, step: Float, ro: Boolean): JsonObject =
        buildJsonObject {
            put("value", value)
            put("min", JsonPrimitive(lo.toDouble()))
            put("max", JsonPrimitive(hi.toDouble()))
            put("step", JsonPrimitive(step.toDouble()))
            put("ro", JsonPrimitive(ro))
        }

    private fun parseSettings(r: ByteArray): JsonObject {
        val b = ByteBuffer.wrap(r).order(ByteOrder.LITTLE_ENDIAN)
        val count = b.get(0).toInt() and 0xFF
        val out = linkedMapOf<String, JsonElement>()
        val eq = MutableList<JsonElement?>(31) { null }
        repeat(count) { k ->
            val base = 4 + 20 * k
            val sid = b.get(base).toInt() and 0xFF
            val flags = b.get(base + 1).toInt() and 0xFF
            val v = b.getFloat(base + 4)
            val lo = b.getFloat(base + 8)
            val hi = b.getFloat(base + 12)
            val step = b.getFloat(base + 16)
            val isEq = sid >= settingEq && sid < settingEq + settingEqCount
            val value: JsonElement = when {
                sid in settingFloats -> if (v.isNaN()) JsonNull else JsonPrimitive(Math.round(v * 10.0) / 10.0)
                isEq -> JsonPrimitive(v.toDouble())
                else -> JsonPrimitive(Math.round(v))
            }
            val d = settingJson(value, lo, hi, step, flags and 1 != 0)
            if (isEq) {
                eq[sid - settingEq] = d
            } else {
                settingNames[sid]?.let { out[it] = d }
            }
        }
        out["eq"] = JsonArray(eq.map { it ?: JsonNull })
        return JsonObject(out)
    }

    fun settings(): JsonObject = parseSettings(request(Commands.SETTINGS))

    fun setSettings(changes: JsonObject): JsonObject {
        val pairs = mutableListOf<Pair<Int, Float>>()
        for ((name, el) in changes) {
            if (name == "eq") {
                for ((k, v) in el.jsonObject) pairs += (settingEq + k.toInt()) to v.jsonPrimitive.float
            } else {
                val id = settingIds[name]
                    ?: throw PedalError("unknown setting: $name")
                pairs += id to el.jsonPrimitive.float
            }
        }
        val bb = ByteBuffer.allocate(4 + 8 * pairs.size).order(ByteOrder.LITTLE_ENDIAN).putInt(pairs.size)
        pairs.forEach { bb.putInt(it.first).putFloat(it.second) }
        val r = request(Commands.SETTINGS_PUT, bb.array(), timeoutMs = 8000)
        val b = ByteBuffer.wrap(r).order(ByteOrder.LITTLE_ENDIAN)
        val err = b.getInt(0)
        val bad = b.getInt(4).toLong() and 0xFFFF_FFFFL
        val out = parseSettings(r.copyOfRange(8, r.size))
        if (err != 0) {
            val what = if (bad >= settingEq) "EQ ${bad - settingEq}" else settingNames[bad.toInt()] ?: bad.toString()
            throw PedalError("the pedal refused $what (error $err)")
        }
        return out
    }


    // ------------------------------------------------------------------ the global EQ's profiles (protocol 25)
    /** the profiles: {playing, profiles: [{on, name}]}; op 1 renames `profile`, op 2 copies the EQ playing into it */
    fun eqProfiles(op: Int = 0, profile: Int = 0, name: String? = null): JsonObject {
        val out = ByteArrayOutputStream()
        out.write(ByteBuffer.allocate(8).order(ByteOrder.LITTLE_ENDIAN).putInt(op).putInt(profile).array())
        if (name != null) {
            var bytes = name.toByteArray(StandardCharsets.UTF_8)
            if (bytes.size > 12) {                       // EQ_PROFILE_NAME, no UTF-8 character cut
                var n = 12
                while (n > 0 && (bytes[n].toInt() and 0xC0) == 0x80) n--
                bytes = bytes.copyOfRange(0, n)
            }
            out.write(bytes.size)
            out.write(bytes)
        }
        val r = request(Commands.EQ_PROFILES, out.toByteArray(), timeoutMs = 8000)
        if (r.size < 6) throw PedalError("the pedal did not answer the EQ profiles")
        val b = ByteBuffer.wrap(r).order(ByteOrder.LITTLE_ENDIAN)
        val err = b.getInt(0)
        if (err != 0) {
            val what = when (err) {
                -10 -> "unknown EQ parameter"
                -11 -> "the flash refused the EQ profile"
                -12 -> "an EQ parameter is out of range"
                else -> "error $err"
            }
            throw PedalError("the pedal refused the EQ profile ($what)")
        }
        val playing = r[4].toInt() and 0xFF
        val count = r[5].toInt() and 0xFF
        var at = 6
        val profiles = mutableListOf<JsonObject>()
        repeat(count) {
            if (at + 2 <= r.size) {
                val on = r[at].toInt() != 0
                val n = r[at + 1].toInt() and 0xFF
                if (at + 2 + n <= r.size) {
                    val nm = String(r, at + 2, n, StandardCharsets.UTF_8)
                    profiles += buildJsonObject { put("on", JsonPrimitive(on)); put("name", JsonPrimitive(nm)) }
                    at += 2 + n
                }
            }
        }
        return buildJsonObject {
            put("playing", JsonPrimitive(playing))
            put("profiles", JsonArray(profiles))
        }
    }

    // ------------------------------------------------------------------ the status bar's meters (protocol 21)
    /** IN / OUT peaks, DPS load, temperature, clock, pools, modulated parameters and the PRESET meter */
    fun meters(timeoutMs: Long = 500): JsonObject {
        val r = request(Commands.METERS, timeoutMs = timeoutMs)
        if (r.size < 24) throw PedalError("the pedal's answer to the meters is short")
        val b = ByteBuffer.wrap(r).order(ByteOrder.LITTLE_ENDIAN)
        val inPeak = b.getFloat(0); val outPeak = b.getFloat(4)
        val worstMs = b.getFloat(8); val periodMs = b.getFloat(12)
        val temp = b.getFloat(16); val mhz = b.getFloat(20)
        var pools: JsonElement = JsonNull
        if (r.size >= 24 + 4 * 8) {
            pools = JsonArray((0 until 4).map { i ->
                val base = 24 + 8 * i
                buildJsonObject {
                    put("used", JsonPrimitive(b.getInt(base).toLong() and 0xFFFF_FFFFL))
                    put("size", JsonPrimitive(b.getInt(base + 4).toLong() and 0xFFFF_FFFFL))
                }
            })
        }
        var at = 24 + 4 * 8
        var mods: JsonElement = JsonNull
        var preset: JsonElement = JsonNull
        if (r.size > at) {
            val n = r[at].toInt() and 0xFF
            at++
            val list = mutableListOf<JsonObject>()
            repeat(n) {
                if (at + 15 <= r.size) {
                    val mod = r[at].toInt() and 0xFF; val slot = r[at + 1].toInt() and 0xFF
                    val knob = r[at + 2].toInt() and 0xFF
                    val value = b.getFloat(at + 3); val off = b.getFloat(at + 7); val on = b.getFloat(at + 11)
                    list += buildJsonObject {
                        put("mod", JsonPrimitive(mod)); put("slot", JsonPrimitive(slot))
                        put("knob", JsonPrimitive(knob))
                        put("value", JsonPrimitive(value.toDouble()))
                        put("off", JsonPrimitive(off.toDouble()))
                        put("on", JsonPrimitive(on.toDouble()))
                    }
                    at += 15
                }
            }
            mods = JsonArray(list)
            if (at + 4 <= r.size) {                     // then the PRESET meter
                val p = b.getFloat(at)
                preset = if (p.isNaN()) JsonNull else JsonPrimitive(p.toDouble())
            }
        }
        return buildJsonObject {
            put("in_peak", JsonPrimitive(inPeak.toDouble()))
            put("out_peak", JsonPrimitive(outPeak.toDouble()))
            put("preset_rms", preset)
            put("worst_ms", JsonPrimitive(worstMs.toDouble()))
            put("period_ms", JsonPrimitive(periodMs.toDouble()))
            put("temp_c", if (temp.isNaN()) JsonNull else JsonPrimitive(Math.round(temp * 10.0) / 10.0))
            put("core_mhz", JsonPrimitive(Math.round(mhz).toLong()))
            put("pools", pools)
            put("mods", mods)
        }
    }

    // ------------------------------------------------------------------ stored presets
    fun get(index: Int): Pair<Int, ByteArray> {
        val payload = ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putInt(index).array()
        val r = request(Commands.GET, payload)
        val b = ByteBuffer.wrap(r).order(ByteOrder.LITTLE_ENDIAN)
        val idx = b.getInt(0)
        val origin = b.getInt(4)
        val n = b.getInt(8)
        if (idx != index || origin < 0) throw PedalError("the pedal did not return preset $index")
        return origin to r.copyOfRange(12, 12 + n)
    }

    fun put(index: Int, data: ByteArray) {
        val payload = ByteBuffer.allocate(8 + data.size).order(ByteOrder.LITTLE_ENDIAN)
            .putInt(index).putInt(data.size).put(data).array()
        val r = request(Commands.PUT, payload, timeoutMs = 8000)
        val b = ByteBuffer.wrap(r).order(ByteOrder.LITTLE_ENDIAN)
        val err = b.getInt(4)
        if (err != 0) throw PedalError("preset $index not written (error $err)")
    }

    private fun pair(cmd: Int, a: Int, b: Int): ByteArray {
        val payload = ByteBuffer.allocate(8).order(ByteOrder.LITTLE_ENDIAN).putInt(a).putInt(b).array()
        val r = request(cmd, payload, timeoutMs = 8000)
        val err = ByteBuffer.wrap(r).order(ByteOrder.LITTLE_ENDIAN).getInt(8)
        if (err != 0) throw PedalError("the pedal refused the change (error $err)")
        return r
    }

    fun move(src: Int, dst: Int) { pair(Commands.MOVE, src, dst) }
    fun copy(src: Int, dst: Int) { pair(Commands.COPY, src, dst) }

    fun presetView(index: Int): JsonObject {
        val (origin, data) = get(index)
        return PresetCodec.decode(data).view(index, origin)
    }

    fun rename(index: Int, name: String): String {
        val (_, data) = get(index)
        val p = PresetCodec.decode(data)
        p.name = name.trim().take(PresetCodec.NAME_LEN).trimEnd()
        put(index, p.encode())
        return p.name
    }


    // ------------------------------------------------------------------ waveod's effect library (protocol 5)
    private val flashChunk = 0x2000
    private val libSector = 0x1000

    fun libraryInfo(): LibraryInfo {
        val b = ByteBuffer.wrap(request(Commands.LIB_INFO)).order(ByteOrder.LITTLE_ENDIAN)
        return LibraryInfo(
            offset = b.getInt(0).toLong() and 0xFFFF_FFFFL,
            capacity = b.getInt(4).toLong() and 0xFFFF_FFFFL,
            total = b.getInt(8).toLong() and 0xFFFF_FFFFL,
            crc = b.getInt(12).toLong() and 0xFFFF_FFFFL,
        )
    }

    fun readFlash(off: Int, n: Int): ByteArray {
        repeat(4) { attempt ->
            try {
                val r = request(Commands.FLASH, ByteBuffer.allocate(8).order(ByteOrder.LITTLE_ENDIAN)
                    .putInt(off).putInt(n).array())
                val b = ByteBuffer.wrap(r).order(ByteOrder.LITTLE_ENDIAN)
                if (b.getInt(0) == off && b.getInt(4) == n && r.size == 8 + n) return r.copyOfRange(8, 8 + n)
            } catch (e: NotWaveod) {
                if (attempt == 3) throw e
                Thread.sleep(200)
            }
        }
        throw PedalError("flash read at ${off.toString(16)} failed")
    }

    fun dump(start: Int, length: Int): ByteArray {
        val out = ByteArrayOutputStream()
        var off = start
        while (off < start + length) {
            val n = minOf(flashChunk, start + length - off)
            out.write(readFlash(off, n))
            off += n
        }
        return out.toByteArray()
    }

    fun library(): Wvlib.Library {
        val info = libraryInfo()
        return if (info.total == 0L) Wvlib.Library()
        else Wvlib.parse(dump(info.offset.toInt(), info.total.toInt()))
    }

    fun libraryJson(lib: Wvlib.Library = library(), capacity: Long = libraryInfo().capacity): JsonObject =
        buildJsonObject {
            put("capacity", JsonPrimitive(capacity))
            put("used", JsonPrimitive(if (lib.size == 0) 0 else lib.pack().size))
            put("modules", JsonArray(lib.map { moduleJson(it) }))
        }

    fun moduleJson(m: Wvlib.Module): JsonObject = buildJsonObject {
        put("id", JsonPrimitive(m.id))
        put("hex", JsonPrimitive("%08X".format(m.id)))
        put("menu", JsonPrimitive(m.menu)); put("name", JsonPrimitive(m.name ?: ""))
        put("category", JsonPrimitive(m.category)); put("flags", JsonPrimitive(m.flags))
        put("state", JsonPrimitive(m.state)); put("buffer", JsonPrimitive(m.buffer))
        put("size", JsonPrimitive(m.elf.size))
        put("params", JsonArray(m.params.map { p ->
            buildJsonObject {
                put("name", JsonPrimitive(p.name ?: "")); put("min", JsonPrimitive(p.min)); put("max", JsonPrimitive(p.max))
                put("step", JsonPrimitive(p.step)); put("default", JsonPrimitive(p.default))
                put("unit", JsonPrimitive(p.unit ?: "")); put("options", JsonArray((p.options ?: emptyList()).map { JsonPrimitive(it) }))
                put("knob", JsonPrimitive(p.knob)); put("sync", JsonPrimitive(p.sync != 0))
            }
        }))
    }

    fun installModules(elfs: List<ByteArray>): JsonObject {
        val info = libraryInfo()
        val lib = library()
        for (elf in elfs) lib.add(elf)
        writeLibrary(lib.pack())
        return libraryJson(lib, info.capacity)
    }

    fun removeModules(ids: List<Long>): JsonObject {
        val info = libraryInfo()
        val lib = library()
        for (id in ids) lib.remove(id)
        writeLibrary(lib.pack())
        return libraryJson(lib, info.capacity)
    }

    fun writeLibrary(img: ByteArray) {
        val cap = libraryInfo().capacity
        if (img.size > cap) throw PedalError("the library (${img.size / 1024} KB) does not fit in the pedal (${cap / 1024} KB)")
        var off = 0
        while (off < img.size) {
            val chunk = img.copyOfRange(off, minOf(off + libSector, img.size))
            val payload = ByteBuffer.allocate(8 + chunk.size).order(ByteOrder.LITTLE_ENDIAN)
                .putInt(off).putInt(chunk.size).put(chunk).array()
            val r = request(Commands.LIB_WRITE, payload, timeoutMs = 10_000)
            val b = ByteBuffer.wrap(r).order(ByteOrder.LITTLE_ENDIAN)
            if (b.getInt(0) != off || b.getInt(4) != 0)
                throw PedalError("library not written at ${off.toString(16)}")
            off += libSector
        }
        val r = request(Commands.LIB_COMMIT, ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putInt(img.size).array(),
            timeoutMs = 20_000)
        val err = ByteBuffer.wrap(r).order(ByteOrder.LITTLE_ENDIAN).getInt(0)
        if (err != 0) throw PedalError("library written but it does not check out (error $err)")
    }


    // ------------------------------------------------------------------ Clone slots and user IRs
    private val cloneKinds = listOf("py.empty", "py.clone_original", "py.clone_nam", "py.clone_nam48", "py.clone_broken", "py.clone_long")

    fun clones(): JsonArray {
        val r = request(Commands.CLONES)
        val b = ByteBuffer.wrap(r).order(ByteOrder.LITTLE_ENDIAN)
        val out = mutableListOf<JsonElement>()
        for (i in 0 until minOf(r.size / 40, Commands.CLONE_SLOTS)) {
            val base = 40 * i
            val kind = b.get(base).toInt() and 0xFF
            val named = b.get(base + 1).toInt() != 0
            val rate = b.getFloat(base + 4)
            val loud = b.getFloat(base + 8)
            val crc = b.getInt(base + 12).toLong() and 0xFFFF_FFFFL
            val flags = b.getInt(base + 16).toLong() and 0xFFFF_FFFFL
            val name = r.copyOfRange(base + 20, base + 40).toString(Charsets.ISO_8859_1).substringBefore('\u0000')
            out += buildJsonObject {
                put("slot", JsonPrimitive(i)); put("kind", JsonPrimitive(kind))
                put("named", JsonPrimitive(named)); put("name", JsonPrimitive(name))
                if (kind in 2..4) {
                    put("sample_rate", JsonPrimitive(rate)); put("loudness", JsonPrimitive(loud))
                    put("crc", JsonPrimitive(crc)); put("flags", JsonPrimitive(flags))
                }
            }
        }
        return JsonArray(out)
    }

    fun writeClone(slot: Int, name: String, data: ByteArray) {
        if (slot !in 0 until Commands.CLONE_SLOTS) throw PedalError("invalid Clone slot: $slot")
        val nm = name.toByteArray(Charsets.ISO_8859_1).copyOf(20)
        val payload = ByteBuffer.allocate(12 + 20 + data.size).order(ByteOrder.LITTLE_ENDIAN)
            .putInt(slot).putInt(0).putInt(data.fold(0) { a, b -> a + (b.toInt() and 0xFF) })
            .put(nm).put(data).array()
        val r = transact(transport, Commands.CLONE_DATA, payload, Sysex.FLAG_DATA, Commands.CLONE_ACK, 10000)
            ?: throw PedalError("Clone slot ${slot + 1} was not written")
        val b = ByteBuffer.wrap(r).order(ByteOrder.LITTLE_ENDIAN)
        val got = b.getInt(0); val ok = b.getInt(4)
        if (got != slot || ok == 0) throw PedalError("Clone slot ${slot + 1} was not written")
    }

    fun userIrs(): List<IrCodec.Slot?> =
        IrCodec.userSlots { off, n -> dump(IrCodec.FS_BASE + off, n) }

    fun irNames(): List<String> {
        val r = request(Commands.IR_NAMES)
        return (0 until Commands.IR_SLOTS).map { i ->
            r.copyOfRange(160 + 17 * i, 160 + 17 * (i + 1)).toString(Charsets.ISO_8859_1)
                .substringBefore('\u0000').substringBefore('\u00ff')
        }
    }

    fun writeIr(slot: Int, name: String, data: ByteArray) {
        if (slot !in 0 until Commands.IR_SLOTS) throw PedalError("invalid IR slot: $slot")
        if (data.size != 4096) throw PedalError("the IR has ${data.size} bytes (it must have 4096)")
        val nm = name.toByteArray(Charsets.ISO_8859_1).copyOf(20)
        val payload = ByteBuffer.allocate(12 + 20 + data.size).order(ByteOrder.LITTLE_ENDIAN)
            .putInt(slot).putInt(0).putInt(data.fold(0) { a, b -> a + (b.toInt() and 0xFF) })
            .put(nm).put(data).array()
        val r = transact(transport, Commands.IR_DATA, payload, Sysex.FLAG_DATA, Commands.IR_ACK, 10000)
            ?: throw PedalError("IR slot ${slot + 1} was not written")
        val b = ByteBuffer.wrap(r).order(ByteOrder.LITTLE_ENDIAN)
        if (b.getInt(0) != slot || b.getInt(4) == 0) throw PedalError("IR slot ${slot + 1} was not written")
    }

    fun renameIr(slot: Int, name: String) {
        if (slot !in 0 until Commands.IR_SLOTS) throw PedalError("invalid IR slot: $slot")
        val payload = ByteBuffer.allocate(4 + 20).order(ByteOrder.LITTLE_ENDIAN).putInt(slot)
            .put(name.toByteArray(Charsets.ISO_8859_1).copyOf(20)).array()
        for (p in Sysex.packets(Sysex.message(Commands.IR_RENAME, payload), Sysex.FLAG_DATA)) transport.send(p)
    }


    // ------------------------------------------------------------------ the tone capture bank (protocol 27)
    private fun tcapSlot(slot: Int) {
        if (slot !in 0 until TcapCodec.SLOTS)
            throw PedalError("slot ${slot + 1}: the capture bank has 1 to ${TcapCodec.SLOTS}")
    }

    /** the 50 tone capture slots (wv_tcap_msgs.c): an empty slot has mode 0 and no name */
    fun tcapList(): List<TcapCodec.Entry> {
        val r = request(Commands.TCAP_LIST)
        return (0 until minOf(r.size / TcapCodec.ENTRY, TcapCodec.SLOTS)).map { i ->
            val base = i * TcapCodec.ENTRY
            TcapCodec.Entry(
                slot = i,
                used = r[base].toInt() != 0,
                mode = r[base + 1].toInt() and 0xFF,
                name = r.copyOfRange(base + 2, base + TcapCodec.ENTRY).toString(Charsets.ISO_8859_1)
                    .substringBefore('\u0000'),
            )
        }
    }

    /** a slot's record (1184 bytes); null for an empty slot, or for one that does not pass this side's check */
    fun tcapRead(slot: Int): ByteArray? {
        tcapSlot(slot)
        val r = request(Commands.TCAP_READ, ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putInt(slot).array())
        if (r.size < 8) return null
        val b = ByteBuffer.wrap(r).order(ByteOrder.LITTLE_ENDIAN)
        val got = b.getInt(0)
        val n = b.getInt(4)
        if (got != slot || n != TcapCodec.RECORD || r.size < 8 + n) return null
        val rec = r.copyOfRange(8, 8 + n)
        return if (TcapCodec.isValid(rec)) rec else null
    }

    /** store [record] in [slot], replacing what it held (the pedal checks the header and the CRC again) */
    fun tcapWrite(slot: Int, record: ByteArray) {
        tcapSlot(slot)
        if (record.size != TcapCodec.RECORD)
            throw PedalError("the record has ${record.size} bytes: a record takes ${TcapCodec.RECORD}")
        TcapCodec.check(record)?.let { throw PedalError(it) }
        val payload = ByteBuffer.allocate(8 + record.size).order(ByteOrder.LITTLE_ENDIAN)
            .putInt(slot).putInt(TcapCodec.RECORD).put(record).array()
        val r = transact(transport, Commands.TCAP_WRITE, payload, Sysex.FLAG_DATA, Commands.TCAP_WRITE, 10_000)
            ?: throw PedalError("the pedal did not answer the capture write")
        if (r.size < 8) throw PedalError("the pedal did not answer the capture write")
        val b = ByteBuffer.wrap(r).order(ByteOrder.LITTLE_ENDIAN)
        val got = b.getInt(0)
        val err = b.getInt(4)
        if (got != slot) throw PedalError("the pedal answered about slot ${got + 1}, not ${slot + 1}")
        if (err != 0) throw PedalError(
            when (err) {
                -10 -> "the pedal has no such slot"
                -11 -> "the flash refused the record"
                -12 -> "the pedal refused the record: its header, its tap count or its CRC is wrong"
                else -> "the pedal refused the capture (error $err)"
            }
        )
    }

    /** the capture in [slot] deleted: the slot is empty on this run and after the next start-up */
    fun tcapDelete(slot: Int) {
        tcapSlot(slot)
        val payload = ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putInt(slot).array()
        val r = transact(transport, Commands.TCAP_DELETE, payload, Sysex.FLAG_DATA, Commands.TCAP_DELETE, 10_000)
            ?: throw PedalError("the pedal did not answer the capture delete")
        if (r.size < 8) throw PedalError("the pedal did not answer the capture delete")
        val b = ByteBuffer.wrap(r).order(ByteOrder.LITTLE_ENDIAN)
        val got = b.getInt(0)
        val err = b.getInt(4)
        if (got != slot) throw PedalError("the pedal answered about slot ${got + 1}, not ${slot + 1}")
        if (err != 0) throw PedalError(
            when (err) {
                -10 -> "the pedal has no such slot"
                -11 -> "the flash refused the record"
                else -> "the pedal refused the delete (error $err)"
            }
        )
    }

    /** [slot]'s capture under [name], the rest of its record as it is (the CRC recomputed); the slots afterwards */
    fun tcapRename(slot: Int, name: String): List<TcapCodec.Entry> {
        val rec = tcapRead(slot) ?: throw PedalError("tone capture slot ${slot + 1} is empty")
        tcapWrite(slot, TcapCodec.withName(rec, name))
        return tcapList()
    }

    // ------------------------------------------------------------------ the control tables (protocols 2 and 3)
    fun describe(index: Int): Pair<ControlsCodec.Table?, List<ControlsCodec.Block>> {
        val payload = ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putInt(index).array()
        val (idx, origin, pair) = ControlsCodec.parseDescribe(request(Commands.DESCRIBE, payload))
        if (idx != index || origin < 0) throw PedalError("the pedal did not describe preset $index")
        return pair
    }

    fun globalControls(): ControlsCodec.Table =
        ControlsCodec.fromChunk(request(Commands.GLOBAL))
            ?: throw PedalError("the pedal did not send the global controls")

    fun setGlobalControls(table: ControlsCodec.Table) {
        val body = table.chunk()
        val payload = ByteBuffer.allocate(4 + body.size).order(ByteOrder.LITTLE_ENDIAN)
            .putInt(body.size).put(body).array()
        val r = request(Commands.GLOBAL_PUT, payload, timeoutMs = 8000)
        val err = ByteBuffer.wrap(r).order(ByteOrder.LITTLE_ENDIAN).getInt(0)
        if (err != 0) throw PedalError("global controls not written (error $err)")
    }

    fun controlsView(index: Int): JsonObject {
        val (table, blocks) = describe(index)
        val (_, data) = get(index)
        val pr = PresetCodec.decode(data)
        val glob = try { globalControls() } catch (_: Exception) { null }
        return buildJsonObject {
            put("index", JsonPrimitive(index)); put("name", JsonPrimitive(pr.name))
            put("own", JsonPrimitive(pr.chunk(PresetCodec.CONTROLS) != null))
            put("table", ControlsCodec.tableViewExt(table) ?: JsonNull)
            put("blocks", JsonArray(blocks.map { b ->
                buildJsonObject {
                    put("slot", JsonPrimitive(b.slot)); put("menu", JsonPrimitive(b.menu)); put("name", JsonPrimitive(b.name))
                    put("params", JsonArray(b.params.map { p ->
                        buildJsonObject {
                            put("index", JsonPrimitive(p.index)); put("knob", JsonPrimitive(p.knob))
                            put("name", JsonPrimitive(p.name)); put("min", JsonPrimitive(p.min))
                            put("max", JsonPrimitive(p.max)); put("step", JsonPrimitive(p.step))
                        }
                    }))
                }
            }))
            put("knobs", buildJsonObject { pr.slots().forEach { s -> put(s.slot.toString(), JsonArray(s.knobs.map { JsonPrimitive(it) })) } })
            put("scenes", JsonArray(pr.scenes().scenes.map { JsonPrimitive(it.name) }))
            put("mods", pr.mods())
            put("bpm", pr.main()?.let { JsonPrimitive(it.bpm) } ?: JsonNull)
            put("global", ControlsCodec.tableViewExt(glob) ?: JsonNull)
        }
    }

    fun writeControls(index: Int, table: JsonObject, mods: JsonArray?): Int {
        val t = ControlsCodec.tableFrom(table)
        val (_, data) = get(index)
        val pr = PresetCodec.decode(data)
        pr.setControls(t)
        if (mods != null) pr.setMods(mods)
        put(index, pr.encode())
        return t.links.size
    }

    fun globalControlsView(): JsonObject = ControlsCodec.tableViewExt(globalControls())!!

    fun writeGlobalControls(table: JsonObject): Int {
        val t = ControlsCodec.tableFrom(table, isGlobal = true)
        setGlobalControls(t)
        return t.links.size
    }


    // ------------------------------------------------------------------ the pedal screen (info, latency)
    /** info() plus what the places hold: own (waveod's), original (the original's), vacant */
    fun pedalInfoView(name: String): JsonObject {
        val i = info()
        val list = presets()
        val own = list.count { it.place == 0 }
        val orig = list.count { it.place == 1 && it.origin != 2 }
        return buildJsonObject {
            put("name", JsonPrimitive(name)); put("version", JsonPrimitive(i.version))
            put("protocol", JsonPrimitive(i.protocol)); put("presets", JsonPrimitive(i.presets))
            put("active", JsonPrimitive(i.active)); put("modified", JsonPrimitive(i.modified))
            put("store", buildJsonObject {
                put("sectors", JsonPrimitive(i.store.sectors)); put("used", JsonPrimitive(i.store.used))
                put("free", JsonPrimitive(i.store.free)); put("live", JsonPrimitive(i.store.live))
            })
            put("own", JsonPrimitive(own)); put("original", JsonPrimitive(orig))
            put("vacant", JsonPrimitive(list.size - own - orig))
        }
    }

    private val latencyStatus = listOf(
        "py.lat_none", "py.lat_busy", "py.lat_ok", "py.lat_unstable", "py.lat_no_signal",
        "py.lat_clipped", "py.cancelled",
    )

    /** the pedal's last latency test (protocol 4) */
    fun latencyResult(): JsonObject {
        val r = request(Commands.LATENCY_GET)
        val b = ByteBuffer.wrap(r).order(ByteOrder.LITTLE_ENDIAN)
        val seq = b.getInt(0)
        val status = b.get(4).toInt() and 0xFF
        val route = b.get(5).toInt() and 0xFF
        val runs = b.get(6).toInt() and 0xFF
        val level = b.get(7).toInt()
        val lo = b.getFloat(8).toDouble()
        val hi = b.getFloat(12).toDouble()
        val mean = b.getFloat(16).toDouble()
        val match = b.getFloat(20).toDouble()
        val total = b.getShort(24).toInt() and 0xFFFF
        val buffers = b.getShort(26).toInt() and 0xFFFF
        val rate = b.getInt(28)
        return buildJsonObject {
            put("seq", JsonPrimitive(seq)); put("status", JsonPrimitive(status))
            put("status_text", JsonPrimitive(latencyStatus.getOrElse(status) { "?" }))
            put("route", JsonPrimitive(route)); put("runs", JsonPrimitive(runs)); put("level_db", JsonPrimitive(level))
            put("min", JsonPrimitive(lo)); put("max", JsonPrimitive(hi)); put("mean", JsonPrimitive(mean))
            put("match", JsonPrimitive(match)); put("total", JsonPrimitive(total))
            put("buffers", JsonPrimitive(buffers)); put("rate", JsonPrimitive(rate))
            put("ms", JsonPrimitive(if (rate != 0) mean * 1000.0 / rate else 0.0))
        }
    }

    /** run the pedal's latency test on route and wait for it; progress(done, total) at each poll */
    fun measureLatency(route: Int, progress: ((Int, Int) -> Unit)? = null, cancel: (() -> Boolean)? = null): JsonObject {
        val payload = ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putInt(route).array()
        val err = ByteBuffer.wrap(request(Commands.LATENCY, payload)).order(ByteOrder.LITTLE_ENDIAN).getInt(0)
        if (err != 0) throw PedalError("the latency test did not start (error $err)")
        var waited = 0.0
        while (true) {
            Thread.sleep(250)
            waited += 0.25
            val res = latencyResult()
            val status = res["status"]!!.jsonPrimitive.int
            val runs = res["runs"]!!.jsonPrimitive.int
            val total = res["total"]!!.jsonPrimitive.int
            progress?.invoke(minOf(runs + (if (status == 1) 1 else 0), total), total)
            if (status != 1) return res
            if (cancel?.invoke() == true || waited > 60.0) {
                request(Commands.LATENCY, ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putInt(-1).array())
                throw PedalError(if (cancel?.invoke() == true) "py.lat_cancelled" else "py.lat_unfinished")
            }
        }
    }

    // ------------------------------------------------------------------ the Desempenho screen (protocol 11)
    /** the preset playing, slot by slot; reset: counted afresh after this answer */
    fun profile(reset: Boolean = true): JsonObject {
        val payload = ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putInt(if (reset) 1 else 0).array()
        return BenchCodec.profile(request(Commands.PROFILE, payload))
    }

    /** a module ELF into the pedal's RAM for the next bench (never the flash) */
    fun sendElf(data: ByteArray) {
        if (data.isEmpty() || data.size > BenchCodec.ELF_MAX)
            throw PedalError("a module of ${data.size} bytes does not fit (max ${BenchCodec.ELF_MAX / 1024} KB)")
        var off = 0
        while (off < data.size) {
            val part = data.copyOfRange(off, minOf(off + BenchCodec.ELF_CHUNK, data.size))
            val payload = ByteBuffer.allocate(12 + part.size).order(ByteOrder.LITTLE_ENDIAN)
                .putInt(off).putInt(data.size).putInt(part.size).put(part).array()
            val b = ByteBuffer.wrap(request(Commands.BENCH_ELF, payload, timeoutMs = 10_000)).order(ByteOrder.LITTLE_ENDIAN)
            val got = b.getInt(0)
            val err = b.getInt(4)
            if (got != off || err != 0)
                throw PedalError("the module was refused at ${"0x%x".format(off)} (error $err)")
            off += part.size
        }
    }

    /** the measurements of one bench request as it comes back */
    fun benchRequest(
        source: Int, menu: Int, index: Int, blocks: Int = 1000, skip: Int = 50,
        cold: Boolean = false, bypass: Boolean = false, level: Float = 0.25f, seed: Int = 1,
        bpm: Int = 120, knobs: List<Float>? = null,
    ): JsonObject {
        val n = blocks.coerceIn(1, BenchCodec.MAX_BLOCKS)
        val flags = (if (cold) BenchCodec.FLAG_COLD else 0) or (if (bypass) BenchCodec.FLAG_BYPASS else 0)
        val buf = ByteBuffer.allocate(40 + 4 * BenchCodec.KNOBS).order(ByteOrder.LITTLE_ENDIAN)
        buf.putInt(source).putInt(menu).putInt(index).putInt(n).putInt(skip).putInt(flags)
        buf.putFloat(level).putInt(seed).putInt(bpm)
        for (k in 0 until BenchCodec.KNOBS) buf.putFloat(knobs?.getOrNull(k) ?: BenchCodec.NAN)
        val timeout = ((n + skip) * 0.004 * 1000).toLong() + 30_000
        return BenchCodec.bench(request(Commands.BENCH, buf.array(), timeoutMs = timeout))
    }

    fun presets(): List<PresetEntry> {
        val r = request(Commands.LIST)
        val b = ByteBuffer.wrap(r).order(ByteOrder.LITTLE_ENDIAN)
        val count = b.getShort(0).toInt() and 0xFFFF
        val active = b.getShort(2).toInt() and 0xFFFF
        return (0 until count).map { i ->
            val e = r.copyOfRange(4 + 19 * i, 4 + 19 * (i + 1))
            PresetEntry(
                index = i,
                origin = e[0].toInt() and 0xFF,
                place = e[1].toInt() and 0xFF,
                name = String(e.copyOfRange(2, e.size), StandardCharsets.ISO_8859_1).substringBefore('\u0000'),
                active = i == active,
            )
        }
    }

    // ------------------------------------------------------------------ Levels (protocol 29)
    /** what each block of the edited preset does to the level (wv_levels_msgs.c) */
    fun levels(): LevelsCodec.Reading = LevelsCodec.decode(request(Commands.LEVELS))

    // ------------------------------------------------------------------ Device capture (protocol 28)
    /**
     * Book a capture into Clone slot [slot] (wv_capture_msgs.c op 5): the test signal out of FX SEND, the
     * device's answer recorded from FX RETURN, the analysis and the tuning, the slot written. [cab] = the
     * device includes a cabinet. [dev] = a Clone capture to play as the device instead of FX SEND / RETURN
     * (null: the device in the FX loop), [latency] its delay in samples. Returns 0, or -1 when one is running.
     */
    fun captureBook(slot: Int, cab: Int, name: String, dev: ByteArray? = null, latency: Int = 0): Int {
        if (slot !in 0 until Commands.CLONE_SLOTS) throw PedalError("invalid Clone slot: $slot")
        val size = dev?.size ?: 0
        val payload = ByteBuffer.allocate(40 + size).order(ByteOrder.LITTLE_ENDIAN)
        payload.putInt(5).putInt(slot).putInt(cab).putInt(latency).putInt(size)
        payload.put(name.toByteArray(Charsets.ISO_8859_1).copyOf(20))
        if (dev != null) payload.put(dev)
        val r = request(Commands.CAPTURE_REC, payload.array(), timeoutMs = 10000)
        val b = ByteBuffer.wrap(r).order(ByteOrder.LITTLE_ENDIAN)
        return if (r.size >= 8) b.getInt(4) else -1
    }

    /** the running capture's status (op 6): stage, result, slot, permille, ms, latency, match, peak, checks, tuned */
    fun captureStatus(): CaptureStatus {
        val r = request(Commands.CAPTURE_REC, ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putInt(6).array())
        if (r.size < 68) throw PedalError("capture status is cut")
        val b = ByteBuffer.wrap(r).order(ByteOrder.LITTLE_ENDIAN)
        return CaptureStatus(
            stage = b.getInt(4), result = b.getInt(8), slot = b.getInt(12),
            permille = b.getInt(16), ms = b.getInt(20).toLong() and 0xFFFF_FFFFL,
            latency = b.getInt(24), match = b.getFloat(28), peakDb = b.getFloat(32),
            checkBefore = b.getFloat(36), checkAfter = b.getFloat(40), tuned = b.getInt(44),
        )
    }

    /** stop the running capture (op 7); the slot is left as it was */
    fun captureCancel() {
        request(Commands.CAPTURE_REC, ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putInt(7).array())
    }
}

/** the running device capture's status (protocol 28, op 6; app/capture_job.h enum cj_stage) */
data class CaptureStatus(
    val stage: Int, val result: Int, val slot: Int, val permille: Int, val ms: Long,
    val latency: Int, val match: Float, val peakDb: Float,
    val checkBefore: Float, val checkAfter: Float, val tuned: Int,
) {
    val running: Boolean get() = stage in 1..5
    val done: Boolean get() = stage == 6
    val failed: Boolean get() = stage == 7
    val cancelled: Boolean get() = stage == 8
}
