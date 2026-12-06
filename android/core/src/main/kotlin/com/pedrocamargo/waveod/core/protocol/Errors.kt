package com.pedrocamargo.waveod.core.protocol

open class PedalError(message: String) : RuntimeException(message)

/** no answer in group 0xF: the pedal runs another firmware, or is still booting */
class NotWaveod(message: String) : PedalError(message)
