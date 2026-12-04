<script lang="ts">
  import Icon from './Icon.svelte';
  import Knob from './Knob.svelte';
  import GearFaceplate from './GearFaceplate.svelte';
  import SceneExportPopover from './SceneExportPopover.svelte';
  import MicEditor from './MicEditor.svelte';
  import { menuInfo } from '../lib/menus';
  import { studio, decodeDualMix, type DualInput } from '../lib/store.svelte';
  import { t, type MsgKey } from '../lib/i18n.svelte';
  import type { Param } from '../lib/types';

  const blk = $derived(studio.selectedBlock);
  const m = $derived(blk ? menuInfo(blk.menu) : null);
  const joint = $derived(studio.selection?.kind === 'joint' ? studio.selection.which : null);
  /** a Cab / IR block of waveod's engine: its knobs 8..11 are the virtual mic (src/engine/cabmic.h) */
  const hasMic = $derived(studio.params.some((p) => p.knob === 8 && /mic/i.test(p.name)));
  let activeMic = $state<'a' | 'b'>('a');
  const isGlobalCab = (p: Param) => /^(volume|low\s*cut|high\s*cut|a\/b\s*mix)$/i.test(p.name.trim());
  const isMicBParam = (p: Param) => /^mic\s*b\b/i.test(p.name.trim());
  const cabGlobalParams = $derived(hasMic ? studio.params.filter(isGlobalCab) : []);
  const cabMicAParams = $derived(hasMic ? studio.params.filter((p) => !isGlobalCab(p) && !isMicBParam(p)) : []);
  const cabMicBParams = $derived(hasMic ? studio.params.filter(isMicBParam) : []);
  const hasMicB = $derived(cabMicBParams.length > 0);
  $effect(() => { if (!hasMicB) activeMic = 'a'; });
  const manyKnobs = $derived(
    !!(blk && m) && (hasMic || (studio.visualMode === 'realistic' && blk.menu !== 7 && studio.params.length > 7)),
  );
  let micOpen = $state(false);
  let exportSlot = $state<number | null>(null);
  let exportBtn = $state<HTMLButtonElement>();
  const exportOpen = $derived(blk !== null && exportSlot === blk.slot);
  $effect(() => { if (!hasMic) micOpen = false; });

  // the routing joints (src/fw/preset_format.h enum route_joint): 0..100 each
  const JOINTS: Record<'split' | 'merge', [number, MsgKey][]> = {
    split: [[0, 'params.balance'], [1, 'params.level_a'], [2, 'params.level_b']],
    merge: [[3, 'params.mix'], [4, 'params.pan_a'], [5, 'params.pan_b']],
  };

  /** the browser's group next to the menu, when it says more than the menu (not "-", not "Gabinetes") */
  const showType = (menu: number, type: string) =>
    !!type && type !== '-' && type !== '/' && menu !== 5 && menu !== 6 && type !== menuInfo(menu).name;

  const isDualOut = $derived(joint === 'out_a' || joint === 'out_b');
  const isDualIn = $derived(joint === 'in_a' || joint === 'in_b');
  const DUAL_INPUTS: { id: DualInput; label: string; sub: string }[] = [
    { id: 0, label: 'IN', sub: 'Guitarra / Mic' },
    { id: 1, label: 'FX Return', sub: 'Jack Return P10' },
    { id: 2, label: 'AUX IN', sub: 'Jack P2 Estéreo' },
  ];
  const dualState = $derived.by(() => {
    const j = studio.rig?.route.joints ?? [50, 100, 100, 0, 0, 100];
    const legacy = j[3] === 50 && j[4] === 50 && j[5] === 50;
    const dec = decodeDualMix(j[3] ?? 0);
    return {
      volA: j[1] ?? 100,
      volB: j[2] ?? 100,
      panA: legacy ? 0 : (j[4] ?? 0),
      panB: legacy ? 100 : (j[5] ?? 100),
      swapped: dec.swapped,
      inA: dec.inA,
      inB: dec.inB,
    };
  });

  function panText(v: number) {
    return v === 50 ? 'C' : v < 50 ? `L${(50 - v) * 2}` : `R${(v - 50) * 2}`;
  }

  function dualParam(k: number, name: string, value: number, def: number, pan = false): Param {
    return {
      k, knob: k, synced: false, scene: false, min: 0, max: 100, step: 1, default: def,
      value, name, text: pan ? panText(value) : `${value}%`, options: [],
    };
  }

  function jointParam(k: number, name: string): Param {
    const v = studio.rig?.route.joints[k] ?? 50;
    const pan = k >= 4;
    const text = pan ? panText(v) : k === 0 ? `${100 - v} / ${v}` : `${v}%`;
    return { k, knob: k, synced: false, scene: false, min: 0, max: 100, step: 1, default: k === 1 || k === 2 ? 100 : 50,
             value: v, name, text, options: [] };
  }
</script>

<section class="panel" class:compact={!(blk && m) && !joint}
         class:realistic={!!(blk && m) && studio.visualMode === 'realistic'}
         class:tall={manyKnobs}
         class:dual-out={isDualOut || isDualIn}
         style:--c={m?.color ?? 'var(--accent)'}>
  {#if blk && m}
    {#if studio.visualMode === 'realistic'}
      <GearFaceplate block={blk} params={studio.params} {hasMic} onmic={() => (micOpen = true)} />
    {:else}
      <header>
        <span class="badge" class:off={!blk.on}><Icon name={m.icon} size={22} stroke={2} /></span>
        <div class="what">
          <span class="menu">{m.name}{showType(blk.menu, blk.type) ? ` · ${blk.type}` : ''}</span>
          <h2>{blk.name}</h2>
        </div>
        {#if !studio.browserOpen}
          <button class="ghost" onclick={() => { studio.browseMenu = blk.menu; studio.browserOpen = true; void studio.ensureCatalog(blk.menu); }}
                  title="Abrir Biblioteca Horizontal">
            <Icon name="sliders" size={15} stroke={2.1} /> Biblioteca
          </button>
        {/if}
        {#if hasMic}
          <button class="ghost mic" onclick={() => (micOpen = true)} title={t('params.mic_title')}>
            <Icon name="mic" size={17} stroke={2} /> {t('params.mic')}
          </button>
        {/if}
        <button class="ghost" class:open={exportOpen} bind:this={exportBtn}
                onclick={() => (exportSlot = exportOpen ? null : blk.slot)}
                aria-haspopup="dialog" aria-expanded={exportOpen}
                title={t('params.export_scenes_title')}>
          <Icon name="scene" size={16} stroke={2} /> {t('params.export_scenes')}
        </button>
        <button class="switch" class:on={blk.on} role="switch" aria-checked={blk.on} onclick={() => studio.toggle(blk.slot)}>
          <Icon name="power" size={16} stroke={2.6} /> {blk.on ? t('params.on') : t('params.off')}
        </button>
        <button class="ghost" onclick={() => studio.remove(blk.slot)} title={t('params.remove_title')}>
          <Icon name="trash" size={17} stroke={2} /> {t('common.remove')}
        </button>
      </header>
      {#if hasMic}
        <div class="knobs-mic-rows" class:dimmed={!blk.on}>
          <div class="knobs-mic-row">
            <span class="mic-row-lbl global">GLOBAL</span>
            {#each cabGlobalParams as p (p.k)}
              <Knob param={p} color={blk.on ? m.color : 'var(--dim)'}
                    onchange={(v) => studio.setParam(p.k, v)} onreset={() => studio.resetParam(p.k)}
                    onhold={(h) => (studio.dragging = h)}
                    onscene={studio.canEditScenes ? () => studio.sceneParam(blk.slot, p.k) : undefined} />
            {/each}
            {#if hasMicB}
              <div class="classic-mic-tabs" role="tablist">
                <button type="button" role="tab" aria-selected={activeMic === 'a'} class:on={activeMic === 'a'}
                        onclick={() => (activeMic = 'a')}>MIC A</button>
                <button type="button" role="tab" aria-selected={activeMic === 'b'} class="b" class:on={activeMic === 'b'}
                        onclick={() => (activeMic = 'b')}>MIC B</button>
              </div>
            {/if}
          </div>
          <div class="knobs-mic-row">
            <span class="mic-row-lbl" class:mic-b={activeMic === 'b'}>{activeMic === 'a' ? 'MIC A' : 'MIC B'}</span>
            {#each (activeMic === 'a' ? cabMicAParams : cabMicBParams) as p (p.k)}
              <Knob param={p} color={blk.on ? m.color : 'var(--dim)'}
                    onchange={(v) => studio.setParam(p.k, v)} onreset={() => studio.resetParam(p.k)}
                    onhold={(h) => (studio.dragging = h)}
                    onscene={studio.canEditScenes ? () => studio.sceneParam(blk.slot, p.k) : undefined} />
            {/each}
          </div>
        </div>
      {:else}
        <div class="knobs" class:dimmed={!blk.on}>
          {#each studio.params as p (p.k)}
            <Knob param={p} color={blk.on ? m.color : 'var(--dim)'}
                  onchange={(v) => studio.setParam(p.k, v)} onreset={() => studio.resetParam(p.k)}
                  onhold={(h) => (studio.dragging = h)}
                  onscene={studio.canEditScenes ? () => studio.sceneParam(blk.slot, p.k) : undefined} />
          {:else}
            <p class="note">{t('params.reading')}</p>
          {/each}
        </div>
      {/if}
    {/if}
  {:else if isDualIn}
    <header>
      <span class="badge dual-badge">IN</span>
      <div class="what">
        <span class="menu">{t('preset.routing')} · DUAL L/R</span>
        <h2>Entradas Independentes A / B</h2>
      </div>
      <span class="in-status">
        {#if dualState.inA === 1 || dualState.inB === 1}
          FX Return usado como entrada neste preset (FX Send continua livre)
        {:else if dualState.inA === 2 || dualState.inB === 2}
          AUX IN roteado para a cadeia (sem som seco direto na saída) · FX Loop livre
        {:else}
          Entrada IN compartilhada nos dois caminhos · FX Loop, Send e Return 100% livres
        {/if}
      </span>
      <button type="button" class="ghost" title="Voltar ao padrão (IN nos dois caminhos)"
              onclick={() => void studio.resetDualInputs()}>
        <Icon name="loop" size={15} stroke={2} /> Padrão (IN + IN)
      </button>
    </header>
    <div class="dual-body dual-in-body">
      <div class="dual-strip dual-in-strip" class:focus={joint === 'in_a'}>
        <div class="strip-meta">
          <span class="strip-tag">CAMINHO A</span>
          <strong class="strip-out">{DUAL_INPUTS[dualState.inA].label}</strong>
          <span class="strip-hint">{DUAL_INPUTS[dualState.inA].sub}</span>
        </div>
        <div class="in-choices" role="radiogroup" aria-label="Entrada do Caminho A">
          {#each DUAL_INPUTS as opt (opt.id)}
            <button type="button" class="in-opt" class:on={dualState.inA === opt.id}
                    role="radio" aria-checked={dualState.inA === opt.id}
                    onclick={() => void studio.setDualInput('a', opt.id)}>
              <strong>{opt.label}</strong>
              <span>{opt.sub}</span>
            </button>
          {/each}
        </div>
      </div>

      <div class="dual-strip dual-in-strip" class:focus={joint === 'in_b'}>
        <div class="strip-meta">
          <span class="strip-tag">CAMINHO B</span>
          <strong class="strip-out">{DUAL_INPUTS[dualState.inB].label}</strong>
          <span class="strip-hint">{DUAL_INPUTS[dualState.inB].sub}</span>
        </div>
        <div class="in-choices" role="radiogroup" aria-label="Entrada do Caminho B">
          {#each DUAL_INPUTS as opt (opt.id)}
            <button type="button" class="in-opt" class:on={dualState.inB === opt.id}
                    role="radio" aria-checked={dualState.inB === opt.id}
                    onclick={() => void studio.setDualInput('b', opt.id)}>
              <strong>{opt.label}</strong>
              <span>{opt.sub}</span>
            </button>
          {/each}
        </div>
      </div>
    </div>
  {:else if isDualOut}
    <header>
      <span class="badge dual-badge">L/R</span>
      <div class="what">
        <span class="menu">{t('preset.routing')} · DUAL L/R</span>
        <h2>Saídas Independentes A / B</h2>
      </div>
      <button type="button" class="switch dual-inv" class:on={dualState.swapped}
              aria-pressed={dualState.swapped}
              title="Inverter saída física Esquerda (L) com Direita (R)"
              onclick={() => void studio.toggleDualInvert()}>
        ⇄ {dualState.swapped ? 'Saída Invertida (R / L)' : 'Inverter L ↔ R'}
      </button>
      <button type="button" class="ghost" title="Voltar ao padrão (A em L 100%, B em R 100%, normal)"
              onclick={() => void studio.resetDualOutputs()}>
        <Icon name="loop" size={15} stroke={2} /> Padrão
      </button>
    </header>
    <div class="dual-body">
      <div class="dual-strip" class:focus={joint === 'out_a'}>
        <div class="strip-meta">
          <span class="strip-tag">CAMINHO A</span>
          <strong class="strip-out">
            {dualState.swapped ? panText(100 - dualState.panA) : panText(dualState.panA)}
          </strong>
          <div class="pan-chips" role="group" aria-label="Pan rápido Caminho A">
            <button type="button" class:on={dualState.panA <= 2} onclick={() => void studio.setDualPan('a', 0)}>L</button>
            <button type="button" class:on={dualState.panA === 50} onclick={() => void studio.setDualPan('a', 50)}>C</button>
            <button type="button" class:on={dualState.panA >= 98} onclick={() => void studio.setDualPan('a', 100)}>R</button>
          </div>
        </div>
        <Knob param={dualParam(1, 'Volume A', dualState.volA, 100, false)} color="var(--accent)"
              onchange={(v) => studio.joint(1, v)} onreset={() => studio.joint(1, 100)}
              onhold={(h) => (studio.dragging = h)} />
        <Knob param={dualParam(4, 'Pan A', dualState.panA, 0, true)} color="var(--accent)"
              onchange={(v) => void studio.setDualPan('a', v)} onreset={() => void studio.setDualPan('a', 0)}
              onhold={(h) => (studio.dragging = h)} />
      </div>

      <div class="dual-strip" class:focus={joint === 'out_b'}>
        <div class="strip-meta">
          <span class="strip-tag">CAMINHO B</span>
          <strong class="strip-out">
            {dualState.swapped ? panText(100 - dualState.panB) : panText(dualState.panB)}
          </strong>
          <div class="pan-chips" role="group" aria-label="Pan rápido Caminho B">
            <button type="button" class:on={dualState.panB <= 2} onclick={() => void studio.setDualPan('b', 0)}>L</button>
            <button type="button" class:on={dualState.panB === 50} onclick={() => void studio.setDualPan('b', 50)}>C</button>
            <button type="button" class:on={dualState.panB >= 98} onclick={() => void studio.setDualPan('b', 100)}>R</button>
          </div>
        </div>
        <Knob param={dualParam(2, 'Volume B', dualState.volB, 100, false)} color="var(--accent)"
              onchange={(v) => studio.joint(2, v)} onreset={() => studio.joint(2, 100)}
              onhold={(h) => (studio.dragging = h)} />
        <Knob param={dualParam(5, 'Pan B', dualState.panB, 100, true)} color="var(--accent)"
              onchange={(v) => void studio.setDualPan('b', v)} onreset={() => void studio.setDualPan('b', 100)}
              onhold={(h) => (studio.dragging = h)} />
      </div>
    </div>
  {:else if joint === 'split' || joint === 'merge'}
    <header>
      <span class="badge joint"></span>
      <div class="what">
        <span class="menu">{t('preset.routing')}</span>
        <h2>{joint === 'split' ? t('grid.split') : t('grid.merge')}</h2>
      </div>
    </header>
    <div class="knobs">
      {#each JOINTS[joint] as [k, name] (k)}
        <Knob param={jointParam(k, t(name))} color="var(--accent)" onchange={(v) => studio.joint(k, v)}
              onreset={() => studio.joint(k, jointParam(k, t(name)).default)} onhold={(h) => (studio.dragging = h)} />
      {/each}
    </div>
  {:else if studio.selection?.kind === 'cell'}
    <p class="empty-note cell">{t('params.cell_note')}</p>
  {:else}
    <div class="empty-note hover-hint" class:shown={studio.hoveringEffect}>
      <span>{t('params.select_note')}</span>
      <span class="sep">·</span>
      <span class="keys">{t('params.keys')}</span>
    </div>
  {/if}
</section>

{#if micOpen && hasMic}<MicEditor onclose={() => (micOpen = false)} />{/if}
{#if exportOpen && exportBtn && blk && studio.visualMode === 'classic'}
  <SceneExportPopover block={blk} anchor={exportBtn} onclose={() => (exportSlot = null)} />
{/if}

<style>
  .panel {
    flex: none;
    height: 222px;
    border-top: 1px solid #283244;
    background:
      repeating-linear-gradient(0deg, rgba(255, 255, 255, 0.011) 0px, rgba(255, 255, 255, 0.011) 1px, transparent 1px, transparent 2px),
      linear-gradient(180deg, #1a202a 0%, #11151c 100%);
    box-shadow: inset 0 1px 0 rgba(255, 255, 255, 0.08), 0 -8px 26px rgba(0, 0, 0, 0.45);
    display: flex;
    flex-direction: column;
  }
  .panel.tall {
    height: 292px;
  }
  .panel.realistic {
    height: 234px;
  }
  .panel.realistic.tall {
    height: 286px;
  }
  .knobs-mic-rows {
    flex: 1;
    min-height: 0;
    padding: 0 20px 8px;
    display: flex;
    flex-direction: column;
    justify-content: center;
    gap: 6px;
    overflow-x: auto;
  }
  .knobs-mic-rows.dimmed { opacity: 0.45; }
  .knobs-mic-row {
    display: flex;
    align-items: center;
    gap: 8px;
  }
  .knobs-mic-row :global(.knob) { width: 88px; gap: 1px; }
  .knobs-mic-row :global(.dial) { width: 54px; height: 54px; }
  .mic-row-lbl {
    flex: none;
    width: 44px;
    padding: 4px 5px;
    border-radius: 5px;
    background: rgba(56, 189, 248, 0.14);
    border: 1px solid rgba(56, 189, 248, 0.4);
    color: var(--accent);
    font: 700 10px/1 var(--f-display);
    letter-spacing: 0.08em;
    text-align: center;
  }
  .mic-row-lbl.global {
    background: rgba(148, 163, 184, 0.14);
    border-color: rgba(148, 163, 184, 0.4);
    color: var(--text);
  }
  .mic-row-lbl.mic-b {
    background: rgba(245, 176, 65, 0.14);
    border-color: rgba(245, 176, 65, 0.4);
    color: var(--amber);
  }
  .classic-mic-tabs {
    margin-left: auto;
    display: inline-flex;
    gap: 4px;
    padding: 3px;
    border-radius: 7px;
    background: var(--bg);
    border: 1px solid var(--line);
  }
  .classic-mic-tabs button {
    height: 26px;
    padding: 0 10px;
    border-radius: 5px;
    font: 700 11px/1 var(--f-display);
    color: var(--label);
  }
  .classic-mic-tabs button.on {
    background: rgba(56, 189, 248, 0.18);
    color: var(--accent);
  }
  .classic-mic-tabs button.b.on {
    background: rgba(245, 176, 65, 0.18);
    color: var(--amber);
  }
  .panel.dual-out {
    height: 214px;
  }
  .panel.dual-out header {
    padding: 7px 18px 2px;
    gap: 12px;
  }
  .panel.dual-out .badge.dual-badge {
    width: 32px;
    height: 32px;
    border-radius: 9px;
  }
  .panel.dual-out h2 {
    font-size: 19px;
  }
  .panel.dual-out .switch, .panel.dual-out .ghost {
    height: 30px;
    font-size: 13px;
  }
  .panel.compact {
    height: 30px;
    justify-content: center;
    background: var(--bg);
  }
  @media (max-height: 800px) {
    .panel { height: 180px; }
    .panel.realistic { height: 184px; }
    .panel.realistic.tall { height: 234px; }
    .panel.dual-out { height: 192px; }
    .panel.dual-out header { padding: 5px 16px 2px; }
    .panel.dual-out h2 { font-size: 17px; }
    .panel.dual-out .switch, .panel.dual-out .ghost { height: 28px; font-size: 12.5px; }
    .panel.compact { height: 28px; }
    .dual-body { padding: 2px 14px 5px; gap: 10px; }
    .dual-strip { padding: 4px 10px; gap: 6px; }
    .dual-strip :global(.knob) { gap: 1px; width: 92px; }
    .dual-strip :global(.dial) { width: 60px; height: 60px; }
    .strip-meta { min-width: 84px; gap: 3px; }
    .strip-out { font-size: 15px; }
    .pan-chips button { height: 20px; }
  }
  header {
    display: flex;
    align-items: center;
    gap: 14px;
    padding: 10px 20px 4px;
  }
  .badge {
    width: 40px;
    height: 40px;
    flex: none;
    display: grid;
    place-items: center;
    border-radius: 12px;
    border: 2px solid var(--c);
    color: var(--c);
    background: var(--bg);
  }
  .badge.off { border-color: var(--border-off); color: var(--off); }
  .badge.joint { width: 22px; height: 22px; border-radius: 4px; transform: rotate(45deg); margin: 0 9px; }
  .badge.dual-badge { font: 700 13px/1 var(--f-display); letter-spacing: 0.04em; }
  .dual-inv.on { background: rgba(56, 189, 248, 0.14); border-color: var(--accent); color: var(--accent); }
  .dual-body {
    flex: 1;
    min-height: 0;
    display: flex;
    align-items: center;
    gap: 14px;
    padding: 2px 18px 8px;
    overflow-x: auto;
  }
  .dual-strip {
    display: flex;
    align-items: center;
    gap: 8px;
    padding: 4px 12px 4px 14px;
    border-radius: 10px;
    background: var(--bg);
    border: 1px solid var(--line);
    transition: border-color 0.14s;
  }
  .dual-strip.focus {
    border-color: var(--accent);
    box-shadow: 0 0 0 1px rgba(56, 189, 248, 0.28);
  }
  .strip-meta {
    display: flex;
    flex-direction: column;
    gap: 5px;
    min-width: 96px;
    padding-right: 10px;
    border-right: 1px solid var(--line);
  }
  .strip-tag {
    font: 700 10.5px/1 var(--f-display);
    letter-spacing: 0.08em;
    color: var(--label);
  }
  .strip-out {
    font: 700 18px/1 var(--f-value);
    color: var(--accent);
  }
  .pan-chips {
    display: flex;
    gap: 3px;
  }
  .pan-chips button {
    flex: 1;
    height: 22px;
    border-radius: 5px;
    border: 1px solid var(--border-off);
    background: var(--surface);
    color: var(--label);
    font: 700 11px/1 var(--f-display);
    transition: background 0.12s, border-color 0.12s, color 0.12s;
  }
  .pan-chips button:hover:not(.on) {
    color: var(--text);
    background: var(--raised);
  }
  .pan-chips button.on {
    background: var(--accent);
    border-color: var(--accent);
    color: var(--accent-ink);
  }
  .in-status {
    font: 500 12px/1.2 var(--f-body);
    color: var(--label);
    max-width: 440px;
    white-space: nowrap;
    overflow: hidden;
    text-overflow: ellipsis;
  }
  .dual-in-body {
    align-items: center;
  }
  .dual-in-strip {
    padding: 12px 14px;
    gap: 14px;
    flex: 1;
    max-width: 520px;
  }
  .strip-hint {
    font: 500 10.5px/1.15 var(--f-body);
    color: var(--label);
    white-space: nowrap;
  }
  .in-choices {
    flex: 1;
    display: grid;
    grid-template-columns: repeat(3, minmax(0, 1fr));
    gap: 8px;
  }
  .in-opt {
    display: flex;
    flex-direction: column;
    align-items: flex-start;
    justify-content: center;
    gap: 3px;
    padding: 9px 11px;
    border-radius: 8px;
    background: var(--surface);
    border: 1px solid var(--border-off);
    color: var(--text);
    text-align: left;
    transition: background 0.12s, border-color 0.12s, color 0.12s;
  }
  .in-opt strong {
    font: 700 14px/1.1 var(--f-display);
    letter-spacing: 0.02em;
  }
  .in-opt span {
    font: 400 11px/1.15 var(--f-body);
    color: var(--label);
    white-space: nowrap;
    overflow: hidden;
    text-overflow: ellipsis;
    max-width: 100%;
  }
  .in-opt:hover:not(.on) {
    background: var(--raised);
    border-color: var(--dim);
  }
  .in-opt.on {
    background: rgba(229, 169, 76, 0.18);
    border-color: var(--accent);
    color: var(--accent);
  }
  .in-opt.on span {
    color: #e4c07e;
  }
  @media (max-height: 800px) {
    .dual-in-strip { padding: 8px 12px; gap: 10px; }
    .in-opt { padding: 7px 9px; }
    .in-opt strong { font-size: 13px; }
    .in-opt span { font-size: 10px; }
  }
  .what { display: flex; flex-direction: column; min-width: 0; flex: 1; }
  .menu {
    font: 600 12px/1.2 var(--f-display);
    letter-spacing: 0.08em;
    text-transform: uppercase;
    color: var(--c);
  }
  h2 { margin: 0; font: 700 24px/1.1 var(--f-display); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .switch, .ghost {
    display: flex;
    align-items: center;
    gap: 7px;
    height: 34px;
    padding: 0 12px;
    border-radius: var(--r-sm);
    border: 1px solid var(--border-off);
    font: 600 14px var(--f-display);
    color: var(--label);
  }
  .switch.on { color: var(--c); border-color: var(--c); }
  .switch:hover, .ghost:hover { background: var(--raised); color: var(--text); }
  .knobs {
    flex: 1;
    display: flex;
    align-items: center;
    gap: 6px;
    padding: 0 14px 6px;
    overflow-x: auto;
    overflow-y: hidden;
  }
  .knobs.dimmed { opacity: 0.75; }
  .note { color: var(--label); margin: 0 6px; }
  .empty-note {
    margin: 0 auto;
    padding: 0 16px;
    display: flex;
    align-items: center;
    justify-content: center;
    gap: 8px;
    text-align: center;
    color: var(--label);
    font-size: 12px;
    white-space: nowrap;
    overflow: hidden;
    text-overflow: ellipsis;
  }
  .empty-note.cell { color: var(--accent); }
  .empty-note.hover-hint {
    opacity: 0;
    transition: opacity 0.16s ease;
    pointer-events: none;
  }
  .empty-note.hover-hint.shown {
    opacity: 1;
  }
  .sep { color: var(--dim); }
  .keys { font-size: 11.5px; color: var(--off); }
</style>
