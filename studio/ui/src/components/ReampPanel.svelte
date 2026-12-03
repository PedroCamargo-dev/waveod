<!--
  Re-amping (lib/reamp.svelte.ts): a sound file looped into the pedal's chain over USB, over every screen above the
  status bar. The wave shows the file; a drag over it picks the part that loops, a click moves the playhead, a
  double click loops the whole file. The level is the file's gain on its way to the pedal (the pedal adds nothing:
  its USB channel 3 runs at unity), the meter what reaches the chain; below it, while the loop plays, what the chain
  gives back (Saída do preset: short-term LUFS and peak, waveod_studio/level.py).
-->
<script lang="ts">
  import Icon from './Icon.svelte';
  import { reamp, RATE } from '../lib/reamp.svelte';
  import { t } from '../lib/i18n.svelte';

  const info = $derived(reamp.info);
  const st = $derived(reamp.st);
  const frames = $derived(info?.frames ?? 0);
  const whole = $derived(!!info && info.start === 0 && info.end === frames);
  let input = $state<HTMLInputElement>();
  let over = $state(false);

  const time = (n: number) => {
    const s = n / RATE, m = Math.floor(s / 60);
    return `${m}:${(s - m * 60).toFixed(1).padStart(4, '0')}`;
  };
  const dbText = (v: number) => `${v > 0 ? '+' : v < 0 ? '−' : ''}${Math.abs(v).toFixed(1)} dB`;
  const meter = $derived.by(() => {
    const v = st?.level ?? 0, db = v > 0 ? 20 * Math.log10(v) : -99;
    return { w: Math.max(0, Math.min(1, (db + 48) / 48)), clip: v >= 0.99, db };
  });

  // what comes back from the chain (recording 3 / 4): short-term loudness over a -48..0 LUFS bar
  const out = $derived(st?.out);
  const outW = $derived(out?.short == null ? 0 : Math.max(0, Math.min(1, (out.short + 48) / 48)));

  // ---------------------------------------------------------------- the wave: viewBox 0..W x -1..1
  const W = 800;
  const wave = $derived.by(() => {
    const ov = info?.overview ?? [];
    if (!ov.length) return '';
    const n = ov.length, x = (i: number) => ((i + 0.5) / n) * W;
    const top = ov.map(([, hi], i) => `${i ? 'L' : 'M'}${x(i).toFixed(1)},${(-Math.max(hi, 0.004)).toFixed(3)}`).join('');
    const bottom = ov.map(([lo], i) => [i, lo] as const).reverse()
      .map(([i, lo]) => `L${x(i).toFixed(1)},${(-Math.min(lo, -0.004)).toFixed(3)}`).join('');
    return top + bottom + 'Z';
  });
  const fx = (s: number) => (frames ? (s / frames) * W : 0);
  let svg = $state<SVGSVGElement>();
  let drag = $state<{ from: number; to: number; x0: number; moved: boolean } | null>(null);
  const sel = $derived(drag?.moved ? [Math.min(drag.from, drag.to), Math.max(drag.from, drag.to)] :
                       info ? [info.start, info.end] : [0, 0]);
  function sampleAt(e: PointerEvent) {
    const r = svg!.getBoundingClientRect();
    return Math.max(0, Math.min(1, (e.clientX - r.left) / r.width)) * frames;
  }
  function down(e: PointerEvent) {
    if (e.button !== 0 || !frames) return;
    svg!.setPointerCapture(e.pointerId);
    const s = sampleAt(e);
    drag = { from: s, to: s, x0: e.clientX, moved: false };
  }
  function move(e: PointerEvent) {
    if (!drag) return;
    drag.to = sampleAt(e);
    if (Math.abs(e.clientX - drag.x0) > 4) drag.moved = true;
  }
  function up() {
    const d = drag;
    drag = null;
    if (!d) return;
    if (d.moved) void reamp.region(Math.min(d.from, d.to), Math.max(d.from, d.to));
    else void reamp.seek(d.from);
  }

  function pick(files: FileList | null | undefined) {
    const f = files?.[0];
    if (f) void reamp.load(f);
  }
  function drop(e: DragEvent) {
    e.preventDefault();
    over = false;
    pick(e.dataTransfer?.files);
  }
  function key(e: KeyboardEvent) {
    if (e.key === 'Escape') {
      e.stopPropagation();
      reamp.open = false;
    }
  }
  function take(node: HTMLElement) { node.focus(); }
</script>

<div class="panel" class:over role="dialog" aria-labelledby="reamp-title" tabindex="-1" onkeydown={key} use:take
         ondragover={(e) => { e.preventDefault(); over = true; }} ondragleave={() => (over = false)} ondrop={drop}>
  <header>
    <div class="title">
      <span class="kicker" id="reamp-title">{t('reamp.kicker')}</span>
      <h3 title={info?.name}>{info?.name || t('reamp.none')}</h3>
    </div>
    <button class="ghost" onclick={() => input?.click()} disabled={reamp.loading !== null}>
      <Icon name="file" size={15} stroke={2} /> {t('reamp.open')}
    </button>
    <button class="close" onclick={() => (reamp.open = false)} aria-label={t('reamp.close')}>
      <Icon name="close" size={18} stroke={2.2} />
    </button>
    <input bind:this={input} type="file" hidden accept="audio/*,.wav,.mp3,.flac,.ogg,.m4a,.aif,.aiff"
           onchange={(e) => { pick(e.currentTarget.files); e.currentTarget.value = ''; }} />
  </header>

  {#if st && !st.available}
    <p class="warn">{t('reamp.unavailable')}</p>
  {/if}

  <div class="wavebox">
    {#if reamp.loading !== null}
      <div class="empty">{t('reamp.loading', { pct: Math.round(reamp.loading * 100) })}</div>
    {:else if !frames}
      <button class="empty drop" onclick={() => input?.click()}>{t('reamp.drop')}</button>
    {:else}
      <svg bind:this={svg} viewBox="0 -1 {W} 2" preserveAspectRatio="none" role="slider" tabindex="-1"
           aria-label={t('reamp.wave_aria')} aria-valuemin={0} aria-valuemax={frames} aria-valuenow={st?.pos ?? 0}
           onpointerdown={down} onpointermove={move} onpointerup={up} onpointercancel={() => (drag = null)}
           ondblclick={() => void reamp.region(0, frames)}>
        <rect x={fx(sel[0])} y="-1" width={Math.max(0, fx(sel[1]) - fx(sel[0]))} height="2" class="loop" />
        <path d={wave} class="wave" />
        {#if !whole || drag?.moved}
          <rect x="0" y="-1" width={fx(sel[0])} height="2" class="shade" />
          <rect x={fx(sel[1])} y="-1" width={Math.max(0, W - fx(sel[1]))} height="2" class="shade" />
        {/if}
        <line x1={fx(st?.pos ?? 0)} x2={fx(st?.pos ?? 0)} y1="-1" y2="1" class="head" class:on={st?.playing} />
      </svg>
    {/if}
  </div>
  {#if frames}
    <div class="times">
      <span>{time(st?.pos ?? 0)}</span>
      <span class="loopinfo">{whole ? t('reamp.loop_whole', { len: time(frames) })
                                   : t('reamp.loop_part', { from: time(info!.start), to: time(info!.end), len: time(frames) })}</span>
    </div>
  {/if}

  <div class="controls">
    <button class="play" class:on={st?.playing} disabled={!frames || reamp.loading !== null || !st?.available}
            onclick={() => void reamp.play()}>
      <Icon name={st?.playing ? 'stop' : 'play'} size={16} stroke={2.2} /> {st?.playing ? t('reamp.stop') : t('reamp.play')}
    </button>
    <label class="gain">
      <span class="n">{t('reamp.level')}</span>
      <b>{dbText(info?.gain_db ?? 0)}</b>
      <input type="range" min="-30" max="12" step="0.5" value={info?.gain_db ?? 0} disabled={!frames}
             oninput={(e) => void reamp.gain(Number(e.currentTarget.value))}
             ondblclick={() => void reamp.gain(0)} />
    </label>
    <div class="meter" title={t('reamp.meter_title')}>
      <span class="n">{t('reamp.into_chain')}</span>
      <b class:clip={meter.clip}>{st?.playing && meter.db > -99 ? `${meter.db.toFixed(1)} dBFS` : '—'}</b>
      <div class="bar"><i style:transform="scaleX({meter.w})" class:clip={meter.clip}></i></div>
    </div>
  </div>
  {#if st?.playing && out}
    <div class="out" title={t('reamp.out_title')}>
      <span class="n">{t('reamp.out')}</span>
      {#if out.error}
        <span class="err">{out.error}</span>
      {:else}
        <div class="bar"><i style:transform="scaleX({outW})"></i></div>
        <b>{out.short === null ? '—' : `${out.short.toFixed(1)} LUFS`}</b>
        <span class="pk">{t('reamp.out_peak')} {out.peak === null ? '—' : `${out.peak.toFixed(1)} dBFS`}</span>
      {/if}
    </div>
  {/if}
  <p class="note">{t('reamp.hint')}</p>
</div>

<style>
  .panel {
    position: fixed; z-index: 55; right: 16px; bottom: 36px; width: min(600px, calc(100vw - 32px));
    padding: 14px 18px 14px; border-radius: 14px; background: var(--raised); border: 1px solid var(--border-off);
    box-shadow: var(--float-shadow);
  }
  .panel:focus { outline: none; }
  .panel.over { border-color: var(--accent); }
  header { display: flex; align-items: center; gap: 10px; margin-bottom: 10px; }
  .title { display: flex; flex-direction: column; margin-right: auto; min-width: 0; }
  .kicker { font: 600 12px var(--f-display); letter-spacing: 0.08em; text-transform: uppercase; color: var(--accent); }
  h3 { margin: 2px 0 0; font: 700 19px/1.15 var(--f-display); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .ghost { display: flex; align-items: center; gap: 6px; height: 34px; padding: 0 12px; border-radius: var(--r-sm);
           border: 1px solid var(--border-off); font: 600 14px var(--f-display); white-space: nowrap; }
  .ghost:hover:not(:disabled) { background: var(--track); }
  .close { display: grid; place-items: center; width: 34px; height: 34px; border-radius: var(--r-sm); color: var(--label); }
  .close:hover { background: var(--track); color: var(--text); }

  .wavebox { height: 96px; border-radius: 10px; background: var(--bg); overflow: hidden; }
  .wavebox svg { display: block; width: 100%; height: 100%; touch-action: none; cursor: crosshair; }
  .wave { fill: var(--label); }
  .loop { fill: var(--track); }
  .shade { fill: var(--bg); opacity: 0.62; }
  .head { stroke: var(--off); stroke-width: 2; vector-effect: non-scaling-stroke; }
  .head.on { stroke: var(--accent); }
  .empty { display: grid; place-items: center; width: 100%; height: 100%; font: 500 13px var(--f-body); color: var(--off); }
  .drop { border: 1px dashed var(--border-off); border-radius: 10px; }
  .drop:hover { color: var(--text); border-color: var(--wire); }
  .times { display: flex; justify-content: space-between; margin-top: 5px; font: 500 12px var(--f-value); color: var(--label); }
  .loopinfo { color: var(--off); }

  .controls { display: grid; grid-template-columns: auto minmax(0, 1fr) minmax(0, 0.8fr); gap: 18px; align-items: end; margin-top: 12px; }
  .play { display: flex; align-items: center; gap: 8px; height: 38px; padding: 0 16px; border-radius: var(--r-md);
          background: var(--accent); color: var(--accent-ink); font: 700 14px var(--f-display); white-space: nowrap; }
  .play.on { background: var(--track); color: var(--text); border: 1px solid var(--border-off); }
  .play:disabled { opacity: 0.4; cursor: default; }
  .gain, .meter { display: grid; grid-template-columns: 1fr auto; gap: 4px 10px; align-items: baseline; }
  .n { font: 600 12px var(--f-display); letter-spacing: 0.08em; text-transform: uppercase; color: var(--label); }
  .gain b, .meter b { font: 500 13px var(--f-value); color: var(--text); text-align: right; }
  .meter b.clip { color: var(--error); }
  .gain input { grid-column: 1 / -1; width: 100%; accent-color: var(--accent); cursor: pointer; }
  .bar { grid-column: 1 / -1; height: 8px; margin: 5px 0 4px; border-radius: 4px; background: var(--bg); overflow: hidden; }
  .bar i { display: block; width: 100%; height: 100%; background: var(--ok); transform-origin: left;
           transition: transform 0.08s linear; }
  .bar i.clip { background: var(--error); }
  .out { display: grid; grid-template-columns: auto minmax(0, 1fr) auto auto; gap: 12px; align-items: center; margin-top: 10px; }
  .out .bar { grid-column: auto; margin: 0; }
  .out .bar i { background: var(--accent); }
  .out b { font: 500 13px var(--f-value); color: var(--text); min-width: 84px; text-align: right; }
  .out .pk { font: 500 12px var(--f-value); color: var(--off); white-space: nowrap; }
  .out .err { grid-column: 2 / -1; font: 500 12.5px var(--f-body); color: var(--error); }
  .note { margin: 10px 0 0; font: 400 12.5px/1.45 var(--f-body); color: var(--off); }
  .warn { margin: 0 0 10px; font: 500 13px/1.4 var(--f-body); color: var(--error); }
  @media (prefers-reduced-motion: reduce) { .bar i { transition: none; } }
</style>
