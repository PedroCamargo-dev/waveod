<script lang="ts">
  // Photorealistic, ultra-responsive 3D hardware rotary knob & graphic EQ fader for Realistic Pedalboard mode.
  // Features 60fps zero-lag pointer tracking, fixed overhead lighting (shadows & spun-metal reflections stay
  // anchored to the studio light while the physical skirt & pointer rotate!), bipolar 12-o'clock arc support,
  // Shift fine-tuning, scroll wheel, double-click reset, direct numeric entry, and Scene (C) automation toggle.
  import type { Param } from '../lib/types';
  import type { KnobStyle } from '../lib/gear';
  import { fraction } from '../lib/format';
  import { floating, moveFocus } from '../lib/floating';
  import { t } from '../lib/i18n.svelte';

  let {
    param,
    style = 'modern',
    accent = '#f2af48',
    ink = '#f1ede6',
    inkDim = '#9a958d',
    slider = false,
    compact = false,
    dimmed = false,
    onchange,
    onreset,
    onhold,
    onscene,
  }: {
    param: Param;
    style?: KnobStyle;
    accent?: string;
    ink?: string;
    inkDim?: string;
    slider?: boolean;
    compact?: boolean;
    dimmed?: boolean;
    onchange: (value: number) => void;
    onreset: () => void;
    onhold: (held: boolean) => void;
    onscene?: () => void;
  } = $props();

  const listed = $derived(param.options.length > 0);
  let open = $state(false);
  let held = $state(false);
  let liveVal = $state<number | null>(null);
  let editing = $state(false);
  let editText = $state('');
  let editAnchor = $state<HTMLButtonElement>();

  const frac = $derived.by(() => {
    if (held && liveVal !== null && !listed && param.max > param.min) {
      return Math.min(1, Math.max(0, (liveVal - param.min) / (param.max - param.min)));
    }
    return Math.min(1, Math.max(0, fraction(param)));
  });
  const angle = $derived(-135 + 270 * frac);
  const bipolar = $derived(!listed && param.min < 0 && param.max > 0 && Math.abs(param.min) === Math.abs(param.max));

  function openEdit() {
    if (listed) return;
    const decimals = param.step > 0 && param.step < 1 ? Math.min(2, Math.ceil(-Math.log10(param.step) - 1e-9)) : 0;
    editText = decimals > 0 ? param.value.toFixed(decimals) : String(Math.round(param.value));
    editing = true;
  }
  function closeEdit(refocus = false) {
    editing = false;
    if (refocus) editAnchor?.focus();
  }
  function commitEdit() {
    const raw = editText.trim().replace(',', '.');
    const parsed = Number(raw);
    if (raw !== '' && Number.isFinite(parsed)) onchange(parsed);
    closeEdit(true);
  }
  function editKey(e: KeyboardEvent) {
    if (e.key === 'Enter') {
      e.preventDefault();
      e.stopPropagation();
      commitEdit();
    } else if (e.key === 'Escape') {
      e.preventDefault();
      e.stopPropagation();
      closeEdit(true);
    }
  }
  function takeFocus(node: HTMLInputElement) {
    requestAnimationFrame(() => { node.focus(); node.select(); });
  }

  const rangeText = $derived.by(() => {
    const decimals = param.step > 0 && param.step < 1 ? Math.min(2, Math.ceil(-Math.log10(param.step) - 1e-9)) : 0;
    const lo = decimals > 0 ? param.min.toFixed(decimals) : String(Math.round(param.min));
    const hi = decimals > 0 ? param.max.toFixed(decimals) : String(Math.round(param.max));
    const unitStr = param.text.replace(/^[-+]?[\d.,]+\s*/, '').trim();
    return unitStr && unitStr !== param.text ? `${lo} – ${hi} ${unitStr}` : `${lo} – ${hi}`;
  });

  const unit = $derived(listed ? 1 : param.step > 0 ? param.step : (param.max - param.min) / 100);

  let startX = 0, startY = 0, startV = 0;
  function down(e: PointerEvent) {
    if (e.button !== 0) return;
    (e.currentTarget as Element).setPointerCapture(e.pointerId);
    startX = e.clientX;
    startY = e.clientY;
    startV = param.value;
    liveVal = param.value;
    held = true;
    onhold(true);
  }
  function move(e: PointerEvent) {
    if (!held) return;
    const dy = (startY - e.clientY) + (slider ? 0 : (e.clientX - startX) * 0.32);
    const span = param.max - param.min;
    const scale = slider ? (e.shiftKey ? 340 : 80) : (e.shiftKey ? 760 : 132);
    if (listed) {
      const v = startV + Math.round(dy / 14);
      liveVal = v;
      onchange(v);
    } else {
      const raw = Math.max(param.min, Math.min(param.max, startV + (dy / scale) * span));
      liveVal = raw;
      onchange(raw);
    }
  }
  function up(e: PointerEvent) {
    if (!held) return;
    const el = e.currentTarget as Element;
    if (el.hasPointerCapture(e.pointerId)) el.releasePointerCapture(e.pointerId);
    held = false;
    liveVal = null;
    onhold(false);
  }
  function wheel(e: WheelEvent) {
    e.preventDefault();
    const span = param.max - param.min;
    const coarse = !listed && span / unit > 200 ? span / 100 : unit;
    onchange(param.value + (e.deltaY < 0 ? 1 : -1) * (e.shiftKey ? unit : coarse));
  }
  function key(e: KeyboardEvent) {
    const d = e.key === 'ArrowUp' || e.key === 'ArrowRight' ? 1 : e.key === 'ArrowDown' || e.key === 'ArrowLeft' ? -1 : 0;
    if (d) {
      e.preventDefault();
      onchange(param.value + d * unit * (e.shiftKey ? 10 : 1));
    }
  }

  let anchor = $state<HTMLButtonElement>();
  function pick(i: number) {
    onchange(param.min + i);
    close();
  }
  function close(refocus = false) {
    open = false;
    if (refocus) anchor?.focus();
  }
  function focusCurrent(list: HTMLElement) {
    const cur = list.querySelector<HTMLElement>('button.current') ?? list.querySelector<HTMLElement>('button');
    cur?.focus({ preventScroll: true });
    cur?.scrollIntoView({ block: 'center' });
  }
  function listKey(e: KeyboardEvent) {
    if (e.key === 'Escape') {
      e.stopPropagation();
      close(true);
    } else if (e.key === 'Tab') {
      close();
    } else {
      moveFocus(e.currentTarget as HTMLElement, e);
    }
  }

  const TICKS = [...Array(11).keys()].map((i) => {
    const deg = -135 + i * 27;
    const a = deg * (Math.PI / 180);
    return {
      deg,
      x1: 40 + 32.5 * Math.sin(a),
      y1: 40 - 32.5 * Math.cos(a),
      x2: 40 + 36.8 * Math.sin(a),
      y2: 40 - 36.8 * Math.cos(a),
      major: i === 0 || i === 5 || i === 10,
    };
  });

  function arcPt(deg: number, r = 36) {
    const rad = (deg * Math.PI) / 180;
    return [40 + r * Math.sin(rad), 40 - r * Math.cos(rad)];
  }
  function ledArc(a0: number, a1: number) {
    if (Math.abs(a1 - a0) < 0.8) return '';
    const lo = Math.min(a0, a1);
    const hi = Math.max(a0, a1);
    const [x0, y0] = arcPt(lo);
    const [x1, y1] = arcPt(hi);
    return `M${x0.toFixed(1)} ${y0.toFixed(1)}A36 36 0 ${hi - lo > 180 ? 1 : 0} 1 ${x1.toFixed(1)} ${y1.toFixed(1)}`;
  }

  const activeArc = $derived(bipolar ? ledArc(0, angle) : ledArc(-135, angle));
</script>

<div class="gknob" class:held class:slider class:compact class:dimmed
     style:--ink={ink} style:--ink-dim={inkDim} style:--acc={accent}>
  <span class="label" title={param.name}>{param.name}</span>

  {#if slider}
    <div class="fader-wrap">
      <div class="fader" role="slider" tabindex="0" aria-label={param.name} aria-valuetext={param.text}
           aria-valuemin={param.min} aria-valuemax={param.max} aria-valuenow={param.value}
           onpointerdown={down} onpointermove={move} onpointerup={up} onpointercancel={up}
           ondblclick={onreset} onwheel={wheel} onkeydown={key}>
        <div class="fader-ticks" aria-hidden="true">
          <span></span><span></span><span class="mid"></span><span></span><span></span>
        </div>
        <div class="fader-track">
          {#if bipolar}
            <div class="fader-fill-bi"
                 style:bottom="{Math.min(50, frac * 100)}%"
                 style:height="{Math.abs(frac * 100 - 50)}%"></div>
          {:else}
            <div class="fader-fill" style:height="{frac * 100}%"></div>
          {/if}
        </div>
        <div class="fader-cap" style:bottom="calc({frac * 100}% - 8px)">
          <span class="fader-line"></span>
        </div>
      </div>
      {#if onscene}
        <button class="scene" class:on={param.scene} aria-pressed={param.scene} onclick={onscene}
                onpointerdown={(e) => e.stopPropagation()}
                title={param.scene ? t('params.scene_on_title') : t('params.scene_off_title')}>C</button>
      {/if}
    </div>
  {:else}
    <div class="dial-wrap">
      <div class="dial style-{style}" role="slider" tabindex="0" aria-label={param.name} aria-valuetext={param.text}
           aria-valuemin={param.min} aria-valuemax={param.max} aria-valuenow={param.value}
           onpointerdown={down} onpointermove={move} onpointerup={up} onpointercancel={up}
           ondblclick={onreset} onwheel={wheel} onkeydown={key}>
        <svg class="ticks" viewBox="0 0 80 80" aria-hidden="true">
          <path d={ledArc(-135, 135)} fill="none" stroke="rgba(0,0,0,0.42)" stroke-width="2.8" stroke-linecap="round" />
          {#if activeArc}
            <path d={activeArc} class="led-arc" fill="none" stroke={accent} stroke-width="2.9" stroke-linecap="round" />
          {/if}
          {#each TICKS as tk, i (i)}
            {@const lit = bipolar ? (angle >= 0 ? tk.deg >= 0 && tk.deg <= angle + 1 : tk.deg <= 0 && tk.deg >= angle - 1) : tk.deg <= angle + 1}
            <line x1={tk.x1} y1={tk.y1} x2={tk.x2} y2={tk.y2}
                  stroke={lit && !dimmed ? accent : inkDim}
                  stroke-width={tk.major ? 1.9 : 1.15} stroke-linecap="round"
                  opacity={lit && !dimmed ? 0.95 : tk.major ? 0.8 : 0.45} />
          {/each}
        </svg>

        <!-- Stationary 3D shadow well (never spins upside-down!) -->
        <div class="cap-well" class:pointer-shape={style === 'chicken' || style === 'oxblood'}>
          <!-- Rotating physical knob rotor -->
          <div class="cap-rotor" style:transform="rotate({angle}deg)">
            {#if style === 'chicken'}
              <div class="chicken-wing"></div>
              <div class="chicken-body"></div>
              <div class="chicken-nose"></div>
              <span class="chicken-pin"></span>
            {:else if style === 'oxblood'}
              <div class="oxblood-skirt"></div>
              <div class="oxblood-body">
                <span class="oxblood-line"></span>
              </div>
            {:else if style === 'fender'}
              <div class="fender-skirt">
                <span class="fn n1">2</span>
                <span class="fn n2">5</span>
                <span class="fn n3">8</span>
              </div>
              <div class="cap-top" style:transform="rotate({-angle}deg)"></div>
              <span class="pointer"></span>
            {:else}
              <div class="cap-skirt"></div>
              <!-- Spun metal sheen counter-rotates so overhead studio light stays realistic -->
              <div class="cap-top" style:transform="rotate({-angle}deg)"></div>
              <span class="pointer"></span>
            {/if}
          </div>
        </div>
      </div>

      {#if onscene}
        <button class="scene" class:on={param.scene} aria-pressed={param.scene} onclick={onscene}
                onpointerdown={(e) => e.stopPropagation()}
                title={param.scene ? t('params.scene_on_title') : t('params.scene_off_title')}>C</button>
      {/if}
    </div>
  {/if}

  {#if listed}
    <button class="readout listed" bind:this={anchor} onclick={() => (open = !open)}
            aria-haspopup="listbox" aria-expanded={open} title={param.text}>
      {param.text}
    </button>
    {#if open && anchor}
      <!-- svelte-ignore a11y_no_noninteractive_element_interactions -->
      <ul class="options" role="listbox" aria-label={param.name} onkeydown={listKey}
          use:floating={{ anchor, onclose: () => close() }} use:focusCurrent>
        {#each param.options as o, i (i)}
          {#if o}
            {@const isCur = Math.round(param.value - param.min) === i}
            <li role="option" aria-selected={isCur}>
              <button class:current={isCur} onclick={() => pick(i)} style:--c={accent}>{o}</button>
            </li>
          {/if}
        {/each}
      </ul>
    {/if}
  {:else}
    <button type="button" class="readout editable" class:active={held} bind:this={editAnchor}
            ondblclick={openEdit} title={t('params.edit_value_title')}
            aria-label="{param.name}: {param.text}">
      {param.text}
    </button>
    {#if editing && editAnchor}
      <div class="val-editor" role="dialog" aria-label={t('params.edit_value_aria', { name: param.name })}
           use:floating={{ anchor: editAnchor, onclose: () => closeEdit() }}>
        <div class="val-head">
          <b>{param.name}</b>
          <span>{rangeText}</span>
        </div>
        <div class="val-row">
          <input type="text" inputmode="decimal" bind:value={editText} use:takeFocus onkeydown={editKey}
                 aria-label={t('params.edit_value_aria', { name: param.name })} spellcheck="false" />
          <button type="button" class="val-ok" onclick={commitEdit}>{t('params.edit_value_apply')}</button>
        </div>
      </div>
    {/if}
  {/if}
</div>

<style>
  .gknob {
    position: relative;
    display: flex;
    flex-direction: column;
    align-items: center;
    gap: 3px;
    width: 92px;
    flex: none;
    user-select: none;
  }
  .gknob.slider { width: 68px; }
  .gknob.dimmed { opacity: 0.72; }

  .label {
    font: 700 11.5px/1.15 var(--f-display);
    letter-spacing: 0.06em;
    text-transform: uppercase;
    color: var(--ink);
    max-width: 100%;
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
    text-shadow: 0 1px 1px rgba(0, 0, 0, 0.25);
    transition: color 0.12s;
  }
  .held .label { color: var(--acc); }

  .dial-wrap, .fader-wrap {
    position: relative;
    display: grid;
    place-items: center;
  }

  .dial {
    position: relative;
    width: 76px;
    height: 76px;
    display: grid;
    place-items: center;
    cursor: grab;
    touch-action: none;
    border-radius: 50%;
  }
  .held .dial { cursor: grabbing; }

  .ticks {
    position: absolute;
    inset: 0;
    width: 100%;
    height: 100%;
    pointer-events: none;
  }
  .led-arc {
    filter: drop-shadow(0 0 4px var(--acc));
    opacity: 0.96;
  }
  .dimmed .led-arc { opacity: 0.35; filter: none; }

  /* Stationary shadow well */
  .cap-well {
    position: relative;
    width: 54px;
    height: 54px;
    border-radius: 50%;
    display: grid;
    place-items: center;
    box-shadow:
      0 9px 16px rgba(0, 0, 0, 0.72),
      0 2px 4px rgba(0, 0, 0, 0.6),
      0 0 0 1px rgba(0, 0, 0, 0.55);
    transition: box-shadow 0.14s, transform 0.1s;
  }
  .cap-well.pointer-shape {
    box-shadow: none;
    filter: drop-shadow(0 6px 8px rgba(0, 0, 0, 0.68));
  }
  .dial:hover .cap-well:not(.pointer-shape) {
    box-shadow:
      0 10px 18px rgba(0, 0, 0, 0.78),
      0 0 0 1.5px rgba(255, 255, 255, 0.24);
  }
  .held .cap-well:not(.pointer-shape) {
    transform: scale(1.03);
    box-shadow:
      0 6px 16px rgba(0, 0, 0, 0.85),
      0 0 0 2px var(--acc),
      0 0 14px color-mix(in srgb, var(--acc) 52%, transparent);
  }
  .held .cap-well.pointer-shape {
    transform: scale(1.04);
    filter: drop-shadow(0 0 7px color-mix(in srgb, var(--acc) 60%, transparent)) drop-shadow(0 6px 8px rgba(0, 0, 0, 0.72));
  }

  .cap-rotor {
    position: relative;
    width: 100%;
    height: 100%;
    border-radius: 50%;
    display: grid;
    place-items: center;
    will-change: transform;
  }
  .cap-skirt {
    position: absolute;
    inset: 0;
    border-radius: 50%;
  }
  .cap-top {
    position: relative;
    width: 38px;
    height: 38px;
    border-radius: 50%;
    pointer-events: none;
  }
  .pointer {
    position: absolute;
    top: 4px;
    left: 50%;
    width: 3px;
    height: 15px;
    transform: translateX(-50%);
    border-radius: 2px;
    background: #ffffff;
    z-index: 2;
  }

  /* ---- 1. Marshall Gold-Cap Knurled ---- */
  .style-marshall .cap-skirt {
    background: repeating-conic-gradient(from 0deg, #161618 0deg 10deg, #2f3036 10deg 20deg);
    border: 1.5px solid #0e0e10;
  }
  .style-marshall .cap-top {
    width: 38px;
    height: 38px;
    background:
      conic-gradient(from 210deg, #cba248, #fae39c 18%, #b88c32 38%, #8f691e 54%, #f5da87 72%, #b58930 90%, #cba248),
      radial-gradient(circle at 35% 30%, rgba(255,255,255,0.45), transparent 60%);
    border: 1px solid rgba(90, 62, 12, 0.75);
    box-shadow: inset 0 1px 2px rgba(255, 255, 255, 0.65);
  }
  .style-marshall .pointer {
    background: #140f04;
    width: 2.8px;
    height: 15px;
    top: 3px;
    box-shadow: 0 0 1px rgba(255, 255, 255, 0.5);
  }

  /* ---- 2. Fender Numbered Skirted Witch-Hat ---- */
  .fender-skirt {
    position: absolute;
    inset: 0;
    border-radius: 50%;
    background: radial-gradient(circle at 40% 35%, #2b2e34 0%, #101215 78%);
    border: 1.5px solid #3c404a;
  }
  .fender-skirt .fn {
    position: absolute;
    font: 700 6.5px/1 var(--f-value);
    color: rgba(255, 255, 255, 0.62);
    pointer-events: none;
  }
  .fender-skirt .n1 { bottom: 4px; left: 9px; }
  .fender-skirt .n2 { top: 21px; left: 3px; }
  .fender-skirt .n3 { top: 21px; right: 3px; }
  .style-fender .cap-top {
    width: 32px;
    height: 32px;
    background: conic-gradient(from 200deg, #9ca3af, #f8fafc 22%, #64748b 50%, #e2e8f0 78%, #9ca3af);
    border: 1.5px solid #1e2026;
  }
  .style-fender .pointer {
    background: #ffffff;
    width: 2.6px;
    height: 17px;
    top: 2px;
    box-shadow: 0 1px 2px rgba(0, 0, 0, 0.8);
  }

  /* ---- 3. Boss Fluted + Spun Silver Top ---- */
  .style-boss .cap-skirt {
    background: repeating-conic-gradient(from 0deg, #17181c 0deg 12deg, #32353d 12deg 24deg);
    border: 1.5px solid #0d0e11;
  }
  .style-boss .cap-top {
    width: 36px;
    height: 36px;
    background: conic-gradient(from 215deg, #94a3b8, #ffffff 20%, #64748b 48%, #f1f5f9 76%, #94a3b8);
    border: 1px solid #334155;
    box-shadow: inset 0 1px 2px rgba(255, 255, 255, 0.85);
  }
  .style-boss .pointer { background: #0f172a; width: 3px; height: 15px; top: 3px; }

  /* ---- 4. MXR 6-Lobe Fluted ---- */
  .style-mxr .cap-skirt {
    background: repeating-conic-gradient(from 0deg, #121215 0deg 30deg, #2d2e35 30deg 60deg);
    border: 1.5px solid #3c3d47;
  }
  .style-mxr .cap-top {
    width: 39px;
    height: 39px;
    background: radial-gradient(circle at 34% 28%, #3f414a, #16171b 82%);
    border: 1px solid #4d505c;
  }
  .style-mxr .pointer { background: #f8fafc; width: 3px; height: 16px; top: 2.5px; }

  /* ---- 5. Chrome Heavy Knurled Dome ---- */
  .style-chrome .cap-skirt {
    background: repeating-conic-gradient(from 0deg, #646b78 0deg 8deg, #d8dee9 8deg 16deg);
    border: 1px solid #2e3440;
  }
  .style-chrome .cap-top {
    width: 42px;
    height: 42px;
    background: radial-gradient(circle at 32% 26%, #ffffff 0%, #cbd5e1 38%, #64748b 78%, #334155 100%);
    box-shadow: inset 0 1px 3px #ffffff;
  }
  .style-chrome .pointer { background: #0f172a; width: 3px; height: 15px; top: 4px; }

  /* ---- 6. Vintage Cream Bakelite ---- */
  .style-cream .cap-skirt {
    background: repeating-conic-gradient(from 0deg, #bfb093 0deg 18deg, #e8dec6 18deg 36deg);
    border: 1.5px solid #8a7b5e;
  }
  .style-cream .cap-top {
    width: 40px;
    height: 40px;
    background: radial-gradient(circle at 32% 28%, #fffdf7, #dfd2b5 78%);
    border: 1px solid #b5a689;
  }
  .style-cream .pointer { background: #261c10; width: 3px; height: 16px; top: 3px; }

  /* ---- 7. Modern CNC Anodized + Glowing Slit ---- */
  .style-modern .cap-skirt {
    background: radial-gradient(circle at 35% 30%, #3a3f4b, #15181f 78%);
    border: 2px solid #4e5666;
  }
  .style-modern .cap-top {
    width: 40px;
    height: 40px;
    background: conic-gradient(from 210deg, #282c36, #454c5c 22%, #1b1e26 52%, #3a404f 80%, #282c36);
    border: 1px solid rgba(255, 255, 255, 0.12);
  }
  .style-modern .pointer {
    background: var(--acc);
    width: 3px;
    height: 16px;
    top: 3px;
    box-shadow: 0 0 7px var(--acc);
  }

  /* ---- 8. Klon Oxblood Maroon Fluted Pointer ---- */
  .oxblood-skirt {
    position: absolute;
    width: 38px;
    height: 38px;
    border-radius: 50%;
    background: radial-gradient(circle at 35% 30%, #7a211b, #380b08 82%);
    border: 1.5px solid #2b0705;
  }
  .oxblood-body {
    position: absolute;
    width: 22px;
    height: 44px;
    top: 3px;
    border-radius: 7px 7px 12px 12px;
    background: linear-gradient(90deg, #591410 0%, #992b24 46%, #450d0a 100%);
    border: 1px solid #2b0705;
    display: flex;
    justify-content: center;
  }
  .oxblood-line {
    width: 2.5px;
    height: 17px;
    margin-top: 2px;
    border-radius: 2px;
    background: #fff8eb;
  }

  /* ---- 9. Vintage Chicken-Head ---- */
  .chicken-wing {
    position: absolute;
    width: 34px;
    height: 34px;
    border-radius: 50%;
    background: radial-gradient(circle, rgba(0,0,0,0.35), transparent 72%);
  }
  .chicken-body {
    position: absolute;
    width: 22px;
    height: 42px;
    top: 5px;
    border-radius: 8px 8px 12px 12px;
    background: linear-gradient(90deg, #d8ccb0 0%, #fffdf7 46%, #b5a686 100%);
    border: 1px solid #6b5f47;
  }
  .chicken-nose {
    position: absolute;
    top: 2px;
    width: 6px;
    height: 16px;
    border-radius: 3px 3px 2px 2px;
    background: #1c1813;
  }
  .chicken-pin {
    position: relative;
    width: 8px;
    height: 8px;
    border-radius: 50%;
    background: radial-gradient(circle at 35% 35%, #fde68a, #926c24);
    border: 1px solid #45320e;
    z-index: 2;
  }

  /* ---- Vertical Graphic EQ Fader ---- */
  .fader {
    position: relative;
    width: 42px;
    height: 84px;
    display: flex;
    align-items: center;
    justify-content: center;
    cursor: ns-resize;
    touch-action: none;
    border-radius: 6px;
  }
  .fader-ticks {
    position: absolute;
    inset: 6px 4px;
    display: flex;
    flex-direction: column;
    justify-content: space-between;
    pointer-events: none;
  }
  .fader-ticks span { height: 1px; background: var(--ink-dim); opacity: 0.45; }
  .fader-ticks span.mid { height: 2px; opacity: 0.9; background: var(--acc); }
  .fader-track {
    position: relative;
    width: 6px;
    height: 72px;
    border-radius: 99px;
    background: #090b0a;
    box-shadow: inset 0 1px 4px rgba(0, 0, 0, 0.92);
    overflow: hidden;
  }
  .fader-fill {
    position: absolute;
    left: 0;
    right: 0;
    bottom: 0;
    background: var(--acc);
    opacity: 0.72;
  }
  .fader-fill-bi {
    position: absolute;
    left: 0;
    right: 0;
    background: var(--acc);
    opacity: 0.8;
  }
  .fader-cap {
    position: absolute;
    left: 50%;
    transform: translateX(-50%);
    width: 26px;
    height: 15px;
    border-radius: 3px;
    background: linear-gradient(180deg, #5c6069 0%, #262930 52%, #15171c 100%);
    border: 1px solid #727782;
    box-shadow: 0 4px 7px rgba(0, 0, 0, 0.75);
    display: grid;
    place-items: center;
    pointer-events: none;
  }
  .fader-line {
    width: 18px;
    height: 2.2px;
    border-radius: 1px;
    background: var(--acc);
    box-shadow: 0 0 5px var(--acc);
  }
  .held .fader-cap { border-color: var(--acc); }

  /* Scene C switch */
  .scene {
    position: absolute;
    top: -2px;
    right: -2px;
    width: 17px;
    height: 17px;
    border-radius: 4px;
    font: 700 10.5px/17px var(--f-display);
    text-align: center;
    color: var(--label);
    border: 1px solid var(--border-off);
    background: rgba(10, 10, 9, 0.92);
    opacity: 0;
    transition: opacity 0.15s;
  }
  .gknob:hover .scene, .scene:focus-visible { opacity: 1; }
  .scene:hover { color: var(--text); border-color: var(--accent); }
  .scene.on { opacity: 1; color: var(--accent-ink); background: var(--accent); border-color: var(--accent); }

  /* Value readout pill */
  .readout {
    font: 600 11.5px/1.25 var(--f-value);
    color: #f8f5ee;
    background: rgba(8, 10, 14, 0.72);
    border: 1px solid rgba(255, 255, 255, 0.16);
    box-shadow: inset 0 1px 2px rgba(0, 0, 0, 0.55);
    max-width: 100%;
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
    padding: 2px 7px;
    border-radius: 4px;
    transition: border-color 0.12s, background 0.12s, color 0.12s;
  }
  .readout.active {
    border-color: var(--acc);
    color: #ffffff;
    background: rgba(12, 15, 22, 0.92);
  }
  .listed { cursor: pointer; border-color: rgba(255, 255, 255, 0.28); }
  .listed:hover, .editable:hover {
    background: rgba(16, 18, 24, 0.9);
    border-color: var(--acc);
  }
  .editable { cursor: text; }

  .val-editor {
    position: fixed;
    z-index: 60;
    width: 192px;
    padding: 10px;
    display: flex;
    flex-direction: column;
    gap: 7px;
    background: var(--raised);
    border: 1px solid var(--accent);
    border-radius: var(--r-md);
    box-shadow: var(--float-shadow);
    animation: pop 0.14s var(--ease-out);
  }
  .val-head { display: flex; align-items: baseline; justify-content: space-between; gap: 6px; }
  .val-head b { font: 700 12px/1 var(--f-display); letter-spacing: 0.06em; text-transform: uppercase; color: var(--text); }
  .val-head span { font: 500 11px/1 var(--f-value); color: var(--label); }
  .val-row { display: flex; gap: 6px; }
  .val-row input {
    flex: 1;
    min-width: 0;
    height: 30px;
    padding: 0 8px;
    border-radius: var(--r-sm);
    background: var(--bg);
    border: 1px solid var(--border-off);
    outline: none;
    font: 500 14px var(--f-value);
    color: var(--text);
    user-select: text;
  }
  .val-row input:focus { border-color: var(--accent); }
  .val-ok {
    flex: none;
    height: 30px;
    padding: 0 11px;
    border-radius: var(--r-sm);
    background: var(--accent);
    color: var(--accent-ink);
    font: 700 13px/1 var(--f-display);
  }
  .val-ok:hover { background: #67d2fb; }

  /* Compact 2-row mode for dense blocks (8-12 knobs) */
  .gknob.compact { width: 78px; gap: 2px; }
  .gknob.compact .label { font-size: 10px; letter-spacing: 0.04em; }
  .gknob.compact .dial { width: 54px; height: 54px; }
  .gknob.compact .cap-well { width: 38px; height: 38px; }
  .gknob.compact .cap-top { width: 27px; height: 27px; }
  .gknob.compact .pointer { height: 11px; top: 2.5px; width: 2.4px; }
  .gknob.compact .oxblood-skirt { width: 27px; height: 27px; }
  .gknob.compact .oxblood-body { width: 16px; height: 31px; top: 2px; }
  .gknob.compact .oxblood-line { height: 12px; }
  .gknob.compact .chicken-body { width: 16px; height: 30px; top: 3px; }
  .gknob.compact .chicken-nose { height: 11px; width: 4.5px; }
  .gknob.compact .fender-skirt .fn { display: none; }
  .gknob.compact .scene { width: 15px; height: 15px; font-size: 9.5px; line-height: 15px; top: -3px; right: -3px; }
  .gknob.compact .readout { font-size: 10px; line-height: 1.15; padding: 1.5px 5px; }

  @media (max-height: 800px) {
    .gknob { width: 82px; gap: 2px; }
    .dial { width: 64px; height: 64px; }
    .cap-well { width: 44px; height: 44px; }
    .cap-top { width: 31px; height: 31px; }
    .pointer { height: 13px; }
    .fader { height: 68px; }
    .fader-track { height: 56px; }
    .readout { font-size: 11px; padding: 1.5px 6px; }
    .gknob.compact { width: 72px; gap: 1px; }
    .gknob.compact .label { font-size: 9.5px; }
    .gknob.compact .dial { width: 46px; height: 46px; }
    .gknob.compact .cap-well { width: 32px; height: 32px; }
    .gknob.compact .cap-top { width: 23px; height: 23px; }
    .gknob.compact .pointer { height: 9px; top: 2px; }
    .gknob.compact .readout { font-size: 9.5px; padding: 1px 4px; }
  }

  .options {
    position: fixed;
    z-index: 40;
    list-style: none;
    margin: 0;
    padding: 6px;
    min-width: 170px;
    max-width: 300px;
    overflow-y: auto;
    overscroll-behavior: contain;
    animation: pop 0.16s var(--ease-out);
    background: var(--raised);
    border: 1px solid var(--border-off);
    border-radius: var(--r-md);
    box-shadow: var(--float-shadow);
  }
  .options button {
    display: block;
    width: 100%;
    text-align: left;
    padding: 6px 10px;
    border-radius: var(--r-sm);
    font: 500 14px/1.3 var(--f-display);
    color: var(--text);
  }
  .options button:hover, .options button:focus-visible { background: var(--track); outline: none; }
  .options button.current { color: var(--c); background: var(--bg); }
  @keyframes pop { from { opacity: 0; } }
</style>
