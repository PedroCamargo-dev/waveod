package com.pedrocamargo.waveod.core.protocol

/**
 * The GLOBAL screen's settings as the pedal shows them (studio/ui/src/lib/globalset.ts and
 * src/ui/screens/scr_settings.c): the cards, the rows and the meaning of each value.
 */
object GlobalSet {
    sealed interface Ctl {
        data class Choice(val options: List<String>) : Ctl
        data class Switch(val on: String, val off: String) : Ctl
        data class Range(val unit: String = "", val signed: Boolean = false) : Ctl
        data class Picker(val options: List<Pair<Int, String>>) : Ctl
        data object Tempo : Ctl
        data class Exp(val pedal: Int) : Ctl
    }

    data class Row(val name: String, val title: String, val ctl: Ctl, val hint: String? = null)
    data class Card(val id: String, val title: String, val rows: List<Row>)

    val EXT_FUNCTIONS: List<Pair<Int, String>> = listOf(
        0 to "—", 8 to "Tap", 7 to "Afinador", 5 to "Looper", 6 to "Bateria",
        19 to "Bat. anterior", 18 to "Bat. próxima", 12 to "Preset −", 11 to "Preset +",
        10 to "Banco −", 9 to "Banco +", 13 to "PRESET A", 14 to "PRESET B", 15 to "PRESET C",
        16 to "PRESET D", 1 to "CTRL 1", 2 to "CTRL 2", 3 to "CTRL 3", 4 to "CTRL 4", 21 to "CTRL 5",
        22 to "CTRL 6", 20 to "EXP A/B", 23 to "Modo",
    )

    val CHANNELS: List<Pair<Int, String>> = listOf(0 to "OMNI") +
        (1..16).map { it to it.toString() }

    val LANGUAGES = listOf("English", "Português (Brasil)", "Español", "Deutsch", "Italiano")

    private fun row(name: String, title: String, ctl: Ctl, hint: String? = null) = Row(name, title, ctl, hint)

    val CARDS: List<Card> = listOf(
        Card("io", "Entradas e saídas", listOf(
            row("input_mode", "Entrada", Ctl.Choice(listOf("Acústico", "Guitarra", "Line"))),
            row("input_level", "Nível de entrada", Ctl.Range("dB", signed = true)),
            row("cabs", "Saídas de gabinete", Ctl.Choice(listOf("L+R", "R", "L", "Nenhum")),
                "Para onde vão os gabinetes quando há dois"),
            row("aux", "Auxiliar", Ctl.Range()),
        )),
        Card("volumes", "Volumes", listOf(
            row("vol_return", "FX return", Ctl.Range()),
            row("vol_out_l", "Saída L", Ctl.Range()),
            row("vol_out_r", "Saída R", Ctl.Range()),
            row("vol_send", "FX send", Ctl.Range()),
            row("master_out", "O MASTER controla", Ctl.Picker(listOf(
                4 to "L = R", 0 to "L + R", 1 to "L", 2 to "R", 3 to "FX send",
            )), "L = R (como o pedal vem): Saída L e Saída R no nível do knob. L + R: cada uma também no seu " +
                "volume daqui, o knob mantendo a proporção entre elas. Ou uma saída sozinha: as outras passam a " +
                "seguir só o volume daqui. Trocar não muda o nível de nenhuma saída: o knob espera ser girado " +
                "até o nível delas."),
        )),
        Card("tuner", "Afinador", listOf(
            row("a4", "Referência", Ctl.Range("Hz")),
            row("tuner_mute", "Saída", Ctl.Switch("Mutada", "Ligada")),
            row("tuner_strobe", "Mostrador", Ctl.Choice(listOf("Agulha", "Strobe", "Poly"))),
        )),
        Card("usb", "USB", listOf(
            row("usb_mode", "Modo", Ctl.Choice(listOf("6 In / 4 Out", "2 In / 2 Out")),
                "6/4 é o que o reamp e o level precisam"),
            row("usb_rec", "Gravação", Ctl.Range("dB", signed = true)),
            row("usb_mon", "Monitor", Ctl.Range("dB", signed = true)),
            row("usb_wet", "Retorno", Ctl.Choice(listOf("DD", "PD", "DP", "PP"))),
            row("usb_aux", "Auxiliar", Ctl.Switch("Ligado", "Desligado")),
        )),
        Card("jack", "Jack e pedais", listOf(
            row("exp2_jack", "Jack EXP 2", Ctl.Choice(listOf("Pedal", "FS1", "FS2"))),
            row("ext1", "FS1", Ctl.Picker(EXT_FUNCTIONS)),
            row("ext2", "FS2", Ctl.Picker(EXT_FUNCTIONS)),
        )),
        Card("midi", "MIDI", listOf(
            row("midi_source", "Entrada", Ctl.Choice(listOf("Só TRS", "Só USB", "TRS + USB"))),
            row("midi_trs", "Canal TRS", Ctl.Picker(CHANNELS)),
            row("midi_usb", "Canal USB", Ctl.Picker(CHANNELS)),
            row("clock_source", "Relógio", Ctl.Picker(listOf(
                0 to "Interno", 1 to "TRS", 2 to "USB", 3 to "Externo", 4 to "Ambos",
            ))),
            row("clock_out", "Saída de relógio", Ctl.Choice(listOf("Desligado", "TRS", "USB", "TRS + USB"))),
        )),
        Card("presets", "Presets", listOf(
            row("tempo", "Tempo", Ctl.Tempo, "0 = segue o preset"),
            row("spill", "Spillover", Ctl.Choice(listOf("Desligado", "Até 2 s", "Até 5 s", "Até 10 s", "Até 20 s")),
                "O quanto o delay e o reverb continuam ao trocar de preset"),
            row("scene_manual", "Knobs das cenas", Ctl.Switch("Manual", "Automático")),
            row("cab_original", "Motor de gabinete", Ctl.Switch("Original", "waveod")),
            row("bank_select", "Seleção de banco", Ctl.Choice(listOf("Esperar", "Imediato")),
                "Esperar abre a tela BANK; Imediato carrega o preset do banco na hora"),
        )),
        Card("screen", "Tela", listOf(
            row("brightness", "Brilho", Ctl.Range("%")),
            row("boot_anim_off", "Animação de inicialização", Ctl.Switch("Sem animação", "Com animação")),
            row("stomp_view", "Tela Stomp", Ctl.Choice(listOf("Cartões", "Cartões + selos", "Cadeia"))),
            row("standby", "Desligar a tela", Ctl.Picker(listOf(
                0 to "Nunca", 60 to "1 min", 300 to "5 min", 600 to "10 min", 1800 to "30 min", 3600 to "1 hora",
            )), "Sem tocar em nada por esse tempo, o backlight apaga"),
            row("cursor", "Cursor", Ctl.Switch("Ligado", "Desligado")),
            row("language", "Idioma do pedal", Ctl.Choice(LANGUAGES)),
        )),
        Card("system", "Sistema", listOf(
            row("cpu_temp", "Temperatura da CPU", Ctl.Range("°C")),
            row("cpu_temp_max", "Máxima desde o boot", Ctl.Range("°C")),
            row("cpu_temp_min", "Mínima desde o boot", Ctl.Range("°C")),
        )),
        Card("exp", "Pedais de expressão", listOf(
            row("exp1", "EXP 1", Ctl.Exp(1)),
            row("exp2", "EXP 2", Ctl.Exp(2)),
        )),
    )

    /** an output at MASTER's level only (enum master_out: 0 L + R, 1 L, 2 R, 3 Send, 4 L = R): the pedal shows
     *  the knob's level there and refuses a change (model/io_volume.c, knob_only) */
    fun knobOnly(name: String, masterOut: Int?): Boolean {
        val on = mapOf(1 to listOf("vol_out_l"), 2 to listOf("vol_out_r"), 3 to listOf("vol_send"),
            4 to listOf("vol_out_l", "vol_out_r"))
        return masterOut != null && on[masterOut]?.contains(name) == true
    }

    /** the value the pedal reports as a float, or null when this setting is not on it */
    fun value(settings: kotlinx.serialization.json.JsonObject, name: String): Float? =
        (settings[name] as? kotlinx.serialization.json.JsonObject)
            ?.let { (it["value"] as? kotlinx.serialization.json.JsonPrimitive)?.content?.toFloatOrNull() }

    /** the row's value in the pedal's words */
    fun text(settings: kotlinx.serialization.json.JsonObject, r: Row): String {
        val v = value(settings, r.name) ?: return "—"
        fun n() = v.toInt().toString()
        return when (val c = r.ctl) {
            is Ctl.Choice -> c.options.getOrNull(v.toInt()) ?: n()
            is Ctl.Switch -> if (v > 0.5f) c.on else c.off
            is Ctl.Picker -> c.options.firstOrNull { it.first == v.toInt() }?.second ?: n()
            is Ctl.Range -> (if (c.signed && v > 0) "+" else "") +
                (if (v == v.toInt().toFloat()) v.toInt().toString() else "%.1f".format(v)) +
                (if (c.unit.isNotEmpty()) " ${c.unit}" else "")
            Ctl.Tempo -> if (v <= 0f) "Desligado" else "${v.toInt()} BPM"
            is Ctl.Exp -> {
                val lo = value(settings, "exp${c.pedal}_min")?.toInt() ?: 0
                val hi = value(settings, "exp${c.pedal}_max")?.toInt() ?: 0
                "$lo – $hi"
            }
        }
    }
}
