<script lang="ts">
  import Icon from './Icon.svelte';
  import { floating, moveFocus } from '../lib/floating';
  import { isVacant, presetLabel, studio } from '../lib/store.svelte';
  import { t } from '../lib/i18n.svelte';

  let query = $state('');
  let listEl = $state<HTMLUListElement>();
  let didInitialScroll = false;
  let lastScrolledIdx = -1;

  // ---------------------------------------------------------------- actions menu (...)
  let menuOpen = $state(false);
  let menuAnchor = $state<HTMLButtonElement>();
  let renaming = $state(false);
  let draft = $state('');
  let placing = $state<{ op: 'move' | 'copy'; src: number } | null>(null);

  const rig = $derived(studio.rig);
  const activeIdx = $derived(rig?.index ?? -1);
  const activeEntry = $derived(activeIdx >= 0 ? studio.presets[activeIdx] : undefined);
  const activeVacant = $derived(isVacant(activeEntry));

  const shown = $derived.by(() => {
    const q = query.trim().toLowerCase();
    if (!q) return studio.presets;
    return studio.presets.filter(
      (p) => p.name.toLowerCase().includes(q) || presetLabel(p.index).toLowerCase().includes(q),
    );
  });

  const storedCount = $derived(studio.presets.filter((p) => !isVacant(p)).length);

  $effect(() => {
    const idx = activeIdx;
    const total = studio.presets.length;
    if (idx < 0 || total === 0 || !listEl || query.trim()) return;
    if (idx === lastScrolledIdx) return;
    const row = listEl.querySelector<HTMLElement>(`[data-preset="${idx}"]`);
    if (row) {
      lastScrolledIdx = idx;
      row.scrollIntoView({ block: didInitialScroll ? 'nearest' : 'center' });
      didInitialScroll = true;
    }
  });

  $effect(() => {
    void activeIdx;
    menuOpen = false;
    renaming = false;
  });

  function quickSave(e: MouseEvent) {
    e.stopPropagation();
    menuOpen = false;
    void studio.save();
  }

  function toggleMenu(e: MouseEvent) {
    e.stopPropagation();
    menuOpen = !menuOpen;
  }

  function closeMenu(refocus = false) {
    menuOpen = false;
    if (refocus) menuAnchor?.focus();
  }

  function menuKey(e: KeyboardEvent) {
    if (e.key === 'Escape') {
      e.stopPropagation();
      closeMenu(true);
    } else if (e.key === 'Tab') {
      closeMenu();
    } else {
      moveFocus(e.currentTarget as HTMLElement, e);
    }
  }

  function focusFirst(node: HTMLElement) {
    node.querySelector<HTMLElement>('button:not(:disabled)')?.focus({ preventScroll: true });
  }

  function takeFocus(node: HTMLInputElement) {
    node.focus();
    node.select();
  }

  function startRename() {
    if (activeIdx < 0) return;
    closeMenu();
    draft = (rig?.name || activeEntry?.name || '').trim();
    renaming = true;
  }

  function commitRename() {
    if (!renaming) return;
    const idx = activeIdx;
    const next = draft;
    renaming = false;
    if (idx >= 0) void studio.renamePreset(idx, next);
  }

  function renameKey(e: KeyboardEvent) {
    if (e.key === 'Enter') {
      e.preventDefault();
      commitRename();
    } else if (e.key === 'Escape') {
      e.stopPropagation();
      renaming = false;
    }
  }

  function startPlace(op: 'move' | 'copy') {
    if (activeIdx < 0) return;
    closeMenu();
    placing = { op, src: activeIdx };
  }

  function doExport() {
    if (activeIdx < 0) return;
    closeMenu();
    void studio.exportPreset(activeIdx);
  }

  function doImport() {
    if (activeIdx < 0) return;
    closeMenu();
    void studio.importPreset(activeIdx);
  }

  function doClearChain() {
    if (activeIdx < 0) return;
    closeMenu();
    void studio.clearChain();
  }

  function pickPreset(index: number) {
    if (placing) {
      const pl = placing;
      placing = null;
      if (pl.src === index) return;
      if (pl.op === 'move') void studio.movePreset(pl.src, index);
      else void studio.copyPreset(pl.src, index);
      return;
    }
    void studio.activate(index);
  }

  function onWinKey(e: KeyboardEvent) {
    if (e.key === 'Escape' && placing) {
      e.stopPropagation();
      placing = null;
    }
  }
</script>

<svelte:window onkeydown={onWinKey} />

<aside class="preset-sidebar" class:picking={!!placing} aria-label={t('presets.aria')}>
  <header class="head">
    <div class="title-wrap">
      <h2>{t('sidebar.title')}</h2>
      {#if studio.presets.length > 0}
        <span class="count">{storedCount}</span>
      {/if}
    </div>
    <button class="hide-btn" onclick={() => (studio.presetSidebarOpen = false)}
            title={t('sidebar.hide')} aria-label={t('sidebar.hide')}>
      <Icon name="prev" size={16} stroke={2.3} />
    </button>
  </header>

  <label class="search">
    <Icon name="search" size={15} stroke={2} />
    <input type="search" placeholder={t('bar.search')} bind:value={query} spellcheck="false" />
  </label>

  {#if placing}
    {@const pl = placing}
    <div class="placing-banner" role="status">
      <div class="placing-text">
        <b>{t(pl.op === 'move' ? 'presets.place_move' : 'presets.place_copy', { label: presetLabel(pl.src) })}</b>
        <span>{t('presets.place_hint')}</span>
      </div>
      <button class="placing-cancel" onclick={() => (placing = null)}>{t('common.cancel')}</button>
    </div>
  {/if}

  <div class="scroll">
    <ul bind:this={listEl} role="listbox" aria-label={t('presets.aria')}>
      {#each shown as p (p.index)}
        {@const active = p.index === rig?.index}
        {@const vacant = isVacant(p) && !active}
        {@const label = presetLabel(p.index)}
        {@const displayName = active && rig ? (rig.name || t('ctl.unnamed')) : vacant ? t('presets.vacant') : (p.name || t('ctl.unnamed'))}
        {@const isPlacingSrc = placing?.src === p.index}
        <li data-preset={p.index} role="option" aria-selected={active}>
          <div class="row" class:active class:vacant class:placing-src={isPlacingSrc}>
            {#if active && renaming}
              <div class="rename-row">
                <span class="num">{label}</span>
                <input class="rename-input" bind:value={draft} maxlength="17" spellcheck="false"
                       aria-label={t('preset.name_aria')} use:takeFocus
                       onkeydown={renameKey} onblur={() => (renaming = false)} />
              </div>
            {:else}
              <button class="pick" onclick={() => pickPreset(p.index)}
                      title="{label} · {displayName}">
                <span class="num">{label}</span>
                <span class="name">{displayName}</span>
                {#if active && rig?.dirty}
                  <span class="dot" title={t('bar.dirty')} aria-label={t('bar.dirty')}></span>
                {:else if p.place === 1 && !active}
                  <span class="orig" title={t('bar.original_title')}>orig</span>
                {/if}
              </button>
              {#if active && !placing}
                <button class="quick-save" class:dirty={!!rig?.dirty} onclick={quickSave}
                        title={rig?.dirty ? t('sidebar.quick_save', { label }) : t('sidebar.saved_ok', { label })}
                        aria-label={t('sidebar.quick_save', { label })}>
                  <Icon name="save" size={14} stroke={2.1} />
                </button>
                <button class="more-btn" class:open={menuOpen} bind:this={menuAnchor} onclick={toggleMenu}
                        aria-haspopup="menu" aria-expanded={menuOpen}
                        title={t('sidebar.more', { label })} aria-label={t('sidebar.more', { label })}>
                  <Icon name="dots" size={15} stroke={3.1} />
                </button>
              {/if}
            {/if}
          </div>
        </li>
      {:else}
        <li class="empty">
          {query ? t('presets.none', { query }) : t('browser.reading')}
        </li>
      {/each}
    </ul>
  </div>
</aside>

{#if menuOpen && menuAnchor && activeIdx >= 0}
  <div class="preset-menu" role="menu" tabindex="-1" aria-label={t('sidebar.more', { label: presetLabel(activeIdx) })}
       onkeydown={menuKey} use:floating={{ anchor: menuAnchor, onclose: () => closeMenu() }} use:focusFirst>
    <button role="menuitem" disabled={activeVacant} onclick={startRename}>
      <Icon name="pencil" size={14} stroke={2} />
      <span>{t('preset.rename')}</span>
    </button>
    <button role="menuitem" disabled={activeVacant} onclick={() => startPlace('move')}>
      <Icon name="SR" size={14} stroke={2} />
      <span>{t('preset.move_to')}</span>
    </button>
    <button role="menuitem" disabled={activeVacant} onclick={() => startPlace('copy')}>
      <Icon name="scene" size={14} stroke={2} />
      <span>{t('preset.copy_to')}</span>
    </button>
    <div class="divider" role="separator"></div>
    <button role="menuitem" disabled={activeVacant} onclick={doExport}>
      <Icon name="SND" size={14} stroke={2} />
      <span>{t('preset.export')}</span>
    </button>
    <button role="menuitem" onclick={doImport}>
      <Icon name="RTN" size={14} stroke={2} />
      <span>{activeVacant ? t('preset.import_here') : t('preset.import_over')}</span>
    </button>
    <div class="divider" role="separator"></div>
    <button role="menuitem" class="danger" disabled={!rig?.blocks.length} onclick={doClearChain}>
      <Icon name="trash" size={14} stroke={2} />
      <span>{t('preset.clear_chain')}</span>
    </button>
  </div>
{/if}

<style>
  .preset-sidebar {
    display: flex;
    flex-direction: column;
    width: 268px;
    flex: none;
    border-right: 1px solid var(--line);
    background: var(--surface);
    min-height: 0;
  }
  @media (max-width: 1440px) {
    .preset-sidebar { width: 236px; }
  }
  @media (max-width: 1200px) {
    .preset-sidebar { width: 214px; }
  }

  .head {
    display: flex;
    align-items: center;
    justify-content: space-between;
    gap: 8px;
    padding: 12px 10px 6px 14px;
    flex: none;
  }
  .title-wrap {
    display: flex;
    align-items: baseline;
    gap: 8px;
    min-width: 0;
  }
  h2 {
    margin: 0;
    font: 700 18px/1.1 var(--f-display);
    letter-spacing: 0.03em;
    text-transform: uppercase;
    color: var(--text);
  }
  .count {
    font: 500 12px/1 var(--f-value);
    color: var(--label);
  }
  .hide-btn {
    width: 28px;
    height: 28px;
    display: grid;
    place-items: center;
    border-radius: var(--r-sm);
    color: var(--label);
    border: 1px solid transparent;
    transition: color 0.15s, background 0.15s, border-color 0.15s;
  }
  .hide-btn:hover {
    color: var(--text);
    background: var(--raised);
    border-color: var(--border-off);
  }

  .search {
    display: flex;
    align-items: center;
    gap: 7px;
    margin: 4px 10px 8px;
    padding: 0 9px;
    height: 32px;
    flex: none;
    border-radius: var(--r-sm);
    background: var(--bg);
    border: 1px solid var(--border-off);
    color: var(--label);
  }
  .search:focus-within {
    border-color: var(--dim);
    color: var(--text);
  }
  .search input {
    flex: 1;
    min-width: 0;
    background: none;
    border: 0;
    outline: none;
    font: 400 13px var(--f-body);
  }
  .search input::placeholder { color: var(--label); }

  .placing-banner {
    display: flex;
    align-items: center;
    justify-content: space-between;
    gap: 8px;
    margin: 0 10px 8px;
    padding: 8px 10px;
    border-radius: var(--r-sm);
    background: #241b0c;
    border: 1px solid #6a4c18;
    flex: none;
  }
  .placing-text {
    display: flex;
    flex-direction: column;
    gap: 2px;
    min-width: 0;
    font-size: 12px;
    line-height: 1.25;
    color: #f4d69c;
  }
  .placing-text b {
    font: 700 13px/1.2 var(--f-display);
    color: var(--accent);
  }
  .placing-cancel {
    flex: none;
    height: 24px;
    padding: 0 8px;
    border-radius: 4px;
    border: 1px solid #6a4c18;
    font: 600 12px/1 var(--f-display);
    color: var(--text);
  }
  .placing-cancel:hover { background: #3a2a10; }

  .scroll {
    flex: 1;
    min-height: 0;
    overflow-y: auto;
    padding: 0 6px 12px;
  }
  ul {
    list-style: none;
    margin: 0;
    padding: 0;
    display: flex;
    flex-direction: column;
    gap: 2px;
  }

  .row {
    display: flex;
    align-items: center;
    gap: 3px;
    border-radius: var(--r-sm);
    padding-right: 4px;
    transition: background 0.12s, box-shadow 0.12s;
  }
  .row:hover {
    background: var(--raised);
  }
  .preset-sidebar.picking .row:hover:not(.placing-src) {
    background: #221b0e;
    box-shadow: inset 0 0 0 1px var(--accent);
  }
  .row.placing-src {
    opacity: 0.55;
  }
  .row.active {
    background: var(--bg);
    box-shadow: inset 2px 0 0 var(--accent), inset 0 0 0 1px var(--border-off);
  }

  .rename-row {
    flex: 1;
    min-width: 0;
    display: flex;
    align-items: center;
    gap: 8px;
    padding: 4px 4px 4px 9px;
  }
  .rename-input {
    flex: 1;
    min-width: 0;
    height: 26px;
    padding: 0 7px;
    border-radius: 4px;
    background: var(--surface);
    border: 1px solid var(--accent);
    outline: none;
    font: 600 14.5px var(--f-display);
    color: var(--text);
    user-select: text;
  }

  .pick {
    flex: 1;
    min-width: 0;
    display: flex;
    align-items: center;
    gap: 8px;
    padding: 6px 4px 6px 9px;
    text-align: left;
  }
  .num {
    font: 500 12.5px/1 var(--f-value);
    color: var(--label);
    width: 30px;
    flex: none;
  }
  .row.active .num {
    color: var(--accent);
    font-weight: 600;
  }
  .name {
    flex: 1;
    min-width: 0;
    font: 600 15px/1.2 var(--f-display);
    color: var(--text);
    white-space: nowrap;
    overflow: hidden;
    text-overflow: ellipsis;
  }
  .row.vacant .name {
    color: var(--off);
    font-weight: 500;
  }
  .dot {
    width: 7px;
    height: 7px;
    flex: none;
    border-radius: 50%;
    background: var(--accent);
  }
  .orig {
    flex: none;
    font: 600 10px/1 var(--f-display);
    letter-spacing: 0.04em;
    text-transform: uppercase;
    color: var(--off);
  }

  .quick-save,
  .more-btn {
    width: 26px;
    height: 26px;
    flex: none;
    display: grid;
    place-items: center;
    border-radius: 5px;
    border: 1px solid var(--border-off);
    background: var(--surface);
    color: var(--label);
    transition: background 0.15s, color 0.15s, border-color 0.15s, transform 0.1s;
  }
  .quick-save:hover,
  .more-btn:hover,
  .more-btn.open {
    background: var(--raised);
    color: var(--text);
    border-color: var(--accent);
  }
  .quick-save.dirty {
    background: var(--accent);
    border-color: var(--accent);
    color: var(--accent-ink);
  }
  .quick-save.dirty:hover {
    background: #f7c169;
    border-color: #f7c169;
    color: var(--accent-ink);
  }
  .quick-save:active,
  .more-btn:active {
    transform: scale(0.94);
  }

  .empty {
    padding: 12px 10px;
    font-size: 13px;
    color: var(--label);
  }

  /* floating menu placed in <body> by floating() */
  .preset-menu {
    position: fixed;
    z-index: 50;
    min-width: 196px;
    padding: 6px;
    display: flex;
    flex-direction: column;
    gap: 2px;
    background: var(--raised);
    border: 1px solid var(--border-off);
    border-radius: var(--r-md);
    box-shadow: var(--float-shadow);
    animation: pop 0.15s var(--ease-out);
  }
  .preset-menu button {
    display: flex;
    align-items: center;
    gap: 9px;
    width: 100%;
    height: 32px;
    padding: 0 10px;
    border-radius: var(--r-sm);
    text-align: left;
    font: 600 14px/1 var(--f-display);
    color: var(--text);
    transition: background 0.12s, color 0.12s;
  }
  .preset-menu button:hover:not(:disabled),
  .preset-menu button:focus-visible:not(:disabled) {
    background: var(--track);
    outline: none;
  }
  .preset-menu button:disabled {
    color: var(--dim);
    cursor: default;
  }
  .preset-menu button.danger:not(:disabled) {
    color: #ff9c98;
  }
  .preset-menu button.danger:hover:not(:disabled),
  .preset-menu button.danger:focus-visible:not(:disabled) {
    background: #3a1716;
    color: #ffd6d4;
  }
  .preset-menu .divider {
    height: 1px;
    margin: 4px 6px;
    background: var(--line);
  }
  @keyframes pop { from { opacity: 0; } }
</style>
