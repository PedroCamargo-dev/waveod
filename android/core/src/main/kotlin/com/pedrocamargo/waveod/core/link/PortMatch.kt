package com.pedrocamargo.waveod.core.link

object PortMatch {
    private val HINTS = listOf("matribox", "qme", "sonicake")

    fun isPedal(name: String): Boolean {
        val n = name.lowercase()
        return HINTS.any { n.contains(it) }
    }
}
