package com.pedrocamargo.waveod.core.transport

/** the MIDI device failed while sending/receiving (cable removed, device reset): the link is gone */
class PortError(message: String, cause: Throwable? = null) : RuntimeException(message, cause)
