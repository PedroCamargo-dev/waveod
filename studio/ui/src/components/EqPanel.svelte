<!--
  The global EQ as the pedal's EQ screen draws it (scr_eq.c): the response over 20 Hz .. 20 kHz and +-18 dB, a
  handle per stage at its frequency and gain (drag it: frequency sideways, gain up and down; a stage that is off
  comes on), the eight stages in a strip, the picked stage's frequency / Q / gain, the level, FLAT / VOLTAR.
-->
<script lang="ts">
  import Icon from './Icon.svelte';
  import { EQ_LEVEL, STAGES, hzText, responseDb } from '../lib/globalset';
  import { globals } from '../lib/globals.svelte';
  import { studio } from '../lib/store.svelte';
  import { num, t } from '../lib/i18n.svelte';

  let fileInput = $state<HTMLInputElement>();
  let selectedSlot = $state<number>(0);
  let ioMode = $state<'import' | 'export' | null>(null);
  let ioText = $state('');
  let ioFilename = $state('EQ-1.json');
  let ioArea = $state<HTMLTextAreaElement>();

  const EQ_HELPER = 'http://127.0.0.1:47291';

  async function saveJsonToDisk(filename: string, json: string): Promise<boolean> {
    // 1. Native macOS Save Dialog via WaveOD Studio MOD local helper
    try {
      const r = await fetch(`${EQ_HELPER}/eq_export`, {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ filename, json }),
      });
      if (r.ok) {
        const res = (await r.json()) as { ok: boolean; cancelled?: boolean; file?: string; error?: string };
        if (res.cancelled) return true;
        if (res.ok) {
          studio.say(`Preset exportado: ${res.file || filename}`);
          return true;
        }
        if (res.error) studio.say(`Erro ao salvar: ${res.error}`, 'error');
        return true;
      }
    } catch { /* helper not running (e.g. Windows / browser) */ }

    // 2. Native Windows WebView2 / Browser File System Access API
    const win = window as unknown as {
      showSaveFilePicker?: (opts: unknown) => Promise<{
        createWritable: () => Promise<{ write: (s: string) => Promise<void>; close: () => Promise<void> }>;
      }>;
    };
    if (typeof win.showSaveFilePicker === 'function') {
      try {
        const handle = await win.showSaveFilePicker({
          suggestedName: filename,
          types: [{ description: 'WaveOD EQ Preset (.json)', accept: { 'application/json': ['.json'] } }],
        });
        const w = await handle.createWritable();
        await w.write(json);
        await w.close();
        studio.say(`Preset exportado para o disco: ${filename}`);
        return true;
      } catch (e) {
        if ((e as { name?: string })?.name === 'AbortError') return true;
      }
    }
    return false;
  }

  async function exportSlot(idx: number) {
    selectedSlot = idx;
    const exp = globals.getEqPresetExport(globals.eqPresets[idx] ? idx : null);
    if (!exp) return;
    const saved = await saveJsonToDisk(exp.filename, exp.json);
    if (saved) return;
    ioFilename = exp.filename;
    ioText = exp.json;
    ioMode = 'export';
  }
  async function openImportModal() {
    // Try native macOS Open Dialog via local helper first (no modal needed!)
    try {
      const r = await fetch(`${EQ_HELPER}/eq_import`, { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: '{}' });
      if (r.ok) {
        const res = (await r.json()) as { ok: boolean; cancelled?: boolean; text?: string; error?: string };
        if (res.cancelled) return;
        if (res.ok && res.text) {
          await globals.importEqPresetsFromText(res.text, selectedSlot);
          return;
        }
      }
    } catch { /* fallback to standard file picker */ }
    fileInput?.click();
  }
  async function copyExportJson() {
    try {
      await navigator.clipboard.writeText(ioText);
      studio.say(`JSON de "${ioFilename}" copiado para a área de transferência`);
    } catch {
      ioArea?.select();
      document.execCommand('copy');
      studio.say('JSON copiado');
    }
  }
  async function applyImportText() {
    if (!ioText.trim()) return;
    await globals.importEqPresetsFromText(ioText, selectedSlot);
    ioMode = null;
  }
  async function onImportFile(e: Event) {
    const input = e.currentTarget as HTMLInputElement;
    const file = input.files?.[0];
    if (!file) return;
    const text = await file.text();
    input.value = '';
    await globals.importEqPresetsFromText(text, selectedSlot);
    ioMode = null;
  }
  async function onDropEqFile(e: DragEvent) {
    e.preventDefault();
    const file = e.dataTransfer?.files?.[0];
    if (!file) return;
    const text = await file.text();
    await globals.importEqPresetsFromText(text, selectedSlot);
    ioMode = null;
  }

  const H = 230, DB = 18, LO = Math.log10(20), HI = Math.log10(20000), PAD = 16;
  let W = $state(1000);                       // the graph's width in pixels: the handles stay round
  const x = (hz: number) => PAD + ((Math.log10(Math.min(Math.max(hz, 20), 20000)) - LO) / (HI - LO)) * (W - 2 * PAD);
  const hzAt = (px: number) => Math.pow(10, LO + ((px - PAD) / (W - 2 * PAD)) * (HI - LO));
  const y = (db: number) => H / 2 - (Math.max(-DB, Math.min(DB, db)) / DB) * (H / 2 - 8);
  const dbAt = (py: number) => ((H / 2 - py) / (H / 2 - 8)) * DB;

  const p = $derived(globals.eq.map((s) => s.value));
  const on = $derived(globals.value('eq_on') === 1);
  const st = $derived(STAGES[globals.stage]);
  const FREQS = Array.from({ length: 160 }, (_, i) => Math.pow(10, LO + (i / 159) * (HI - LO)));

  function curve(stage?: number) {
    return FREQS.map((f, i) => `${i ? 'L' : 'M'}${x(f).toFixed(1)},${y(responseDb(p, f, stage)).toFixed(1)}`).join('');
  }
  const total = $derived(p.length ? curve() : '');
  const area = $derived(total ? `${total}L${x(20000)},${H / 2}L${x(20)},${H / 2}Z` : '');
  const mine = $derived(p.length ? curve(globals.stage) : '');
  const handleY = (i: number) => {
    const s = STAGES[i];
    return y(s.g >= 0 ? p[s.g] : responseDb(p, p[s.f], i));
  };

  // ---------------------------------------------------------------- dragging a handle
  let svg = $state<SVGSVGElement>();
  let drag = -1;
  function point(e: PointerEvent) {
    const r = svg!.getBoundingClientRect();
    return [((e.clientX - r.left) / r.width) * W, ((e.clientY - r.top) / r.height) * H];
  }
  function down(e: PointerEvent, i: number) {
    e.preventDefault();
    globals.stage = i;
    drag = i;
    (e.currentTarget as Element).setPointerCapture(e.pointerId);
    if (!p[STAGES[i].on]) globals.setEq(STAGES[i].on, 1);
  }
  function move(e: PointerEvent) {
    if (drag < 0) return;
    const [px, py] = point(e), s = STAGES[drag];
    globals.setEq(s.f, Math.round(hzAt(px)));
    if (s.g >= 0) globals.setEq(s.g, Math.round(dbAt(py)));
  }
  function up() { drag = -1; }

  const fmt = (k: number) => {
    const v = p[k];
    if (k === st.f) return hzText(v);
    if (k === st.q) return num(v, 2);
    return `${v > 0 ? '+' : ''}${Math.round(v)} dB`;
  };
  const cells = $derived([
    { k: st.f, label: t('eq.freq') }, { k: st.q, label: t('eq.width') }, ...(st.g >= 0 ? [{ k: st.g, label: t('eq.gain') }] : []),
  ]);
  /** frequency sliders move on a log scale */
  const toSlider = (k: number, v: number) => (k === st.f ? Math.log10(v) : v);
  const fromSlider = (k: number, v: number) => (k === st.f ? Math.round(Math.pow(10, v)) : v);
</script>

<section class="eq" class:off={!on} aria-label={t('eq.title')}>
  <header>
    <h2>{t('eq.title')}</h2>
    <span class="sub">{t('eq.sub')}</span>
    <div class="seg" role="radiogroup" aria-label={t('eq.on_aria')}>
      <button role="radio" aria-checked={!on} class:on={!on} onclick={() => globals.set('eq_on', 0)}>{t('global.off')}</button>
      <button role="radio" aria-checked={on} class:on onclick={() => globals.set('eq_on', 1)}>{t('global.on')}</button>
    </div>
    {#if globals.canUndoFlat}
      <button class="ghost" onclick={() => globals.undoFlat()}>{t('eq.undo')}</button>
    {:else}
      <button class="ghost" onclick={() => globals.flatten()} title={t('eq.flat_title')}>{t('eq.flat')}</button>
    {/if}
  </header>

  <!-- 3 Global EQ Presets + Export / Import -->
  <div class="eq-presets" role="group" aria-label="Presets de EQ Global">
    <span class="eqp-kicker">PRESETS</span>
    <div class="eqp-slots">
      {#each [0, 1, 2] as idx (idx)}
        {@const pr = globals.eqPresets[idx]}
        <div class="eqp-slot" class:active={globals.activeEqPreset === idx} class:selected={selectedSlot === idx} class:saved={!!pr}>
          <button type="button" class="eqp-load"
                  title={pr ? `Carregar "${pr.name}"` : `Selecionar Slot ${idx + 1} (vazio)`}
                  onclick={() => { selectedSlot = idx; if (pr) globals.applyEqPreset(idx); }}>
            <span class="eqp-num">{idx + 1}</span>
            <span class="eqp-name">{pr ? pr.name : `EQ ${idx + 1} (vazio)`}</span>
          </button>
          <button type="button" class="eqp-btn" title="Salvar regulagem atual neste preset"
                  onclick={() => { selectedSlot = idx; globals.saveEqPreset(idx); }}>Salvar</button>
          <button type="button" class="eqp-ico" title="Renomear preset"
                  onclick={() => { selectedSlot = idx; void globals.renameEqPreset(idx); }}>✎</button>
          <button type="button" class="eqp-ico" disabled={!pr} title={pr ? `Exportar "${pr.name}" (.json)` : 'Salve este slot antes de exportar'}
                  onclick={() => void exportSlot(idx)}>↓</button>
        </div>
      {/each}
    </div>
    <div class="eqp-io">
      <button type="button" class="eqp-io-btn" onclick={openImportModal} title="Importar preset de EQ (.json) no slot selecionado">
        <Icon name="upload" size={13} stroke={2.1} />
        <span>Importar</span>
      </button>
      <button type="button" class="eqp-io-btn" onclick={() => void exportSlot(selectedSlot)} title="Exportar o preset selecionado (.json)">
        <Icon name="download" size={13} stroke={2.1} />
        <span>Exportar EQ {selectedSlot + 1}</span>
      </button>
      <input bind:this={fileInput} type="file" accept=".json" hidden onchange={onImportFile} />
    </div>
  </div>

  {#if ioMode}
    <div class="eq-modal-scrim" role="presentation" onclick={() => (ioMode = null)}></div>
    <div class="eq-modal" role="dialog" tabindex="-1" aria-label={ioMode === 'export' ? 'Exportar EQ Global' : 'Importar EQ Global'}
         ondragover={(e) => e.preventDefault()} ondrop={onDropEqFile}>
      <div class="eq-modal-head">
        <h3>{ioMode === 'export' ? `Exportar Preset (${ioFilename})` : `Importar no Slot EQ ${selectedSlot + 1}`}</h3>
        <button type="button" class="eqp-ico" onclick={() => (ioMode = null)} aria-label="Fechar">✕</button>
      </div>
      {#if ioMode === 'export'}
        <div class="eq-modal-filebar">
          {#each [0, 1, 2] as idx (idx)}
            {@const pr = globals.eqPresets[idx]}
            <button type="button" class="eqp-btn" disabled={!pr}
                    onclick={() => {
                      selectedSlot = idx;
                      const exp = globals.getEqPresetExport(idx);
                      if (exp) { ioFilename = exp.filename; ioText = exp.json; }
                    }}>
              {pr ? `${idx + 1}. ${pr.name}` : `EQ ${idx + 1} (vazio)`}
            </button>
          {/each}
        </div>
        <p class="eq-modal-hint">Selecione acima qualquer preset (mesmo inativo) e clique em <b>Copiar JSON</b> para salvar como <code>{ioFilename}</code>:</p>
        <textarea bind:this={ioArea} class="eq-modal-area" readonly value={ioText}></textarea>
        <div class="eq-modal-actions">
          <button type="button" class="primary" onclick={() => void copyExportJson()}>Copiar JSON</button>
          <button type="button" onclick={() => (ioMode = null)}>Fechar</button>
        </div>
      {:else}
        <p class="eq-modal-hint">Escolha um arquivo <code>.json</code> ou cole o conteúdo abaixo para importar no <b>Slot EQ {selectedSlot + 1}</b>:</p>
        <div class="eq-modal-filebar">
          <button type="button" class="eqp-io-btn" onclick={() => fileInput?.click()}>
            <Icon name="file" size={13} stroke={2.1} /> Escolher arquivo .json
          </button>
        </div>
        <textarea class="eq-modal-area" bind:value={ioText} placeholder={'{"format": "waveod-global-eq-preset", ...}'}></textarea>
        <div class="eq-modal-actions">
          <button type="button" class="primary" disabled={!ioText.trim()} onclick={() => void applyImportText()}>Importar no Slot {selectedSlot + 1}</button>
          <button type="button" onclick={() => (ioMode = null)}>Cancelar</button>
        </div>
      {/if}
    </div>
  {/if}

  <svg bind:this={svg} bind:clientWidth={W} viewBox="0 0 {W} {H}" class="graph" role="img"
       aria-label={t('eq.graph_aria')} onpointermove={move} onpointerup={up} onpointercancel={up}>
    {#each [50, 100, 200, 500, 1000, 2000, 5000, 10000] as f (f)}
      <line class="grid" x1={x(f)} x2={x(f)} y1="0" y2={H} />
    {/each}
    {#each [-12, -6, 6, 12] as d (d)}<line class="grid" x1="0" x2={W} y1={y(d)} y2={y(d)} />{/each}
    <line class="zero" x1="0" x2={W} y1={y(0)} y2={y(0)} />
    {#if p.length}
      <path class="area" d={area} />
      <path class="mine" d={mine} />
      <path class="total" d={total} />
      {#each STAGES as s, i (s.short)}
        <g class="handle" class:sel={globals.stage === i} class:dim={!p[s.on]} role="slider" tabindex="-1"
           aria-label={s.name} aria-valuenow={p[s.f]} onpointerdown={(e) => down(e, i)}>
          <circle cx={x(p[s.f])} cy={handleY(i)} r="13" />
          <text x={x(p[s.f])} y={handleY(i) + 4}>{i < 2 ? ['L', 'LS'][i] : i < 6 ? i - 1 : ['HS', 'H'][i - 6]}</text>
        </g>
      {/each}
    {/if}
  </svg>
  <div class="axis" aria-hidden="true">
    {#each [[100, '100'], [1000, '1k'], [10000, '10k']] as [f, t] (f)}<span style:left="{x(Number(f))}px">{t}</span>{/each}
  </div>

  <div class="strip" role="tablist" aria-label={t('eq.stages_aria')}>
    {#each STAGES as s, i (s.short)}
      <button role="tab" aria-selected={globals.stage === i} class:sel={globals.stage === i} class:lit={!!p[s.on]}
              onclick={() => (globals.stage = i)} ondblclick={() => globals.setEq(s.on, p[s.on] ? 0 : 1)}
              title={t('eq.toggle_title')}>
        <i></i>{s.short}
      </button>
    {/each}
  </div>

  {#if p.length}
    <div class="params">
      <div class="stage">
        <b>{st.name}</b>
        <button class="pow" class:lit={!!p[st.on]} onclick={() => globals.setEq(st.on, p[st.on] ? 0 : 1)}>
          {p[st.on] ? t('global.on') : t('global.off')}
        </button>
      </div>
      {#each cells as c (c.k)}
        {@const r = globals.eq[c.k]}
        <label class="cell">
          <span>{c.label}</span>
          <b>{fmt(c.k)}</b>
          <input type="range" min={toSlider(c.k, r.min)} max={toSlider(c.k, r.max)}
                 step={c.k === st.f ? 0.002 : r.step} value={toSlider(c.k, r.value)}
                 oninput={(e) => globals.setEq(c.k, fromSlider(c.k, Number(e.currentTarget.value)))} />
        </label>
      {/each}
      <label class="cell level">
        <span>{t('eq.level')}</span>
        <b>{Math.round(p[EQ_LEVEL])}</b>
        <input type="range" min="0" max="100" step="1" value={p[EQ_LEVEL]}
               oninput={(e) => globals.setEq(EQ_LEVEL, Number(e.currentTarget.value))} />
      </label>
    </div>
  {/if}
</section>

<style>
  .eq { padding: 18px 20px 20px; border-radius: var(--r-md); background: var(--surface); border: 1px solid var(--line); }
  header { display: flex; align-items: center; gap: 12px; margin-bottom: 12px; flex-wrap: wrap; }
  h2 { margin: 0; font: 700 20px var(--f-display); }
  .sub { margin-right: auto; font-size: 12.5px; color: var(--label); }
  .seg { display: flex; padding: 3px; gap: 2px; border-radius: var(--r-md); background: var(--bg); border: 1px solid var(--line); }
  .seg button { height: 28px; padding: 0 12px; border-radius: 7px; font: 600 14px var(--f-display); color: var(--label); }
  .seg button:hover:not(.on) { color: var(--text); background: var(--track); }
  .seg button.on { background: var(--accent); color: var(--accent-ink); }
  .ghost { height: 34px; padding: 0 14px; border-radius: var(--r-sm); border: 1px solid var(--border-off); font: 600 14.5px var(--f-display); }
  .ghost:hover { background: var(--raised); }

  .graph { display: block; width: 100%; height: 230px; border-radius: 8px; background: var(--bg); touch-action: none; }
  .grid { stroke: var(--line); stroke-width: 1; vector-effect: non-scaling-stroke; }
  .zero { stroke: var(--wire); stroke-width: 1; vector-effect: non-scaling-stroke; }
  .area { fill: var(--accent); opacity: 0.12; }
  .mine { fill: none; stroke: var(--label); stroke-width: 1.5; stroke-dasharray: 4 4; vector-effect: non-scaling-stroke; opacity: 0.7; }
  .total { fill: none; stroke: var(--accent); stroke-width: 2.5; vector-effect: non-scaling-stroke; }
  .off .area { opacity: 0.04; }
  .off .total { stroke: var(--off); }
  .handle { cursor: grab; }
  .handle circle { fill: var(--raised); stroke: var(--label); stroke-width: 1.5; vector-effect: non-scaling-stroke; }
  .handle text { font: 600 12px var(--f-display); fill: var(--text); text-anchor: middle; pointer-events: none; }
  .handle.dim circle { stroke: var(--dim); fill: var(--bg); }
  .handle.dim text { fill: var(--off); }
  .handle.sel circle { stroke: var(--accent); stroke-width: 2.5; fill: #2a2212; }
  .axis { position: relative; height: 16px; font: 500 11px var(--f-value); color: var(--off); }
  .axis span { position: absolute; top: 2px; transform: translateX(-50%); }

  .strip { display: grid; grid-template-columns: repeat(8, 1fr); gap: 4px; margin-top: 8px; }
  .strip button {
    display: flex; align-items: center; justify-content: center; gap: 6px; height: 32px; border-radius: var(--r-sm);
    border: 1px solid var(--line); font: 600 13.5px var(--f-display); color: var(--label);
  }
  .strip button:hover { background: var(--raised); }
  .strip button.sel { border-color: var(--accent); color: var(--text); }
  .strip i { width: 6px; height: 6px; border-radius: 50%; background: var(--dim); }
  .strip .lit i { background: var(--accent); box-shadow: 0 0 5px var(--accent); }

  .params { display: flex; flex-wrap: wrap; gap: 12px 22px; align-items: flex-end; margin-top: 14px; }
  .stage { display: flex; flex-direction: column; gap: 6px; min-width: 150px; }
  .stage b { font: 700 16px var(--f-display); }
  .pow { align-self: flex-start; height: 28px; padding: 0 10px; border-radius: var(--r-sm); border: 1px solid var(--border-off);
         font: 600 13px var(--f-display); color: var(--label); }
  .pow.lit { color: var(--accent); border-color: #5a4114; }
  .cell { display: grid; grid-template-columns: 1fr auto; gap: 2px 10px; width: 210px; }
  .cell span { font: 600 11.5px var(--f-display); letter-spacing: 0.08em; text-transform: uppercase; color: var(--label); }
  .cell b { font: 500 13.5px var(--f-value); text-align: right; }
  .cell input { grid-column: 1 / -1; }
  .cell.level { width: 160px; }
  input[type='range'] { width: 100%; accent-color: var(--accent); height: 22px; cursor: pointer; }

  /* 3 Global EQ Presets bar */
  .eq-presets {
    display: flex;
    align-items: center;
    gap: 10px;
    flex-wrap: wrap;
    padding: 8px 10px;
    margin-bottom: 12px;
    border-radius: 9px;
    background: var(--bg);
    border: 1px solid var(--line);
  }
  .eqp-kicker {
    font: 700 10.5px/1 var(--f-display);
    letter-spacing: 0.1em;
    color: var(--label);
    padding: 0 2px;
  }
  .eqp-slots {
    display: flex;
    align-items: center;
    gap: 8px;
    flex: 1;
    flex-wrap: wrap;
  }
  .eqp-slot {
    display: inline-flex;
    align-items: center;
    gap: 2px;
    height: 30px;
    padding: 0 4px 0 3px;
    border-radius: 7px;
    background: var(--surface);
    border: 1px solid var(--border-off);
    transition: border-color 0.14s, background 0.14s;
  }
  .eqp-slot.active {
    border-color: var(--accent);
    background: rgba(56, 189, 248, 0.1);
  }
  .eqp-load {
    display: inline-flex;
    align-items: center;
    gap: 6px;
    height: 24px;
    padding: 0 7px;
    border-radius: 5px;
    color: var(--text);
    font: 600 12.5px/1 var(--f-display);
  }
  .eqp-load:disabled { color: var(--off); cursor: default; }
  .eqp-load:hover:not(:disabled) { background: rgba(255, 255, 255, 0.06); }
  .eqp-num {
    width: 16px;
    height: 16px;
    display: grid;
    place-items: center;
    border-radius: 4px;
    background: var(--raised);
    color: var(--label);
    font: 700 10.5px/1 var(--f-value);
  }
  .eqp-slot.active .eqp-num {
    background: var(--accent);
    color: var(--accent-ink);
  }
  .eqp-name {
    max-width: 112px;
    white-space: nowrap;
    overflow: hidden;
    text-overflow: ellipsis;
  }
  .eqp-btn {
    height: 22px;
    padding: 0 7px;
    border-radius: 5px;
    background: var(--raised);
    border: 1px solid var(--line);
    color: var(--label);
    font: 600 11px/1 var(--f-display);
    transition: color 0.12s, border-color 0.12s, background 0.12s;
  }
  .eqp-btn:hover { color: var(--accent); border-color: var(--accent); }
  .eqp-ico {
    width: 22px;
    height: 22px;
    display: grid;
    place-items: center;
    border-radius: 5px;
    color: var(--label);
    font-size: 11px;
  }
  .eqp-ico:hover { background: rgba(255, 255, 255, 0.08); color: var(--text); }
  .eqp-io {
    display: inline-flex;
    align-items: center;
    gap: 6px;
  }
  .eqp-io-btn {
    display: inline-flex;
    align-items: center;
    gap: 5px;
    height: 30px;
    padding: 0 10px;
    border-radius: 7px;
    background: var(--surface);
    border: 1px solid var(--border-off);
    color: var(--text);
    font: 600 12px/1 var(--f-display);
    transition: border-color 0.14s, color 0.14s, background 0.14s;
  }
  .eqp-io-btn:hover {
    border-color: var(--accent);
    color: var(--accent);
    background: rgba(56, 189, 248, 0.08);
  }
  .eq-modal-scrim {
    position: fixed;
    inset: 0;
    background: rgba(5, 8, 13, 0.72);
    z-index: 80;
  }
  .eq-modal {
    position: fixed;
    top: 50%;
    left: 50%;
    transform: translate(-50%, -50%);
    width: min(540px, 92vw);
    padding: 16px 18px;
    border-radius: 12px;
    background: var(--raised);
    border: 1px solid var(--border-off);
    box-shadow: 0 18px 48px rgba(0, 0, 0, 0.65);
    display: flex;
    flex-direction: column;
    gap: 10px;
    z-index: 81;
  }
  .eq-modal-head {
    display: flex;
    align-items: center;
    justify-content: space-between;
  }
  .eq-modal-head h3 {
    margin: 0;
    font: 700 16px/1.2 var(--f-display);
    color: var(--text);
  }
  .eq-modal-hint {
    margin: 0;
    font-size: 12.5px;
    color: var(--label);
  }
  .eq-modal-filebar {
    display: flex;
    align-items: center;
    gap: 8px;
  }
  .eq-modal-area {
    width: 100%;
    height: 140px;
    padding: 8px 10px;
    border-radius: 8px;
    background: var(--bg);
    border: 1px solid var(--line);
    color: var(--text);
    font: 500 11.5px/1.4 var(--f-value);
    resize: vertical;
  }
  .eq-modal-actions {
    display: flex;
    justify-content: flex-end;
    gap: 8px;
  }
</style>
