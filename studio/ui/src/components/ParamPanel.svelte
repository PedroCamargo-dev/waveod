<script lang="ts">
  import Icon from './Icon.svelte';
  import Knob from './Knob.svelte';
  import MicEditor from './MicEditor.svelte';
  import { menuInfo } from '../lib/menus';
  import { studio, decodeDualMix, type DualInput } from '../lib/store.svelte';
  import { t, type MsgKey } from '../lib/i18n.svelte';
  import type { Param } from '../lib/types';
  import { PARALLEL, RIN, ROUT, RP, SERIAL, SRC } from '../lib/route';
  import type { JointName } from '../lib/wires';

  const blk = $derived(studio.selectedBlock);
  const m = $derived(blk ? menuInfo(blk.menu) : null);
  const joint = $derived(studio.selection?.kind === 'joint' ? studio.selection.which : null);
  /** a Cab / IR block of waveod's engine: its knobs 8..11 are the virtual mic (src/engine/cabmic.h) */
  const hasMic = $derived(studio.params.some((p) => p.knob === 8 && /mic/i.test(p.name)));
  let micOpen = $state(false);
  $effect(() => { if (!hasMic) micOpen = false; });

  // the routing joints (src/fw/preset_format.h enum route_joint): 0..100 each
  // (the third row's are the same six, from 6 on: lib/route.ts RP)
  const JOINTS: Record<JointName, [number, MsgKey][]> = {
    split: [[0, 'params.balance'], [1, 'params.level_a'], [2, 'params.level_b']],
    merge: [[3, 'params.mix'], [4, 'params.pan_a'], [5, 'params.pan_b']],
    split3: [[6, 'params.balance'], [7, 'params.level_a'], [8, 'params.level_b']],
    merge3: [[9, 'params.mix'], [10, 'params.pan_a'], [11, 'params.pan_b']],
  };
  const JOINT_NAME: Record<JointName, MsgKey> = {
    split: 'grid.split', merge: 'grid.merge', split3: 'grid.split3', merge3: 'grid.merge3',
  };

  /** the browser's group next to the menu, when it says more than the menu (not "-", not "Gabinetes") */
  const showType = (menu: number, type: string) =>
    !!type && type !== '-' && type !== '/' && menu !== 5 && menu !== 6 && type !== menuInfo(menu).name;

  const panText = (v: number) => (v === 50 ? 'C' : v < 50 ? `L${(50 - v) * 2}` : `R${(v - 50) * 2}`);
  const routeParam = (k: number, name: string, value: number, def: number, text: string): Param =>
    ({ k, knob: k, synced: false, scene: false, min: 0, max: 100, step: 1, default: def, value, name, text, options: [] });

  function jointParam(k: number, name: string): Param {
    const j = k % 6;
    const v = (k < 6 ? studio.rig?.route.joints[j] : studio.rig?.lanes?.joint3[j]) ?? 50;
    return routeParam(k, name, v, j === 1 || j === 2 ? 100 : 50, j >= 4 ? panText(v) : j === 0 ? `${100 - v} / ${v}` : `${v}%`);
  }

  // ---------------------------------------------------------------- a row's end (lanes, protocol 18)
  // What a row starts from or ends in, as the pedal's chain screen offers it (src/ui/screens/scr_chain.c
  // end_options): row 1 starts at the guitar input unless told otherwise, row 2 at what the mode links it to, the
  // third row at a split; the destinations likewise. Then the row's level there, and its pan at the outputs.
  const end = $derived(studio.selection?.kind === 'end' ? studio.selection : null);
  const lanes = $derived(studio.rig?.lanes ?? null);
  const mode = $derived(studio.rig?.route.mode ?? SERIAL);
  const endRow = $derived(end && lanes ? lanes.row[end.row] : null);
  const endKinds = $derived.by(() => {
    if (!end) return [];
    const row = end.row;
    if (!end.out) return [row === 2 ? RIN.SPLIT : RIN.LINK, ...(row ? [RIN.IN] : []), RIN.RTN, RIN.AUX];
    return [...(row === 2 ? [ROUT.MERGE] : []), ROUT.LINK, ...(row === 1 && mode === PARALLEL ? [ROUT.OUT] : []), ROUT.SND];
  });
  const endKind = $derived.by(() => {
    if (!end || !endRow) return -1;
    if (!end.out) return end.row === 0 && endRow.in.kind === RIN.IN ? RIN.LINK : endRow.in.kind;
    return endRow.out.kind === ROUT.OUT && !(end.row === 1 && mode === PARALLEL) ? ROUT.LINK : endRow.out.kind;
  });
  function endText(kind: number) {
    if (!end) return '';
    const row = end.row;
    if (!end.out) {
      if (kind === RIN.LINK && row === 1 && mode === SERIAL) return t('grid.row_n', { n: 1 });   // goes on from row 1
      if (kind === RIN.SPLIT || (kind === RIN.LINK && row === 1)) return t('grid.split');
      return kind === RIN.RTN ? 'RTN' : kind === RIN.AUX ? 'AUX' : 'IN';
    }
    if (kind === ROUT.MERGE || (kind === ROUT.LINK && row === 1 && mode === PARALLEL)) return t('grid.merge');
    return kind === ROUT.SND ? 'SND' : 'OUT';
  }
  function endPick(kind: number) {
    if (!end || !lanes || kind === endKind) return;
    // a merge goes into the end of the chain first; the diamond moves it from there
    if (end.out && kind === ROUT.MERGE) void studio.rowEnd(end.row, true, kind, lanes.row[1].src === SRC.PREV ? 1 : 0, 6);
    else void studio.rowEnd(end.row, end.out, kind);
  }
  const endParams = $derived.by(() => {
    if (!end || !endRow) return [];
    const out: Param[] = [];
    const level = end.out ? endRow.out.level : endRow.in.level;
    if (end.out ? endRow.live.out : endRow.live.in)
      out.push(routeParam((end.out ? RP.OUT_LEVEL : RP.IN_LEVEL) + end.row, t('params.level'), level, 100, `${level}%`));
    if (end.out && endRow.live.pan)
      out.push(routeParam(RP.OUT_PAN + end.row, t('params.pan'), endRow.out.pan, 50, panText(endRow.out.pan)));
    return out;
  });

  /** the row a diamond of the third row hangs on */
  const jointRow = $derived.by(() => {
    const e = lanes?.row[2];
    return !e || !joint ? -1 : joint === 'split3' ? e.srow : joint === 'merge3' ? e.drow : -1;
  });
  function jointRowPick(row: number) {
    const e = lanes?.row[2];
    if (!e || row === jointRow) return;
    if (joint === 'split3') void studio.rowEnd(2, false, RIN.SPLIT, row, e.scol);
    else if (joint === 'merge3') void studio.rowEnd(2, true, ROUT.MERGE, row, e.dcol);
  }

  // Dual L/R: IN A / IN B (0 = IN, 1 = FX Return, 2 = AUX IN) and OUT A / OUT B (VOL, PAN, L/R invert)
  const isDualOut = $derived(joint === 'out_a' || joint === 'out_b');
  const isDualIn = $derived(joint === 'in_a' || joint === 'in_b');
  const DUAL_INPUTS: { id: DualInput; label: string; sub: string }[] = [
    { id: 0, label: 'IN', sub: 'Guitarra / Mic' },
    { id: 1, label: 'FX Return', sub: 'Jack Return P10' },
    { id: 2, label: 'AUX IN', sub: 'Jack P2 Estéreo' },
  ];
  const LANES: ('a' | 'b')[] = ['a', 'b'];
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
    return { k, knob: k, synced: false, scene: false, min: 0, max: 100, step: 1, default: def,
             value, name, text: pan ? panText(value) : `${value}%`, options: [] };
  }
</script>

<section class="panel" style:--c={m?.color ?? 'var(--accent)'}>
  {#if blk && m}
    <header>
      <span class="badge" class:off={!blk.on}><Icon name={m.icon} size={22} stroke={2} /></span>
      <div class="what">
        <span class="menu">{m.name}{showType(blk.menu, blk.type) ? ` · ${blk.type}` : ''}</span>
        <h2>{blk.name}</h2>
      </div>
      {#if hasMic}
        <button class="ghost mic" onclick={() => (micOpen = true)} title={t('params.mic_title')}>
          <Icon name="mic" size={17} stroke={2} /> {t('params.mic')}
        </button>
      {/if}
      {#if blk.kind !== 'routing' && blk.kind !== 'missing'}
        <button class="ghost" onclick={() => void studio.copyBlock()} title={t('params.copy_block_title')}>
          <Icon name="copy" size={17} stroke={2} /> {t('params.copy_block')}
        </button>
      {/if}
      <button class="switch" class:on={blk.on} role="switch" aria-checked={blk.on} onclick={() => studio.toggle(blk.slot)}>
        <Icon name="power" size={16} stroke={2.6} /> {blk.on ? t('params.on') : t('params.off')}
      </button>
      <button class="ghost" onclick={() => studio.remove(blk.slot)} title={t('params.remove_title')}>
        <Icon name="trash" size={17} stroke={2} /> {t('common.remove')}
      </button>
    </header>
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
  {:else if isDualIn}
    <header>
      <span class="badge joint"></span>
      <div class="what">
        <span class="menu">DUAL L/R</span>
        <h2>{joint === 'in_a' ? 'IN A' : 'IN B'}</h2>
      </div>
    </header>
    <div class="dual-body">
      {#each LANES as which (which)}
        <div class="dual-row" class:focus={joint === (which === 'a' ? 'in_a' : 'in_b')}>
          <span class="dual-name">{which === 'a' ? 'IN A' : 'IN B'}</span>
          {#each DUAL_INPUTS as opt (opt.id)}
            <button type="button" class="dual-opt"
                    class:on={(which === 'a' ? dualState.inA : dualState.inB) === opt.id}
                    onclick={() => void studio.setDualInput(which, opt.id)}
                    title={opt.sub}>
              {opt.label}
            </button>
          {/each}
        </div>
      {/each}
      <p class="note">IN = entrada principal · FX Return = retorno do loop · AUX = entrada auxiliar</p>
    </div>
  {:else if isDualOut}
    {@const which = joint === 'out_a' ? 'a' : 'b'}
    {@const vol = which === 'a' ? dualState.volA : dualState.volB}
    {@const pan = which === 'a' ? dualState.panA : dualState.panB}
    <header>
      <span class="badge joint"></span>
      <div class="what">
        <span class="menu">DUAL L/R</span>
        <h2>{joint === 'out_a' ? 'OUT A' : 'OUT B'}</h2>
      </div>
      <button type="button" class="switch" class:on={dualState.swapped}
              onclick={() => void studio.toggleDualInvert()}
              title="Inverter L ↔ R nesta saída">
        ⇄ {dualState.swapped ? 'R / L' : 'L / R'}
      </button>
    </header>
    <div class="knobs">
      <Knob param={dualParam(which === 'a' ? 1 : 2, which === 'a' ? 'VOL A' : 'VOL B', vol, 100)}
            color="var(--accent)" onchange={(v) => void studio.joint(which === 'a' ? 1 : 2, v)}
            onreset={() => void studio.joint(which === 'a' ? 1 : 2, 100)}
            onhold={(h) => (studio.dragging = h)} />
      <Knob param={dualParam(which === 'a' ? 4 : 5, which === 'a' ? 'PAN A' : 'PAN B', pan, which === 'a' ? 0 : 100, true)}
            color="var(--accent)" onchange={(v) => void studio.setDualPan(which, v)}
            onreset={() => void studio.setDualPan(which, which === 'a' ? 0 : 100)}
            onhold={(h) => (studio.dragging = h)} />
    </div>
  {:else if joint === 'split' || joint === 'merge'}
    <header>
      <span class="badge joint"></span>
      <div class="what">
        <span class="menu">{t('preset.routing')}</span>
        <h2>{t(JOINT_NAME[joint])}</h2>
      </div>
    </header>
    <div class="knobs">
      {#each JOINTS[joint] as [k, name] (k)}
        <Knob param={jointParam(k, t(name))} color="var(--accent)" onchange={(v) => studio.joint(k, v)}
              onreset={() => studio.joint(k, jointParam(k, t(name)).default)} onhold={(h) => (studio.dragging = h)} />
      {/each}
      {#if jointRow >= 0}
        <div class="pick">
          <span class="pick-name">{t('params.on_row')}</span>
          <div class="choices" role="radiogroup" aria-label={t('params.on_row')}>
            {#each [0, 1] as row (row)}
              <button role="radio" aria-checked={jointRow === row} class:on={jointRow === row}
                      onclick={() => jointRowPick(row)}>{t('grid.row_n', { n: row + 1 })}</button>
            {/each}
          </div>
          <span class="pick-hint">{t('params.joint_hint')}</span>
        </div>
      {/if}
    </div>
  {:else if end && endRow}
    <header>
      <span class="badge end" class:out={end.out}></span>
      <div class="what">
        <span class="menu">{t('preset.routing')}</span>
        <h2>{t(end.out ? 'grid.end_out' : 'grid.end_in', { row: end.row + 1 })}</h2>
      </div>
    </header>
    <div class="knobs">
      <div class="pick">
        <span class="pick-name">{t(end.out ? 'params.dest' : 'params.source')}</span>
        <div class="choices" role="radiogroup" aria-label={t(end.out ? 'params.dest' : 'params.source')}>
          {#each endKinds as kind (kind)}
            <button role="radio" aria-checked={endKind === kind} class:on={endKind === kind}
                    onclick={() => endPick(kind)}>{endText(kind)}</button>
          {/each}
        </div>
        {#if !endParams.length}<span class="pick-hint">{t('params.end_note')}</span>{/if}
      </div>
      {#each endParams as p (p.k)}
        <Knob param={p} color="var(--accent)" onchange={(v) => studio.joint(p.k, v)}
              onreset={() => studio.joint(p.k, p.default)} onhold={(h) => (studio.dragging = h)} />
      {/each}
    </div>
  {:else if studio.selection?.kind === 'cell'}
    <p class="empty-note">{t('params.cell_note')}</p>
  {:else}
    <div class="empty-note">
      <p>{t('params.select_note')}</p>
      <p class="keys">{t('params.keys')}</p>
    </div>
  {/if}
</section>

{#if micOpen && hasMic}<MicEditor onclose={() => (micOpen = false)} />{/if}

<style>
  .panel {
    flex: none;
    height: 236px;
    border-top: 1px solid var(--line);
    background: var(--surface);
    display: flex;
    flex-direction: column;
  }
  header {
    display: flex;
    align-items: center;
    gap: 14px;
    padding: 14px 20px 6px;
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
  .badge.end { width: 22px; height: 22px; border-radius: 50%; margin: 0 9px; }
  /* a choice among a few names beside the knobs: a row's source or destination, the row a diamond hangs on */
  .pick { display: flex; flex-direction: column; gap: 8px; padding: 0 14px 0 6px; min-width: 0; }
  .pick-name {
    font: 600 12px/1.2 var(--f-display);
    letter-spacing: 0.08em;
    text-transform: uppercase;
    color: var(--label);
  }
  .pick-hint { font-size: 12.5px; color: var(--label); max-width: 300px; }
  .choices { display: flex; border: 1px solid var(--border-off); border-radius: var(--r-sm); overflow: hidden; width: max-content; }
  .choices button {
    height: 36px;
    padding: 0 16px;
    font: 600 14px var(--f-display);
    color: var(--label);
    white-space: nowrap;
  }
  .choices button + button { border-left: 1px solid var(--border-off); }
  .choices button:hover { background: var(--raised); color: var(--text); }
  .choices button.on { background: var(--accent); color: var(--bg); }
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
    margin: auto;
    text-align: center;
    color: var(--label);
    font-size: 14px;
  }
  .empty-note p { margin: 4px 0; }
  .keys { font-size: 12.5px; }
  .dual-body { padding: 10px 14px; display: flex; flex-direction: column; gap: 8px; }
  .dual-row { display: flex; align-items: center; gap: 6px; padding: 6px 8px; border-radius: 8px;
              background: var(--surface); border: 1px solid var(--border-off); }
  .dual-row.focus { border-color: var(--accent); }
  .dual-name { width: 44px; font: 700 11px/1 var(--f-display); color: var(--label); letter-spacing: 0.06em; }
  .dual-opt { flex: 1; padding: 6px 4px; border-radius: 6px; border: 1px solid var(--border-off);
              background: var(--bg); color: var(--label); font: 600 11px/1 var(--f-display); cursor: pointer; }
  .dual-opt.on { background: var(--accent); border-color: var(--accent); color: var(--bg); }
</style>
