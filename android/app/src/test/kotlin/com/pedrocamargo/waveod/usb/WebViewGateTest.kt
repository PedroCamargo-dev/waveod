package com.pedrocamargo.waveod.usb

import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

class WebViewGateTest {
    @Test fun supportedAtOneHundredFiveOrNewer() {
        assertTrue(WebViewGate.supported("105.0.5195.79"))
        assertTrue(WebViewGate.supported("140.0.1"))
        assertFalse(WebViewGate.supported("104.0.5112.99"))
        assertFalse(WebViewGate.supported(null))
        assertFalse(WebViewGate.supported("not a version"))
    }
}
