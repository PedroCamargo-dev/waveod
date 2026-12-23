package com.pedrocamargo.waveod.core.protocol

import com.pedrocamargo.waveod.core.FakeTransport
import com.pedrocamargo.waveod.core.Golden
import java.io.File
import java.nio.ByteBuffer
import java.nio.ByteOrder
import kotlinx.serialization.json.Json
import kotlinx.serialization.json.JsonArray
import kotlinx.serialization.json.JsonElement
import kotlinx.serialization.json.JsonObject
import kotlinx.serialization.json.JsonPrimitive
import kotlinx.serialization.json.buildJsonObject
import kotlinx.serialization.json.jsonArray
import kotlinx.serialization.json.jsonObject
import kotlinx.serialization.json.int
import kotlinx.serialization.json.jsonPrimitive
import kotlinx.serialization.json.put
import java.util.Base64
import java.util.zip.ZipFile
import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertThrows
import org.junit.Assert.assertTrue
import org.junit.Test

class PackCodecTest {
    private fun resource(name: String): ByteArray =
        checkNotNull(PackCodecTest::class.java.getResourceAsStream("/golden/$name")) { "$name missing" }.readBytes()

    private fun packFile(): File {
        val f = File.createTempFile("waveod-pack", ".wvpack")
        f.writeBytes(resource("test.wvpack"))
        f.deleteOnExit()
        return f
    }

    private fun golden() = Json.parseToJsonElement(resource("pack.json").toString(Charsets.UTF_8)).jsonObject

    private fun survey(): PackCodec.Survey {
        val capture = resource("nam_capture.bin")
        val b = ByteBuffer.wrap(capture).order(ByteOrder.LITTLE_ENDIAN)
        val loud = b.getFloat(8); val rate = b.getFloat(12)
        val crc = b.getInt(16).toLong() and 0xFFFF_FFFFL
        val flags = b.getInt(20).toLong() and 0xFFFF_FFFFL
        val clones = (0 until 20).map { PackCodec.CloneState(it, PackCodec.CLONE_EMPTY, "") }.toMutableList()
        clones[5] = PackCodec.CloneState(5, PackCodec.CLONE_NAM, "Lead NAM", crc, flags, rate, loud)
        val irData = ByteArray(4096) { ((it * 37 + 11) and 0xFF).toByte() }
        val irs = MutableList<PackCodec.IrState?>(20) { null }
        irs[0] = PackCodec.IrState("Cab A here", irData)
        return PackCodec.Survey(
            cabs = 7, clones = clones, cloneData = emptyMap(), irs = irs, irNames = List(20) { "" },
            modules = emptyMap(), cloneIds = mapOf(5 to 0x0B000005L), irIds = mapOf(0 to 0x0A00000AL),
            library = null, capacity = 0,
        )
    }

    private fun itemsJson(items: List<PackCodec.PlanItem>): JsonArray =
        JsonArray(items.map { PackCodec.itemJson(it) })

    private fun needsJson(n: PackCodec.Needs): JsonObject = buildJsonObject {
        fun map(m: Map<Int, List<Int>>) = buildJsonObject {
            for ((k, v) in m) put(k.toString(), JsonArray(v.map { JsonPrimitive(it) }))
        }
        put("clones", map(n.clones)); put("irs", map(n.irs))
        put("modules", buildJsonObject { for ((k, v) in n.modules) put("%08x".format(k), JsonPrimitive(v)) })
    }

    @Test fun thePackIsReadAndChecked() {
        val pk = PackCodec.read(packFile().path)
        assertEquals("Pack Test", pk.name)
        assertEquals(3, PresetCodec.decode(pk.preset).chain().size)
        assertEquals(7620, pk.files["clone/01.bin"]!!.size)   // the NAM capture, as the pack stored it
        assertEquals(4096, pk.files["ir/04.bin"]!!.size)
        assertTrue(pk.files.containsKey("modules/570f0001.elf"))
        val clone = (pk.manifest["clones"] as JsonArray)[0].jsonObject
        assertEquals("nam", clone["kind"]!!.jsonPrimitive.content)
        val module = (pk.manifest["modules"] as JsonArray)[0].jsonObject
        assertEquals("module", module["kind"]!!.jsonPrimitive.content)
        assertEquals(15, module["menu"]!!.jsonPrimitive.int)
    }

    @Test fun needsFindTheCapturesAndIrsThePresetUses() {
        val pk = PackCodec.read(packFile().path)
        val pr = PresetCodec.decode(pk.preset)
        val got = PackCodec.needs(pr, mapOf(0x0A000001L to 3), mapOf(0x0B000001L to 0), 5)
        assertEquals(golden()["needs"], needsJson(got))
    }

    @Test fun planReusesTheSameBytesAndAsksBeforeInstallingAModule() {
        val pk = PackCodec.read(packFile().path)
        val t = survey()
        val got = PackCodec.plan(pk, t)
        assertEquals(golden()["plan"], itemsJson(got))
        assertEquals(listOf("reuse", "reuse", "skip"), got.map { it.action })
        assertEquals(listOf(5, 0, null), got.map { it.dst })
    }

    @Test fun planInstallsTheModuleWhenAskedAndRefusesWithoutRoom() {
        val pk = PackCodec.read(packFile().path)
        val t = survey()
        val install = PackCodec.plan(pk, t, mapOf("module:570f0001" to "install"))
        assertEquals(golden()["plan_install"], itemsJson(install))
        assertEquals("install", install.last().action)
        assertTrue(PackCodec.ready(install))

        val small = PackCodec.plan(pk, t.copy(capacity = 1000), mapOf("module:570f0001" to "install"))
        assertEquals(golden()["plan_no_room"], itemsJson(small))
        assertEquals("no_room", small.last().action)
        assertEquals(false, PackCodec.ready(small))
    }

    @Test fun remapMovesTheIdsAndTheMicSourceToTheChosenSlots() {
        val pk = PackCodec.read(packFile().path)
        val t = survey()
        val plan = PackCodec.plan(pk, t)
        val got = PackCodec.remap(pk, t, plan)
        assertEquals(golden()["remap_hex"]!!.jsonPrimitive.content, got.joinToString("") { "%02x".format(it) })
        val slots = PresetCodec.decode(got).slots()
        val clone = slots.first { it.menu == PackCodec.MENU_CLONE }
        val ir = slots.first { it.menu == PackCodec.MENU_IR }
        assertEquals(5, clone.index)
        assertEquals(0x0B000005L, clone.id)
        assertEquals(0, ir.index)
        assertEquals(0x0A00000AL, ir.id)
    }

    @Test fun exportMatchesThePythonGolden() {
        val g = Golden.case("pack_export")
        val tmp = File.createTempFile("waveod-export", ".wvpack")
        try {
            val man = PackCodec.export(Pedal(FakeTransport(g.packets)), 0, tmp.path)
            val want = g.decoded.jsonObject["manifest"]!!.jsonObject
            val got = man.toMutableMap().apply { remove("created") }
            assertEquals(want, JsonObject(got))
            ZipFile(tmp).use { z ->
                val names = z.entries().toList().map { it.name }.sorted()
                val wantNames = (g.decoded.jsonObject["names"] as JsonArray).map { it.jsonPrimitive.content }.sorted()
                assertEquals(wantNames, names)
                val preset = z.getInputStream(z.getEntry(PackCodec.PRESET_FILE)).readBytes()
                val wantPreset = Base64.getDecoder().decode(g.decoded.jsonObject["preset_b64"]!!.jsonPrimitive.content)
                assertArrayEquals(wantPreset, preset)
            }
        } finally {
            tmp.delete()
        }
    }

    @Test fun aFileThatIsNotAPackIsRefused() {
        val f = File.createTempFile("waveod-bad", ".wvpack")
        f.writeText("not a zip")
        f.deleteOnExit()
        val e = assertThrows(PackCodec.PackError::class.java) { PackCodec.read(f.path) }
        assertTrue(e.message!!.contains("zip"))
    }

    @Test fun aPackWithAToneCaptureIsReadPlacedRemappedAndRefusedOnOldFirmware() {
        val tcap = Json.parseToJsonElement(resource("tcap.json").toString(Charsets.UTF_8)).jsonObject
        val record = Base64.getDecoder().decode(tcap["record_b64"]!!.jsonPrimitive.content)
        val crc = java.util.zip.CRC32().apply { update(record) }.value
        val pr = PresetCodec()
        pr.chunks += PresetCodec.NAME to "CAP".toByteArray()
        pr.chunks += PresetCodec.SLOT to ByteBuffer.allocate(10).order(ByteOrder.LITTLE_ENDIAN)
            .put(0).put(1).put(11).putShort((PackCodec.TCAP_AT + 3).toShort()).putInt((PackCodec.TCAP_ID + 3).toInt())
            .put(0).array()
        val f = File.createTempFile("waveod-tcap", ".wvpack")
        f.deleteOnExit()
        java.util.zip.ZipOutputStream(f.outputStream()).use { z ->
            val man = buildJsonObject {
                put("format", PackCodec.FORMAT); put("version", PackCodec.VERSION); put("cabs", 7)
                put("preset", buildJsonObject { put("file", PackCodec.PRESET_FILE); put("name", "CAP") })
                put("tcaps", JsonArray(listOf(buildJsonObject {
                    put("slot", 3); put("id", PackCodec.TCAP_ID + 3); put("name", "Golden Lead"); put("mode", 1)
                    put("file", "tcap/04.bin"); put("size", record.size); put("crc32", crc)
                })))
            }
            z.putNextEntry(java.util.zip.ZipEntry(PackCodec.MANIFEST))
            z.write(man.toString().toByteArray()); z.closeEntry()
            z.putNextEntry(java.util.zip.ZipEntry(PackCodec.PRESET_FILE))
            z.write(pr.encode()); z.closeEntry()
            z.putNextEntry(java.util.zip.ZipEntry("tcap/04.bin"))
            z.write(record); z.closeEntry()
        }
        val pk = PackCodec.read(f.path)
        assertEquals("tcap", (pk.manifest["tcaps"] as JsonArray)[0].jsonObject["kind"]!!.jsonPrimitive.content)
        assertArrayEquals(record, pk.files["tcap/04.bin"])
        val need = PackCodec.needs(PresetCodec.decode(pk.preset), emptyMap(), emptyMap(), 7)
        assertEquals(listOf(0), need.tcaps[3])

        val occupied = (0 until TcapCodec.SLOTS).map {
            PackCodec.TcapState(it, it == 3, if (it == 3) 1 else 0, if (it == 3) "Other" else "")
        }
        val t = PackCodec.Survey(
            cabs = 7, clones = emptyList(), cloneData = emptyMap(), irs = List(20) { null },
            irNames = List(20) { "" }, modules = emptyMap(), cloneIds = emptyMap(), irIds = emptyMap(),
            library = null, capacity = 0, tcaps = occupied, tcapData = emptyMap(),
        )
        val plan = PackCodec.plan(pk, t)
        assertEquals("write", plan.single().action)
        assertEquals(0, plan.single().dst)
        val got = PresetCodec.decode(PackCodec.remap(pk, t, plan))
        val slot = got.slots().single()
        assertEquals(PackCodec.TCAP_AT, slot.index)
        assertEquals(PackCodec.TCAP_ID, slot.id)

        val old = PackCodec.plan(pk, t.copy(tcaps = null))
        assertEquals("old_firmware", old.single().action)
        assertEquals(false, PackCodec.ready(old))
        f.delete()
    }
}
