package com.pedrocamargo.waveod

import com.pedrocamargo.waveod.i18n.AppStrings
import com.pedrocamargo.waveod.i18n.Lang
import org.junit.Assert.assertEquals
import org.junit.Test

class AppLangValuesTest {
    @Test fun englishHasThePresetsChips() {
        assertEquals("Global controls", AppStrings.get(Lang.EN, "presets.controls_global"))
        assertEquals("Data", AppStrings.get(Lang.EN, "presets.data"))
        assertEquals("Favorites", AppStrings.get(Lang.EN, "presets.favorites"))
    }
}
