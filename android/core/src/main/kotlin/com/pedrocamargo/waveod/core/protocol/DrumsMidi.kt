package com.pedrocamargo.waveod.core.protocol

import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.text.Normalizer
import kotlin.math.max
import kotlin.math.roundToInt

/**
 * Standard MIDI files to waveod's drum patterns (studio/waveod_studio/drums.py,
 * waveod/src/engine/drums.h). Waits are ticks of 1/120 beat, hits are 0x8000 | sound << 8 | velocity,
 * and the pattern ends with LOOP (start over) or END (play once).
 */
object DrumsMidi {
    const val TICKS = 120
    const val HIT = 0x8000
    const val LOOP = 0xFFFF
    const val END = 0xFFFE
    const val MAX_EVENTS = 2000
    const val MAX_WAIT = 0x7FFF
    const val NAME_LEN = 16

    val SOUNDS = listOf(
        "bumbo eletrônico", "bumbo", "aro / clique", "caixa eletrônica", "palmas", "caixa",
        "chimbal fechado", "chimbal aberto", "prato de ataque", "ride", "splash", "cowbell", "pandeirola",
    )

    data class Note(val tick: Int, val channel: Int, val note: Int, val velocity: Int)
    data class Midi(
        val division: Int, val notes: List<Note>, val tempo: Int?, val meter: Pair<Int, Int>,
        val end: Int, val name: String,
    )
    data class Pattern(
        val events: List<Int>, val bpm: Int, val bars: Int, val beats: Double, val hits: Int,
        val dropped: Map<Int, Int>, val channel: Int?, val cut: Int, val name: String,
        val once: Boolean, val kit: String,
    )

    private val COMMON = mapOf(
        37 to (2 to 1.0f),
        39 to (4 to 1.0f),
        42 to (6 to 1.0f), 44 to (6 to 0.6f), 46 to (7 to 1.0f),
        49 to (8 to 1.0f), 57 to (8 to 1.0f),
        51 to (9 to 1.0f), 59 to (9 to 1.0f), 53 to (9 to 1.0f),
        52 to (10 to 1.0f), 55 to (10 to 1.0f),
        56 to (11 to 1.0f),
        54 to (12 to 1.0f), 69 to (12 to 0.8f), 70 to (12 to 0.8f), 82 to (12 to 0.8f),
        33 to (2 to 0.8f), 34 to (2 to 0.8f),
    )

    val KITS: Map<String, Map<Int, Pair<Int, Float>>> = mapOf(
        "acustico" to (COMMON + mapOf(35 to (1 to 1.0f), 36 to (1 to 1.0f), 38 to (5 to 1.0f), 40 to (5 to 1.0f))),
        "eletronico" to (COMMON + mapOf(35 to (0 to 1.0f), 36 to (0 to 1.0f), 38 to (3 to 1.0f), 40 to (3 to 1.0f))),
    )

    val KIT_NAMES = mapOf("acustico" to "Acústicos", "eletronico" to "Eletrônicos")

    private val DROPPED_NAMES = mapOf(
        35 to "Bumbo acústico", 36 to "Bumbo 1", 41 to "Tom baixo", 43 to "Tom médio baixo",
        45 to "Tom médio", 47 to "Tom médio agudo", 48 to "Tom agudo", 50 to "Tom agudo 2",
        58 to "Surdo", 60 to "Bumbo 2", 61 to "Bumbo 3", 62 to "Conga aguda", 63 to "Conga aberta",
        64 to "Conga baixa", 65 to "Timbal agudo", 66 to "Timbal baixo", 67 to "Agogô agudo",
        68 to "Agogô baixo", 71 to "Apito curto", 72 to "Apito longo", 73 to "Guiro curto",
        74 to "Guiro longo", 75 to "Clave", 76 to "Woodblock agudo", 77 to "Woodblock baixo",
        78 to "Cuíca", 79 to "Cuíca aberta", 80 to "Triângulo mudo", 81 to "Triângulo aberto",
    )

    class MidiError(message: String) : Exception(message)

    private fun varlen(b: ByteArray, from: Int): Pair<Int, Int> {
        var at = from
        var v = 0
        repeat(4) {
            if (at >= b.size) throw MidiError("MIDI truncado")
            val c = b[at].toInt() and 0xFF
            at++
            v = (v shl 7) or (c and 0x7F)
            if (c and 0x80 == 0) return v to at
        }
        throw MidiError("MIDI com tamanho inválido")
    }

    private fun int32(b: ByteArray, at: Int): Int =
        ((b[at].toInt() and 0xFF) shl 24) or ((b[at + 1].toInt() and 0xFF) shl 16) or
            ((b[at + 2].toInt() and 0xFF) shl 8) or (b[at + 3].toInt() and 0xFF)

    fun read(data: ByteArray): Midi {
        if (data.size < 14 || data[0] != 'M'.code.toByte() || data[1] != 'T'.code.toByte() ||
            data[2] != 'h'.code.toByte() || data[3] != 'd'.code.toByte())
            throw MidiError("não é um arquivo MIDI")
        val hl = ((data[4].toInt() and 0xFF) shl 24) or ((data[5].toInt() and 0xFF) shl 16) or
            ((data[6].toInt() and 0xFF) shl 8) or (data[7].toInt() and 0xFF)
        val fmt = ((data[8].toInt() and 0xFF) shl 8) or (data[9].toInt() and 0xFF)
        val ntrk = ((data[10].toInt() and 0xFF) shl 8) or (data[11].toInt() and 0xFF)
        val div = ((data[12].toInt() and 0xFF) shl 8) or (data[13].toInt() and 0xFF)
        if (div and 0x8000 != 0) throw MidiError("MIDI com divisão SMPTE não é suportado")
        if (fmt > 1) throw MidiError("MIDI formato $fmt não é suportado")
        var at = 8 + hl
        val notes = mutableListOf<Note>()
        var tempo: Int? = null
        var meter: Pair<Int, Int>? = null
        var end = 0
        var name = ""
        repeat(ntrk) {
            if (at + 4 > data.size || data[at] != 'M'.code.toByte() || data[at + 1] != 'T'.code.toByte() ||
                data[at + 2] != 'r'.code.toByte() || data[at + 3] != 'k'.code.toByte())
                throw MidiError("MIDI com faixa ilegível")
            val n = int32(data, at + 4)
            if (n < 0 || at + 8 + n > data.size) throw MidiError("MIDI truncado")
            val trk = data.copyOfRange(at + 8, at + 8 + n)
            at += 8 + n
            var i = 0
            var t = 0
            var status = 0
            while (i < trk.size) {
                val (d, next) = varlen(trk, i); i = next
                t += d
                if (i >= trk.size) break
                val c = trk[i].toInt() and 0xFF
                if (c == 0xFF) {
                    if (i + 1 >= trk.size) break
                    val kind = trk[i + 1].toInt() and 0xFF
                    val (ln, next2) = varlen(trk, i + 2); i = next2
                    if (i + ln > trk.size) break
                    val body = trk.copyOfRange(i, i + ln)
                    i += ln
                    when {
                        kind == 0x51 && ln == 3 && tempo == null ->
                            tempo = ((body[0].toInt() and 0xFF) shl 16) or ((body[1].toInt() and 0xFF) shl 8) or
                                (body[2].toInt() and 0xFF)
                        kind == 0x58 && ln >= 2 && meter == null ->
                            meter = (body[0].toInt() and 0xFF) to (1 shl (body[1].toInt() and 0x7F))
                        kind == 0x03 && name.isEmpty() ->
                            name = body.toString(Charsets.ISO_8859_1).trim()
                        kind == 0x2F -> return@repeat
                    }
                    continue
                }
                if (c == 0xF0 || c == 0xF7) {
                    val (ln, next2) = varlen(trk, i + 1)
                    i = next2 + ln
                    continue
                }
                if (c and 0x80 != 0) {
                    status = c
                    i++
                } else if (status == 0) {
                    throw MidiError("MIDI sem status")
                }
                val kind = status and 0xF0
                val ch = status and 0x0F
                val size = if (kind == 0xC0 || kind == 0xD0) 1 else 2
                if (i + size > trk.size) break
                val a0 = trk[i].toInt() and 0xFF
                val a1 = if (size == 2) trk[i + 1].toInt() and 0xFF else 0
                i += size
                if (kind == 0x90 && size == 2 && a1 > 0) notes += Note(t, ch, a0, a1)
            }
            end = max(end, t)
        }
        return Midi(div, notes, tempo, meter ?: (4 to 4), end, name)
    }

    fun convert(data: ByteArray, kit: String = "acustico", once: Boolean = false, name: String? = null): Pattern {
        val m = read(data)
        if (m.notes.isEmpty()) throw MidiError("o MIDI não tem notas")
        val chans = m.notes.map { it.channel }.toSet()
        val channel = if (9 in chans) 9 else null
        val mapping = KITS[kit] ?: throw MidiError("kit desconhecido")
        val div = m.division
        val hits = HashMap<Pair<Int, Int>, Int>()
        val dropped = HashMap<Int, Int>()
        for (n in m.notes) {
            if (channel != null && n.channel != channel) continue
            val sound = mapping[n.note]
            if (sound == null) {
                dropped[n.note] = (dropped[n.note] ?: 0) + 1
                continue
            }
            val tick = (n.tick * TICKS + div / 2) / div
            val v = max(1, minOf(127, (n.velocity * sound.second).roundToInt()))
            val key = tick to sound.first
            hits[key] = max(hits[key] ?: 0, v)
        }
        if (hits.isEmpty()) throw MidiError("nenhuma nota de bateria que o pedal toca (${describe(dropped)})")
        val (num, den) = m.meter
        val bar = max(1, num * TICKS * 4 / den)
        val last = hits.keys.maxOf { it.first }
        var length = max(last + 1, (m.end * TICKS + div / 2) / div)
        length = ((length + bar - 1) / bar) * bar
        var cut = 0
        var events = events(hits, length, once)
        while (events.size > MAX_EVENTS && length > bar) {
            length -= bar
            cut++
            events = events(hits.filterKeys { it.first < length }, length, once)
        }
        if (events.size > MAX_EVENTS) throw MidiError("um compasso passa de $MAX_EVENTS eventos")
        var bpm = if (m.tempo != null) (60e6 / m.tempo).roundToInt() else 0
        if (bpm !in 40..300) bpm = 0
        return Pattern(
            events = events, bpm = bpm, bars = length / bar, beats = length.toDouble() / TICKS,
            hits = hits.keys.count { it.first < length }, dropped = dropped, channel = channel, cut = cut,
            name = cleanName(name ?: m.name.ifBlank { "MIDI" }), once = once, kit = kit,
        )
    }

    private fun events(hits: Map<Pair<Int, Int>, Int>, length: Int, once: Boolean): List<Int> {
        val ev = mutableListOf<Int>()
        var now = 0
        for (tick in hits.keys.map { it.first }.distinct().sorted()) {
            ev += waits(tick - now)
            now = tick
            for ((t, s) in hits.keys.filter { it.first == tick }.sortedWith(compareBy({ it.first }, { it.second }))) {
                ev += HIT or (s shl 8) or (hits[t to s] ?: 0)
            }
        }
        ev += waits(length - now)
        ev += if (once) END else LOOP
        return ev
    }

    private fun waits(n0: Int): List<Int> {
        val out = mutableListOf<Int>()
        var n = n0
        while (n > 0) {
            val w = minOf(n, MAX_WAIT)
            out += w
            n -= w
        }
        return out
    }

    fun cleanName(s0: String): String {
        var s = Normalizer.normalize(s0, Normalizer.Form.NFKD)
            .filter { it.code < 128 }.uppercase()
        s = s.replace(Regex("[^A-Z0-9 .,+\\-#/()&]"), " ")
        s = s.replace(Regex("\\s+"), " ").trim().take(NAME_LEN).trim()
        return s.ifEmpty { "MIDI" }
    }

    fun nameFromPath(path: String): String {
        val base = path.substringAfterLast('/').substringBeforeLast('.')
        return cleanName(base.replace('_', ' '))
    }

    fun describe(dropped: Map<Int, Int>): String =
        if (dropped.isEmpty()) "nada"
        else dropped.entries.sortedBy { it.key }.joinToString(", ") { (n, c) ->
            "${DROPPED_NAMES[n] ?: "nota $n"} ×$c"
        }

    fun record(pattern: Pattern, name: String? = null): ByteArray =
        DrumCodec.record(pattern.bpm, name ?: pattern.name, pattern.once, pattern.events.toIntArray())

    fun roll(events: List<Int>): DrumCodec.Roll = DrumCodec.roll(events)

    fun summary(p: Pattern): Map<String, Any> = mapOf(
        "name" to p.name, "bpm" to p.bpm, "bars" to p.bars, "beats" to p.beats,
        "seconds" to p.beats * 60.0 / (if (p.bpm > 0) p.bpm else 120),
        "notes" to p.hits, "events" to p.events.size,
        "dropped" to describe(p.dropped), "cut" to p.cut, "all_channels" to (p.channel == null),
        "once" to p.once, "kit" to p.kit,
    )
}
