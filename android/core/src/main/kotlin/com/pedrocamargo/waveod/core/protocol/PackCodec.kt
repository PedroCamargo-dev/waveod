package com.pedrocamargo.waveod.core.protocol

import java.io.File
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.util.zip.CRC32
import java.util.zip.ZipEntry
import java.util.zip.ZipFile
import java.util.zip.ZipOutputStream
import kotlin.math.abs
import kotlin.math.round
import kotlinx.serialization.json.Json
import kotlinx.serialization.json.JsonArray
import kotlinx.serialization.json.JsonElement
import kotlinx.serialization.json.JsonNull
import kotlinx.serialization.json.JsonObject
import kotlinx.serialization.json.JsonPrimitive
import kotlinx.serialization.json.buildJsonObject
import kotlinx.serialization.json.boolean
import kotlinx.serialization.json.contentOrNull
import kotlinx.serialization.json.double
import kotlinx.serialization.json.int
import kotlinx.serialization.json.jsonArray
import kotlinx.serialization.json.jsonObject
import kotlinx.serialization.json.jsonPrimitive
import kotlinx.serialization.json.long
import kotlinx.serialization.json.put

/**
 * Preset packs (.wvpack): one preset and the NAM/Clone captures, user IRs and effect modules it uses
 * (studio/waveod_studio/pack.py). The zip holds manifest.json, preset.wvp, clone/NN.bin, ir/NN.bin and
 * modules/<id>.elf; the plan says where each thing goes on the receiving pedal before anything is written.
 */
object PackCodec {
    const val FORMAT = "waveod-preset-pack"
    const val VERSION = 1
    const val EXT = ".wvpack"
    const val MANIFEST = "manifest.json"
    const val PRESET_FILE = "preset.wvp"
    const val MENU_CAB = 5
    const val MENU_IR = 6
    const val MENU_CLONE = 11
    const val KNOB_B_SOURCE = 12
    const val B_FIRST = 2
    const val NAM_BYTES = NamCodec.HEADER + NamCodec.NUM_WEIGHTS * 4
    const val MAX_PRESET = 0x1000
    const val MAX_MANIFEST = 0x40000
    const val MAX_ELF = 0x100000
    const val CLONE_EMPTY = 0
    const val CLONE_ORIGINAL = 1
    const val CLONE_NAM = 2
    const val CLONE_NAM_48K = 3
    const val CLONE_NAM_BROKEN = 4
    const val TCAP_ID = 0x1E000000L
    const val TCAP_SLOTS = TcapCodec.SLOTS
    const val TCAP_AT = IrCodec.CLONE_SLOTS
    val SPECIAL = listOf(MENU_CAB, MENU_IR, MENU_CLONE)
    val BLOCKING = listOf("pick", "conflict", "no_room", "old_firmware")
    val CLONE_KINDS = mapOf(
        CLONE_ORIGINAL to "original", CLONE_NAM to "nam", CLONE_NAM_48K to "nam", CLONE_NAM_BROKEN to "broken",
    )

    class PackError(message: String) : RuntimeException(message)

    data class CloneState(
        val slot: Int, val kind: Int, val name: String,
        val crc: Long = 0, val flags: Long = 0, val rate: Float = 0f, val loud: Float = 0f,
    )
    data class IrState(val name: String, val data: ByteArray)
    data class TcapState(val slot: Int, val used: Boolean, val mode: Int, val name: String)

    data class SlotOption(val slot: Int, val name: String, val used: Boolean, val same: Boolean)

    data class PlanItem(
        val key: String, val type: String, val src: Long, val name: String, val kind: String,
        val size: Int, val menu: Int = 0, val category: String = "", var action: String,
        var dst: Int? = null, var options: List<SlotOption>? = null,
    )

    data class Survey(
        val cabs: Int,
        val clones: List<CloneState>,
        val cloneData: Map<Int, ByteArray>,
        val irs: List<IrState?>,
        val irNames: List<String>,
        val modules: Map<String, String>,          // "menu:id" -> catalog kind
        val cloneIds: Map<Int, Long>,              // slot -> id
        val irIds: Map<Int, Long>,
        val library: Wvlib.Library?,
        val capacity: Long,
        val tcaps: List<TcapState>? = null,        // null: the pedal has no capture bank (older firmware)
        val tcapData: Map<Int, ByteArray> = emptyMap(),
    )

    data class Needs(
        val clones: Map<Int, List<Int>>,
        val irs: Map<Int, List<Int>>,
        val modules: Map<Long, Int>,
        val tcaps: Map<Int, List<Int>> = emptyMap(),
    )

    class Pack(val manifest: JsonObject, val preset: ByteArray, val files: Map<String, ByteArray>) {
        val name: String get() = manifest["preset"]?.jsonObject?.get("name")?.jsonPrimitive?.contentOrNull.orEmpty()
        fun data(item: JsonObject): ByteArray? = files[(item["file"] as? JsonPrimitive)?.contentOrNull]
    }

    // ------------------------------------------------------------------ the preset's needs
    fun micB(value: Float, cabs: Int): Int? {
        val n = round(value.toDouble()).toInt() - B_FIRST - cabs
        return if (n in 0 until IrCodec.SLOTS) n else null
    }

    /** [(slot, knob, offset of the first value, count)] of the scene parameters */
    fun sceneValues(pr: PresetCodec): List<IntArray> {
        val b = pr.chunk(PresetCodec.SCENES) ?: return emptyList()
        if (b.size < 2) return emptyList()
        val count = b[1].toInt() and 0xFF
        var at = 2
        repeat(count) {
            if (at + 3 > b.size || at + 3 + (b[at + 2].toInt() and 0xFF) > b.size) return emptyList()
            at += 3 + (b[at + 2].toInt() and 0xFF)
        }
        if (at >= b.size) return emptyList()
        val n = b[at].toInt() and 0xFF
        at++
        val out = mutableListOf<IntArray>()
        repeat(n) {
            if (at + 2 + 4 * count > b.size) return@repeat
            out += intArrayOf(b[at].toInt() and 0xFF, b[at + 1].toInt() and 0xFF, at + 2, count)
            at += 2 + 4 * count
        }
        return out
    }

    fun needs(pr: PresetCodec, irIds: Map<Long, Int>, cloneIds: Map<Long, Int>, cabs: Int): Needs {
        val clones = LinkedHashMap<Int, MutableList<Int>>()
        val tcaps = LinkedHashMap<Int, MutableList<Int>>()
        val users = LinkedHashMap<Int, MutableList<Int>>()
        val mods = LinkedHashMap<Long, Int>()
        val mic = mutableSetOf<Int>()
        for (s in pr.slots()) {
            when {
                s.menu == MENU_CLONE && isTcapId(s.id) ->
                    tcaps.getOrPut((s.id - TCAP_ID).toInt()) { mutableListOf() }.add(s.slot)
                s.menu == MENU_CLONE && cloneIds.containsKey(s.id) ->
                    clones.getOrPut(cloneIds[s.id]!!) { mutableListOf() }.add(s.slot)
                s.menu == MENU_IR && irIds.containsKey(s.id) ->
                    users.getOrPut(irIds[s.id]!!) { mutableListOf() }.add(s.slot)
                s.menu >= 0 && s.menu !in SPECIAL && isWvId(s.id) -> mods[s.id] = s.menu
            }
            if (s.menu == MENU_CAB || s.menu == MENU_IR) {
                mic += s.slot
                if (s.knobs.size > KNOB_B_SOURCE) {
                    val n = micB(s.knobs[KNOB_B_SOURCE], cabs)
                    if (n != null) users.getOrPut(n) { mutableListOf() }.add(s.slot)
                }
            }
        }
        val b = pr.chunk(PresetCodec.SCENES)
        if (b != null) {
            for (v in sceneValues(pr)) {
                if (v[1] == KNOB_B_SOURCE && v[0] in mic) {
                    val bb = ByteBuffer.wrap(b).order(ByteOrder.LITTLE_ENDIAN)
                    for (k in 0 until v[3]) {
                        val n = micB(bb.getFloat(v[2] + 4 * k), cabs)
                        if (n != null && v[0] !in users.getOrDefault(n, emptyList())) {
                            users.getOrPut(n) { mutableListOf() }.add(v[0])
                        }
                    }
                }
            }
        }
        return Needs(clones, users, mods, tcaps)
    }

    fun isWvId(id: Long) = (id ushr 24) == 0x57L
    fun isTcapId(id: Long) = id in TCAP_ID until TCAP_ID + TCAP_SLOTS

    // ------------------------------------------------------------------ export
    fun export(pedal: Pedal, index: Int, path: String, progress: ((Int, Int) -> Unit)? = null): JsonObject {
        val info = pedal.info()
        val (_, data) = pedal.get(index)
        val pr = PresetCodec.decode(data)
        val cloneCat = pedal.catalog(MENU_CLONE)
        val irCat = pedal.catalog(MENU_IR)
        val cloneIds = cloneCat.associate { it.id to it.index }
        val irIds = irCat.associate { it.id to it.index }
        val cloneSlotId = cloneCat.associate { it.index to it.id }
        val irSlotId = irCat.associate { it.index to it.id }
        val cabs = pedal.catalog(MENU_CAB).size
        val need = needs(pr, irIds, cloneIds, cabs)
        val total = need.clones.size + need.tcaps.size + need.irs.size + need.modules.size
        var done = 0
        fun step() {
            done++
            progress?.invoke(done, total)
        }
        val files = LinkedHashMap<String, ByteArray>()
        files[PRESET_FILE] = data
        val manifestPreset = buildJsonObject {
            put("file", JsonPrimitive(PRESET_FILE)); put("name", JsonPrimitive(pr.name.trim()))
            put("label", JsonPrimitive(PresetCodec.label(index)))
        }
        val clones = mutableListOf<JsonElement>()
        val tcaps = mutableListOf<JsonElement>()
        val irs = mutableListOf<JsonElement>()
        val modules = mutableListOf<JsonElement>()

        if (need.clones.isNotEmpty()) {
            val state = HashMap<Int, JsonObject>()
            for (e in pedal.clones()) state[e.jsonObject["slot"]!!.jsonPrimitive.int] = e.jsonObject
            val got = IrCodec.cloneSlots({ off, n -> pedal.dump(IrCodec.CLONE_FS_BASE + off, n) },
                need.clones.keys.sorted())
            for (n in need.clones.keys.sorted()) {
                val e = state[n]
                val item = buildJsonObject {
                    put("slot", JsonPrimitive(n)); put("id", JsonPrimitive(cloneSlotId[n] ?: 0L))
                    put("name", JsonPrimitive((e?.get("name") as? JsonPrimitive)?.contentOrNull.orEmpty()))
                    put("used_by", JsonArray(need.clones[n]!!.map { JsonPrimitive(it) }))
                }.toMutableMap()
                var d = got[n]?.data
                val kind = (e?.get("kind") as? JsonPrimitive)?.int ?: CLONE_EMPTY
                if (d == null) {
                    item["kind"] = JsonPrimitive(if (kind == CLONE_ORIGINAL) "factory" else "empty")
                } else {
                    if (NamCodec.isCapture(d)) d = d.copyOf(minOf(d.size, NAM_BYTES))
                    val name = got[n]?.name?.takeIf { it.isNotEmpty() }
                        ?: (e?.get("name") as? JsonPrimitive)?.contentOrNull.orEmpty()
                    val file = "clone/%02d.bin".format(n + 1)
                    item["kind"] = JsonPrimitive(CLONE_KINDS[kind] ?: "original")
                    item["name"] = JsonPrimitive(name)
                    item["file"] = JsonPrimitive(file)
                    item["size"] = JsonPrimitive(d.size)
                    item["crc32"] = JsonPrimitive(crc32(d))
                    files[file] = d
                }
                clones += JsonObject(item)
                step()
            }
        }

        if (need.tcaps.isNotEmpty()) {
            val listed = if (info.protocol >= Commands.TCAP_PROTOCOL) pedal.tcapList().associateBy { it.slot } else null
            for (n in need.tcaps.keys.sorted()) {
                val e = listed?.get(n)
                val item = buildJsonObject {
                    put("slot", JsonPrimitive(n)); put("id", JsonPrimitive(TCAP_ID + n))
                    put("name", JsonPrimitive(e?.name.orEmpty()))
                    put("used_by", JsonArray(need.tcaps[n]!!.map { JsonPrimitive(it) }))
                }.toMutableMap()
                if (e == null) {
                    item["kind"] = JsonPrimitive("missing")
                } else if (!e.used) {
                    item["kind"] = JsonPrimitive("empty")
                } else {
                    val d = pedal.tcapRead(n)
                    if (d == null) {
                        item["kind"] = JsonPrimitive("missing")
                    } else {
                        val file = "tcap/%02d.bin".format(n + 1)
                        item["kind"] = JsonPrimitive("tcap"); item["mode"] = JsonPrimitive(e.mode)
                        item["file"] = JsonPrimitive(file); item["size"] = JsonPrimitive(d.size)
                        item["crc32"] = JsonPrimitive(crc32(d))
                        files[file] = d
                    }
                }
                tcaps += JsonObject(item)
                step()
            }
        }

        if (need.irs.isNotEmpty()) {
            val slots = pedal.userIrs()
            for (n in need.irs.keys.sorted()) {
                val s = slots.getOrNull(n)
                val item = buildJsonObject {
                    put("slot", JsonPrimitive(n)); put("id", JsonPrimitive(irSlotId[n] ?: 0L))
                    put("used_by", JsonArray(need.irs[n]!!.map { JsonPrimitive(it) }))
                }.toMutableMap()
                if (s == null) {
                    item["kind"] = JsonPrimitive("empty"); item["name"] = JsonPrimitive("")
                } else {
                    val file = "ir/%02d.bin".format(n + 1)
                    item["kind"] = JsonPrimitive("user"); item["name"] = JsonPrimitive(s.name)
                    item["file"] = JsonPrimitive(file); item["size"] = JsonPrimitive(s.data.size)
                    item["crc32"] = JsonPrimitive(crc32(s.data))
                    files[file] = s.data
                }
                irs += JsonObject(item)
                step()
            }
        }

        if (need.modules.isNotEmpty()) {
            val kinds = HashMap<String, CatalogItem>()
            for (menu in need.modules.values.toSortedSet()) {
                for (it in pedal.catalog(menu)) kinds["$menu:${it.id}"] = it
            }
            var lib: Wvlib.Library? = null
            for ((id, menu) in need.modules.entries.sortedBy { it.key }) {
                val it = kinds["$menu:$id"]
                val item = buildJsonObject {
                    put("id", JsonPrimitive(id)); put("menu", JsonPrimitive(menu))
                    put("name", JsonPrimitive(it?.name ?: ""))
                }.toMutableMap()
                if (it == null || it.kind == "missing") {
                    item["kind"] = JsonPrimitive("missing")
                } else if (it.kind == "module") {
                    if (lib == null) lib = pedal.library()
                    val m = lib.find(id)
                    if (m == null) {
                        item["kind"] = JsonPrimitive("firmware")
                    } else {
                        val file = "modules/%08x.elf".format(id)
                        item["kind"] = JsonPrimitive("module"); item["name"] = JsonPrimitive(m.name ?: "")
                        item["category"] = JsonPrimitive(m.category)
                        item["file"] = JsonPrimitive(file); item["size"] = JsonPrimitive(m.elf.size)
                        item["crc32"] = JsonPrimitive(crc32(m.elf))
                        files[file] = m.elf
                    }
                } else {
                    item["kind"] = JsonPrimitive("firmware")
                }
                modules += JsonObject(item)
                step()
            }
        }

        val manifest = buildJsonObject {
            put("format", JsonPrimitive(FORMAT)); put("version", JsonPrimitive(VERSION))
            put("created", JsonPrimitive(java.time.LocalDateTime.now().withNano(0).toString()))
            put("firmware", JsonPrimitive(info.version)); put("protocol", JsonPrimitive(info.protocol))
            put("cabs", JsonPrimitive(cabs))
            put("preset", manifestPreset)
            put("clones", JsonArray(clones)); put("tcaps", JsonArray(tcaps))
            put("irs", JsonArray(irs)); put("modules", JsonArray(modules))
        }
        ZipOutputStream(File(path).outputStream()).use { z ->
            z.putNextEntry(ZipEntry(MANIFEST)); z.write(manifest.toString().toByteArray(Charsets.UTF_8)); z.closeEntry()
            for ((name, body) in files) {
                z.putNextEntry(ZipEntry(name)); z.write(body); z.closeEntry()
            }
        }
        return manifest
    }

    // ------------------------------------------------------------------ reading
    fun read(path: String): Pack {
        val zip = try {
            ZipFile(File(path))
        } catch (e: Exception) {
            throw PackError("not a zip: ${e.message}")
        }
        zip.use { z ->
            fun member(name: String, most: Int, exact: Int? = null, crc: Long? = null): ByteArray {
                val e = z.getEntry(name) ?: throw PackError("the pack has no $name")
                if (e.size > most.toLong() || (exact != null && e.size != exact.toLong()))
                    throw PackError("$name has the wrong size (${e.size})")
                val body = z.getInputStream(e).use { it.readNBytes(most + 1) }
                if (body.size > most) throw PackError("$name is too large")
                if (crc != null && (crc32(body) and 0xFFFF_FFFFL) != (crc and 0xFFFF_FFFFL))
                    throw PackError("$name does not match its CRC")
                return body
            }
            val manText = member(MANIFEST, MAX_MANIFEST).toString(Charsets.UTF_8)
            val parsed = try {
                Json.parseToJsonElement(manText) as? JsonObject
            } catch (e: Exception) {
                throw PackError("the manifest is not JSON")
            } ?: throw PackError("the manifest is not a pack")
            if ((parsed["format"] as? JsonPrimitive)?.contentOrNull != FORMAT) throw PackError("not a waveod pack")
            val version = (parsed["version"] as? JsonPrimitive)?.contentOrNull?.toIntOrNull()
            if (version == null || version > VERSION) throw PackError("a newer pack version")
            val presetObj = parsed["preset"] as? JsonObject ?: throw PackError("the manifest has no preset")
            val presetFile = (presetObj["file"] as? JsonPrimitive)?.contentOrNull ?: PRESET_FILE
            val preset = member(presetFile, MAX_PRESET)
            PresetCodec.decode(preset)
            val files = HashMap<String, ByteArray>()
            val man = parsed.toMutableMap()
            val groups = listOf("clones", "tcaps", "irs", "modules")
            for (g in groups) {
                val a = man[g]
                if (a != null && (a !is JsonArray || a.any { it !is JsonObject }))
                    throw PackError("the manifest's $g is malformed")
            }
            val clones = mutableListOf<JsonElement>()
            for (el in (man["clones"] as? JsonArray).orEmpty()) {
                val item = el.jsonObject.toMutableMap()
                val slot = (item["slot"] as? JsonPrimitive)?.contentOrNull?.toIntOrNull()
                    ?: throw PackError("a Clone slot is missing")
                if (slot !in 0 until IrCodec.CLONE_SLOTS) throw PackError("invalid Clone slot $slot")
                item["slot"] = JsonPrimitive(slot)
                item["id"] = JsonPrimitive((item["id"] as? JsonPrimitive)?.contentOrNull?.toLongOrNull() ?: 0L)
                item["name"] = JsonPrimitive((item["name"] as? JsonPrimitive)?.contentOrNull.orEmpty())
                val file = (item["file"] as? JsonPrimitive)?.contentOrNull
                if (file != null) {
                    val body = member(file, IrCodec.CLONE_DATA,
                        crc = (item["crc32"] as? JsonPrimitive)?.contentOrNull?.toLongOrNull())
                    files[file] = body
                    if (!item.containsKey("kind") || item["kind"] is JsonNull)
                        item["kind"] = JsonPrimitive(if (NamCodec.isCapture(body)) "nam" else "original")
                } else {
                    val kind = (item["kind"] as? JsonPrimitive)?.contentOrNull
                    item["kind"] = JsonPrimitive(if (kind == "factory" || kind == "empty") kind else "empty")
                }
                clones += JsonObject(item)
            }
            val tcaps = mutableListOf<JsonElement>()
            for (el in (man["tcaps"] as? JsonArray).orEmpty()) {
                val item = el.jsonObject.toMutableMap()
                val slot = (item["slot"] as? JsonPrimitive)?.contentOrNull?.toIntOrNull()
                    ?: throw PackError("a capture slot is missing")
                val id = (item["id"] as? JsonPrimitive)?.contentOrNull?.toLongOrNull() ?: (TCAP_ID + slot)
                if (slot !in 0 until TCAP_SLOTS || id != TCAP_ID + slot)
                    throw PackError("invalid capture slot $slot")
                item["slot"] = JsonPrimitive(slot); item["id"] = JsonPrimitive(id)
                item["name"] = JsonPrimitive((item["name"] as? JsonPrimitive)?.contentOrNull.orEmpty())
                item["mode"] = JsonPrimitive((item["mode"] as? JsonPrimitive)?.contentOrNull?.toIntOrNull() ?: 0)
                val file = (item["file"] as? JsonPrimitive)?.contentOrNull
                if (file != null) {
                    val body = member(file, TcapCodec.RECORD, exact = TcapCodec.RECORD,
                        crc = (item["crc32"] as? JsonPrimitive)?.contentOrNull?.toLongOrNull())
                    TcapCodec.check(body)?.let { throw PackError("${item["name"] ?: (slot + 1)}: $it") }
                    files[file] = body
                    item["kind"] = JsonPrimitive("tcap")
                } else {
                    val kind = (item["kind"] as? JsonPrimitive)?.contentOrNull
                    item["kind"] = JsonPrimitive(if (kind == "empty" || kind == "missing") kind else "empty")
                }
                tcaps += JsonObject(item)
            }
            val irs = mutableListOf<JsonElement>()
            for (el in (man["irs"] as? JsonArray).orEmpty()) {
                val item = el.jsonObject.toMutableMap()
                val slot = (item["slot"] as? JsonPrimitive)?.contentOrNull?.toIntOrNull()
                    ?: throw PackError("an IR slot is missing")
                if (slot !in 0 until IrCodec.SLOTS) throw PackError("invalid IR slot $slot")
                item["slot"] = JsonPrimitive(slot)
                item["id"] = JsonPrimitive((item["id"] as? JsonPrimitive)?.contentOrNull?.toLongOrNull() ?: 0L)
                item["name"] = JsonPrimitive((item["name"] as? JsonPrimitive)?.contentOrNull.orEmpty())
                val file = (item["file"] as? JsonPrimitive)?.contentOrNull
                if (file != null) {
                    files[file] = member(file, IrCodec.DATA_SIZE, exact = IrCodec.DATA_SIZE,
                        crc = (item["crc32"] as? JsonPrimitive)?.contentOrNull?.toLongOrNull())
                    item["kind"] = JsonPrimitive("user")
                } else {
                    item["kind"] = JsonPrimitive("empty")
                }
                irs += JsonObject(item)
            }
            val modules = mutableListOf<JsonElement>()
            for (el in (man["modules"] as? JsonArray).orEmpty()) {
                val item = el.jsonObject.toMutableMap()
                val id = (item["id"] as? JsonPrimitive)?.contentOrNull?.toLongOrNull()
                    ?: throw PackError("a module id is missing")
                val menu = (item["menu"] as? JsonPrimitive)?.contentOrNull?.toIntOrNull()
                    ?: throw PackError("a module menu is missing")
                item["id"] = JsonPrimitive(id); item["menu"] = JsonPrimitive(menu)
                item["name"] = JsonPrimitive((item["name"] as? JsonPrimitive)?.contentOrNull.orEmpty())
                val file = (item["file"] as? JsonPrimitive)?.contentOrNull
                if (file != null) {
                    val elf = member(file, MAX_ELF, crc = (item["crc32"] as? JsonPrimitive)?.contentOrNull?.toLongOrNull())
                    val m = try {
                        Wvlib.describe(elf)
                    } catch (e: Exception) {
                        throw PackError("${item["name"]}: ${e.message}")
                    }
                    if (m.id != id || m.menu != menu || !isWvId(m.id) || ((m.id ushr 16) and 0xFF) != menu.toLong() ||
                        m.menu >= Wvlib.MENUS)
                        throw PackError("${item["name"]}: bad module id")
                    files[file] = elf
                    item["kind"] = JsonPrimitive("module")
                } else {
                    val kind = (item["kind"] as? JsonPrimitive)?.contentOrNull
                    item["kind"] = JsonPrimitive(if (kind == "firmware" || kind == "missing") kind else "missing")
                }
                modules += JsonObject(item)
            }
            man["clones"] = JsonArray(clones); man["tcaps"] = JsonArray(tcaps)
            man["irs"] = JsonArray(irs); man["modules"] = JsonArray(modules)
            man["cabs"] = JsonPrimitive((man["cabs"] as? JsonPrimitive)?.contentOrNull?.toIntOrNull() ?: 0)
            return Pack(JsonObject(man), preset, files)
        }
    }

    fun info(path: String): JsonObject {
        val pk = read(path)
        return buildJsonObject {
            put("path", JsonPrimitive(path)); put("file", JsonPrimitive(File(path).name))
            put("name", JsonPrimitive(pk.name))
            put("blocks", JsonPrimitive(PresetCodec.decode(pk.preset).chain().size))
            put("pack", JsonPrimitive(true))
        }
    }

    // ------------------------------------------------------------------ the receiving pedal
    fun survey(pedal: Pedal, pk: Pack): Survey {
        val man = pk.manifest
        val clones = pedal.clones().map { e ->
            val o = e.jsonObject
            CloneState(
                slot = o["slot"]!!.jsonPrimitive.int, kind = o["kind"]!!.jsonPrimitive.int,
                name = (o["name"] as? JsonPrimitive)?.contentOrNull.orEmpty(),
                crc = (o["crc"] as? JsonPrimitive)?.contentOrNull?.toLongOrNull() ?: 0,
                flags = (o["flags"] as? JsonPrimitive)?.contentOrNull?.toLongOrNull() ?: 0,
                rate = (o["sample_rate"] as? JsonPrimitive)?.contentOrNull?.toFloatOrNull() ?: 0f,
                loud = (o["loudness"] as? JsonPrimitive)?.contentOrNull?.toFloatOrNull() ?: 0f,
            )
        }
        val cloneCat = pedal.catalog(MENU_CLONE)
        val irCat = pedal.catalog(MENU_IR)
        val want = HashSet<Int>()
        val cloneItems = (man["clones"] as? JsonArray).orEmpty().map { it.jsonObject }
        cloneItems.filter { it["kind"]?.jsonPrimitive?.contentOrNull == "factory" }
            .forEach { want += it["slot"]!!.jsonPrimitive.int }
        if (cloneItems.any { (it["file"] as? JsonPrimitive)?.contentOrNull != null && it["kind"]?.jsonPrimitive?.content != "nam" })
            clones.filter { it.kind == CLONE_ORIGINAL }.forEach { want += it.slot }
        val cloneData = if (want.isEmpty()) emptyMap() else
            IrCodec.cloneSlots({ off, n -> pedal.dump(IrCodec.CLONE_FS_BASE + off, n) }, want.toList())
                .mapNotNull { (k, v) -> v?.let { k to it.data } }.toMap()
        val irItems = (man["irs"] as? JsonArray).orEmpty()
        val irs = if (irItems.isEmpty()) List(IrCodec.SLOTS) { null }
            else pedal.userIrs().map { s -> s?.let { IrState(it.name, it.data) } }
        val irNames = if (irItems.isEmpty()) List(IrCodec.SLOTS) { "" } else pedal.irNames()
        val modules = HashMap<String, String>()
        val modItems = (man["modules"] as? JsonArray).orEmpty().map { it.jsonObject }
        for (menu in modItems.map { it["menu"]!!.jsonPrimitive.int }.toSortedSet())
            for (it in pedal.catalog(menu)) modules["$menu:${it.id}"] = it.kind
        var library: Wvlib.Library? = null
        var capacity = 0L
        if (modItems.any { (it["file"] as? JsonPrimitive)?.contentOrNull != null }) {
            library = pedal.library()
            capacity = pedal.libraryInfo().capacity
        }
        var tcaps: List<TcapState>? = null
        val tcapData = HashMap<Int, ByteArray>()
        val tcapItems = (man["tcaps"] as? JsonArray).orEmpty()
        if (tcapItems.isNotEmpty() && pedal.info().protocol >= Commands.TCAP_PROTOCOL) {
            val listed = pedal.tcapList().associateBy { it.slot }
            // a slot the answer does not mention is unknown: never offered as free (a write could land on a capture)
            tcaps = (0 until TCAP_SLOTS).map { n ->
                val e = listed[n]
                if (e != null) TcapState(n, e.used, e.mode, e.name) else TcapState(n, true, 0, "")
            }
            for ((n, e) in listed) {
                if (n in 0 until TCAP_SLOTS && e.used) {
                    val d = pedal.tcapRead(n)
                    if (d != null) tcapData[n] = d
                }
            }
        }
        return Survey(
            cabs = pedal.catalog(MENU_CAB).size, clones = clones, cloneData = cloneData,
            irs = irs, irNames = irNames, modules = modules,
            cloneIds = cloneCat.associate { it.index to it.id }, irIds = irCat.associate { it.index to it.id },
            library = library, capacity = capacity, tcaps = tcaps, tcapData = tcapData,
        )
    }

    // ------------------------------------------------------------------ the plan
    fun plan(pk: Pack, t: Survey, choices: Map<String, Any> = emptyMap()): List<PlanItem> {
        val man = pk.manifest
        val items = mutableListOf<PlanItem>()
        val taken = HashMap<String, MutableList<PlanItem>>()
        val reserved = HashSet<String>()
        for ((kind, group) in listOf("clone" to (man["clones"] as? JsonArray).orEmpty(),
            "tcap" to (man["tcaps"] as? JsonArray).orEmpty(), "ir" to (man["irs"] as? JsonArray).orEmpty())) {
            for (el in group) {
                val c = el.jsonObject
                val slot = c["slot"]!!.jsonPrimitive.int
                val key = "$kind:$slot"
                if ((c["file"] as? JsonPrimitive)?.contentOrNull == null || choices[key] == "skip") reserved += key
            }
        }

        fun slotOptions(kind: String, same: List<Int>): List<SlotOption> =
            if (kind == "clone") t.clones.map {
                SlotOption(it.slot, it.name, it.kind != CLONE_EMPTY, it.slot in same)
            } else if (kind == "tcap") (t.tcaps ?: emptyList()).map {
                SlotOption(it.slot, it.name, it.used, it.slot in same)
            } else (0 until IrCodec.SLOTS).map { n ->
                val name = t.irs.getOrNull(n)?.name ?: t.irNames.getOrElse(n) { "" }
                SlotOption(n, name, t.irs.getOrNull(n) != null, n in same)
            }

        fun place(kind: String, c: JsonObject, same: List<Int>, free: List<Int>) {
            val slot = c["slot"]!!.jsonPrimitive.int
            val key = "$kind:$slot"
            val kindText = c["kind"]!!.jsonPrimitive.content
            val item = PlanItem(
                key = key, type = kind, src = slot.toLong(), name = (c["name"] as? JsonPrimitive)?.contentOrNull.orEmpty(),
                kind = kindText, size = (c["size"] as? JsonPrimitive)?.contentOrNull?.toIntOrNull() ?: 0,
                action = "",
            )
            if (pk.data(c) == null) {
                item.action = if (kindText == "factory" || kindText == "empty" || kindText == "missing") kindText else "empty"
                item.dst = slot
                if (kind == "clone" && kindText == "factory") {
                    val e = t.clones.firstOrNull { it.slot == slot }
                    if (e == null || e.kind != CLONE_ORIGINAL || t.cloneData.containsKey(slot)) item.action = "changed"
                }
                taken.getOrPut("$kind:${item.dst}") { mutableListOf() }.add(item)
                items += item
                return
            }
            item.options = slotOptions(kind, same)
            val pick = choices[key]
            if (pick == "skip") {
                item.action = "skip"; item.dst = slot
            } else if (pick is Int && pick in 0 until item.options!!.size) {
                item.dst = pick
                item.action = if (pick in same) "reuse" else if (pick in free) "write" else "replace"
            } else if (same.isNotEmpty()) {
                item.action = "reuse"; item.dst = if (slot in same) slot else same[0]
            } else {
                val open = free.filter { "$kind:$it" !in taken && "$kind:$it" !in reserved && it !in same }
                if (open.isNotEmpty()) {
                    item.action = "write"; item.dst = if (slot in open) slot else open[0]
                } else {
                    item.action = "pick"
                }
            }
            if (item.action in listOf("write", "replace", "reuse", "skip"))
                taken.getOrPut("$kind:${item.dst}") { mutableListOf() }.add(item)
            items += item
        }

        val cloneFree = t.clones.filter { it.kind == CLONE_EMPTY }.map { it.slot }
        for (el in (man["clones"] as? JsonArray).orEmpty()) {
            val c = el.jsonObject
            val data = pk.data(c)
            val same = if (data == null) emptyList() else t.clones.filter { sameClone(c, data, it, t) }.map { it.slot }
            place("clone", c, same, cloneFree)
        }
        for (el in (man["tcaps"] as? JsonArray).orEmpty()) {
            val c = el.jsonObject
            val slot = c["slot"]!!.jsonPrimitive.int
            if (t.tcaps == null) {              // a pedal without the bank: the reference itself is the problem
                items += PlanItem(
                    key = "tcap:$slot", type = "tcap", src = slot.toLong(),
                    name = (c["name"] as? JsonPrimitive)?.contentOrNull.orEmpty(),
                    kind = c["kind"]!!.jsonPrimitive.content,
                    size = (c["size"] as? JsonPrimitive)?.contentOrNull?.toIntOrNull() ?: 0,
                    action = "old_firmware",
                )
                continue
            }
            val data = pk.data(c)
            val same = if (data == null) emptyList() else
                t.tcapData.filterValues { it.contentEquals(data) }.keys.sorted()
            place("tcap", c, same, t.tcaps.filter { !it.used }.map { it.slot })
        }
        val irFree = (0 until IrCodec.SLOTS).filter { t.irs.getOrNull(it) == null }
        for (el in (man["irs"] as? JsonArray).orEmpty()) {
            val c = el.jsonObject
            val data = pk.data(c)
            val same = if (data == null) emptyList() else (0 until IrCodec.SLOTS).filter {
                val have = t.irs.getOrNull(it)?.data
                have != null && have.copyOf(minOf(have.size, IrCodec.DATA_SIZE)).contentEquals(data)
            }
            place("ir", c, same, irFree)
        }
        for (share in taken.values) if (share.size > 1) {
            for (it in share) if (it.action == "write" || it.action == "replace") it.action = "conflict"
        }

        var lib = t.library?.let { Wvlib.Library(it.modules.toMutableList()) }
        var grew = false
        for (el in (man["modules"] as? JsonArray).orEmpty()) {
            val m = el.jsonObject
            val id = m["id"]!!.jsonPrimitive.long
            val menu = m["menu"]!!.jsonPrimitive.int
            val kindText = m["kind"]!!.jsonPrimitive.content
            val item = PlanItem(
                key = "module:%08x".format(id), type = "module", src = id,
                name = (m["name"] as? JsonPrimitive)?.contentOrNull.orEmpty(), kind = kindText,
                size = (m["size"] as? JsonPrimitive)?.contentOrNull?.toIntOrNull() ?: 0,
                menu = menu, category = (m["category"] as? JsonPrimitive)?.contentOrNull.orEmpty(), action = "",
            )
            var have = t.modules["$menu:$id"]
            if (have == "missing") have = null
            val elf = pk.data(m)
            val pick = choices[item.key]
            val old = lib?.find(id)
            item.action = when {
                have != null && have != "module" -> "firmware"
                elf == null -> if (have == null) "missing" else if (kindText == "firmware") "firmware" else "installed"
                have == "module" -> when {
                    old == null -> "firmware"
                    old.elf.contentEquals(elf) -> "installed"
                    pick == "replace" -> "replace"
                    else -> "keep"
                }
                else -> if (pick == "install") "install" else "skip"
            }
            if (item.action == "install" || item.action == "replace") {
                if (lib == null) lib = Wvlib.Library()
                lib.add(elf!!)
                grew = true
            }
            items += item
        }
        if (grew && t.capacity > 0 && lib!!.pack().size > t.capacity) {
            for (it in items) if (it.type == "module" && (it.action == "install" || it.action == "replace"))
                it.action = "no_room"
        }
        return items
    }

    private fun sameClone(c: JsonObject, data: ByteArray, e: CloneState, t: Survey): Boolean {
        if ((e.kind == CLONE_NAM || e.kind == CLONE_NAM_48K) && NamCodec.isCapture(data)) {
            val b = ByteBuffer.wrap(data).order(ByteOrder.LITTLE_ENDIAN)
            val loud = b.getFloat(8); val rate = b.getFloat(12)
            val crc = b.getInt(16).toLong() and 0xFFFF_FFFFL
            val flags = b.getInt(20).toLong() and 0xFFFF_FFFFL
            return e.crc == crc && e.flags == flags && abs(e.rate - rate) < 0.5 && abs(e.loud - loud) < 1e-4
        }
        val have = t.cloneData[e.slot] ?: return false
        return e.kind == CLONE_ORIGINAL && have.copyOf(minOf(have.size, data.size)).contentEquals(data) &&
            have.drop(data.size).all { (it.toInt() and 0xFF) == 0xFF }
    }

    fun ready(items: List<PlanItem>) = items.none { it.action in BLOCKING }

    fun itemJson(it: PlanItem): JsonObject = buildJsonObject {
        put("key", JsonPrimitive(it.key)); put("type", JsonPrimitive(it.type)); put("src", JsonPrimitive(it.src))
        put("name", JsonPrimitive(it.name)); put("kind", JsonPrimitive(it.kind))
        put("action", JsonPrimitive(it.action)); put("dst", it.dst?.let { JsonPrimitive(it) } ?: JsonNull)
        put("size", JsonPrimitive(it.size))
        if (it.menu != 0 || it.type == "module") put("menu", JsonPrimitive(it.menu))
        if (it.category.isNotEmpty()) put("category", JsonPrimitive(it.category))
        if (it.options != null) put("options", JsonArray(it.options!!.map { o ->
            buildJsonObject {
                put("slot", JsonPrimitive(o.slot)); put("name", JsonPrimitive(o.name))
                put("used", JsonPrimitive(o.used)); put("same", JsonPrimitive(o.same))
            }
        }))
    }

    fun planJson(pk: Pack, t: Survey, choices: Map<String, Any>, file: String = ""): JsonObject {
        val items = plan(pk, t, choices)
        val man = pk.manifest
        return buildJsonObject {
            put("file", JsonPrimitive(file))
            put("name", JsonPrimitive(pk.name))
            put("label", JsonPrimitive((man["preset"]?.jsonObject?.get("label") as? JsonPrimitive)?.contentOrNull.orEmpty()))
            put("created", JsonPrimitive((man["created"] as? JsonPrimitive)?.contentOrNull.orEmpty()))
            put("firmware", JsonPrimitive((man["firmware"] as? JsonPrimitive)?.contentOrNull.orEmpty()))
            put("items", JsonArray(items.map { itemJson(it) }))
            put("ready", JsonPrimitive(ready(items)))
        }
    }

    // ------------------------------------------------------------------ the preset for the receiving pedal
    fun remap(pk: Pack, t: Survey, items: List<PlanItem>): ByteArray {
        val man = pk.manifest
        val cloneTo = items.filter { it.type == "clone" && it.dst != null }.associate { it.src.toInt() to it.dst!! }
        val tcapTo = items.filter { it.type == "tcap" && it.dst != null }.associate { it.src.toInt() to it.dst!! }
        val irTo = items.filter { it.type == "ir" && it.dst != null }.associate { it.src.toInt() to it.dst!! }
        val cloneSrc = (man["clones"] as? JsonArray).orEmpty().map { it.jsonObject }
            .filter { ((it["id"] as? JsonPrimitive)?.contentOrNull?.toLongOrNull() ?: 0L) != 0L }
            .associate { it["id"]!!.jsonPrimitive.long to it["slot"]!!.jsonPrimitive.int }
        val tcapSrc = (man["tcaps"] as? JsonArray).orEmpty().map { it.jsonObject }
            .filter { ((it["id"] as? JsonPrimitive)?.contentOrNull?.toLongOrNull() ?: 0L) != 0L }
            .associate { it["id"]!!.jsonPrimitive.long to it["slot"]!!.jsonPrimitive.int }
        val irSrc = (man["irs"] as? JsonArray).orEmpty().map { it.jsonObject }
            .filter { ((it["id"] as? JsonPrimitive)?.contentOrNull?.toLongOrNull() ?: 0L) != 0L }
            .associate { it["id"]!!.jsonPrimitive.long to it["slot"]!!.jsonPrimitive.int }
        val srcCabs = (man["cabs"] as? JsonPrimitive)?.contentOrNull?.toIntOrNull()?.takeIf { it > 0 } ?: t.cabs
        val dstCabs = t.cabs

        fun mic(v: Float): Float {
            val n = micB(v, srcCabs) ?: return v
            return (B_FIRST + dstCabs + (irTo[n] ?: n)).toFloat()
        }

        val pr = PresetCodec.decode(pk.preset)
        val micSlots = HashSet<Int>()
        for (k in pr.chunks.indices) {
            val (tag, body) = pr.chunks[k]
            if (tag != PresetCodec.SLOT || body.size < 10) continue
            val bb = ByteBuffer.wrap(body).order(ByteOrder.LITTLE_ENDIAN)
            val slot = bb.get(0).toInt() and 0xFF
            val on = bb.get(1).toInt() and 0xFF
            val menu = bb.get(2).toInt()
            var index = bb.getShort(3).toInt()
            var id = bb.getInt(5).toLong() and 0xFFFF_FFFFL
            val n = bb.get(9).toInt() and 0xFF
            val count = minOf(n, (body.size - 10) / 4)
            val knobs = FloatArray(count) { bb.getFloat(10 + 4 * it) }
            val rest = body.copyOfRange(10 + 4 * count, body.size)
            if (menu == MENU_CLONE && tcapSrc.containsKey(id) && tcapTo.containsKey(tcapSrc[id]!!)) {
                // the block's id names the bank slot and its index is that slot in the Clone menu's catalog
                val dst = tcapTo[tcapSrc[id]!!]!!
                index = TCAP_AT + dst
                id = TCAP_ID + dst
            } else if (menu == MENU_CLONE && cloneSrc.containsKey(id) && cloneTo.containsKey(cloneSrc[id])) {
                val dst = cloneTo[cloneSrc[id]!!]!!
                index = dst
                id = t.cloneIds[dst] ?: id
            } else if (menu == MENU_IR && irSrc.containsKey(id) && irTo.containsKey(irSrc[id])) {
                val dst = irTo[irSrc[id]!!]!!
                index = dst
                id = t.irIds[dst] ?: id
            }
            if (menu == MENU_CAB || menu == MENU_IR) {
                micSlots += slot
                if (knobs.size > KNOB_B_SOURCE) knobs[KNOB_B_SOURCE] = mic(knobs[KNOB_B_SOURCE])
            }
            val head = ByteBuffer.allocate(10).order(ByteOrder.LITTLE_ENDIAN)
                .put(slot.toByte()).put(on.toByte()).put(menu.toByte()).putShort(index.toShort())
                .putInt(id.toInt()).put(n.toByte()).array()
            val out = ByteArray(10 + 4 * knobs.size + rest.size)
            head.copyInto(out, 0)
            val kb = ByteBuffer.wrap(out).order(ByteOrder.LITTLE_ENDIAN)
            for (i in knobs.indices) kb.putFloat(10 + 4 * i, knobs[i])
            rest.copyInto(out, 10 + 4 * knobs.size)
            pr.chunks[k] = tag to out
        }
        val sc = pr.chunk(PresetCodec.SCENES)
        if (sc != null) {
            val b = sc.copyOf()
            val bb = ByteBuffer.wrap(b).order(ByteOrder.LITTLE_ENDIAN)
            for (v in sceneValues(pr)) {
                if (v[1] == KNOB_B_SOURCE && v[0] in micSlots) {
                    for (j in 0 until v[3]) {
                        val at = v[2] + 4 * j
                        bb.putFloat(at, mic(bb.getFloat(at)))
                    }
                }
            }
            pr.setChunk(PresetCodec.SCENES, b)
        }
        return pr.encode()
    }

    fun apply(
        pedal: Pedal, pk: Pack, index: Int, choices: Map<String, Any>,
        progress: ((Int, Int) -> Unit)? = null,
    ): Pair<List<PlanItem>, Boolean> {
        val t = survey(pedal, pk)
        val items = plan(pk, t, choices)
        if (!ready(items)) throw PackError("the pack is not ready: some slots still need a choice")
        val writes = items.filter { it.action == "write" || it.action == "replace" }
        val mods = items.filter { it.type == "module" && (it.action == "install" || it.action == "replace") }
        val total = writes.size + mods.size + 1
        var done = 0
        fun step() {
            done++
            progress?.invoke(done, total)
        }
        val byKey = HashMap<String, JsonObject>()
        for (c in (pk.manifest["clones"] as? JsonArray).orEmpty()) {
            val o = c.jsonObject
            byKey["clone:${o["slot"]!!.jsonPrimitive.int}"] = o
        }
        for (c in (pk.manifest["tcaps"] as? JsonArray).orEmpty()) {
            val o = c.jsonObject
            byKey["tcap:${o["slot"]!!.jsonPrimitive.int}"] = o
        }
        for (c in (pk.manifest["irs"] as? JsonArray).orEmpty()) {
            val o = c.jsonObject
            byKey["ir:${o["slot"]!!.jsonPrimitive.int}"] = o
        }
        var wroteLibrary = false
        if (mods.isNotEmpty()) {
            val lib = t.library?.let { Wvlib.Library(it.modules.toMutableList()) } ?: Wvlib.Library()
            for (it in mods) {
                val m = (pk.manifest["modules"] as JsonArray).map { x -> x.jsonObject }
                    .first { x -> x["id"]!!.jsonPrimitive.long == it.src }
                lib.add(pk.data(m)!!)
            }
            pedal.writeLibrary(lib.pack())
            wroteLibrary = true
            repeat(mods.size) { step() }
        }
        for (it in writes) {
            val item = byKey["${it.type}:${it.src.toInt()}"]
                ?: throw PackError("the pack is missing ${it.type} ${it.src}")
            val name = ((item["name"] as? JsonPrimitive)?.contentOrNull.orEmpty().trim()
                .take(IrCodec.NAME_MAX)).ifBlank { "Pack ${it.src.toInt() + 1}" }
            when (it.type) {
                "tcap" -> pedal.tcapWrite(it.dst!!, pk.data(item)!!)
                "clone" -> pedal.writeClone(it.dst!!, name, pk.data(item)!!)
                else -> pedal.writeIr(it.dst!!, name, pk.data(item)!!)
            }
            step()
        }
        pedal.put(index, remap(pk, t, items))
        step()
        return items to wroteLibrary
    }

    // ------------------------------------------------------------------ the page's choices
    fun choices(o: JsonObject?): Map<String, Any> {
        if (o == null) return emptyMap()
        val out = HashMap<String, Any>()
        for ((k, v) in o) {
            val p = v as? JsonPrimitive ?: continue
            val text = p.contentOrNull
            when {
                text in listOf("skip", "install", "replace", "keep") -> out[k] = text!!
                text != null && text.toIntOrNull() != null -> out[k] = text.toInt()
            }
        }
        return out
    }

    private fun crc32(data: ByteArray): Long = CRC32().apply { update(data) }.value
}
