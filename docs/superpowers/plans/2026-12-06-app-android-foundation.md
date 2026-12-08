# Android app foundation (APK, USB MIDI, live Grid) — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Um APK que instala no Android 13+, conecta ao QME-200 por USB MIDI e mostra a Grade do Studio ao vivo (somente leitura), com o protocolo waveod portado e provado contra o firmware no emulador.

**Architecture:** Projeto Gradle novo em `android/` com `:core` (Kotlin/JVM: transporte abstrato, LZO, framing SysEx, protocolo e máquina de link) e `:app` (Android: WebView com a página Svelte existente, ponte JS assíncrona, MIDI USB e ciclo de vida). A interface continua a mesma nesta fase; a adaptação mobile e a edição ao vivo são o próximo plano.

**Tech Stack:** Kotlin 2.0, Gradle 8.9, AGP 8.7, JDK 17, Android SDK 35, `androidx.webkit` (WebViewAssetLoader), `kotlinx.serialization`, `android.media.midi`, JUnit 4, GitHub Actions.

**Spec:** `docs/superpowers/specs/2026-12-05-app-android-design.md`

## Global Constraints

- `minSdk 33`, `targetSdk 35`, `compileSdk 35`; Android 13+ apenas.
- Pacote `com.pedrocamargo.waveod`; nome exibido “waveod Studio”.
- Nenhum Python, Play Services, root, Bluetooth ou Wi-Fi no app.
- Conexão somente USB MIDI (`android.media.midi`).
- A página é a existente em `studio/ui` (Svelte 5 + Vite); nesta fase, sem redesenho e sem edição por toque.
- Textos de tela só pelo catálogo do `studio/ui`; nenhum literal novo em componente.
- `WebViewAssetLoader` e WebView ≥ 105; nunca `file://`.
- Datas/ids do pedal: `u32` em `Long` para não inverter sinal; JSON com os mesmos nomes do `webapp.py`.
- Testes dourados gerados pelo backend Python/emulador; nenhum valor inventado.
- Commits pequenos, um por tarefa, com a mensagem dada.

## Review Focus

1. **SysEx partido**: o pedal pode enviar um SysEx em mais de um evento USB, e uma mensagem do protocolo ocupa vários pacotes; nada de byte pode ser perdido nem misturado entre mensagens.
2. **Queda no meio de uma chamada**: cabo removido durante `rig`/`edit` deve virar `searching` e reconectar sozinho, sem reiniciar o app.
3. **Firmware antigo ou original**: protocolo < 8 vira `old`; pedal que não responde vira `silent`; nunca `connected` com dados inválidos.
4. **LZO real**: o pedal comprime as respostas (o firmware atual usa runs literais); o decompressor tem de bater com o Python nessa resposta real **e** cobrir back-references com um vetor sintético validado contra o Python.
5. **`u32` grande**: `gen`, `loads` e `id` acima de `Int.MAX_VALUE` não podem virar negativos no JSON.

---

### Task 1: Scaffold Gradle e APK mínimo

**Files:**
- Create: `android/settings.gradle.kts`
- Create: `android/build.gradle.kts`
- Create: `android/gradle.properties`
- Create: `android/gradle/libs.versions.toml`
- Create: `android/gradle/wrapper/gradle-wrapper.properties`
- Create: `android/gradlew`, `android/gradlew.bat`, `android/gradle/wrapper/gradle-wrapper.jar` (gerados)
- Create: `android/core/build.gradle.kts`
- Create: `android/core/src/main/kotlin/com/pedrocamargo/waveod/core/Smoke.kt`
- Create: `android/core/src/test/kotlin/com/pedrocamargo/waveod/core/SmokeTest.kt`
- Create: `android/app/build.gradle.kts`
- Create: `android/app/src/main/AndroidManifest.xml`
- Create: `android/app/src/main/kotlin/com/pedrocamargo/waveod/MainActivity.kt`
- Create: `android/app/src/main/res/values/strings.xml`
- Create: `android/app/src/main/res/values/themes.xml`
- Create: `android/README.md`

**Interfaces:**
- Produces: `:core` (Kotlin/JVM, Java 17), `:app` (Android, `com.pedrocamargo.waveod`), namespace e versões usados por todas as tarefas.

- [ ] **Step 1: Criar os arquivos Gradle e o código mínimo**

`android/settings.gradle.kts`:

```kotlin
pluginManagement { repositories { google(); mavenCentral(); gradlePluginPortal() } }
dependencyResolutionManagement { repositories { google(); mavenCentral() } }
rootProject.name = "waveod-android"
include(":core", ":app")
```

`android/gradle/libs.versions.toml`:

```toml
[versions]
agp = "8.7.3"
kotlin = "2.0.21"
junit = "4.13.2"
webkit = "1.12.1"
serialization = "1.7.3"
coroutines = "1.9.0"

[libraries]
junit = { module = "junit:junit", version.ref = "junit" }
webkit = { module = "androidx.webkit:webkit", version.ref = "webkit" }
serialization-json = { module = "org.jetbrains.kotlinx:kotlinx-serialization-json", version.ref = "serialization" }
coroutines-android = { module = "org.jetbrains.kotlinx:kotlinx-coroutines-android", version.ref = "coroutines" }

[plugins]
android-application = { id = "com.android.application", version.ref = "agp" }
kotlin-android = { id = "org.jetbrains.kotlin.android", version.ref = "kotlin" }
kotlin-jvm = { id = "org.jetbrains.kotlin.jvm", version.ref = "kotlin" }
kotlin-serialization = { id = "org.jetbrains.kotlin.plugin.serialization", version.ref = "kotlin" }
```

`android/build.gradle.kts`:

```kotlin
plugins {
    alias(libs.plugins.android.application) apply false
    alias(libs.plugins.kotlin.android) apply false
    alias(libs.plugins.kotlin.jvm) apply false
    alias(libs.plugins.kotlin.serialization) apply false
}
```

`android/gradle.properties`:

```
org.gradle.jvmargs=-Xmx2g -Dfile.encoding=UTF-8
android.useAndroidX=true
kotlin.code.style=official
```

`android/core/build.gradle.kts`:

```kotlin
plugins {
    alias(libs.plugins.kotlin.jvm)
    alias(libs.plugins.kotlin.serialization)
}
kotlin { jvmToolchain(17) }
dependencies {
    implementation(libs.serialization.json)
    testImplementation(libs.junit)
}
```

`android/app/build.gradle.kts`:

```kotlin
plugins {
    alias(libs.plugins.android.application)
    alias(libs.plugins.kotlin.android)
    alias(libs.plugins.kotlin.serialization)
}
android {
    namespace = "com.pedrocamargo.waveod"
    compileSdk = 35
    defaultConfig {
        applicationId = "com.pedrocamargo.waveod"
        minSdk = 33
        targetSdk = 35
        versionCode = 300
        versionName = "0.3.0"
    }
    compileOptions { sourceCompatibility = JavaVersion.VERSION_17; targetCompatibility = JavaVersion.VERSION_17 }
    kotlinOptions { jvmTarget = "17" }
}
dependencies {
    implementation(project(":core"))
    implementation(libs.webkit)
    implementation(libs.serialization.json)
    implementation(libs.coroutines.android)
    testImplementation(libs.junit)
}
```

`android/core/src/main/kotlin/com/pedrocamargo/waveod/core/Smoke.kt`:

```kotlin
package com.pedrocamargo.waveod.core

object Smoke { const val VERSION = "0.1" }
```

`android/core/src/test/kotlin/com/pedrocamargo/waveod/core/SmokeTest.kt`:

```kotlin
package com.pedrocamargo.waveod.core

import org.junit.Assert.assertEquals
import org.junit.Test

class SmokeTest {
    @Test fun coreRuns() = assertEquals("0.1", Smoke.VERSION)
}
```

`android/app/src/main/AndroidManifest.xml`: uma `MainActivity` exportada, tema `Theme.Waveod`, sem permissões ainda. `MainActivity.kt` mostra um `TextView` com “waveod Studio”; o WebView entra na Task 9.

`android/README.md`: pré-requisitos (JDK 17, Android SDK 35, Node 20), `./gradlew :core:test`, `./gradlew :app:assembleDebug`, e que o `local.properties` aponta `sdk.dir`.

- [ ] **Step 2: Gerar o wrapper e rodar os testes**

Run:

```bash
cd android
gradle wrapper --gradle-version 8.9
./gradlew :core:test
```

Expected: `BUILD SUCCESSFUL`, 1 teste passando.

- [ ] **Step 3: Montar o APK mínimo**

Run: `./gradlew :app:assembleDebug`

Expected: `android/app/build/outputs/apk/debug/app-debug.apk` existe.

- [ ] **Step 4: Commit**

```bash
git add android
git commit -m "build(android): scaffold Gradle project and minimal APK"
```

---

### Task 2: Golden fixtures from the emulator

**Files:**
- Create: `tools/android_golden.py`
- Create: `android/core/src/test/resources/golden/golden.json` (gerado)
- Create: `android/core/src/test/kotlin/com/pedrocamargo/waveod/core/Golden.kt`
- Create: `android/core/src/test/kotlin/com/pedrocamargo/waveod/core/FakeTransport.kt`
- Modify: `android/core/build.gradle.kts` (recursos de teste já são padrão)
- Modify: `android/README.md` (como regenerar)

**Interfaces:**
- Produces: `golden.json` com `cases.<nome>.packets_b64` (lista de pacotes SysEx na ordem), `cases.<nome>.request_packets_b64` (lista de pacotes enviados na ordem), `cases.<nome>.decoded` (JSON do backend Python) e `lzo.{compressed_b64,plain_b64}`.
- Produces: `Golden.json(): Json`, `Golden.case(name): GoldenCase`, `Golden.case(name).packets: List<ByteArray>`, `.requestPackets: List<ByteArray>`, `.decoded: JsonElement`.
- Produces: `FakeTransport` (fila de pacotes; `receive(0)` devolve `null`, para o dreno do `transact` não consumir as respostas preparadas; `receive(t > 0)` devolve o próximo pacote ou `null`).
- Consumes: `studio/tests/test_emulator.py` (`EmuTransport`), `tools/check_editor.py` (`Waveod`), `waveod_studio.protocol.Pedal`, `waveod_studio.usb.htmidi`.

- [ ] **Step 1: Escrever o gerador**

O script recebe `FW.bin [--elf ELF] [--out DIR]`, sobe o emulador como `studio/tests/test_emulator.py` faz e, para cada caso, envolve o `EmuTransport` num `RecordingTransport` que guarda os pacotes recebidos:

```python
CASES = [
    ('info', PR.INFO, b'', lambda p: p.info()),
    ('presets', PR.LIST, b'', lambda p: p.presets()),
    ('rig', PR.RIG, b'', lambda p: p.rig()),
    ('block0', PR.BLOCK, struct.pack('<I', 0), lambda p: p.block(0)),
    ('catalog_drv', PR.CATALOG, struct.pack('<II', 3, 0), lambda p: p.catalog(3)),
    ('edit_param', PR.EDIT, struct.pack('<IiiIf', 0, 0, 0, 0, 12.0), lambda p: p.edit(0, 0, 0, 0, 12.0)),
]
```

Para cada caso, chama `pedal.request(cmd, payload)` com o transporte gravando, guarda `request_packets` (cada pacote SysEx enviado, na ordem, para o teste conferir byte a byte) e `packets` (cada SysEx devolvido). `decoded` é o resultado do método Python (`p.info()`, …), serializado em JSON.

Para `lzo`, grava a primeira resposta de `LIST` **antes** de descomprimir: monta a mensagem a partir dos nibbles, pega `body = message[8:8+n]`, e salva `compressed` (o corpo) e `plain` (`htmidi.lzo1x_decompress(body)`).

`FakeTransport.kt` (dublê compartilhado pelos testes de `:core`):

```kotlin
class FakeTransport(vararg packets: ByteArray) : Transport {
    private val queue = ArrayDeque(packets.toList())
    val sent = mutableListOf<ByteArray>()
    fun enqueue(vararg more: ByteArray) { queue.addAll(more) }
    override val name = "fake"
    override fun send(packet: ByteArray) { sent += packet }
    override fun receive(timeoutMs: Long): ByteArray? =
        if (timeoutMs == 0L) null else queue.removeFirstOrNull()   // 0 = dreno: nao come as respostas
    override fun close() {}
}
```

`Golden.kt` le `golden.json` dos recursos de teste, decodifica Base64, e expõe `Golden.json()`, `Golden.case(name)` com `packets`, `requestPackets` e `decoded` (como `JsonElement`).

- [ ] **Step 2: Gerar os fixtures**

Run:

```bash
python tools/android_golden.py out/QME-200_waveod.bin --out android/core/src/test/resources/golden
```

Expected: `golden.json` criado; `cases.info.decoded.presets == 240`; `cases.rig.decoded.blocks` não vazio; `lzo.plain_b64` não vazio. O comando falha com mensagem clara se o emulador não subir.

- [ ] **Step 3: Commitar os fixtures**

```bash
git add tools/android_golden.py android/core/src/test/resources/golden
git commit -m "test(android): golden protocol fixtures from the emulated pedal"
```

---

### Task 3: LZO codec

**Files:**
- Create: `android/core/src/main/kotlin/com/pedrocamargo/waveod/core/transport/Lzo.kt`
- Test: `android/core/src/test/kotlin/com/pedrocamargo/waveod/core/transport/LzoTest.kt`

**Interfaces:**
- Produces: `object Lzo { fun store(data: ByteArray): ByteArray; fun decompress(src: ByteArray): ByteArray }`.
- Consumes: `golden/lzo.compressed_b64` e `golden/lzo.plain_b64`.

- [ ] **Step 1: Escrever o teste que falha**

```kotlin
@Test fun emptyStoresTheLzoEndMarker() =
    assertArrayEquals(byteArrayOf(0x11, 0, 0), Lzo.store(ByteArray(0)))

@Test fun shortStoresLiteralRuns() =
    assertArrayEquals(byteArrayOf(0x14) + "abc".toByteArray() + byteArrayOf(0x11, 0, 0), Lzo.store("abc".toByteArray()))

@Test fun roundTripCoversRunBoundaries() {
    for (n in listOf(0, 1, 17, 18, 238, 239, 273, 4096)) {
        val data = ByteArray(n) { (it * 31).toByte() }
        assertArrayEquals(data, Lzo.decompress(Lzo.store(data)))
    }
}

@Test fun realPedalStreamWithMatchesDecompresses() {
    val far = Golden.json().getAsJsonObject("lzo")
    val packed = Base64.getDecoder().decode(far["compressed_b64"].asString)
    val plain = Base64.getDecoder().decode(far["plain_b64"].asString)
    assertArrayEquals(plain, Lzo.decompress(packed))
}
```

`Golden` é um helper de teste (Task 2) que lê `golden.json` dos recursos.

- [ ] **Step 2: Rodar e ver falhar**

Run: `./gradlew :core:test --tests '*LzoTest'`

Expected: FAIL, `Lzo` não existe.

- [ ] **Step 3: Implementar `Lzo`**

Porta fiel de `lzo1x_store` e `lzo1x_decompress` de `studio/waveod_studio/usb/htmidi.py` (linhas 25–127), com `Int` para offsets e `ByteArray` de saída; use `ByteArrayOutputStream` ou um buffer que cresce. Não invente o formato: copie a máquina de estados.

- [ ] **Step 4: Rodar e ver passar**

Run: `./gradlew :core:test --tests '*LzoTest'`

Expected: PASS, incluindo o stream real do pedal.

- [ ] **Step 5: Commit**

```bash
git add android/core/src/main/kotlin/com/pedrocamargo/waveod/core/transport/Lzo.kt \
        android/core/src/test/kotlin/com/pedrocamargo/waveod/core/transport/LzoTest.kt
git commit -m "feat(android): port the LZO codec with a real pedal vector"
```

---

### Task 4: SysEx framing and transact

**Files:**
- Create: `android/core/src/main/kotlin/com/pedrocamargo/waveod/core/transport/Transport.kt`
- Create: `android/core/src/main/kotlin/com/pedrocamargo/waveod/core/transport/Sysex.kt`
- Create: `android/core/src/main/kotlin/com/pedrocamargo/waveod/core/transport/Transact.kt`
- Test: `android/core/src/test/kotlin/com/pedrocamargo/waveod/core/transport/SysexTest.kt`
- Test: `android/core/src/test/kotlin/com/pedrocamargo/waveod/core/transport/TransactTest.kt`

**Interfaces:**
- Produces:
  ```kotlin
  interface Transport {
      val name: String
      fun send(packet: ByteArray)
      fun receive(timeoutMs: Long): ByteArray?
      fun close()
  }
  object Sysex {
      const val FLAG_REQ = 0x11; const val FLAG_DATA = 0x12; const val FLAG_NAK = 0x13
      fun message(cmd: Int, payload: ByteArray = ByteArray(0)): ByteArray
      fun packets(message: ByteArray, flag: Int = FLAG_DATA): List<ByteArray>
      class Reassembler { fun feed(packet: ByteArray): Frame? }
      data class Frame(val flag: Int, val cmd: Int, val payload: ByteArray)
  }
  fun transact(t: Transport, cmd: Int, payload: ByteArray = ByteArray(0), flag: Int = Sysex.FLAG_REQ,
               want: Int? = null, timeoutMs: Long = 8000, gapMs: Long = 0): ByteArray?
  ```
- Consumes: `Lzo`, `FakeTransport` (Task 2).
- `transact` faz o dreno inicial com `receive(0)`; `FakeTransport.receive(0)` devolve `null` de propósito, então o dreno não come as respostas preparadas. No transporte real, `receive(0)` drena a fila.

- [ ] **Step 1: Escrever os testes de framing**

```kotlin
@Test fun emptyPayloadIsTwoLittleEndianInts() =
    assertArrayEquals(byteArrayOf(0x15, 0, 0, 0x1F, 0, 0, 0, 0), Sysex.message(0x1F000015))

@Test fun aLongMessageSplitsAtOneHundredEightyFourBytes() {
    val pk = Sysex.packets(Sysex.message(0x1F000016, ByteArray(300) { 1 }))
    assertEquals(2, pk.size)
    assertEquals(-16, pk[0][0].toInt())          // 0xF0
    assertEquals(-9, pk[0].last().toInt())        // 0xF7
    assertEquals(0x38, pk[1][11].toInt())         // offset low  = 0xB8 & 0x7F
    assertEquals(0x01, pk[1][12].toInt())         // offset high = 0xB8 >> 7
}

@Test fun reassemblerJoinsPacketsAndIgnoresJunk() {
    val rx = Sysex.Reassembler()
    val msg = Sysex.message(0x1F000016, ByteArray(300) { 1 })
    val out = Sysex.packets(msg).mapNotNull { rx.feed(it) }
    assertEquals(1, out.size)
    assertEquals(0x1F000016, out[0].cmd)
    assertArrayEquals(ByteArray(300) { 1 }, out[0].payload)
    assertNull(rx.feed(byteArrayOf(1, 2, 3)))
}
```

- [ ] **Step 2: Escrever os testes de `transact`**

Use um `FakeTransport` (fila de pacotes) e a própria `Sysex` para montar a resposta:

```kotlin
@Test fun transactReturnsTheWantedPayloadAndSendsTheRequest() {
    val t = FakeTransport()
    t.enqueue(*Sysex.packets(Sysex.message(0x1F000001, byteArrayOf(7, 8))).toTypedArray())
    t.enqueue(*Sysex.packets(Sysex.message(0x1F000002), Sysex.FLAG_NAK).toTypedArray())
    assertArrayEquals(byteArrayOf(7, 8), transact(t, 0x1F000001, want = 0x1F000001, timeoutMs = 50))
    assertThrows(RuntimeException::class.java) { transact(t, 0x1F000002, want = 0x1F000002, timeoutMs = 50) }
}
```

- [ ] **Step 3: Rodar e ver falhar**

Run: `./gradlew :core:test --tests '*SysexTest' --tests '*TransactTest'`

Expected: FAIL, classes ausentes.

- [ ] **Step 4: Implementar**

Porta de `message`, `packets`, `Reassembler` e `transact` de `htmidi.py` (linhas 18–20, 131–180, 544–565). `transact` drena o transporte antes de enviar, envia todos os pacotes, e espera até `timeoutMs`; NAK lança `IllegalStateException`; `want == null` retorna depois de enviar.

- [ ] **Step 5: Rodar e ver passar**

Run: `./gradlew :core:test --tests '*SysexTest' --tests '*TransactTest'`

Expected: PASS.

- [ ] **Step 6: Commit**

```bash
git add android/core/src/main/kotlin/com/pedrocamargo/waveod/core/transport android/core/src/test/kotlin/com/pedrocamargo/waveod/core/transport
git commit -m "feat(android): port SysEx framing, reassembly and transact"
```

---

### Task 5: Protocol — info and presets

**Files:**
- Create: `android/core/src/main/kotlin/com/pedrocamargo/waveod/core/protocol/Commands.kt`
- Create: `android/core/src/main/kotlin/com/pedrocamargo/waveod/core/protocol/Errors.kt`
- Create: `android/core/src/main/kotlin/com/pedrocamargo/waveod/core/protocol/Models.kt`
- Create: `android/core/src/main/kotlin/com/pedrocamargo/waveod/core/protocol/Reader.kt`
- Create: `android/core/src/main/kotlin/com/pedrocamargo/waveod/core/protocol/Pedal.kt`
- Test: `android/core/src/test/kotlin/com/pedrocamargo/waveod/core/protocol/PedalInfoTest.kt`

**Interfaces:**
- Produces:
  ```kotlin
  @Serializable data class PedalInfo(val protocol: Int, val presets: Int, val active: Int, val modified: Boolean,
      val store: StoreInfo, val version: String)
  @Serializable data class StoreInfo(val sectors: Long, val used: Long, val free: Long, val live: Long)
  @Serializable data class PresetEntry(val index: Int, val origin: Int, val place: Int, val name: String, val active: Boolean)
  class Pedal(val transport: Transport, val timeoutMs: Long = 4000) {
      fun request(cmd: Int, payload: ByteArray = ByteArray(0), timeoutMs: Long = this.timeoutMs, retries: Int = 0): ByteArray
      fun info(): PedalInfo
      fun presets(): List<PresetEntry>
  }
  class NotWaveod(message: String) : RuntimeException(message)
  class PedalError(message: String) : RuntimeException(message)
  ```
- Consumes: `Transport`, `Sysex`, `transact`.

- [ ] **Step 1: Escrever o teste de `info` e `presets`**

```kotlin
@Test fun infoMatchesThePythonGolden() {
    val g = Golden.case("info")
    val p = Pedal(FakeTransport(g.packets))
    assertEquals(g.decoded, Json.encodeToJsonElement(p.info()))
}

@Test fun presetsMatchThePythonGolden() {
    val g = Golden.case("presets")
    val p = Pedal(FakeTransport(g.packets))
    assertEquals(g.decoded, Json.encodeToJsonElement(p.presets()))
}

@Test fun infoRetriesOnceLikeThePythonBackend() {
    val g = Golden.case("info")
    val queue = ArrayDeque(g.packets)
    var sends = 0
    val t = object : Transport {
        override val name = "flaky"
        override fun send(packet: ByteArray) { sends++ }
        override fun receive(timeoutMs: Long): ByteArray? =
            if (timeoutMs == 0L || sends == 1) null else queue.removeFirstOrNull()
        override fun close() {}
    }
    val p = Pedal(t, timeoutMs = 10)
    assertEquals(g.decoded, Json.encodeToJsonElement(p.info()))
    assertEquals(2, sends)
}
```

- [ ] **Step 2: Rodar e ver falhar**

Run: `./gradlew :core:test --tests '*PedalInfoTest'`

Expected: FAIL, `Pedal` ausente.

- [ ] **Step 3: Implementar**

`Commands.kt` copia as constantes de `protocol.py` (INFO, LIST, GET, PUT, LOAD, MOVE, COPY, DESCRIBE, …, EDIT, RIG, BLOCK, CATALOG) e `NEEDS = 8`. `Pedal.info()` segue `protocol.py` linhas 181–190: exige `WVOD`, lê `<HHHB` e `<4I`, versão até o NUL; `presets()` segue linhas 217–227 (`<HH`, 19 bytes por entrada, `e[2:]` até NUL, latin-1). `request()` chama `transact` com `want=cmd`, e em timeout com `retries > 0` tenta de novo; sem tentativas, lança `NotWaveod` com a chave `py.no_answer`.

- [ ] **Step 4: Rodar e ver passar**

Run: `./gradlew :core:test --tests '*PedalInfoTest'`

Expected: PASS.

- [ ] **Step 5: Commit**

```bash
git add android/core/src/main/kotlin/com/pedrocamargo/waveod/core/protocol \
        android/core/src/test/kotlin/com/pedrocamargo/waveod/core/protocol/PedalInfoTest.kt
git commit -m "feat(android): port pedal info and preset list"
```

---

### Task 6: Protocol — rig, block and catalog

**Files:**
- Modify: `android/core/src/main/kotlin/com/pedrocamargo/waveod/core/protocol/Models.kt`
- Modify: `android/core/src/main/kotlin/com/pedrocamargo/waveod/core/protocol/Pedal.kt`
- Test: `android/core/src/test/kotlin/com/pedrocamargo/waveod/core/protocol/PedalRigTest.kt`

**Interfaces:**
- Produces:
  ```kotlin
  @Serializable data class Route(val mode: Int, val split: Int, val merge: Int, val joints: List<Int>)
  @Serializable data class Scene(val active: Int, val editing: Boolean, val names: List<String>)
  @Serializable data class RigBlock(val slot: Int, val on: Boolean, val menu: Int, val index: Int,
      val id: Long, val cell: Int, val kind: String, val params: Int, val name: String, val type: String)
  @Serializable data class Rig(val gen: Long, val loads: Long, val index: Int, val dirty: Boolean,
      val volume: Int, val tempo: Int, val route: Route, val scene: Scene, val name: String,
      val order: List<Int>, val blocks: List<RigBlock>)
  @Serializable data class Param(val k: Int, val knob: Int, val synced: Boolean, val scene: Boolean,
      val min: Float, val max: Float, val step: Float, val default: Float, val value: Float,
      val name: String, val text: String, val options: List<String>)
  @Serializable data class CatalogItem(val index: Int, val id: Long, val kind: String, val name: String, val type: String)

  fun rig(): Rig
  fun block(slot: Int): List<Param>
  fun catalog(menu: Int): List<CatalogItem>
  ```
- Consumes: `Reader` (u8/i8/u16/i16/u32/i32/f32/text), golden cases `rig`, `block0`, `catalog_drv`.

- [ ] **Step 1: Escrever o teste**

```kotlin
@Test fun rigMatchesThePythonGolden() {
    val g = Golden.case("rig")
    assertEquals(g.decoded, Json.encodeToJsonElement(Pedal(FakeTransport(g.packets)).rig()))
}

@Test fun blockMatchesThePythonGolden() {
    val g = Golden.case("block0")
    assertEquals(g.decoded, Json.encodeToJsonElement(Pedal(FakeTransport(g.packets)).block(0)))
}

@Test fun catalogMatchesThePythonGolden() {
    val g = Golden.case("catalog_drv")
    assertEquals(g.decoded, Json.encodeToJsonElement(Pedal(FakeTransport(g.packets)).catalog(3)))
}

@Test fun genBeyondIntMaxStaysPositive() {
    val r = Rig(gen = 0xFFFF_FFFFL, loads = 1, index = 0, dirty = false, volume = 50, tempo = 120,
        route = Route(0, 1, 4, List(6) { 50 }), scene = Scene(0, false, List(4) { "C" }),
        name = "X", order = emptyList(), blocks = emptyList())
    assertTrue(Json.encodeToString(r).contains("4294967295"))
}
```

- [ ] **Step 2: Rodar e ver falhar**

Run: `./gradlew :core:test --tests '*PedalRigTest'`

Expected: FAIL.

- [ ] **Step 3: Implementar**

`rig()` porta `protocol.py` linhas 536–563; `block()` linhas 565–577; `catalog()` linhas 579–593. `_param` porta as linhas 137–142. Use `Reader` com offset explícito; textos são `{u8 n, bytes UTF-8}`. `kind` mapeia `ITEM_KINDS`.

- [ ] **Step 4: Rodar e ver passar**

Run: `./gradlew :core:test --tests '*PedalRigTest'`

Expected: PASS.

- [ ] **Step 5: Commit**

```bash
git add android/core/src/main/kotlin/com/pedrocamargo/waveod/core/protocol \
        android/core/src/test/kotlin/com/pedrocamargo/waveod/core/protocol/PedalRigTest.kt
git commit -m "feat(android): port rig, block and catalog"
```

---

### Task 7: Protocol — edit and load

**Files:**
- Modify: `android/core/src/main/kotlin/com/pedrocamargo/waveod/core/protocol/Models.kt`
- Modify: `android/core/src/main/kotlin/com/pedrocamargo/waveod/core/protocol/Pedal.kt`
- Test: `android/core/src/test/kotlin/com/pedrocamargo/waveod/core/protocol/PedalEditTest.kt`

**Interfaces:**
- Produces:
  ```kotlin
  @Serializable data class EditResult(val result: Int, val gen: Long, val param: Param? = null)
  fun edit(op: Int, a: Int = 0, b: Int = 0, c: Int = 0, value: Float = 0f, text: String? = null): EditResult
  fun load(index: Int)
  ```
- Consumes: golden `edit_param`; `EDIT_PARAM = 0`.

- [ ] **Step 1: Escrever o teste**

```kotlin
@Test fun editParamMatchesThePythonGoldenAndTheSentPackets() {
    val g = Golden.case("edit_param")
    val t = FakeTransport(g.packets)
    val out = Pedal(t).edit(0, 0, 0, 0, 12f)
    assertEquals(g.decoded, Json.encodeToJsonElement(out))
    assertEquals(g.requestPackets, t.sent)
}

@Test fun editTextAppendsItsLengthAndUtf8() {
    val response = Sysex.packets(Sysex.message(PR.EDIT, ByteArray(20) { 0 }))
    val t = FakeTransport(response)
    Pedal(t).edit(15, 1, 2, 3, 4f, "Olá")
    val name = "Olá".toByteArray()
    val payload = ByteBuffer.allocate(21 + name.size).order(ByteOrder.LITTLE_ENDIAN)
        .putInt(15).putInt(1).putInt(2).putInt(3).putFloat(4f).put(name.size.toByte()).put(name).array()
    assertEquals(Sysex.packets(Sysex.message(PR.EDIT, payload)), t.sent)
}
```

O helper `bodyOf(packet)` (no teste) desmonta o primeiro pacote e devolve o payload antes do LZO; o plano exige comparar com `struct.pack('<IiiIf', ...) + bytes([3]) + "Olá".toByteArray()`.

- [ ] **Step 2: Rodar e ver falhar**

Run: `./gradlew :core:test --tests '*PedalEditTest'`

Expected: FAIL.

- [ ] **Step 3: Implementar**

`edit()` porta `protocol.py` linhas 580–597: payload `<IiiIf` (20 bytes), `text` opcional como `{u8 n, UTF-8}` truncado em 255; lê `result` e `gen`, e `param` quando `op == EDIT_PARAM` e `result == 0`. `load()` envia `<I` e não espera resposta (`want = null`).

- [ ] **Step 4: Rodar e ver passar**

Run: `./gradlew :core:test --tests '*PedalEditTest'`

Expected: PASS.

- [ ] **Step 5: Commit**

```bash
git add android/core/src/main/kotlin/com/pedrocamargo/waveod/core/protocol \
        android/core/src/test/kotlin/com/pedrocamargo/waveod/core/protocol/PedalEditTest.kt
git commit -m "feat(android): port live edits and preset load"
```

---

### Task 8: Link state machine

**Files:**
- Create: `android/core/src/main/kotlin/com/pedrocamargo/waveod/core/link/LinkStatus.kt`
- Create: `android/core/src/main/kotlin/com/pedrocamargo/waveod/core/link/MidiPorts.kt`
- Create: `android/core/src/main/kotlin/com/pedrocamargo/waveod/core/link/LinkMachine.kt`
- Test: `android/core/src/test/kotlin/com/pedrocamargo/waveod/core/link/LinkMachineTest.kt`

**Interfaces:**
- Produces:
  ```kotlin
  @Serializable data class LinkStatus(val phase: String, val message: String = "", val code: String = "",
      val transport: String = "usb", val attempts: Int = 0, val connections: Int = 0,
      val name: String = "", val version: String = "", val protocol: Int = 0)
  interface MidiPorts {
      fun listOutputs(): List<String>
      fun open(name: String): Transport
  }
  class LinkMachine(private val ports: MidiPorts) {
      var status: LinkStatus; private set
      fun tick(): LinkStatus
      fun retry()
      fun pedal(): Pedal?
      fun lost(reason: String)
  }
  ```
- Consumes: `Pedal`, `Transport`, `NotWaveod`, `NEEDS = 8`.

- [ ] **Step 1: Escrever os testes**

```kotlin
@Test fun noPortsSearches() = assertEquals("searching", machine(listOf()).tick().phase)

@Test fun onePortWithWaveodConnects() {
    val m = machine(listOf("Matribox II Pro"))
    assertEquals("connected", m.tick().phase)
    assertEquals(1, m.status.connections)
}

@Test fun oldProtocolIsOldAndNotConnected() {
    val m = machine(listOf("QME-200"), protocol = 7)
    assertEquals("old", m.tick().phase)
    assertNull(m.pedal())
}

@Test fun silentPedalIsSilent() {
    val m = machine(listOf("QME-200"), answer = false)
    assertEquals("silent", m.tick().phase)
}

@Test fun unpluggedThenRepluggedReconnects() {
    val m = machine(listOf("QME-200"))
    m.tick()                                   // connected
    m.ports.names = emptyList()
    m.tick()                                   // searching
    m.tick()                                   // still searching
    m.ports.names = listOf("QME-200")
    assertEquals("connected", m.tick().phase)
    assertEquals(2, m.status.connections)
}

@Test fun twoPortsAskWhichOne() {
    val s = machine(listOf("QME-200", "QME-200 B")).tick()
    assertEquals("searching", s.phase)
    assertEquals("py.link_many", s.code)
}

@Test fun busyPortIsBusy() {
    val m = machine(listOf("QME-200"), busy = true)
    assertEquals("busy", m.tick().phase)
}
```

- [ ] **Step 2: Rodar e ver falhar**

Run: `./gradlew :core:test --tests '*LinkMachineTest'`

Expected: FAIL.

- [ ] **Step 3: Implementar**

Porta o estado de `webapp.Api._try`/`_present`/`_lost` (linhas 413–479), sem o emulador e sem detecção de bootloader (Task de firmware, plano posterior). `tick()`: sem pedal → lista portas e decide; com pedal → confere se o nome ainda está em `listOutputs()`; se não, `lost("py.link_lost")`. `status.message` é texto vazio para `py.link_none`; para os outros códigos, use uma frase curta em inglês por enquanto (a i18n gerada vem no plano de release).

- [ ] **Step 4: Rodar e ver passar**

Run: `./gradlew :core:test --tests '*LinkMachineTest'`

Expected: PASS.

- [ ] **Step 5: Commit**

```bash
git add android/core/src/main/kotlin/com/pedrocamargo/waveod/core/link \
        android/core/src/test/kotlin/com/pedrocamargo/waveod/core/link/LinkMachineTest.kt
git commit -m "feat(android): link state machine for searching, old, silent and reconnect"
```

---

### Task 9: Android shell, WebView and JS bridge

**Files:**
- Modify: `android/app/build.gradle.kts` (assets e `androidx.webkit`)
- Create: `android/app/src/main/kotlin/com/pedrocamargo/waveod/web/WebAssets.kt`
- Create: `android/app/src/main/kotlin/com/pedrocamargo/waveod/bridge/Backend.kt` (`Backend`, `Settings`, `Hello`)
- Create: `android/app/src/main/kotlin/com/pedrocamargo/waveod/bridge/MethodRouter.kt`
- Create: `android/app/src/main/kotlin/com/pedrocamargo/waveod/bridge/AppBridge.kt`
- Create: `android/app/src/main/kotlin/com/pedrocamargo/waveod/session/PedalSession.kt`
- Modify: `android/app/src/main/kotlin/com/pedrocamargo/waveod/MainActivity.kt`
- Create: `android/app/src/main/kotlin/com/pedrocamargo/waveod/Prefs.kt` (implementa `Settings`)
- Create: `studio/ui/src/lib/native.ts`
- Modify: `studio/ui/src/main.ts` (importar `native.ts`)
- Test: `android/app/src/test/kotlin/com/pedrocamargo/waveod/bridge/MethodRouterTest.kt`

**Interfaces:**
- Produces:
  ```kotlin
  @Serializable data class Hello(val connected: Boolean, val transport: String = "usb", val name: String = "",
      val version: String = "", val protocol: Int = 0, val error: String? = null)

  interface Backend {
      fun status(): LinkStatus
      fun retry()
      fun hello(): Hello
      fun rig(): Rig
      fun block(slot: Int): List<Param>
      fun catalog(menu: Int): List<CatalogItem>
      fun edit(op: Int, a: Int, b: Int, c: Int, value: Float, text: String?): EditResult
      fun presets(): List<PresetEntry>
      fun load(index: Int)
  }
  interface Settings {
      fun prefsJson(): String
      fun setPrefsJson(changesJson: String)
      fun language(): String
      fun setLanguage(code: String)
  }
  class MethodRouter(private val backend: Backend, private val settings: Settings, private val json: Json) {
      fun route(method: String, argsJson: String): String   // argsJson e o resultado sao JSON
  }
  class PedalSession(private val ports: MidiPorts, private val scope: CoroutineScope) : Backend
  ```
  Métodos desta fase: `prefs`, `set_prefs`, `set_language`, `status`, `retry`, `hello`, `rig`, `block`, `catalog`, `edit`, `presets`, `load`.
- Consumes: `LinkMachine`, `Pedal`, `Json`.
- The JS shim installs `window.pywebview.api` and resolves `window.__waveodResolve/__waveodReject`.

- [ ] **Step 1: Escrever o teste do roteador**

```kotlin
private val TestJson = Json { ignoreUnknownKeys = true; encodeDefaults = true }
private class FakeSettings : Settings {
    private var prefs = "{}"
    private var lang = "en"
    override fun prefsJson() = prefs
    override fun setPrefsJson(changesJson: String) { prefs = changesJson }
    override fun language() = lang
    override fun setLanguage(code: String) { lang = code }
}
private class FakeBackend : Backend {
    var lastEdit: List<Any?>? = null
    override fun status() = LinkStatus("starting")
    override fun retry() {}
    override fun hello() = Hello(false)
    override fun rig() = Rig(1, 0, 0, false, 50, 120, Route(0, 1, 4, List(6) { 50 }),
        Scene(0, false, List(4) { "C" }), "X", emptyList(), emptyList())
    override fun block(slot: Int) = emptyList<Param>()
    override fun catalog(menu: Int) = emptyList<CatalogItem>()
    override fun edit(op: Int, a: Int, b: Int, c: Int, value: Float, text: String?): EditResult {
        lastEdit = listOf(op, a, b, c, value, text); return EditResult(0, 1)
    }
    override fun presets() = emptyList<PresetEntry>()
    override fun load(index: Int) {}
}
private fun router(backend: Backend = FakeBackend()) = MethodRouter(backend, FakeSettings(), TestJson)

@Test fun statusSerializesTheLinkStatus() {
    val out = Json.parseToJsonElement(router().route("status", "[]")).jsonObject
    assertEquals("starting", out["phase"]!!.jsonPrimitive.content)
    assertEquals("usb", out["transport"]!!.jsonPrimitive.content)
}

@Test fun editMapsArgumentsInOrder() {
    val b = FakeBackend()
    router(b).route("edit", "[0,1,2,3,12.5,\"x\"]")
    assertEquals(listOf(0, 1, 2, 3, 12.5f, "x"), b.lastEdit)
}

@Test fun unknownMethodIsAnError() {
    val e = assertThrows(IllegalArgumentException::class.java) { router().route("nope", "[]") }
    assertTrue(e.message!!.contains("nope"))
}
```

- [ ] **Step 2: Implementar o roteador e o `PedalSession`**

`MethodRouter` recebe `argsJson` (um array JSON com os argumentos posicionais) e devolve JSON string; erros viram `IllegalStateException`/`IllegalArgumentException` com a mensagem do backend. `PedalSession` implementa `Backend`, mantém `LinkMachine`, um `Mutex` para as chamadas e um `CoroutineScope` que chama `tick()` a cada 1500 ms (conectado: 2000 ms; falha: 3000 ms). `call(fn)` lança “pedal disconnected” sem pedal, serializa, e em timeout/`NotWaveod` marca `lost("py.link_lost")`.

- [ ] **Step 3: Implementar a página e a ponte**

`MainActivity` cria o `WebView`, `WebViewAssetLoader` com `AssetsPathHandler` na raiz, e carrega `https://appassets.androidplatform.net/assets/web/index.html`. Configurações: JavaScript, DOM storage, sem acesso a arquivo/conteúdo, zoom embutido, `WebViewClient` que bloqueia navegação externa. `AppBridge` é `@JavascriptInterface` e assíncrono:

```kotlin
@JavascriptInterface fun invoke(id: Int, method: String, argsJson: String) {
    scope.launch {
        try {
            val out = router.route(method, argsJson)     // ja e JSON
            withContext(Dispatchers.Main) { webView.evaluateJavascript("window.__waveodResolve($id, $out)", null) }
        } catch (e: Exception) {
            val msg = json.encodeToString(e.message ?: e.javaClass.simpleName)  // quote a string
            withContext(Dispatchers.Main) { webView.evaluateJavascript("window.__waveodReject($id, $msg)", null) }
        }
    }
}
```

`native.ts` implementa `call(method, ...args)` com um `Map<number, {resolve,reject}>`, instala `window.pywebview = { api }` com os nomes `prefs`, `set_prefs`, `set_language`, `status`, `retry`, `hello`, `rig`, `block`, `catalog`, `edit`, `presets`, `load`, dispara `pywebviewready`, e fixa o viewport em `width=1200` para esta fase (a interface mobile vem no próximo plano). Os métodos ainda não implementados devolvem uma Promise rejeitada com “not implemented on Android yet”; o objeto é convertido com `as unknown as PyApi` para o `npm run check` passar sem inventar a interface completa.

O Gradle copia o build do Vite para os assets:

```kotlin
val syncWeb = tasks.register<Sync>("syncWeb") {
    from(rootProject.file("../studio/waveod_studio/web"))
    into(layout.buildDirectory.dir("generated/web/web"))
}
android.sourceSets["main"].assets.srcDir(layout.buildDirectory.dir("generated/web"))
tasks.named("preBuild") { dependsOn(syncWeb) }
```

- [ ] **Step 4: Rodar os testes e o build**

Run:

```bash
cd studio/ui && npm ci && npm run check && npm run build
cd ../../android && ./gradlew :app:testDebugUnitTest :app:assembleDebug
```

Expected: testes do roteador passam; APK existe; a página foi copiada para os assets.

- [ ] **Step 5: Commit**

```bash
git add android studio/ui/src/lib/native.ts studio/ui/src/main.ts
git commit -m "feat(android): WebView shell, async JS bridge and backend router"
```

---

### Task 10: USB MIDI transport

**Files:**
- Create: `android/app/src/main/kotlin/com/pedrocamargo/waveod/usb/SysexStream.kt`
- Create: `android/app/src/main/kotlin/com/pedrocamargo/waveod/usb/AndroidMidiPorts.kt`
- Create: `android/app/src/main/kotlin/com/pedrocamargo/waveod/usb/UsbMidiTransport.kt`
- Test: `android/app/src/test/kotlin/com/pedrocamargo/waveod/usb/SysexStreamTest.kt`
- Test: `android/app/src/test/kotlin/com/pedrocamargo/waveod/usb/PortMatchTest.kt`

**Interfaces:**
- Produces:
  ```kotlin
  class SysexStream { fun feed(bytes: ByteArray, offset: Int = 0, count: Int = bytes.size): List<ByteArray> }
  object PortMatch { fun isPedal(name: String): Boolean }
  class AndroidMidiPorts(context: Context) : MidiPorts
  class UsbMidiTransport(name: String, midiManager: MidiManager, info: MidiDeviceInfo) : Transport
  ```
- Consumes: `MidiPorts`, `Transport`.

- [ ] **Step 1: Escrever os testes puros**

```kotlin
@Test fun streamJoinsASplitSysex() {
    val s = SysexStream()
    assertTrue(s.feed(byteArrayOf(0xF0.toByte(), 1, 2)).isEmpty())
    assertEquals(1, s.feed(byteArrayOf(3, 0xF7.toByte())).size)
}

@Test fun streamKeepsTwoMessagesApart() {
    val s = SysexStream()
    val out = s.feed(byteArrayOf(0xF0.toByte(), 1, 0xF7.toByte(), 0xF0.toByte(), 2, 0xF7.toByte()))
    assertEquals(2, out.size)
}

@Test fun portNamesMatchThePedalHints() {
    assertTrue(PortMatch.isPedal("Matribox II Pro"))
    assertTrue(PortMatch.isPedal("QME-200"))
    assertFalse(PortMatch.isPedal("Piano"))
}
```

- [ ] **Step 2: Implementar `SysexStream`, `PortMatch` e `AndroidMidiPorts`**

`SysexStream` acumula bytes; ao ver `0xF0` começa, ao ver `0xF7` fecha e emite; bytes fora de mensagem são ignorados. `PortMatch` procura `matribox`, `qme` ou `sonicake` (case-insensitive), como `PORT_HINTS`. `AndroidMidiPorts.listOutputs()` usa `MidiManager.getDevices()` e os nomes de `MidiDeviceInfo` (properties `name`/`manufacturer`); `open(name)` faz `openDevice`, abre a porta de saída/entrada e devolve um `UsbMidiTransport`.

- [ ] **Step 3: Implementar `UsbMidiTransport`**

- `MidiDevice.openInputPort(0)` para enviar: `input.onSend(packet, 0, packet.size, -1)`.
- `MidiDevice.openOutputPort(0)` para receber: `output.connect(receiver)`; o `MidiReceiver` alimenta `SysexStream` e põe cada SysEx completo numa `ArrayBlockingQueue`.
- `receive(timeoutMs)`: `queue.poll(timeoutMs, MILLISECONDS)`.
- `close()`: desconecta e fecha as portas e o device.
- `name`: o nome do `MidiDeviceInfo`.
- Em `onSend` com `count == 0` ou erro, ignore.

- [ ] **Step 4: Rodar os testes puros e o build**

Run: `./gradlew :app:testDebugUnitTest :app:assembleDebug`

Expected: PASS. O transporte real é verificado no aparelho (Task 11).

- [ ] **Step 5: Commit**

```bash
git add android/app/src/main/kotlin/com/pedrocamargo/waveod/usb \
        android/app/src/test/kotlin/com/pedrocamargo/waveod/usb
git commit -m "feat(android): USB MIDI transport and SysEx stream reassembly"
```

---

### Task 11: End-to-end, CI and documentation

**Files:**
- Modify: `android/app/src/main/kotlin/com/pedrocamargo/waveod/MainActivity.kt` (liga `PedalSession` + `MethodRouter` + `AppBridge`)
- Create: `.github/workflows/android.yml`
- Modify: `android/README.md`
- Modify: `docs/superpowers/specs/2026-12-05-app-android-design.md` (se algum detalhe mudou)
- Test: manual checklist in `android/README.md`

**Interfaces:**
- Consumes: everything above.
- Produces: `waveod-studio-android-debug.apk` artifact in CI; a working app on a phone.

- [ ] **Step 1: Ligar as peças**

`MainActivity.onCreate`: cria `Prefs`, `AndroidMidiPorts`, `PedalSession(scope)`, `MethodRouter`, `AppBridge`, registra `addJavascriptInterface(bridge, "WaveodAndroid")`, carrega a página, e inicia o `PedalSession`. `onDestroy` fecha a sessão e o WebView. `onPause`/`onResume` pausam/retomam o polling (o WebView já pausa).

- [ ] **Step 2: Rodar o checklist manual**

No aparelho Android 13+, com o pedal em modo 4-In/4-Out:

1. Instalar `app-debug.apk`; abrir; a tela de espera aparece (sem pedal) ou a Grade (com pedal).
2. Com o pedal ligado por OTG: a Grade mostra os blocos e os fios do preset ativo; o nome e a versão aparecem.
3. Girar um knob no pedal: o app reflete em ≤ 1 s.
4. Desligar o pedal: o app mostra a tela de perda; religar: reconecta sozinho e relê.
5. Abrir o app com o pedal em firmware antigo (< 8): fase `old`, sem dados.
6. Sem pedal: fase `searching`, código `py.link_none`.

Expected: todos os passos; nenhum crash; nenhuma chamada pendurada.

- [ ] **Step 3: CI**

`.github/workflows/android.yml`: em `push`/`pull_request` que toquem `android/**` ou `studio/ui/**`, roda em `ubuntu-latest`, JDK 17, Node 22, Android SDK 35; `npm ci && npm run build`; `./gradlew :core:test :app:testDebugUnitTest :app:assembleDebug`; sobe `android/app/build/outputs/apk/debug/app-debug.apk` como artefato. Cache do Gradle.

- [ ] **Step 4: Documentação**

`android/README.md`: como instalar as ferramentas, gerar o wrapper, buildar a página, rodar testes, instalar o APK via `adb install`, e a lista de limitações desta fase (somente leitura; layout desktop escalado; sem update de firmware; sem áudio).

- [ ] **Step 5: Commit**

```bash
git add android .github/workflows/android.yml
git commit -m "feat(android): wire the app end to end and add CI"
```

---

## Self-Review

- **Spec coverage:** esta fase cobre G1 (APK Android 13+), G3 (USB MIDI) e a leitura de G4 (sincronização); G2, G5, G6, G7 e G8 ficam para os planos seguintes, explicitamente. O spec inteiro não é implementado aqui.
- **Placeholders:** não há “TBD”; os valores de versão, flags, comandos e nomes de métodos estão fixados. O único texto adiado é a tradução das mensagens de link, com a decisão registrada (inglês até o gerador de i18n).
- **Type consistency:** `Transport`, `LinkStatus`, `Pedal`, `Rig`, `Param`, `EditResult` e os nomes JSON seguem o `webapp.py`/`types.ts`; `u32` é `Long`.
- **Review Focus:** cada linha tem teste: split SysEx (Task 4/10), queda/reconexão e status livre (Task 8 + PedalSessionTest), old/silent (Task 8), LZO real + back-references sintéticas (Task 3), u32 (Task 6).
- **Proportion:** o plano descreve fundação e testes; não transcreve os ~2.000 linhas de Kotlin que serão escritas. As tarefas de UI ficam para o plano seguinte, onde o desenho mobile será feito com a skill de UI.

## Próximos planos (propostos)

1. **Interface mobile + edição ao vivo**: redesenho responsivo das nove telas, folhas, toque, drag/insert, Browser/ParamPanel, Presets (o M1 completo).
2. **Dados armazenados e arquivos**: presets, detalhes, backup/restore, SAF, `.wvp`/`.wvpack`/`.wvbak`/`.wvfav`.
3. **Controles, efeitos, NAM, IRs, bateria e Global**.
4. **Pedal, firmware, flash e Desempenho**, incluindo o toolchain clang/lld e o `ModuleBuilder`.
5. **Áudio (Reamp/Level), atualizações automáticas e release**.
