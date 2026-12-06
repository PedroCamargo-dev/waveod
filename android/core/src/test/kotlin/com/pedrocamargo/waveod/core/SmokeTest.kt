package com.pedrocamargo.waveod.core

import org.junit.Assert.assertEquals
import org.junit.Test

class SmokeTest {
    @Test fun coreRuns() = assertEquals("0.1", Smoke.VERSION)
}
