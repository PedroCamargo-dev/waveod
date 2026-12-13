<!--
  The pedal's presets as a column at the chain screen's left: place and name ("50A  CLEAN SKY"), one row each, the
  banks a little apart. A click loads one (unsaved edits are asked about first); the active one is raised, its place
  in amber, a dot when it has edits. The list keeps where it was scrolled while the screen is away and follows the
  active preset when it changes (the pedal's footswitches too). Hidden or shown from the preset bar (studio.rail);
  never in a window under 1240px (App.svelte), narrower under 1440px: the chain and the bar need the room. One tab stop:
  the arrows, Home and End walk the rows.
-->
<script lang="ts" module>
  /** where the list was left (the chain screen is built again each time it is shown): -1 = never shown yet */
  let keptScroll = -1;
</script>

<script lang="ts">
  import { untrack } from 'svelte';
  import { moveFocus, scrollTo } from '../lib/floating';
  import { isVacant, presetLabel, studio } from '../lib/store.svelte';
  import { t } from '../lib/i18n.svelte';

  let list = $state<HTMLElement>();
  const current = $derived(studio.rig?.index ?? -1);
  const listed = $derived(studio.presets.length > 0);
  let placed = false;
  // the first time on the active preset, centred; after that back where it was, and the active one centred only
  // when it is out of view (it may have changed while the screen was away)
  $effect(() => {
    const i = current;
    if (!list || !listed || i < 0) return;
    untrack(() => {
      const row = list!.querySelector<HTMLElement>(`[data-i="${i}"]`);
      if (!placed && keptScroll >= 0) list!.scrollTop = keptScroll;
      scrollTo(list!, row, placed || keptScroll >= 0);
      placed = true;
    });
  });
  function scrolled() {
    if (placed && list) keptScroll = list.scrollTop;
  }
  function go(i: number) {
    if (i !== current) void studio.activate(i);
  }
</script>

<nav class="rail" aria-label={t('rail.aria')}>
  <!-- svelte-ignore a11y_no_noninteractive_element_interactions -->
  <ul bind:this={list} onscroll={scrolled} onkeydown={(e) => list && moveFocus(list, e)}>
    {#each studio.presets as p (p.index)}
      {@const vacant = isVacant(p)}
      {@const here = p.index === current}
      <li class:bank={p.index % 4 === 0 && p.index > 0}>
        <button data-i={p.index} class:vacant class:here aria-current={here ? 'true' : undefined}
                tabindex={here || (current < 0 && p.index === 0) ? 0 : -1}
                onclick={() => go(p.index)}>
          <span class="num">{presetLabel(p.index)}</span>
          <span class="name">{vacant ? t('presets.vacant') : p.name || t('ctl.unnamed')}</span>
          {#if here && studio.rig?.dirty}<i class="dirty" title={t('bar.dirty')}></i>{/if}
        </button>
      </li>
    {/each}
  </ul>
</nav>

<style>
  .rail { display: flex; width: 200px; flex: none; min-height: 0; padding: 4px 0 0 20px; background: var(--bg); }
  ul { flex: 1; min-width: 0; list-style: none; margin: 0; padding: 0 6px 16px 0; overflow-y: auto; overscroll-behavior: contain; }
  li.bank { margin-top: 6px; }
  button {
    display: flex;
    align-items: baseline;
    gap: 8px;
    width: 100%;
    height: 30px;
    padding: 0 10px 0 8px;
    border-radius: 10px;
    text-align: left;
    transition: background 0.15s;
  }
  button:hover { background: var(--deep); }
  .num { flex: none; width: 30px; font: 500 13px/30px var(--f-display); font-variant-numeric: tabular-nums; color: var(--quiet); }
  .name {
    flex: 1;
    min-width: 0;
    font: 600 15px/30px var(--f-display);
    color: var(--primary);
    white-space: nowrap;
    overflow: hidden;
    text-overflow: ellipsis;
  }
  .vacant .name { color: var(--faint); font-weight: 500; }
  .vacant .num { color: var(--faint); }
  /* the active preset: raised, its place in amber (the app's own state) */
  .here, .here:hover { background: var(--surface); }
  .here .num { color: var(--accent); font-weight: 600; }
  .dirty { flex: none; align-self: center; width: 7px; height: 7px; border-radius: 50%; background: var(--accent); }
  /* a narrower window keeps more of its room for the chain and the preset bar */
  @media (max-width: 1439px) { .rail { width: 160px; } .num { width: 28px; } button { gap: 6px; } }
</style>
