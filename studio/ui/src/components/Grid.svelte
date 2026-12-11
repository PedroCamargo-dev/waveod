<script lang="ts">
  // The chain as the pedal lays it out: rows of 6 cells (src/model/route.h), 2 of them, or 3 with the third row
  // on. Series runs row 1 then row 2; parallel splits row 1 at `split` into lane A (up to `merge`) and lane B (the
  // whole row 2); dual L/R sends lane A to the left output and row 2 to the right one. With lanes (protocol 18)
  // each row may also have a source and a destination of its own: the marks at the rows' ends (lib/wires.ts
  // lanePaths) say what they are and take a click to change them.
  import Icon from './Icon.svelte';
  import BlockMenu from './BlockMenu.svelte';
  import { menuInfo } from '../lib/menus';
  import { lanePaths, type EndMark, type JointName } from '../lib/wires';
  import { studio } from '../lib/store.svelte';
  import { sceneDiff } from '../lib/scenes';
  import { t } from '../lib/i18n.svelte';
  import type { Block } from '../lib/types';
  import { DST, RIN, ROUT, SRC, laneCells, laneOf, plainEnds, routeInsert, type RouteShape, type RowEnd } from '../lib/route';

  const PITCH = 120, X0 = 112, BLOCK = 84;
  const XEND = X0 + 6 * PITCH;
  const W = XEND + 104;
  const IN_X = 50, OUT_X = XEND + 54, PILL = 52, RING = 8;

  const rig = $derived(studio.rig);
  const diff = $derived(sceneDiff(rig));          // what changes from scene to scene (protocol 24)
  const lanes = $derived(rig?.lanes ?? null);
  const stored = $derived<RouteShape>(studio.shape ?? { mode: 0, split: 1, merge: 4 });
  const rows = $derived(lanes?.rows === 3 ? 3 : 2);
  // three rows stand closer, so that the stage keeps its size on the screen
  const YS = $derived(rows === 3 ? [98, 262, 426] : [98, 300]);
  const BUSES = $derived(rows === 3 ? [193, 357] : [199]);
  const H = $derived(rows === 3 ? 514 : 388);

  // ---------------------------------------------------------------- the joints dragged along the rows
  // The mode's split moves between the columns 0 .. merge - 1 (parallel) or 0 .. 5 (dual L/R), its merge between
  // split + 1 .. 6 (src/model/route.c route_split_range / route_merge_range), both on row 1. The third row's hang
  // on row 1 or row 2, before any column; the pedal refuses a place that would make a loop. The wires follow while
  // dragging and the pedal gets the new place on release (the blocks keep their cells, their lanes follow).
  let drag = $state<{ which: JointName; col: number; row: number; x0: number; y0: number; moved: boolean } | null>(null);
  const third = (which: JointName) => which === 'split3' || which === 'merge3';
  const isSplit = (which: JointName) => which === 'split' || which === 'split3';

  const baseEnds = $derived<RowEnd[]>(
    lanes ? lanes.row.slice(0, rows).map((e) => ({ src: e.src, srow: e.srow, scol: e.scol, dst: e.dst, drow: e.drow,
                                                    dcol: e.dcol, pan: e.out.pan }))
          : plainEnds(stored));
  const ends = $derived.by(() => {
    if (!drag) return baseEnds;
    const e = baseEnds.map((x) => ({ ...x }));
    const mine = e[third(drag.which) ? 2 : 1];
    if (isSplit(drag.which)) { mine.srow = drag.row; mine.scol = drag.col; }
    else { mine.drow = drag.row; mine.dcol = drag.col; }
    return e;
  });
  /** where a joint is now (row, column) */
  function placeOf(which: JointName) {
    const e = baseEnds[third(which) ? 2 : 1];
    return isSplit(which) ? { row: e.srow, col: e.scol } : { row: e.drow, col: e.dcol };
  }
  function range(which: JointName): [number, number] {
    const e = baseEnds[1];
    if (which === 'split') return [0, e.dst === DST.MERGE ? e.dcol - 1 : 5];
    if (which === 'merge') return [e.src === SRC.SPLIT ? e.scol + 1 : 1, 6];
    return [0, 6];
  }
  function pointAt(e: PointerEvent, which: JointName) {
    const r = stage!.getBoundingClientRect();
    const [lo, hi] = range(which);
    const col = Math.max(lo, Math.min(hi, Math.round(((e.clientX - r.left) / scale - X0) / PITCH)));
    const y = (e.clientY - r.top) / scale;
    return { col, row: third(which) && y > (YS[0] + YS[1]) / 2 ? 1 : 0 };
  }
  function jointDown(e: PointerEvent, which: JointName) {
    if (e.button !== 0) return;
    (e.currentTarget as HTMLElement).setPointerCapture(e.pointerId);
    drag = { which, ...placeOf(which), x0: e.clientX, y0: e.clientY, moved: false };
  }
  function jointMove(e: PointerEvent) {
    if (!drag) return;
    if (Math.abs(e.clientX - drag.x0) > 4 || Math.abs(e.clientY - drag.y0) > 4) drag.moved = true;
    if (drag.moved) Object.assign(drag, pointAt(e, drag.which));
  }
  function jointUp() {
    const d = drag;
    drag = null;
    if (d?.moved) void place(d.which, d.col, d.row);
  }
  function place(which: JointName, col: number, row: number) {
    const [lo, hi] = range(which), now = placeOf(which);
    const c = Math.max(lo, Math.min(hi, col)), r = third(which) ? Math.max(0, Math.min(1, row)) : 0;
    if (c === now.col && r === now.row) return;
    if (which === 'split') return studio.route(stored.mode, c, stored.merge);
    if (which === 'merge') return studio.route(stored.mode, stored.split, c);
    return isSplit(which) ? studio.rowEnd(2, false, RIN.SPLIT, r, c) : studio.rowEnd(2, true, ROUT.MERGE, r, c);
  }
  function jointKey(e: KeyboardEvent, which: JointName) {
    const dx = e.key === 'ArrowLeft' ? -1 : e.key === 'ArrowRight' ? 1 : 0;
    const dy = !third(which) ? 0 : e.key === 'ArrowUp' ? -1 : e.key === 'ArrowDown' ? 1 : 0;
    if (!dx && !dy) return;
    e.preventDefault();
    const now = placeOf(which);
    void place(which, now.col + dx, now.row + dy);
  }
  const JOINT_TEXT = {
    split: ['grid.split', 'grid.split_title'], merge: ['grid.merge', 'grid.merge_title'],
    split3: ['grid.split3', 'grid.split3_title'], merge3: ['grid.merge3', 'grid.merge3_title'],
  } as const;
  // ---------------------------------------------------------------- the context menu (BlockMenu.svelte)
  // A right click (or the menu key) on a block or an empty cell selects it and opens the menu there; when it closes
  // the focus goes back to what opened it, unless the user has gone on to another control.
  let ctxMenu = $state<{ x: number; y: number; slot: number; cell: number; from: HTMLElement } | null>(null);
  function openMenu(e: MouseEvent, slot: number, cell: number) {
    e.preventDefault();
    const from = e.currentTarget as HTMLElement;
    let { clientX: x, clientY: y } = e;
    if (!x && !y) {                                 // from the keyboard: at the element
      const r = from.getBoundingClientRect();
      x = r.left + r.width / 2;
      y = r.top + r.height / 2;
    }
    ctxMenu = { x, y, slot, cell, from };
    void studio.select(slot >= 0 ? { kind: 'block', slot } : { kind: 'cell', cell });
  }
  function closeMenu() {
    const from = ctxMenu?.from;
    ctxMenu = null;
    requestAnimationFrame(() => {
      const a = document.activeElement;
      if (from?.isConnected && (!a || a === document.body)) from.focus();
    });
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

  const cx = (cell: number) => X0 + (cell % 6) * PITCH + PITCH / 2;
  const cy = (cell: number) => YS[Math.floor(cell / 6)] ?? YS[0];

  // series with nothing in row 2: one row straight to the output
  const fold = $derived(rows === 2 && ends[1].src === SRC.PREV && !row2Used);
  const wires = $derived(lanePaths({ x0: X0, pitch: PITCH, ys: YS, bus: BUSES, inX: IN_X, outX: OUT_X, pill: PILL / 2,
                                     ring: RING, r: 14, pad: 6 }, ends, fold));
  const SRC_TEXT: Record<number, string> = { [SRC.IN]: 'IN', [SRC.RTN]: 'RTN', [SRC.AUX]: 'AUX' };
  const markText = (m: EndMark) =>
    !m.pill ? '' : !m.out ? SRC_TEXT[m.kind] ?? '' : m.kind === DST.SND ? 'SND' : m.pan === 0 ? 'L' : m.pan === 100 ? 'R' : 'OUT';
  const markLabel = (m: EndMark) => t(m.out ? 'grid.end_out' : 'grid.end_in', { row: m.row + 1 });

  // ---------------------------------------------------------------- fit the stage to the space it has
  let box = $state<HTMLDivElement>();
  let stage = $state<HTMLDivElement>();
  let room = $state({ w: 0, h: 0 });
  const scale = $derived(room.w ? Math.max(0.55, Math.min(room.w / W, room.h / H, 1.3)) : 1);
  $effect(() => {
    if (!box) return;
    const ro = new ResizeObserver(([e]) => (room = { w: e.contentRect.width, h: e.contentRect.height }));
    ro.observe(box);
    return () => ro.disconnect();
  });
  // ---------------------------------------------------------------- selection and drag and drop
  const selSlot = $derived(studio.selection?.kind === 'block' ? studio.selection.slot : -1);
  const selCell = $derived(studio.selection?.kind === 'cell' ? studio.selection.cell : -1);
  const selJoint = $derived(studio.selection?.kind === 'joint' ? studio.selection.which : null);
  const selEnd = $derived(studio.selection?.kind === 'end' ? studio.selection : null);
  let over = $state(-1);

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
  const cells = $derived([...Array(rows * 6).keys()]);
</script>

<div class="fit" bind:this={box}>
  <div class="stage" bind:this={stage} style:width="{W}px" style:height="{H}px" style:transform="scale({scale})">
    <svg class="wires" width={W} height={H} aria-hidden="true">
      {#each wires.paths as d, i (i)}<path {d} />{/each}
    </svg>

    <!-- what each row starts from and ends in: a pill = an input or an output, a ring = a link to another row -->
    {#each wires.marks as m (`${m.row}/${m.out}`)}
      {@const size = m.pill ? PILL : RING * 2}
      {#if studio.canLanes}
        <button class={m.pill ? 'pill' : 'ring'} class:loose={m.loose}
                class:selected={selEnd?.row === m.row && selEnd.out === m.out}
                style:left="{m.x - size / 2}px" style:top="{m.y - size / 2}px"
                aria-label={markLabel(m)} title={markLabel(m)}
                onclick={() => studio.select({ kind: 'end', row: m.row, out: m.out })}>{markText(m)}</button>
      {:else if !m.loose}
        <div class={m.pill ? 'pill' : 'ring'} style:left="{m.x - size / 2}px" style:top="{m.y - size / 2}px">{markText(m)}</div>
      {/if}
    {/each}

    {#each cells as cell (cell)}
      {#if !byCell.has(cell)}
        <button class="empty" class:selected={selCell === cell} class:over={over === cell}
                style:left="{cx(cell) - BLOCK / 2}px" style:top="{cy(cell) - BLOCK / 2}px"
                aria-label={t('grid.empty_aria', { row: Math.floor(cell / 6) + 1, col: (cell % 6) + 1 })}
                onclick={() => studio.select({ kind: 'cell', cell })}
                oncontextmenu={(e) => openMenu(e, -1, cell)}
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
                oncontextmenu={(e) => openMenu(e, b.slot, b.cell)}
                ondblclick={() => studio.toggle(b.slot)}
                aria-label="{m.name}: {b.name}{b.on ? '' : t('grid.off_suffix')}" aria-pressed={selSlot === b.slot}>
          <span class="face"><Icon name={m.icon} size={36} stroke={1.9} /></span>
          <span class="label">{b.name}</span>
        </button>
        {#if diff.slots.has(b.slot) && rig?.scenes}
          <!-- it changes from scene to scene: on or off in C1..C4 (the playing one ringed) -->
          <span class="scn" title={t(diff.blocks.has(b.slot) ? 'grid.scene_mark_switch' : 'grid.scene_mark_values')}>
            {#each rig.scenes.on as mask, n (n)}
              <i class:lit={((mask >> b.slot) & 1) === 1} class:cur={n === rig.scene.active}></i>
            {/each}
          </span>
        {/if}
        <!-- on pointing at the block (or reaching it by keyboard): turn it on or off, take it out -->
        <div class="badges">
          <button class="badge power" class:on={b.on} onclick={() => studio.toggle(b.slot)}
                  title={b.on ? t('grid.turn_off') : t('grid.turn_on')}
                  aria-label="{b.on ? t('grid.turn_off') : t('grid.turn_on')}: {b.name}" aria-pressed={!b.on}>
            <Icon name="power" size={14} stroke={2.6} />
          </button>
          {#if studio.canFavorites}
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
      {#each [...Array(rows).keys()] as row (row)}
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

    {#each wires.joints as j (j.which)}
      <button class="joint" class:third={third(j.which)} class:selected={selJoint === j.which}
              class:dragging={drag?.which === j.which}
              style:left="{j.x - 9}px" style:top="{j.y - 9}px"
              aria-label={t(JOINT_TEXT[j.which][0])} title={t(JOINT_TEXT[j.which][1])}
              onpointerdown={(e) => jointDown(e, j.which)} onpointermove={jointMove} onpointerup={jointUp}
              onpointercancel={() => (drag = null)} onkeydown={(e) => jointKey(e, j.which)}
              onclick={() => studio.select({ kind: 'joint', which: j.which })}></button>
    {/each}
    {#if stored.mode !== 0 && (lanes?.holds ?? true)}
      {@const split = wires.joints.find((j) => j.which === 'split')}
      <span class="lane" style:left="{(split?.x ?? X0) + 12}px" style:top="{YS[0] - 66}px">{t('grid.path_a')}</span>
      <span class="lane" style:left="{X0 + 12}px" style:top="{YS[1] - (rows === 3 ? 58 : 66)}px">{t('grid.path_b')}</span>
    {/if}
  </div>
</div>
{#if ctxMenu}
  <BlockMenu x={ctxMenu.x} y={ctxMenu.y} slot={ctxMenu.slot} cell={ctxMenu.cell} onclose={closeMenu} />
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
    transition: left 0.4s var(--ease-out), top 0.4s var(--ease-out), border-color 0.15s, color 0.15s;
  }
  /* a row linked to another one: it goes on from the row above, starts at a split, ends in a merge */
  .ring {
    position: absolute;
    width: 16px;
    height: 16px;
    border-radius: 50%;
    background: var(--bg);
    border: 2px solid var(--wire);
    transition: left 0.4s var(--ease-out), top 0.4s var(--ease-out), border-color 0.15s;
  }
  .ring.loose { border-style: dashed; }
  button.ring::before { content: ''; position: absolute; inset: -10px; }     /* easier to hit */
  button.pill:hover, button.ring:hover { border-color: var(--dim); color: var(--text); }
  button.pill.selected, button.ring.selected { border-color: var(--accent); color: var(--accent); }
  button.ring.selected { background: var(--accent); }
  .spot, .empty {
    position: absolute;
    width: 84px;
    height: 84px;
    transition: left 0.4s var(--ease-out), top 0.4s var(--ease-out);
  }
  .block { position: absolute; inset: 0; }
  /* a block that changes between scenes: four small bars in its top left corner, lit where it is on */
  .scn { position: absolute; top: 7px; left: 8px; display: flex; gap: 2px; z-index: 1; }
  .scn i { width: 7px; height: 5px; border-radius: 1.5px; box-shadow: inset 0 0 0 1px var(--border-off); }
  .scn i.lit { background: var(--c); box-shadow: none; }
  .scn i.cur { outline: 1px solid var(--text); outline-offset: 1px; }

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
    transition: left 0.4s var(--ease-out), top 0.4s var(--ease-out), background 0.15s;
    cursor: ew-resize;
    touch-action: none;
  }
  .joint.dragging { transition: background 0.15s; }
  .joint:hover { background: #3a2a10; }
  .joint.selected { background: var(--accent); }
  .joint.third { cursor: move; }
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
</style>
