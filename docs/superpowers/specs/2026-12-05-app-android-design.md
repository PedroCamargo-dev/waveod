# waveod Studio para Android (APK) · projeto

Data: 2026-12-05 · Estado: aprovado pelo usuário · Superfície: `android/` (novo), `studio/ui`, `studio/waveod_studio`, `tools/`, `.github/workflows`

## Intenção

O waveod Studio hoje exige um PC com Windows ou macOS. Quem usa o pedal no ensaio, no palco ou na sala
de casa nem sempre tem esse PC por perto. O pedido é um **app Android com APK** que faça **tudo o que o
Studio faz**, ligado ao pedal **por USB**, e que **se atualize sozinho** — o app, o firmware do pedal e
os dados da tela.

O caminho escolhido pelo usuário foi o **B**: app **nativo em Kotlin**, com a interface atual (Svelte 5)
dentro de um WebView e **toda a lógica reescrita em Kotlin**. O usuário também escolheu **redesenhar as
nove telas para celular** (retrato e paisagem, com toque de verdade), e **paridade completa no
Desempenho**, incluindo compilar blocos `.c` no próprio celular. O piso é **Android 6.0 (API 23)** — era
Android 13 (API 33), depois Android 11, e cada passo existiu porque celulares mais antigos recusavam o APK;
a API 23 é o piso do MIDI por USB, que é o que o app usa.

## Por que agora

O Studio já tem as nove telas, o protocolo, os codecs e os testes. O que falta é um cliente Android que
fale o mesmo protocolo, não dependa de Python e seja usável no toque. O pedal é a fonte da verdade; o
app é mais uma janela para ele, agora no bolso.

## Objetivos

- **G1 — APK instalável**, `minSdk 23` (Android 6.0+), `arm64-v8a` (aparelho) e `x86_64` (emulador de
  desenvolvimento), sem Python, sem Play Services e sem root.
- **G2 — Paridade funcional** com o Studio: Grade, Presets, Controles (do preset e globais), Efeitos,
  NAM (incluindo NAM → Clone), IRs, Bateria, Global, Desempenho (perfil, bench e **compilação de `.c`**)
  e Pedal; exportar/importar `.wvp`, `.wvpack`, `.wvbak` e `.wvfav`; dump de flash; teste de latência;
  update de firmware.
- **G3 — Conexão USB**: MIDI USB host (`android.media.midi`) com o QME-200; reconexão automática; sem
  Bluetooth e sem Wi-Fi.
- **G4 — Sincronização automática**: o app segue o pedal (preset ativo, knobs, status, conexão) sem
  botão de atualizar, como o Studio faz hoje.
- **G5 — Atualização automática do app**: checar o GitHub, baixar o APK novo, verificar SHA-256 e pedir
  **um toque** para instalar. Sem instalação silenciosa (limite do Android fora da Play Store).
- **G6 — Atualização automática do firmware**: checar e baixar a versão nova, **fazer backup dos
  presets**, e então gravar com confirmação — porque o update reescreve o banco de presets. Depois do
  flash, **restaurar** o backup. Nunca gravar sem backup possível ou sem confirmação.
- **G7 — Interface de celular**: as nove telas adaptadas para toque, retrato e paisagem, mantendo a
  identidade visual do pedal e sem quebrar o layout desktop em telas largas.
- **G8 — Build e release**: o APK sai no GitHub Actions a cada release, assinado com chave estável,
  junto do firmware e dos apps de desktop.

## Não-objetivos

- Emulador (`--emu`), janela desktop, CLI (`info`, `list`, `backup`, …) e o modo demonstração de
  navegador. São ferramentas de desenvolvimento; no Android não têm lugar.
- iOS, tablets como alvo principal (funciona, mas não é otimizado), Android < 13, ChromeOS.
- Play Store e atualização silenciosa. O APK é distribuído pelo GitHub Releases; a instalação é
  confirmada pelo usuário.
- Bluetooth MIDI ou conexão de rede com o pedal.
- Root, Shizuku, ADB ou permissões especiais.
- Mudar o protocolo do pedal, o formato de preset ou o firmware. O app fala o que já existe.
- Reimplementar o clonefit em Kotlin: o conversor C++ continua sendo a fonte da verdade (ver R3).

## Anti-objetivos

Falhar mesmo “funcionando” se:

- **perder presets** num update de firmware (flash sem backup, backup não verificado, ou restauração
  omitida);
- **inutilizar o pedal** por update interrompido ou firmware de outro aparelho;
- **instalar um APK não assinado** ou de origem diferente do release oficial do fork;
- **divergir do formato**: um preset lido no Android e regravado no desktop (ou vice-versa) tem de sair
  idêntico;
- **exigir PC** para qualquer função do app;
- **mentir sobre o pedal**: mostrar estado que o pedal não reportou, ou “áudio funcionando” sem os
  canais certos;
- **fingir compilar**: aceitar um `.c` e enviar um módulo que não é o que o compilador produziu.

## Restrições

- **USB host**: o celular precisa de OTG e o pedal é alimentado sozinho; a porta MIDI é exclusiva
  (fechar o editor original ou o Studio no PC).
- **Android MIDI**: `MidiManager`; o dispositivo aparece como MIDI USB class-compliant. O nome pode
  variar (`Matribox`, `QME`, `Sonicake`); se houver mais de uma porta, o app pede para escolher.
- **Modo de áudio do pedal**: no modo **2-In/2-Out** o pedal não expõe MIDI; o app não o encontra. A
  tela de espera precisa dizer isso e pedir o modo 4-In/4-Out.
- **Áudio USB**: o pedal é **UAC2 6-IN / 4-OUT**. Reamp usa 4 saídas (canal 3); Level captura 6
  entradas e lê os canais 3/4 (índices 2 e 3). Muitos aparelhos expõem só estéreo; nesse caso
  Reamp/Level ficam desabilitados com mensagem clara. É a única paridade que pode depender do hardware.
- **APK**: fora da Play Store, instalar exige `REQUEST_INSTALL_PACKAGES` e confirmação do usuário. A
  assinatura tem de ser a mesma entre versões, senão o Android recusa a atualização.
- **Tamanho**: compilar `.c` no celular exige embarcar um **clang + lld para Android arm64** (backend
  ARM, headers builtin) e o SDK do waveod. O APK pode chegar a **200–300 MB**; é o preço da paridade
  completa escolhida.
- **Execução de binários**: Android 10+ (e o alvo 35) proíbe executar arquivos da pasta do app. O
  compilador e o linker vão empacotados em `jniLibs` (`extractNativeLibs=true`) e executados a partir
  do `nativeLibraryDir`, com `$ORIGIN` para as bibliotecas.
- **Firmware**: o arquivo reescreve as quatro seções, **inclusive o banco de presets**
  (`usb/qmeupdate.py`). O update também pode ser feito com o pedal no bootloader.
- **WebView**: o build do Vite é ESM; `file://` não serve. Usar `WebViewAssetLoader`
  (`https://appassets.androidplatform.net/…`). Exigir WebView/Chrome **≥ 105** e bloquear com
  instruções se for mais antigo; Android 13 atualizado já vem acima disso.
- **Arquivos**: Android usa SAF (`content://`). A camada Android copia a entrada para o cache do app e
  devolve um caminho; a saída é escrita pelo `ContentResolver`.
- **clonefit**: C++ (1.275 linhas) + NeuralAmpModelerCore + Eigen FFT; precisa de NDK e wrapper JNI.
- **i18n**: os textos de backend vêm de `studio/waveod_studio/i18n_strings.py` (5 idiomas); o app não
  pode manter uma tradução paralela à mão.
- **Licença**: o projeto é MIT; o toolchain e o LLVM têm licenças próprias (Apache 2.0 com exceções);
  registrar em `THIRD_PARTY.md` e distribuir os avisos.

## Caminhos considerados

| Caminho | O que é | Custo | Por que não |
|---|---|---|---|
| **A. Chaquopy + Python embarcado** | O backend atual roda no APK; só a ponte USB/arquivos/updater é nativa | 2–3 semanas | Descartado pelo usuário; APK maior e Python dentro do app |
| **B. Kotlin nativo + WebView (escolhido)** | UI Svelte adaptada; protocolo, codecs, áudio, compilador e updater em Kotlin | 3–5 meses | Escolhido: APK sem runtime Python, comportamento nativo, paridade total |
| **C. PWA/TWA com protocolo em TypeScript** | Chrome Android com WebMIDI; service worker atualiza | semanas | Não cobre arquivos, dump de flash, update de firmware nem compilar `.c` |

**Decisão:** B, confirmado pelo usuário, com interface mobile própria e paridade completa.

## Arquitetura

```
┌──────────────────────────── APK ────────────────────────────┐
│ WebView (WebViewAssetLoader, https://appassets…)            │
│   Svelte 5 adaptada + lib/native.ts (shim de window.pywebview)│
│        │ Promise (call id)                                   │
│        ▼                                                     │
│ AppBridge (@JavascriptInterface, assíncrono)                 │
│        │                                                     │
│ PedalSession (uma chamada por vez, mutex/corrotina)          │
│   ├─ protocolo (info, get/put, describe, rig, settings, …)   │
│   ├─ codecs (wvpreset, controls, wvlib, pack, backup, …)      │
│   ├─ arquivos (SAF, cache, MediaStore)                       │
│   ├─ áudio (AudioTrack/AudioRecord USB, 4/6 canais)          │
│   ├─ BlockBuilder (clang/lld embarcados + wvfx.py portado)   │
│   ├─ firmware (qmeupdate portado + backup/restore)           │
│   └─ app updater (GitHub + PackageInstaller)                 │
│        │                                                     │
│ UsbMidiTransport (android.media.midi, SysEx, LZO)            │
└──────────────────────────────────────────────────────────────┘
                    │ USB-C OTG
              QME-200 / Matribox II Pro
```

### Módulos Gradle

| Módulo | Conteúdo | Testes |
|---|---|---|
| `android/` (raiz) | Gradle, versões, CI local | — |
| `:core` (Kotlin/JVM) | protocolo, codecs, LZO, pack, backup, flashmap, drums, level (BS.1770), `ModuleBuilder`, update de firmware sobre `Transport` | JVM, sem Android |
| `:app` (Android) | atividade, WebView, bridge, USB MIDI, SAF, áudio, updater, foreground services, notificações | unit + instrumented mínimos |
| `:clonefit` (NDK) | wrapper JNI do `tools/clonefit` + NeuralAmpModelerCore | dourado `.nam` → `.clo` |
| `android/toolchain` (assets/jniLibs) | clang + lld para Android arm64, headers builtin, `src/sdk`, `wvfx.ld` | build dourado no aparelho |

`Transport` em `:core` expõe `send(bytes)`, `receive(timeout): bytes`, `close()` e um `name`; no app, a
implementação é `UsbMidiTransport`; nos testes, `FakeTransport` e um bootloader falso.

### A interface: shim + adaptação real

`studio/ui/src/lib/api.ts` já fala com `window.pywebview.api` (snake_case) e espera `pywebviewready`.
Para não reescrever o estado e as chamadas:

- `lib/native.ts` injeta um `window.pywebview = { api }` cujos métodos chamam
  `window.WaveodAndroid.invoke(id, método, argsJson)`.
- O Kotlin responde depois com `evaluateJavascript` (`__waveodResolve(id, json)` /
  `__waveodReject(id, mensagem)`); a Promise resolve/rejeita como hoje.
- Dispara `pywebviewready` quando a ponte está pronta; `connectBackend()` não muda.
- `window.WaveodAndroid` só existe no APK; no navegador o comportamento atual (demo) continua.

Além do shim, **as telas são adaptadas** (G7):

- **Breakpoint 1100 px**: acima disso, o layout desktop atual fica como está; abaixo, entra o layout
  mobile.
- **Navegação**: a barra superior vira uma barra compacta (marca, tela atual, ações) e um botão de
  menu abre uma folha com as nove telas, o idioma e o status. Sem depender de hover.
- **Grade**: o `fit`/`scale` que já existe vira pan + pinça; arrastar bloco e inserir em vãos passa a
  usar **Pointer Events** (long-press para pegar), com a ação **“Mover para…”** na folha do bloco como
  alternativa acessível; toque seleciona, a lixeira/power ficam no painel; navegador e painel de knobs
  viram folhas inferiores (bottom sheets) com alça.
- **Presets**: cartões em 1–2 colunas, detalhe em folha; busca no topo; renomear/mover/copiar/exportar
  em botões (sem F2, Ctrl+C/Ctrl+V obrigatórios); o clipboard interno continua.
- **Controles**: lista de teclas em chips horizontais, editor de link empilhado, moduladores com o
  mesmo desenho e controles maiores.
- **Efeitos, NAM, IRs, Bateria, Global, Desempenho, Pedal**: cartões empilhados, tabelas com rolagem
  horizontal, diálogos em tela cheia, ações destrutivas com confirmação.
- **Toque**: alvos ≥ 44 dp, sem ação só de hover; `title` vira texto visível ou toque longo; áreas
  seguras (notch, barra do sistema); retrato e paisagem; teclado/mouse continuam funcionando.
- **Identidade**: cores, tipografia e ícones do pedal (`DESIGN.md`); nada de linguagem visual nova.

### Transporte USB MIDI

- `MidiManager.getDevices()`; escolhe a porta cujo nome contém `matribox`/`qme`/`sonicake`; se houver
  ambiguidade ou nenhuma, mostra a lista.
- Abre `openInputPort`/`openOutputPort`; `MidiReceiver` remonta SysEx (buffer até `0xF7`) e entrega
  mensagens completas; `MidiSender` envia SysEx com timestamp `-1`.
- O protocolo usa LZO (porta de `lzo1x_store`/`lzo1x_decompress`) e pacotes SysEx; fatiamento e
  timeouts seguem `htmidi.py` (2 s de envio, resposta com prazo).
- Reconexão: `registerDeviceCallback` + varredura de 1,5 s sem pedal; verificação de 2 s com pedal.
- Update de firmware: após o reboot, o dispositivo sai e volta como bootloader; o app espera, reabre a
  porta e continua. Cancelar para no próximo pacote.

### Protocolo e codecs (porta 1:1)

| Python | Kotlin (`:core`) |
|---|---|
| `protocol.py` | `Pedal`, comandos, `describe`, rig, settings, latency, library, clones, flash, bench |
| `usb/htmidi.py` (framing/LZO) | `SysexCodec`, `Lzo` |
| `wvpreset.py` | `Preset`, chunks, `Slot`, `Route`, cenas, moduladores |
| `controls.py` | `ControlsTable`, links, curvas, textos |
| `wvlib.py` | `EffectLibrary` |
| `pack.py` / `backup.py` / `blockpaste.py` / `favorites.py` | idem |
| `irs.py` (+ `irwav`) | `IrStore`, conversão WAV→1024 amostras/44,1 kHz |
| `nam.py` | `NamCapture` (A2-Lite, 48→44,1 kHz) |
| `drums.py` | `DrumPattern`, MIDI→ritmo |
| `flashmap.py` | `FlashMap` |
| `clonefit.py` | `CloneFit` via JNI (`:clonefit`) |
| `level.py` | `Loudness` (K-weighting + BS.1770 gating) |
| `reamp.py` | `ReampPlayer` com `AudioTrack` USB |
| `bench.py` / `tools/wvfx.py build` | `Bench`, `ModuleBuilder` + toolchain embarcado |

Regra: **bytes de entrada desconhecidos são preservados** como no Python (`chunks` crus), e todo
encode/decode tem teste dourado contra arquivos gerados pelo backend Python.

### Compilar `.c` no celular (Desempenho completo)

O `tools/wvfx.py build` compila com `--target=armv7em-none-eabihf`, `-ffreestanding`, `-nostdlibinc`,
`-O2`, e liga com `src/sdk/wvfx.ld` usando o `ld.lld`; depois reescreve o ELF para o formato do loader
(`convert`). Para fazer isso no aparelho:

- embarcar **clang e lld para Android arm64** (backend ARM + headers builtin) em `jniLibs`, com os
  avisos de licença; executar do `nativeLibraryDir` (não da pasta gravável);
- portar o driver de `wvfx.py` para `ModuleBuilder`: as mesmas flags, `src/sdk/*` e `wvfx.ld` como
  assets, e o `convert` do ELF em Kotlin (regiões `ER_*`, relocações ABS32, rejeição de estáticos
  mutáveis);
- validar no aparelho: compilar `src/blocks/stereo_util.c`, comparar a estrutura do ELF com o build de
  desktop e medir o CRC de saída no pedal/emulador (não precisa ser byte a byte, precisa soar igual);
- expor o log do compilador na tela, como o Studio faz; um `.c` que não compila mostra as palavras do
  clang e não envia nada.

### Atualizações

**Do app (G5)** — `AppUpdater`:

1. consulta `https://api.github.com/repos/PedroCamargo-dev/waveod/releases/latest` (configurável no
   build; ignora draft/prerelease e releases sem APK);
2. compara `versionName` com a tag (`vX.Y.Z`);
3. baixa o `*-android.apk` (Wi-Fi por padrão; dados móveis só com opção ligada) para o cache;
4. confere o SHA-256 publicado em `SHA256SUMS.txt`;
5. instala via `PackageInstaller` (ou `ACTION_VIEW` como fallback), com uma confirmação do Android;
6. notifica “versão X pronta” e mostra um cartão no app. Checagem no início e a cada 12 h;
7. pede `POST_NOTIFICATIONS` no Android 13 quando o usuário liga os avisos.

**Do firmware (G6)** — `FirmwareUpdater`:

1. consulta o mesmo release, acha `waveod-vX.Y.Z.bin`, lê o cabeçalho (QME-200, tamanho, checksum);
2. compara a **tag da release** com `pedalInfo().version` (a versão do waveod, ex. `v0.3.0`). O campo
   `version` do cabeçalho (`V122`) é a versão do firmware original, constante, e **não** entra na
   comparação; serve só para modelo/checksum;
3. baixa e confere o SHA-256;
4. com o pedal respondendo: faz o **backup imediatamente antes de gravar**, dentro da ação confirmada
   (não no download), valida que o `.wvbak` abre, e guarda uma cópia no app (opcional: “Salvar
   cópia…” via SAF);
5. mostra um resumo (de → para, presets salvos) e pede **uma confirmação**;
6. grava as quatro seções com progresso e cancelamento, como o Studio; ao fim, relê o pedal;
7. **restaura o backup automaticamente** (presets e tabela global) quando ele foi feito e o manifesto
   é compatível; se a restauração falhar, mantém o arquivo, avisa e não finge sucesso.

Casos sem resposta (`boot`, `silent`, pedal com firmware original):

- o app **oferece** o update (é o caminho de recuperação), mas o backup não é possível;
- exige um aceite explícito “**sem backup**” antes de gravar, com o aviso de que os presets serão
  substituídos;
- pedal com firmware original (`NotWaveod`): identificado pela porta e pela resposta; o update instala
  o waveod da release e o resumo diz isso.

**Do estado (G4)** — o mesmo laço de sincronização do Studio: relê tudo ao conectar, segue edições
vivas, detecta queda, volta sozinho e explica o modo 2-In/2-Out sem MIDI. Nada de botão “atualizar”.

### Arquivos (SAF)

- `pickPreset`, `pickBackup`, `pickNam`, `pickIr`, `pickMidi`, `pickModules`, `pickFirmware`,
  `pickDump`, `pickBenchModule` viram `ACTION_OPEN_DOCUMENT`; o conteúdo é copiado para
  `cache/imports/<nome>` e o caminho é devolvido nas mesmas formas JSON de hoje.
- Exportar usa `ACTION_CREATE_DOCUMENT`; o backend escreve pelo `ContentResolver` e devolve o nome de
  exibição.
- O botão único “Exportar” do preset não carrega formato; o Android mostra um **seletor de formato**
  antes do diálogo (`.wvpack` padrão, `.wvp` opção), como o desktop decide pela extensão. Backups,
  favoritos, dumps e reamp têm formato fixo.
- Backups automáticos e arquivos de trabalho ficam em `filesDir`/`cacheDir`; o usuário decide o que
  exportar. Um `FileProvider` compartilha backup, dump e APK baixado.

### Áudio (Reamp / Level)

- `AudioManager.getDevices(GET_DEVICES_OUTPUTS/INPUTS)` localiza o pedal (nome com `matribox`/`qme`).
- Reamp: `AudioTrack` com `CHANNEL_OUT_QUAD` (4 saídas), 44,1 kHz, float, `setPreferredDevice` para o
  pedal; o canal 3 recebe o loop; 1/2 em silêncio.
- Level: `AudioRecord` com **6 canais** (5.1), `setPreferredDevice` para a entrada do pedal; só os
  canais 3/4 (índices 2 e 3) entram no BS.1770.
- Se o aparelho expuser só estéreo, ou o device não abrir: as duas telas mostram “o Android expôs o
  pedal em estéreo; Reamp e Level volumes continuam no desktop” e o resto funciona. **Nada de simular
  áudio.**
- Fades de 5 ms, loop/parte e persistência do último arquivo/nível como no `reamp.py`.

### Tarefas longas

- Firmware, clonefit (NAM → Clone), Level, backup/restore e dump de flash rodam em **foreground
  service** com notificação e cancelamento (`connectedDevice`/`dataSync`; permissões do Android 14+).
- O progresso continua sendo lido pelo `progress()` que a interface já chama; a sessão do pedal segue
  serializada (uma chamada por vez), mas `status`/`progress` respondem sem esperar, como no
  `webapp.py`.

### i18n

`tools/gen_android_i18n.py` lê `studio/waveod_studio/i18n_strings.py` e gera
`android/app/src/main/res/values/strings.xml` + `values-pt-rBR`, `values-es`, `values-de`, `values-it`
para as mensagens do backend. Um modo `--check` no CI falha se estiver defasado. Os textos das telas
continuam no catálogo do `studio/ui`; nomes de menus, efeitos e parâmetros vêm do pedal.

### Identidade e build

- Pacote: `com.pedrocamargo.waveod`; nome exibido: **waveod Studio**; versão = `VERSION` (versionCode
  derivado da tag, ex. `0.3.0` → `300`).
- `minSdk 23`, `targetSdk 35`, `compileSdk 35`, AGP 8.7+, Kotlin 2.x, JDK 17, NDK r27.
- Assinatura de release com keystore estável em segredos do GitHub (`ANDROID_KEYSTORE_BASE64`,
  `ANDROID_KEY_ALIAS`, `ANDROID_KEYSTORE_PASSWORD`, `ANDROID_KEY_PASSWORD`). Builds de PR são debug.
- `android:extractNativeLibs="true"` para o clang/lld; `REQUEST_INSTALL_PACKAGES`, `POST_NOTIFICATIONS`
  e as permissões de foreground service declaradas.
- Sem dependências de UI nativa além do WebView; bibliotecas Kotlin: corrotinas e `org.json` (ou
  `kotlinx.serialization`, a decidir pelo builder).

## Fluxos principais

**Abrir o app**

1. WebView carrega a página por `WebViewAssetLoader`; `native.ts` instala o shim; `pywebviewready`.
2. `PedalSession` procura a porta; sem pedal, a tela de espera explica (ligue, cabo, porta ocupada,
   bootloader, protocolo antigo, modo 2-In/2-Out sem MIDI).
3. Conectado: lê info, presets, rig; as telas aparecem preenchidas.

**Editar ao vivo** — igual ao Studio: `edit`, `rigPlace`, `rigInsert`, `setSettings`; o pedal responde e
o app relê o necessário. A fila é serializada.

**Trocar de preset no pedal** — o app percebe na sondagem e relê o rig; nenhuma ação do usuário.

**Atualizar tudo**

- App: abre → checa → baixa → “Instalar” (1 toque).
- Firmware: abre → checa → baixa → confirma → backup → grava → restaura → relê.
- Estado: contínuo.

**Compilar um bloco** — Desempenho → escolher `.c` → compilar no aparelho com o toolchain embarcado →
mostrar o log → medir no pedal → comparar.

## Testes e verificação

- **`:core` (JVM)**: codecs contra fixtures geradas pelo backend Python (`tools/android_golden.py`):
  presets `.wvp`, tabelas de controle, `describe`, biblioteca, IRs, NAM, ritmos, settings, flashmap.
  Ida e volta byte a byte; chunks desconhecidos preservados.
- **Protocolo**: `FakeTransport` com respostas gravadas do emulador (`tools/emu.py` +
  `check_editor.py`), cobrindo `info`, `list`, `get/put`, `move/copy`, `describe`, rig, settings,
  library, clones, flash e bench; os mesmos casos de `studio/tests/test_emulator.py`.
- **Update de firmware**: máquina de estados de `studio/tests/test_update.py` portada para
  `FakeTransport`: seções, NAKs, timeout, cancelamento, pedal que não volta, **backup/restauração**,
  casos sem resposta e “sem backup”.
- **App updater**: JSON de releases, comparação de versão, SHA-256 errado, APK ausente, sem rede.
- **clonefit**: `.nam` de teste → `.clo` dourado, comparado com o binário de desktop.
- **ModuleBuilder**: compilar `src/blocks/stereo_util.c` no JVM? Não: o teste roda no aparelho/CI
  arm64; comparar ELF e CRC de saída com o desktop. No CI, um job de instrumentação ou um emulador
  arm64 roda o mesmo caso.
- **Level**: K-weighting e gating contra os valores de `test_level.py`.
- **Interface mobile**: `npm run check`; revisão visual em 390×844 (retrato), 844×390 (paisagem) e
  1280×800 (desktop intocado); checklist de toque (mover bloco, inserir, abrir folhas, exportar).
- **Instrumentado (pouco)**: WebView + bridge (chamada, erro, `pywebviewready`), SAF (importar/exportar
  com um `content://` de teste), `PackageInstaller` com um APK falso.
- **Manual, no aparelho do Pedro**: conectar, todas as telas, edição ao vivo, troca de preset no pedal,
  backup/restore, update de firmware real, áudio 6-in/4-out (Reamp/Level) e compilar um `.c`.
- **CI** (`.github/workflows/release.yml`, job `studio-android`): `npm ci && npm run build`, `./gradlew
  test lint assembleRelease`, `gen_android_i18n.py --check`, assinatura, `SHA256SUMS.txt`, artefato
  `waveod-studio-vX.Y.Z-android.apk` anexado ao release. O job `tests` continua rodando os testes
  Python e o `npm run check`.

## Entregas (marcos)

| Marco | Entrega | Critério de pronto |
|---|---|---|
| M1 | Esqueleto do APK, `WebViewAssetLoader` + shim, transporte USB, estado de link, casca mobile, Grade com toque | Instala no Android 13+; conecta; lê o preset, edita um knob e move um bloco por toque |
| M2 | Presets, backup/restore, SAF, telas mobile de presets; prova do toolchain | Importa/exporta/restaura; compila `stereo_util.c` no aparelho e mede no pedal |
| M3 | Controles, Efeitos, NAM (nativo e Clone), IRs, Bateria, Global, cada tela adaptada | Paridade e testes dourados; revisão visual nas duas orientações |
| M4 | Pedal (info, latência, update), dump de flash, Desempenho completo, Reamp/Level | Update real com backup e restauração; áudio conforme o aparelho; `.c` compilado |
| M5 | Updater do app, i18n gerada, CI, release assinado, documentação | APK no release; atualização de uma versão anterior pelo próprio app |

O caminho crítico é M1 (transporte + ponte + casca), M2 (toolchain) e M3/M4 (codecs, clonefit, áudio).
A interface mobile corre junto com cada tela, não no fim.

## Riscos e mitigações

| # | Risco | Mitigação |
|---|---|---|
| R1 | Reescrita divergir do Python (formato/bytes) | Testes dourados gerados pelo Python; nenhuma regra inventada; codecs preservam chunks |
| R2 | USB MIDI do Android fragmentar SysEx ou demorar | Remontagem até `0xF7`; testes de estresse com mensagens grandes; timeouts como no Studio |
| R3 | clonefit não compilar no NDK (Eigen/FFT) | Provar cedo com um `.nam` dourado; wrapper JNI; fallback executável em `nativeLibraryDir`; em último caso, bloquear só “NAM → Clone” com mensagem — nunca fingir |
| R4 | Áudio USB só em estéreo | Detectar e explicar; Reamp/Level desabilitados naquele aparelho; resto intacto |
| R5 | Update de firmware apagar presets / brick | Backup imediatamente antes + validação + restauração automática; confirmação; cabeçalho/checksum; cancelamento; “sem backup” só com aceite explícito |
| R6 | Atualização do APK recusada (assinatura) | Keystore estável desde a primeira release; versionCode crescente; CI assina sempre |
| R7 | Android matar o app no meio de um update | Foreground service com notificação; retomar/abortar com segurança; o pedal fica em bootloader e o app reconecta |
| R8 | Muitos aparelhos Android diferentes | Android 13+; teste no aparelho do Pedro; lista de portas; mensagens claras |
| R9 | Toolchain clang/lld no Android (build, licença, tamanho, execução) | Fixar versão e origem; empacotar em `jniLibs`; provar em M2; APK grande é consequência aceita; fallback `.elf` com mensagem honesta |
| R10 | Redesenho mobile estourar o prazo | Fazer tela a tela junto do marco; desktop intocado acima de 1100 px; revisão visual por orientação |
| R11 | WebView antigo em aparelho sem Play Services | Exigir WebView ≥ 105 e bloquear com instruções; documentar no release |
| R12 | APK de 200–300 MB | Avisar no release; instalação por sideload; opção futura de split por ABI |

## Decisões já tomadas

- Caminho **B** (Kotlin nativo + WebView), escolhido pelo usuário.
- Conexão **USB** apenas.
- **Android 6.0+** (`minSdk 23`).
- Atualizar **os três**: app, firmware e estado.
- **Redesenhar as nove telas** para celular, retrato e paisagem, com toque.
- **Paridade completa** no Desempenho: compilar `.c` no celular com clang/lld embarcados.
- Interface reaproveitada no código e adaptada no layout; shim para não reescrever o estado.
- Atualização do app: automática até o download; instalação com **1 toque**.
- Firmware: checagem, download e backup automáticos; gravação com **1 confirmação**; restauração
  automática do backup depois.
- Backup obrigatório quando o pedal responde; “sem backup” só com aceite explícito no bootloader.
- Reamp/Level: melhor esforço, dependente do áudio USB do aparelho, com mensagem honesta.
- Emulador, CLI e janela desktop ficam de fora.

## Em aberto (para o usuário)

- **Aparelho de referência**: modelo ainda não informado; o teste manual de áudio 6-in e do toolchain
  será nele. Não muda a arquitetura.
- **Nome/pacote**: proposto `com.pedrocamargo.waveod` / “waveod Studio”; trocar agora é barato.
- Confirmar que o repositório de releases é o fork `PedroCamargo-dev/waveod` (e não o upstream).

## Deixado ao construtor

- Organização interna das classes, nomes de pacotes Kotlin, escolha entre `org.json` e
  `kotlinx.serialization`, e detalhes de corrotinas.
- Origem exata do clang/lld Android arm64 (build próprio a partir de fonte fixada ou pacote
  reproduzível), flags de empacotamento em `jniLibs` e estratégia de fallback do R9.
- Como o wrapper JNI do clonefit é montado (CMake, fontes do `third_party/nam`, flags do NDK).
- Detalhes visuais das folhas, breakpoints intermediários e microinterações de toque, desde que a
  identidade seja a do pedal e o desktop continue igual.
- Formato do cartão “Atualizações” (onde aparece e como é traduzido), desde que Android-only.
- Estratégia de cache/limpeza de APKs, backups e logs do compilador.
- A ordem fina dos marcos e a divisão em PRs.
