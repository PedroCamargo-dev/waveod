# Manter os dois atualizados (Marcos ↔ fork)

Este repositório tem dois lados:

| Remote | De quem | O que é |
|---|---|---|
| `origin` | `zxmarcos/waveod` | a `main` do Marcos, a fonte do firmware e do waveod Studio |
| `fork` | `PedroCamargo-dev/waveod` | o seu repositório, com o app Android nativo, o wvlib, o elfgen/fwemu e as suas docs |

A `main` do fork **contém** a `main` do Marcos (as versões 0.4.x estão na história) e, por cima, o seu
trabalho. Para manter os dois em dia, o movimento é sempre o mesmo: trazer `origin/main` para `main`.

## Regra para quem implementa (agentes e pessoas)

**Sincronizar não é uma tarefa separada: é o passo 0 de qualquer implementação.** Nunca se trabalha em
cima de uma branch atrasada — a base tem que ser a mais atualizada que existe, o Marcos **e** o fork:

```bash
git fetch origin --tags && git fetch fork            # busca os dois remotes
tools/sync_upstream.sh --check                       # o que o Marcos publicou de novo
git merge origin/main && git merge fork/main         # na branch de trabalho
tools/sync_upstream.sh                               # ou na main, que faz fetch+merge+push
```

Crie a branch a partir da `main` já atualizada (nunca de uma branch velha) e só depois implemente. Se a
branch em que você está ficou atrás da `main`, atualize-a (merge ou rebase) antes de continuar. Isso está
registrado em [`AGENTS.md`](../AGENTS.md) (Regra 0) e vale para todo trabalho, não só quando o pedido é
"sincronizar".

> ⚠️ **"N commits à frente" engana depois de squash.** Uma branch pode aparecer à frente da `main` e não
> ter trabalho único: o PR foi squashado, os commits originais não são ancestrais e o `git cherry` marca
> `+` por patch-id diferente. Confira o **conteúdo** antes de concluir que há algo a recuperar; o teste
> está em [`AGENTS.md`](../AGENTS.md) ("Cuidado: *N commits à frente* engana depois de squash"). Foi assim
> com o `feat/wvlib-in-effects`: era exatamente o PR #21 já absorvido.

## Na sua máquina

```bash
tools/sync_upstream.sh --check   # só mostra o que o Marcos tem de novo
tools/sync_upstream.sh           # traz, faz o merge e empurra para o fork
```

O script faz `git fetch origin --tags`, `git fetch fork` e um merge normal (`--no-ff`). Onde o Marcos
mexeu nas mesmas linhas que o fork — o app Android, o wvlib, o elfgen, as docs do fork — o git para e
lista os arquivos. Resolva mantendo o que é seu, depois:

```bash
git add <arquivos>
git commit
tools/sync_upstream.sh          # agora só empurra
```

Nada é resolvido automaticamente com `--ours`/`--theirs`: um merge silencioso já apagou trabalho do fork
uma vez.

## No GitHub

`.github/workflows/upstream-sync.yml` roda **todo dia às 06:00 UTC** (e pelo botão *Run workflow*):

1. busca a `main` do Marcos;
2. se houver novidade, faz o merge num branch `sync/marcos`;
3. se o merge for limpo, abre (ou atualiza) um **pull request** para a `main`;
4. se houver conflito, o job falha avisando quais arquivos precisam de você — de propósito, para não
   escolher um lado sozinho.

Basta revisar e mesclar o PR para o fork ficar atualizado.

## O que é preservado

O mapa completo de propriedade está em [`ownership-map.md`](ownership-map.md). Em resumo:

- **app Android nativo** (`android/`, `tools/android_*`), com as bibliotecas grandes do clang/LLVM
  comprimidas em `android/toolchain/prebuilt/` (o Gradle descompacta no build);
- **wvlib** no Studio (`studio/waveod_studio/wvlib.py`, `wvstore.py`, a aba no `studio/ui`);
- **elfgen/fwemu/run_linux** e o material do MOD;
- o logo/boot e os manuais em português do fork;
- **site**, **i18n**, **fwports**, **docs do fork** e **agentes/skills IA**.

Quando o Marcos muda um desses arquivos, o merge pede decisão: mantenha a sua versão acrescentando a
mudança dele (ou vice-versa) em vez de descartar um dos lados. O `ownership-map.md` tem a tabela
completa de zonas exclusivas, compartilhadas e a regra de resolução para cada uma.
