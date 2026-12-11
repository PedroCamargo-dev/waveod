<script lang="ts">
  import type { ModNow, Param } from '../lib/types';
  import { fraction } from '../lib/format';
  import { floating, moveFocus } from '../lib/floating';
  import { t } from '../lib/i18n.svelte';

  let { param, color, onchange, onreset, onhold, onscene, mod = null, scenes = null, active = 0, onfill }: {
    param: Param;
    color: string;
    onchange: (value: number) => void;
    onreset: () => void;
    onhold: (held: boolean) => void;
    onscene?: () => void;             /* the scene switch (KNOBS NA CENA): a value per scene, or the preset's */
    mod?: ModNow | null;              /* a modulator moves it: the range it sweeps and where it is now */
    scenes?: number[] | null;         /* its value per scene, when they are not all alike */
    active?: number;                  /* the scene that plays */
    onfill?: () => void;              /* the active scene's value in every scene */
  } = $props();

  const SIZE = 76, R = 29, C = SIZE / 2;
  const listed = $derived(param.options.length > 0);
  /** a raw value's place on the dial, 0..1 */
  const at = (v: number) => (param.max > param.min ? Math.min(1, Math.max(0, (v - param.min) / (param.max - param.min))) : 0);
  const deg = (v: number) => -135 + 270 * at(v);
  // a synced parameter shows note divisions, not the raw values a modulator writes
  const swept = $derived(mod && !param.synced ? [deg(Math.min(mod.off, mod.on)), deg(Math.max(mod.off, mod.on))] : null);
  // a modulated parameter: the dial follows where the modulator has it now (its own value is not what plays)
  const frac = $derived(swept && mod ? at(mod.value) : Math.min(1, Math.max(0, fraction(param))));
  const angle = $derived(-135 + 270 * frac);
  /** a value as text: its option, or the number at the parameter's step */
  function valueText(v: number) {
    if (listed) return param.options[Math.round(v)] ?? String(Math.round(v));
    const step = param.step > 0 ? param.step : 0.01;
    const digits = step >= 1 ? 0 : step >= 0.1 ? 1 : 2;
    return v.toFixed(digits);
  }
  /** an arc a little outside the dial's */
  function outer(a0: number, a1: number, r = R + 5) {
    const [x0, y0] = pt(a0, r), [x1, y1] = pt(a1, r);
    return `M${x0} ${y0}A${r} ${r} 0 ${a1 - a0 > 180 ? 1 : 0} 1 ${x1} ${y1}`;
  }
  let open = $state(false);
  let held = $state(false);

  function pt(a: number, r = R) {
    const rad = (a * Math.PI) / 180;
    return [C + r * Math.sin(rad), C - r * Math.cos(rad)];
  }
  function arc(a0: number, a1: number) {
    const [x0, y0] = pt(a0), [x1, y1] = pt(a1);
    return `M${x0} ${y0}A${R} ${R} 0 ${a1 - a0 > 180 ? 1 : 0} 1 ${x1} ${y1}`;
  }

  const unit = $derived(listed ? 1 : param.step > 0 ? param.step : (param.max - param.min) / 100);

  let startY = 0, startV = 0;
  function down(e: PointerEvent) {
    if (e.button !== 0) return;
    (e.currentTarget as Element).setPointerCapture(e.pointerId);
    startY = e.clientY;
    startV = param.value;
    held = true;
    onhold(true);
  }
  function move(e: PointerEvent) {
    if (!held) return;
    const dy = startY - e.clientY;
    const span = param.max - param.min;
    const v = listed ? startV + Math.round(dy / 14) : startV + (dy / (e.shiftKey ? 900 : 180)) * span;
    onchange(v);
  }
  function up(e: PointerEvent) {
    if (!held) return;
    (e.currentTarget as Element).releasePointerCapture(e.pointerId);
    held = false;
    onhold(false);
  }
  /** one notch: a step, or a hundredth of the range when the steps are tiny (Shift: always a step) */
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
    onchange(i);
    close();
  }
  function close(refocus = false) {
    open = false;
    if (refocus) anchor?.focus();
  }
  /** the list opens on the chosen option */
  function focusCurrent(list: HTMLElement) {
    const cur = list.querySelector<HTMLElement>('button.current') ?? list.querySelector<HTMLElement>('button');
    cur?.focus({ preventScroll: true });
    cur?.scrollIntoView({ block: 'center' });
  }
  function listKey(e: KeyboardEvent) {
    if (e.key === 'Escape') {
      e.stopPropagation();                  // not the window's Escape (which drops the selection)
      close(true);
    } else if (e.key === 'Tab') {
      close();
    } else {
      moveFocus(e.currentTarget as HTMLElement, e);
    }
  }
</script>

<div class="knob" class:held>
  <span class="name" title={param.name}>{param.name}</span>
  <div class="dial" role="slider" tabindex="0" aria-label={param.name} aria-valuetext={param.text}
       aria-valuemin={param.min} aria-valuemax={param.max} aria-valuenow={param.value}
       onpointerdown={down} onpointermove={move} onpointerup={up} onpointercancel={up}
       ondblclick={onreset} onwheel={wheel} onkeydown={key}>
    <svg width={SIZE} height={SIZE} viewBox="0 0 {SIZE} {SIZE}">
      <path d={arc(-135, 135)} class="track" />
      {#if frac > 0.002}<path d={arc(-135, angle)} stroke={color} class="value" />{/if}
      <circle cx={C} cy={C} r={R - 8} class="cap" />
      <g class="turn" class:eased={!!swept} style:transform="rotate({angle}deg)">
        <line x1={C} y1={C - R + 18} x2={C} y2={C - R + 9} class="pointer" />
      </g>
      {#if param.scene && !onscene}<circle cx={C} cy={SIZE - 6} r="2.5" fill="var(--accent)"><title>{t('params.scene_param')}</title></circle>{/if}
      {#if scenes}
        <!-- each scene's value: a tick outside the dial, the scene that plays brighter -->
        {#each scenes as v, n (n)}
          <line x1={pt(deg(v), R + 3)[0]} y1={pt(deg(v), R + 3)[1]} x2={pt(deg(v), R + 8)[0]} y2={pt(deg(v), R + 8)[1]}
                class="tick" class:cur={n === active}><title>C{n + 1}: {valueText(v)}</title></line>
        {/each}
      {/if}
      {#if swept && mod}
        <!-- the range the modulator sweeps; the pointer shows where it is now (sampled ten times a second, eased) -->
        <path d={outer(swept[0], Math.max(swept[1], swept[0] + 0.5))} class="sweep" stroke={color}>
          <title>{t('params.mod_title', { n: mod.mod + 1, from: valueText(mod.off), to: valueText(mod.on) })}</title>
        </path>
      {/if}
    </svg>
    {#if onscene}
      <button class="scene" class:on={param.scene} aria-pressed={param.scene} onclick={onscene}
              onpointerdown={(e) => e.stopPropagation()}
              title={param.scene ? t('params.scene_on_title') : t('params.scene_off_title')}>C</button>
    {/if}
    {#if onfill}
      <button class="fill" onclick={onfill} onpointerdown={(e) => e.stopPropagation()}
              title={t('params.scene_fill_title', { n: active + 1 })} aria-label={t('params.scene_fill_title', { n: active + 1 })}>=</button>
    {/if}
  </div>
  {#if listed}
    <button class="text listed" bind:this={anchor} onclick={() => (open = !open)} aria-haspopup="listbox"
            aria-expanded={open} title={param.text}>
      {param.text}
    </button>
    {#if open && anchor}
      <!-- svelte-ignore a11y_no_noninteractive_element_interactions -->
      <ul class="options" role="listbox" aria-label={param.name} onkeydown={listKey}
          use:floating={{ anchor, onclose: () => close() }} use:focusCurrent>
        {#each param.options as o, i (i)}
          {#if o}
            <li role="option" aria-selected={Math.round(param.value) === i}>
              <button class:current={Math.round(param.value) === i} onclick={() => pick(i)}
                      style:--c={color}>{o}</button>
            </li>
          {/if}
        {/each}
      </ul>
    {/if}
  {:else}
    <span class="text">{param.text}</span>
  {/if}
</div>

<style>
  .dial { position: relative; }
  .scene {
    position: absolute; top: 0; right: 0; width: 18px; height: 18px; border-radius: 5px;
    font: 700 11px/18px var(--f-display); text-align: center; color: var(--off);
    border: 1px solid var(--border-off); background: var(--bg); opacity: 0; transition: opacity 0.15s;
  }
  .knob:hover .scene, .scene:focus-visible { opacity: 1; }
  .scene:hover { color: var(--text); border-color: var(--label); }
  .scene.on { opacity: 1; color: var(--accent-ink); background: var(--accent); border-color: var(--accent); }
  .fill {
    position: absolute; top: 0; left: 0; width: 18px; height: 18px; border-radius: 5px;
    font: 700 12px/16px var(--f-display); text-align: center; color: var(--label);
    border: 1px solid var(--border-off); background: var(--bg); opacity: 0; transition: opacity 0.15s;
  }
  .knob:hover .fill, .fill:focus-visible { opacity: 1; }
  .fill:hover { color: var(--text); border-color: var(--accent); }
  .tick { stroke: var(--dim); stroke-width: 2; stroke-linecap: round; }
  .tick.cur { stroke: var(--accent); }
  .sweep { fill: none; stroke-width: 2; stroke-linecap: round; opacity: 0.55; }
  .turn { transform-origin: 38px 38px; }
  .turn.eased { transition: transform 0.1s linear; }
  @media (prefers-reduced-motion: reduce) { .turn.eased { transition: none; } }
  .knob {
    position: relative;
    display: flex;
    flex-direction: column;
    align-items: center;
    gap: 4px;
    width: 104px;
    flex: none;
  }
  .name {
    font: 600 13px/1.2 var(--f-display);
    letter-spacing: 0.04em;
    text-transform: uppercase;
    color: var(--label);
    max-width: 100%;
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
  }
  .held .name { color: var(--text); }
  .dial { cursor: ns-resize; border-radius: 50%; touch-action: none; }
  .track { fill: none; stroke: var(--track); stroke-width: 5; stroke-linecap: round; }
  .value { fill: none; stroke-width: 5; stroke-linecap: round; }
  .cap { fill: var(--raised); stroke: var(--border-off); stroke-width: 1; }
  .pointer { stroke: var(--text); stroke-width: 2.5; stroke-linecap: round; }
  .text {
    font: 500 13px/1.3 var(--f-value);
    color: var(--text);
    max-width: 100%;
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
    padding: 2px 6px;
    border-radius: var(--r-sm);
  }
  .listed { border: 1px solid var(--border-off); }
  .listed:hover { border-color: var(--dim); background: var(--raised); }
  /* placed by floating() (lib/floating.ts), in <body>: the knob row clips what sits inside it */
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
  .options button.current:focus-visible { box-shadow: inset 0 0 0 1px var(--c); }
  @keyframes pop { from { opacity: 0; } }
  @media (prefers-reduced-motion: reduce) { .options { animation: none; } }
</style>
