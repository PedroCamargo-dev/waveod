<script lang="ts">
  // The chain as the pedal lays it out: 2 rows x 6 cells (src/model/route.h). Series runs row 1 then row 2;
  // parallel splits row 1 at `split` into lane A (up to `merge`) and lane B (the whole row 2); dual L/R sends
  // lane A to the left output and row 2 to the right one.
  import Icon from './Icon.svelte';
  import GearThumb from './GearThumb.svelte';
  import { menuInfo } from '../lib/menus';
  import { wirePaths } from '../lib/wires';
  import { studio, decodeDualMix, type DualInput } from '../lib/store.svelte';
  import { t } from '../lib/i18n.svelte';
  import type { Block } from '../lib/types';

  const PITCH = 128, X0 = 112, Y1 = 92, Y2 = 278, BUS = 185, BLOCK = 84;
  const H = 366;
  const IN_X = 24, PILL = 52;

  const rig = $derived(studio.rig);
  const stored = $derived(rig?.route ?? { mode: 0, split: 1, merge: 4, joints: [] });

  // ---------------------------------------------------------------- the joints dragged along row 1
  // With MOD firmware (protocol 16), parallel / dual L/R unlocks up to 12 columns per row (Ampero-style),
  // while keeping 12 active blocks max. Series and legacy firmware stay 2 x 6.
  type Joint = 'split' | 'merge';
  let drag = $state<{ which: Joint; col: number; x0: number; moved: boolean } | null>(null);
  const route = $derived(drag ? { ...stored, [drag.which]: drag.col } : stored);
  const rowCols = $derived(route.mode === 0 ? 6 : studio.hasWideRoute ? 12 : 6);
  const byCell = $derived(new Map((rig?.blocks ?? []).filter((b) => b.cell >= 0).map((b) => [b.cell, b])));
  const visCols = $derived.by(() => {
    if (route.mode === 0 || rowCols <= 6) return 6;
    let cols = Math.max(6, route.mode === 1 ? route.merge + 1 : route.split + 2);
    for (const c of byCell.keys()) {
      const col = c % rowCols;
      if (col + 2 > cols) cols = col + 2;
    }
    return Math.min(rowCols, cols);
  });
  const XEND = $derived(X0 + visCols * PITCH);
  const W = $derived(XEND + 104);
  const OUT_X = $derived(XEND + 28);

  function range(which: Joint): [number, number] {
    return which === 'split'
      ? [0, stored.mode === 2 ? rowCols - 1 : stored.merge - 1]
      : [stored.split + 1, rowCols];
  }
  function colAt(e: PointerEvent) {
    const r = stage!.getBoundingClientRect();
    return Math.round(((e.clientX - r.left) / scale - X0) / PITCH);
  }
  function jointDown(e: PointerEvent, which: Joint) {
    if (e.button !== 0) return;
    e.preventDefault();
    e.stopPropagation();
    try {
      (e.currentTarget as HTMLElement).setPointerCapture(e.pointerId);
    } catch { /* ignore */ }
    drag = { which, col: stored[which], x0: e.clientX, moved: false };
  }
  function jointMove(e: PointerEvent) {
    if (!drag) return;
    if (Math.abs(e.clientX - drag.x0) > 4) drag.moved = true;
    const [lo, hi] = range(drag.which);
    drag.col = Math.max(lo, Math.min(hi, colAt(e)));
  }
  function jointUp(e: PointerEvent) {
    const d = drag;
    drag = null;
    try {
      const el = e.currentTarget as HTMLElement;
      if (el.hasPointerCapture(e.pointerId)) el.releasePointerCapture(e.pointerId);
    } catch { /* ignore */ }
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

  const chainFull = $derived(byCell.size >= 12);
  const row2Used = $derived([...byCell.keys()].some((c) => c >= rowCols));
  const xs = $derived(X0 + route.split * PITCH);
  const xm = $derived(X0 + (route.mode === 2 ? visCols : route.merge) * PITCH);

  const cx = (cell: number) => X0 + (cell % rowCols) * PITCH + PITCH / 2;
  const cy = (cell: number) => (cell < rowCols ? Y1 : Y2);

  const dualIn = $derived(decodeDualMix(route.joints[3] ?? 0));
  const dualSeparateIn = $derived(route.mode === 2 && (dualIn.inA !== 0 || dualIn.inB !== 0));
  const DUAL_IN_SHORT: Record<DualInput, string> = { 0: 'IN', 1: 'FX RTN', 2: 'AUX' };

  const wires = $derived(wirePaths(
    { x0: X0, cols: visCols, pitch: PITCH, y1: Y1, y2: Y2, bus: BUS, inEnd: IN_X + PILL, outX: OUT_X, r: 14, pad: 6 },
    route, row2Used, dualSeparateIn,
  ));

  // ---------------------------------------------------------------- fit the stage to the space it has + user zoom
  let box = $state<HTMLDivElement>();
  let stage = $state<HTMLDivElement>();
  let boxSize = $state({ w: 960, h: 420 });
  $effect(() => {
    if (!box) return;
    const ro = new ResizeObserver(([e]) => {
      boxSize = { w: e.contentRect.width, h: e.contentRect.height };
    });
    ro.observe(box);
    return () => ro.disconnect();
  });
  const fitScale = $derived(Math.max(0.38, Math.min(boxSize.w / W, boxSize.h / H, 1.3)));
  const scale = $derived(Math.max(0.32, Math.min(2.2, fitScale * studio.gridZoom)));
  const zoomPct = $derived(Math.round(studio.gridZoom * 100));
  function nudgeZoom(delta: number) {
    studio.setGridZoom(studio.gridZoom + delta);
  }

  // ---------------------------------------------------------------- selection and drag and drop
  const selSlot = $derived(studio.selection?.kind === 'block' ? studio.selection.slot : -1);
  const selCell = $derived(studio.selection?.kind === 'cell' ? studio.selection.cell : -1);
  const selJoint = $derived(studio.selection?.kind === 'joint' ? studio.selection.which : null);
  let over = $state(-1);
  let draggingSlot = $state(-1);
  let insertTarget = $state<{ row: number; col: number; idx: number } | null>(null);

  function dragBlock(e: DragEvent, b: Block) {
    draggingSlot = b.slot;
    e.dataTransfer?.setData('application/x-waveod-slot', String(b.slot));
    e.dataTransfer?.setData('text/plain', `waveod-slot:${b.slot}`);
    if (e.dataTransfer) e.dataTransfer.effectAllowed = 'move';
  }
  function clearDrag() {
    over = -1;
    insertTarget = null;
    draggingSlot = -1;
    studio.draggingModel = null;
    studio.draggingFav = null;
  }
  function isWaveodDrag(e: DragEvent) {
    if (draggingSlot >= 0 || studio.draggingModel !== null || studio.draggingFav !== null) return true;
    const types = e.dataTransfer?.types ?? [];
    return types.includes('application/x-waveod-slot') || types.includes('application/x-waveod-model') || types.includes('application/x-waveod-fav');
  }
  function stageDragOver(e: DragEvent) {
    if (!isWaveodDrag(e) || !stage) return;
    e.preventDefault();
    const r = stage.getBoundingClientRect();
    const sx = (e.clientX - r.left) / scale;
    const sy = (e.clientY - r.top) / scale;
    const d1 = Math.abs(sy - Y1);
    const d2 = Math.abs(sy - Y2);
    const row = d1 <= d2 ? 0 : 1;
    const dy = row === 0 ? d1 : d2;
    if (dy > 90 || sx < X0 - 32 || sx > XEND + 32) {
      over = -1;
      insertTarget = null;
      return;
    }

    const rel = (sx - X0) / PITCH;
    const nearestCol = Math.max(0, Math.min(visCols, Math.round(rel)));
    const distToBoundary = Math.abs(rel - nearestCol);
    const dragged = draggingSlot >= 0 ? rig?.blocks.find((b) => b.slot === draggingSlot) : null;
    const fromCell = dragged ? dragged.cell : -1;

    // Between two blocks (the 44px gap or outer edge of an occupied block): insert between!
    if (distToBoundary <= 0.28) {
      const idx = row * rowCols + nearestCol;
      const hasLeft = nearestCol > 0 && byCell.has(idx - 1);
      const hasRight = nearestCol < visCols && byCell.has(idx);
      const betweenTwo = hasLeft && hasRight;
      const beforeFirst = nearestCol === 0 && hasRight;
      const afterLast = nearestCol === visCols && hasLeft;
      if (betweenTwo || beforeFirst || afterLast) {
        if (fromCell >= 0 && (idx === fromCell || idx === fromCell + 1)) {
          over = -1;
          insertTarget = null;
        } else {
          insertTarget = { row, col: nearestCol, idx };
          over = -1;
        }
        return;
      }
      // Next to a single occupied block with an empty slot beside it -> highlight that empty slot
      if (hasLeft && !hasRight && nearestCol < visCols) {
        over = idx;
        insertTarget = null;
        return;
      }
      if (!hasLeft && hasRight && nearestCol > 0) {
        over = idx - 1;
        insertTarget = null;
        return;
      }
    }

    const cellCol = Math.max(0, Math.min(visCols - 1, Math.floor(rel)));
    const cell = row * rowCols + cellCol;
    insertTarget = null;
    over = cell === fromCell ? -1 : cell;
  }
  function stageDragLeave(e: DragEvent) {
    const cur = e.currentTarget as HTMLElement;
    const rel = e.relatedTarget as Node | null;
    if (rel && cur.contains(rel)) return;
    over = -1;
    insertTarget = null;
  }
  function stageDrop(e: DragEvent) {
    if (!isWaveodDrag(e)) return;
    e.preventDefault();
    const txt = e.dataTransfer?.getData('text/plain') || '';
    let slotStr = e.dataTransfer?.getData('application/x-waveod-slot') || '';
    if (!slotStr && txt.startsWith('waveod-slot:')) slotStr = txt.slice('waveod-slot:'.length);
    if (!slotStr && draggingSlot >= 0) slotStr = String(draggingSlot);

    let modelStr = e.dataTransfer?.getData('application/x-waveod-model') || '';
    if (!modelStr && txt.startsWith('waveod-model:')) modelStr = txt.slice('waveod-model:'.length);
    if (!modelStr && studio.draggingModel) {
      modelStr = `${studio.draggingModel.menu}:${studio.draggingModel.index}`;
    }

    let favStr = e.dataTransfer?.getData('application/x-waveod-fav') || '';
    if (!favStr && txt.startsWith('waveod-fav:')) favStr = txt.slice('waveod-fav:'.length);
    if (!favStr && studio.draggingFav !== null) favStr = String(studio.draggingFav);

    function parseModel(raw: string): [number, number] | null {
      if (!raw) return null;
      if (raw.startsWith('{')) {
        try {
          const o = JSON.parse(raw) as { menu?: unknown; index?: unknown };
          const m = Number(o.menu), i = Number(o.index);
          return Number.isFinite(m) && Number.isFinite(i) ? [m, i] : null;
        } catch {
          return null;
        }
      }
      const parts = raw.split(':');
      if (parts.length < 2) return null;
      const m = Number(parts[0]), i = Number(parts[1]);
      return Number.isFinite(m) && Number.isFinite(i) ? [m, i] : null;
    }

    const ins = insertTarget;
    const targetCell = over;
    clearDrag();

    if (ins) {
      if (slotStr) {
        const s = Number(slotStr);
        if (Number.isFinite(s)) void studio.insertMove(s, ins.idx, ins.row);
      } else {
        const parsed = parseModel(modelStr);
        if (parsed) void studio.insertPlace(parsed[0], parsed[1], ins.idx, ins.row);
      }
      return;
    }
    if (targetCell < 0) return;
    const here = byCell.get(targetCell);
    if (slotStr) {
      const s = Number(slotStr);
      if (Number.isFinite(s)) void studio.move(s, targetCell);
    } else if (favStr) {
      const key = Number(favStr);
      if (Number.isFinite(key)) {
        if (here) void studio.applyFavorite(key, here.slot);
        else void studio.applyFavorite(key, undefined, targetCell);
      }
    } else {
      const parsed = parseModel(modelStr);
      if (parsed) {
        if (here) void studio.replaceAt(here.slot, parsed[0], parsed[1]);
        else void studio.choose(parsed[0], parsed[1], targetCell);
      }
    }
  }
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
  const cells = $derived.by(() => {
    const out: number[] = [];
    for (let c = 0; c < visCols; c++) out.push(c);
    for (let c = 0; c < visCols; c++) out.push(rowCols + c);
    return out;
  });

  // ---------------------------------------------------------------- right-click context menu (copy / paste effect)
  type CtxMenu =
    | { kind: 'block'; x: number; y: number; block: Block }
    | { kind: 'cell'; x: number; y: number; cell: number };
  let ctxMenu = $state<CtxMenu | null>(null);

  function clampMenuPos(clientX: number, clientY: number, itemCount: number) {
    const mw = 232;
    const mh = itemCount * 36 + 44;
    const x = Math.max(8, Math.min(window.innerWidth - mw - 8, clientX));
    const y = Math.max(8, Math.min(window.innerHeight - mh - 8, clientY));
    return { x, y };
  }
  function openBlockMenu(e: MouseEvent, b: Block) {
    e.preventDefault();
    e.stopPropagation();
    const items = studio.copiedEffect ? 4 : 3;
    const { x, y } = clampMenuPos(e.clientX, e.clientY, items);
    ctxMenu = { kind: 'block', x, y, block: b };
  }
  function openCellMenu(e: MouseEvent, cell: number) {
    e.preventDefault();
    e.stopPropagation();
    const { x, y } = clampMenuPos(e.clientX, e.clientY, studio.copiedEffect ? 2 : 1);
    ctxMenu = { kind: 'cell', x, y, cell };
  }
  function closeCtxMenu() {
    ctxMenu = null;
  }
  $effect(() => {
    if (!ctxMenu) return;
    const onDown = (e: PointerEvent) => {
      const target = e.target as HTMLElement | null;
      if (target?.closest('.ctx-menu')) return;
      ctxMenu = null;
    };
    const onKey = (e: KeyboardEvent) => {
      if (e.key === 'Escape') ctxMenu = null;
    };
    const onBlur = () => { ctxMenu = null; };
    window.addEventListener('pointerdown', onDown, true);
    window.addEventListener('keydown', onKey);
    window.addEventListener('blur', onBlur);
    return () => {
      window.removeEventListener('pointerdown', onDown, true);
      window.removeEventListener('keydown', onKey);
      window.removeEventListener('blur', onBlur);
    };
  });
</script>

<div class="fit" class:realistic-stage={studio.visualMode === 'realistic'} bind:this={box}>
  <div class="canvas" class:zoomed={studio.gridZoom > 1.02}>
    <!-- svelte-ignore a11y_no_static_element_interactions -->
    <div class="stage" bind:this={stage} style:width="{W}px" style:height="{H}px" style:transform="scale({scale})"
         ondragover={stageDragOver} ondragleave={stageDragLeave} ondrop={stageDrop}>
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
                aria-label={t('grid.empty_aria', { row: cell < rowCols ? 1 : 2, col: (cell % rowCols) + 1 })}
                onclick={() => studio.select({ kind: 'cell', cell })}
                oncontextmenu={(e) => openCellMenu(e, cell)}>
          <span class="mark"></span>
          <span class="plus"><Icon name="PLUS" size={26} stroke={1.8} /></span>
        </button>
      {/if}
    {/each}

    {#each rig?.blocks.filter((b) => b.cell >= 0) ?? [] as b (b.slot)}
      {@const m = menuInfo(b.menu)}
      <div class="spot" class:off={!b.on} class:dragging={draggingSlot === b.slot} style:--c={m.color} style:--dark={m.dark}
           style:left="{cx(b.cell) - BLOCK / 2}px" style:top="{cy(b.cell) - BLOCK / 2}px">
        <button class="block" class:off={!b.on} class:selected={selSlot === b.slot} class:over={over === b.cell}
                class:missing={b.kind === 'missing'}
                draggable="true" ondragstart={(e) => dragBlock(e, b)} ondragend={clearDrag}
                onpointerenter={() => (studio.hoveringEffect = true)}
                onpointerleave={() => (studio.hoveringEffect = false)}
                onclick={() => studio.select({ kind: 'block', slot: b.slot })}
                oncontextmenu={(e) => openBlockMenu(e, b)}
                ondblclick={() => studio.toggle(b.slot)}
                aria-label="{m.name}: {b.name}{b.on ? '' : t('grid.off_suffix')}" aria-pressed={selSlot === b.slot}>
          {#if studio.visualMode === 'realistic'}
            <GearThumb block={b} selected={selSlot === b.slot} />
          {:else}
            <span class="face"><Icon name={m.icon} size={36} stroke={1.9} /></span>
          {/if}
          <span class="label">{b.name}</span>
        </button>
        <!-- power & favorite toggles on hover/focus at top-left -->
        <div class="badges">
          <button class="badge power" class:on={b.on} onclick={() => studio.toggle(b.slot)}
                  title={b.on ? t('grid.turn_off') : t('grid.turn_on')}
                  aria-label="{b.on ? t('grid.turn_off') : t('grid.turn_on')}: {b.name}" aria-pressed={!b.on}>
            <Icon name="power" size={14} stroke={2.6} />
          </button>
          {#if studio.canFavorites && b.kind !== 'routing' && b.kind !== 'missing'}
            <button class="badge fav" onclick={() => void studio.saveFavorite(b.slot)}
                    title={t('fav.save_block_title')} aria-label="{t('fav.save_block_title')}: {b.name}">
              <Icon name="star" size={13} stroke={2.2} />
            </button>
          {/if}
        </div>
        <!-- always-accessible + (add module to the right) and trash (delete block) right beside each block -->
        <div class="side-actions" class:selected={selSlot === b.slot}>
          <button class="side-btn add" disabled={chainFull} onclick={() => void studio.insertAfter(b.cell)}
                  title={chainFull ? t('store.chain_full') : t('grid.add_after', { name: b.name })}
                  aria-label={t('grid.add_after', { name: b.name })}>
            <Icon name="plus" size={13} stroke={2.6} />
          </button>
          <button class="side-btn remove" onclick={() => void studio.remove(b.slot)}
                  title={t('params.remove_title')} aria-label="{t('common.remove')}: {b.name}">
            <Icon name="trash" size={13} stroke={2.2} />
          </button>
        </div>
      </div>
    {/each}

    {#if insertTarget}
      <div class="insert-bar" aria-hidden="true"
           style:left="{X0 + insertTarget.col * PITCH}px"
           style:top="{insertTarget.row === 0 ? Y1 : Y2}px"></div>
    {/if}

    {#if route.mode !== 0 && !dualSeparateIn}
      <button type="button" class="joint" class:selected={selJoint === 'split'} class:dragging={drag?.which === 'split'}
              style:left="{xs - 9}px" style:top="{Y1 - 9}px"
              aria-label={t('grid.split')} title={t('grid.split_title')}
              onpointerdown={(e) => jointDown(e, 'split')} onpointermove={jointMove} onpointerup={jointUp}
              onpointercancel={() => (drag = null)} onlostpointercapture={() => (drag = null)}
              onkeydown={(e) => jointKey(e, 'split')}
              onclick={() => studio.select({ kind: 'joint', which: 'split' })}></button>
      {#if route.mode === 1}
        <button type="button" class="joint" class:selected={selJoint === 'merge'} class:dragging={drag?.which === 'merge'}
                style:left="{xm - 9}px" style:top="{Y1 - 9}px"
                aria-label={t('grid.merge')} title={t('grid.merge_title')}
                onpointerdown={(e) => jointDown(e, 'merge')} onpointermove={jointMove} onpointerup={jointUp}
                onpointercancel={() => (drag = null)} onlostpointercapture={() => (drag = null)}
                onkeydown={(e) => jointKey(e, 'merge')}
                onclick={() => studio.select({ kind: 'joint', which: 'merge' })}></button>
      {/if}
      <span class="lane" style:left="{xs + 12}px" style:top="{Y1 - 66}px">{t('grid.path_a')}</span>
      <span class="lane" style:left="{X0 + 12}px" style:top="{Y2 - 66}px">{t('grid.path_b')}</span>
    {/if}
    </div>
  </div>

  <!-- Zoom In / Out slider bar pinned on the right side of the signal chain area -->
  <div class="zoom-bar" role="group" aria-label={t('grid.zoom_aria')}>
    <button type="button" class="z-btn" disabled={studio.gridZoom <= 0.5}
            onclick={() => nudgeZoom(-0.1)} title={t('grid.zoom_out')} aria-label={t('grid.zoom_out')}>−</button>
    <input type="range" class="z-slider" min="0.5" max="1.8" step="0.05"
           value={studio.gridZoom}
           oninput={(e) => studio.setGridZoom(Number(e.currentTarget.value))}
           aria-label={t('grid.zoom_aria')} />
    <button type="button" class="z-btn" disabled={studio.gridZoom >= 1.8}
            onclick={() => nudgeZoom(0.1)} title={t('grid.zoom_in')} aria-label={t('grid.zoom_in')}>+</button>
    <button type="button" class="z-pct" class:custom={zoomPct !== 100}
            onclick={() => studio.setGridZoom(1)} title={t('grid.zoom_reset')}>
      {zoomPct}%
    </button>
  </div>

  {#if studio.copiedEffect}
    <div class="clip-pill" title="Efeito na área de transferência — clique com o botão direito em qualquer bloco ou slot vazio para colar">
      <svg width="13" height="13" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><rect x="9" y="9" width="13" height="13" rx="2"/><path d="M5 15H4a2 2 0 0 1-2-2V4a2 2 0 0 1 2-2h9a2 2 0 0 1 2 2v1"/></svg>
      <span class="clip-name">Copiado: <strong>{studio.copiedEffect.name}</strong></span>
      <button type="button" class="clip-clear" onclick={() => (studio.copiedEffect = null)} title="Limpar cópia" aria-label="Limpar cópia">×</button>
    </div>
  {/if}

  {#if ctxMenu}
    <div class="ctx-menu" role="menu" style:left="{ctxMenu.x}px" style:top="{ctxMenu.y}px">
      {#if ctxMenu.kind === 'block'}
        {@const b = ctxMenu.block}
        {@const m = menuInfo(b.menu)}
        <div class="ctx-head">
          <span class="ctx-dot" style:background={m.color}></span>
          <span class="ctx-title">{b.name}</span>
        </div>
        <button type="button" class="ctx-item" role="menuitem" disabled={b.kind === 'missing'}
                onclick={() => { const slot = b.slot; closeCtxMenu(); void studio.copyBlock(slot); }}>
          <svg width="14" height="14" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><rect x="9" y="9" width="13" height="13" rx="2"/><path d="M5 15H4a2 2 0 0 1-2-2V4a2 2 0 0 1 2-2h9a2 2 0 0 1 2 2v1"/></svg>
          <span>Copiar efeito</span>
        </button>
        {#if studio.canFavorites && b.kind !== 'routing' && b.kind !== 'missing'}
          <button type="button" class="ctx-item" role="menuitem"
                  onclick={() => { const slot = b.slot; closeCtxMenu(); void studio.saveFavorite(slot); }}>
            <Icon name="star" size={14} stroke={2.1} />
            <span>{t('fav.save_block_title')}</span>
          </button>
        {/if}
        {#if studio.copiedEffect}
          <button type="button" class="ctx-item accent" role="menuitem"
                  onclick={() => { const slot = b.slot; closeCtxMenu(); void studio.pasteEffect({ kind: 'block', slot }); }}>
            <svg width="14" height="14" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M16 4h2a2 2 0 0 1 2 2v14a2 2 0 0 1-2 2H6a2 2 0 0 1-2-2V6a2 2 0 0 1 2-2h2"/><rect x="8" y="2" width="8" height="4" rx="1"/></svg>
            <span class="ctx-ellipsis">Colar "{studio.copiedEffect.name}"</span>
          </button>
        {/if}
        <div class="ctx-sep"></div>
        <button type="button" class="ctx-item" role="menuitem"
                onclick={() => { const slot = b.slot; closeCtxMenu(); void studio.toggle(slot); }}>
          <Icon name="power" size={14} stroke={2.2} />
          <span>{b.on ? t('grid.turn_off') : t('grid.turn_on')}</span>
        </button>
        <button type="button" class="ctx-item danger" role="menuitem"
                onclick={() => { const slot = b.slot; closeCtxMenu(); void studio.remove(slot); }}>
          <Icon name="trash" size={14} stroke={2.1} />
          <span>{t('common.remove')}</span>
        </button>
      {:else}
        {@const cell = ctxMenu.cell}
        {#if studio.copiedEffect}
          <button type="button" class="ctx-item accent" role="menuitem" disabled={chainFull}
                  onclick={() => { const c = cell; closeCtxMenu(); void studio.pasteEffect({ kind: 'cell', cell: c }); }}>
            <svg width="14" height="14" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M16 4h2a2 2 0 0 1 2 2v14a2 2 0 0 1-2 2H6a2 2 0 0 1-2-2V6a2 2 0 0 1 2-2h2"/><rect x="8" y="2" width="8" height="4" rx="1"/></svg>
            <span class="ctx-ellipsis">Colar "{studio.copiedEffect.name}" aqui</span>
          </button>
        {:else}
          <div class="ctx-empty-hint">Copie um efeito primeiro (botão direito)</div>
        {/if}
        <button type="button" class="ctx-item" role="menuitem"
                onclick={() => { const c = cell; closeCtxMenu(); void studio.select({ kind: 'cell', cell: c }); }}>
          <Icon name="plus" size={14} stroke={2.2} />
          <span>Escolher da biblioteca</span>
        </button>
      {/if}
    </div>
  {/if}
</div>

<style>
  .fit {
    position: relative;
    flex: 1;
    min-height: 0;
    display: flex;
    overflow: hidden;
  }
  .fit.realistic-stage {
    background: var(--stage-bg);
    box-shadow: var(--stage-shadow);
  }
  .fit.realistic-stage .wires path {
    stroke: var(--stage-wire);
    stroke-width: 3.2;
    filter: drop-shadow(0 2px 3px rgba(0, 0, 0, 0.35));
  }
  .fit.realistic-stage .label {
    padding: 2px 7px;
    width: auto;
    max-width: 118px;
    border-radius: 4px;
    background: var(--label-pill-bg);
    border: 1px solid var(--label-pill-border);
    box-shadow: 0 2px 6px rgba(0, 0, 0, 0.25);
    font-size: 13px;
  }
  .fit.realistic-stage .block.selected .label {
    border-color: var(--c);
    color: var(--text);
  }
  .canvas {
    flex: 1;
    min-width: 0;
    min-height: 0;
    display: flex;
    align-items: center;
    justify-content: center;
    overflow: hidden;
  }
  .canvas.zoomed {
    overflow: auto;
  }
  .stage {
    position: relative;
    flex: none;
    transform-origin: center;
  }

  /* Zoom In / Out pill on the right side of the chain area */
  .zoom-bar {
    position: absolute;
    right: 16px;
    bottom: 12px;
    z-index: 8;
    display: inline-flex;
    align-items: center;
    gap: 6px;
    height: 32px;
    padding: 0 8px;
    border-radius: 999px;
    background: var(--hud-bg);
    border: 1px solid var(--card-border);
    backdrop-filter: blur(6px);
    box-shadow: 0 4px 14px rgba(0, 0, 0, 0.25);
  }
  .z-btn {
    width: 22px;
    height: 22px;
    display: grid;
    place-items: center;
    border-radius: 50%;
    font: 700 15px/1 var(--f-value);
    color: var(--label);
    transition: background 0.12s, color 0.12s;
  }
  .z-btn:hover:not(:disabled) {
    background: var(--raised);
    color: var(--text);
  }
  .z-btn:disabled { opacity: 0.3; cursor: default; }
  .z-slider {
    width: 92px;
    height: 4px;
    margin: 0 2px;
    appearance: none;
    -webkit-appearance: none;
    background: var(--track);
    border-radius: 99px;
    outline: none;
    cursor: pointer;
  }
  .z-slider::-webkit-slider-thumb {
    -webkit-appearance: none;
    width: 13px;
    height: 13px;
    border-radius: 50%;
    background: var(--accent);
    border: 2px solid var(--bg);
    box-shadow: 0 1px 4px rgba(0, 0, 0, 0.65);
    transition: transform 0.1s;
  }
  .z-slider::-webkit-slider-thumb:hover { transform: scale(1.15); }
  .z-pct {
    min-width: 38px;
    height: 22px;
    padding: 0 5px;
    border-radius: 5px;
    font: 500 11.5px/1 var(--f-value);
    color: var(--label);
    text-align: center;
    transition: background 0.12s, color 0.12s;
  }
  .z-pct:hover { background: var(--raised); color: var(--text); }
  .z-pct.custom { color: var(--accent); }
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
    transition: left 0.4s var(--ease-out), top 0.4s var(--ease-out), opacity 0.15s;
  }
  .spot.dragging { opacity: 0.42; }
  .block { position: absolute; inset: 0; }

  /* glowing cyan bar shown between two blocks while dragging to insert */
  .insert-bar {
    position: absolute;
    width: 4px;
    height: 92px;
    transform: translate(-50%, -50%);
    border-radius: 99px;
    background: var(--accent);
    box-shadow: 0 0 14px rgba(56, 189, 248, 0.85), 0 0 4px var(--accent);
    pointer-events: none;
    z-index: 6;
  }
  .insert-bar::before,
  .insert-bar::after {
    content: '';
    position: absolute;
    left: 50%;
    width: 10px;
    height: 10px;
    border-radius: 50%;
    background: var(--accent);
    transform: translateX(-50%);
    box-shadow: 0 0 8px rgba(56, 189, 248, 0.7);
  }
  .insert-bar::before { top: -4px; }
  .insert-bar::after { bottom: -4px; }

  /* power toggle over the block's top-left corner, shown while it is pointed at */
  .badges {
    position: absolute;
    top: -10px;
    left: -10px;
    display: flex;
    gap: 4px;
    z-index: 3;
    opacity: 0;
    transform: translateY(3px);
    pointer-events: none;
    transition: opacity 0.15s, transform 0.15s var(--ease-out);
  }
  .spot:hover .badges, .spot:focus-within .badges { opacity: 1; transform: none; pointer-events: auto; }
  .badge {
    display: grid;
    place-items: center;
    width: 24px;
    height: 24px;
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

  /* + and trash buttons right beside each block, straddling the signal wire */
  .side-actions {
    position: absolute;
    left: calc(100% + 4px);
    top: 8px;
    bottom: 8px;
    width: 24px;
    display: flex;
    flex-direction: column;
    justify-content: space-between;
    align-items: center;
    z-index: 3;
    opacity: 0.84;
    pointer-events: none;
    transition: opacity 0.15s;
  }
  .spot:hover .side-actions,
  .spot:focus-within .side-actions,
  .side-actions.selected {
    opacity: 1;
  }
  .side-btn {
    width: 23px;
    height: 23px;
    display: grid;
    place-items: center;
    border-radius: 50%;
    background: var(--surface);
    border: 1px solid var(--border-off);
    color: #a8a59e;
    pointer-events: auto;
    box-shadow: 0 2px 6px rgba(0, 0, 0, 0.45);
    transition: color 0.14s, border-color 0.14s, background 0.14s, transform 0.1s;
  }
  .side-btn:active:not(:disabled) { transform: scale(0.92); }
  .side-btn.add:hover:not(:disabled) {
    color: var(--accent-ink);
    background: var(--accent);
    border-color: var(--accent);
  }
  .side-btn.add:disabled {
    opacity: 0.3;
    cursor: default;
  }
  .side-btn.remove:hover {
    color: var(--error);
    border-color: var(--error);
    background: #2a1212;
  }
  /* an empty place: a dot on the wire at rest, a dashed slot with a plus when pointed at, chosen or dropped on */
  .pill.dual-out, .pill.dual-in {
    display: flex;
    flex-direction: column;
    align-items: center;
    justify-content: center;
    gap: 1px;
    min-width: 58px;
    padding: 0 6px;
    cursor: pointer;
    color: var(--text);
    border-color: var(--wire);
    transition: border-color 0.14s, background 0.14s, box-shadow 0.14s, color 0.14s;
  }
  .pill.dual-out:hover, .pill.dual-in:hover {
    border-color: var(--accent);
    background: var(--raised);
    color: #fff;
  }
  .pill.dual-out.swapped, .pill.dual-in.custom {
    border-color: rgba(56, 189, 248, 0.65);
    color: var(--accent);
  }
  .pill.dual-out.selected, .pill.dual-in.selected {
    border-color: var(--accent);
    background: rgba(56, 189, 248, 0.14);
    color: var(--accent);
    box-shadow: 0 0 0 2px rgba(56, 189, 248, 0.3);
  }
  .in-main {
    font: 700 12.5px/1.1 var(--f-display);
    letter-spacing: 0.04em;
    white-space: nowrap;
  }
  .in-sub {
    font: 600 10px/1 var(--f-value);
    color: var(--label);
    letter-spacing: 0.04em;
  }
  .pill.dual-in.selected .in-sub, .pill.dual-in.custom .in-sub {
    color: var(--accent);
  }
  .out-main {
    display: inline-flex;
    align-items: center;
    gap: 3px;
    font: 700 13px/1 var(--f-display);
  }
  .out-main i {
    font-style: normal;
    font-size: 11px;
    color: var(--accent);
  }
  .out-lvl {
    font: 600 9.5px/1 var(--f-value);
    color: var(--label);
  }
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
    background: linear-gradient(180deg, color-mix(in srgb, var(--dark) 85%, #2a3342) 0%, var(--dark) 100%);
    border: 2px solid var(--c);
    color: var(--c);
    box-shadow: 0 8px 18px rgba(0, 0, 0, 0.55), inset 0 1px 0 rgba(255, 255, 255, 0.14);
    transition: background 0.2s, border-color 0.2s, color 0.2s, box-shadow 0.2s, transform 0.15s var(--ease-out);
  }
  .face::before {
    content: '';
    position: absolute;
    top: 7px;
    left: 50%;
    transform: translateX(-50%);
    width: 26px;
    height: 3.5px;
    border-radius: 2px;
    background: var(--c);
    box-shadow: 0 0 8px var(--c);
  }
  .block:hover .face { transform: translateY(-2px); box-shadow: 0 8px 18px rgba(0, 0, 0, 0.55); }
  .block:active .face { transform: translateY(0); }
  .block:hover :global(.gear-thumb) { transform: translateY(-2px); }
  .block:active :global(.gear-thumb) { transform: translateY(0); }
  .block.over :global(.gear-thumb) { outline: 2px dashed var(--text); outline-offset: 4px; border-radius: 10px; }
  .block.selected .face {
    background: var(--dark);
    border-width: 2px;
    outline: 2px solid var(--accent);
    outline-offset: 3px;
    box-shadow: 0 0 18px rgba(56, 189, 248, 0.22);
  }
  .block.off .face { background: var(--surface); border-color: var(--border-off); color: var(--off); }
  .block.off .face::before { background: var(--track); }
  .block.off.selected .face { background: var(--raised); outline-color: var(--accent); }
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
    z-index: 10;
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
  .joint::after {
    content: '';
    position: absolute;
    inset: -7px;
  }
  .joint.dragging { transition: background 0.15s; }
  .joint:hover { background: rgba(56, 189, 248, 0.22); }
  .joint.selected { background: var(--accent); }
  .lane {
    position: absolute;
    font: 600 11px/1 var(--f-display);
    letter-spacing: 0.1em;
    color: var(--dim);
  }

  /* Right-click context menu (copy / paste effect with parameters) */
  .ctx-menu {
    position: fixed;
    z-index: 60;
    min-width: 216px;
    max-width: 268px;
    padding: 5px;
    border-radius: 10px;
    background: var(--ctx-bg);
    border: 1px solid var(--card-border);
    box-shadow: var(--float-shadow);
    backdrop-filter: blur(10px);
    display: flex;
    flex-direction: column;
    gap: 2px;
  }
  .ctx-head {
    display: flex;
    align-items: center;
    gap: 8px;
    padding: 6px 9px 7px;
    border-bottom: 1px solid rgba(255, 255, 255, 0.07);
    margin-bottom: 2px;
  }
  .ctx-dot {
    width: 8px;
    height: 8px;
    border-radius: 50%;
    flex: none;
  }
  .ctx-title {
    font: 600 12.5px/1.2 var(--f-display);
    color: var(--text);
    white-space: nowrap;
    overflow: hidden;
    text-overflow: ellipsis;
  }
  .ctx-item {
    display: flex;
    align-items: center;
    gap: 9px;
    width: 100%;
    padding: 8px 10px;
    border-radius: 7px;
    font: 500 12.5px/1.2 var(--f-body);
    color: var(--text);
    text-align: left;
    transition: background 0.12s, color 0.12s;
  }
  .ctx-item:hover:not(:disabled) {
    background: rgba(255, 255, 255, 0.08);
  }
  .ctx-item.accent {
    color: var(--accent);
  }
  .ctx-item.accent:hover:not(:disabled) {
    background: rgba(56, 189, 248, 0.14);
  }
  .ctx-item.danger {
    color: #f87171;
  }
  .ctx-item.danger:hover:not(:disabled) {
    background: rgba(248, 113, 113, 0.14);
  }
  .ctx-item:disabled {
    opacity: 0.4;
    cursor: default;
  }
  .ctx-ellipsis {
    white-space: nowrap;
    overflow: hidden;
    text-overflow: ellipsis;
  }
  .ctx-sep {
    height: 1px;
    background: rgba(255, 255, 255, 0.08);
    margin: 3px 6px;
  }
  .ctx-empty-hint {
    padding: 6px 10px;
    font: 500 11.5px/1.3 var(--f-body);
    color: var(--dim);
  }

  /* Floating indicator of copied effect in bottom-left of signal chain */
  .clip-pill {
    position: absolute;
    left: 16px;
    bottom: 12px;
    z-index: 8;
    display: inline-flex;
    align-items: center;
    gap: 7px;
    height: 30px;
    padding: 0 8px 0 11px;
    border-radius: 999px;
    background: var(--clip-bg);
    border: 1px solid color-mix(in srgb, var(--accent) 45%, transparent);
    color: var(--accent);
    font: 500 12px/1 var(--f-body);
    box-shadow: 0 4px 14px rgba(0, 0, 0, 0.45);
    backdrop-filter: blur(6px);
  }
  .clip-name {
    color: var(--label);
    max-width: 220px;
    white-space: nowrap;
    overflow: hidden;
    text-overflow: ellipsis;
  }
  .clip-name strong {
    color: var(--text);
    font-weight: 600;
  }
  .clip-clear {
    width: 20px;
    height: 20px;
    border-radius: 50%;
    display: grid;
    place-items: center;
    font: 700 14px/1 var(--f-value);
    color: var(--label);
    transition: background 0.12s, color 0.12s;
  }
  .clip-clear:hover {
    background: rgba(255, 255, 255, 0.1);
    color: var(--text);
  }
</style>
