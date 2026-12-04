<script lang="ts">
  import Icon from './Icon.svelte';
  import { BROWSABLE, menuInfo, offered } from '../lib/menus';
  import { getGearGuide } from '../lib/gearGuide';
  import { studio } from '../lib/store.svelte';
  import { t } from '../lib/i18n.svelte';
  import type { CatalogItem } from '../lib/types';

  const MIN_MODELS_H = 88;
  const MIN_GRID_H = 136;

  let query = $state('');
  let subFilter = $state<string>('ALL');
  let rootEl = $state<HTMLElement>();
  let scrollEl = $state<HTMLElement>();
  let dragging = $state(false);
  let maxModelsH = $state(420);
  let shortViewport = $state(typeof window !== 'undefined' ? window.innerHeight <= 820 : false);

  const FAV_MENU = -1;
  const inFavs = $derived(studio.canFavorites && studio.browseMenu === FAV_MENU && !query.trim());
  const menu = $derived(menuInfo(studio.browseMenu < 0 ? 3 : studio.browseMenu));
  const target = $derived(studio.selectedBlock);
  const cellPick = $derived(studio.selection?.kind === 'cell');
  const expanded = $derived(!target && studio.selection?.kind !== 'joint');
  const special = (m: number) => m === 5 || m === 6 || m === 11;
  const replaced = (m: number) => m === 12 || m === 13 || m === 14;
  const isModItem = (m: number, item: CatalogItem) =>
    !special(m) && !replaced(m) && (item.kind === 'builtin' || item.kind === 'module');
  const items = (m: number) => (studio.catalogs[m] ?? []).filter((i) => offered(m, i));

  // Reset sub-category filter whenever active category changes
  let lastMenu = -1;
  $effect(() => {
    if (studio.browseMenu !== lastMenu) {
      lastMenu = studio.browseMenu;
      subFilter = 'ALL';
    }
  });

  // Auto-scroll active block's item into view ONLY when the selected block identity changes
  let lastScrolledKey = '';
  $effect(() => {
    const blk = target;
    const key = blk ? `${blk.slot}:${blk.menu}:${blk.id}` : '';
    if (!key || key === lastScrolledKey || !scrollEl || query.trim()) {
      if (!key) lastScrolledKey = '';
      return;
    }
    lastScrolledKey = key;
    const id = requestAnimationFrame(() => {
      const activeBtn = scrollEl?.querySelector<HTMLElement>('.item.here');
      activeBtn?.scrollIntoView({ block: 'nearest', behavior: 'smooth' });
    });
    return () => cancelAnimationFrame(id);
  });

  /** Available sub-categories inside the selected menu */
  const subCategories = $derived.by(() => {
    if (query.trim()) return [];
    const list = items(studio.browseMenu);
    const counts = new Map<string, number>();
    let modCount = 0;
    for (const item of list) {
      const label = item.type && item.type !== '-' && item.type !== '/' ? item.type : menu.name;
      counts.set(label, (counts.get(label) ?? 0) + 1);
      if (isModItem(studio.browseMenu, item)) modCount++;
    }
    const chips: { id: string; label: string; count: number }[] = [];
    if (counts.size > 1 || modCount > 0) {
      chips.push({ id: 'ALL', label: 'Todos', count: list.length });
      if (counts.size > 1) {
        for (const [label, count] of counts) chips.push({ id: label, label, count });
      }
      if (modCount > 0 && modCount < list.length) {
        chips.push({ id: '__MOD__', label: 'WaveOD MOD', count: modCount });
      }
    }
    return chips;
  });

  /** Grouped items either across all menus (search) or inside active menu */
  const groups = $derived.by(() => {
    const q = query.trim().toLowerCase();
    const out: { title: string; menu: number; items: CatalogItem[] }[] = [];
    if (q) {
      for (const m of BROWSABLE) {
        const found = items(m.menu).filter((i) => {
          const guide = !special(m.menu) ? getGearGuide(m.menu, i.name) : undefined;
          const ref = guide?.ref ?? '';
          const sub = i.type ?? '';
          return (
            i.name.toLowerCase().includes(q) ||
            ref.toLowerCase().includes(q) ||
            sub.toLowerCase().includes(q) ||
            (q === 'mod' && isModItem(m.menu, i))
          );
        });
        if (found.length) out.push({ title: m.name, menu: m.menu, items: found });
      }
      return out;
    }

    for (const item of items(studio.browseMenu)) {
      const title = item.type && item.type !== '-' && item.type !== '/' ? item.type : menu.name;
      if (subFilter === '__MOD__' && !isModItem(studio.browseMenu, item)) continue;
      if (subFilter !== 'ALL' && subFilter !== '__MOD__' && title !== subFilter) continue;
      let g = out.find((x) => x.title === title);
      if (!g) out.push((g = { title, menu: studio.browseMenu, items: [] }));
      g.items.push(item);
    }
    return out;
  });

  const showGroupHeaders = $derived(!!query.trim() || groups.length > 1);
  const totalCount = $derived(groups.reduce((s, g) => s + g.items.length, 0));

  const modeBadge = $derived(
    cellPick
      ? { tag: 'INSERIR NO SLOT', text: t('browser.hint_cell'), kind: 'cell' }
      : target
        ? { tag: 'SUBSTITUIR BLOCO', text: target.name, kind: 'replace' }
        : { tag: 'MODO LIVRE', text: t('browser.hint'), kind: 'free' },
  );

  // Compute safe upper bound from parent <main> so Grid never collapses below MIN_GRID_H
  function computeMaxH() {
    const main = rootEl?.parentElement;
    if (!main || !rootEl) return 420;
    const mainH = main.clientHeight;
    let others = 0;
    for (const child of Array.from(main.children)) {
      if (child === rootEl) continue;
      if (child.classList.contains('fit')) continue; // Grid
      others += (child as HTMLElement).offsetHeight;
    }
    const catH = rootEl.querySelector<HTMLElement>('.cat-bar')?.offsetHeight ?? 44;
    const splitterH = rootEl.querySelector<HTMLElement>('.splitter')?.offsetHeight ?? 8;
    return Math.max(MIN_MODELS_H, mainH - others - catH - splitterH - MIN_GRID_H);
  }

  $effect(() => {
    void expanded;
    const main = rootEl?.parentElement;
    if (!main) return;
    const update = () => {
      shortViewport = window.innerHeight <= 820;
      maxModelsH = computeMaxH();
    };
    update();
    const ro = new ResizeObserver(update);
    ro.observe(main);
    return () => ro.disconnect();
  });

  const autoModelsH = $derived(
    shortViewport ? (expanded ? 142 : 104) : (expanded ? 204 : 148),
  );
  const modelsH = $derived(
    Math.round(Math.max(MIN_MODELS_H, Math.min(maxModelsH, studio.browserHeight ?? autoModelsH))),
  );

  let startY = 0;
  let startH = 0;
  function splitDown(e: PointerEvent) {
    if (e.button !== 0) return;
    e.preventDefault();
    (e.currentTarget as HTMLElement).setPointerCapture(e.pointerId);
    maxModelsH = computeMaxH();
    startY = e.clientY;
    startH = modelsH;
    dragging = true;
  }
  function splitMove(e: PointerEvent) {
    if (!dragging) return;
    const dy = startY - e.clientY;
    studio.browserHeight = Math.max(MIN_MODELS_H, Math.min(maxModelsH, Math.round(startH + dy)));
  }
  function splitUp(e: PointerEvent) {
    if (!dragging) return;
    const el = e.currentTarget as HTMLElement;
    if (el.hasPointerCapture(e.pointerId)) el.releasePointerCapture(e.pointerId);
    dragging = false;
  }
  function splitReset() {
    studio.browserHeight = null;
  }
  function splitKey(e: KeyboardEvent) {
    if (e.key === 'ArrowUp' || e.key === 'ArrowDown') {
      e.preventDefault();
      maxModelsH = computeMaxH();
      const delta = e.key === 'ArrowUp' ? 36 : -36;
      studio.browserHeight = Math.max(MIN_MODELS_H, Math.min(maxModelsH, modelsH + delta));
    } else if (e.key === 'Home' || e.key === '0') {
      e.preventDefault();
      studio.browserHeight = null;
    }
  }

  function drag(e: DragEvent, m: number, index: number) {
    studio.draggingModel = { menu: m, index };
    e.dataTransfer?.setData('application/x-waveod-model', `${m}:${index}`);
    e.dataTransfer?.setData('text/plain', `waveod-model:${m}:${index}`);
    if (e.dataTransfer) e.dataTransfer.effectAllowed = 'copy';
  }
  function dragFav(e: DragEvent, key: number) {
    studio.draggingFav = key;
    e.dataTransfer?.setData('application/x-waveod-fav', String(key));
    e.dataTransfer?.setData('text/plain', `waveod-fav:${key}`);
    if (e.dataTransfer) e.dataTransfer.effectAllowed = 'copy';
  }
  function dragEnd() {
    setTimeout(() => { studio.draggingModel = null; studio.draggingFav = null; }, 0);
  }
</script>

<section class="browser" bind:this={rootEl} class:cell-pick={cellPick} class:resizing={dragging}
         aria-label={t('browser.categories')}>
  <!-- RESIZABLE SPLITTER HANDLE -->
  <!-- svelte-ignore a11y_no_noninteractive_tabindex -->
  <!-- svelte-ignore a11y_no_noninteractive_element_interactions -->
  <div class="splitter" role="separator" aria-orientation="horizontal" tabindex="0"
       title="Arraste para ajustar a altura da Biblioteca (duplo clique restaura)"
       onpointerdown={splitDown} onpointermove={splitMove} onpointerup={splitUp} onpointercancel={splitUp}
       ondblclick={splitReset} onkeydown={splitKey}>
    <span class="grip"></span>
  </div>

  <!-- HORIZONTAL CATEGORY DECK + INSTANT SEARCH -->
  <div class="cat-bar">
    <nav class="cats" aria-label={t('browser.categories')}>
      {#if studio.canFavorites}
        {@const favActive = inFavs}
        <button class="cat" class:active={favActive}
                style:--c="#F5A623" style:--dark="#2B2110"
                title="{t('fav.title')} ({studio.favorites.length})"
                aria-current={favActive ? 'true' : undefined}
                onclick={() => { studio.browseMenu = FAV_MENU; query = ''; void studio.loadFavorites(); }}>
          <span class="cat-ico"><Icon name="star" size={14} stroke={2.15} /></span>
          <span class="cat-lbl">{t('fav.title')}</span>
          {#if studio.favorites.length > 0}
            <span class="cat-cnt">{studio.favorites.length}</span>
          {/if}
        </button>
      {/if}
      {#each BROWSABLE as m (m.menu)}
        {@const active = studio.browseMenu === m.menu && !query}
        {@const directDrag = replaced(m.menu)}
        {@const catCount = items(m.menu).length}
        <button class="cat" class:active class:direct-drag={directDrag}
                style:--c={m.color} style:--dark={m.dark}
                draggable={directDrag}
                ondragstart={(e) => { if (directDrag) drag(e, m.menu, items(m.menu)[0]?.index ?? 0); }}
                ondragend={dragEnd}
                title={directDrag ? `${m.name} — arraste ou clique` : `${m.name} (${catCount})`}
                aria-current={active ? 'true' : undefined}
                onclick={() => { studio.browseMenu = m.menu; query = ''; void studio.ensureCatalog(m.menu); }}>
          <span class="cat-ico"><Icon name={m.icon} size={14} stroke={2.15} /></span>
          <span class="cat-lbl">{m.short}</span>
          {#if active && catCount > 0}
            <span class="cat-cnt">{catCount}</span>
          {/if}
        </button>
      {/each}
    </nav>

    <div class="cat-tools">
      <label class="search" class:has-q={!!query}>
        <Icon name="search" size={14} stroke={2.1} />
        <input type="search" placeholder="Buscar modelo ou referência (ex: JCM, Klon, Vox)..."
               bind:value={query} spellcheck="false" />
        {#if query}
          <button type="button" class="clr" onclick={() => (query = '')} aria-label="Limpar busca">✕</button>
        {/if}
      </label>
      <button type="button" class="collapse-btn" onclick={() => (studio.browserOpen = false)}
              title="Recolher Biblioteca (⌘K)" aria-label="Recolher Biblioteca">
        <Icon name="down" size={15} stroke={2.3} />
      </button>
    </div>
  </div>

  <!-- ORGANIZED HORIZONTAL SHELF: LEFT SUMMARY/FILTERS + MULTI-COLUMN MODEL CARDS -->
  <div class="models-bar" style:height="{modelsH}px" style:--c={query ? 'var(--accent)' : inFavs ? '#F5A623' : menu.color} style:--dark={inFavs ? '#2B2110' : menu.dark}>
    <aside class="meta">
      <div class="meta-head">
        <span class="meta-kicker">{query ? 'BUSCA GLOBAL' : inFavs ? 'BLOCOS SALVOS' : 'CATEGORIA'}</span>
        <div class="meta-title-row">
          <h2>{query ? t('browser.results') : inFavs ? t('fav.title') : menu.name}</h2>
          <span class="total-pill">{inFavs ? studio.favorites.length : totalCount}</span>
        </div>
      </div>

      {#if inFavs}
        <div class="fav-actions">
          <button type="button" class="fav-io-btn" onclick={() => void studio.importFavorites()} title={t('fav.import_title')}>
            <Icon name="upload" size={13} stroke={2.1} />
            <span>Importar .wvfav</span>
          </button>
          {#if studio.favorites.length > 0}
            <button type="button" class="fav-io-btn" onclick={() => void studio.exportFavorites(studio.favorites.map((f) => f.key))} title={t('fav.export_all_title')}>
              <Icon name="download" size={13} stroke={2.1} />
              <span>Exportar todos</span>
            </button>
          {/if}
        </div>
      {:else if subCategories.length > 0}
        <div class="sub-chips" role="tablist" aria-label="Subcategorias">
          {#each subCategories as chip (chip.id)}
            <button type="button" role="tab" class="sub-chip" class:on={subFilter === chip.id}
                    aria-selected={subFilter === chip.id}
                    onclick={() => (subFilter = chip.id)}>
              <span>{chip.label}</span>
              <small>{chip.count}</small>
            </button>
          {/each}
        </div>
      {/if}

      <div class="mode-card" class:cell={modeBadge.kind === 'cell'} class:replace={modeBadge.kind === 'replace'}>
        <span class="mode-tag">{modeBadge.tag}</span>
        <span class="mode-text">{inFavs ? t('fav.hint') : modeBadge.text}</span>
      </div>
    </aside>

    <div class="models-scroll" bind:this={scrollEl}>
      {#if inFavs}
        {#if studio.favorites.length > 0}
          <ul class="items fav-items">
            {#each studio.favorites as f (f.key)}
              {@const fm = menuInfo(f.menu)}
              {@const modelName = studio.favoriteModel(f)}
              <li class="fav-card" style:--c={fm.color} style:--dark={fm.dark}>
                <button type="button" class="item fav-main" disabled={f.missing}
                        draggable={!f.missing}
                        ondragstart={(e) => dragFav(e, f.key)}
                        ondragend={dragEnd}
                        onclick={() => void studio.applyFavorite(f.key)}
                        title={f.missing ? t('fav.missing_title') : `${f.name}${modelName ? ' · ' + modelName : ''} — ${t('fav.apply_title')}`}>
                  <span class="swatch" class:lit={f.default}></span>
                  <span class="info">
                    <span class="row-top">
                      <span class="name">{f.name}</span>
                      {#if f.default}<span class="tag fav-def">★</span>{/if}
                      {#if f.missing}<span class="tag">{t('fav.missing')}</span>{/if}
                    </span>
                    <span class="ref">{fm.short}{modelName ? ` · ${modelName}` : ''}</span>
                  </span>
                </button>
                <div class="fav-tools">
                  <button type="button" class="fav-tbtn" class:on={f.default} disabled={f.missing}
                          title={f.default ? t('fav.default_off_title') : t('fav.default_on_title')}
                          onclick={() => void studio.toggleFavoriteDefault(f.key)}>
                    <Icon name="star" size={12} stroke={2.2} />
                  </button>
                  <button type="button" class="fav-tbtn" title={t('fav.rename_title')}
                          onclick={() => void studio.renameFavorite(f.key)}>✎</button>
                  <button type="button" class="fav-tbtn" title={t('fav.export_title')}
                          onclick={() => void studio.exportFavorites([f.key])}>
                    <Icon name="download" size={12} stroke={2.1} />
                  </button>
                  <button type="button" class="fav-tbtn del" title={t('common.remove')}
                          onclick={() => void studio.deleteFavorite(f.key)}>
                    <Icon name="trash" size={12} stroke={2.1} />
                  </button>
                </div>
              </li>
            {/each}
          </ul>
        {:else}
          <div class="empty">
            <Icon name="star" size={18} stroke={1.8} />
            <span>{t('fav.none')}</span>
          </div>
        {/if}
      {:else}
      {#each groups as g (g.title + ':' + g.menu)}
        {@const gm = menuInfo(g.menu)}
        <div class="group" style:--c={gm.color} style:--dark={gm.dark}>
          {#if showGroupHeaders}
            <div class="group-head">
              <span class="group-dot"></span>
              <span class="group-title">{g.title}</span>
              <span class="group-line"></span>
              <span class="group-cnt">{g.items.length}</span>
            </div>
          {/if}
          <ul class="items">
            {#each g.items as item (item.index)}
              {@const here = target?.menu === g.menu && target?.id === item.id}
              {@const ref = !special(g.menu) ? getGearGuide(g.menu, item.name)?.ref : undefined}
              {@const isMod = isModItem(g.menu, item)}
              <li>
                <button type="button" class="item" class:here class:has-ref={!!ref}
                        draggable="true"
                        ondragstart={(e) => drag(e, g.menu, item.index)}
                        ondragend={dragEnd}
                        onpointerenter={() => (studio.hoveringEffect = true)}
                        onpointerleave={() => (studio.hoveringEffect = false)}
                        onclick={() => studio.choose(g.menu, item.index)}
                        title={ref ? `${item.name} — Inspirado em: ${ref}` : item.name}>
                  <span class="swatch" class:lit={here}></span>
                  <span class="info">
                    <span class="row-top">
                      <span class="name">{item.name}</span>
                      {#if isMod}<span class="tag">MOD</span>{/if}
                    </span>
                    {#if ref}
                      <span class="ref">{ref}</span>
                    {:else if item.type && item.type !== '-' && item.type !== '/'}
                      <span class="ref">{item.type}</span>
                    {/if}
                  </span>
                </button>
              </li>
            {/each}
          </ul>
        </div>
      {:else}
        <div class="empty">
          <Icon name="search" size={18} stroke={1.8} />
          <span>{query ? t('browser.none') : t('browser.reading')}</span>
        </div>
      {/each}
      {/if}
    </div>
  </div>
</section>

<style>
  .browser {
    flex: none;
    display: flex;
    flex-direction: column;
    min-width: 0;
    background: var(--browser-bg);
    border-top: 1px solid var(--card-border);
    box-shadow: 0 -6px 22px rgba(0, 0, 0, 0.22), inset 0 1px 0 rgba(255, 255, 255, 0.05);
    z-index: 5;
  }
  .browser.cell-pick {
    border-top-color: var(--accent);
    box-shadow: 0 -6px 24px rgba(56, 189, 248, 0.14), inset 0 1px 0 rgba(56, 189, 248, 0.25);
  }
  .browser.resizing { user-select: none; }

  /* Resizable Splitter */
  .splitter {
    height: 8px;
    flex: none;
    display: grid;
    place-items: center;
    cursor: ns-resize;
    background: var(--browser-bar-bg);
    border-bottom: 1px solid var(--line);
    touch-action: none;
  }
  .splitter:hover .grip, .browser.resizing .grip {
    background: var(--accent);
    width: 54px;
    box-shadow: 0 0 8px color-mix(in srgb, var(--accent) 55%, transparent);
  }
  .grip {
    width: 38px;
    height: 3px;
    border-radius: 99px;
    background: var(--wire);
    transition: width 0.14s, background 0.14s, box-shadow 0.14s;
  }

  /* Horizontal Category Bar */
  .cat-bar {
    display: flex;
    align-items: center;
    justify-content: space-between;
    gap: 10px;
    padding: 6px 12px;
    background: var(--surface);
    border-bottom: 1px solid var(--line);
  }
  .cats {
    flex: 1;
    min-width: 0;
    display: flex;
    align-items: center;
    gap: 4px;
    overflow-x: auto;
    scrollbar-width: none;
  }
  .cats::-webkit-scrollbar { display: none; }

  .cat {
    position: relative;
    flex: none;
    height: 32px;
    padding: 0 9px;
    border-radius: 7px;
    display: inline-flex;
    align-items: center;
    gap: 5px;
    background: var(--browser-chip-bg);
    border: 1px solid var(--line);
    color: var(--label);
    font: 600 13px/1 var(--f-display);
    letter-spacing: 0.02em;
    white-space: nowrap;
    transition: background 0.12s, border-color 0.12s, color 0.12s, box-shadow 0.12s;
  }
  .cat-ico {
    display: grid;
    place-items: center;
    color: var(--c);
    opacity: 0.88;
  }
  .cat:hover {
    background: var(--browser-chip-hover);
    border-color: var(--border-off);
    color: var(--text);
  }
  .cat:hover .cat-ico { opacity: 1; }
  .cat.active {
    background: linear-gradient(180deg, color-mix(in srgb, var(--c) 20%, var(--surface)) 0%, var(--dark) 100%);
    border-color: var(--c);
    color: var(--text);
    box-shadow: 0 0 12px color-mix(in srgb, var(--c) 24%, transparent), inset 0 1px 0 rgba(255, 255, 255, 0.12);
  }
  .cat.active .cat-ico { color: var(--c); opacity: 1; }
  .cat-cnt {
    padding: 1px 5px;
    border-radius: 99px;
    background: color-mix(in srgb, var(--bg) 65%, transparent);
    border: 1px solid color-mix(in srgb, var(--c) 45%, transparent);
    color: var(--c);
    font: 700 10px/1.1 var(--f-value);
  }
  .cat.direct-drag {
    cursor: grab;
    -webkit-user-drag: element;
  }

  .cat-tools {
    flex: none;
    display: flex;
    align-items: center;
    gap: 6px;
  }
  .search {
    width: 248px;
    height: 32px;
    padding: 0 9px;
    border-radius: 7px;
    display: flex;
    align-items: center;
    gap: 7px;
    background: var(--browser-input-bg);
    border: 1px solid var(--border-off);
    box-shadow: inset 0 2px 4px rgba(0, 0, 0, 0.18);
    color: var(--label);
    transition: border-color 0.14s, width 0.16s;
  }
  .search:focus-within, .search.has-q {
    border-color: var(--accent);
    color: var(--text);
  }
  .search input {
    flex: 1;
    min-width: 0;
    background: none;
    border: 0;
    outline: none;
    font: 400 12.5px/1 var(--f-body);
    color: var(--text);
    user-select: text;
  }
  .search input::placeholder { color: #6e7b91; }
  .clr {
    font-size: 11px;
    color: var(--label);
    padding: 2px 4px;
    border-radius: 4px;
  }
  .clr:hover { color: var(--text); background: var(--raised); }

  .collapse-btn {
    width: 30px;
    height: 32px;
    border-radius: 7px;
    display: grid;
    place-items: center;
    background: #161c26;
    border: 1px solid #232c3d;
    color: var(--label);
    transition: color 0.12s, border-color 0.12s, background 0.12s;
  }
  .collapse-btn:hover {
    color: var(--text);
    background: #1e2634;
    border-color: #38465f;
  }

  /* Lower Shelf */
  .models-bar {
    display: flex;
    align-items: stretch;
    min-width: 0;
    overflow: hidden;
  }

  /* Left Summary + Sub-Filter Sidebar */
  .meta {
    width: 196px;
    flex: none;
    padding: 9px 12px;
    display: flex;
    flex-direction: column;
    justify-content: space-between;
    gap: 7px;
    background: var(--browser-list-bg);
    border-right: 1px solid var(--line);
    overflow-y: auto;
    scrollbar-width: none;
  }
  .meta::-webkit-scrollbar { display: none; }
  .meta-head { display: flex; flex-direction: column; gap: 2px; }
  .meta-kicker {
    font: 700 9px/1 var(--f-display);
    letter-spacing: 0.14em;
    color: var(--c);
  }
  .meta-title-row {
    display: flex;
    align-items: center;
    justify-content: space-between;
    gap: 6px;
  }
  .meta h2 {
    margin: 0;
    font: 700 17px/1.1 var(--f-display);
    color: var(--text);
    white-space: nowrap;
    overflow: hidden;
    text-overflow: ellipsis;
  }
  .total-pill {
    flex: none;
    padding: 2px 7px;
    border-radius: 99px;
    background: var(--browser-chip-bg);
    border: 1px solid var(--line);
    font: 700 10.5px/1 var(--f-value);
    color: var(--c);
  }

  .sub-chips {
    display: flex;
    flex-wrap: wrap;
    gap: 4px;
  }
  .sub-chip {
    height: 22px;
    padding: 0 7px;
    border-radius: 5px;
    display: inline-flex;
    align-items: center;
    gap: 4px;
    background: var(--browser-chip-bg);
    border: 1px solid var(--line);
    color: var(--label);
    font: 600 11px/1 var(--f-display);
    transition: background 0.12s, border-color 0.12s, color 0.12s;
  }
  .sub-chip small {
    font: 600 9.5px/1 var(--f-value);
    opacity: 0.72;
  }
  .sub-chip:hover { color: var(--text); border-color: var(--border-off); }
  .sub-chip.on {
    background: color-mix(in srgb, var(--c) 18%, var(--surface));
    border-color: var(--c);
    color: var(--text);
  }
  .sub-chip.on small { color: var(--c); opacity: 1; }

  .mode-card {
    padding: 5px 8px;
    border-radius: 6px;
    background: var(--browser-input-bg);
    border: 1px solid var(--line);
    display: flex;
    flex-direction: column;
    gap: 2px;
  }
  .mode-card.cell {
    border-color: color-mix(in srgb, var(--accent) 45%, transparent);
    background: color-mix(in srgb, var(--accent) 8%, var(--browser-input-bg));
  }
  .mode-card.replace {
    border-color: color-mix(in srgb, var(--c) 45%, var(--line));
    background: color-mix(in srgb, var(--c) 8%, var(--browser-input-bg));
  }
  .mode-tag {
    font: 700 8.5px/1 var(--f-display);
    letter-spacing: 0.11em;
    color: var(--dim);
  }
  .mode-card.cell .mode-tag { color: var(--accent); }
  .mode-card.replace .mode-tag { color: var(--c); }
  .mode-text {
    font: 600 11px/1.2 var(--f-display);
    color: var(--text);
    white-space: nowrap;
    overflow: hidden;
    text-overflow: ellipsis;
  }

  /* Organized Multi-Column Scrollable Grid */
  .models-scroll {
    flex: 1;
    min-width: 0;
    overflow-y: auto;
    overflow-x: hidden;
    padding: 8px 12px 10px;
    display: flex;
    flex-direction: column;
    gap: 10px;
  }

  .group {
    display: flex;
    flex-direction: column;
    gap: 5px;
  }
  .group-head {
    display: flex;
    align-items: center;
    gap: 7px;
    padding: 0 2px;
  }
  .group-dot {
    width: 6px;
    height: 6px;
    border-radius: 50%;
    background: var(--c);
    box-shadow: 0 0 6px var(--c);
  }
  .group-title {
    font: 700 10.5px/1 var(--f-display);
    letter-spacing: 0.1em;
    text-transform: uppercase;
    color: var(--c);
  }
  .group-line {
    flex: 1;
    height: 1px;
    background: linear-gradient(90deg, color-mix(in srgb, var(--c) 32%, #222b3b), rgba(34, 43, 59, 0.2));
  }
  .group-cnt {
    font: 600 10px/1 var(--f-value);
    color: #7a889f;
  }

  .items {
    list-style: none;
    margin: 0;
    padding: 0;
    display: grid;
    grid-template-columns: repeat(auto-fill, minmax(184px, 1fr));
    gap: 5px 7px;
  }
  .items li { display: flex; min-width: 0; }

  .item {
    width: 100%;
    min-height: 36px;
    padding: 4px 9px;
    border-radius: 7px;
    display: flex;
    align-items: center;
    gap: 8px;
    background: var(--browser-card-bg);
    border: 1px solid var(--line);
    color: var(--text);
    text-align: left;
    cursor: grab;
    user-select: none;
    -webkit-user-drag: element;
    transition: border-color 0.12s, background 0.12s, box-shadow 0.12s, transform 0.08s;
  }
  .item:hover {
    background: var(--browser-card-hover);
    border-color: color-mix(in srgb, var(--c) 75%, var(--text));
    box-shadow: 0 3px 10px rgba(0, 0, 0, 0.2);
    transform: translateY(-1px);
  }
  .item.here {
    background: linear-gradient(180deg, color-mix(in srgb, var(--c) 24%, var(--surface)) 0%, var(--dark) 100%);
    border-color: var(--c);
    box-shadow: inset 0 1px 0 rgba(255, 255, 255, 0.14), 0 0 12px color-mix(in srgb, var(--c) 24%, transparent);
  }
  .swatch {
    width: 7px;
    height: 7px;
    border-radius: 50%;
    flex: none;
    background: color-mix(in srgb, var(--c) 48%, #222a38);
    transition: background 0.12s, box-shadow 0.12s;
  }
  .item:hover .swatch, .swatch.lit {
    background: var(--c);
    box-shadow: 0 0 7px var(--c);
  }
  .info {
    flex: 1;
    min-width: 0;
    display: flex;
    flex-direction: column;
    gap: 1px;
  }
  .row-top {
    display: flex;
    align-items: center;
    justify-content: space-between;
    gap: 5px;
    min-width: 0;
  }
  .name {
    font: 700 13px/1.15 var(--f-display);
    color: #f1f5f9;
    white-space: nowrap;
    overflow: hidden;
    text-overflow: ellipsis;
  }
  .item.here .name { color: #ffffff; }
  .ref {
    font: 400 10.5px/1.15 var(--f-body);
    color: #8b9bb4;
    white-space: nowrap;
    overflow: hidden;
    text-overflow: ellipsis;
  }
  .item.here .ref { color: color-mix(in srgb, var(--c) 65%, #e2e8f0); }
  .tag {
    flex: none;
    padding: 1.5px 4.5px;
    border-radius: 4px;
    background: rgba(56, 189, 248, 0.15);
    border: 1px solid rgba(56, 189, 248, 0.4);
    color: var(--accent);
    font: 700 8.5px/1 var(--f-value);
    letter-spacing: 0.04em;
  }

  .empty {
    margin: auto;
    padding: 18px;
    display: flex;
    align-items: center;
    gap: 8px;
    color: var(--label);
    font-size: 13px;
  }
  .fav-actions {
    display: flex;
    flex-direction: column;
    gap: 5px;
  }
  .fav-io-btn {
    display: inline-flex;
    align-items: center;
    gap: 7px;
    padding: 6px 9px;
    border-radius: 7px;
    background: var(--surface);
    border: 1px solid var(--border-off);
    color: var(--text);
    font: 500 11.5px/1 var(--f-body);
    transition: border-color 0.14s, background 0.14s, color 0.14s;
  }
  .fav-io-btn:hover {
    border-color: #f5a623;
    color: #f5a623;
    background: rgba(245, 166, 35, 0.08);
  }
  .fav-card {
    position: relative;
    display: flex;
    align-items: stretch;
  }
  .fav-card .fav-main {
    flex: 1;
    padding-right: 78px;
  }
  .fav-def {
    color: #f5a623 !important;
    border-color: rgba(245, 166, 35, 0.45) !important;
    background: rgba(245, 166, 35, 0.14) !important;
  }
  .fav-tools {
    position: absolute;
    right: 6px;
    top: 50%;
    transform: translateY(-50%);
    display: flex;
    align-items: center;
    gap: 3px;
    opacity: 0.72;
    transition: opacity 0.14s;
  }
  .fav-card:hover .fav-tools { opacity: 1; }
  .fav-tbtn {
    width: 20px;
    height: 20px;
    display: grid;
    place-items: center;
    border-radius: 5px;
    color: var(--label);
    font-size: 11px;
    transition: background 0.12s, color 0.12s;
  }
  .fav-tbtn:hover:not(:disabled) { background: rgba(255, 255, 255, 0.1); color: var(--text); }
  .fav-tbtn.on { color: #f5a623; }
  .fav-tbtn.del:hover { color: #f87171; background: rgba(248, 113, 113, 0.14); }

  @media (max-width: 1480px) {
    .cat { height: 29px; padding: 0 7px; font-size: 12px; gap: 4px; }
    .search { width: 196px; height: 29px; }
    .collapse-btn { height: 29px; width: 28px; }
    .meta { width: 168px; padding: 7px 10px; }
    .items { grid-template-columns: repeat(auto-fill, minmax(166px, 1fr)); }
  }
</style>
