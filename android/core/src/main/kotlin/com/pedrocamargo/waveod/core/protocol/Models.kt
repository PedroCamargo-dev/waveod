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
