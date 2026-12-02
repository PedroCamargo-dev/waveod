# Auditoria de Produto — waveod (fork PedroCamargo-dev)

**Data:** 01/12/2026
**Escopo analisado:** firmware `src/` (129 k linhas C/H, 24 telas LVGL, 195 arquivos de blocos), waveod Studio
(`studio/`, 15 k linhas Python + 18 k Svelte/TS), 24 documentos, i18n (1 794 chaves × 5 idiomas), suíte host,
simulador `waveod-sim`, emulador ARM `tools/emu.py` e o Studio rodando no navegador em modo demonstração.
**Não verificado:** pedal físico, áudio real, MIDI real, latência/CPU reais, uso por outras pessoas, issues/PRs do
upstream. Tudo o que depende disso está marcado `[NÃO VERIFICADO]` ou `[HIPÓTESE]`.

> As capturas de tela citadas (`out/audit/*.png`) são artefatos locais desta auditoria: `out/` está no `.gitignore`,
> então elas não entram no commit — se quiser, copie as que interessam para `docs/images/audit/`.

> **Contexto declarado pelo autor:** fork para **uso pessoal/portfólio**, com o pedal em mãos para testar.
> Sucesso em 90 dias = **rodar estável no próprio pedal** (ao vivo/estúdio), sem crash, sem perder preset, com som
> igual ou melhor que o original. O fork está **29 commits à frente** do upstream `zxmarcos/waveod`
> (`git log origin/main..HEAD --oneline | wc -l`).

---

## 1. Veredito

**Go com condições** — a engenharia é séria e mensurável (1 804 verificações host passando, emulador de ARM
rodando o firmware real, proteção contra crash com mensagem que nomeia preset/bloco/causa), e o objetivo é pessoal,
não comercial. Mas "estável no palco" **ainda não está provado**: o próprio `docs/verification.md` lista 11 fluxos
como *"Not run on the pedal yet"*, a home nova tem duas armadilhas de interação e o teste automatizado do Studio
está vermelho. Nada disso é bloqueante para ensaiar em casa; é bloqueante para **subir no palco com um build novo**.

| Dimensão | Nota (0–5) | Comentário |
|---|---|---|
| Valor / problema-solução (PO) | **4** | Resolve um problema real e caro (firmware aberto para um pedal fechado, NAM, roteamento paralelo) com escopo coerente. Falta um `PRODUCT.md` do firmware: o problema está no README, não num documento de produto. |
| Viabilidade de negócio (PM) | **3** | Como projeto pessoal/portfólio: viável. Como produto: depende de IP da Sonicake (blob e port dos efeitos no repositório), sem métricas, sem usuários, sem modelo. O fork de 29 commits sem release própria é risco de divergência. |
| Qualidade técnica (TL) | **4** | Profundidade de teste rara: port bit a bit dos 179 módulos stock, 1 804 checks host, emulador com áudio. Descontos: sem teste de UI, sem job de teste no CI, suíte do Studio vermelha. |
| Segurança e operação (TL) | **4** | Bootloader write-protected, watchdog verificado a cada boot, MODO SEGURO com mensagem excelente, rollback documentado. Desconto: 11 fluxos de hardware não validados, incluindo escrita em área nova da flash. |
| Clareza e usabilidade (UX/UI) | **3** | Sistema visual forte e consistente (mesma paleta/ícones no pedal e no Studio), erros bem escritos. Descontos: home travada parece editável e não dá feedback, o botão MENU não abre o MENU, contraste baixo no texto que explica tudo, tuner sem estado vazio. |

### 1.1 Correções aplicadas (mesma data, depois da auditoria)

Todos os 13 achados foram corrigidos ou reclassificados. Nenhum foi apenas "mitigado": cada um tem a verificação
que foi executada. As capturas do antes/depois estão em `out/fix/` (local, `out/` é ignorado pelo git).

| ID | Status | O que mudou | Como foi verificado |
|---|---|---|---|
| B01 | ✅ Corrigido | Girar um knob ou tocar uma célula na home travada mostra o toast "SÓ VISUALIZAÇÃO · TOQUE EM EDITAR" (5 idiomas); o selo virou **EDITAR** com ícone de lápis (novo `icon_edit`); a linha de knobs já era esmaecida. | `waveod-sim`: `turn:K1` → `out/fix/04_locked_knob_toast.png` (antes não havia nada). |
| B02 | ✅ Corrigido | `BTN_MENU` na cadeia travada abre `SCR_MENU`, como o ≡. O atalho "MENU = editar o bloco" continua na cadeia destravada. | `waveod-sim`: `press:MENU` após o boot → menu (`out/fix/02_menu_from_button.png`); no emulador ARM, idem (`out/emu/menu.png`). |
| B03 | ✅ Corrigido | O patch de `webapp.htmidi.Port` saiu do import dos scripts (`install()` chamado em `main()`), em `test_link.py` e `test_update.py`. | `pytest studio/tests -q` → **5 passed** (era 1 failed/4 passed); `test_link.py` → 0 failed. |
| B04 | ✅ Corrigido | Job `tests` no release (Ubuntu: build host + `waveod-tests` + i18n + `npm run check` + pytest) e `attach` passou a depender dele. | YAML validado; o job ainda **não rodou** no GitHub (`[NÃO VERIFICADO]` até a próxima release). |
| B05 | ✅ Corrigido | O controle que pula o logo tem a soltura (e o hold) descartados; um footswitch no boot não troca bloco/preset. | `waveod-sim`: boot normal e `wait:500 press:A` deram **PNG idêntico** (`out/fix/11` vs `12`). |
| B06 | ✅ Corrigido | `C_OFF` #5E5C57 → #7E7B75 (**4,69:1**) e a dica da cadeia passou de `C_DIM` (2,17:1) para `C_LABEL` (**5,52:1**). | Fórmula WCAG sobre os tokens; `out/fix/01_locked_home.png`. |
| B07 | ✅ Corrigido | Tuner sem sinal mostra "Play a string" (5 idiomas) no lugar do traço cinza. | `waveod-sim` → `out/fix/06_tuner_empty.png`. |
| B08 | ✅ Corrigido | README agora declara o fork, o logo do boot e mantém a licença/autoria de Marcos; a linha do `assets/logo` foi corrigida. | Leitura do README; nenhuma mudança no `LICENSE` (MIT preservada). |
| B09 | 🔁 Reclassificado | **Não travava**: o emulador roda ~3 ms de firmware por segundo e 200 ms de boot levam ~63 s; 400+800 ms passam de 10 min. Rodei o check até o fim: **0 failed**. Adicionei progresso (`emulador: boot…`, `USB…`, `pronto`) e documentei a lentidão. | `python3 tools/check_midi.py out/QME-200_waveod.bin` → todas as linhas `ok`, `0 failed`. |
| B10 | 🔁 Reclassificado | **O timeout já existia**: `protocol.py` usa 4 s por requisição e converte em `NotWaveod`; a UI mostra o erro (`store.svelte.ts:115`). O "loading de 5 s" era o atraso simulado do backend de demonstração. | Leitura de `protocol.py:143,166-174` e `htmidi.transact:544-565`; `test_link.py` passa. |
| B11 | ✅ Corrigido | CHANGELOG ganhou a seção **Unreleased** com o trabalho do fork; os 3 planos ganharam linha de status ("implemented"). | Leitura; `VERSION` continua 0.2.1, correto para o que não foi lançado. |
| B12 | ✅ Corrigido | `studio/PRODUCT.md`: as 9 abas são Svelte e o idioma segue o sistema (5 idiomas), não pt-BR fixo. | Leitura. |
| B13 | ✅ Corrigido | Alemão: `DRUMS` → **SCHLAGZEUG**, `TUNER` → **STIMMGERÄT** (menu e tabela de funções). | `waveod-sim --lang 3` → `out/fix/21_de_menu.png`; sem clipping. |
| B14 | 🟠 **Novo — achado no hardware, não corrigido** | Protocolo 15: depois de **qualquer** comando `CONTROLS` (mesmo com estado vazio), o `SCREEN` (0x1F000021) deixa de responder naquela conexão; `INFO`, `RIG`, `PRESETS` e `FLASH_STATUS` continuam instantâneos. Abrir outra conexão resolve. | Repro: `p.controls(); p.screen()` → timeout; `p.info(); p.screen()` → 522 240 B em 17 s. Testado no pedal real (v0.2.1+e4adf8b). | `p.controls()` no mesmo `Pedal`, depois `p.screen()`. | Investigar o `screen()` do firmware (parece que o `ui_screen()`/buffer fica inválido após o `remote_apply`); enquanto isso, ler a tela em conexão nova. | M (meio dia) |

**Verificação final da árvore:** `waveod-tests` **1 804 checks / 0 falhas**; `i18n.py check --strict`
**1 796 chaves ×5 / 0 erros**; `svelte-check` **0/0**; `pytest` **5 passed**; emulador ARM boot + áudio (20 blocos)
e MENU pela tecla física; simulator com os 5 idiomas. **O que continua com o autor:** os 11 fluxos de hardware do
`docs/verification.md` (precisa do pedal) e o teste do job `tests` no GitHub.

---

## 2. Respostas diretas

- **É 100% viável?** **Não.** Falta ~1 semana de validação no pedal (os 11 fluxos do `verification.md`) e a
  correção de 2 armadilhas de interação. O núcleo (boot, áudio, troca de preset, save, crash) está provado em
  emulador/testes; o que depende do hardware não está.
- **Contém bugs?** **Sim: 13 achados — 0 críticos, 5 altos, 5 médios, 3 baixos.** Nenhum caminho de **perda de
  dados** foi encontrado: o record store tem 600 gravações + cortes de energia simulados byte a byte idênticos e os
  120 presets de fábrica reencodam byte a byte. O bug real mais objetivo era um **teste automatizado do Studio que
  falhava** (`pytest`: 1 falhou, 4 passaram) por poluição de módulo entre arquivos de teste. **Todos os 13 foram
  corrigidos ou reclassificados na mesma data — ver 1.1** (B09 e B10 não eram bugs: lentidão sem progresso e timeout
  que já existia).
- **O que validar primeiro?** (1) troca de preset + spillover + MODO SEGURO **no pedal, ao vivo**; (2) MIDI TRS/USB
  e footswitches do show; (3) gravar → reiniciar → o preset e as configurações voltam, depois da home nova.
- **Um usuário novo entende sozinho?** **Parcialmente (3/5).** O Studio: sim (4/5, a Grade é auto-explicativa). O
  pedal: **não (2,5/5)** — no boot aparece "PEDRO CAMARGO" e não o produto; a home abre travada com o texto de
  ajuda no menor contraste da tela; tocar um bloco mostra knobs que **não respondem**; o botão físico MENU não abre
  o MENU. Confiança: `[FATO]` para os comportamentos observados, `[HIPÓTESE]` para o que um usuário faria (não
  houve teste com pessoas).

---

## 3. Bugs e riscos

| ID | Sev. | Tipo | Descrição | Evidência | Como reproduzir | Correção sugerida | Esforço |
|---|---|---|---|---|---|---|---|
| B01 | 🟠 | UX / falha silenciosa | Na home travada, tocar um bloco seleciona e mostra a linha de knobs (MIX 20 / PRE DELAY 25 ms / DECAY 50). Girar K1 ou tocar a célula **não faz nada e não avisa**. Contradiz o princípio do próprio produto ("Nothing silent: every refused edit says why"). | `src/ui/screens/scr_chain.c:1265-1277` (trava antes do laço de knobs); screenshots `out/audit/97_locked_rvb.png` e `98_locked_rvb_turned.png` (idênticos); `99_locked_tap_cell.png`. | `waveod-sim ... wait:3500 tap:285,120 wait:400 shot:a turn:K1:4 wait:500 shot:b` → `a` e `b` iguais. | Mostrar toast "SÓ VISUALIZAÇÃO · toque no cadeado" em qualquer edição recusada; desenhar a linha de knobs esmaecida/travada; transformar o selo em botão de ação "EDITAR". | P (2–4 h) |
| B02 | 🟠 | Consistência / paridade | O botão físico **MENU** (push do encoder grande) **nunca abre a tela MENU**: na home travada não faz nada; na home destravada abre a edição do bloco (`scr_chain.c:1279-1291`). O MENU só é alcançável tocando o "≡", que não tem equivalente físico — quebra a regra "toda ação de toque tem equivalente em botão/encoder". O próprio plano do autor assume `press:MENU` abrindo o MENU. | `src/ui/ui.c:687-719` (`global_input` sem `BTN_MENU`); `src/ui/widgets/top_bar.c:398-402` (o ≡ é só gesto); `docs/controls.md` ("≡ opens MENU"); `docs/superpowers/plans/2026-11-30-tela-inicial.md` Step 5. | `waveod-sim ... wait:3500 press:MENU wait:800 shot:x` → tela continua a cadeia (`out/audit/30_menubtn.png`). | Tratar `BTN_MENU` como "abrir MENU" quando a tela não o usa (home travada, abas, PRESETS) e documentar; ou trocar o atalho da home para "segurar MENU". | M (4–8 h) |
| B03 | 🟠 | Bug de teste | `pytest` do Studio falha em `test_port_backend`: `'AppPort' object has no attribute 'backend'`. Causa: `test_update.py` troca `webapp.htmidi.Port` no **import** e, como é o mesmo módulo, contamina `test_rawmidi`. Agravante: o pytest só coleta 5 testes — os testes que importam (`test_emulator.py`, o que valida o protocolo contra o firmware) são scripts com `main`, não são descobertos. | `studio/tests/test_update.py:138`; `studio/tests/test_rawmidi.py:129`; `pytest --collect-only` → 5; execução: `1 failed, 4 passed`. | `cd studio && python3 -m pytest tests -q` / `--collect-only` | Restaurar o patch em fixture (`monkeypatch`/`try/finally`); transformar os scripts em testes coletáveis e rodar pytest no CI. | P (1–2 h) |
| B04 | 🟠 | Operação/CI | O workflow de release **não roda nenhum teste** (host, Studio, UI): só `i18n.py check`, build e empacotamento. Uma release pode sair com a suíte vermelha (como está hoje). | `.github/workflows/release.yml` (nenhuma ocorrência de `waveod-tests`, `pytest`, `npm run check`). | `grep -n "waveod-tests\|pytest" .github/workflows/release.yml` → vazio. | Job `tests` (host + `npm run check` + `pytest`) e `needs: tests` no `attach`. | M (2–4 h) |
| B05 | 🟠 | UX / live | Pressionar um footswitch durante o logo de boot **executa a ação** (não só pula a animação): A em 01A liga DYN 2/MOD/DLY e deixa o preset **EDITADO**. Um toque na tela, no mesmo instante, apenas pula o logo (assimetria). Risco de mudar o som sem querer no power-on. | `out/audit/100_boot_skip_fs.png` == `102_after_A.png`, e ambos ≠ `101_boot_skip_tap.png` (que é igual ao boot normal); ícone de salvar aceso (âmbar) = EDITADO. | `waveod-sim ... wait:500 press:A wait:2500 shot:x`; comparar com `wait:500 tap:70,85 wait:2500 shot:y`. | Consumir a borda de subida/solta do footswitch que pulou o boot (ignorar a primeira ação), ou documentar "o primeiro toque num footswitch no boot só pula o logo". | P (2–4 h) |
| B06 | 🟡 | Acessibilidade | Textos funcionais abaixo de 4,5:1: blocos desligados `C_OFF #5E5C57` = **2,97:1**; a dica que explica a home travada `C_DIM #4A4844` = **2,17:1**. Ironicamente, a instrução mais importante da tela é a menos legível. | `src/ui/theme.h:16-17`; `src/ui/widgets/block.c:13`; `src/ui/screens/scr_chain.c:855`; cálculo WCAG sobre `#0A0A09`; `out/audit/13_boot_3900.png`. | Abrir qualquer screenshot da home e medir os dois tokens; ou `python3` com a fórmula de luminância. | Subir `C_OFF`/`C_DIM` para ≥4,5:1 quando usados como texto (ou usá-los só em traço/ícone); manter o cinza baixo só em decoração. | P (1–2 h) |
| B07 | 🟡 | UX / estado vazio | Tuner sem sinal mostra um retângulo cinza (o traço "–" em fonte 140) e a agulha parada, **sem instrução**. Um usuário novo não sabe se o pedal travou ou se é só tocar uma corda. | `out/audit/42_tuner.png`; `src/ui/screens/scr_tuner.c:173-175`. | `waveod-sim ... wait:3500 tap:17,22 wait:300 tap:195,115 wait:400 shot:t`. | Estado vazio: "TOQUE UMA CORDA" sob o traço, e "SEM SINAL" quando a entrada está muda há N s. | P (1–2 h) |
| B08 | 🟡 | Marca / documentação | O boot mostra **"PEDRO CAMARGO"**, mas o README diz que o boot usa o logo waveOD (`README.md:95`), o `LICENSE` é de **Marcos Medeiros** (`LICENSE:3`) e o `mkimages.py` fixa `pedro_camargo.jpeg` como padrão. Para portfólio é uma decisão legítima; como está, o produto não se apresenta. | `tools/mkimages.py:21`; `assets/logo/pedro_camargo.jpeg`; `out/audit/11_boot_1300.png`; `README.md:95`; `LICENSE:3`. | Abrir `out/audit/11_boot_1300.png`. | Escolher: (a) boot com marca waveod + "por Pedro Camargo" discreto; ou (b) assumir o fork e atualizar README/LICENSE/logo. Não deixar os três divergentes. | P (1–2 h) |
| B09 | 🟡 | Ferramenta | **Reclassificado em 1.1: não trava — é lento.** O emulador roda ~3 ms de firmware por segundo (200 ms = 63 s), então sem progresso parecia travado; o check completo passa com `0 failed`. Progresso adicionado. | Execuções com `timeout` de 60/100/240 s (saída vazia) e a execução completa no log. | `python3 -u tools/check_midi.py out/QME-200_waveod.bin` (10–20 min). | `--timeout` + linhas de progresso. | P (1 h) |
| B10 | 🟡 | Risco (não confirmado) | **Reclassificado em 1.1: o timeout já existia.** `protocol.py` espera 4 s por requisição e devolve `NotWaveod`; a UI mostra o erro. O loading de ~5 s observado era o atraso do backend de demonstração. | `studio/waveod_studio/protocol.py:143,166-174`; `usb/htmidi.py:544-565`; `store.svelte.ts:115`. | — | Nada a corrigir; se um dia o pedal pendurar a porta, o erro aparece em 4 s. | — |
| B11 | 🟢 | Higiene de release | 29 commits (home/boot novos, Linux/rawmidi, safety) **sem entrada no CHANGELOG** e `VERSION` ainda `0.2.1`; os planos em `docs/superpowers/plans/` estão com todos os `- [ ]` abertos mesmo com o trabalho feito. | `git log origin/main..HEAD --oneline | wc -l` = 29; `CHANGELOG.md` (topo v0.2.1); `docs/superpowers/plans/2026-11-30-tela-inicial.md`. | Comandos acima. | Fechar `v0.2.2` no CHANGELOG e marcar os planos como concluídos (ou apagar). | P (1 h) |
| B12 | 🟢 | Documentação | `studio/PRODUCT.md` está desatualizado: diz que "as abas fora da GRID ainda vivem no app Tkinter" (as 9 abas já são Svelte) e que "o idioma da UI é pt-BR, como no pedal" (o padrão do firmware é **inglês**, `src/model/settings.c:22`, e o Studio segue o sistema). | `studio/PRODUCT.md` ("Capabilities and Constraints"); `src/model/settings.c:22`; `studio/ui/src/lib/i18n.svelte.ts:5`. | Ler os dois arquivos. | Atualizar PRODUCT.md; decidir se o padrão do pedal vira pt-BR. | P (1 h) |
| B13 | 🟢 | i18n | No alemão, 5 dos 8 cards do MENU continuam em inglês (TUNER, PRESETS, LOOPER, DRUMS, GLOBAL) enquanto KETTE/STEUERUNG/GLOBALER EQ estão traduzidos. Consistente com "nomes de efeito ficam como são", mas é ambíguo para um usuário DE. | `out/audit/51_chain_de.png`. | `waveod-sim --lang 3 ... tap:17,22 shot:m`. | Revisar se esses 5 são nomes próprios (podem ficar) ou traduzir. | P (30 min) |

| B14 | 🟠 | Protocolo 15 (novo, 01/12) | Ler a tela pela USB logo depois de um comando `CONTROLS` dá timeout; os comandos pequenos continuam respondendo e uma conexão nova resolve. Achado no pedal real. | `p.controls(); p.screen()` → timeout (33 s); `p.info(); p.screen()` → 522 240 B em 17 s. | `Pedal()` → `controls()` → `screen()` no mesmo objeto. | Investigar o `screen()` do firmware após `remote_apply`; workaround: conexão nova para ler a tela. | M |

**Contagem:** 🔴 0 · 🟠 5 · 🟡 5 · 🟢 3 (B01-B13) + **B14 novo** (🟠).

---

## 4. Achados por papel

### PO — valor e escopo

1. **O problema é real e o escopo é honesto** `[FATO]`. Um firmware aberto que mantém presets/IRs/Clone e põe NAM,
   roteamento paralelo e motor próprio no mesmo hardware é um problema caro que ninguém resolve de graça.
2. **O "momento aha" está no Studio, não no pedal** `[HIPÓTESE]`. Montar a cadeia na Grade (arrastar, ouvir, salvar)
   é muito mais rápido que na tela de 480×272. Para o objetivo "estável no meu pedal", o fluxo que importa é
   boot → preset → tocar → trocar; a Grade é bônus.
3. **Falta o documento de produto do firmware** `[FATO]`. Há `studio/PRODUCT.md`, mas não há `PRODUCT.md` na raiz:
   personas, "o que é sucesso" e limites do firmware vivem só no README. Para portfólio, isso é conteúdo que falta.
4. **Critérios de aceite ausentes** `[FATO]`. Proponho os 4 abaixo (seção 6) para os fluxos de palco.

### PM — produto e riscos

1. **Dependência de IP de terceiro** `[FATO]` (blob oficial no repo) + `[HIPÓTESE]` (posição jurídica). Para uso
   pessoal, irrelevante; para publicar release/portfólio público, é a exposição principal: o `.bin` da Sonicake é
   redistribuído e os efeitos são portados do código dela. O `THIRD_PARTY.md` reconhece, mas licença de firmware
   OEM não é MIT.
2. **Divergência do upstream** `[FATO]`: 29 commits, 92 arquivos, +10 k/−11,5 k linhas, incluindo transporte Linux
   (`rawmidi.py`, `run_linux.py`, `flash.py`) e `safety.c`. Sem release própria e sem PR, o fork vira uma linha
   paralela que ninguém revisa. Para portfólio isso é bom (trabalho próprio); para manutenção, é dívida.
3. **Métricas de sucesso do objetivo pessoal** `[HIPÓTESE]`: (a) 0 crash/0 save falho em 10 h de uso; (b) troca de
   preset < 50 ms percebida; (c) som indistinguível do stock em A/B cego; (d) 0 perda de preset em 30 power-cycles.
4. **Risco de "demo bonita, hardware não"** `[FATO]`: o Studio em modo demonstração é convincente (9 abas, knobs,
   medições), o que pode mascarar que Efeitos/IRs/NAM/Pedal no hardware real não foram exercitados nesta auditoria.

### TL — bugs e viabilidade técnica

1. **A base é sólida** `[FATO]`: `waveod-tests` → **1 804 checks, 0 falhas**; `i18n.py check --strict` → 1 794 chaves
   ×5, **0 erros**; `svelte-check` → **0 erros/0 warnings**; emulador ARM → boot ok, 30 blocos de áudio, pico 0,023,
   238 959 instruções/bloco no preset 01A; MODO SEGURO e PEDAL REINICIADO com mensagem que nomeia preset/bloco/causa
   (`out/audit/80_crash_reboot.png`).
2. **Sem teste de UI e com testes "invisíveis"** `[FATO]`. As 24 telas são verificadas por screenshot manual
   (`docs/verification.md`), não por golden images. E no Studio o `pytest` coleta 5 testes: `test_emulator.py` (o que
   exercita cada operação do protocolo contra o firmware) e os demais são scripts com `main` que ninguém roda sem
   saber o comando. As mudanças de home/boot (29 commits) não têm teste automatizado.
3. **Correções de risco recém-feitas merecem atenção** `[FATO]`: `safety.c` agora **mantém** o watchdog ligado quando
   o clock medido é inesperado e verifica a taxa armada (o comentário cita um travamento de 8 min em 27/11); isso é
   exatamente o tipo de mudança que precisa de um teste no pedal, não só no emulador.
4. **Novos códigos no formato stock** `[NÃO VERIFICADO]`: `FSF_CTRL5=21`, `FSF_CTRL6=22` (`src/fw/preset_format.h:47`)
   preenchem códigos que o firmware original pode reservar. O editor original lê os campos de footswitch do preset;
   vale um teste de round-trip com ele.
5. **Ferramenta de verificação MIDI quebrada** `[FATO]`: B09 — justamente a área mais atrasada não tem check
   executável.

### UX/UI — clareza e uso

1. **O sistema visual é um dos pontos fortes** `[FATO]`: mesma paleta e ícones no pedal e no Studio, hierarquia
   correta (cor pertence ao efeito, chrome neutro), estados de erro ótimos. O Studio a 1 100×720 não corta nada
   (`out/audit/69_studio_min.png`).
2. **A home nova cria um "affordance" falso** `[FATO]`: B01. A tela inteira parece um editor, mas está travada e
   sem feedback. O cadeado é o único caminho, e o texto que o explica é o menor contraste da tela (B06).
3. **O botão MENU não faz o que o nome diz** `[FATO]`: B02.
4. **O boot não apresenta o produto** `[FATO]`: B08. Em 5 segundos, um usuário diria "é o pedal de alguém chamado
   Pedro Camargo", não "é o waveod".
5. **O Studio é o melhor onboarding do produto** `[HIPÓTESE]`: a Grade já vem com "WAVEOD CRUNCH" montada e dica de
   arrastar; a barra de status diz "demonstração / firmware / protocolo". É onde um visitante entende o valor mais
   rápido.

---

## 5. Validação de entendimento (UX)

> Tudo aqui é **simulado por inspeção de telas + leitura de código**. Não houve teste com pessoas. Marquei cada
> conclusão como hipótese.

### 5.1 Teste dos 5 segundos (simulado)

| Tela | O que a pessoa provavelmente diria | Veredito |
|---|---|---|
| Boot (`11_boot_1300.png`) | "É o pedal de alguém chamado Pedro Camargo." | ❌ não diz o produto |
| Home travada (`13_boot_3900.png`) | "É um editor de cadeia de efeitos, mas está bloqueado." | ⚠️ entende a metade |
| Studio Grade (`60_studio_grid.png`) | "Editor de pedaleira no PC; a cadeia é arrastável." | ✅ |
| Studio Presets (`61_studio_presets.png`) | "240 presets, alguns com cadeia; dá para editar/exports." | ✅ |

### 5.2 Teste do primeiro clique

| Tarefa | Onde a pessoa clicaria primeiro | Está certo? |
|---|---|---|
| Editar o reverb do preset atual (pedal) | num bloco (RVB) | ❌ seleciona e mostra knobs mortos; o caminho é o cadeado/EFX |
| Trocar de preset (pedal) | no nome do preset (topo) | ✅ |
| Abrir o menu (pedal) | no botão físico MENU | ❌ nada acontece; o caminho é o "≡" |
| Ajustar o drive (Studio) | no bloco Green Drive | ✅ (knobs aparecem; arrastar funciona — verificado: Drive 55→90) |
| Exportar um preset (Studio) | PRESETS → card → Exportar | ✅ |

### 5.3 Walkthrough cognitivo por persona

- **Guitarrista de palco (objetivo declarado):** liga → logo 3 s (pode pular) → cadeia travada → footswitch troca
  preset. Nas 3 primeiras ações ele sabe o que fazer, **desde que não toque em nenhum bloco**. Se tocar, tenta girar
  o knob e conclui que "o pedal travou". O texto de ajuda não é legível o suficiente para corrigir isso.
- **Produtor em casa (Studio):** Grade → escolhe preset → arrasta efeito → gira knob → Salvar. Fluxo claro e com
  feedback (botão Salvar acende). O ponto de atrito é a diferença de modelo mental entre "Grade" (edita ao vivo) e
  "Presets" (gerencia) — resolvida pelos rótulos.
- **Curioso/técnico (SDK/efeitos):** Efeitos → módulo → knobs/ranges → instalar. A tela explica o que é e onde
  aparece no pedal. Bom.

### 5.4 Microcopy — termos confusos e substitutos

| Hoje | Problema | Sugestão |
|---|---|---|
| `VIEW ONLY` (selo) | Descreve o estado, não a ação | `EDITAR` (ação) + estado secundário `só leitura` |
| `TAP THE LOCK OR EFX TO EDIT` | "lock" é o ícone, não um alvo nomeado | `TOQUE EM EDITAR (OU EFX)` |
| `01A Matribox II PRO` | O nome do preset é o nome do produto; parece título | `01A · MATRIBOX II PRO` ou nome do preset em destaque, produto no selo do sistema |
| `C1` | Cena, sem rótulo no botão | `CENA 1` no tooltip/segurar, ou `C1` com ponto de cor |
| `1/2` (paginação de knobs) | Parece página de wizard | `KNOBS 1/2` ou setas mais evidentes |
| `(empty)` | ok, mas em inglês por padrão | traduzido — já existe (`(vazio)`); só depende do idioma |
| Tuner vazio: `–` | parece travado | `TOQUE UMA CORDA` |

### 5.5 Acessibilidade básica

- **Contraste:** 2 tokens falham (B06). O resto passa com folga (texto 16,6:1; label 5,2:1; acentos 9–12:1).
- **Alvos de toque:** no pedal, blocos 44×44 e botões de 36 px numa barra de 44 px (~7 mm) — abaixo dos 44 px/9 mm
  recomendados; aceitável num painel de 480×272. O alvo do selo é 158×42, mas o cadeado desenhado dentro dele é bem
  menor, e é o alvo mais crítico da tela (é a única saída da home travada). No Studio, blocos de 84×84.
- **Teclado/leitor de tela (Studio):** `lang="pt-BR"`, 0 controles sem nome acessível, 0 botões < 24 px, 1 imagem
  sem `alt` (logo decorativo). Bom.
- **Paridade pedal:** ações de toque sem equivalente físico: abrir MENU (≡), trocar o modo pelos cards do topo,
  abrir a lista de presets pelo nome. Para o objetivo pessoal, tolerável; para "entender sozinho", não.

### 5.6 Roteiro de teste com usuários reais (think-aloud, 4 pessoas)

**Perfil:** dono de QME-200 que nunca viu waveod. **Duração:** 30 min. **Setup:** pedal com build atual, sem ajuda.

| # | Tarefa | Pergunta de compreensão | Critério de sucesso |
|---|---|---|---|
| 1 | "Ligue o pedal e toque o preset 01A." | "O que você acha que acabou de abrir?" | toca em < 30 s, sem pedir ajuda |
| 2 | "Deixe o reverb mais longo neste preset." | "Por que o knob não mexeu?" (se travar) | encontra o cadeado/EFX em < 30 s |
| 3 | "Salve numa posição livre e desligue/ligue." | "O que mudou depois de salvar?" | preset persiste; sem dúvida sobre o que foi salvo |
| 4 | "Troque para o preset seguinte no meio de uma frase." | "O som cortou? O delay continuou?" | troca < 50 ms percebidos; spillover audível |
| 5 | Studio: "Monte Gate → Drive → Amp → Cab → Delay e salve no pedal." | "O que é a Grade? O que é Presets?" | preset aparece no pedal em < 3 min |

**Métricas:** tempo até concluir, nº de erros, nº de pedidos de ajuda, SUS curto (2 perguntas), e uma pergunta
aberta: "o que você achou que este produto faz?" (para o teste dos 5 segundos).

---

## 6. Plano de validação

| Hipótese | Como testar | Métrica | Critério de aceite | Esforço |
|---|---|---|---|---|
| O firmware é estável em uso real (objetivo declarado) | 3 sessões de 1 h: trocar presets, editar, salvar, power-cycle; MODO SEGURO e TRAVAR PROGRAMA em GLOBAL › SISTEMA | crashes, saves falhos, presets perdidos | 0 crash, 0 save falho, 0 preset perdido em 30 power-cycles | M |
| O spillover funciona no hardware como no emulador | `docs/verification.md` "Spillover on the pedal" (5 passos) | corte audible, `Rastros`/`cortados por CPU` no diagnóstico | sem clique; tail até 10 s; sem sobrecarga | P |
| MIDI TRS/USB do show funciona | "MIDI on the pedal" (5 passos) + pedal board com controlador | program change carrega preset; clock segue | 100% dos PCs corretos; clock estável | M |
| O watchdog protege como o emulador diz | "Protection, clock and LEDs on the pedal" (8 passos) | reinício após TRAVAR/TRAVAR SEM INTERRUPÇÕES | reinicia em 1,5 s / 3 s; sem loop de reboot | M |
| A home travada não atrapalha no palco | 5 guitarristas, tarefa 2 do roteiro | tempo até destravar / desistências | ≥ 4/5 destravam em < 30 s sem ajuda | P |
| O preset gravado é o mesmo no firmware stock | salvar em posição livre, instalar stock, abrir | igualdade do preset | byte a byte / campos visíveis idênticos | M |
| O Studio acompanha o pedal em tempo real | Grade + pedal: girar knob no pedal e ver no app; editar no app e ouvir | latência de espelhamento, divergências | < 200 ms; nenhuma edição perdida | M |
| CTRL 5/6 e a nova ordem de funções não quebram o editor original | abrir preset com CTRL5/6 no editor oficial | leitura correta / campos | nenhum campo trocado ou perdido | M |
| O usuário entende sem ajuda (Studio) | teste com 4 pessoas, tarefa 5 | sucesso, SUS | 4/4 concluem; SUS ≥ 75 | G |

### 6.1 O que visualizar (dashboards e diagramas)

**Dashboard mínimo (planilha basta) para o objetivo pessoal:** por sessão — data, build (`v0.2.1+e55`), preset,
carga DSP (%), pior bloco (ms), crashes, saves, percepção A/B vs stock (1–5). Isso responde "está estável?" com
dado, não impressão.

---

## 7. Visualizações

### 7.1 Fluxo de valor mínimo (pedal)

```mermaid
flowchart LR
  A[Power-on<br/>logo ~3 s] --> B{Preset carrega?}
  B -- não --> S[MODO SEGURO<br/>mensagem com causa]
  B -- sim --> C[Home: cadeia travada]
  C -->|footswitch| D[Troca de preset<br/>spillover]
  C -->|toque no bloco| E[Seleção + knobs<br/>mortos se travada]
  E -->|cadeado / EFX| F[Cadeia editável]
  F -->|toque no bloco| G[Editar parâmetros]
  G -->|SAVE| H[Gravar flash]
  D --> I[Tocar]
  G --> I
  H --> J[Reboot: preset volta]
```

### 7.2 Arquitetura simplificada

```mermaid
flowchart TB
  subgraph Pedal[i.MX RT1062 · 600 MHz]
    UI[LVGL 9.2 · 24 telas] --> MODEL[model/ rig · settings · assign]
    MODEL --> ENGINE[engine/ loader · chain · pools]
    ENGINE --> BLOCKS[blocks/ 195 arquivos<br/>stock port + próprios]
    BLOCKS --> DSP[audio DMA · codecs]
    FW[fw/ formatos stock<br/>presets · IRs · Clone] --> MODEL
  end
  subgraph PC[waveod Studio]
    WEB[Svelte 5 · 9 abas] --> API[webapp.Api]
    API --> PROTO[protocol group 0xF]
  end
  PROTO <-->|USB MIDI| UI
  EMU[tools/emu.py<br/>Unicorn ARM] -.testa.-> ENGINE
```

### 7.3 Wireframe da home travada (correção de B01/B06)

```
┌──────────────────────────────────────────────────────────────┐
│ ≡   ▣  01A  MATRIBOX II PRO        BPM 120  VOL 40   C1  ⬤  │  ← ⬤ = salvar (âmbar se EDITADO)
│──────────────────────────────────────────────────────────────│
│ IN ─[DYN]─[DYN]─[WAH]─[DRV]─[AMP]─[CAB]                     │
│      └──[EQ]──[MOD]──[DLY]──[RVB]──[VOL]──[+]── OUT          │
│──────────────────────────────────────────────────────────────│
│  🔒 SÓ VISUALIZAÇÃO          ┌───────────────────────┐       │
│  Toque em EDITAR para mudar   │  ✎  EDITAR           │  ← ação, não estado
│  os efeitos.                  └───────────────────────┘       │
│──────────────────────────────────────────────────────────────│
│  MIX 20     PRE DELAY 25 ms   DECAY 50        ← esmaecido     │
│  (girar o knob aqui → toast: "SÓ VISUALIZAÇÃO · toque EDITAR")│
└──────────────────────────────────────────────────────────────┘
```

### 7.4 Painel de métricas sugerido (Studio, aba Desempenho)

Já existe e é bom (`out/audit/64_studio_perf.png`): % do bloco, pior bloco, barras por bloco, "ao vivo". Para o
objetivo pessoal, faltam só duas linhas: **crashes desde o último boot** e **última gravação (ok/falha)** — as duas
coisas que definem "estável".

---

## 8. Roadmap de correção

### Feito em 01/12 (ver 1.1)

- Feedback da home travada, selo EDITAR e contraste (B01, B06).
- MENU físico abre o MENU (B02); footswitch no boot não executa ação (B05).
- pytest do Studio verde e job `tests` no release (B03, B04).
- Tuner com estado vazio (B07), marca do boot documentada (B08), CHANGELOG/planos (B11),
  PRODUCT.md (B12), alemão (B13).
- B09 e B10 reclassificados: não eram bugs (lentidão sem progresso e timeout existente).

### Antes de subir no palco (o que resta)

1. **Validar no pedal** os 11 fluxos de `docs/verification.md` que dizem *"Not run on the pedal yet"* — prioridade:
   spillover, MIDI, watchdog, módulos de efeito. (~1 dia; se algo falhar, volta para a lista.)
2. **Rodar o workflow de release** uma vez (por `workflow_dispatch` com uma tag) para provar o job `tests` no
   GitHub; hoje ele só foi validado localmente.
3. **Congelar um build "bom de palco"** com tag própria e backup de presets; não flashar build novo na véspera.

### Logo depois

4. Teste visual das 24 telas (golden PNGs) no CI — é o que impede regressão de layout.
5. Revisão dos códigos 21/22 (CTRL 5/6) contra o editor original.
6. Revisar os textos "inativos" que ainda usam `C_DIM` (2,17:1) em telas de edição — são estados desabilitados,
   mas valem a checagem com o leitor de tela.
7. Repensar a diferença Grade/Presets (ou deixar — está clara nos rótulos).

---

## 9. Premissas e limitações

- **Premissa de objetivo:** uso pessoal/portfólio, pedal em mãos, sucesso = estabilidade no próprio instrumento.
  Se o objetivo virar "distribuir para outros" ou "comercializar", o veredito muda para **No-Go** até resolver a
  dependência de IP (blob e port dos efeitos) e a validação em hardware de terceiros.
- **Premissa de estágio:** `v0.2.1` público + 29 commits não versionados (home/boot, Linux/rawmidi, `safety.c`).
  A auditoria olhou o working tree, não um release.
- **O que não pude verificar:** pedal físico (áudio, latência, CPU, toque, LEDs, watchdog real), MIDI real, uso por
  outras pessoas, issues/PRs do upstream, e o Studio falando com um pedal de verdade (só o backend de demonstração).
  O `check_midi.py` rodou até o fim no emulador (**0 failed**), mas leva 10–20 min; o job `tests` novo ainda não
  rodou no GitHub.
- **O que é simulação:** todo o capítulo 5 é inspeção de telas + leitura de código. Nenhuma pessoa foi testada;
  os "5 segundos" e o "primeiro clique" são hipóteses explícitas.
- **Limite de um dia de auditoria:** não fiz revisão linha a linha de 129 k linhas de C; a cobertura veio de executar
  a suíte, o emulador, o simulador e o Studio, e de ler os pontos de decisão (trava, MENU, boot, safety, store).
  Ausência de bug encontrado **não** é prova de ausência de bug.
- **Números citados:** 1 804 checks / 0 falhas; 1 794 chaves i18n ×5 / 0 erros; `svelte-check` 0/0;
  `pytest` 1 falhou / 4 passaram; emulador com áudio a 238 959 instruções/bloco. Todos reproduzíveis com os comandos
  da seção 3.
