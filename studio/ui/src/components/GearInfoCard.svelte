<!--
  Recessed studio reference & preset module mounted in the right bay of a hardware faceplate.
  Displays the real-world equipment reference, sonic character, and 3 personalized starting-point
  configurations with live match detection and 1-click knob application.
-->
<script lang="ts">
  import {
    formatPresetPreview,
    formatResolvedValue,
    resolvePresetValues,
    type GearGuide,
    type GearPreset,
  } from '../lib/gearGuide';
  import { studio } from '../lib/store.svelte';
  import type { Param } from '../lib/types';

  let {
    guide,
    params,
    dimmed = false,
  }: {
    guide: GearGuide;
    params: Param[];
    dimmed?: boolean;
  } = $props();

  let flashIdx = $state<number | null>(null);
  let timer: ReturnType<typeof setTimeout> | undefined;

  const resolvedPresets = $derived(
    guide.presets.map((preset) => {
      const items = resolvePresetValues(params, preset.values);
      const matchesLive =
        items.length > 0 &&
        items.every(({ param, value }) => {
          const tol = param.options.length > 0 ? 0.4 : Math.max(param.step || 0, (param.max - param.min) * 0.015);
          return Math.abs(param.value - value) <= tol;
        });
      return {
        preset,
        items,
        matchesLive,
        preview: formatPresetPreview(items, 3),
        fullTip: items
          .map(({ param, value }) => `${param.name}: ${formatResolvedValue(param, value)}`)
          .join(' · '),
      };
    }),
  );

  function apply(idx: number, items: Array<{ param: Param; value: number }>, _preset: GearPreset) {
    if (!items.length) return;
    for (const { param, value } of items) {
      studio.setParam(param.k, value);
    }
    flashIdx = idx;
    clearTimeout(timer);
    timer = setTimeout(() => {
      flashIdx = null;
    }, 900);
  }
</script>

<aside class="info-card" class:dimmed aria-label="Referência e sugestões de timbre">
  <div class="info-top">
    <div class="ref-line">
      <span class="ref-tag">INSPIRADO EM</span>
      <strong class="ref-name" title={guide.ref}>{guide.ref}</strong>
    </div>
    <p class="char-txt" title={guide.character}>{guide.character}</p>
  </div>

  <div class="presets-box">
    <div class="presets-head">
      <span>Timbres personalizados</span>
      <em>1 clique aplica nos knobs</em>
    </div>
    <div class="presets-grid">
      {#each resolvedPresets as entry, i (entry.preset.name)}
        {@const active = entry.matchesLive || flashIdx === i}
        <button
          type="button"
          class="preset-btn"
          class:active
          class:flashing={flashIdx === i}
          disabled={!entry.items.length}
          title={entry.fullTip ? `${entry.preset.name} — ${entry.fullTip}` : entry.preset.name}
          onclick={() => apply(i, entry.items, entry.preset)}
        >
          <span class="p-top">
            <span class="p-led" class:lit={active}></span>
            <span class="p-name">{entry.preset.name}</span>
          </span>
          {#if entry.preview}
            <span class="p-vals">{entry.preview}</span>
          {/if}
        </button>
      {/each}
    </div>
  </div>
</aside>

<style>
  .info-card {
    flex: 1 0 326px;
    min-width: 292px;
    max-width: 640px;
    margin-left: auto;
    height: 100%;
    display: flex;
    flex-direction: column;
    justify-content: space-between;
    gap: 6px;
    padding: 8px 12px;
    border-radius: 9px;
    background: linear-gradient(180deg, rgba(11, 14, 20, 0.86) 0%, rgba(7, 9, 13, 0.94) 100%);
    border: 1px solid rgba(255, 255, 255, 0.16);
    box-shadow:
      inset 0 2px 10px rgba(0, 0, 0, 0.65),
      0 1px 0 rgba(255, 255, 255, 0.1);
    color: #f1f5f9;
    overflow: hidden;
  }
  .info-card.dimmed { opacity: 0.76; }

  .info-top {
    display: flex;
    flex-direction: column;
    gap: 3px;
    min-width: 0;
  }
  .ref-line {
    display: flex;
    align-items: center;
    gap: 7px;
    min-width: 0;
  }
  .ref-tag {
    flex: none;
    padding: 2px 6px;
    border-radius: 4px;
    background: rgba(245, 176, 65, 0.16);
    border: 1px solid rgba(245, 176, 65, 0.42);
    color: #f5b041;
    font: 700 8.5px/1 var(--f-display);
    letter-spacing: 0.1em;
    text-transform: uppercase;
  }
  .ref-name {
    font: 700 14px/1.15 var(--f-display);
    color: #ffffff;
    white-space: nowrap;
    overflow: hidden;
    text-overflow: ellipsis;
  }
  .char-txt {
    margin: 0;
    font: 400 11.5px/1.3 var(--f-body);
    color: #cbd5e1;
    display: -webkit-box;
    -webkit-line-clamp: 2;
    line-clamp: 2;
    -webkit-box-orient: vertical;
    overflow: hidden;
  }

  .presets-box {
    display: flex;
    flex-direction: column;
    gap: 4px;
    padding-top: 5px;
    border-top: 1px solid rgba(255, 255, 255, 0.1);
    min-width: 0;
  }
  .presets-head {
    display: flex;
    align-items: baseline;
    justify-content: space-between;
    gap: 8px;
  }
  .presets-head span {
    font: 700 9.5px/1 var(--f-display);
    letter-spacing: 0.09em;
    text-transform: uppercase;
    color: #94a3b8;
  }
  .presets-head em {
    font: 400 10px/1 var(--f-body);
    font-style: normal;
    color: #64748b;
    white-space: nowrap;
  }

  .presets-grid {
    display: grid;
    grid-template-columns: repeat(3, minmax(0, 1fr));
    gap: 6px;
  }
  .preset-btn {
    display: flex;
    flex-direction: column;
    align-items: flex-start;
    justify-content: center;
    gap: 2.5px;
    padding: 5px 8px;
    border-radius: 6px;
    background: linear-gradient(180deg, rgba(30, 38, 52, 0.72) 0%, rgba(16, 21, 30, 0.85) 100%);
    border: 1px solid rgba(255, 255, 255, 0.13);
    box-shadow: inset 0 1px 0 rgba(255, 255, 255, 0.07), 0 2px 4px rgba(0, 0, 0, 0.35);
    color: #f8fafc;
    text-align: left;
    min-width: 0;
    transition: background 0.13s, border-color 0.13s, box-shadow 0.13s, transform 0.08s;
  }
  .preset-btn:hover:not(:disabled) {
    background: linear-gradient(180deg, rgba(56, 189, 248, 0.18) 0%, rgba(24, 34, 48, 0.9) 100%);
    border-color: rgba(56, 189, 248, 0.65);
  }
  .preset-btn:active:not(:disabled) { transform: translateY(1px); }
  .preset-btn.active {
    background: linear-gradient(180deg, rgba(245, 176, 65, 0.22) 0%, rgba(36, 26, 12, 0.88) 100%);
    border-color: #f5b041;
    box-shadow: 0 0 12px rgba(245, 176, 65, 0.2), inset 0 1px 0 rgba(255, 255, 255, 0.14);
  }
  .preset-btn:disabled { opacity: 0.42; cursor: default; }

  .p-top {
    display: flex;
    align-items: center;
    gap: 5px;
    width: 100%;
    min-width: 0;
  }
  .p-led {
    width: 6px;
    height: 6px;
    border-radius: 50%;
    flex: none;
    background: #334155;
    border: 1px solid rgba(0, 0, 0, 0.6);
    transition: background 0.14s, box-shadow 0.14s;
  }
  .p-led.lit {
    background: #f5b041;
    box-shadow: 0 0 7px #f5b041;
  }
  .p-name {
    font: 700 11.5px/1.15 var(--f-display);
    color: #ffffff;
    white-space: nowrap;
    overflow: hidden;
    text-overflow: ellipsis;
  }
  .p-vals {
    width: 100%;
    font: 500 9.5px/1.15 var(--f-value);
    color: #94a3b8;
    white-space: nowrap;
    overflow: hidden;
    text-overflow: ellipsis;
  }
  .preset-btn:hover:not(:disabled) .p-vals { color: #bae6fd; }
  .preset-btn.active .p-vals { color: #fde68a; }

  @media (max-height: 800px) {
    .info-card { padding: 5px 9px; gap: 4px; flex-basis: 282px; min-width: 260px; }
    .ref-tag { font-size: 8px; padding: 1.5px 4.5px; }
    .ref-name { font-size: 12.5px; }
    .char-txt { font-size: 10.5px; line-height: 1.22; }
    .presets-box { padding-top: 4px; gap: 3px; }
    .presets-head span { font-size: 9px; }
    .presets-head em { font-size: 9.5px; }
    .presets-grid { gap: 5px; }
    .preset-btn { padding: 4px 6px; gap: 1.5px; }
    .p-name { font-size: 10.5px; }
    .p-vals { font-size: 9px; }
  }
</style>
