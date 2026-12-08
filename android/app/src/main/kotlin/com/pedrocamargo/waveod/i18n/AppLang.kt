package com.pedrocamargo.waveod.i18n

import android.content.Context
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue

/** The five languages of the shared waveod catalog (i18n/ at the repository root). */
enum class Lang(val code: String, val label: String) {
    EN("en", "English"),
    PT("pt-BR", "Português (Brasil)"),
    ES("es", "Español"),
    DE("de", "Deutsch"),
    IT("it", "Italiano"),
}

/**
 * The app's language: the system's by default, or one chosen in the top bar and kept in the app's prefs. The pedal's
 * own texts (parameter names, the pedal language) come from the pedal and follow its GLOBAL setting.
 */
object AppLang {
    private const val PREFS = "waveod"
    private const val KEY = "language"

    var choice by mutableStateOf<Lang?>(null)       // null: follow the system
        private set
    var lang by mutableStateOf(systemLang())
        private set

    fun load(context: Context) {
        val saved = context.getSharedPreferences(PREFS, Context.MODE_PRIVATE).getString(KEY, null)
        choice = Lang.entries.firstOrNull { it.code == saved }
        lang = choice ?: systemLang(context)
    }

    fun set(context: Context, value: Lang?) {
        choice = value
        lang = value ?: systemLang(context)
        context.getSharedPreferences(PREFS, Context.MODE_PRIVATE).edit()
            .putString(KEY, value?.code).apply()
    }

    /** the catalog's language for the device's tag (pt -> pt-BR), English when none matches */
    fun systemLang(context: Context? = null): Lang {
        val tags = buildList {
            context?.resources?.configuration?.locales?.let { locales ->
                for (i in 0 until locales.size()) add(locales[i].toLanguageTag())
            }
            java.util.Locale.getDefault()?.toLanguageTag()?.let { add(it) }
        }
        for (tag in tags) {
            val t = tag.lowercase()
            Lang.entries.firstOrNull { it.code.lowercase() == t }?.let { return it }
            Lang.entries.firstOrNull { it.code.lowercase().substringBefore('-') == t.substringBefore('-') }?.let { return it }
        }
        return Lang.EN
    }
}

/** a text of the app's own interface (the shell, the headers, the panels), in the chosen language */
fun t(key: String): String = AppStrings.get(AppLang.lang, key)

object AppStrings {
    private val strings: Map<Lang, Map<String, String>> = mapOf(
        Lang.EN to mapOf(
            "tab.grade" to "GRID", "tab.presets" to "PRESETS", "tab.effects" to "EFFECTS", "tab.nam" to "NAM",
            "tab.irs" to "IRS", "tab.drums" to "DRUMS", "tab.global" to "GLOBAL", "tab.perf" to "PERF.",
            "tab.pedal" to "PEDAL",
            "title.grade" to "Chain", "title.presets" to "Presets", "title.effects" to "Effects",
            "title.nam" to "NAM / Clone", "title.irs" to "IRs", "title.drums" to "Drums",
            "title.global" to "Global", "title.controls" to "Controls", "title.perf" to "Performance",
            "title.pedal" to "Pedal", "title.update" to "Update the app", "title.language" to "Language",
            "subtitle.global" to "Pedal settings and global EQ",
            "presets.count" to "%d presets",
            "bar.save" to "Save", "bar.block" to "Block", "bar.swap" to "Swap", "bar.controls" to "Controls…",
            "panel.blocks" to "%d blocks · %s", "panel.hint" to "Tap a block to see and turn its knobs",
            "param.mic" to "Mic…", "param.on" to "ON", "param.off" to "OFF",
            "controls.grabar" to "Write", "controls.reler" to "Reload", "controls.new" to "New link",
            "controls.mods" to "Modulators…", "controls.keys" to "Keys and LEDs…", "controls.back" to "Back",
            "common.close" to "Close", "common.cancel" to "Cancel", "common.add" to "Add",
            "common.save" to "Save", "common.back" to "Back", "common.details" to "Details…",
            "common.load" to "Load", "common.rename" to "Rename", "common.duplicate" to "Duplicate",
            "update.checking" to "Checking the releases…", "update.none" to "You are on the newest version.",
            "update.download" to "Download and install", "update.notes" to "The APK is verified by SHA-256.",
            "update.menu" to "Update app", "language.system" to "System",
            "routing.serie" to "Series", "routing.paralelo" to "Parallel", "routing.dual" to "Dual L/R",
        ),
        Lang.PT to mapOf(
            "tab.grade" to "GRADE", "tab.presets" to "PRESETS", "tab.effects" to "EFEITOS", "tab.nam" to "NAM",
            "tab.irs" to "IRS", "tab.drums" to "BATERIA", "tab.global" to "GLOBAL", "tab.perf" to "DESEMP.",
            "tab.pedal" to "PEDAL",
            "title.grade" to "Grade", "title.presets" to "Presets", "title.effects" to "Efeitos",
            "title.nam" to "NAM / Clone", "title.irs" to "IRs", "title.drums" to "Bateria",
            "title.global" to "Global", "title.controls" to "Controles", "title.perf" to "Desempenho",
            "title.pedal" to "Pedal", "title.update" to "Atualizar o app", "title.language" to "Idioma",
            "subtitle.global" to "Ajustes do pedal e EQ global",
            "presets.count" to "%d presets",
            "bar.save" to "Salvar", "bar.block" to "Bloco", "bar.swap" to "Trocar", "bar.controls" to "Controles…",
            "panel.blocks" to "%d blocos · %s", "panel.hint" to "Toque num bloco para ver e girar os knobs",
            "param.mic" to "Microfone…", "param.on" to "ON", "param.off" to "OFF",
            "controls.grabar" to "Gravar", "controls.reler" to "Reler", "controls.new" to "Nova ligação",
            "controls.mods" to "Moduladores…", "controls.keys" to "Teclas e LEDs…", "controls.back" to "Voltar",
            "common.close" to "Fechar", "common.cancel" to "Cancelar", "common.add" to "Adicionar",
            "common.save" to "Salvar", "common.back" to "Voltar", "common.details" to "Detalhes…",
            "common.load" to "Carregar", "common.rename" to "Renomear", "common.duplicate" to "Duplicar",
            "update.checking" to "Consultando as releases…", "update.none" to "Você já está na versão mais nova.",
            "update.download" to "Baixar e instalar", "update.notes" to "O APK é conferido pelo SHA-256.",
            "update.menu" to "Atualizar app", "language.system" to "Sistema",
            "routing.serie" to "Série", "routing.paralelo" to "Paralelo", "routing.dual" to "Dual L/R",
        ),
        Lang.ES to mapOf(
            "tab.grade" to "CADENA", "tab.presets" to "PRESETS", "tab.effects" to "EFECTOS", "tab.nam" to "NAM",
            "tab.irs" to "IRS", "tab.drums" to "BATERÍA", "tab.global" to "GLOBAL", "tab.perf" to "REND.",
            "tab.pedal" to "PEDAL",
            "title.grade" to "Cadena", "title.presets" to "Presets", "title.effects" to "Efectos",
            "title.nam" to "NAM / Clone", "title.irs" to "IRs", "title.drums" to "Batería",
            "title.global" to "Global", "title.controls" to "Controles", "title.perf" to "Rendimiento",
            "title.pedal" to "Pedal", "title.update" to "Actualizar la app", "title.language" to "Idioma",
            "subtitle.global" to "Ajustes del pedal y EQ global",
            "presets.count" to "%d presets",
            "bar.save" to "Guardar", "bar.block" to "Bloque", "bar.swap" to "Cambiar", "bar.controls" to "Controles…",
            "panel.blocks" to "%d bloques · %s", "panel.hint" to "Toca un bloque para ver y girar sus mandos",
            "param.mic" to "Micrófono…", "param.on" to "ON", "param.off" to "OFF",
            "controls.grabar" to "Grabar", "controls.reler" to "Recargar", "controls.new" to "Nuevo enlace",
            "controls.mods" to "Moduladores…", "controls.keys" to "Teclas y LEDs…", "controls.back" to "Volver",
            "common.close" to "Cerrar", "common.cancel" to "Cancelar", "common.add" to "Añadir",
            "common.save" to "Guardar", "common.back" to "Volver", "common.details" to "Detalles…",
            "common.load" to "Cargar", "common.rename" to "Renombrar", "common.duplicate" to "Duplicar",
            "update.checking" to "Consultando las versiones…", "update.none" to "Ya tienes la versión más nueva.",
            "update.download" to "Descargar e instalar", "update.notes" to "El APK se verifica con SHA-256.",
            "update.menu" to "Actualizar la app", "language.system" to "Sistema",
            "routing.serie" to "Serie", "routing.paralelo" to "Paralelo", "routing.dual" to "Dual L/R",
        ),
        Lang.DE to mapOf(
            "tab.grade" to "KETTE", "tab.presets" to "PRESETS", "tab.effects" to "EFFEKTE", "tab.nam" to "NAM",
            "tab.irs" to "IRS", "tab.drums" to "DRUMS", "tab.global" to "GLOBAL", "tab.perf" to "LEIST.",
            "tab.pedal" to "PEDAL",
            "title.grade" to "Kette", "title.presets" to "Presets", "title.effects" to "Effekte",
            "title.nam" to "NAM / Clone", "title.irs" to "IRs", "title.drums" to "Drums",
            "title.global" to "Global", "title.controls" to "Steuerung", "title.perf" to "Leistung",
            "title.pedal" to "Pedal", "title.update" to "App aktualisieren", "title.language" to "Sprache",
            "subtitle.global" to "Pedal-Einstellungen und globaler EQ",
            "presets.count" to "%d Presets",
            "bar.save" to "Speichern", "bar.block" to "Block", "bar.swap" to "Tauschen", "bar.controls" to "Steuerung…",
            "panel.blocks" to "%d Blöcke · %s", "panel.hint" to "Block antippen, um die Regler zu sehen",
            "param.mic" to "Mikrofon…", "param.on" to "ON", "param.off" to "OFF",
            "controls.grabar" to "Schreiben", "controls.reler" to "Neu laden", "controls.new" to "Neue Zuordnung",
            "controls.mods" to "Modulatoren…", "controls.keys" to "Tasten und LEDs…", "controls.back" to "Zurück",
            "common.close" to "Schließen", "common.cancel" to "Abbrechen", "common.add" to "Hinzufügen",
            "common.save" to "Speichern", "common.back" to "Zurück", "common.details" to "Details…",
            "common.load" to "Laden", "common.rename" to "Umbenennen", "common.duplicate" to "Duplizieren",
            "update.checking" to "Versionen werden geprüft…", "update.none" to "Du hast die neueste Version.",
            "update.download" to "Herunterladen und installieren", "update.notes" to "Das APK wird per SHA-256 geprüft.",
            "update.menu" to "App aktualisieren", "language.system" to "System",
            "routing.serie" to "Serie", "routing.paralelo" to "Parallel", "routing.dual" to "Dual L/R",
        ),
        Lang.IT to mapOf(
            "tab.grade" to "CATENA", "tab.presets" to "PRESET", "tab.effects" to "EFFETTI", "tab.nam" to "NAM",
            "tab.irs" to "IRS", "tab.drums" to "BATTERIA", "tab.global" to "GLOBAL", "tab.perf" to "PREST.",
            "tab.pedal" to "PEDALE",
            "title.grade" to "Catena", "title.presets" to "Preset", "title.effects" to "Effetti",
            "title.nam" to "NAM / Clone", "title.irs" to "IRs", "title.drums" to "Batteria",
            "title.global" to "Global", "title.controls" to "Controlli", "title.perf" to "Prestazioni",
            "title.pedal" to "Pedale", "title.update" to "Aggiorna l'app", "title.language" to "Lingua",
            "subtitle.global" to "Impostazioni del pedale ed EQ globale",
            "presets.count" to "%d preset",
            "bar.save" to "Salva", "bar.block" to "Blocco", "bar.swap" to "Cambia", "bar.controls" to "Controlli…",
            "panel.blocks" to "%d blocchi · %s", "panel.hint" to "Tocca un blocco per vedere e girare le manopole",
            "param.mic" to "Microfono…", "param.on" to "ON", "param.off" to "OFF",
            "controls.grabar" to "Scrivi", "controls.reler" to "Ricarica", "controls.new" to "Nuovo collegamento",
            "controls.mods" to "Modulatori…", "controls.keys" to "Tasti e LED…", "controls.back" to "Indietro",
            "common.close" to "Chiudi", "common.cancel" to "Annulla", "common.add" to "Aggiungi",
            "common.save" to "Salva", "common.back" to "Indietro", "common.details" to "Dettagli…",
            "common.load" to "Carica", "common.rename" to "Rinomina", "common.duplicate" to "Duplica",
            "update.checking" to "Controllo le versioni…", "update.none" to "Hai già la versione più nuova.",
            "update.download" to "Scarica e installa", "update.notes" to "L'APK è verificato con SHA-256.",
            "update.menu" to "Aggiorna l'app", "language.system" to "Sistema",
            "routing.serie" to "Serie", "routing.paralelo" to "Parallelo", "routing.dual" to "Dual L/R",
        ),
    )

    val keys: Set<String> = strings.getValue(Lang.EN).keys

    fun get(lang: Lang, key: String): String =
        strings[lang]?.get(key) ?: strings.getValue(Lang.PT)[key] ?: key

    /** the catalog of a language (the test checks that all five have every key) */
    fun catalog(lang: Lang): Map<String, String> = strings.getValue(lang)
}
