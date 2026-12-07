<!--
  Efeitos, with two sources: the modules installed in the pedal's library (what it asks of the pedal: memory,
  the knobs it brings; module files coming in after a look at what they are), and the community's library (wvlib):
  search, read, install, and drop an effect into the edited preset. One tab, one header; the source switch is
  where the app's own state lives.
-->
<script lang="ts">
  import { untrack } from 'svelte';
  import Icon from './Icon.svelte';
  import ModuleSheet from './ModuleSheet.svelte';
  import WvlibView from './WvlibView.svelte';
  import { menuInfo } from '../lib/menus';
  import { effects, fxValue, kb } from '../lib/fx.svelte';
  import { t, tn } from '../lib/i18n.svelte';
  import { studio } from '../lib/store.svelte';
  import { wvlib } from '../lib/wvlib.svelte';

  $effect(() => { untrack(() => void effects.enter()); });

  const lib = $derived(effects.lib);
  const m = $derived(effects.module);
  const groups = $derived.by(() => {
    const by = new Map<number, typeof lib extends null ? never : NonNullable<typeof lib>['modules']>();
    for (const x of [...(lib?.modules ?? [])].sort((a, b) => a.menu - b.menu || a.name.localeCompare(b.name))) {
      if (!by.has(x.menu)) by.set(x.menu, []);
      by.get(x.menu)!.push(x);
    }
    return [...by.entries()];
  });
  const usedPct = $derived(lib && lib.capacity ? (100 * lib.used) / lib.capacity : 0);
  const good = $derived((effects.picks ?? []).filter((p) => !p.error));
  const range = (unit: string, a: number, b: number) => `${fxValue(unit, a)} … ${fxValue(unit, b)}`;
</script>

<div class="screen">
  <header class="tools">
    <div class="title">
      <h1>{t('tab.effects')}</h1>
      <span class="sub">{studio.fxSource === 'wvlib' ? t('wvlib.sub') : t('fx.sub')}</span>
    </div>
    <div class="source" role="group" aria-label={t('fx.source_aria')}>
      <button class:on={studio.fxSource === 'pedal'} aria-pressed={studio.fxSource === 'pedal'}
              onclick={() => (studio.fxSource = 'pedal')}>{t('fx.source_pedal')}</button>
      <button class:on={studio.fxSource === 'wvlib'} aria-pressed={studio.fxSource === 'wvlib'}
              onclick={() => (studio.fxSource = 'wvlib')}>{t('tab.wvlib')}</button>
    </div>
    {#if studio.fxSource === 'wvlib'}
      <label class="search">
        <Icon name="search" size={16} stroke={2} />
        <input type="search" value={wvlib.q} placeholder={t('wvlib.search')} aria-label={t('wvlib.search')}
               spellcheck="false" oninput={(e) => wvlib.search(e.currentTarget.value)} />
      </label>
      <button class="reload" onclick={() => void wvlib.load()} title={t('wvlib.reload')}>
        <Icon name="loop" size={15} stroke={2} /> {t('wvlib.reload')}
      </button>
    {:else}
      {#if lib}
        {@const usage = t('fx.usage', { used: kb(lib.used), total: kb(lib.capacity) })}
        <div class="usage" title={usage}>
          <div class="meter"><span style:width="{Math.max(usedPct, lib.used ? 1 : 0)}%"></span></div>
          <span>{usage}</span>
        </div>
      {/if}
      <button class="primary" onclick={() => effects.pick()}><Icon name="file" size={16} stroke={2.1} /> {t('fx.install')}</button>
    {/if}
  </header>

  {#if studio.fxSource === 'wvlib'}
    <WvlibView />
  {:else if !lib}
    <p class="note">{t('fx.loading')}</p>
  {:else if !lib.modules.length}
    <div class="empty">
      <h2>{t('fx.empty_title')}</h2>
      <p>{t('fx.empty_text')}</p>
      <button class="primary" onclick={() => effects.pick()}><Icon name="file" size={16} stroke={2.1} /> {t('fx.install')}</button>
    </div>
  {:else}
    <div class="body">
      <nav class="list" aria-label={t('fx.list_aria')}>
        {#each groups as [menu, mods] (menu)}
          {@const mi = menuInfo(menu)}
          <h3 style:--c={mi.color}>{mi.name}</h3>
          {#each mods as x (x.id)}
            <button class:picked={x.id === effects.picked} style:--c={mi.color} onclick={() => (effects.picked = x.id)}
                    aria-current={x.id === effects.picked ? 'true' : undefined}>
              <Icon name={mi.icon} size={17} stroke={2} />
              <span class="nm">{x.name}</span>
              <span class="sz">{kb(x.size)}</span>
            </button>
          {/each}
        {/each}
      </nav>

      {#if m}
        {@const mi = menuInfo(m.menu)}
        <section class="detail" style:--c={mi.color} aria-label={m.name}>
          <div class="head">
            <span class="badge"><Icon name={mi.icon} size={24} stroke={2} /></span>
            <div>
              <span class="menu">{mi.name}{m.category ? ` · ${m.category}` : ''}</span>
              <h2>{m.name}</h2>
            </div>
            <button class="danger" onclick={() => effects.remove(m)}><Icon name="trash" size={15} stroke={2} /> {t('common.remove')}</button>
          </div>
          <dl class="facts">
            <div><dt>{t('fx.fact_id')}</dt><dd>{m.hex}</dd></div>
            <div><dt>{t('fx.fact_module')}</dt><dd>{kb(m.size)}</dd></div>
            <div><dt>{t('fx.fact_memory')}</dt><dd>{m.buffer ? t('fx.memory_buffer', { state: kb(m.state), buffer: kb(m.buffer) }) : kb(m.state)}</dd></div>
            <div><dt>{t('fx.fact_knobs')}</dt><dd>{m.params.length}</dd></div>
          </dl>
          <p class="where">{t('fx.where', { menu: mi.name })}</p>
          {#if m.params.length}
            <table>
              <thead><tr><th>{t('fx.col_param')}</th><th>{t('fx.col_range')}</th><th>{t('fx.col_default')}</th><th>{t('fx.col_values')}</th></tr></thead>
              <tbody>
                {#each m.params as q, k (k)}
                  <tr>
                    <td class="pn">{q.name}{#if q.sync}<span class="tag">sync</span>{/if}</td>
                    {#if q.options.length}
                      <td class="mono">{tn('fx.options', q.options.length)}</td>
                      <td class="mono">{q.options[Math.round(q.default)] ?? fxValue('', q.default)}</td>
                      <td class="opts">{#each q.options.filter(Boolean) as o (o)}<span>{o}</span>{/each}</td>
                    {:else}
                      <td class="mono">{range(q.unit, q.min, q.max)}</td>
                      <td class="mono">{fxValue(q.unit, q.default)}</td>
                      <td class="mono dim">{t('fx.step', { v: fxValue(q.unit.replace(/^[^%]*/, ''), q.step) })}</td>
                    {/if}
                  </tr>
                {/each}
              </tbody>
            </table>
          {/if}
        </section>
      {/if}
    </div>
  {/if}
</div>

{#if effects.picks}
  <ModuleSheet picks={effects.picks} title={t('fx.confirm_title')} hint={t('fx.hint')}
               hintError={t('fx.hint_errors')} installLabel={tn('fx.install_n', good.length)}
               onInstall={() => effects.install()} onCancel={() => (effects.picks = null)} />
{/if}

<style>
  .screen { flex: 1; min-width: 0; display: flex; flex-direction: column; }
  .tools { display: flex; align-items: center; gap: 18px; padding: 16px 24px 14px; border-bottom: 1px solid var(--line); }
  .title { display: flex; align-items: baseline; gap: 12px; flex: 1; min-width: 0; }
  h1 { margin: 0; font: 700 28px/1 var(--f-display); }
  .sub { font-size: 13px; color: var(--label); white-space: nowrap; }

  /* the source of the tab: the pedal's own library or the community's, one small switch */
  .source {
    display: flex; align-items: center; gap: 2px; padding: 2px; border-radius: var(--r-sm);
    background: var(--bg); border: 1px solid var(--border-off);
  }
  .source button {
    height: 28px; padding: 0 10px; border-radius: 4px; font: 600 13px var(--f-display); letter-spacing: 0.05em;
    text-transform: uppercase; color: var(--label); white-space: nowrap;
  }
  .source button:hover { background: var(--track); color: var(--text); }
  .source button.on { background: var(--raised); color: var(--text); box-shadow: inset 0 0 0 1px var(--border-off); }

  .search {
    display: flex; align-items: center; gap: 8px; width: 268px; height: 34px; padding: 0 10px;
    border-radius: var(--r-sm); background: var(--bg); border: 1px solid var(--border-off); color: var(--label);
  }
  .search:focus-within { border-color: var(--dim); color: var(--text); }
  .search input { flex: 1; min-width: 0; background: none; border: 0; outline: none; font: 400 14px var(--f-body); }
  .search input::placeholder { color: var(--label); }
  .reload {
    display: flex; align-items: center; gap: 7px; height: 34px; padding: 0 12px; border-radius: var(--r-sm);
    border: 1px solid var(--border-off); font: 600 14.5px var(--f-display); color: var(--label);
  }
  .reload:hover { background: var(--track); color: var(--text); }

  .usage { display: flex; align-items: center; gap: 10px; font: 500 12.5px var(--f-value); color: var(--label); white-space: nowrap; }
  .meter { width: 140px; height: 6px; border-radius: 3px; background: var(--track); overflow: hidden; }
  .meter span { display: block; height: 100%; background: var(--accent); }
  .primary {
    display: flex; align-items: center; gap: 7px; height: 36px; padding: 0 14px; border-radius: var(--r-sm);
    background: var(--accent); color: var(--accent-ink); font: 700 15px var(--f-display); border: 1px solid var(--accent);
  }
  .primary:hover:not(:disabled) { background: #f7c169; }
  .primary:disabled { opacity: 0.5; cursor: default; }
  .note { margin: 24px; color: var(--label); }
  .empty { max-width: 560px; margin: 60px auto; text-align: center; }
  .empty h2 { margin: 0 0 10px; font: 700 28px var(--f-display); }
  .empty p { color: var(--label); line-height: 1.55; margin: 0 0 20px; }
  .empty .primary { margin: 0 auto; }
  .body { flex: 1; min-height: 0; display: flex; }
  .list { flex: none; width: 300px; overflow-y: auto; padding: 8px 10px 20px; border-right: 1px solid var(--line); background: var(--surface); }
  .list h3 {
    display: flex; align-items: center; gap: 8px; margin: 14px 8px 6px;
    font: 600 12px var(--f-display); letter-spacing: 0.08em; text-transform: uppercase; color: var(--c);
  }
  .list button {
    display: flex; align-items: center; gap: 10px; width: 100%; height: 38px; padding: 0 10px;
    border-radius: var(--r-sm); color: var(--c); text-align: left;
  }
  .list button:hover { background: var(--raised); }
  .list button.picked { background: var(--raised); box-shadow: inset 0 0 0 1px var(--border-off); }
  .nm { flex: 1; min-width: 0; font: 600 15.5px var(--f-display); color: var(--text); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .sz { font: 500 11.5px var(--f-value); color: var(--label); }
  .detail { flex: 1; min-width: 0; overflow-y: auto; padding: 22px 28px 28px; }
  .head { display: flex; align-items: center; gap: 14px; margin-bottom: 16px; }
  .head > div { flex: 1; min-width: 0; }
  .badge { width: 46px; height: 46px; display: grid; place-items: center; border-radius: 13px; border: 2px solid var(--c); color: var(--c); background: var(--bg); flex: none; }
  .menu { font: 600 12px var(--f-display); letter-spacing: 0.08em; text-transform: uppercase; color: var(--c); }
  h2 { margin: 0; font: 700 30px/1.1 var(--f-display); }
  .danger {
    display: flex; align-items: center; gap: 7px; height: 36px; padding: 0 13px; border-radius: var(--r-sm);
    border: 1px solid var(--border-off); font: 600 15px var(--f-display); color: #ffb3b0;
  }
  .danger:hover { background: #2a1312; border-color: #6b2523; }
  .facts { display: flex; gap: 36px; margin: 0 0 8px; flex-wrap: wrap; }
  .facts dt { font: 600 11.5px var(--f-display); letter-spacing: 0.08em; text-transform: uppercase; color: var(--label); }
  .facts dd { margin: 3px 0 0; font: 500 14.5px var(--f-value); }
  .where { margin: 0 0 18px; font-size: 13px; color: var(--label); }
  table { width: 100%; border-collapse: collapse; }
  th { text-align: left; font: 600 11.5px var(--f-display); letter-spacing: 0.08em; text-transform: uppercase; color: var(--label); padding: 0 12px 8px 0; border-bottom: 1px solid var(--line); }
  td { padding: 9px 12px 9px 0; border-bottom: 1px solid var(--line); vertical-align: top; font-size: 14px; }
  .pn { font: 600 15px var(--f-display); white-space: nowrap; }
  .tag { margin-left: 8px; padding: 1px 6px; border-radius: 4px; border: 1px solid var(--border-off); font: 600 10.5px var(--f-display); letter-spacing: 0.05em; text-transform: uppercase; color: var(--label); }
  .mono { font: 500 13px var(--f-value); white-space: nowrap; }
  .dim { color: var(--label); }
  .opts { display: flex; flex-wrap: wrap; gap: 4px; }
  .opts span { padding: 2px 7px; border-radius: 4px; background: var(--surface); border: 1px solid var(--line); font: 500 12.5px var(--f-display); }

  @media (max-width: 1260px) {
    .sub { display: none; }
    .search { width: 220px; }
  }
</style>
