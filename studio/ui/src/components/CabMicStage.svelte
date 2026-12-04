<!--
  Inline interactive visual microphone stage embedded inside the CAB / IR hardware faceplate.
  Shows the Mic Type switcher at the top, a Front Speaker view for Mic Position, and a Side Speaker + Mic
  cross-section view where the microphone physically slides (Mic Distance) and tilts 0°..45° (Mic Angle),
  all synchronized live with the pedal / store parameters.
-->
<script lang="ts">
  import Icon from './Icon.svelte';
  import { studio } from '../lib/store.svelte';
  import * as M from '../lib/cabmic';
  import { CABMIC } from '../lib/cabmic_tables';
  import { t } from '../lib/i18n.svelte';
  import type { Param } from '../lib/types';

  let {
    params,
    slot,
    dimmed = false,
  }: {
    params: Param[];
    slot: number;
    dimmed?: boolean;
  } = $props();

  const P = $derived({
    position: params.find((p) => p.knob === 8),
    distance: params.find((p) => p.knob === 9),
    angle: params.find((p) => p.knob === 10),
    type: params.find((p) => p.knob === 11),
  });

  const mic = $derived<M.Mic>({
    position: P.position?.value ?? 0,
    distance: P.distance?.value ?? 0,
    angle: P.angle?.value ?? 0,
    type: P.type?.value ?? 0,
  });

  const st = $derived(M.step(mic.position, M.POSITIONS));
  const sd = $derived(M.step(mic.distance, M.DISTANCES));
  const mt = $derived(M.micType(mic.type));
  const typeNames = $derived(
    P.type?.options.length ? P.type.options : ['Original', ...CABMIC.typeNames],
  );
  const isNeutral = $derived(
    Math.round(mic.position) === 0 && Math.round(mic.distance) === 0 && Math.round(mic.angle) === 0,
  );

  type MicKey = keyof typeof P;

  function set(which: MicKey, v: number) {
    const p = P[which];
    if (!p) return;
    const clamped = Math.max(p.min, Math.min(p.max, Math.round(v)));
    studio.setParam(p.k, clamped);
  }

  function neutral() {
    set('position', 0);
    set('distance', 0);
    set('angle', 0);
  }

  function toggleScene(which: MicKey) {
    const p = P[which];
    if (p && studio.canEditScenes) studio.sceneParam(slot, p.k);
  }

  // ---- Accurate SVG pointer mapping (independent of aspect-ratio letterboxing) ----
  function svgPoint(svg: SVGSVGElement, e: PointerEvent): [number, number] {
    const ctm = svg.getScreenCTM();
    if (ctm) {
      const pt = svg.createSVGPoint();
      pt.x = e.clientX;
      pt.y = e.clientY;
      const p = pt.matrixTransform(ctm.inverse());
      return [p.x, p.y];
    }
    const r = svg.getBoundingClientRect();
    const vb = svg.viewBox.baseVal;
    return [
      vb.x + ((e.clientX - r.left) / r.width) * vb.width,
      vb.y + ((e.clientY - r.top) / r.height) * vb.height,
    ];
  }

  // ---- Front view: viewBox -80..80 (Mic Position) ----
  let frontSvg = $state<SVGSVGElement>();
  let dir = $state(-Math.PI / 6); // slight upper-right resting angle looks natural
  const fr = $derived(M.stepRadius(st));
  const fmx = $derived(fr * Math.cos(dir));
  const fmy = $derived(fr * Math.sin(dir));

  function frontAt(e: PointerEvent) {
    if (!frontSvg) return;
    const [x, y] = svgPoint(frontSvg, e);
    if (Math.hypot(x, y) > 2) dir = Math.atan2(y, x);
    set('position', M.knob(M.radiusStep(Math.hypot(x, y)), M.POSITIONS));
  }

  // ---- Side view: viewBox 0 -106 312 186 (Mic Distance + Mic Angle + Mic Position height) ----
  const VW = 312, TOP = 106, VH = 186;
  const GX = 64, D0 = 8, DW = 152, BODY = 58;
  const R_SURR_S = 64, R_CONE_S = 54, R_CAP_S = 18;
  const SCALE_S = R_CONE_S / M.R_CONE;

  let sideSvg = $state<SVGSVGElement>();
  let grab = $state<'front' | 'tip' | 'tail' | null>(null);

  const tipX = $derived(GX + D0 + (sd / (M.DISTANCES - 1)) * DW);
  const tipY = $derived(-fr * SCALE_S);
  const an = $derived((mic.angle * Math.PI) / 180);
  const tailX = $derived(tipX + BODY * Math.cos(an));
  const tailY = $derived(tipY - BODY * Math.sin(an));

  // Angle arc path around (tipX, tipY) from 0° to mic.angle
  const ARC_R = 34;
  const arcPath = $derived.by(() => {
    if (mic.angle <= 0.5) return '';
    const x1 = tipX + ARC_R;
    const y1 = tipY;
    const x2 = tipX + ARC_R * Math.cos(an);
    const y2 = tipY - ARC_R * Math.sin(an);
    return `M ${tipX.toFixed(1)} ${tipY.toFixed(1)} L ${x1.toFixed(1)} ${y1.toFixed(1)} A ${ARC_R} ${ARC_R} 0 0 0 ${x2.toFixed(1)} ${y2.toFixed(1)} Z`;
  });
  const arcStroke = $derived.by(() => {
    if (mic.angle <= 0.5) return '';
    const x1 = tipX + ARC_R;
    const y1 = tipY;
    const x2 = tipX + ARC_R * Math.cos(an);
    const y2 = tipY - ARC_R * Math.sin(an);
    return `M ${x1.toFixed(1)} ${y1.toFixed(1)} A ${ARC_R} ${ARC_R} 0 0 0 ${x2.toFixed(1)} ${y2.toFixed(1)}`;
  });

  function sideAt(e: PointerEvent) {
    if (!sideSvg) return;
    const [x, y] = svgPoint(sideSvg, e);
    if (grab === 'tail') {
      const deg = (Math.atan2(-(y - tipY), x - tipX) * 180) / Math.PI;
      set('angle', Math.max(0, Math.min(45, deg)));
      return;
    }
    const s = Math.max(0, Math.min(M.DISTANCES - 1, ((x - GX - D0) / DW) * (M.DISTANCES - 1)));
    set('distance', M.knob(s, M.DISTANCES));
    set('position', M.knob(M.radiusStep(Math.abs(y) / SCALE_S), M.POSITIONS));
  }

  function down(e: PointerEvent, view: 'front' | 'side') {
    if (e.button !== 0) return;
    (e.currentTarget as Element).setPointerCapture(e.pointerId);
    studio.dragging = true;
    if (view === 'side' && sideSvg) {
      const [x, y] = svgPoint(sideSvg, e);
      grab = Math.hypot(x - tailX, y - tailY) < 22 ? 'tail' : 'tip';
      sideAt(e);
    } else {
      grab = 'front';
      frontAt(e);
    }
  }

  function move(e: PointerEvent, view: 'front' | 'side') {
    if (!grab) return;
    if (view === 'side') sideAt(e);
    else frontAt(e);
  }

  function up() {
    grab = null;
    studio.dragging = false;
  }

  function wheelFront(e: WheelEvent) {
    e.preventDefault();
    e.stopPropagation();
    const step = e.shiftKey ? 1 : 5;
    set('position', mic.position + (e.deltaY < 0 ? step : -step));
  }

  function wheelSide(e: WheelEvent) {
    e.preventDefault();
    e.stopPropagation();
    if (e.shiftKey) {
      set('angle', mic.angle + (e.deltaY < 0 ? 2 : -2));
    } else {
      set('distance', mic.distance + (e.deltaY < 0 ? 6 : -6));
    }
  }

  // ---- Inline double-click numeric editor (matches GearKnob / Knob UX) ----
  let editing = $state<'position' | 'distance' | 'angle' | null>(null);
  let draft = $state('');

  function openEdit(which: 'position' | 'distance' | 'angle') {
    editing = which;
    draft = String(Math.round(mic[which]));
  }

  function commitEdit() {
    if (!editing) return;
    const n = Number(draft.trim().replace(',', '.'));
    if (Number.isFinite(n)) set(editing, n);
    editing = null;
  }

  function editKey(e: KeyboardEvent) {
    if (e.key === 'Enter') {
      e.preventDefault();
      e.stopPropagation();
      commitEdit();
    } else if (e.key === 'Escape') {
      e.preventDefault();
      e.stopPropagation();
      editing = null;
    }
  }

  function focusSelect(node: HTMLInputElement) {
    requestAnimationFrame(() => {
      node.focus();
      node.select();
    });
  }

  const signed = (v: number) => `${v > 0 ? '+' : ''}${Math.round(v)}`;
</script>

<div class="mic-stage" class:dimmed>
  <!-- TOP STRIP: Mic Type switcher + neutral reset -->
  <div class="stage-head">
    <span class="head-lbl">
      <Icon name="mic" size={12} stroke={2.2} />
      {t('mic.type_aria')}
    </span>

    <div class="type-seg" role="radiogroup" aria-label={t('mic.type_aria')}>
      {#each typeNames as name, n (n)}
        <button
          type="button"
          role="radio"
          aria-checked={mt === n}
          class:on={mt === n}
          onclick={() => set('type', n)}
        >
          {name}
        </button>
      {/each}
    </div>

    {#if studio.canEditScenes && P.type}
      <button
        type="button"
        class="sc-btn"
        class:on={P.type.scene}
        aria-pressed={P.type.scene}
        title={P.type.scene ? t('params.scene_on_title') : t('params.scene_off_title')}
        onclick={() => toggleScene('type')}
      >
        C
      </button>
    {/if}

    <button
      type="button"
      class="reset-btn"
      class:dirty={!isNeutral}
      disabled={isNeutral}
      title={t('mic.neutral_title')}
      onclick={neutral}
    >
      <Icon name="loop" size={11} stroke={2.2} />
      <span>0</span>
    </button>
  </div>

  <!-- BOTTOM STAGE: Front Speaker (Position) + Side Speaker & Mic (Distance + Angle) -->
  <div class="stage-body">
    <!-- VIEW 1: FRONT VIEW OF SPEAKER (MIC POSITION) -->
    <div class="view-card front-card" class:active={grab === 'front'}>
      <svg
        bind:this={frontSvg}
        class="front-svg"
        viewBox="-80 -80 160 160"
        role="slider"
        tabindex="0"
        aria-label={t('mic.front_aria')}
        aria-valuemin={-100}
        aria-valuemax={100}
        aria-valuenow={Math.round(mic.position)}
        onpointerdown={(e) => down(e, 'front')}
        onpointermove={(e) => move(e, 'front')}
        onpointerup={up}
        onpointercancel={up}
        onwheel={wheelFront}
      >
        <defs>
          <radialGradient id="cms-cone" cx="42%" cy="38%" r="65%">
            <stop offset="0%" stop-color="#35322e" />
            <stop offset="68%" stop-color="#1e1d1b" />
            <stop offset="100%" stop-color="#121110" />
          </radialGradient>
          <radialGradient id="cms-cap" cx="35%" cy="32%" r="65%">
            <stop offset="0%" stop-color="#47433e" />
            <stop offset="65%" stop-color="#1e1c1a" />
            <stop offset="100%" stop-color="#0f0e0d" />
          </radialGradient>
        </defs>

        <!-- Speaker basket frame + surround -->
        <circle r="76" class="basket" />
        {#each [45, 135, 225, 315] as deg (deg)}
          <circle
            cx={71 * Math.cos((deg * Math.PI) / 180)}
            cy={71 * Math.sin((deg * Math.PI) / 180)}
            r="2.2"
            class="bolt"
          />
        {/each}
        <circle r={M.R_SURROUND} class="surround" />
        <circle r={M.R_CONE} fill="url(#cms-cone)" class="cone" />
        {#each [50, 38, 28] as r (r)}
          <circle r={r} class="rib" />
        {/each}
        <circle r={M.R_CAP} fill="url(#cms-cap)" class="cap" />

        <!-- Subtle crosshair & active radial track -->
        <line x1="-62" y1="0" x2="62" y2="0" class="cross" />
        <line x1="0" y1="-62" x2="0" y2="62" class="cross" />
        {#if fr > 2}
          <circle r={fr} class="pos-orbit" />
          <line x1="0" y1="0" x2={fmx} y2={fmy} class="pos-ray" />
        {/if}

        <!-- Draggable microphone capsule indicator -->
        <g transform="translate({fmx.toFixed(1)}, {fmy.toFixed(1)})" class="front-mic">
          <circle r="13" class="mic-halo" />
          <circle r="8.5" class="mic-cap" />
          <circle r="3.4" class="mic-core" />
        </g>
      </svg>

      <div class="ctrl-col">
        <div class="ctrl-row">
          <span class="ctrl-name">{t('mic.position')}</span>
          {#if studio.canEditScenes && P.position}
            <button
              type="button"
              class="sc-btn"
              class:on={P.position.scene}
              aria-pressed={P.position.scene}
              title={P.position.scene ? t('params.scene_on_title') : t('params.scene_off_title')}
              onclick={() => toggleScene('position')}
            >
              C
            </button>
          {/if}
        </div>
        <div class="ctrl-read">
          <span class="ctrl-word">{M.positionWord(st)}</span>
          {#if editing === 'position'}
            <input
              class="val-in"
              type="text"
              inputmode="numeric"
              bind:value={draft}
              use:focusSelect
              onkeydown={editKey}
              onblur={commitEdit}
            />
          {:else}
            <button
              type="button"
              class="val-pill"
              title={t('params.edit_value_title')}
              ondblclick={() => openEdit('position')}
            >
              {signed(mic.position)}
            </button>
          {/if}
        </div>
        <input
          class="mini-slider"
          type="range"
          min="-100"
          max="100"
          step="1"
          aria-label={t('mic.position')}
          value={Math.round(mic.position)}
          onpointerdown={() => (studio.dragging = true)}
          onpointerup={() => (studio.dragging = false)}
          oninput={(e) => set('position', Number(e.currentTarget.value))}
        />
      </div>
    </div>

    <!-- VIEW 2: SIDE VIEW OF SPEAKER + MOVING / TILTING MIC (DISTANCE + ANGLE) -->
    <div class="view-card side-card" class:active={grab === 'tip' || grab === 'tail'}>
      <svg
        bind:this={sideSvg}
        class="side-svg"
        class:grabbing={grab === 'tip' || grab === 'tail'}
        viewBox="0 {-TOP} {VW} {VH}"
        role="slider"
        tabindex="0"
        aria-label={t('mic.side_aria')}
        aria-valuemin={-100}
        aria-valuemax={100}
        aria-valuenow={Math.round(mic.distance)}
        onpointerdown={(e) => down(e, 'side')}
        onpointermove={(e) => move(e, 'side')}
        onpointerup={up}
        onpointercancel={up}
        onwheel={wheelSide}
      >
        <defs>
          <linearGradient id="cms-spk-cone" x1="0" y1="0" x2="1" y2="0">
            <stop offset="0%" stop-color="#191816" />
            <stop offset="100%" stop-color="#2c2925" />
          </linearGradient>
          <linearGradient id="cms-mic-metal" x1="0" y1="0" x2="0" y2="1">
            <stop offset="0%" stop-color="#b4b9c2" />
            <stop offset="48%" stop-color="#6b7079" />
            <stop offset="100%" stop-color="#35383e" />
          </linearGradient>
          <linearGradient id="cms-mic-dark" x1="0" y1="0" x2="0" y2="1">
            <stop offset="0%" stop-color="#555a63" />
            <stop offset="48%" stop-color="#2b2e33" />
            <stop offset="100%" stop-color="#141619" />
          </linearGradient>
          <linearGradient id="cms-mic-head" x1="0" y1="0" x2="0" y2="1">
            <stop offset="0%" stop-color="#d2d6de" />
            <stop offset="50%" stop-color="#8b909a" />
            <stop offset="100%" stop-color="#484c54" />
          </linearGradient>
        </defs>

        <!-- Speaker cabinet baffle & cross-section -->
        <rect x="4" y="-76" width="58" height="10" rx="2" class="baffle" />
        <rect x="4" y="66" width="58" height="10" rx="2" class="baffle" />

        <!-- Speaker magnet housing -->
        <rect x="6" y="-22" width="17" height="44" rx="3" class="magnet" />
        <rect x="12" y="-15" width="7" height="30" rx="1.5" class="magnet-core" />

        <!-- Speaker paper cone cross-section -->
        <polygon
          points="58,{-R_SURR_S} 23,{-R_CAP_S} 23,{R_CAP_S} 58,{R_SURR_S}"
          fill="url(#cms-spk-cone)"
          class="spk-cone"
        />
        <line x1="58" y1={-R_SURR_S} x2="23" y2={-R_CAP_S} class="spk-edge" />
        <line x1="58" y1={R_SURR_S} x2="23" y2={R_CAP_S} class="spk-edge" />
        <!-- Dust cap dome -->
        <path d="M 23 {-R_CAP_S} Q 35 0 23 {R_CAP_S}" class="capside" />
        <!-- Active height marker on speaker grille -->
        <circle cx={GX} cy={tipY} r="3" class="aim-dot" />

        <!-- Cabinet grille mesh -->
        <line x1={GX} y1="-76" x2={GX} y2="76" class="grille" />
        <!-- Center axis -->
        <line x1={GX} y1="0" x2={VW - 6} y2="0" class="axis" />

        <!-- Distance ruler ticks -->
        {#each Array.from({ length: M.DISTANCES }, (_, i) => i) as i (i)}
          {@const tx = GX + D0 + (i / (M.DISTANCES - 1)) * DW}
          <line x1={tx} x2={tx} y1="68" y2="75" class="tick" />
        {/each}

        <!-- Live DISTANCE guide line between grille and mic tip -->
        {#if tipX - GX > 12}
          <line x1={GX + 3} y1={tipY} x2={tipX - 3} y2={tipY} class="dist-guide" />
          <line x1={GX + 3} y1={tipY - 4} x2={GX + 3} y2={tipY + 4} class="dist-cap" />
          <line x1={tipX - 3} y1={tipY - 4} x2={tipX - 3} y2={tipY + 4} class="dist-cap" />
        {/if}

        <!-- Live ANGLE reference axis + shaded arc + degree readout -->
        <line x1={tipX} y1={tipY} x2={Math.min(VW - 8, tipX + 46)} y2={tipY} class="ang-ref" />
        {#if mic.angle > 0.5}
          <path d={arcPath} class="ang-fill" />
          <path d={arcStroke} class="ang-arc" />
          <text
            x={tipX + ARC_R + 6}
            y={tipY - Math.sin(an / 2) * (ARC_R + 4) + 4}
            class="ang-txt"
          >
            {Math.round(mic.angle)}°
          </text>
        {/if}

        <!-- Realistic Microphone (slides with Distance & Position, tilts with Angle, changes shape with Type) -->
        <g transform="translate({tipX.toFixed(1)}, {tipY.toFixed(1)}) rotate({(-mic.angle).toFixed(1)})">
          {#if mt === 1}
            <!-- 57 Dynamic: tapered dark body + stepped ribbed dynamic head -->
            <path d="M 16 -5.5 L 54 -4.2 L 58 -3.5 L 58 3.5 L 54 4.2 L 16 5.5 Z" fill="url(#cms-mic-dark)" class="mic-stroke" />
            <rect x="0" y="-6.8" width="17" height="13.6" rx="2.4" fill="url(#cms-mic-head)" class="mic-stroke" />
            <line x1="4.5" y1="-6" x2="4.5" y2="6" class="mic-rib" />
            <line x1="8.5" y1="-6" x2="8.5" y2="6" class="mic-rib" />
            <line x1="12.5" y1="-6" x2="12.5" y2="6" class="mic-rib" />
            <rect x="15.5" y="-5.6" width="2.5" height="11.2" class="mic-ring" />
            <line x1="0.8" y1="-5.2" x2="0.8" y2="5.2" class="mic-tip-glow" />
          {:else}
            <!-- Original / Studio reference mic: clean satin cylinder + acoustic mesh grille -->
            <rect x="13" y="-5.5" width="44" height="11" rx="3" fill="url(#cms-mic-metal)" class="mic-stroke" />
            <rect x="0" y="-6.5" width="14" height="13" rx="4.5" fill="url(#cms-mic-head)" class="mic-stroke" />
            <rect x="12.5" y="-5.8" width="2.4" height="11.6" class="mic-ring" />
            <line x1="1" y1="-4.2" x2="1" y2="4.2" class="mic-tip-glow" />
          {/if}
        </g>

        <!-- Draggable Angle Handle at mic tail -->
        <circle cx={tailX} cy={tailY} r="7.5" class="tail-hit" />
        <circle cx={tailX} cy={tailY} r="4.6" class="tail-handle" class:hot={grab === 'tail'} />
      </svg>

      <!-- Compact precision controls for Distance + Angle right beside the side view -->
      <div class="side-ctrls">
        <div class="ctrl-group">
          <div class="ctrl-row">
            <span class="ctrl-name">{t('mic.distance')}</span>
            {#if studio.canEditScenes && P.distance}
              <button
                type="button"
                class="sc-btn"
                class:on={P.distance.scene}
                aria-pressed={P.distance.scene}
                title={P.distance.scene ? t('params.scene_on_title') : t('params.scene_off_title')}
                onclick={() => toggleScene('distance')}
              >
                C
              </button>
            {/if}
          </div>
          <div class="ctrl-read">
            <span class="ctrl-word">{M.distanceWord(sd)}</span>
            {#if editing === 'distance'}
              <input
                class="val-in"
                type="text"
                inputmode="numeric"
                bind:value={draft}
                use:focusSelect
                onkeydown={editKey}
                onblur={commitEdit}
              />
            {:else}
              <button
                type="button"
                class="val-pill"
                title={t('params.edit_value_title')}
                ondblclick={() => openEdit('distance')}
              >
                {signed(mic.distance)}
              </button>
            {/if}
          </div>
          <input
            class="mini-slider"
            type="range"
            min="-100"
            max="100"
            step="1"
            aria-label={t('mic.distance')}
            value={Math.round(mic.distance)}
            onpointerdown={() => (studio.dragging = true)}
            onpointerup={() => (studio.dragging = false)}
            oninput={(e) => set('distance', Number(e.currentTarget.value))}
          />
        </div>

        <div class="ctrl-group">
          <div class="ctrl-row">
            <span class="ctrl-name">{t('mic.angle')}</span>
            {#if studio.canEditScenes && P.angle}
              <button
                type="button"
                class="sc-btn"
                class:on={P.angle.scene}
                aria-pressed={P.angle.scene}
                title={P.angle.scene ? t('params.scene_on_title') : t('params.scene_off_title')}
                onclick={() => toggleScene('angle')}
              >
                C
              </button>
            {/if}
          </div>
          <div class="ctrl-read">
            <span class="ctrl-word">{mic.angle ? t('mic.tilted') : t('mic.on_axis')}</span>
            {#if editing === 'angle'}
              <input
                class="val-in"
                type="text"
                inputmode="numeric"
                bind:value={draft}
                use:focusSelect
                onkeydown={editKey}
                onblur={commitEdit}
              />
            {:else}
              <button
                type="button"
                class="val-pill"
                title={t('params.edit_value_title')}
                ondblclick={() => openEdit('angle')}
              >
                {Math.round(mic.angle)}°
              </button>
            {/if}
          </div>
          <input
            class="mini-slider"
            type="range"
            min="0"
            max="45"
            step="1"
            aria-label={t('mic.angle')}
            value={Math.round(mic.angle)}
            onpointerdown={() => (studio.dragging = true)}
            onpointerup={() => (studio.dragging = false)}
            oninput={(e) => set('angle', Number(e.currentTarget.value))}
          />
        </div>
      </div>
    </div>
  </div>
</div>

<style>
  .mic-stage {
    flex: 1 1 0;
    min-width: 0;
    height: 100%;
    display: flex;
    flex-direction: column;
    gap: 5px;
    padding: 5px 8px;
    border-radius: 8px;
    background: rgba(8, 8, 7, 0.62);
    border: 1px solid rgba(255, 255, 255, 0.1);
    box-shadow: inset 0 2px 8px rgba(0, 0, 0, 0.5);
    overflow: hidden;
  }
  .mic-stage.dimmed {
    opacity: 0.72;
  }

  /* ---- TOP STRIP: MIC TYPE ---- */
  .stage-head {
    flex: none;
    display: flex;
    align-items: center;
    gap: 6px;
    min-height: 24px;
    min-width: 0;
    overflow: hidden;
  }
  .head-lbl {
    display: inline-flex;
    align-items: center;
    gap: 4px;
    font: 700 10px/1 var(--f-display);
    letter-spacing: 0.07em;
    text-transform: uppercase;
    color: var(--ink-dim, #b7b1a5);
    white-space: nowrap;
    flex: none;
  }
  .type-seg {
    display: inline-flex;
    align-items: center;
    gap: 2px;
    padding: 2px;
    border-radius: 6px;
    background: rgba(0, 0, 0, 0.6);
    border: 1px solid rgba(255, 255, 255, 0.12);
    flex: none;
  }
  .type-seg button {
    height: 20px;
    padding: 0 9px;
    border-radius: 4px;
    font: 600 11.5px/1 var(--f-display);
    color: #b7b1a5;
    white-space: nowrap;
    transition: background 0.12s, color 0.12s;
  }
  .type-seg button:hover:not(.on) {
    color: #f4efe6;
    background: rgba(255, 255, 255, 0.08);
  }
  .type-seg button.on {
    background: var(--accent, #e5a94c);
    color: #14120e;
    box-shadow: 0 1px 4px rgba(0, 0, 0, 0.45);
  }

  .reset-btn {
    margin-left: auto;
    flex: none;
    display: inline-flex;
    align-items: center;
    gap: 4px;
    height: 22px;
    padding: 0 7px;
    border-radius: 5px;
    border: 1px solid rgba(255, 255, 255, 0.12);
    background: rgba(255, 255, 255, 0.04);
    color: #8c867b;
    font: 600 11px/1 var(--f-value);
    transition: border-color 0.12s, color 0.12s, background 0.12s;
  }
  .reset-btn.dirty {
    color: #e9e2d5;
    border-color: rgba(255, 255, 255, 0.24);
  }
  .reset-btn.dirty:hover {
    border-color: var(--accent, #e5a94c);
    color: var(--accent, #e5a94c);
    background: rgba(229, 169, 76, 0.1);
  }
  .reset-btn:disabled {
    opacity: 0.4;
    cursor: default;
  }

  /* ---- MAIN BODY: 2 SIDE-BY-SIDE VISUAL CARDS (CSS Grid prevents overlap) ---- */
  .stage-body {
    flex: 1;
    min-height: 0;
    min-width: 0;
    display: grid;
    grid-template-columns: minmax(0, 0.85fr) minmax(0, 1.45fr);
    gap: 7px;
  }
  .view-card {
    display: flex;
    align-items: center;
    gap: 7px;
    padding: 4px 7px;
    border-radius: 7px;
    background: linear-gradient(180deg, rgba(24, 23, 21, 0.92), rgba(14, 14, 13, 0.96));
    border: 1px solid rgba(255, 255, 255, 0.09);
    min-width: 0;
    min-height: 0;
    overflow: hidden;
    transition: border-color 0.14s;
  }
  .view-card.active {
    border-color: rgba(229, 169, 76, 0.55);
  }

  /* ---- FRONT SPEAKER SVG ---- */
  .front-svg {
    height: 100%;
    max-height: 108px;
    max-width: 48%;
    aspect-ratio: 1;
    flex: 0 0 auto;
    cursor: crosshair;
    touch-action: none;
    user-select: none;
    outline: none;
  }
  .basket { fill: #100f0e; stroke: #3a3834; stroke-width: 2; }
  .bolt { fill: #6c6860; }
  .surround { fill: #1a1917; stroke: #44403a; stroke-width: 2; }
  .cone { stroke: #33302c; stroke-width: 1; }
  .rib { fill: none; stroke: rgba(255, 255, 255, 0.055); stroke-width: 1.1; }
  .cap { stroke: #4e4942; stroke-width: 1.2; }
  .cross { stroke: rgba(255, 255, 255, 0.07); stroke-width: 1; stroke-dasharray: 2 3; }
  .pos-orbit { fill: none; stroke: rgba(229, 169, 76, 0.28); stroke-width: 1; stroke-dasharray: 2.5 2.5; }
  .pos-ray { stroke: rgba(229, 169, 76, 0.65); stroke-width: 1.3; stroke-dasharray: 2 2; }
  .mic-halo { fill: rgba(229, 169, 76, 0.22); }
  .mic-cap { fill: var(--accent, #e5a94c); stroke: #11100e; stroke-width: 2; }
  .mic-core { fill: #191714; }

  /* ---- SIDE SPEAKER + MIC SVG ---- */
  .side-svg {
    flex: 1 1 0;
    min-width: 0;
    height: 100%;
    max-height: 112px;
    cursor: grab;
    touch-action: none;
    user-select: none;
    outline: none;
  }
  .side-svg.grabbing {
    cursor: grabbing;
  }
  .baffle { fill: #252320; stroke: #47433c; stroke-width: 1.2; }
  .magnet { fill: #2b2926; stroke: #514d46; stroke-width: 1.4; }
  .magnet-core { fill: #181715; }
  .spk-cone { stroke: none; }
  .spk-edge { stroke: #6a645b; stroke-width: 2.2; stroke-linecap: round; }
  .capside { fill: #201e1c; stroke: #766f65; stroke-width: 2; stroke-linejoin: round; }
  .grille { stroke: #8c8478; stroke-width: 2.2; stroke-dasharray: 3 3.5; }
  .aim-dot { fill: var(--accent, #e5a94c); opacity: 0.75; }
  .axis { stroke: rgba(255, 255, 255, 0.08); stroke-width: 1; }
  .tick { stroke: rgba(255, 255, 255, 0.22); stroke-width: 1.4; }
  .dist-guide { stroke: rgba(229, 169, 76, 0.65); stroke-width: 1.3; stroke-dasharray: 3 2.5; }
  .dist-cap { stroke: rgba(229, 169, 76, 0.8); stroke-width: 1.5; }
  .ang-ref { stroke: rgba(255, 255, 255, 0.2); stroke-width: 1; stroke-dasharray: 2.5 2.5; }
  .ang-fill { fill: rgba(229, 169, 76, 0.18); }
  .ang-arc { fill: none; stroke: var(--accent, #e5a94c); stroke-width: 1.6; }
  .ang-txt {
    fill: var(--accent, #e5a94c);
    font: 700 13px/1 var(--f-value);
    pointer-events: none;
  }
  .mic-stroke { stroke: #0d0d0c; stroke-width: 1.2; }
  .mic-rib { stroke: rgba(0, 0, 0, 0.42); stroke-width: 1.2; }
  .mic-ring { fill: var(--accent, #e5a94c); }
  .mic-tip-glow { stroke: var(--accent, #e5a94c); stroke-width: 2.6; stroke-linecap: round; }
  .tail-hit { fill: transparent; cursor: grab; }
  .tail-handle {
    fill: #151412;
    stroke: var(--accent, #e5a94c);
    stroke-width: 2;
    cursor: grab;
    transition: r 0.1s;
  }
  .tail-handle.hot {
    fill: var(--accent, #e5a94c);
  }

  /* ---- COMPACT CONTROL COLUMNS ---- */
  .ctrl-col {
    flex: 1 1 0;
    min-width: 0;
    display: flex;
    flex-direction: column;
    justify-content: center;
    gap: 5px;
  }
  .side-ctrls {
    flex: 0 0 112px;
    min-width: 0;
    display: flex;
    flex-direction: column;
    justify-content: center;
    gap: 6px;
    padding-left: 7px;
    border-left: 1px solid rgba(255, 255, 255, 0.08);
  }
  .ctrl-group {
    display: flex;
    flex-direction: column;
    gap: 2px;
    min-width: 0;
  }
  .ctrl-row {
    display: flex;
    align-items: center;
    justify-content: space-between;
    gap: 4px;
    min-width: 0;
  }
  .ctrl-name {
    font: 700 9.5px/1 var(--f-display);
    letter-spacing: 0.07em;
    text-transform: uppercase;
    color: #9e988c;
    white-space: nowrap;
    overflow: hidden;
    text-overflow: ellipsis;
  }
  .ctrl-read {
    display: flex;
    align-items: center;
    justify-content: space-between;
    gap: 3px;
    min-width: 0;
  }
  .ctrl-word {
    font: 600 11px/1.1 var(--f-display);
    color: #f0ebe2;
    white-space: nowrap;
    overflow: hidden;
    text-overflow: ellipsis;
    min-width: 0;
  }
  .val-pill {
    flex: none;
    min-width: 28px;
    height: 16px;
    padding: 0 4px;
    border-radius: 3px;
    background: rgba(0, 0, 0, 0.55);
    border: 1px solid rgba(255, 255, 255, 0.14);
    color: var(--accent, #e5a94c);
    font: 600 10px/1 var(--f-value);
    text-align: center;
    cursor: text;
  }
  .val-pill:hover {
    border-color: var(--accent, #e5a94c);
  }
  .val-in {
    width: 34px;
    height: 16px;
    padding: 0 3px;
    border-radius: 3px;
    background: #0d0c0b;
    border: 1px solid var(--accent, #e5a94c);
    color: #fff;
    font: 600 10px/1 var(--f-value);
    text-align: center;
    outline: none;
  }
  .mini-slider {
    width: 100%;
    height: 11px;
    margin: 0;
    accent-color: var(--accent, #e5a94c);
    cursor: pointer;
  }

  /* Scene 'C' badge button */
  .sc-btn {
    width: 14px;
    height: 14px;
    border-radius: 3px;
    display: grid;
    place-items: center;
    font: 700 8.5px/1 var(--f-value);
    color: #878177;
    background: rgba(255, 255, 255, 0.05);
    border: 1px solid rgba(255, 255, 255, 0.14);
    flex: none;
    transition: background 0.12s, color 0.12s, border-color 0.12s;
  }
  .sc-btn:hover {
    color: #fff;
    border-color: rgba(255, 255, 255, 0.35);
  }
  .sc-btn.on {
    background: var(--accent, #e5a94c);
    border-color: var(--accent, #e5a94c);
    color: #14120e;
  }

  /* Compact desktop / laptop screens (1280x720, 1366x768) */
  @media (max-width: 1420px), (max-height: 800px) {
    .mic-stage { padding: 4px 6px; gap: 4px; }
    .stage-head { min-height: 20px; gap: 5px; }
    .head-lbl { font-size: 9px; }
    .type-seg button { height: 18px; padding: 0 7px; font-size: 10.5px; }
    .reset-btn { height: 19px; padding: 0 6px; font-size: 10px; }
    .stage-body { grid-template-columns: minmax(0, 0.88fr) minmax(0, 1.42fr); gap: 5px; }
    .view-card { padding: 3px 6px; gap: 5px; }
    .front-svg { max-height: 86px; max-width: 44%; }
    .side-svg { max-height: 88px; }
    .ctrl-col { gap: 3px; }
    .side-ctrls { flex: 0 0 94px; gap: 3px; padding-left: 5px; }
    .ctrl-group { gap: 1px; }
    .ctrl-name { font-size: 8.5px; }
    .ctrl-word { font-size: 10px; }
    .val-pill, .val-in { min-width: 25px; height: 14px; padding: 0 3px; font-size: 9.5px; }
    .mini-slider { height: 9px; }
    .sc-btn { width: 13px; height: 13px; font-size: 8px; }
  }
</style>
