# waveod Studio for Android

APK nativo em Kotlin, com a interface Svelte do Studio num WebView e o pedal no USB MIDI.

## Pré-requisitos

- JDK 17
- Android SDK 35 (`platforms;android-35`, `build-tools;35.0.0`, `platform-tools`)
- Node 20+ (para a página)

Crie `android/local.properties` com:

```
sdk.dir=/caminho/para/Android/Sdk
```

## Comandos

```bash
cd studio/ui && npm ci && npm run build      # a página em studio/waveod_studio/web
cd ../../android
./gradlew :core:test
./gradlew :app:assembleDebug
adb install -r app/build/outputs/apk/debug/app-debug.apk
```

Esta fase é somente leitura: conecta, mostra a Grade e segue o pedal. A interface mobile,
a edição por toque, as outras telas, o firmware, o áudio e as atualizações vêm nos planos seguintes.
