# wvlib dentro do waveod Studio

Data: 2026-12-05 · Estado: aprovado pelo Pedro (mockup conferido em 1440 e 1100) · Superfícies: waveod Studio (`studio/`) e wvlib (`PedroCamargo-dev/wvlib`)

## Intenção

Tirar o vaivém entre o navegador e o Studio. Hoje o efeito da comunidade se descobre em
`wvlib.vercel.app`, se baixa à mão e só então se instala no pedal pela aba **Efeitos**, que
abre o seletor de arquivos do sistema. O que se quer é o caminho inteiro dentro do Studio:
procurar o efeito, baixar o `.elf`, gravar na biblioteca do pedal e ouvi-lo num bloco do
preset atual — sem sair da janela e sem escolher arquivo.

O "porquê": a biblioteca da comunidade só vale se experimentar for barato. Quem publica um
módulo quer que o outro ouça em segundos; quem toca quer testar dez drives sem virar
gerente de arquivos.

## Objetivos

- Dentro da aba **Efeitos**, a fonte **No pedal / wvlib** na identidade do app, com a lista da comunidade:
  nome, menu, autor, tamanho, downloads e nota; busca por texto e filtro por menu.
- Detalhe do efeito escolhido: descrição, arquivo, ABI, downloads, nota, aviso de módulo de
  terceiros, e os botões **Instalar** e **Instalar e testar**.
- **Instalar** grava o `.elf` na biblioteca do pedal, pelo mesmo caminho já usado pela aba
  Efeitos (valida o ELF, o descritor WVFX, substitui o módulo de mesmo id, avisa o som que
  cai por instantes).
- **Instalar e testar** faz o mesmo e, em seguida, coloca o modelo num bloco do preset que
  está sendo editado, liga o bloco e o seleciona — "é só tocar".
- Funciona com o pedal na USB; qualquer recusa (sem pedal, sem memória, arquivo inválido,
  wvlib fora do ar) aparece como mensagem que diz por quê.
- O caminho antigo continua: **Efeitos › Instalar módulos…** escolhe um `.elf` do disco.

## Não-objetivos

- Login, voto, denúncia ou publicação pelo Studio. A nota aparece só como número.
- Capas de imagem no v1 (cor e ícone do menu identificam o efeito).
- Ordenar por nota/downloads, paginar além do que a lista da comunidade pede hoje (o v1
  pede no máximo 60 itens, os mais recentes primeiro).
- Embutir o site num iframe ou copiar a identidade visual do wvlib.
- Instalar automaticamente o que um preset usa, ou mexer em firmware, IRs, NAM ou presets
  armazenados por causa de um efeito baixado.

## Anti-objetivos

- Travar a janela enquanto a rede responde: a lista e o download correm fora da fila do
  pedal, com tempo limite e mensagem de erro.
- Gravar na flash sem antes validar o arquivo com `wvlib.describe` e sem perguntar.
- Substituir um bloco que o usuário não apontou. "Testar" só troca o bloco **selecionado**
  ou ocupa um **cell vazio**; com a cadeia cheia, instala e avisa.
- Inventar nota, autor ou downloads que a API não devolveu.
- Fazer o Studio depender de `requests` ou de outra biblioteca fora da padrão.

## Restrições

- O Studio é uma página local no pywebview falando com o Python (`webapp.Api`); buscar no
  servidor, não na página (CORS/`file://`). O cliente HTTP é `urllib.request` (stdlib),
  com tempo limite e teto de tamanho.
- wvlib é Next.js App Router + Drizzle/Postgres + R2; a rota nova roda em `nodejs`,
  é só leitura e não pede sessão.
- O `.elf` publicado tem no máximo 256 KB; o Studio aceita até 512 KB e recusa acima.
- O endereço do wvlib é configurável por `WAVEOD_WVLIB_URL` (padrão
  `https://wvlib.vercel.app`) para desenvolvimento e homologação.
- Escopo da entrega: inclui a rota nova e os testes no checkout `~/projects/wvlib`.
  Publicar (`vercel deploy` / o fluxo de release do dono) é um passo dele; até a publicação,
  a aba mostra "wvlib fora do ar" e o caminho por arquivo continua. O plano B (parse do HTML)
  **não** faz parte desta entrega: só entra se o dono disser que não haverá deploy.
- Textos: catálogo `i18n/` (cinco línguas) e `python tools/i18n.py gen` / `check --strict`.
- Instalar escreve a flash e o som cai por instantes: a confirmação diz isso, como na aba
  Efeitos.

## Abordagens

1. **Aba nativa + API JSON no wvlib — escolhida.** O wvlib ganha `GET /api/effects`
   (lista com busca/menu) e mantém o `/api/fx/<slug>/download`. O Python busca, valida e
   grava; a página desenha na identidade do Studio. Robusto, cacheável, sem CORS, e o
   download continua contando no site. Custo: um deploy do wvlib.
2. **Ler o HTML do site — plano B.** Parse de `/browse?q=&menu=` e `/fx/<slug>` no Python.
   Nenhuma mudança no wvlib, mas quebra com o markup, é mais lento e perde campos. Fica
   como saída se o deploy não puder acontecer agora.
3. **Iframe/webview do site — descartada.** X-Frame/CSP, login, download e navegação
   externa; e o visual de fora do app.

## Desenho

### Fluxo

```
aba wvlib ──busca/filtro──▶ wvlib GET /api/effects ──▶ lista
   │
   ├─ escolhe um efeito ──▶ Studio.wvlib_preview(slug) ──▶ GET /api/fx/<slug>/download
   │                              │ valida ELF + descritor (wvlib.describe)
   │                              ▼
   │                        folha "Instalar do wvlib?" (menu, nome, tamanho, novo/substitui)
   │                              │ confirma
   │                              ▼
   │                        Studio.wvlib_install(slug) ──▶ lib.add + write_library
   │                              │
   │                              └─ se "testar": reloadCatalogs(menu), acha o id,
   │                                 coloca no bloco selecionado ou num cell vazio,
   │                                 liga e seleciona
   ▼
Efeitos continua listando/removendo o que está na flash; o grid mostra o módulo na categoria
```

### API do wvlib

`GET /api/effects?q=&menu=&limit=`

- `runtime = 'nodejs'`, `dynamic = 'force-dynamic'`, só efeitos com `hidden = false`.
- `q`: texto até 80 caracteres; `menu`: um de `MENU_IDS` (inválido → 400); `limit`: 1..60,
  padrão 48. Sem paginação no v1.
- Resposta:

```json
{
  "v": 1,
  "total": 7,
  "menus": { "DRV": 3, "MOD": 2, "RVB": 2 },
  "items": [
    {
      "slug": "ch1-boss",
      "name": "CH1 BOSS",
      "menu": "MOD",
      "description": "Clássico Chorus Boss CH1",
      "fileName": "VTG CH1.elf",
      "fileSize": 2662,
      "abi": 1,
      "downloads": 0,
      "rating": { "avg": 4.5, "count": 12 },
      "author": { "handle": "dhymmy", "name": "..." },
      "createdAt": "2026-12-06T00:00:00.000Z",
      "download": "/api/fx/ch1-boss/download"
    }
  ]
}
```

- `rating.avg` é `null` sem votos; nunca se inventa nota.
- Não expor `elfKey`, `coverKey` nem dados de usuário além de `handle`/`name`.
- `Cache-Control: public, s-maxage=60, stale-while-revalidate=300`; erro de banco → 503
  `{ "error": "..." }`, como em `/api/health`.
- O download continua em `/api/fx/<slug>/download` (streaming, conta o download, nome do
  arquivo com `.elf`). A página usa o caminho relativo `download` + a base configurada.
- Serializador e parser de query em funções puras, para teste sem banco.

### Cliente no Studio (Python)

Novo módulo `studio/waveod_studio/wvstore.py` (rede, sem tocar no pedal):

- `BASE`, `TIMEOUT = 8.0`, `MAX_ELF = 512 * 1024`, `MAX_JSON = 1 MB`.
- `list_effects(q='', menu='') -> dict` — GET, JSON, valida `v == 1`, tipos e limites;
  devolve o envelope normalizado.
- `download(slug) -> bytes` — valida `slug` (`^[a-z0-9-]{1,80}$`), lê com teto
  `MAX_ELF + 1`; acima disso, `StoreError("py.wvlib_too_big")`.
- `StoreError` carrega uma chave do catálogo: `py.wvlib_offline` (URLError/timeout),
  `py.wvlib_http` (status), `py.wvlib_answer` (JSON/formato), `py.wvlib_too_big`,
  `py.wvlib_bad_slug`.
- Sem dependências novas; usa o proxy do ambiente se houver.

`webapp.Api`:

- `wvlib_list(q='', menu='')` — chamada de rede, feita fora da fila do pedal; devolve o
  envelope. Não exige pedal conectado.
- `wvlib_preview(slug)` — baixa, valida com `WL.describe`, guarda os bytes num cache
  pequeno (últimos 4, ~1,5 MB), devolve `dict(module_view, slug, file, error)`. Arquivo
  inválido volta com `error` (a folha mostra, sem botão de instalar).
- `wvlib_install(slug)` — usa o cache (ou baixa de novo), e grava:
  `_lib_now(p, prog)`, `lib.add(elf)`, `p.write_library(lib.pack(), prog)`. O `_written`
  já devolve a biblioteca atualizada. Retorna `{ library, module }` (`module` com
  `id`/`menu`/`hex`). `install_modules` e `wvlib_install` passam a compartilhar um
  `_install_elfs(elfs)` interno.
- Erros do pedal (`py.lib_too_big`, `py.lib_write_failed`) sobem como `RuntimeError` e
  viram toast, como hoje.

### Página do Studio

- Nada de aba nova: a barra superior volta às **nove** telas. A aba **Efeitos** ganha uma
  fonte (o controle segmentado **No pedal / wvlib**): `studio.fxSource` guarda qual das duas;
  `EffectsScreen` desenha o conteúdo da wvlib (`WvlibView.svelte`) abaixo do mesmo cabeçalho,
  com a busca e o "Recarregar" no lado direito quando a fonte é a wvlib.
- O `?screen=wvlib` da demonstração continua funcionando: abre Efeitos com a fonte wvlib. A
  barra de 1100 px volta ao ajuste de antes (marca automática, padding 11), agora que só há
  nove abas.
- `ui/src/lib/wvlib.svelte.ts` guarda: itens, total, contagens por menu, `q`, `menu`,
  carregando/erro, escolhido, folha de confirmação. Busca com atraso curto (250 ms);
  "Recarregar" força.
- Layout: o cabeçalho da aba (título, a fonte, busca/recarregar ou uso/instalar),
  filtros de menu com contagem, lista à esquerda agrupada por menu, detalhe à direita.
  Linha: ícone/cor do menu, nome, autor, downloads, nota, tamanho. Detalhe: nome, menu,
  autor, publicado, descrição, arquivo, tamanho, ABI, downloads, nota, aviso de terceiros,
  os dois botões.
- A folha de confirmação vira um componente `ModuleSheet.svelte`, usado pela fonte pedal e
  pela wvlib: recebe os picks (arquivo ou slug), o título e o texto do rodapé. O pick do
  wvlib é o mesmo formato do de arquivo, com `slug` e `source: 'wvlib'`; mostra
  **novo/substitui** comparando o id com a biblioteca do pedal, como hoje.
- **Instalar e testar**:
  1. `wvlib_install(slug)` — a flash já muda aqui; daqui em diante a mensagem tem de ser
     honesta sobre o que ficou gravado.
  2. `studio.reloadCatalogs([menu])` e acha o item de catálogo pelo `id`. Se o item não
     aparecer (catálogo velho, leitura falhou), tenta uma vez de novo; persistindo, para
     com `studio.wvlib.not_placed` ("instalado; não achei o efeito no catálogo — abra a
     grade e escolha em «menu»").
  3. Alvo, nesta ordem:
     - bloco **selecionado** e de tipo diferente de `routing` → `replaceAt(slot, menu, index)`
       (um bloco `missing` é alvo legal: é justamente o que se quer restaurar; SEND/RTN do
       loop, não — o pedal recusaria);
     - senão o primeiro **cell vazio** → `choose(menu, index, cell)`;
     - senão só instala e avisa `studio.wvlib.full`.
  4. Se o passo 3 recusar (pedal recusa a troca, `reloadCatalogs` estoura, cadeia encheu no
     meio), o módulo **fica instalado** e o toast diz `studio.wvlib.not_placed`; nunca diz
     que está no bloco.
  5. Deu certo: garante `on` (se o bloco ficou desligado, `toggle`), seleciona e mostra
     `studio.wvlib.placed` ("«nome» no bloco — é só tocar").
- Estado vazio: "Nenhum efeito com esse filtro." Fora do ar: mensagem `py.wvlib_offline` com
  "Recarregar"; o caminho de instalar por arquivo continua na aba Efeitos.
- **Com pedal**: a aba segue o shell atual — aparece depois da primeira conexão, e o overlay
  cobre as telas se o pedal cair. `wvlib_list` não precisa do pedal no backend, mas navegar
  sem pedal fica para depois; no v1 instalar sem pedal responde `py.pedal_disconnected`, e
  uma queda no meio do fluxo para a operação com a mesma mensagem.
- Demonstração (`npm run dev`, `?screen=wvlib`): `DemoBackend` serve um fixture de 3 efeitos
  e simula preview/instalação em memória, para revisar a tela sem pedal e sem rede.

### Textos

- Página: `studio.wvlib.*` (aba, subtítulo, busca, filtros, contagens, vazio, fora do ar,
  recarregar, instalar, instalar_testar, autor, downloads, nota, sem_nota, publicado,
  arquivo, tamanho, abi, aviso, confirmar, confirmar_testar, colocado, not_placed, cheio,
  lendo).
- Backend: `studio.py.wvlib_offline|http|answer|too_big|bad_slug` e o rótulo de progresso
  `py.task_wvlib`.
- `tools/i18n.py gen` e `check --strict`.

### Testes

- `studio/tests/test_wvlib_store.py` (sem USB, sem internet): um `http.server` local em
  thread serve JSON e `.elf`; casos: lista ok, lista 503, JSON inválido, tempo esgotado,
  download ok, download grande demais, slug inválido. O `webapp.Api` com um `FakePedal`
  (`library_info`/`library`/`write_library`) instala um módulo e devolve a biblioteca. O
  `.elf` sai de `test_pack.module_elf` (build pelo `tools/wvfx.py`; sem toolchain, o caso
  é pulado).
- wvlib: `tests/api.test.ts` (vitest) para o parser de query e o serializador, sem banco.
- Studio UI: `npm run check`; a tela e o fluxo são conferidos na demonstração
  (`?screen=wvlib`) e com o pedal na USB. A escolha de alvo do "testar" (bloco `routing` →
  cell vazio; catálogo sem o id → `not_placed`; cadeia cheia → só instala) é lógica da
  página; a demonstração oferece os três estados para conferir sem pedal.
- `python tools/i18n.py check --strict`.

## Decisões tomadas na revisão

- **Deploy**: a entrega inclui a rota `/api/effects` e o teste no checkout do wvlib; a
  publicação é do dono. Até publicar, a aba diz que o wvlib está fora do ar. Não se escreve
  o fallback de parse de HTML nesta entrega.
- **Instalou mas não colocou**: o módulo fica na flash e a mensagem é `studio.wvlib.not_placed`
  (diz que instalou e que não colocou, e o que fazer). Um bloco `routing` não é alvo; cai
  para um cell vazio. Nunca se anuncia sucesso de colocação sem o bloco selecionado.
- **Sem pedal**: a aba segue o shell atual e só aparece depois da primeira conexão; navegar
  sem pedal fica para uma próxima mudança do shell. `wvlib_list` ser livre do pedal é
  contrato do backend, não uma tela nova.

## Decisões do construtor

- Nomes dos módulos/arquivos e da rota (`/api/effects`).
- TTL do cache e teto de itens (60).
- Layout fino da tela (mesma estrutura da aba Efeitos, adaptada).
- Fixture da demonstração (3 efeitos plausíveis, sem inventar números "reais").
- Deixar as capas para uma segunda entrega.

## Fora do escopo desta entrega

- Capas, ordenação por nota/downloads, paginação, login/voto/denúncia/publicação.
- Atualizar sozinho um módulo já instalado quando o autor publica outra versão.
- Instalar por arrastar da lista da wvlib direto para um bloco (o v1 tem "Instalar e testar").
