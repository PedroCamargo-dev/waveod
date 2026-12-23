@file:OptIn(kotlinx.serialization.ExperimentalSerializationApi::class)

package com.pedrocamargo.waveod.core.protocol

import kotlinx.serialization.Serializable

@Serializable data class StoreInfo(val sectors: Long, val used: Long, val free: Long, val live: Long)

@Serializable data class PedalInfo(
    val protocol: Int,
    val presets: Int,
    val active: Int,
    val modified: Boolean,
    val store: StoreInfo,
    val version: String,
)

@Serializable data class PresetEntry(
    val index: Int,
    val origin: Int,
    val place: Int,
    val name: String,
    val active: Boolean,
)

@Serializable data class Route(val mode: Int, val split: Int, val merge: Int, val joints: List<Int>)

@Serializable data class Scene(val active: Int, val editing: Boolean, val names: List<String>)

@Serializable data class RigBlock(
    val slot: Int, val on: Boolean, val menu: Int, val index: Int, val id: Long, val cell: Int,
    val kind: String, val params: Int, val name: String, val type: String,
)

@Serializable data class LaneIn(val kind: Int, val row: Int, val col: Int, val level: Int)

@Serializable data class LaneOut(val kind: Int, val row: Int, val col: Int, val level: Int, val pan: Int)

/** the row's ends that do something now (the in/out level and the pan) */
@Serializable data class LaneLive(
    @kotlinx.serialization.SerialName("in") val inEnd: Boolean, val out: Boolean, val pan: Boolean,
)

/** one of the routing's rows (protocol 18): what it starts from and ends in, both stored and resolved */
@Serializable data class LaneRow(
    @kotlinx.serialization.SerialName("in") val inEnd: LaneIn,
    @kotlinx.serialization.SerialName("out") val outEnd: LaneOut,
    val src: Int, val srow: Int, val scol: Int, val dst: Int, val drow: Int, val dcol: Int,
    val live: LaneLive,
)

@Serializable data class Lanes(
    val rows: Int, val holds: Boolean, val cols: Int, val row: List<LaneRow>, val joint3: List<Int>,
    val cells: List<Int>,
)

@Serializable data class RigScenes(
    val on: List<Int>,
    val params: List<SceneParam>,
)

@Serializable data class SceneParam(val slot: Int, val knob: Int, val values: List<Float>)

@Serializable data class Rig(
    val gen: Long, val loads: Long, val index: Int, val dirty: Boolean, val volume: Int, val tempo: Int,
    val route: Route, val scene: Scene, val name: String, val order: List<Int>, val blocks: List<RigBlock>,
    val bpm: Int = 0,
    @kotlinx.serialization.EncodeDefault
    @kotlinx.serialization.SerialName("global_tempo") val globalTempo: Int = 0,
    val lanes: Lanes? = null, val scenes: RigScenes? = null,
)

@Serializable data class Param(
    val k: Int, val knob: Int, val synced: Boolean, val scene: Boolean, val min: Float, val max: Float,
    val step: Float, val default: Float, val value: Float, val name: String, val text: String,
    val options: List<String>,
)

@Serializable data class CatalogItem(val index: Int, val id: Long, val kind: String, val name: String, val type: String)

@Serializable data class EditResult(val result: Int, val gen: Long, val param: Param? = null)
