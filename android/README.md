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
# o APK da release (arm64-v8a, assinado com a chave dos secrets); para testar no emulador x86_64:
./gradlew :app:assembleRelease -PwaveodAbis=x86_64
adb install -r app/build/outputs/apk/debug/app-debug.apk
```

O app já cobre as telas, o protocolo do Studio, os packs `.wvpack`, o update de firmware e o áudio
USB de Reamp/Level no modo 6-in/4-out. As 50 memórias de captura de timbre (protocolo 27) ficam na aba
**Capturas**: o app lista as 50, mostra modo, fonte, nível e os taps do slot escolhido, renomeia e apaga, e os
pacotes `.wvpack` levam junto as capturas que os presets usam; a captura em si continua sendo feita no pedal, e
gravar um `.tcap` ou exportar o FIR como IR fica no Studio do PC.
O NAM → Clone roda com o `clonefit`
embarcado (`libclonefit.so`, arm64-v8a e x86_64). A compilação de `.c` no Desempenho roda com o clang
21.1.8 e o lld 21.1.8 embarcados (`jniLibs/libclang.so` e `libld.lld.so`; ver `android/toolchain/NOTICE.md`);
  o `libLLVM.so` e o `libclang-cpp.so` viajam comprimidos em `android/toolchain/prebuilt/` (limite de
  arquivo do GitHub) e o Gradle os descompacta em `jniLibs/` antes de empacotar;
o APK fica maior por causa do compilador.

## Fixtures dourados (protocolo)

Os testes de `:core` comparam o protocolo Kotlin com respostas reais do firmware no emulador. Para
regenerar (o `.bin` e o `.elf` precisam ser um par; `tools/buildfw.py` produz os dois):

```bash
python tools/android_golden.py out/QME-200_waveod.bin --out android/core/src/test/resources/golden
```

## Atualização do app

O app consulta as releases de `PedroCamargo-dev/waveod` ao abrir. A release precisa trazer:

- `waveod-studio-android-vX.Y.Z.apk`, assinado com a **mesma chave** do APK instalado (o
  Android recusa uma assinatura diferente com "o pacote está em conflito com um pacote
  existente com o mesmo nome");
- `SHA256SUMS.txt` com o SHA-256 desse APK (ou o `digest` do próprio asset na API do GitHub).

A chave é estável e vem dos secrets do repositório: `ANDROID_KEYSTORE_BASE64` (o `.jks` em
base64), `ANDROID_KEY_ALIAS`, `ANDROID_KEYSTORE_PASSWORD` e `ANDROID_KEY_PASSWORD`. O
`.github/workflows/release.yml` decodifica o keystore num arquivo temporário e compila com
`./gradlew :app:assembleRelease`; o `android/app/build.gradle.kts` usa essa chave quando
`ANDROID_KEYSTORE_FILE` existe e cai na chave de debug quando não existe (build local, PR).
O release imprime a impressão digital do certificado (`apksigner verify --print-certs`) para
conferir que não mudou de uma versão para outra.

O download é conferido pelo SHA-256, o app compara o certificado do APK baixado com o seu antes
de abrir o instalador (se for outro, avisa que é preciso desinstalar uma vez) e o instalador do
sistema abre com um toque. Sem a permissão de instalar apps desconhecidos, o app abre essa tela e
oferece tentar de novo. `versionName` e `versionCode` vêm do arquivo `VERSION` da raiz.

> ⚠️ **Quem instalou um APK antigo (0.5.25 ou anterior) precisa desinstalar uma vez:** aqueles
> APKs foram assinados com a chave de debug de cada build do CI, e nenhum deles instala por cima
> do outro. Do 0.5.26 em diante a chave é a mesma e a atualização pelo app passa a funcionar.

## Checklist manual (aparelho Android 6.0+ / API 23+, pedal no modo 4-In/4-Out)

1. Instalar o APK; abrir. Sem pedal: tela de espera (`searching`).
2. Ligar o pedal no OTG: a Grade aparece com blocos e fios do preset ativo.
3. Girar um knob no pedal: o app acompanha em ≤ 1 s.
4. Desligar o pedal: tela de perda; religar: reconecta sozinho.
5. Pedal com firmware antigo (< protocolo 8): fase `old`, sem dados.
6. Firmware original/sem resposta: fase `silent`.
7. Pedal: info, latência e dump de 8 MB; o mapa mostra as dez áreas do flash.
8. Atualizar o firmware: o cartão mostra a versão do pedal e a última release, com a escolha **Oficial** (sem
   looper/bateria) ou **Completa** (com os dois). Baixar confere o `SHA256SUMS.txt`; o resumo pede confirmação; o
   app faz o `.wvbak` antes, grava, espera o pedal voltar e restaura os presets. A troca entre as builds pode ser
   feita a qualquer momento, inclusive na mesma versão.
9. Atualização do app publicada numa release: o diálogo aparece, baixa, confere o SHA-256 e abre o instalador.
   O Desempenho compila o `.c`, mostra o descritor e mede no pedal.
12. NAM: escolher um `.nam` Lite e a opção Clone; o app converte com o `clonefit` e grava no slot.
13. Capturas: a aba lista as 50 memórias do pedal (nome, modo); o slot escolhido mostra fonte, nível, taps e
    taxa; **Renomear** grava só o nome (o CRC é recalculado) e **Apagar** pede confirmação — o slot fica vazio,
    e um preset com um bloco dessa captura mantém o bloco, que passa o sinal. Sem o banco (firmware < 25) a aba
    diz que o pedal não o tem.
10. Pedal em **6-in/4-out**: Reamp toca o arquivo no canal 3 e o Level mede 3/4; o medidor mostra LUFS. Na
    primeira medição o Android pede a permissão de microfone (é a gravação USB que volta pelo `AudioRecord`);
    permita e toque em Medir de novo.
11. Pedal em **2-in/2-out**: Reamp e Level mostram a mensagem pedindo 6/4, sem abrir áudio.
13. Recuperação do bootloader: puxar o cabo no meio de uma gravação deixa o pedal no modo de atualização. A tela
    de conexão mostra a fase `boot` e o cartão de recuperação; "Gravar de novo" usa o arquivo e o `.wvbak` do
    registro pendente e termina a gravação + restauração, mesmo depois de fechar e abrir o app. Sem o `.wvbak`,
    o botão só habilita com o aceite "sem backup". Teste também um pedal que demora >30 s para voltar (o app
    mantém o registro e o `.wvbak` e avisa, em vez de dizer que restaurou) e a troca de build durante a
    recuperação (o backup salvo é preservado).
