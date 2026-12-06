<!--
  The community's effects (wvlib) in the Studio: search the site's list, filter by menu, read what an effect is,
  install it on the pedal's flash — or install it and drop it into the edited preset, ready to play.
  Near-black ground, the menu colour and line icon of each effect; amber only for the app's own actions.
-->
<script lang="ts">
  import { untrack } from 'svelte';
  import Icon from './Icon.svelte';
  import ModuleSheet from './ModuleSheet.svelte';
  import { effects, kb } from '../lib/fx.svelte';
  import { MENUS, menuInfo } from '../lib/menus';
  import { decimal, i18n, num, t, tn } from '../lib/i18n.svelte';
  import { wvlib } from '../lib/wvlib.svelte';
  import type { WvlibItem } from '../lib/types';

  $effect(() => { untrack(() => void wvlib.enter()); });
  // the sheet says "novo"/"substitui" from the pedal's library: the tab may be the first to need it
  $effect(() => { untrack(() => void effects.enter()); });

  const picked = $derived(wvlib.item);
  const pickedMenu = $derived(picked ? menuInfo(MENUS.find((m) => m.tag === picked.menu)?.menu ?? -1) : null);
  const groups = $derived.by(() => {
    const by = new Map<number, WvlibItem[]>();
    for (const x of wvlib.items) {
      const menu = MENUS.find((m) => m.tag === x.menu)?.menu ?? -1;
      if (!by.has(menu)) by.set(menu, []);
      by.get(menu)!.push(x);
    }
    return [...by.entries()]
      .sort((a, b) => a[0] - b[0])
      .map(([menu, items]) => ({ mi: menuInfo(menu), items }));
  });

  const rating = (x: WvlibItem) => x.rating.avg === null ? t('wvlib.no_rating') : decimal(x.rating.avg.toFixed(1));
  const date = (iso: string) => {
    const d = new Date(iso);
    return Number.isNaN(d.getTime()) ? iso : d.toLocaleDateString(i18n.lang);
  };
</script>

<div class="screen">
  <header class="tools">
    <div class="title">
      <h1>wvlib</h1>
      <span class="sub">{t('wvlib.sub')}</span>
    </div>
    <label class="search">
      <Icon name="search" size={16} stroke={2} />
      <input type="search" value={wvlib.q} placeholder={t('wvlib.search')} aria-label={t('wvlib.search')}
             spellcheck="false" oninput={(e) => wvlib.search(e.currentTarget.value)} />
    </label>
    <button class="reload" onclick={() => void wvlib.load()} title={t('wvlib.reload')}>
      <Icon name="loop" size={15} stroke={2} /> {t('wvlib.reload')}
    </button>
  </header>

  {#if wvlib.error}
    <div class="offline">
      <div class="card">
        <h2>{t('wvlib.offline_title')}</h2>
        <p>{t('wvlib.offline_text')}</p>
        <p class="why">{wvlib.error}</p>
        <button class="primary" onclick={() => void wvlib.load()}>
          <Icon name="loop" size={15} stroke={2} /> {t('wvlib.reload')}
        </button>
      </div>
    </div>
  {:else}
    <nav class="filters" aria-label={t('wvlib.filters')}>
      <button class="chip all" aria-current={wvlib.menu === '' ? 'true' : undefined} onclick={() => wvlib.filter('')}>
        <i class="dot"></i><b>{t('wvlib.all')}</b><span class="n">{num(wvlib.all)}</span>
      </button>
      {#each MENUS.filter((m) => (wvlib.menus[m.tag] ?? 0) > 0) as m (m.tag)}
        <button class="chip" class:current={wvlib.menu === m.tag} style:--c={m.color}
                aria-current={wvlib.menu === m.tag ? 'true' : undefined} onclick={() => wvlib.filter(m.tag)}>
          <i class="dot"></i><b>{m.tag}</b><span class="n">{num(wvlib.menus[m.tag])}</span>
        </button>
      {/each}
    </nav>

    {#if wvlib.loading && !wvlib.items.length}
      <p class="note">{t('wvlib.loading')}</p>
    {:else if !wvlib.items.length}
      <div class="empty">
        <h2>{t('wvlib.empty_title')}</h2>
        <p>{t('wvlib.empty_text')}</p>
      </div>
    {:else}
      <div class="body2">
        <nav class="list" aria-label={t('wvlib.list')}>
          {#each groups as g (g.mi.tag)}
            <h3 style:--c={g.mi.color}>{g.mi.name} <span class="n">{num(g.items.length)}</span></h3>
            {#each g.items as x (x.slug)}
              <button class:picked={x.slug === wvlib.picked} style:--c={g.mi.color}
                      aria-current={x.slug === wvlib.picked ? 'true' : undefined}
                      onclick={() => (wvlib.picked = x.slug)}>
                <Icon name={g.mi.icon} size={18} stroke={2} />
                <span class="txt">
                  <span class="nm">{x.name}</span>
                  <span class="by"><span class="at">@</span>{x.author.handle}</span>
                </span>
                <span class="meta">
                  <span class="rating" class:none={x.rating.avg === null}>
                    {#if x.rating.avg !== null}<Icon name="star" size={11} stroke={1.5} />{/if}{rating(x)}
                  </span>
                  <span class="down"><Icon name="download" size={11} stroke={2.4} />{num(x.downloads)}</span>
                </span>
              </button>
            {/each}
          {/each}
        </nav>

        {#if picked && pickedMenu}
          <section class="detail" style:--c={pickedMenu.color} aria-label={picked.name}>
            <div class="head">
              <span class="badge"><Icon name={pickedMenu.icon} size={24} stroke={2} /></span>
              <div class="who">
                <div class="menu">{pickedMenu.name}</div>
                <h2>{picked.name}</h2>
                <div class="author">{t('wvlib.by')} <span class="at">@</span>{picked.author.handle}</div>
              </div>
              <div class="actions">
                <button class="ghost" disabled={wvlib.previewing} onclick={() => void wvlib.preview(false)}>{t('wvlib.install')}</button>
                <button class="primary" disabled={wvlib.previewing} onclick={() => void wvlib.preview(true)}>
                  <Icon name="download" size={15} stroke={2.2} /> {t('wvlib.install_test')}
                </button>
              </div>
            </div>

            <dl class="facts">
              <div><dt>{t('wvlib.file')}</dt><dd>{picked.fileName}</dd></div>
              <div><dt>{t('wvlib.size')}</dt><dd>{kb(picked.fileSize)}</dd></div>
              <div><dt>{t('wvlib.abi')}</dt><dd>v{num(picked.abi)}</dd></div>
              <div><dt>{t('wvlib.downloads')}</dt><dd>{num(picked.downloads)}</dd></div>
              <div>
                <dt>{t('wvlib.rating')}</dt>
                <dd>{rating(picked)}{#if picked.rating.avg !== null && picked.rating.count > 0}{' '}
                  <span class="notes">· {tn('wvlib.notes', picked.rating.count)}</span>{/if}</dd>
              </div>
              <div><dt>{t('wvlib.published')}</dt><dd class="plain">{date(picked.createdAt)}</dd></div>
            </dl>

            <p class="label">{t('wvlib.about')}</p>
            <p class="about">{picked.description}</p>

            <p class="where">{t('wvlib.where', { menu: pickedMenu.name })}</p>

            <div class="notice">
              <span class="mark"><Icon name="info" size={15} stroke={1.8} /></span>
              <span>{t('wvlib.notice')}</span>
            </div>
          </section>
        {/if}
      </div>
    {/if}
  {/if}
</div>

{#if wvlib.picks}
  <ModuleSheet picks={wvlib.picks} title={t('wvlib.confirm_title')} hint={t('wvlib.confirm_hint')}
               note={t('wvlib.confirm_notice')}
               installLabel={wvlib.test ? t('wvlib.install_test') : t('wvlib.install')}
               onInstall={() => void wvlib.install()} onCancel={() => (wvlib.picks = null)} />
{/if}

<style>
  .screen { flex: 1; min-width: 0; display: flex; flex-direction: column; }
  .tools { display: flex; align-items: center; gap: 18px; padding: 16px 24px 14px; border-bottom: 1px solid var(--line); }
  .title { display: flex; align-items: baseline; gap: 12px; flex: 1; min-width: 0; }
  h1 { margin: 0; font: 700 28px/1 var(--f-display); letter-spacing: 0.01em; }
  .sub { font-size: 13px; color: var(--label); white-space: nowrap; }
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

  .filters { display: flex; align-items: center; gap: 6px; padding: 10px 24px; border-bottom: 1px solid var(--line); }
  .chip {
    display: flex; align-items: center; gap: 8px; height: 30px; padding: 0 11px; border-radius: var(--r-sm);
    border: 1px solid transparent; color: var(--label); font: 600 13px var(--f-display); letter-spacing: 0.05em;
    text-transform: uppercase;
  }
  .chip:hover { background: var(--raised); color: var(--text); }
  .chip .dot { width: 7px; height: 7px; border-radius: 50%; background: var(--c, var(--dim)); }
  .chip.all .dot { background: var(--accent); }
  .chip b { color: var(--text); font-weight: 600; }
  .chip .n { font: 500 11.5px var(--f-value); letter-spacing: 0; color: var(--label); }
  .chip[aria-current='true'] { background: var(--raised); border-color: var(--border-off); color: var(--text); }

  .body2 { flex: 1; min-height: 0; display: flex; }
  .list { flex: none; width: 320px; overflow-y: auto; padding: 8px 10px 20px; border-right: 1px solid var(--line); background: var(--surface); }
  .list h3 {
    display: flex; align-items: center; gap: 8px; margin: 14px 8px 6px;
    font: 600 12px var(--f-display); letter-spacing: 0.08em; text-transform: uppercase; color: var(--c);
  }
  .list h3 .n { font: 500 11px var(--f-value); letter-spacing: 0; color: var(--label); }
  .list button {
    display: flex; align-items: center; gap: 10px; width: 100%; min-height: 54px; padding: 7px 10px;
    border-radius: var(--r-sm); color: var(--c); text-align: left;
  }
  .list button:hover { background: var(--raised); }
  .list button.picked { background: var(--raised); box-shadow: inset 0 0 0 1px var(--border-off); }
  .txt { flex: 1; min-width: 0; display: flex; flex-direction: column; gap: 2px; }
  .nm { font: 600 15.5px var(--f-display); color: var(--text); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .by { font-size: 12px; color: var(--label); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .by .at { color: var(--dim); }
  .meta { flex: none; display: flex; flex-direction: column; align-items: flex-end; gap: 3px; }
  .rating { font: 500 12px var(--f-value); color: var(--text); }
  .rating :global(svg) { fill: currentColor; }
  .meta .none { font: 500 11px var(--f-body); color: var(--label); }
  .down { display: flex; align-items: center; gap: 4px; font: 500 11.5px var(--f-value); color: var(--label); }

  .detail { flex: 1; min-width: 0; overflow-y: auto; padding: 22px 28px 28px; }
  .head { display: flex; align-items: flex-start; gap: 14px; margin-bottom: 18px; }
  .head .badge {
    width: 46px; height: 46px; display: grid; place-items: center; border-radius: 13px;
    border: 2px solid var(--c); color: var(--c); background: var(--bg); flex: none; margin-top: 2px;
  }
  .head .who { flex: 1; min-width: 0; }
  .menu { font: 600 12px var(--f-display); letter-spacing: 0.08em; text-transform: uppercase; color: var(--c); }
  h2 { margin: 2px 0; font: 700 30px/1.1 var(--f-display); }
  .author { font-size: 13px; color: var(--label); }
  .author .at { color: var(--dim); }
  .actions { display: flex; align-items: center; gap: 8px; flex: none; padding-top: 8px; }
  .ghost {
    display: flex; align-items: center; gap: 7px; height: 36px; padding: 0 13px; border-radius: var(--r-sm);
    border: 1px solid var(--border-off); font: 600 15px var(--f-display); color: var(--text);
  }
  .ghost:hover { background: var(--track); }
  .primary {
    display: flex; align-items: center; gap: 8px; height: 36px; padding: 0 14px; border-radius: var(--r-sm);
    background: var(--accent); color: var(--accent-ink); font: 700 15px var(--f-display); border: 1px solid var(--accent);
  }
  .primary:hover { background: #f7c169; }

  .facts { display: grid; grid-template-columns: repeat(3, minmax(0, 1fr)); gap: 14px 28px; margin: 0 0 22px; }
  .facts dt { font: 600 11.5px var(--f-display); letter-spacing: 0.08em; text-transform: uppercase; color: var(--label); }
  .facts dd { margin: 4px 0 0; font: 500 14.5px var(--f-value); color: var(--text); }
  .facts dd.plain { font: 400 14px var(--f-body); }
  .facts dd .notes { color: var(--label); font: 400 13px var(--f-body); }

  .label { font: 600 11.5px var(--f-display); letter-spacing: 0.08em; text-transform: uppercase; color: var(--label); margin: 0 0 7px; }
  .about { max-width: 68ch; margin: 0 0 18px; font-size: 14px; line-height: 1.6; color: var(--text); }
  .where { margin: 0 0 18px; font-size: 13px; color: var(--label); }
  .notice {
    display: flex; gap: 9px; max-width: 78ch; padding: 10px 12px; border-radius: var(--r-sm);
    background: var(--surface); border: 1px solid var(--line); font-size: 12.5px; line-height: 1.5; color: var(--label);
  }
  .notice .mark { flex: none; margin-top: 1px; color: var(--label); }

  .note { margin: 40px auto; color: var(--label); }
  .empty { max-width: 470px; margin: 60px auto; text-align: center; }
  .empty h2 { margin: 0 0 8px; font: 700 26px var(--f-display); }
  .empty p { margin: 0; color: var(--label); line-height: 1.55; }

  .offline { flex: 1; display: grid; place-items: center; padding: 24px; }
  .offline .card { max-width: 470px; text-align: center; }
  .offline h2 { margin: 0 0 8px; font: 700 26px var(--f-display); }
  .offline p { margin: 0 0 18px; color: var(--label); line-height: 1.55; }
  .offline p.why { margin: -8px 0 18px; font-size: 12.5px; color: var(--dim); }
  .offline .primary { margin: 0 auto; }
  .actions button:disabled { opacity: 0.5; cursor: default; }

  @media (max-width: 1260px) {
    .sub { display: none; }
    .list { width: 300px; }
    .search { width: 220px; }
  }
</style>
