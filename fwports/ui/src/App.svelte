<!--
  fwports: a sibling pedal's firmware in, its effects the QME-200 lacks out as waveod blocks (docs/fwports.md).
-->
<script lang="ts">
  import { api, why, type Effect, type Hello, type Made, type Recipe, type Run, type Scan } from './api';
  import { ICON, menu } from './menus';
  import { t } from './text';

  let hello = $state<Hello | null>(null);
  let recipes = $state<Recipe[]>([]);
  let scan = $state<Scan | null>(null);
  let busy = $state('');                         // the card being read ('*': another file), '' when idle
  let copied = $state('');
  let error = $state('');
  let chosen = $state<Set<string>>(new Set());
  let outdir = $state('');
  let check = $state(true);
  let run = $state<Run | null>(null);
  let timer: ReturnType<typeof setInterval> | null = null;

  api.hello().then((h) => { hello = h; }).catch((e) => { error = why(e); });
  const loadRecipes = () => api.recipes().then((r) => { recipes = r; }).catch((e) => { error = why(e); });
  loadRecipes();

  const groups = $derived.by(() => {
    const fx = scan?.effects ?? [];
    return [
      { key: 'new', title: t('g_new'), list: fx.filter((x) => x.status === 'new') },
      { key: 'on', title: t('g_on'), list: fx.filter((x) => x.status === 'on pedal') },
      { key: 'skip', title: t('g_skip'), list: fx.filter((x) => x.status === 'skipped') },
    ].filter((g) => g.list.length);
  });
  const fresh = $derived((scan?.effects ?? []).filter((x) => x.status === 'new'));
  const made = $derived(new Map((run?.items ?? []).map((m) => [m.id, m])));
  const missing = $derived(hello ? Object.entries(hello.deps).filter(([, ok]) => !ok).map(([n]) => n) : []);
  const ok = $derived((run?.items ?? []).filter((m) => m.status === 'ok').length);
  const bad = $derived((run?.items ?? []).filter((m) => m.status !== 'ok').length);

  /** read a firmware: the card's remembered file (pick: ask for one), or any file (key '*') */
  async function open(key = '*', path: string | null = null) {
    error = '';
    if (!path) path = await api.pickFirmware(key === '*' ? '' : key).catch((e) => { error = why(e); return null; });
    if (!path) return;
    busy = key;
    try {
      const s = await api.scan(path);
      scan = s;
      run = null;
      chosen = new Set(s.effects.filter((x) => x.status === 'new').map((x) => x.id));
      outdir = `${hello?.out ?? ''}\\${s.key}`;
    } catch (e) {
      error = why(e);
    } finally {
      busy = '';
    }
  }

  function home() {
    scan = null;
    run = null;
    error = '';
    loadRecipes();
  }

  async function copy(hash: string) {
    await navigator.clipboard.writeText(hash).catch(() => {});
    copied = hash;
    setTimeout(() => { if (copied === hash) copied = ''; }, 1600);
  }

  const quads = (h: string) => h.match(/.{4}/g) ?? [h];

  function toggle(x: Effect) {
    if (x.status !== 'new' || run?.running) return;
    const s = new Set(chosen);
    if (s.has(x.id)) s.delete(x.id); else s.add(x.id);
    chosen = s;
  }

  async function folder() {
    const p = await api.pickFolder(outdir).catch(() => null);
    if (p) outdir = p;
  }

  async function convert() {
    if (!scan || !chosen.size) return;
    error = '';
    try {
      await api.convert(scan.path, outdir, [...chosen], check);
    } catch (e) {
      error = why(e);
      return;
    }
    run = { running: true, done: 0, total: chosen.size, items: [], log: [], error: '', outdir };
    timer = setInterval(async () => {
      const r = await api.progress().catch(() => null);
      if (r) run = r;
      if (r && !r.running && timer) {
        clearInterval(timer);
        timer = null;
        if (r.error) error = r.error;
      }
    }, 400);
  }

  function status(x: Effect): { cls: string; text: string; title: string } {
    const m: Made | undefined = made.get(x.id);
    if (x.status === 'on pedal') return { cls: 'dim', text: '', title: x.why };
    if (x.status === 'skipped') return { cls: 'dim', text: '', title: x.why };
    if (m?.status === 'ok')
      return { cls: 'ok', text: `${(m.bytes / 1024).toFixed(1)} KB · ${m.same ? t('bitexact') : '–'}`,
               title: `${m.file} · ${m.block_id} · ${t('ram', { kb: ((m.iram + m.sram) / 1024).toFixed(1) })}` };
    if (m) return { cls: 'bad', text: t('failed'), title: m.why };
    if (run?.running && chosen.has(x.id)) return { cls: 'dim', text: t('waiting'), title: '' };
    return { cls: '', text: t('knobs', { n: x.params }), title: x.why };
  }
</script>

<div class="app">
  <header class="top">
    <div class="title">
      <h1>fwports</h1>
      <span class="sub">{t('sub')}</span>
    </div>
    {#if scan}
      <span class="fw" title={scan.path}>{scan.recipe} {scan.version}</span>
      <button class="ghost" onclick={home} disabled={!!busy || run?.running}>
        <svg viewBox="0 0 24 24" width="16" height="16"><path d={ICON.back} /></svg> {t('home')}
      </button>
    {/if}
  </header>

  {#if missing.length}<p class="warn">{t('deps', { list: missing.join(', ') })}</p>{/if}
  {#if error}<p class="warn">{error}</p>{/if}

  {#if !scan}
    <div class="home">
      <div class="lead">
        <h2>{t('cards_title')}</h2>
        <p>{t('cards_text')}</p>
      </div>
      <div class="cards">
        {#each recipes as r (r.key)}
          <article class="card" aria-label="{r.name} {r.version}">
            <header>
              <span class="badge"><svg viewBox="0 0 24 24" width="26" height="26"><path d={ICON.chip} /></svg></span>
              <div class="unit">
                <h3>{r.name}</h3>
                <span class="maker">{t('maker', { maker: r.maker })}</span>
              </div>
              <span class="ver">{r.version}</span>
            </header>
            <div class="hash">
              <span class="lbl">{t('sha')}</span>
              <button class="copy" onclick={() => copy(r.sha256)} title={r.sha256}>
                {copied === r.sha256 ? t('copied') : t('copy')}
              </button>
              <code>{#each quads(r.sha256) as q, i (i)}<span>{q}</span>{/each}</code>
            </div>
            <dl>
              <div><dt>{t('file')}</dt><dd class="mono">{r.file}</dd></div>
            </dl>
            <p class="brings">{t('brings', { n: r.new })}</p>
            <footer>
              {#if r.path}
                <button class="primary" onclick={() => open(r.key, r.path)} disabled={!!busy || missing.length > 0}>
                  <svg viewBox="0 0 24 24" width="17" height="17"><path d={ICON.file} /></svg>
                  {busy === r.key ? t('reading') : t('open_card')}
                </button>
                <button class="ghost" onclick={() => open(r.key)} disabled={!!busy}>{t('pick_card')}</button>
              {:else}
                <button class="primary" onclick={() => open(r.key)} disabled={!!busy || missing.length > 0}>
                  <svg viewBox="0 0 24 24" width="17" height="17"><path d={ICON.file} /></svg>
                  {busy === r.key ? t('reading') : t('pick_card')}
                </button>
              {/if}
            </footer>
            {#if r.path}<small class="last" title={r.path}>{t('last', { path: r.path })}</small>{/if}
          </article>
        {/each}
      </div>
      <div class="foot">
        <button class="link" onclick={() => open('*')} disabled={!!busy}>{busy === '*' ? t('reading') : t('elsewhere')}</button>
        <small>{t('empty_note')}</small>
      </div>
    </div>
  {:else}
    <div class="body">
      <section class="list" aria-label={scan.recipe}>
        {#each groups as g (g.key)}
          <h3>
            {g.title} <span class="n">{g.list.length}</span>
            {#if g.key === 'new' && !run?.running}
              <span class="sel">
                <button onclick={() => (chosen = new Set(fresh.map((x) => x.id)))}>{t('all')}</button>
                <button onclick={() => (chosen = new Set())}>{t('none')}</button>
              </span>
            {/if}
          </h3>
          {#each g.list as x (x.id)}
            {@const mi = menu(x.menu)}
            {@const st = status(x)}
            <button class="row" class:off={x.status !== 'new'} class:on={chosen.has(x.id)} style:--c={mi.color}
                    onclick={() => toggle(x)} title={st.title} disabled={x.status !== 'new'}>
              {#if x.status === 'new'}
                <span class="box">{#if chosen.has(x.id)}<svg viewBox="0 0 24 24" width="14" height="14"><path d={ICON.check} /></svg>{/if}</span>
              {/if}
              <span class="ic"><svg viewBox="0 0 24 24" width="17" height="17"><path d={mi.icon} /></svg></span>
              <span class="nm">{x.name}</span>
              <span class="cat">{x.menu ?? '–'}{x.category ? ` · ${x.category}` : ''}</span>
              <span class="st {st.cls}">{st.text}</span>
            </button>
          {/each}
        {/each}
      </section>

      <aside class="side">
        <label class="field">
          <span>{t('out')}</span>
          <div class="path">
            <input bind:value={outdir} disabled={run?.running} spellcheck="false" />
            <button class="ghost" onclick={folder} disabled={run?.running}>{t('choose')}</button>
          </div>
        </label>
        <label class="opt">
          <input type="checkbox" bind:checked={check} disabled={run?.running} />
          <span>{t('check')}<small>{t('check_hint')}</small></span>
        </label>
        {#if run?.running}
          <div class="meter"><span style:width="{run.total ? (100 * run.done) / run.total : 0}%"></span></div>
          <p class="now">{t('converting', { done: run.done, total: run.total })}</p>
          <button class="ghost" onclick={() => api.cancel()}>{t('cancel')}</button>
        {:else}
          <button class="primary" onclick={convert} disabled={!chosen.size || !outdir || missing.length > 0}>
            {t('convert', { n: chosen.size })}
          </button>
        {/if}
        {#if run && !run.running}
          <div class="result">
            <b>{bad ? t('done', { ok, bad }) : t('done_ok', { ok })}</b>
            <button class="ghost" onclick={() => api.openFolder(run!.outdir)}>
              <svg viewBox="0 0 24 24" width="16" height="16"><path d={ICON.folder} /></svg> {t('open_folder')}
            </button>
            <p>{t('install_hint')}</p>
          </div>
        {/if}
        {#if run?.log.length}
          <details class="log">
            <summary>{t('log')}</summary>
            <pre>{run.log.join('\n')}</pre>
          </details>
        {/if}
      </aside>
    </div>
  {/if}
</div>

<style>
  .app { height: 100%; display: flex; flex-direction: column; }
  svg { fill: none; stroke: currentColor; stroke-width: 2; stroke-linecap: round; stroke-linejoin: round; flex: none; }
  .top { display: flex; align-items: center; gap: 18px; padding: 16px 24px 14px; border-bottom: 1px solid var(--line); }
  .title { display: flex; align-items: baseline; gap: 12px; flex: 1; min-width: 0; }
  h1 { margin: 0; font: 700 28px/1 var(--f-display); }
  .sub { font-size: 13px; color: var(--label); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .fw { font: 500 13px var(--f-value); color: var(--label); white-space: nowrap; }
  .primary {
    display: flex; align-items: center; justify-content: center; gap: 7px; height: 38px; padding: 0 16px;
    border-radius: var(--r-sm); background: var(--accent); color: var(--accent-ink); font: 700 15.5px var(--f-display);
    border: 1px solid var(--accent);
  }
  .primary:hover:not(:disabled) { background: #f7c169; }
  .primary:disabled { opacity: 0.45; cursor: default; }
  .ghost {
    display: flex; align-items: center; gap: 7px; height: 34px; padding: 0 13px; border-radius: var(--r-sm);
    border: 1px solid var(--border-off); font: 600 14.5px var(--f-display); white-space: nowrap;
  }
  .ghost:hover:not(:disabled) { background: var(--track); }
  .ghost:disabled { opacity: 0.45; cursor: default; }
  .warn { margin: 12px 24px 0; padding: 10px 14px; border-radius: var(--r-sm); background: #2a1312; border: 1px solid #6b2523;
          color: #ffb3b0; font-size: 13.5px; user-select: text; }

  .home { flex: 1; min-height: 0; overflow-y: auto; padding: 34px 32px 28px; display: flex; flex-direction: column; gap: 22px; }
  .lead { max-width: 760px; }
  .lead h2 { margin: 0 0 6px; font: 700 26px var(--f-display); }
  .lead p { margin: 0; color: var(--label); line-height: 1.55; font-size: 14px; }
  .cards { display: grid; grid-template-columns: repeat(auto-fill, minmax(360px, 1fr)); gap: 18px; max-width: 1100px; }
  .card { display: flex; flex-direction: column; gap: 14px; padding: 18px 20px 16px; border-radius: 14px;
          background: var(--surface); border: 1px solid var(--line); }
  .card header { display: flex; align-items: center; gap: 14px; }
  .badge { width: 50px; height: 50px; display: grid; place-items: center; border-radius: 13px; border: 2px solid var(--accent);
           color: var(--accent); flex: none; }
  .unit { flex: 1; min-width: 0; }
  .unit h3 { margin: 0; font: 700 24px/1.1 var(--f-display); }
  .maker { font-size: 13px; color: var(--label); }
  .ver { padding: 4px 10px; border-radius: 6px; border: 1px solid var(--border-off); font: 500 13px var(--f-value); color: var(--text); }
  .hash { display: grid; grid-template-columns: 1fr auto; row-gap: 6px; }
  .lbl, dt { font: 600 11.5px var(--f-display); letter-spacing: 0.08em; text-transform: uppercase; color: var(--label); }
  .copy { justify-self: end; font: 600 11.5px var(--f-display); letter-spacing: 0.06em; text-transform: uppercase; color: var(--label);
          padding: 1px 6px; border-radius: 4px; }
  .copy:hover { color: var(--text); background: var(--raised); }
  code { grid-column: 1 / -1; display: grid; grid-template-columns: repeat(8, auto); justify-content: start; gap: 2px 9px;
         padding: 10px 12px; border-radius: var(--r-sm); background: var(--bg); border: 1px solid var(--line);
         font: 500 13px/1.45 var(--f-value); color: var(--text); user-select: all; }
  dl { margin: 0; }
  dd { margin: 3px 0 0; }
  .mono { font: 500 13px var(--f-value); word-break: break-all; }
  .brings { margin: 0; font: 600 15px var(--f-display); color: var(--ok); }
  .card footer { display: flex; gap: 8px; flex-wrap: wrap; }
  .last { color: var(--off); font-size: 12px; white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .foot { display: flex; align-items: center; gap: 16px; flex-wrap: wrap; }
  .link { font: 600 14.5px var(--f-display); color: var(--accent); }
  .link:hover:not(:disabled) { text-decoration: underline; }
  .link:disabled { opacity: 0.5; cursor: default; }
  .foot small { color: var(--off); font-size: 12.5px; }

  .body { flex: 1; min-height: 0; display: flex; }
  .list { flex: 1; min-width: 0; overflow-y: auto; padding: 6px 16px 24px; }
  .list h3 { display: flex; align-items: center; gap: 8px; margin: 18px 8px 8px; font: 600 12px var(--f-display);
             letter-spacing: 0.08em; text-transform: uppercase; color: var(--label); }
  .n { font: 500 11.5px var(--f-value); color: var(--off); }
  .sel { margin-left: auto; display: flex; gap: 4px; }
  .sel button { padding: 3px 8px; border-radius: 4px; font: 600 11px var(--f-display); letter-spacing: 0.06em;
                text-transform: uppercase; color: var(--label); }
  .sel button:hover { background: var(--raised); color: var(--text); }
  .row { display: flex; align-items: center; gap: 11px; width: 100%; height: 42px; padding: 0 10px; border-radius: var(--r-sm);
         text-align: left; color: var(--c); }
  .row:hover:not(:disabled) { background: var(--raised); }
  .row:disabled { cursor: default; }
  .row.off { opacity: 0.55; }
  .box { width: 18px; height: 18px; border-radius: 5px; border: 1.5px solid var(--border-off); display: grid; place-items: center;
         color: var(--accent-ink); flex: none; }
  .row.on .box { background: var(--accent); border-color: var(--accent); }
  .ic { width: 28px; height: 28px; display: grid; place-items: center; border-radius: 8px; border: 1.5px solid var(--c); flex: none; }
  .nm { flex: 0 0 190px; font: 600 15.5px var(--f-display); color: var(--text); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .cat { flex: 1; min-width: 0; font-size: 13px; color: var(--label); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .st { font: 500 12px var(--f-value); color: var(--label); white-space: nowrap; }
  .st.ok { color: var(--ok); }
  .st.bad { color: var(--error); }
  .st.dim { color: var(--off); }

  .side { flex: none; width: 340px; padding: 20px 22px; border-left: 1px solid var(--line); background: var(--surface);
          display: flex; flex-direction: column; gap: 16px; overflow-y: auto; }
  .field { display: flex; flex-direction: column; gap: 7px; }
  .field > span { font: 600 11.5px var(--f-display); letter-spacing: 0.08em; text-transform: uppercase; color: var(--label); }
  .path { display: flex; gap: 6px; }
  .path input { flex: 1; min-width: 0; height: 34px; padding: 0 10px; border-radius: var(--r-sm); border: 1px solid var(--border-off);
                background: var(--bg); font: 500 12.5px var(--f-value); user-select: text; }
  .opt { display: flex; gap: 10px; align-items: flex-start; cursor: pointer; font-size: 14px; }
  .opt input { margin-top: 3px; accent-color: var(--accent); }
  .opt small { display: block; margin-top: 3px; color: var(--label); font-size: 12.5px; line-height: 1.45; }
  .meter { height: 6px; border-radius: 3px; background: var(--track); overflow: hidden; }
  .meter span { display: block; height: 100%; background: var(--accent); transition: width 0.3s var(--ease-out); }
  .now { margin: -6px 0 0; font: 500 13px var(--f-value); color: var(--label); }
  .result { display: flex; flex-direction: column; gap: 10px; padding-top: 14px; border-top: 1px solid var(--line); }
  .result b { font: 700 18px var(--f-display); }
  .result p { margin: 0; color: var(--label); font-size: 13px; line-height: 1.5; }
  .result .ghost { align-self: flex-start; }
  .log summary { cursor: pointer; font: 600 11.5px var(--f-display); letter-spacing: 0.08em; text-transform: uppercase; color: var(--label); }
  .log pre { margin: 8px 0 0; padding: 10px; border-radius: var(--r-sm); background: var(--bg); border: 1px solid var(--line);
             font: 500 11px/1.5 var(--f-value); color: var(--label); white-space: pre-wrap; max-height: 280px; overflow-y: auto; user-select: text; }
</style>
