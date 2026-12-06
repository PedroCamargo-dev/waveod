<script lang="ts">
  // The chain as the pedal lays it out: 2 rows x 6 cells (src/model/route.h). Series runs row 1 then row 2;
  // parallel splits row 1 at `split` into lane A (up to `merge`) and lane B (the whole row 2); dual L/R sends
  // lane A to the left output and row 2 to the right one.
  import Icon from './Icon.svelte';
  import BlockMenu from './BlockMenu.svelte';
  import { menuInfo } from '../lib/menus';
  import { wirePaths } from '../lib/wires';
  import { studio, decodeDualMix, type DualInput } from '../lib/store.svelte';
  import { t } from '../lib/i18n.svelte';
  import type { Block } from '../lib/types';
  import { laneCells, laneOf, routeInsert } from '../lib/route';

  const PITCH = 120, X0 = 112, Y1 = 98, Y2 = 300, BUS = 199, BLOCK = 84;
  const XEND = X0 + 6 * PITCH;
  const W = XEND + 104, H = 388;
  const IN_X = 24, OUT_X = XEND + 28, PILL = 52;

  const rig = $derived(studio.rig);
  const stored = $derived(rig?.route ?? { mode: 0, split: 1, merge: 4, joints: [] });

  // ---------------------------------------------------------------- the joints dragged along row 1
  // The split moves between the columns 0 .. merge - 1 (parallel) or 0 .. 5 (dual L/R), the merge between
  // split + 1 .. 6 (src/model/route.c route_split_range / route_merge_range); the wires follow while dragging and
  // the pedal gets the new place on release (the blocks keep their cells, their lanes follow).
  type Joint = 'split' | 'merge';
  let drag = $state<{ which: Joint; col: number; x0: number; moved: boolean } | null>(null);
  const route = $derived(drag ? { ...stored, [drag.which]: drag.col } : stored);

  // Dual L/R: per-lane inputs (IN / FX Return / AUX IN) and the two outputs with their own level and pan.
  const dualIn = $derived(decodeDualMix(route.joints[3] ?? 0));
  const dualSeparateIn = $derived(route.mode === 2 && (dualIn.inA !== 0 || dualIn.inB !== 0));
  const DUAL_IN_SHORT: Record<DualInput, string> = { 0: 'IN', 1: 'FX RTN', 2: 'AUX' };
  const dualOutInfo = $derived.by(() => {
    const j = route.joints;
    const legacy = j[3] === 50 && j[4] === 50 && j[5] === 50;
    const swapped = dualIn.swapped;
    const fmt = (rawPan: number, level: number) => {
      const p = swapped ? 100 - rawPan : rawPan;
      const lbl = p <= 2 ? 'L' : p >= 98 ? 'R' : p === 50 ? 'L+R' : p < 50 ? `L${(50 - p) * 2}` : `R${(p - 50) * 2}`;
      return { lbl, level, swapped };
    };
    return [
      fmt(legacy ? 0 : (j[4] ?? 0), j[1] ?? 100),
      fmt(legacy ? 100 : (j[5] ?? 100), j[2] ?? 100),
    ];
  });
  function dualOutWheel(e: WheelEvent, idx: number) {
    e.preventDefault();
    e.stopPropagation();
    const k = idx === 0 ? 1 : 2;
    const cur = studio.rig?.route.joints[k] ?? 100;
    const step = e.shiftKey ? 1 : 2;
    const next = Math.max(0, Math.min(100, cur + (e.deltaY < 0 ? step : -step)));
    if (next !== cur) void studio.joint(k, next);
  }
  function range(which: Joint): [number, number] {
    return which === 'split' ? [0, stored.mode === 2 ? 5 : stored.merge - 1] : [stored.split + 1, 6];
  }
  function colAt(e: PointerEvent) {
    const r = stage!.getBoundingClientRect();
    return Math.round(((e.clientX - r.left) / scale - X0) / PITCH);
  }
  function jointDown(e: PointerEvent, which: Joint) {
    if (e.button !== 0) return;
    (e.currentTarget as HTMLElement).setPointerCapture(e.pointerId);
    drag = { which, col: stored[which], x0: e.clientX, moved: false };
  }
  function jointMove(e: PointerEvent) {
    if (!drag) return;
    if (Math.abs(e.clientX - drag.x0) > 4) drag.moved = true;
    const [lo, hi] = range(drag.which);
    drag.col = Math.max(lo, Math.min(hi, colAt(e)));
  }
  function jointUp() {
    const d = drag;
    drag = null;
    if (d?.moved) void place(d.which, d.col);
  }
  function place(which: Joint, col: number) {
    const [lo, hi] = range(which);
    const c = Math.max(lo, Math.min(hi, col));
    if (c === stored[which]) return;
    return which === 'split' ? studio.route(stored.mode, c, stored.merge) : studio.route(stored.mode, stored.split, c);
  }
  function jointKey(e: KeyboardEvent, which: Joint) {
    const step = e.key === 'ArrowLeft' ? -1 : e.key === 'ArrowRight' ? 1 : 0;
    if (!step) return;
    e.preventDefault();
    void place(which, stored[which] + step);
  }

  // ---------------------------------------------------------------- inserting into a gap
  // While a block is dragged, the gaps between the cells (and before / after a row) take it too: it goes there and
  // the blocks of its lane move along (lib/route.ts routeInsert, the pedal's chain screen). The grid shows the
  // result while the pointer is on a gap; at a diamond the side of it picks the lane.
  const GAP_W = 44;
  let dragSlot = $state(-1);
  let gap = $state<{ row: number; g: number; lane: number; at: number } | null>(null);
  const plan = $derived(gap && dragSlot >= 0 && rig ? routeInsert(stored, rig.blocks, dragSlot, gap.lane, gap.at) : null);
  const preview = $derived(plan?.kind === 'ok' ? plan.cells : null);
  const cellOf = (b: Block) => preview?.get(b.slot) ?? b.cell;

  function gapTarget(row: number, g: number, left: boolean) {
    const cl = g > 0 ? row * 6 + g - 1 : -1, cr = g < 6 ? row * 6 + g : -1;
    const ll = cl >= 0 ? laneOf(stored, cl) : -1, lr = cr >= 0 ? laneOf(stored, cr) : -1;
    if (cl >= 0 && (cr < 0 || ll === lr || left)) return { lane: ll, at: laneCells(stored, ll).indexOf(cl) + 1 };
    return { lane: lr, at: laneCells(stored, lr).indexOf(cr) };
  }
  function gapOver(e: DragEvent, row: number, g: number) {
    if (dragSlot < 0) return;
    const r = (e.currentTarget as HTMLElement).getBoundingClientRect();
    const tgt = gapTarget(row, g, e.clientX < r.left + r.width / 2);
    if (!gap || gap.row !== row || gap.g !== g || gap.lane !== tgt.lane || gap.at !== tgt.at) gap = { row, g, ...tgt };
    over = -1;
    if (plan?.kind === 'ok') e.preventDefault();
    else if (e.dataTransfer) e.dataTransfer.dropEffect = 'none';
  }
  function gapDrop(e: DragEvent) {
    e.preventDefault();
    const g = gap, s = dragSlot;
    gap = null;
    dragSlot = -1;
    if (g && s >= 0) void studio.insert(s, g.lane, g.at);
  }
  function dragEnd() {
    dragSlot = -1;
    gap = null;
    over = -1;
  }
  /** what the gap's label says: the block's neighbours in its lane after the drop, or that the lane is full */
  const gapText = $derived.by(() => {
    if (!gap || !plan || !rig) return '';
    if (plan.kind === 'full') return t('grid.lane_full');
    if (plan.kind !== 'ok') return '';
    const cells = laneCells(stored, gap.lane), mine = plan.cells.get(dragSlot)!;
    const at = (c: number) => rig.blocks.find((b) => b.slot !== dragSlot && plan.cells.get(b.slot) === c);
    const k = cells.indexOf(mine);
    const before = cells.slice(0, k).reverse().map(at).find(Boolean);
    const after = cells.slice(k + 1).map(at).find(Boolean);
    if (before && after) return t('grid.insert_between', { a: before.name, b: after.name });
    if (after) return t('grid.insert_before', { name: after.name });
    if (before) return t('grid.insert_after', { name: before.name });
    return t('grid.insert_here');
  });

  const byCell = $derived(new Map((rig?.blocks ?? []).filter((b) => b.cell >= 0).map((b) => [cellOf(b), b])));
  const row2Used = $derived([...byCell.keys()].some((c) => c >= 6));
  const xs = $derived(X0 + route.split * PITCH);
  const xm = $derived(X0 + (route.mode === 2 ? 6 : route.merge) * PITCH);

  const cx = (cell: number) => X0 + (cell % 6) * PITCH + PITCH / 2;
  const cy = (cell: number) => (cell < 6 ? Y1 : Y2);

  const GEO = { x0: X0, pitch: PITCH, y1: Y1, y2: Y2, bus: BUS, inEnd: IN_X + PILL, outX: OUT_X, r: 14, pad: 6 };
  const wires = $derived(wirePaths(GEO, route, row2Used));

  // ---------------------------------------------------------------- fit the stage to the space it has
  let box = $state<HTMLDivElement>();
  let stage = $state<HTMLDivElement>();
  let scale = $state(1);
  $effect(() => {
    if (!box) return;
    const ro = new ResizeObserver(([e]) => {
      const { width, height } = e.contentRect;
      scale = Math.max(0.55, Math.min(width / W, height / H, 1.3));
    });
    ro.observe(box);
    return () => ro.disconnect();
  });

  // ---------------------------------------------------------------- selection and drag and drop
  const selSlot = $derived(studio.selection?.kind === 'block' ? studio.selection.slot : -1);
  const selCell = $derived(studio.selection?.kind === 'cell' ? studio.selection.cell : -1);
  const selJoint = $derived(studio.selection?.kind === 'joint' ? studio.selection.which : null);
  let over = $state(-1);

  // the block's context menu, at the pointer (BlockMenu.svelte); the block is selected first so the panel loads it
  let blockMenu = $state<{ x: number; y: number } | null>(null);
  function openBlockMenu(e: MouseEvent, b: Block) {
    e.preventDefault();
    blockMenu = { x: e.clientX, y: e.clientY };
    void studio.select({ kind: 'block', slot: b.slot });
  }
  function closeBlockMenu() {
    blockMenu = null;
    // the menu unmounts and the browser drops the focus on <body>; hand it back to the block it was opened
    // on, unless the user has already reached another control (another block, the panel, an action)
    requestAnimationFrame(() => {
      const at = document.activeElement;
      if (at && at !== document.body) return;
      document.querySelector<HTMLButtonElement>('.spot .block.selected')?.focus();
    });
  }

  function dragBlock(e: DragEvent, b: Block) {
    e.dataTransfer?.setData('application/x-waveod-slot', String(b.slot));
    if (e.dataTransfer) e.dataTransfer.effectAllowed = 'move';
    dragSlot = b.slot;
  }
  function dragOver(e: DragEvent, cell: number) {
    const types = e.dataTransfer?.types ?? [];
    if (types.includes('application/x-waveod-slot') || types.includes('application/x-waveod-model') ||
        types.includes('application/x-waveod-favorite')) {
      e.preventDefault();
      over = cell;
      gap = null;
    }
  }
  function drop(e: DragEvent, cell: number) {
    e.preventDefault();
    over = -1;
    const slot = e.dataTransfer?.getData('application/x-waveod-slot');
    const model = e.dataTransfer?.getData('application/x-waveod-model');
    const fav = e.dataTransfer?.getData('application/x-waveod-favorite');
    const here = byCell.get(cell);
    if (fav) void studio.applyFavorite(Number(fav), here?.slot, here ? undefined : cell);
    else if (slot) void studio.move(Number(slot), cell);
    else if (model) {
      const [menu, index] = model.split(':').map(Number);
      if (here) void studio.replaceAt(here.slot, menu, index);
      else void studio.choose(menu, index, cell);
    }
  }
  const cells = [...Array(12).keys()];
</script>

<div class="fit" bind:this={box}>
  <div class="stage" bind:this={stage} style:width="{W}px" style:height="{H}px" style:transform="scale({scale})">
    <svg class="wires" width={W} height={H} aria-hidden="true">
      {#each wires.main as d (d)}<path {d} />{/each}
    </svg>

    {#if route.mode === 2}
      {#if dualSeparateIn}
        <button type="button" class="pill in dual-in"
                class:selected={selJoint === 'in_a'}
                class:custom={dualIn.inA !== 0}
                style:left="{IN_X - 3}px" style:top="{Y1 - 26}px"
                title="Entrada Caminho A ({DUAL_IN_SHORT[dualIn.inA]}) — clique para escolher IN, FX Return ou AUX IN"
                onclick={() => studio.select({ kind: 'joint', which: 'in_a' })}>
          <span class="in-main">{DUAL_IN_SHORT[dualIn.inA]}</span>
          <span class="in-sub">IN A</span>
        </button>
        <button type="button" class="pill in dual-in"
                class:selected={selJoint === 'in_b'}
                class:custom={dualIn.inB !== 0}
                style:left="{IN_X - 3}px" style:top="{Y2 - 26}px"
                title="Entrada Caminho B ({DUAL_IN_SHORT[dualIn.inB]}) — clique para escolher IN, FX Return ou AUX IN"
                onclick={() => studio.select({ kind: 'joint', which: 'in_b' })}>
          <span class="in-main">{DUAL_IN_SHORT[dualIn.inB]}</span>
          <span class="in-sub">IN B</span>
        </button>
      {:else}
        <button type="button" class="pill in dual-in"
                class:selected={selJoint === 'in_a' || selJoint === 'in_b'}
                style:left="{IN_X - 3}px" style:top="{Y1 - 26}px"
                title="Entradas A / B (IN compartilhado) — clique para ativar 2 entradas independentes (FX Return ou AUX IN)"
                onclick={() => studio.select({ kind: 'joint', which: 'in_a' })}>
          <span class="in-main">IN</span>
          <span class="in-sub">A / B</span>
        </button>
      {/if}
    {:else}
      <div class="pill in" style:left="{IN_X}px" style:top="{Y1 - 26}px">IN</div>
    {/if}
    {#each wires.outs as y, i (y)}
      {#if route.mode === 2}
        {@const info = dualOutInfo[i]}
        {@const which = i === 0 ? 'out_a' : 'out_b'}
        <button type="button" class="pill out dual-out"
                class:selected={selJoint === which}
                class:swapped={info.swapped}
                style:left="{OUT_X}px" style:top="{y - 26}px"
                title="Saída {i === 0 ? 'Caminho A' : 'Caminho B'} — clique para Pan/Inverter · scroll do mouse ajusta o volume"
                onwheel={(e) => dualOutWheel(e, i)}
                onclick={() => studio.select({ kind: 'joint', which })}>
          <span class="out-main">{info.lbl}{#if info.swapped}<i>⇄</i>{/if}</span>
          <span class="out-lvl">{info.level}%</span>
        </button>
      {:else}
        <div class="pill out" style:left="{OUT_X}px" style:top="{y - 26}px">OUT</div>
      {/if}
    {/each}

    {#each cells as cell (cell)}
      {#if !byCell.has(cell)}
        <button class="empty" class:selected={selCell === cell} class:over={over === cell}
                style:left="{cx(cell) - BLOCK / 2}px" style:top="{cy(cell) - BLOCK / 2}px"
                aria-label={t('grid.empty_aria', { row: cell < 6 ? 1 : 2, col: (cell % 6) + 1 })}
                onclick={() => studio.select({ kind: 'cell', cell })}
                ondragover={(e) => dragOver(e, cell)} ondragleave={() => (over = -1)} ondrop={(e) => drop(e, cell)}>
          <span class="mark"></span>
          <span class="plus"><Icon name="PLUS" size={26} stroke={1.8} /></span>
        </button>
      {/if}
    {/each}

    {#each rig?.blocks.filter((b) => b.cell >= 0) ?? [] as b (b.slot)}
      {@const m = menuInfo(b.menu)}
      <div class="spot" class:off={!b.on} class:ghost={preview && b.slot === dragSlot} style:--c={m.color}
           style:--dark={m.dark}
           style:left="{cx(cellOf(b)) - BLOCK / 2}px" style:top="{cy(cellOf(b)) - BLOCK / 2}px">
        <button class="block" class:off={!b.on} class:selected={selSlot === b.slot} class:over={over === b.cell}
                class:missing={b.kind === 'missing'}
                draggable="true" ondragstart={(e) => dragBlock(e, b)} ondragend={dragEnd}
                ondragover={(e) => dragOver(e, b.cell)} ondragleave={() => (over = -1)} ondrop={(e) => drop(e, b.cell)}
                onclick={() => studio.select({ kind: 'block', slot: b.slot })}
                oncontextmenu={(e) => openBlockMenu(e, b)}
                ondblclick={() => studio.toggle(b.slot)}
                aria-label="{m.name}: {b.name}{b.on ? '' : t('grid.off_suffix')}" aria-pressed={selSlot === b.slot}>
          <span class="face"><Icon name={m.icon} size={36} stroke={1.9} /></span>
          <span class="label">{b.name}</span>
        </button>
        <!-- on pointing at the block (or reaching it by keyboard): turn it on or off, take it out -->
        <div class="badges">
          <button class="badge power" class:on={b.on} onclick={() => studio.toggle(b.slot)}
                  title={b.on ? t('grid.turn_off') : t('grid.turn_on')}
                  aria-label="{b.on ? t('grid.turn_off') : t('grid.turn_on')}: {b.name}" aria-pressed={!b.on}>
            <Icon name="power" size={14} stroke={2.6} />
          </button>
          {#if studio.canFavorites && b.kind !== 'routing'}
            <button class="badge fav" onclick={() => studio.saveFavorite(b.slot)}
                    title={t('fav.save_block_title')} aria-label="{t('fav.save_block_title')}: {b.name}">
              <Icon name="star" size={14} stroke={2.2} />
            </button>
          {/if}
          <button class="badge remove" onclick={() => studio.remove(b.slot)}
                  title={t('params.remove_title')} aria-label="{t('common.remove')}: {b.name}">
            <Icon name="trash" size={14} stroke={2.2} />
          </button>
        </div>
      </div>
    {/each}

    {#if dragSlot >= 0}
      <!-- the gaps a dragged block can be inserted into, over the blocks' edges -->
      {#each [0, 1] as row (row)}
        {#each [0, 1, 2, 3, 4, 5, 6] as g (g)}
          <div class="gap" style:left="{X0 + g * PITCH - GAP_W / 2}px" style:top="{cy(row * 6) - BLOCK / 2 - 8}px"
               style:width="{GAP_W}px" style:height="{BLOCK + 16}px" role="presentation"
               ondragover={(e) => gapOver(e, row, g)} ondragleave={() => (gap = null)} ondrop={gapDrop}></div>
        {/each}
      {/each}
      {#if gap && gapText}
        <span class="gap-bar" class:full={plan?.kind === 'full'}
              style:left="{X0 + gap.g * PITCH - 2}px" style:top="{cy(gap.row * 6) - BLOCK / 2}px"
              style:height="{BLOCK}px"></span>
        <span class="gap-text" class:full={plan?.kind === 'full'}
              style:left="{X0 + gap.g * PITCH}px" style:top="{cy(gap.row * 6) - BLOCK / 2 - 34}px">{gapText}</span>
      {/if}
    {/if}

    {#if route.mode !== 0}
      <button class="joint" class:selected={selJoint === 'split'} class:dragging={drag?.which === 'split'}
              style:left="{xs - 9}px" style:top="{Y1 - 9}px"
              aria-label={t('grid.split')} title={t('grid.split_title')}
              onpointerdown={(e) => jointDown(e, 'split')} onpointermove={jointMove} onpointerup={jointUp}
              onpointercancel={() => (drag = null)} onkeydown={(e) => jointKey(e, 'split')}
              onclick={() => studio.select({ kind: 'joint', which: 'split' })}></button>
      {#if route.mode === 1}
        <button class="joint" class:selected={selJoint === 'merge'} class:dragging={drag?.which === 'merge'}
                style:left="{xm - 9}px" style:top="{Y1 - 9}px"
                aria-label={t('grid.merge')} title={t('grid.merge_title')}
                onpointerdown={(e) => jointDown(e, 'merge')} onpointermove={jointMove} onpointerup={jointUp}
                onpointercancel={() => (drag = null)} onkeydown={(e) => jointKey(e, 'merge')}
                onclick={() => studio.select({ kind: 'joint', which: 'merge' })}></button>
      {/if}
      <span class="lane" style:left="{xs + 12}px" style:top="{Y1 - 66}px">{t('grid.path_a')}</span>
      <span class="lane" style:left="{X0 + 12}px" style:top="{Y2 - 66}px">{t('grid.path_b')}</span>
    {/if}
  </div>
</div>

{#if blockMenu}
  <BlockMenu x={blockMenu.x} y={blockMenu.y} onclose={closeBlockMenu} />
{/if}

<style>
  .fit {
    position: relative;
    flex: 1;
    min-height: 0;
    display: flex;
    align-items: center;
    justify-content: center;
    overflow: hidden;
  }
  .stage {
    position: relative;
    flex: none;
    transform-origin: center;
  }
  .wires { position: absolute; inset: 0; pointer-events: none; }
  .wires path {
    fill: none;
    stroke: var(--wire);
    stroke-width: 2;
    transition: d 0.45s var(--ease-out);
  }
  .pill {
    position: absolute;
    width: 52px;
    height: 52px;
    display: grid;
    place-items: center;
    border-radius: 14px;
    background: var(--surface);
    border: 1px solid var(--border-off);
    font: 700 15px/1 var(--f-display);
    letter-spacing: 0.06em;
    color: var(--label);
  }
  .spot, .empty {
    position: absolute;
    width: 84px;
    height: 84px;
    transition: left 0.4s var(--ease-out), top 0.4s var(--ease-out);
  }
  .block { position: absolute; inset: 0; }

  /* the block's quick actions: two round badges over its top right corner, shown while it is pointed at */
  .badges {
    position: absolute;
    top: -11px;
    right: -11px;
    display: flex;
    gap: 4px;
    z-index: 2;
    opacity: 0;
    transform: translateY(3px);
    pointer-events: none;
    transition: opacity 0.15s, transform 0.15s var(--ease-out);
  }
  .spot:hover .badges, .spot:focus-within .badges { opacity: 1; transform: none; pointer-events: auto; }
  .badge {
    display: grid;
    place-items: center;
    width: 26px;
    height: 26px;
    border-radius: 50%;
    background: var(--surface);
    border: 1px solid var(--border-off);
    color: var(--label);
    box-shadow: 0 3px 8px rgba(0, 0, 0, 0.5);
    transition: color 0.15s, border-color 0.15s, background 0.15s;
  }
  .badge.power.on { color: var(--c); border-color: var(--c); }
  .badge.power:hover { background: var(--dark); color: var(--text); border-color: var(--c); }
  .spot.off .badge.power:hover { background: var(--surface); }
  .badge.remove:hover { color: var(--error); border-color: var(--error); }
  .badge.fav:hover { color: var(--accent); border-color: var(--accent); }
  /* an empty place: a dot on the wire at rest, a dashed slot with a plus when pointed at, chosen or dropped on */
  .empty {
    display: grid;
    place-items: center;
    border-radius: var(--r-block);
    border: 2px dashed transparent;
    color: var(--label);
    transition: border-color 0.15s, background 0.15s;
  }
  .empty > * { grid-area: 1 / 1; }
  .mark { width: 7px; height: 7px; border-radius: 50%; background: var(--wire); transition: opacity 0.15s; }
  .plus { display: grid; opacity: 0; transition: opacity 0.15s; }
  .empty:hover, .empty.selected, .empty.over { border-color: var(--dim); background: var(--bg); }
  .empty:hover .plus, .empty.selected .plus, .empty.over .plus { opacity: 1; }
  .empty:hover .mark, .empty.selected .mark, .empty.over .mark { opacity: 0; }
  .empty.selected { border-color: var(--accent); color: var(--accent); }
  .empty.over { border-color: var(--text); color: var(--text); }

  .block { display: block; }
  .face {
    position: absolute;
    inset: 0;
    display: grid;
    place-items: center;
    border-radius: var(--r-block);
    background: var(--bg);
    border: 2px solid var(--c);
    color: var(--c);
    transition: background 0.2s, border-color 0.2s, color 0.2s, box-shadow 0.2s, transform 0.15s var(--ease-out);
  }
  .block:hover .face { transform: translateY(-2px); box-shadow: 0 6px 14px rgba(0, 0, 0, 0.5); }
  .block:active .face { transform: translateY(0); }
  .block.selected .face {
    background: var(--dark);
    border-width: 3px;
    outline: 2px solid var(--c);
    outline-offset: 3px;
  }
  .block.off .face { border-color: var(--border-off); color: var(--off); }
  .block.off.selected .face { background: var(--surface); outline-color: var(--dim); }
  .block.missing .face { border-style: dashed; border-color: var(--error); color: var(--error); }
  .block.over .face { outline: 2px dashed var(--text); outline-offset: 3px; }
  .label {
    position: absolute;
    top: calc(100% + 10px);
    left: 50%;
    transform: translateX(-50%);
    width: 116px;
    text-align: center;
    font: 600 14px/1.15 var(--f-display);
    color: var(--text);
    white-space: nowrap;
    overflow: hidden;
    text-overflow: ellipsis;
  }
  .block.off .label { color: var(--off); }

  .joint {
    position: absolute;
    width: 18px;
    height: 18px;
    transform: rotate(45deg);
    border-radius: 3px;
    background: var(--bg);
    border: 2px solid var(--accent);
    transition: left 0.4s var(--ease-out), background 0.15s;
    cursor: ew-resize;
    touch-action: none;
  }
  .joint.dragging { transition: background 0.15s; }
  .joint:hover { background: #3a2a10; }
  .joint.selected { background: var(--accent); }
  /* inserting: the gaps (drop zones), the bar in the chosen one (red: no room in the lane), what happens */
  .gap { position: absolute; z-index: 3; }
  .spot.ghost .face { border-style: dashed; opacity: 0.7; }
  .gap-bar {
    position: absolute;
    z-index: 2;
    width: 4px;
    border-radius: 2px;
    background: var(--accent);
    opacity: 0;
    pointer-events: none;
  }
  .gap-bar.full { opacity: 1; background: var(--error); }
  .gap-text {
    position: absolute;
    z-index: 4;
    transform: translateX(-50%);
    padding: 5px 9px;
    border-radius: 6px;
    background: var(--surface);
    border: 1px solid var(--accent);
    font: 600 12px/1 var(--f-display);
    color: var(--accent);
    white-space: nowrap;
    pointer-events: none;
  }
  .gap-text.full { border-color: var(--error); color: var(--error); }
  .lane {
    position: absolute;
    font: 600 11px/1 var(--f-display);
    letter-spacing: 0.1em;
    color: var(--dim);
  }
  .pill.dual-in, .pill.dual-out {
    display: flex;
    flex-direction: column;
    gap: 1px;
    padding: 2px;
    cursor: pointer;
  }
  .pill.dual-in .in-main, .pill.dual-out .out-main { font-size: 12px; font-weight: 700; color: var(--text); }
  .pill.dual-in .in-sub, .pill.dual-out .out-lvl { font-size: 9px; font-weight: 600; color: var(--label); }
  .pill.dual-in.custom .in-main { color: var(--accent); }
  .pill.dual-in.selected, .pill.dual-out.selected { outline: 2px solid var(--accent); outline-offset: 1px; }
  .pill.dual-out.swapped .out-main { color: var(--accent); }
  .pill.dual-out .out-main i { font-style: normal; }
</style>
