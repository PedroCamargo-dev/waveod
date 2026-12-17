package com.pedrocamargo.waveod.i18n

import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test

class AppLangTest {
    @Test fun everyLanguageHasEveryKeyAndNoBlankText() {
        val keys = AppStrings.keys
        assertTrue("the catalog should have the app's shell texts", keys.size >= 50)
        Lang.entries.forEach { lang ->
            assertEquals("$lang is missing keys", keys, AppStrings.catalog(lang).keys)
            AppStrings.catalog(lang).forEach { (k, v) ->
                assertTrue("$lang/$k is blank", v.isNotBlank())
            }
        }
    }

    @Test fun theFiveLanguagesAreTheSharedCatalogOnes() {
        assertEquals(listOf("en", "pt-BR", "es", "de", "it"), Lang.entries.map { it.code })
    }

    @Test fun everySourceTextHasTheFourTargetLanguages() {
        assertTrue("the source catalog should have the screens' texts", Tr.keys.size >= 140)
        Tr.keys.forEach { pt ->
            Lang.entries.filter { it != Lang.PT }.forEach { lang ->
                val value = Tr.text(lang, pt)
                assertTrue("$lang is missing $pt", value != null && value.isNotBlank())
            }
        }
    }

    @Test fun formattedTextsKeepTheirPlaceholders() {
        assertEquals("12 presets", AppStrings.get(Lang.EN, "presets.count").format(12))
        assertEquals("10 blocos · Série", AppStrings.get(Lang.PT, "panel.blocks").format(10, "Série"))
    }

    @Test fun languageTagsFindTheirCatalogLanguage() {
        assertEquals(Lang.PT, AppLang.forCode("pt"))
        assertEquals(Lang.PT, AppLang.forCode("pt-BR"))
        assertEquals(Lang.EN, AppLang.forCode("en-US"))
        assertEquals(Lang.DE, AppLang.forCode("de-AT"))
        assertEquals(null, AppLang.forCode("xx"))
        assertEquals(null, AppLang.forCode(null))
        assertEquals(null, AppLang.forCode("  "))
    }
}
