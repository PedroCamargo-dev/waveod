# waveod Studio for Android

APK nativo em Kotlin, com a interface Svelte do Studio num WebView e o pedal no USB MIDI.

## Pré-requisitos

- JDK 17
- Android SDK 35 (`platforms;android-35`, `build-tools;35.0.0`, `platform-tools`)
- Node 22+ (para a página)
- WebView/Chrome 105+ no aparelho

Crie `android/local.properties` com:

```
sdk.dir=/caminho/para/Android/Sdk
```

## Comandos

```bash
cd studio/ui && npm ci && npm run build      # a página em studio/waveod_studio/web
cd ../../android
./gradlew :core:test
./gradlew :core:test :app:testDebugUnitTest :app:assembleDebug
adb install -r app/build/outputs/apk/debug/app-debug.apk
```

Esta fase é somente leitura: conecta, mostra a Grade e segue o pedal. A interface mobile,
a edição por toque, as outras telas, o firmware, o áudio e as atualizações vêm nos planos seguintes.

## Fixtures dourados (protocolo)

Os testes de `:core` comparam o protocolo Kotlin com respostas reais do firmware no emulador. Para
regenerar (o `.bin` e o `.elf` precisam ser um par; `tools/buildfw.py` produz os dois):

```bash
python tools/android_golden.py out/QME-200_waveod.bin --out android/core/src/test/resources/golden
```

## Esta fase (fundação)

- Somente leitura: o app conecta, mostra a Grade do preset ativo e segue o pedal.
- Layout desktop escalado em paisagem (a interface mobile vem no plano seguinte).
- Sem firmware, sem áudio, sem atualizações automáticas, sem as outras telas.

## Checklist manual (aparelho Android 13+, pedal no modo 4-In/4-Out)

1. Instalar o APK; abrir. Sem pedal: tela de espera (`searching`).
2. Ligar o pedal no OTG: a Grade aparece com blocos e fios do preset ativo.
3. Girar um knob no pedal: o app acompanha em ≤ 1 s.
4. Desligar o pedal: tela de perda; religar: reconecta sozinho.
5. Pedal com firmware antigo (< protocolo 8): fase `old`, sem dados.
6. Firmware original/sem resposta: fase `silent`.
