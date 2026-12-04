<script lang="ts">
  // Full-width interactive hardware faceplate for the selected block in Realistic Pedalboard mode.
  // Renders iconic reference-inspired hardware materials, custom SVG emblems/textures (Centaur crest,
  // Tape Echo twin reels, Boss rubber treadle, Tube Screamer ribbed actuator, Mesa diamond-plate,
  // Marshall white piping & script plate, Vox diamond grille), 3D knobs/faders, and GearInfoCard.
  import Icon from './Icon.svelte';
  import GearKnob from './GearKnob.svelte';
  import CabMicStage from './CabMicStage.svelte';
  import GearInfoCard from './GearInfoCard.svelte';
  import SceneExportPopover from './SceneExportPopover.svelte';
  import { gearTheme, isEqBandParam } from '../lib/gear';
  import { getGearGuide } from '../lib/gearGuide';
  import { menuInfo } from '../lib/menus';
  import { studio } from '../lib/store.svelte';
  import { t } from '../lib/i18n.svelte';
  import type { Block, Param } from '../lib/types';

  let {
    block,
    params,
    hasMic = false,
    onmic,
  }: {
    block: Block;
    params: Param[];
    hasMic?: boolean;
    onmic: () => void;
  } = $props();

  const theme = $derived(gearTheme(block.menu, block.name));
  const menu = $derived(menuInfo(block.menu));
  const isIr = $derived(block.menu === 6);
  const knobParams = $derived(params);
  let activeMic = $state<'a' | 'b'>('a');
  const isGlobalCab = (p: Param) => /^(volume|low\s*cut|high\s*cut|a\/b\s*mix)$/i.test(p.name.trim());
  const isMicBParam = (p: Param) => /^mic\s*b\b/i.test(p.name.trim());
  const cabGlobalParams = $derived(hasMic ? params.filter(isGlobalCab) : []);
  const cabMicAParams = $derived(hasMic ? params.filter((p) => !isGlobalCab(p) && !isMicBParam(p)) : []);
  const cabMicBParams = $derived(hasMic ? params.filter(isMicBParam) : []);
  const hasMicB = $derived(cabMicBParams.length > 0);
  $effect(() => { if (!hasMicB) activeMic = 'a'; });
  const guide = $derived(!hasMic ? getGearGuide(block.menu, block.name) : null);
  const manyKnobs = $derived(!hasMic && theme.form !== 'eq' && knobParams.length > 7);
  const twoRowCols = $derived(Math.ceil(knobParams.length / 2));

  let exportSlot = $state<number | null>(null);
  let exportBtn = $state<HTMLButtonElement>();
  const exportOpen = $derived(exportSlot === block.slot);

  const showType = (m: number, type: string) =>
    !!type && type !== '-' && type !== '/' && m !== 5 && m !== 6 && type !== menuInfo(m).name;

  function horizWheel(e: WheelEvent) {
    const el = e.currentTarget as HTMLElement;
    if (Math.abs(e.deltaY) > Math.abs(e.deltaX) && el.scrollWidth > el.clientWidth) {
      e.preventDefault();
      el.scrollLeft += e.deltaY;
    }
  }
</script>

<div class="gear-deck form-{theme.form} motif-{theme.motif} face-{theme.face} grille-{theme.grille}"
     class:off={!block.on}
     style:--top={theme.bodyTop} style:--bot={theme.bodyBot} style:--edge={theme.edge}
     style:--panel={theme.panelBg} style:--ink={theme.ink} style:--ink-dim={theme.inkDim}
     style:--acc={theme.accent} style:--led={theme.led} style:--c={menu.color}>

  <div class="chassis" class:has-mic={hasMic}>
    <!-- Decorative corner hardware screws -->
    <span class="screw tl" aria-hidden="true"></span>
    <span class="screw tr" aria-hidden="true"></span>
    <span class="screw bl" aria-hidden="true"></span>
    <span class="screw br" aria-hidden="true"></span>

    <!-- LEFT: Reference-Inspired Hardware Identity + Tactile Power/Bypass Actuator -->
    <div class="identity">
      {#if theme.form === 'amp'}
        <div class="amp-id">
          <div class="mini-grille" class:diamond-plate={theme.face === 'diamond'}>
            <span class="badge-plate" class:script={theme.motif === 'marshall'} class:angled={theme.motif === 'fender'}>
              {block.name}
            </span>
            {#if guide?.ref}
              <span class="ref-plaque" title={guide.ref}>{guide.ref}</span>
            {/if}
          </div>
          {#if theme.motif === 'marshall' || theme.motif === 'vox' || theme.motif === 'orange'}
            <span class="head-piping" aria-hidden="true"></span>
          {/if}
          <div class="amp-switches">
            <button class="toggle-wrap" onclick={() => studio.toggle(block.slot)}
                    role="switch" aria-checked={block.on}
                    title={block.on ? t('grid.turn_off') : t('grid.turn_on')}>
              <span class="jewel-lg" class:lit={block.on}><i></i></span>
              <span class="toggle-bat" class:on={block.on}><i></i></span>
              <span class="sw-lbl">{block.on ? 'POWER ON' : 'STANDBY'}</span>
            </button>
          </div>
        </div>

      {:else if theme.form === 'cab'}
        <div class="cab-id">
          <div class="cab-top-row">
            <div class="cab-mini-grille layout-{theme.cabLayout}">
              {#if theme.cabLayout === '4x12' || theme.cabLayout === '4x10'}
                {#each [0, 1, 2, 3] as s (s)}<span class="cone"><i></i></span>{/each}
              {:else if theme.cabLayout === '2x12' || theme.cabLayout === '2x10'}
                {#each [0, 1] as s (s)}<span class="cone"><i></i></span>{/each}
              {:else}
                <span class="cone big"><i></i></span>
              {/if}
            </div>
            <div class="cab-meta">
              <span class="cat-tag">{isIr ? 'USER IR' : theme.cabLayout}</span>
              <h2 title={block.name}>{block.name}</h2>
              <button class="power-pill" class:on={block.on} onclick={() => studio.toggle(block.slot)}>
                <span class="led-dot" class:lit={block.on}></span>
                {block.on ? t('params.on') : t('params.off')}
              </button>
            </div>
          </div>
          {#if hasMic && hasMicB}
            <div class="mic-switch" role="tablist" aria-label="Selecionar Microfone">
              <button type="button" role="tab" aria-selected={activeMic === 'a'} class:on={activeMic === 'a'}
                      onclick={() => (activeMic = 'a')}>MIC A</button>
              <button type="button" role="tab" aria-selected={activeMic === 'b'} class="b" class:on={activeMic === 'b'}
                      onclick={() => (activeMic = 'b')}>MIC B</button>
            </div>
          {/if}
        </div>

      {:else if theme.form === 'nam'}
        <div class="nam-id">
          <div class="oled-screen">
            <div class="oled-top">
              <span class="oled-cat">NEURAL CAPTURE</span>
              <span class="led-dot" class:lit={block.on}></span>
            </div>
            <h2 class="oled-name" title={block.name}>{block.name}</h2>
            <svg viewBox="0 0 140 24" class="oled-wave" aria-hidden="true">
              <path d="M2 12 L22 12 L32 4 L44 21 L56 3 L68 19 L80 6 L92 16 L104 9 L114 13 L138 12" />
            </svg>
          </div>
          <button class="power-pill" class:on={block.on} onclick={() => studio.toggle(block.slot)}>
            <Icon name="power" size={14} stroke={2.5} />
            {block.on ? t('params.on') : t('params.off')}
          </button>
        </div>

      {:else}
        <!-- Stompbox / EQ / Wah / Loop: Motif-Specific Footswitch + Reference Emblem -->
        <div class="stomp-id">
          {#if theme.motif === 'boss'}
            <button class="boss-stomp" class:on={block.on} onclick={() => studio.toggle(block.slot)}
                    role="switch" aria-checked={block.on}
                    title={block.on ? t('grid.turn_off') : t('grid.turn_on')}>
              <span class="boss-check">
                <span class="led-ring" class:lit={block.on}></span>
                <small>CHECK</small>
              </span>
              <span class="boss-rubber">
                <span class="boss-grooves"></span>
                <span class="sw-lbl">{block.on ? 'ON' : 'BYPASS'}</span>
              </span>
            </button>
          {:else if theme.motif === 'screamer'}
            <button class="ts-stomp" class:on={block.on} onclick={() => studio.toggle(block.slot)}
                    role="switch" aria-checked={block.on}
                    title={block.on ? t('grid.turn_off') : t('grid.turn_on')}>
              <span class="led-ring" class:lit={block.on}></span>
              <span class="ts-bezel">
                <span class="ts-pad"></span>
              </span>
              <span class="sw-lbl">{block.on ? 'ON' : 'BYPASS'}</span>
            </button>
          {:else}
            <button class="stomp-switch" class:on={block.on} onclick={() => studio.toggle(block.slot)}
                    role="switch" aria-checked={block.on}
                    title={block.on ? t('grid.turn_off') : t('grid.turn_on')}>
              <span class="led-ring" class:lit={block.on}></span>
              <span class="hex-washer">
                <span class="metal-btn"><i></i></span>
              </span>
              <span class="sw-lbl">{block.on ? t('params.on') : 'BYPASS'}</span>
            </button>
          {/if}

          <div class="stomp-meta">
            <!-- Subtle Motif Emblem evoking the Reference Hardware -->
            <div class="motif-header">
              <span class="cat-tag">{menu.name}{showType(block.menu, block.type) ? ` · ${block.type}` : ''}</span>
              {#if theme.motif === 'centaur'}
                <svg viewBox="0 0 46 20" class="emblem" aria-hidden="true">
                  <path d="M6 17 L14 9 L22 11 L29 4 L37 9 M25 7 L38 4 M14 17 L18 11 L26 17" />
                </svg>
              {:else if theme.motif === 'tape'}
                <svg viewBox="0 0 46 20" class="emblem" aria-hidden="true">
                  <circle cx="13" cy="10" r="6.5" /><circle cx="13" cy="10" r="2" />
                  <circle cx="33" cy="10" r="6.5" /><circle cx="33" cy="10" r="2" />
                  <path d="M13 16.5 L33 16.5" />
                </svg>
              {:else if theme.motif === 'muff'}
                <svg viewBox="0 0 36 20" class="emblem" aria-hidden="true">
                  <path d="M6 6 H30 M13 6 V17 M23 6 V15 C23 17 26 17 28 16" />
                </svg>
              {:else if theme.motif === 'fuzzface'}
                <svg viewBox="0 0 36 20" class="emblem" aria-hidden="true">
                  <circle cx="18" cy="10" r="8" />
                  <circle cx="14.5" cy="8" r="1.3" /><circle cx="21.5" cy="8" r="1.3" />
                  <path d="M13 12.5 Q18 16 23 12.5" />
                </svg>
              {:else if theme.form === 'wah'}
                <svg viewBox="0 0 42 20" class="emblem" aria-hidden="true">
                  <path d="M4 15 L36 5 L38 9 L8 17 Z M10 16 H36" />
                </svg>
              {/if}
            </div>
            <h2 title={block.name}>{block.name}</h2>
            {#if guide?.ref}
              <span class="stomp-ref" title={guide.ref}>{guide.ref}</span>
            {/if}
          </div>
        </div>
      {/if}
    </div>

    <!-- CENTER: Authentic Faceplate with 3D Physical Knobs / EQ Faders + CabMicStage or GearInfoCard -->
    <div class="faceplate" class:has-mic={hasMic} class:has-info={!!guide && knobParams.length > 0}
         class:two-rows={manyKnobs} onwheel={horizWheel}>
      {#if hasMic}
        <div class="cab-mic-rows">
          <div class="cab-mic-row">
            <span class="mic-row-tag global">GLOBAL</span>
            {#each cabGlobalParams as p (p.k)}
              <GearKnob
                param={p}
                style={theme.knob}
                accent={theme.accent}
                ink={theme.ink}
                inkDim={theme.inkDim}
                compact={true}
                dimmed={!block.on}
                onchange={(v) => studio.setParam(p.k, v)}
                onreset={() => studio.resetParam(p.k)}
                onhold={(h) => (studio.dragging = h)}
                onscene={studio.canEditScenes ? () => studio.sceneParam(block.slot, p.k) : undefined}
              />
            {/each}
          </div>
          <div class="cab-mic-row">
            <span class="mic-row-tag" class:mic-b={activeMic === 'b'}>{activeMic === 'a' ? 'MIC A' : 'MIC B'}</span>
            {#each (activeMic === 'a' ? cabMicAParams : cabMicBParams) as p (p.k)}
              <GearKnob
                param={p}
                style={theme.knob}
                accent={theme.accent}
                ink={theme.ink}
                inkDim={theme.inkDim}
                compact={true}
                dimmed={!block.on}
                onchange={(v) => studio.setParam(p.k, v)}
                onreset={() => studio.resetParam(p.k)}
                onhold={(h) => (studio.dragging = h)}
                onscene={studio.canEditScenes ? () => studio.sceneParam(block.slot, p.k) : undefined}
              />
            {/each}
          </div>
        </div>
        <span class="mic-divider" aria-hidden="true"></span>
        <CabMicStage {params} slot={block.slot} dimmed={!block.on} />
      {:else if manyKnobs}
        <div class="knobs-two-row" style:--cols={twoRowCols}>
          {#each knobParams as p (p.k)}
            <GearKnob
              param={p}
              style={theme.knob}
              accent={theme.accent}
              ink={theme.ink}
              inkDim={theme.inkDim}
              compact={true}
              dimmed={!block.on}
              onchange={(v) => studio.setParam(p.k, v)}
              onreset={() => studio.resetParam(p.k)}
              onhold={(h) => (studio.dragging = h)}
              onscene={studio.canEditScenes ? () => studio.sceneParam(block.slot, p.k) : undefined}
            />
          {/each}
        </div>
        {#if guide && knobParams.length > 0}
          <GearInfoCard {guide} {params} dimmed={!block.on} />
        {/if}
      {:else}
        {#each knobParams as p (p.k)}
          <GearKnob
            param={p}
            style={theme.knob}
            accent={theme.accent}
            ink={theme.ink}
            inkDim={theme.inkDim}
            slider={theme.form === 'eq' && isEqBandParam(p.name)}
            dimmed={!block.on}
            onchange={(v) => studio.setParam(p.k, v)}
            onreset={() => studio.resetParam(p.k)}
            onhold={(h) => (studio.dragging = h)}
            onscene={studio.canEditScenes ? () => studio.sceneParam(block.slot, p.k) : undefined}
          />
        {:else}
          <p class="reading">{t('params.reading')}</p>
        {/each}
        {#if guide && knobParams.length > 0}
          <GearInfoCard {guide} {params} dimmed={!block.on} />
        {/if}
      {/if}
    </div>

    <!-- RIGHT: Quick Actions (Mic editor + Export to Scenes + Remove) -->
    <div class="tools">
      {#if hasMic}
        <button class="tool-btn mic" onclick={onmic} title={t('params.mic_title')}>
          <Icon name="mic" size={16} stroke={2} />
          <span>{t('params.mic')}</span>
        </button>
      {/if}
      <button class="tool-btn export" class:open={exportOpen} bind:this={exportBtn}
              onclick={() => (exportSlot = exportOpen ? null : block.slot)}
              aria-haspopup="dialog" aria-expanded={exportOpen}
              title={t('params.export_scenes_title')}>
        <Icon name="scene" size={15} stroke={2} />
        <span>{t('params.export_scenes')}</span>
      </button>
      <button class="tool-btn remove" onclick={() => studio.remove(block.slot)} title={t('params.remove_title')}>
        <Icon name="trash" size={16} stroke={2} />
        <span>{t('common.remove')}</span>
      </button>
    </div>
  </div>
</div>

{#if exportOpen && exportBtn}
  <SceneExportPopover {block} anchor={exportBtn} onclose={() => (exportSlot = null)} />
{/if}

<style>
  .gear-deck {
    flex: 1;
    min-height: 0;
    padding: 8px 16px 10px;
    background:
      radial-gradient(ellipse at 50% 0%, color-mix(in srgb, var(--c) 18%, #161b26) 0%, #0a0c10 74%);
    display: flex;
  }

  .chassis {
    position: relative;
    flex: 1;
    min-width: 0;
    display: flex;
    align-items: stretch;
    gap: 14px;
    padding: 11px 18px;
    border-radius: 15px;
    background: linear-gradient(175deg, var(--top) 0%, var(--bot) 100%);
    border: 2px solid var(--edge);
    box-shadow:
      0 14px 34px rgba(0, 0, 0, 0.82),
      0 0 26px color-mix(in srgb, var(--c) 14%, transparent),
      inset 0 1.5px 0 rgba(255, 255, 255, 0.32),
      inset 0 -3px 10px rgba(0, 0, 0, 0.52);
    overflow: hidden;
  }
  .motif-plexi-pedal .chassis {
    box-shadow:
      0 14px 34px rgba(0, 0, 0, 0.85),
      inset 0 0 0 2px rgba(212, 175, 55, 0.35),
      inset 0 1px 0 rgba(255, 235, 160, 0.45);
  }
  .gear-deck.off .chassis {
    filter: saturate(0.5) brightness(0.8);
  }

  /* Tolex & Tweed micro-textures */
  .form-amp .chassis, .form-cab .chassis {
    background-image:
      radial-gradient(rgba(255, 255, 255, 0.045) 1px, transparent 0),
      linear-gradient(175deg, var(--top) 0%, var(--bot) 100%);
    background-size: 5px 5px, 100% 100%;
  }
  .motif-tweed.form-amp .chassis, .grille-oxblood.form-cab .chassis {
    background-image:
      repeating-linear-gradient(45deg, rgba(80, 48, 12, 0.22) 0 2px, transparent 2px 5px),
      linear-gradient(175deg, var(--top) 0%, var(--bot) 100%);
    background-size: 100% 100%;
  }

  /* Corner screws */
  .screw {
    position: absolute;
    width: 10px;
    height: 10px;
    border-radius: 50%;
    background: radial-gradient(circle at 35% 30%, #e2e8f0, #475569 75%);
    border: 1px solid rgba(0, 0, 0, 0.8);
    box-shadow: inset 0 1px 1px rgba(255, 255, 255, 0.5);
    pointer-events: none;
    z-index: 2;
  }
  .screw::after {
    content: '';
    position: absolute;
    top: 50%;
    left: 1.5px;
    right: 1.5px;
    height: 1.5px;
    background: #1e293b;
    transform: translateY(-50%) rotate(-30deg);
  }
  .screw.tl { top: 6px; left: 6px; }
  .screw.tr { top: 6px; right: 6px; }
  .screw.bl { bottom: 6px; left: 6px; }
  .screw.br { bottom: 6px; right: 6px; }

  /* ---- LEFT IDENTITY BAY ---- */
  .identity {
    flex: none;
    display: flex;
    align-items: center;
    min-width: 210px;
    max-width: 248px;
    padding-right: 13px;
    border-right: 1px solid rgba(255, 255, 255, 0.14);
  }

  /* AMP Identity */
  .amp-id {
    display: flex;
    flex-direction: column;
    gap: 6px;
    width: 100%;
  }
  .head-piping {
    height: 2px;
    border-radius: 2px;
    background: linear-gradient(90deg, rgba(255,255,255,0.4), #fffdf5, rgba(255,255,255,0.4));
    box-shadow: 0 1px 2px rgba(0, 0, 0, 0.65);
  }
  .motif-vox .head-piping {
    background: linear-gradient(90deg, #a6782e, #fae098, #a6782e);
  }
  .mini-grille {
    height: 78px;
    border-radius: 7px;
    border: 2px solid rgba(255, 255, 255, 0.18);
    background-color: #161513;
    background-image:
      repeating-linear-gradient(45deg, rgba(255,255,255,0.07) 0 1px, transparent 1px 4px),
      repeating-linear-gradient(-45deg, rgba(255,255,255,0.07) 0 1px, transparent 1px 4px);
    box-shadow: inset 0 4px 12px rgba(0, 0, 0, 0.8);
    display: flex;
    flex-direction: column;
    align-items: center;
    justify-content: center;
    padding: 6px 8px;
  }
  .mini-grille.diamond-plate {
    background-color: #3a3f4a;
    background-image:
      linear-gradient(135deg, rgba(255,255,255,0.26) 24%, transparent 24%),
      linear-gradient(225deg, rgba(255,255,255,0.2) 24%, transparent 24%),
      linear-gradient(180deg, #525a69 0%, #22262e 100%);
    background-size: 10px 10px, 10px 10px, 100% 100%;
  }
  .grille-wheat .mini-grille, .grille-wheat .cab-mini-grille {
    background-color: #54462d;
    background-image:
      repeating-linear-gradient(0deg, rgba(255,235,190,0.22) 0 1px, transparent 1px 4px),
      repeating-linear-gradient(90deg, rgba(255,235,190,0.18) 0 1px, transparent 1px 4px);
  }
  .grille-salt .mini-grille, .grille-salt .cab-mini-grille {
    background-color: #292723;
    background-image:
      repeating-linear-gradient(45deg, rgba(235,230,220,0.18) 0 1px, transparent 1px 4px),
      repeating-linear-gradient(-45deg, rgba(20,18,16,0.38) 0 1px, transparent 1px 4px);
  }
  .grille-vox .mini-grille, .grille-vox .cab-mini-grille {
    background-color: #3f231b;
    background-image:
      repeating-linear-gradient(60deg, rgba(235,186,104,0.32) 0 1.2px, transparent 1.2px 8px),
      repeating-linear-gradient(-60deg, rgba(235,186,104,0.32) 0 1.2px, transparent 1.2px 8px);
  }
  .grille-silver .mini-grille, .grille-silver .cab-mini-grille {
    background-color: #424a56;
    background-image:
      repeating-linear-gradient(0deg, rgba(224,242,254,0.24) 0 1px, transparent 1px 4px),
      repeating-linear-gradient(90deg, rgba(255,255,255,0.18) 0 1px, transparent 1px 4px);
  }
  .grille-oxblood .mini-grille, .grille-oxblood .cab-mini-grille {
    background-color: #52201a;
    background-image:
      repeating-linear-gradient(0deg, rgba(245,196,120,0.22) 0 1px, transparent 1px 5px),
      repeating-linear-gradient(90deg, rgba(0,0,0,0.26) 0 1px, transparent 1px 4px);
  }

  .badge-plate {
    font: 700 17px/1.1 var(--f-display);
    letter-spacing: 0.05em;
    text-transform: uppercase;
    color: #fff8e7;
    padding: 4px 12px;
    border-radius: 4px;
    background: linear-gradient(180deg, rgba(16, 15, 14, 0.9), rgba(6, 6, 6, 0.95));
    border: 1px solid rgba(255, 255, 255, 0.3);
    box-shadow: 0 3px 9px rgba(0, 0, 0, 0.75);
    max-width: 96%;
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
  }
  .badge-plate.script {
    font: italic 800 19px/1.05 Georgia, serif;
    text-transform: none;
    letter-spacing: 0.02em;
    color: #fff6d6;
    border-color: rgba(245, 213, 127, 0.5);
  }
  .badge-plate.angled {
    transform: rotate(-2deg);
  }

  .ref-plaque {
    margin-top: 4px;
    padding: 2px 7px;
    border-radius: 4px;
    background: rgba(0, 0, 0, 0.72);
    border: 1px solid rgba(255, 255, 255, 0.18);
    color: var(--acc);
    font: 600 9.5px/1.15 var(--f-body);
    max-width: 94%;
    white-space: nowrap;
    overflow: hidden;
    text-overflow: ellipsis;
  }

  .amp-switches { display: flex; justify-content: center; }
  .toggle-wrap {
    display: inline-flex;
    align-items: center;
    gap: 9px;
    padding: 4px 12px;
    border-radius: 8px;
    background: rgba(0, 0, 0, 0.42);
    border: 1px solid rgba(255, 255, 255, 0.16);
    transition: background 0.15s, border-color 0.15s;
  }
  .toggle-wrap:hover {
    background: rgba(0, 0, 0, 0.62);
    border-color: var(--acc);
  }
  .jewel-lg {
    position: relative;
    width: 17px;
    height: 17px;
    border-radius: 50%;
    background: radial-gradient(circle at 35% 30%, #6b2424, #240808 78%);
    border: 2px solid #94a3b8;
    display: grid;
    place-items: center;
  }
  .jewel-lg i {
    width: 6px;
    height: 6px;
    border-radius: 50%;
    background: rgba(255, 255, 255, 0.25);
  }
  .jewel-lg.lit {
    background: radial-gradient(circle at 35% 30%, #ffffff, var(--led) 48%, #7a0d08 100%);
    box-shadow: 0 0 16px var(--led), 0 0 5px var(--led);
  }
  .jewel-lg.lit i { background: #ffffff; }

  .toggle-bat {
    position: relative;
    width: 16px;
    height: 24px;
    border-radius: 5px;
    background: #121418;
    border: 1px solid #94a3b8;
    display: grid;
    place-items: center;
  }
  .toggle-bat i {
    width: 8px;
    height: 11px;
    border-radius: 3px;
    background: linear-gradient(180deg, #ffffff, #94a3b8);
    transform: translateY(4px);
    transition: transform 0.14s var(--ease-out);
  }
  .toggle-bat.on i { transform: translateY(-4px); }
  .sw-lbl {
    font: 700 10.5px/1 var(--f-value);
    letter-spacing: 0.08em;
    color: #f8fafc;
  }

  /* CAB Identity */
  .chassis.has-mic .identity { width: 168px; padding-right: 10px; }
  .cab-id { display: flex; flex-direction: column; gap: 8px; width: 100%; }
  .cab-top-row { display: flex; align-items: center; gap: 9px; width: 100%; }
  .cab-mini-grille {
    width: 54px;
    height: 54px;
    flex: none;
    border-radius: 7px;
    border: 2px solid rgba(255, 255, 255, 0.24);
    background-color: #181715;
    display: grid;
    place-items: center;
    padding: 4px;
    gap: 3px;
  }
  .cab-mini-grille.layout-4x12, .cab-mini-grille.layout-4x10 { grid-template-columns: 1fr 1fr; grid-template-rows: 1fr 1fr; }
  .cab-mini-grille.layout-2x12, .cab-mini-grille.layout-2x10 { grid-template-columns: 1fr 1fr; }
  .cone {
    width: 19px;
    height: 19px;
    border-radius: 50%;
    background: radial-gradient(circle, #0d0d0d 0 24%, #2f2d2a 30% 60%, #121110 68% 100%);
    border: 1px solid rgba(255, 255, 255, 0.12);
    display: grid;
    place-items: center;
  }
  .cone i { width: 6px; height: 6px; border-radius: 50%; background: radial-gradient(circle at 35% 35%, #666, #1a1a1a); }
  .cone.big { width: 38px; height: 38px; }
  .cone.big i { width: 12px; height: 12px; }
  .cab-meta { display: flex; flex-direction: column; gap: 3px; min-width: 0; flex: 1; }
  .cab-meta h2 { font-size: 16px; }
  .mic-switch {
    display: grid;
    grid-template-columns: 1fr 1fr;
    gap: 5px;
    padding: 3px;
    border-radius: 7px;
    background: rgba(6, 9, 14, 0.65);
    border: 1px solid rgba(255, 255, 255, 0.14);
  }
  .mic-switch button {
    height: 26px;
    border-radius: 5px;
    font: 700 11px/1 var(--f-display);
    letter-spacing: 0.08em;
    color: var(--ink-dim);
    background: transparent;
    border: 1px solid transparent;
    transition: all 0.12s;
  }
  .mic-switch button:hover { color: #fff; }
  .mic-switch button.on {
    background: rgba(56, 189, 248, 0.22);
    border-color: rgba(56, 189, 248, 0.65);
    color: #7dd3fc;
  }
  .mic-switch button.b.on {
    background: rgba(245, 176, 65, 0.22);
    border-color: rgba(245, 176, 65, 0.65);
    color: #fcd34d;
  }

  /* NAM OLED Identity */
  .nam-id { display: flex; flex-direction: column; gap: 7px; width: 100%; }
  .oled-screen {
    padding: 8px 10px 6px;
    border-radius: 7px;
    background: #080807;
    border: 1px solid #594122;
    box-shadow: inset 0 0 18px rgba(242, 175, 72, 0.16);
    display: flex;
    flex-direction: column;
    gap: 3px;
  }
  .oled-top { display: flex; align-items: center; justify-content: space-between; }
  .oled-cat { font: 600 9.5px/1 var(--f-value); letter-spacing: 0.1em; color: var(--acc); }
  .oled-name {
    margin: 0;
    font: 700 17px/1.1 var(--f-display);
    color: #fff2d6;
    white-space: nowrap;
    overflow: hidden;
    text-overflow: ellipsis;
  }
  .oled-wave {
    width: 100%;
    height: 20px;
    fill: none;
    stroke: var(--acc);
    stroke-width: 1.8;
    stroke-linecap: round;
    stroke-linejoin: round;
    filter: drop-shadow(0 0 4px var(--acc));
  }

  /* ---- STOMPBOX ACTUATORS (Boss / Tube Screamer / 3PDT Hex) ---- */
  .stomp-id {
    display: flex;
    align-items: center;
    gap: 12px;
    width: 100%;
  }

  /* Boss Ribbed Rubber Treadle */
  .boss-stomp {
    flex: none;
    width: 68px;
    height: 114px;
    border-radius: 9px;
    background: rgba(0, 0, 0, 0.32);
    border: 1.5px solid rgba(255, 255, 255, 0.22);
    padding: 6px 5px 5px;
    display: flex;
    flex-direction: column;
    align-items: center;
    justify-content: space-between;
    gap: 5px;
    transition: transform 0.08s, border-color 0.14s;
  }
  .boss-stomp:hover { border-color: rgba(255, 255, 255, 0.6); }
  .boss-stomp:active { transform: scale(0.96); }
  .boss-check {
    display: flex;
    flex-direction: column;
    align-items: center;
    gap: 2px;
  }
  .boss-check small {
    font: 700 7.5px/1 var(--f-display);
    letter-spacing: 0.12em;
    color: rgba(255, 255, 255, 0.78);
  }
  .boss-rubber {
    width: 100%;
    flex: 1;
    border-radius: 6px;
    background: linear-gradient(180deg, #272a30 0%, #121418 100%);
    border: 1.5px solid #474c59;
    box-shadow: 0 3px 6px rgba(0, 0, 0, 0.65), inset 0 1px 0 rgba(255, 255, 255, 0.12);
    padding: 5px 4px;
    display: flex;
    flex-direction: column;
    align-items: center;
    justify-content: space-between;
  }
  .boss-grooves {
    width: 100%;
    flex: 1;
    border-radius: 3px;
    background: repeating-linear-gradient(180deg, #1d2026 0 3px, #0c0e11 3px 6px);
    margin-bottom: 4px;
  }

  /* Tube Screamer Square Actuator */
  .ts-stomp {
    flex: none;
    width: 68px;
    height: 114px;
    border-radius: 9px;
    background: rgba(0, 0, 0, 0.28);
    border: 1.5px solid rgba(255, 255, 255, 0.24);
    padding: 8px 6px 6px;
    display: flex;
    flex-direction: column;
    align-items: center;
    justify-content: space-between;
    transition: transform 0.08s, border-color 0.14s;
  }
  .ts-stomp:hover { border-color: rgba(255, 255, 255, 0.62); }
  .ts-stomp:active { transform: scale(0.96); }
  .ts-bezel {
    width: 50px;
    height: 54px;
    border-radius: 5px;
    background: linear-gradient(180deg, #e2e8f0, #64748b);
    padding: 3px;
    box-shadow: 0 4px 8px rgba(0, 0, 0, 0.65);
  }
  .ts-pad {
    display: block;
    width: 100%;
    height: 100%;
    border-radius: 3px;
    background: repeating-linear-gradient(180deg, #24272d 0 3px, #121417 3px 6px);
  }

  /* Classic 3PDT Metal Footswitch + Hex Washer */
  .stomp-switch {
    flex: none;
    width: 68px;
    height: 114px;
    border-radius: 10px;
    background: linear-gradient(180deg, rgba(0, 0, 0, 0.34), rgba(0, 0, 0, 0.65));
    border: 1.5px solid rgba(255, 255, 255, 0.22);
    display: flex;
    flex-direction: column;
    align-items: center;
    justify-content: space-between;
    padding: 9px 4px 8px;
    transition: border-color 0.15s, transform 0.08s;
  }
  .stomp-switch:hover { border-color: rgba(255, 255, 255, 0.6); }
  .stomp-switch:active { transform: scale(0.96); }

  .led-ring {
    width: 12px;
    height: 12px;
    border-radius: 50%;
    background: #2b1616;
    border: 2px solid #94a3b8;
  }
  .led-ring.lit {
    background: radial-gradient(circle at 35% 35%, #ffffff, var(--led) 55%);
    box-shadow: 0 0 13px var(--led), 0 0 4px #fff;
  }
  .hex-washer {
    width: 40px;
    height: 40px;
    border-radius: 50%;
    background: conic-gradient(from 30deg, #94a3b8, #f1f5f9, #64748b, #e2e8f0, #94a3b8);
    border: 1px solid #1e293b;
    display: grid;
    place-items: center;
    box-shadow: 0 4px 9px rgba(0, 0, 0, 0.7);
  }
  .metal-btn {
    width: 30px;
    height: 30px;
    border-radius: 50%;
    background: radial-gradient(circle at 35% 30%, #cbd5e1, #475569 72%);
    border: 1.5px solid #1e293b;
    display: grid;
    place-items: center;
  }
  .metal-btn i {
    width: 18px;
    height: 18px;
    border-radius: 50%;
    background: radial-gradient(circle at 30% 25%, #ffffff, #cbd5e1 58%, #64748b 100%);
    box-shadow: inset 0 -1px 2px rgba(0, 0, 0, 0.45);
  }

  .stomp-meta {
    flex: 1;
    display: flex;
    flex-direction: column;
    gap: 3px;
    min-width: 0;
  }
  .motif-header {
    display: flex;
    align-items: center;
    justify-content: space-between;
    gap: 6px;
  }
  .emblem {
    width: 36px;
    height: 16px;
    flex: none;
    fill: none;
    stroke: var(--ink);
    stroke-width: 1.4;
    stroke-linecap: round;
    stroke-linejoin: round;
    opacity: 0.78;
  }
  .cat-tag {
    font: 700 10px/1.15 var(--f-display);
    letter-spacing: 0.09em;
    text-transform: uppercase;
    color: var(--ink-dim);
    white-space: nowrap;
    overflow: hidden;
    text-overflow: ellipsis;
  }
  h2 {
    margin: 0;
    font: 700 20px/1.08 var(--f-display);
    color: var(--ink);
    overflow: hidden;
    display: -webkit-box;
    -webkit-line-clamp: 2;
    line-clamp: 2;
    -webkit-box-orient: vertical;
  }
  .stomp-ref {
    display: inline-block;
    margin-top: 3px;
    padding: 2px 6px;
    border-radius: 4px;
    background: rgba(0, 0, 0, 0.52);
    border: 1px solid rgba(255, 255, 255, 0.16);
    color: #f8fafc;
    font: 600 10px/1.15 var(--f-body);
    max-width: 100%;
    white-space: nowrap;
    overflow: hidden;
    text-overflow: ellipsis;
  }

  .power-pill {
    display: inline-flex;
    align-items: center;
    justify-content: center;
    gap: 7px;
    height: 28px;
    padding: 0 10px;
    border-radius: 6px;
    background: rgba(0, 0, 0, 0.48);
    border: 1px solid rgba(255, 255, 255, 0.2);
    color: #e2e8f0;
    font: 600 12.5px/1 var(--f-display);
  }
  .power-pill.on { border-color: var(--acc); color: #fff; }
  .power-pill:hover { background: rgba(0, 0, 0, 0.7); }
  .led-dot { width: 8px; height: 8px; border-radius: 50%; background: #3a2323; }
  .led-dot.lit { background: var(--led); box-shadow: 0 0 8px var(--led); }

  /* ---- CENTER CONTROL FACEPLATE ---- */
  .faceplate {
    flex: 1;
    min-width: 0;
    display: flex;
    align-items: center;
    gap: 6px;
    padding: 8px 14px;
    border-radius: 10px;
    background: var(--panel);
    border: 1px solid rgba(0, 0, 0, 0.42);
    box-shadow:
      inset 0 2px 8px rgba(0, 0, 0, 0.28),
      inset 0 1px 0 rgba(255, 255, 255, 0.22);
    overflow-x: auto;
    overflow-y: hidden;
  }
  .face-gold .faceplate, .face-silver .faceplate, .face-tweed .faceplate {
    background-image:
      repeating-linear-gradient(90deg, rgba(255,255,255,0.05) 0 2px, transparent 2px 5px),
      var(--panel);
  }
  .face-diamond .faceplate {
    background-image:
      linear-gradient(135deg, rgba(255,255,255,0.09) 25%, transparent 25%),
      linear-gradient(225deg, rgba(255,255,255,0.06) 25%, transparent 25%),
      var(--panel);
    background-size: 12px 12px, 12px 12px, 100% 100%;
  }
  .motif-muff .faceplate {
    box-shadow: inset 0 0 0 2px var(--acc), inset 0 2px 8px rgba(0, 0, 0, 0.22);
  }
  .motif-plexi-pedal .faceplate {
    box-shadow: inset 0 0 0 1.5px rgba(212, 175, 55, 0.55), inset 0 2px 10px rgba(0, 0, 0, 0.5);
  }

  .faceplate.has-mic {
    align-items: stretch;
    gap: 8px;
    padding: 4px 8px;
    overflow-x: auto;
    overflow-y: hidden;
  }
  .cab-mic-rows {
    flex: 1;
    min-width: 0;
    display: flex;
    flex-direction: column;
    justify-content: center;
    gap: 4px;
  }
  .cab-mic-row {
    display: flex;
    align-items: center;
    gap: 2px;
  }
  .mic-row-tag {
    flex: none;
    width: 48px;
    padding: 4px 4px;
    border-radius: 4px;
    background: rgba(56, 189, 248, 0.16);
    border: 1px solid rgba(56, 189, 248, 0.42);
    color: #7dd3fc;
    font: 700 9.5px/1 var(--f-display);
    letter-spacing: 0.08em;
    text-align: center;
    margin-right: 4px;
  }
  .mic-row-tag.global {
    background: rgba(148, 163, 184, 0.16);
    border-color: rgba(148, 163, 184, 0.42);
    color: #e2e8f0;
  }
  .mic-row-tag.mic-b {
    background: rgba(245, 176, 65, 0.16);
    border-color: rgba(245, 176, 65, 0.45);
    color: #fcd34d;
  }
  .faceplate.has-info {
    align-items: stretch;
    gap: 10px;
    padding: 6px 12px;
  }
  .faceplate.has-info > :global(.gknob) { align-self: center; }
  .faceplate.two-rows { padding: 5px 12px; gap: 12px; }
  .knobs-two-row {
    flex: none;
    display: grid;
    grid-template-columns: repeat(var(--cols, 6), auto);
    align-content: center;
    align-items: center;
    gap: 6px 4px;
  }
  .base-knobs { flex: none; display: flex; align-items: center; gap: 2px; }
  .faceplate.has-mic :global(.gknob) { width: 76px; }
  .mic-divider {
    flex: none;
    width: 1px;
    margin: 5px 0;
    background: linear-gradient(180deg, transparent, rgba(255, 255, 255, 0.18), transparent);
  }
  .reading { margin: auto; font-size: 13px; color: var(--ink-dim); }

  /* ---- RIGHT ACTION BUTTONS ---- */
  .tools {
    flex: none;
    display: flex;
    flex-direction: column;
    justify-content: center;
    gap: 8px;
    padding-left: 10px;
    border-left: 1px solid rgba(255, 255, 255, 0.14);
  }
  .tool-btn {
    display: inline-flex;
    align-items: center;
    justify-content: center;
    gap: 7px;
    height: 36px;
    padding: 0 12px;
    border-radius: 7px;
    background: rgba(8, 10, 14, 0.62);
    border: 1px solid rgba(255, 255, 255, 0.2);
    color: #f1f5f9;
    font: 600 13.5px/1 var(--f-display);
    white-space: nowrap;
    transition: background 0.14s, border-color 0.14s, color 0.14s;
  }
  .tool-btn:hover, .tool-btn.open {
    background: rgba(12, 15, 22, 0.9);
    border-color: var(--acc);
  }
  .tool-btn.export.open { color: var(--accent); border-color: var(--accent); }
  .tool-btn.remove:hover { border-color: var(--error); color: #fca5a5; }

  @media (max-width: 1420px), (max-height: 800px) {
    .chassis.has-mic { padding: 8px 12px; gap: 8px; }
    .chassis.has-mic .identity { min-width: 156px; max-width: 182px; padding-right: 8px; }
    .chassis.has-mic .cab-mini-grille { width: 56px; height: 56px; }
    .chassis.has-mic .cone { width: 19px; height: 19px; }
    .chassis.has-mic .cone.big { width: 38px; height: 38px; }
    .faceplate.has-mic { gap: 6px; padding: 4px 7px; }
    .faceplate.has-mic :global(.gknob) { width: 68px; }
  }
  @media (max-height: 800px) {
    .gear-deck { padding: 5px 10px 7px; }
    .chassis { padding: 8px 14px; gap: 10px; }
    .identity { min-width: 180px; max-width: 214px; padding-right: 10px; }
    .mini-grille { height: 60px; }
    .badge-plate { font-size: 15px; padding: 3px 9px; }
    .stomp-switch, .boss-stomp, .ts-stomp { width: 58px; height: 96px; padding: 6px 4px 5px; }
    .hex-washer { width: 32px; height: 32px; }
    .metal-btn { width: 24px; height: 24px; }
    .metal-btn i { width: 14px; height: 14px; }
    .ts-bezel { width: 42px; height: 44px; }
    .cab-mini-grille { width: 64px; height: 64px; }
    .cone { width: 22px; height: 22px; }
    .cone.big { width: 42px; height: 42px; }
    .faceplate { padding: 5px 10px; gap: 4px; }
    .faceplate.two-rows { padding: 4px 10px; gap: 8px; }
    .knobs-two-row { gap: 4px 2px; }
    .tool-btn { height: 30px; padding: 0 9px; font-size: 12.5px; gap: 5px; }
  }
</style>
