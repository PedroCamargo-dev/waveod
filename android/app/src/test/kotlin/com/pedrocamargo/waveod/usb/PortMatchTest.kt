package com.pedrocamargo.waveod.usb

import com.pedrocamargo.waveod.core.link.PortMatch
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

class PortMatchTest {
    @Test fun portNamesMatchThePedalHints() {
        assertTrue(PortMatch.isPedal("Matribox II Pro"))
        assertTrue(PortMatch.isPedal("QME-200"))
        assertTrue(PortMatch.isPedal("Sonicake QME"))
        assertFalse(PortMatch.isPedal("Piano"))
    }
}
