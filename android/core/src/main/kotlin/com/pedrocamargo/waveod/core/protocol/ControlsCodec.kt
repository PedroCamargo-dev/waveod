package com.pedrocamargo.waveod.core.protocol

import java.nio.ByteBuffer
import java.nio.ByteOrder
import kotlinx.serialization.json.JsonArray
import kotlinx.serialization.json.JsonElement
import kotlinx.serialization.json.JsonNull
import kotlinx.serialization.json.JsonObject
import kotlinx.serialization.json.JsonPrimitive
import kotlinx.serialization.json.boolean
import kotlinx.serialization.json.buildJsonObject
import kotlinx.serialization.json.double
import kotlinx.serialization.json.float
import kotlinx.serialization.json.int
import kotlinx.serialization.json.jsonArray
import kotlinx.serialization.json.jsonObject
import kotlinx.serialization.json.jsonPrimitive
import kotlinx.serialization.json.put

/** The control tables of a preset and of the pedal (studio/waveod_studio/controls.py, chunk 11). */
object ControlsCodec {
    const val A = 0; const val B = 1; const val C = 2; const val D = 3
    const val BANK_DOWN = 4; const val BANK_UP = 5
    const val COMBO = 6; const val AGAIN = 10; const val TOE = 11
    const val EXP1A = 12; const val EXP1B = 13; const val EXP2 = 14; const val MOD1 = 15
    const val KEY_COUNT = MOD1 + 4
    const val MIDI_KEY = 0x80
    const val FOOTSWITCH_KEYS = 6
    const val PRESET = 1; const val STOMP = 2; const val SCENE = 4; const val ALL = 7
    const val PRESS = 0; const val HOLD = 1; const val MOMENT = 2
    const val NONE = 0; const val FN = 1; const val BLOCK = 2; const val PARAM = 3
    const val SCENE_ACT = 4; const val MIDI = 5; const val NOTHING = 6; const val MOD_TRIG = 7
    const val ACTION_COUNT = 8
    const val LINEAR = 0; const val SLOW = 1; const val FAST = 2
    const val CF_ORDER = 1; const val CF_PC = 2; const val CF_ALT = 4
    const val WHEN_ALT = 0x80
    const val CONTROL_MAX = 48; const val LABEL_LEN = 8
    const val SLOTS = 12; const val KNOBS = 15
    const val TAG = 11

    data class Link(
        var key: Int = A, var modes: Int = STOMP, var whenKind: Int = PRESS, var action: Int = FN,
        var slot: Int = -1, var arg: Int = 0, var curve: Int = LINEAR, var flags: Int = 0,
        var off: Double = 0.0, var on: Double = 0.0,
    ) {
        fun copy() = Link(key, modes, whenKind, action, slot, arg, curve, flags, off, on)
    }

    class Table(
        val links: MutableList<Link> = mutableListOf(),
        val colour: MutableIntList = MutableIntList(IntArray(FOOTSWITCH_KEYS)),
        val label: MutableList<String> = MutableList(FOOTSWITCH_KEYS) { "" },
        val keymode: MutableIntList = MutableIntList(IntArray(FOOTSWITCH_KEYS)),
        val sceneColour: MutableIntList = MutableIntList(IntArray(FOOTSWITCH_KEYS)),
        val altColour: MutableIntList = MutableIntList(IntArray(FOOTSWITCH_KEYS)),
        val altSceneColour: MutableIntList = MutableIntList(IntArray(FOOTSWITCH_KEYS)),
        val altLabel: MutableList<String> = MutableList(FOOTSWITCH_KEYS) { "" },
    ) {
        fun encode(): ByteArray {
            val out = java.io.ByteArrayOutputStream()
            out.write(links.size)
            for (l in links) {
                val whenVal = l.whenKind or (if (l.key < FOOTSWITCH_KEYS && l.flags and CF_ALT != 0) WHEN_ALT else 0)
                out.write(l.key); out.write(l.modes); out.write(whenVal); out.write(l.action)
                out.write(l.slot); out.write(l.arg)
                if (sweeps(l.key) || l.action == MIDI) { out.write(l.curve); out.write(l.flags) }
                if (l.action == PARAM || l.action == MIDI) {
                    out.write(ByteBuffer.allocate(8).order(ByteOrder.LITTLE_ENDIAN)
                        .putFloat(l.off.toFloat()).putFloat(l.on.toFloat()).array())
                }
            }
            for (k in 0 until FOOTSWITCH_KEYS) {
                val nb = label[k].toByteArray(Charsets.ISO_8859_1).copyOf(LABEL_LEN)
                var n = nb.indexOf(0); if (n < 0) n = LABEL_LEN
                out.write(colour[k]); out.write(n); out.write(nb, 0, n)
            }
            for (m in keymode.data) out.write(m and 0x77)
            for (c in sceneColour.data) out.write(c and 7)
            // the second function's colours and name (waveod's controls chunk; older firmware stops before them)
            for (c in altColour.data) out.write(c and 15)
            for (c in altSceneColour.data) out.write(c and 15)
            for (k in 0 until FOOTSWITCH_KEYS) {
                val ab = altLabel[k].toByteArray(Charsets.ISO_8859_1)
                val n = minOf(ab.size, LABEL_LEN)
                out.write(n); out.write(ab, 0, n)
            }
            return out.toByteArray()
        }

        fun chunk(): ByteArray {
            val body = encode()
            return ByteBuffer.allocate(3 + body.size).order(ByteOrder.LITTLE_ENDIAN)
                .put(TAG.toByte()).putShort(body.size.toShort()).put(body).array()
        }

        fun copy(): Table {
            val c = MutableIntList(colour.data.copyOf()); val k = MutableIntList(keymode.data.copyOf())
            val sc = MutableIntList(sceneColour.data.copyOf())
            val ac = MutableIntList(altColour.data.copyOf()); val asc = MutableIntList(altSceneColour.data.copyOf())
            return Table(links.map { it.copy() }.toMutableList(), c, label.toMutableList(), k, sc, ac, asc,
                altLabel.toMutableList())
        }
    }

    class MutableIntList(val data: IntArray) {
        operator fun get(i: Int) = data[i]
        operator fun set(i: Int, v: Int) { data[i] = v }
        fun toList() = data.toList()
    }

    data class Param(val index: Int, val knob: Int, val name: String, val min: Float, val max: Float, val step: Float)
    data class Block(val slot: Int, val menu: Int, val name: String, val params: List<Param>)

    fun isMidi(key: Int) = key >= MIDI_KEY
    fun isPedal(key: Int) = key in EXP1A..EXP2
    fun isMod(key: Int) = key in MOD1 until MOD1 + 4
    fun sweeps(key: Int) = isPedal(key) || isMidi(key) || isMod(key)
    fun everyMode(key: Int) = key >= TOE
    fun midiCcOk(cc: Int) = cc in 1..127 && cc != 68 && cc != 69
    fun keyValid(key: Int) = key in 0 until KEY_COUNT || (isMidi(key) && midiCcOk(key - MIDI_KEY))
    fun globalOk(l: Link) = l.action == FN || l.action == SCENE_ACT || l.action == MIDI

    fun decode(b0: ByteArray): Table? {
        if (b0.isEmpty()) return null
        val b = b0
        val t = Table()
        var at = 1
        repeat(b[0].toInt() and 0xFF) {
            if (at + 6 > b.size) return null
            val key = b[at].toInt() and 0xFF; val modes = b[at + 1].toInt() and 0xFF
            var whenVal = b[at + 2].toInt() and 0xFF; val action = b[at + 3].toInt() and 0xFF
            var slot = b[at + 4].toInt(); var arg = b[at + 5].toInt() and 0xFF
            val alt = whenVal and WHEN_ALT != 0 && key < FOOTSWITCH_KEYS
            whenVal = whenVal and WHEN_ALT.inv()
            val l = Link(key, modes, whenVal, action, slot, arg)
            at += 6
            if (sweeps(key) || action == MIDI) {
                if (at + 2 > b.size) return null
                l.curve = if ((b[at].toInt() and 0xFF) < 3) b[at].toInt() and 0xFF else LINEAR
                l.flags = b[at + 1].toInt() and 0xFF
                at += 2
            }
            if (action == PARAM || action == MIDI) {
                if (at + 8 > b.size) return null
                val bb = ByteBuffer.wrap(b).order(ByteOrder.LITTLE_ENDIAN)
                l.off = bb.getFloat(at).toDouble(); l.on = bb.getFloat(at + 4).toDouble(); at += 8
            }
            l.flags = (l.flags and CF_ALT.inv()) or (if (alt) CF_ALT else 0)
            val midiOk = action == MIDI && slot in 0 until 16 && arg < 128 && l.off in 0.0..127.0 && l.on in 0.0..127.0
            val modOk = action == MOD_TRIG && arg < 4 && !(key in MOD1 until MOD1 + 4)
            if (keyValid(key) && action > NONE && action < ACTION_COUNT && whenVal <= MOMENT &&
                (action == FN || action == SCENE_ACT || action == NOTHING || midiOk || modOk ||
                    (action != MIDI && action != MOD_TRIG && slot in 0 until SLOTS)) &&
                (action != PARAM || l.flags and CF_ORDER != 0 || arg < KNOBS) && t.links.size < CONTROL_MAX) {
                t.links += l
            }
        }
        for (k in 0 until FOOTSWITCH_KEYS) {
            if (at + 2 > b.size || at + 2 + (b[at + 1].toInt() and 0xFF) > b.size) break
            t.colour[k] = b[at].toInt() and 0xFF
            val n = minOf(b[at + 1].toInt() and 0xFF, LABEL_LEN)
            t.label[k] = String(b, at + 2, n, Charsets.ISO_8859_1).substringBefore('\u0000')
            at += 2 + (b[at + 1].toInt() and 0xFF)
        }
        for (k in 0 until FOOTSWITCH_KEYS) {
            if (at >= b.size) break
            t.keymode[k] = b[at].toInt() and 0x77
            at++
        }
        // the scene-mode LED colours (a table from before them: automatic)
        for (k in 0 until FOOTSWITCH_KEYS) {
            if (at >= b.size) break
            t.sceneColour[k] = b[at].toInt() and 7
            at++
        }
        // the second function's colours and name (a table from before them: zero / empty, kept as it was)
        for (k in 0 until FOOTSWITCH_KEYS) {
            if (at >= b.size) break
            t.altColour[k] = b[at].toInt() and 15
            at++
        }
        for (k in 0 until FOOTSWITCH_KEYS) {
            if (at >= b.size) break
            t.altSceneColour[k] = b[at].toInt() and 15
            at++
        }
        for (k in 0 until FOOTSWITCH_KEYS) {
            if (at >= b.size) break
            val n = b[at].toInt() and 0xFF
            if (at + 1 + n > b.size) break
            t.altLabel[k] = String(b, at + 1, minOf(n, LABEL_LEN), Charsets.ISO_8859_1).substringBefore('\u0000')
            at += 1 + n
        }
        return t
    }

    fun fromChunk(b: ByteArray): Table? {
        if (b.size < 3 || (b[0].toInt() and 0xFF) != TAG) return null
        val n = (b[1].toInt() and 0xFF) or ((b[2].toInt() and 0xFF) shl 8)
        if (3 + n > b.size) return null
        return decode(b.copyOfRange(3, 3 + n))
    }

    fun parseDescribe(r: ByteArray): Triple<Int, Int, Pair<Table?, List<Block>>> {
        val b = ByteBuffer.wrap(r).order(ByteOrder.LITTLE_ENDIAN)
        val index = b.getInt(0)
        val origin = b.getInt(4)
        if (origin < 0) return Triple(index, origin, null to emptyList())
        var at = 8
        val tag = r[at].toInt() and 0xFF
        val n = (r[at + 1].toInt() and 0xFF) or ((r[at + 2].toInt() and 0xFF) shl 8)
        if (tag != TAG) throw PedalError("describe: control table missing")
        val table = decode(r.copyOfRange(at + 3, at + 3 + n))
        at += 3 + n
        val count = r[at].toInt() and 0xFF; at++
        val blocks = mutableListOf<Block>()
        repeat(count) {
            val slot = r[at].toInt() and 0xFF; val menu = r[at + 1].toInt(); val ln = r[at + 2].toInt() and 0xFF
            at += 3
            val name = String(r, at, ln, Charsets.ISO_8859_1); at += ln
            val nparams = r[at].toInt() and 0xFF; at++
            val params = mutableListOf<Param>()
            repeat(nparams) {
                val knob = r[at].toInt() and 0xFF
                val pn = r[at + 1].toInt() and 0xFF
                val pname = String(r, at + 2, pn, Charsets.ISO_8859_1)
                at += 2 + pn
                val fb = ByteBuffer.wrap(r).order(ByteOrder.LITTLE_ENDIAN)
                params += Param(it, knob, pname, fb.getFloat(at), fb.getFloat(at + 4), fb.getFloat(at + 8)
                )
                at += 12
            }
            blocks += Block(slot, menu, name, params)
        }
        return Triple(index, origin, table to blocks)
    }

    fun tableView(t: Table?): JsonObject? {
        if (t == null) return null
        return buildJsonObject {
            put("links", JsonArray(t.links.map { l ->
                buildJsonObject {
                    put("key", JsonPrimitive(l.key)); put("modes", JsonPrimitive(l.modes))
                    put("when", JsonPrimitive(l.whenKind)); put("action", JsonPrimitive(l.action))
                    put("slot", JsonPrimitive(l.slot)); put("arg", JsonPrimitive(l.arg))
                    put("curve", JsonPrimitive(l.curve)); put("flags", JsonPrimitive(l.flags))
                    put("off", JsonPrimitive(l.off)); put("on", JsonPrimitive(l.on))
                }
            }))
            put("colour", JsonArray(t.colour.toList().map { JsonPrimitive(it) }))
            put("label", JsonArray(t.label.map { JsonPrimitive(it) }))
            put("keymode", JsonArray(t.keymode.toList().map { JsonPrimitive(it) }))
        }
    }

    /** tableView plus the scene-mode LED colours and the second function's colours and name (the page's table;
     *  the golden keeps the plain view) */
    fun tableViewExt(t: Table?): JsonObject? {
        val o = tableView(t) ?: return null
        val scene = t!!.sceneColour.toList().map { JsonPrimitive(it) }
        val alt = t.altColour.toList().map { JsonPrimitive(it) }
        val altScene = t.altSceneColour.toList().map { JsonPrimitive(it) }
        return JsonObject(o + ("sceneColour" to JsonArray(scene)) + ("altColour" to JsonArray(alt)) +
            ("altSceneColour" to JsonArray(altScene)) +
            ("altLabel" to JsonArray(t.altLabel.map { JsonPrimitive(it) })))
    }

    fun tableFrom(o: JsonObject, isGlobal: Boolean = false): Table {
        val t = Table()
        val links = o["links"]?.jsonArray ?: JsonArray(emptyList())
        for (x in links) {
            val j = x.jsonObject
            val l = Link(
                j["key"]?.jsonPrimitive?.int ?: 0, (j["modes"]?.jsonPrimitive?.int ?: 0) and ALL,
                j["when"]?.jsonPrimitive?.int ?: 0, j["action"]?.jsonPrimitive?.int ?: 0,
                j["slot"]?.jsonPrimitive?.int ?: -1, j["arg"]?.jsonPrimitive?.int ?: 0,
                j["curve"]?.jsonPrimitive?.int ?: 0, j["flags"]?.jsonPrimitive?.int ?: 0,
                j["off"]?.jsonPrimitive?.double ?: 0.0, j["on"]?.jsonPrimitive?.double ?: 0.0,
            )
            if (l.action == FN && l.arg == 0) continue
            if (isGlobal && !globalOk(l)) continue
            if (!everyMode(l.key) && l.modes == 0) continue
            if (t.links.size >= CONTROL_MAX) throw PedalError("the table has more than $CONTROL_MAX links")
            t.links += l
        }
        val colours = o["colour"]?.jsonArray ?: JsonArray(emptyList())
        for (i in 0 until minOf(colours.size, FOOTSWITCH_KEYS)) t.colour[i] = colours[i].jsonPrimitive.int and 7
        val labels = o["label"]?.jsonArray ?: JsonArray(emptyList())
        for (i in 0 until minOf(labels.size, FOOTSWITCH_KEYS)) t.label[i] = labels[i].jsonPrimitive.content.uppercase().take(LABEL_LEN)
        val modes = o["keymode"]?.jsonArray ?: JsonArray(emptyList())
        for (i in 0 until minOf(modes.size, FOOTSWITCH_KEYS)) t.keymode[i] = modes[i].jsonPrimitive.int and 0x77
        val sceneColours = o["sceneColour"]?.jsonArray ?: JsonArray(emptyList())
        for (i in 0 until minOf(sceneColours.size, FOOTSWITCH_KEYS)) t.sceneColour[i] = sceneColours[i].jsonPrimitive.int and 7
        val altColours = o["altColour"]?.jsonArray ?: JsonArray(emptyList())
        for (i in 0 until minOf(altColours.size, FOOTSWITCH_KEYS)) t.altColour[i] = altColours[i].jsonPrimitive.int and 15
        val altScenes = o["altSceneColour"]?.jsonArray ?: JsonArray(emptyList())
        for (i in 0 until minOf(altScenes.size, FOOTSWITCH_KEYS)) t.altSceneColour[i] = altScenes[i].jsonPrimitive.int and 15
        val altLabels = o["altLabel"]?.jsonArray ?: JsonArray(emptyList())
        for (i in 0 until minOf(altLabels.size, FOOTSWITCH_KEYS)) t.altLabel[i] = altLabels[i].jsonPrimitive.content.uppercase().take(LABEL_LEN)
        return t
    }
}
