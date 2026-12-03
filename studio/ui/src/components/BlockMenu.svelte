<script lang="ts">
  // The block's context menu: a right click on a block of the chain (Grid.svelte) opens it at the pointer, with
  // the block already selected. Esc or a click elsewhere closes it; the arrow keys, Home and End move between
  // the items. Copy is refused for Split / Path B / Merge and for a missing model, as the store refuses them too.
  import { tick } from 'svelte';
  import Icon from './Icon.svelte';
  import { moveFocus } from '../lib/floating';
  import { studio } from '../lib/store.svelte';
  import { t } from '../lib/i18n.svelte';

  let { x, y, onclose }: { x: number; y: number; onclose: () => void } = $props();

  const blk = $derived(studio.selectedBlock);
  const clip = $derived(studio.blockClip);
  const noCopy = $derived(blk?.kind === 'routing' || blk?.kind === 'missing');

  // the menu is anchored at the pointer but kept inside the window: it is measured once it is in the DOM
  const MARGIN = 8;
  let menu = $state<HTMLDivElement>();
  let left = $state(0);
  let top = $state(0);
  let placed = $state(false);

  $effect(() => {
    if (!menu) return;
    left = Math.max(MARGIN, Math.min(x, window.innerWidth - menu.offsetWidth - MARGIN));
    top = Math.max(MARGIN, Math.min(y, window.innerHeight - menu.offsetHeight - MARGIN));
    placed = true;
  });

  // focus once the menu is visible: `placed` only flips the CSS class in the next DOM update, and a hidden
  // element (visibility: hidden) refuses focus, so wait for that update before focusing
  $effect(() => {
    if (!placed || !menu) return;
    void tick().then(() => menu?.querySelector<HTMLButtonElement>('button:not(:disabled)')?.focus());
  });

  $effect(() => {
    const away = (e: PointerEvent) => {
      if (!(e.target instanceof Node) || !menu?.contains(e.target)) onclose();
    };
    const resize = () => onclose();
    window.addEventListener('pointerdown', away, true);
    window.addEventListener('resize', resize);
    return () => {
      window.removeEventListener('pointerdown', away, true);
      window.removeEventListener('resize', resize);
    };
  });

  function key(e: KeyboardEvent) {
    if (e.key === 'Escape') {
      e.preventDefault();
      e.stopPropagation();
      onclose();
    } else if (e.key === 'Tab') {
      // Tab closes the menu; stop the browser from sending the focus to the next control of the page so
      // Grid.svelte can put it back on the block the menu belongs to
      e.preventDefault();
      onclose();
    } else if (menu && moveFocus(menu, e)) {
      e.stopPropagation();
    }
  }

  function copy() {
    if (!blk) return;
    void studio.copyBlock(blk.slot);
    onclose();
  }
  function paste() {
    if (!clip) return;
    void studio.pasteBlockLive();
    onclose();
  }
  function toggle() {
    if (!blk) return;
    void studio.toggle(blk.slot);
    onclose();
  }
  function remove() {
    if (!blk) return;
    void studio.remove(blk.slot);
    onclose();
  }
</script>

{#if blk}
  <div class="menu" class:placed bind:this={menu} role="menu" tabindex="-1" aria-label={blk.name}
       style:left="{left}px" style:top="{top}px" onkeydown={key}>
    <button class="item" role="menuitem" disabled={noCopy} title={t('grid.copy_block_title')} onclick={copy}>
      <Icon name="copy" size={17} stroke={1.9} />
      <span>{t('grid.copy_block')}</span>
    </button>
    <button class="item" role="menuitem" disabled={!clip}
            title={clip ? t('grid.paste_block_title', { name: clip.name }) : ''} onclick={paste}>
      <Icon name="paste" size={17} stroke={1.9} />
      <span>{t('grid.paste_block')}</span>
    </button>
    <hr />
    <button class="item" role="menuitem" onclick={toggle}>
      <Icon name="power" size={17} stroke={2.2} />
      <span>{blk.on ? t('grid.turn_off') : t('grid.turn_on')}</span>
    </button>
    <button class="item danger" role="menuitem" title={t('params.remove_title')} onclick={remove}>
      <Icon name="trash" size={17} stroke={2.2} />
      <span>{t('common.remove')}</span>
    </button>
  </div>
{/if}

<style>
  .menu {
    position: fixed;
    z-index: 40;
    min-width: 214px;
    padding: 5px;
    background: var(--raised);
    border: 1px solid var(--border-off);
    border-radius: var(--r-md);
    box-shadow: var(--float-shadow);
    visibility: hidden;
  }
  .menu.placed { visibility: visible; animation: menu-in 0.14s var(--ease-out); }
  .item {
    display: flex;
    align-items: center;
    gap: 10px;
    width: 100%;
    height: 34px;
    padding: 0 10px;
    border-radius: var(--r-sm);
    text-align: left;
    font: 600 14.5px/1 var(--f-display);
    color: var(--text);
  }
  .item :global(svg) { flex: none; color: var(--label); }
  .item:hover:not(:disabled) { background: var(--track); }
  .item:hover:not(:disabled) :global(svg) { color: var(--text); }
  .item:disabled { color: var(--dim); cursor: default; }
  .item:disabled :global(svg) { color: var(--dim); }
  .item.danger:hover:not(:disabled) { color: var(--error); }
  .item.danger:hover:not(:disabled) :global(svg) { color: var(--error); }
  hr { height: 1px; margin: 4px 6px; border: 0; background: var(--line); }
  @keyframes menu-in { from { opacity: 0; transform: translateY(-3px); } }
</style>
