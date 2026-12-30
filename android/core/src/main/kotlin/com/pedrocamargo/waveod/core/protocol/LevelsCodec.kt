package com.pedrocamargo.waveod.core.protocol

import java.nio.ByteBuffer
import java.nio.ByteOrder

/**
 * Protocol 29 (src/editor/wv_levels_msgs.c): what each block of the edited preset does to the level, as the
 * pedal's Levels screen shows it. The answer: {u32 gen, u32 loads, u8 state, u8 scale, u8 flags, u8 columns,
 * f32 input, f32 preset, per column {u8 kind, i8 slot, u8 merge, u8 group, u8 flags, i8 drive, f32 change,
 * f32 input}}.
 *
 * state: 0 nothing played yet, 1 live, 2 held (the last reading stays). scale: the dB the pedal's own chart
 * goes to (12, 18 or 24). flags: 1 = the routing is one of the plain modes. kind: 0 a block, 1 a merge, 2 the
 * outputs. group: 0 none, 1 path A, 2 path B, 3 output L, 4 output R, 5 row 1, 6 row 2, 7 row 3. flags: 1 = on,
 * 2 = change and input hold a reading. drive: the slot of the last drive, amp or capture after this block on its
 * path (-1 = none, or the block is off). change: what the step does to the level, dB. input: the level at its
 * input, dB (a merge: its two strands together; the outputs: what the rows bring).
 */
object LevelsCodec {
    const val HEAD = 20
    const val COL = 14

    const val STATE_NONE = 0
    const val STATE_LIVE = 1
    const val STATE_HELD = 2

    const val KIND_BLOCK = 0
    const val KIND_MIX = 1
    const val KIND_OUT = 2

    data class Column(
        val kind: Int,
        val slot: Int,
        val merge: Int,
        val group: Int,
        val on: Boolean,
        val known: Boolean,
        val drive: Int,
        val changeDb: Float,
        val inputDb: Float,
    )

    data class Reading(
        val gen: Long,
        val loads: Long,
        val state: Int,
        val scale: Int,
        val plain: Boolean,
        val inputDb: Float,
        val presetDb: Float,
        val columns: List<Column>,
    )

    fun decode(r: ByteArray): Reading {
        if (r.size < HEAD) throw PedalError("levels answer is cut")
        val b = ByteBuffer.wrap(r).order(ByteOrder.LITTLE_ENDIAN)
        val gen = b.getInt(0).toLong() and 0xFFFF_FFFFL
        val loads = b.getInt(4).toLong() and 0xFFFF_FFFFL
        val state = b.get(8).toInt() and 0xFF
        val scale = b.get(9).toInt() and 0xFF
        val plain = b.get(10).toInt() != 0
        val count = b.get(11).toInt() and 0xFF
        val inputDb = b.getFloat(12)
        val presetDb = b.getFloat(16)
        val columns = mutableListOf<Column>()
        var at = HEAD
        for (i in 0 until count) {
            if (at + COL > r.size) break
            val kind = b.get(at).toInt() and 0xFF
            val slot = b.get(at + 1).toInt()
            val merge = b.get(at + 2).toInt() and 0xFF
            val group = b.get(at + 3).toInt() and 0xFF
            val flags = b.get(at + 4).toInt() and 0xFF
            val drive = b.get(at + 5).toInt()
            val changeDb = b.getFloat(at + 6)
            val inputDbCol = b.getFloat(at + 10)
            columns += Column(
                kind = kind,
                slot = slot,
                merge = merge,
                group = group,
                on = flags and 1 != 0,
                known = flags and 2 != 0,
                drive = drive,
                changeDb = changeDb,
                inputDb = inputDbCol,
            )
            at += COL
        }
        return Reading(gen, loads, state, scale, plain, inputDb, presetDb, columns)
    }
}
