package com.pedrocamargo.waveod.core.link

import kotlinx.serialization.Serializable

@Serializable data class LinkStatus(
    val phase: String,
    val message: String = "",
    val code: String = "",
    val transport: String = "usb",
    val attempts: Int = 0,
    val connections: Int = 0,
    val name: String = "",
    val version: String = "",
    val protocol: Int = 0,
)
