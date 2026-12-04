<script lang="ts">
  // Rock-solid floating dialog for "Exportar Ajustes" (copies one module's settings from current scene to chosen scenes).
  // Portals to <body> and closes reliably on any pointerdown outside the dialog, Escape, or Cancel — while immune to
  // 450ms background polling and trackpad micro-scrolls.
  import { untrack } from 'svelte';
  import Icon from './Icon.svelte';
  import { studio } from '../lib/store.svelte';
  import { t, isAny } from '../lib/i18n.svelte';
  import type { Block } from '../lib/types';

  let {
    block,
    anchor,
    onclose,
  }: {
    block: Block;
    anchor: HTMLElement;
    onclose: () => void;
  } = $props();

  const act = $derived(studio.rig?.scene.active ?? 0);
  const sceneNames = $derived(studio.rig?.scene.names ?? ['', '', '', '']);
  const isDefault = (name: string, n: number) => !name || isAny('ctl.scene', name.toUpperCase(), { n: n + 1 });

  const initialAct = untrack(() => studio.rig?.scene.active ?? 0);
  let chosen = $state<boolean[]>([0, 1, 2, 3].map((n) => n !== initialAct));
  let busy = $state(false);
  let popEl = $state<HTMLDivElement>();
  let pos = $state<{ left: number; top: number } | null>(null);

  function portal(node: HTMLElement) {
    document.body.appendChild(node);
    return { destroy() { node.remove(); } };
  }

  function position() {
    const a = anchor.getBoundingClientRect();
    const w = popEl?.offsetWidth ?? 332;
    const h = popEl?.offsetHeight ?? 192;
    const left = Math.min(Math.max(12, a.right - w), window.innerWidth - w - 12);
    const above = a.top - 10 - h;
    const top = above >= 12 ? above : Math.min(window.innerHeight - h - 12, a.bottom + 10);
    pos = { left, top };
  }

  $effect(() => {
    void popEl;
    position();
    const onOutside = (e: PointerEvent) => {
      if (busy) return;
      const target = e.target as Node | null;
      if (target && (popEl?.contains(target) || anchor.contains(target))) return;
      onclose();
    };
    window.addEventListener('resize', position);
    window.addEventListener('pointerdown', onOutside, true);
    return () => {
      window.removeEventListener('resize', position);
      window.removeEventListener('pointerdown', onOutside, true);
    };
  });

  const targets = $derived([0, 1, 2, 3].filter((n) => n !== act && chosen[n]));
  const targetLabel = $derived(targets.map((n) => `C${n + 1}`).join(', '));
  const allSelected = $derived(targets.length === 3);
  const blockCount = $derived(studio.rig?.blocks.length ?? 0);

  function toggleScene(n: number) {
    if (n === act) return;
    chosen = chosen.map((v, i) => (i === n ? !v : v));
  }

  function selectAll() {
    chosen = [0, 1, 2, 3].map((n) => n !== act);
  }

  async function apply() {
    if (!targets.length || busy) return;
    busy = true;
    await studio.exportBlockToScenes(block.slot, targets);
    busy = false;
    onclose();
  }

  async function applyAllBlocks() {
    if (!targets.length || busy || blockCount < 1) return;
    busy = true;
    await studio.exportAllBlocksToScenes(targets);
    busy = false;
    onclose();
  }

  function onWinKey(e: KeyboardEvent) {
    if (e.key === 'Escape') {
      e.preventDefault();
      e.stopPropagation();
      if (!busy) onclose();
    } else if (e.key === 'Enter' && targets.length && !busy) {
      e.preventDefault();
      void apply();
    }
  }
</script>

<svelte:window onkeydown={onWinKey} />

<div class="export-layer" use:portal>
  <div class="export-scrim" role="presentation" onpointerdown={() => !busy && onclose()}></div>
  <div class="export-pop" bind:this={popEl} role="dialog" aria-modal="true"
       aria-label={t('params.export_scenes_head', { name: block.name })}
       style:left={pos ? `${pos.left}px` : undefined}
       style:top={pos ? `${pos.top}px` : undefined}>
    <header>
      <h3>{t('params.export_scenes_head', { name: block.name })}</h3>
      <p>{t('params.export_scenes_lead', { n: act + 1 })}</p>
    </header>

    <div class="scenes">
      {#each [0, 1, 2, 3] as n (n)}
        {@const isCurrent = n === act}
        {@const custom = !isDefault(sceneNames[n], n) ? sceneNames[n] : ''}
        <button type="button" class="scene-chip" class:current={isCurrent} class:on={!isCurrent && chosen[n]}
                disabled={isCurrent || busy} onclick={() => toggleScene(n)}
                aria-pressed={!isCurrent && chosen[n]}>
          <span class="check" aria-hidden="true">{isCurrent ? '•' : chosen[n] ? '✓' : ''}</span>
          <b>C{n + 1}</b>
          {#if custom}<small>{custom}</small>{/if}
        </button>
      {/each}
    </div>

    <footer>
      {#if !allSelected}
        <button type="button" class="ghost" disabled={busy} onclick={selectAll}>{t('params.export_scenes_all')}</button>
      {/if}
      <span class="spacer"></span>
      <button type="button" class="ghost" disabled={busy} onclick={onclose}>{t('common.cancel')}</button>
      <button type="button" class="primary" disabled={!targets.length || busy} onclick={apply}>
        {targets.length ? t('params.export_scenes_go', { list: targetLabel }) : t('params.export_scenes')}
      </button>
    </footer>

    {#if blockCount > 1}
      <div class="all-blocks-row">
        <button type="button" class="all-blocks-btn" disabled={!targets.length || busy} onclick={applyAllBlocks}>
          <Icon name="scene" size={14} stroke={2} />
          <span>{targets.length
            ? t('params.export_scenes_all_blocks', { n: blockCount, list: targetLabel })
            : t('params.export_scenes_all_blocks', { n: blockCount, list: '—' })}</span>
        </button>
      </div>
    {/if}
  </div>
</div>

<style>
  .export-layer {
    position: fixed;
    inset: 0;
    z-index: 60;
  }
  .export-scrim {
    position: fixed;
    inset: 0;
    background: rgba(0, 0, 0, 0.22);
  }
  .export-pop {
    position: fixed;
    z-index: 1;
    width: 332px;
    padding: 14px 15px;
    display: flex;
    flex-direction: column;
    gap: 12px;
    background: var(--raised);
    border: 1px solid var(--accent);
    border-radius: var(--r-md);
    box-shadow: var(--float-shadow);
    animation: pop 0.14s var(--ease-out);
  }
  header h3 {
    margin: 0;
    font: 700 16px/1.2 var(--f-display);
    color: var(--text);
  }
  header p {
    margin: 3px 0 0;
    font-size: 12.5px;
    color: var(--label);
  }

  .scenes {
    display: grid;
    grid-template-columns: repeat(4, 1fr);
    gap: 6px;
  }
  .scene-chip {
    display: flex;
    flex-direction: column;
    align-items: center;
    justify-content: center;
    gap: 2px;
    min-height: 48px;
    padding: 6px 4px;
    border-radius: var(--r-sm);
    background: var(--bg);
    border: 1px solid var(--border-off);
    color: var(--label);
    font: 700 14.5px/1 var(--f-display);
    transition: background 0.12s, border-color 0.12s, color 0.12s;
  }
  .scene-chip:hover:not(:disabled) {
    background: var(--surface);
    border-color: var(--dim);
    color: var(--text);
  }
  .scene-chip.on {
    background: #241b0c;
    border-color: var(--accent);
    color: var(--accent);
  }
  .scene-chip.current {
    opacity: 0.45;
    cursor: default;
  }
  .check {
    font: 700 11px/1 var(--f-value);
    height: 11px;
  }
  .scene-chip small {
    font: 500 10px/1 var(--f-display);
    max-width: 100%;
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
    color: inherit;
    opacity: 0.85;
  }

  footer {
    display: flex;
    align-items: center;
    gap: 6px;
  }
  .spacer { flex: 1; }
  footer button {
    height: 32px;
    padding: 0 11px;
    border-radius: var(--r-sm);
    font: 600 13.5px/1 var(--f-display);
  }
  .ghost {
    border: 1px solid var(--border-off);
    color: var(--label);
  }
  .ghost:hover:not(:disabled) {
    background: var(--track);
    color: var(--text);
  }
  .primary {
    background: var(--accent);
    color: var(--accent-ink);
    font-weight: 700;
  }
  .primary:hover:not(:disabled) { background: #f7c169; }
  .primary:disabled, .ghost:disabled { opacity: 0.45; cursor: default; }
  .all-blocks-row {
    padding-top: 9px;
    border-top: 1px solid var(--line);
  }
  .all-blocks-btn {
    width: 100%;
    height: 32px;
    padding: 0 10px;
    border-radius: var(--r-sm);
    border: 1px solid var(--border-off);
    background: var(--bg);
    color: var(--label);
    display: flex;
    align-items: center;
    justify-content: center;
    gap: 7px;
    font: 600 12.5px/1 var(--f-display);
    transition: background 0.12s, border-color 0.12s, color 0.12s;
  }
  .all-blocks-btn:hover:not(:disabled) {
    background: var(--surface);
    border-color: var(--accent);
    color: var(--text);
  }
  .all-blocks-btn:disabled { opacity: 0.45; cursor: default; }
  @keyframes pop { from { opacity: 0; transform: translateY(4px); } }
</style>
