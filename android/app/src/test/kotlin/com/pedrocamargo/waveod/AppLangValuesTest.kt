package com.pedrocamargo.waveod

import com.pedrocamargo.waveod.i18n.AppStrings
import com.pedrocamargo.waveod.i18n.Lang
import com.pedrocamargo.waveod.i18n.Tr
import org.junit.Assert.assertEquals
import org.junit.Test

class AppLangValuesTest {
    @Test fun englishHasThePresetsChips() {
        assertEquals("Global controls", AppStrings.get(Lang.EN, "presets.controls_global"))
        assertEquals("Data", AppStrings.get(Lang.EN, "presets.data"))
        assertEquals("Favorites", AppStrings.get(Lang.EN, "presets.favorites"))
    }

    @Test fun theCapturesTabIsInEveryLanguage() {
        assertEquals("CAPTURES", AppStrings.get(Lang.EN, "tab.captures"))
        assertEquals("CAPTURAS", AppStrings.get(Lang.PT, "tab.captures"))
        assertEquals("CAPTURAS", AppStrings.get(Lang.ES, "tab.captures"))
        assertEquals("CAPTURES", AppStrings.get(Lang.DE, "tab.captures"))
        assertEquals("CATTURE", AppStrings.get(Lang.IT, "tab.captures"))
        assertEquals("Captures", AppStrings.get(Lang.EN, "title.captures"))
        assertEquals("Capturas", AppStrings.get(Lang.PT, "title.captures"))
        assertEquals("Catture", AppStrings.get(Lang.IT, "title.captures"))
    }

    @Test fun theCaptureModesSpeakTheAppLanguage() {
        assertEquals("Guitar / acoustic", Tr.text(Lang.EN, "Guitarra / violão"))
        assertEquals("Guitarra / acústica", Tr.text(Lang.ES, "Guitarra / violão"))
        assertEquals("Gitarre / Akustik", Tr.text(Lang.DE, "Guitarra / violão"))
        assertEquals("Chitarra / acustica", Tr.text(Lang.IT, "Guitarra / violão"))
        assertEquals("Rename", Tr.text(Lang.EN, "Renomear"))
        assertEquals("Delete capture", Tr.text(Lang.EN, "Apagar captura"))
    }
}
