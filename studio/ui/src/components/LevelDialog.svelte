<!--
  Preset volume levelling (lib/level.svelte.ts). First the presets to measure (a bank's four by default), with
  what the run needs: a sound in Reamp, the expression pedal at the toe, the guitar quiet. Then each measured
  preset with its loudness and the volume that brings it to the target; the target is the median by default (no
  louder than the quietest preset can reach) or a reference preset's. "Aplicar" writes the ticked ones.
-->
<script lang="ts">
  import Icon from './Icon.svelte';
  import { level, type Proposal } from '../lib/level.svelte';
  import { reamp } from '../lib/reamp.svelte';
  import { isVacant, presetLabel, studio } from '../lib/store.svelte';
  import { decimal, t, tn } from '../lib/i18n.svelte';

  let picking = $state(!level.rows.length);
  const props = $derived(level.proposals);
  const changes = $derived(level.changes);

  const num = (v: number, d = 1) => `${v < 0 ? '−' : ''}${decimal(Math.abs(v).toFixed(d))}`;
  const signed = (v: number) => `${v > 0.05 ? '+' : ''}${num(v)}`;
  const duration = (s: number) => (s < 90 ? t('level.seconds', { n: Math.round(s) }) : t('level.minutes', { n: Math.round(s / 60) }));

  const banks = $derived.by(() => {
    const out: { b: number; list: number[] }[] = [];
    for (let b = 0; b < 60; b++) {
      const list = [0, 1, 2, 3].map((k) => b * 4 + k).filter((i) => !isVacant(studio.presets[i]));
      if (list.length) out.push({ b, list });
    }
    return out;
  });
  const all = $derived(banks.flatMap((x) => x.list));
  const here = $derived.by(() => {
    const at = studio.picked ?? studio.rig?.index ?? 0, bank = at - (at % 4);
    return [0, 1, 2, 3].map((k) => bank + k);
  });
  function toggleBank(list: number[]) {
    const on = list.every((i) => level.picked.includes(i));
    level.setPicked(on ? level.picked.filter((i) => !list.includes(i)) : [...new Set([...level.picked, ...list])].sort((a, b) => a - b));
  }

  // the time a run takes follows the loop (a sound opened or its loop changed while this is open)
  $effect(() => {
    void reamp.info?.start;
    void reamp.info?.end;
    void level.replan();
  });

  async function measure() {
    reamp.open = false;                     // its panel would cover this one's buttons; the loop is locked anyway
    await level.measure();
    if (level.rows.length) picking = false;
  }

  function status(p: Proposal): { text: string; tone: string } {
    switch (p.status) {
      case 'silent': return { text: t('level.st_silent'), tone: 'muted' };
      case 'zero': return { text: t('level.st_zero'), tone: 'muted' };
      case 'same': return { text: t('level.st_same'), tone: 'ok' };
      case 'limit': return { text: t('level.st_limit', { lufs: num(p.after ?? 0) }), tone: 'warn' };
      default: return { text: '', tone: '' };
    }
  }

  function key(e: KeyboardEvent) {
    if (e.key === 'Escape' && !studio.progress && !studio.dialog) {
      e.stopPropagation();
      level.close();
    }
  }
  function take(node: HTMLElement) { node.focus(); }
</script>

<div class="veil" role="presentation" onclick={() => !studio.progress && level.close()}></div>
<div class="sheet" role="dialog" aria-modal="true" aria-labelledby="level-title" tabindex="-1" onkeydown={key} use:take>
  <header>
    <div class="title">
      <span class="kicker">{t('level.kicker')}</span>
      <h3 id="level-title">{t('level.title')}</h3>
    </div>
    <div class="sound">
      <Icon name="file" size={15} stroke={2} />
      {#if reamp.loaded}
        <span title={reamp.info?.name}>{reamp.info?.name}</span>
        {#if level.plan}<b>{t('level.loop', { s: decimal(level.plan.loop.toFixed(1)) })}</b>{/if}
      {:else}
        <span class="none">{t('level.no_sound_short')}</span>
      {/if}
      <button class="link" onclick={() => { reamp.open = true; void reamp.start(); }}>{t('level.open_reamp')}</button>
    </div>
    <button class="close" onclick={() => level.close()} aria-label={t('reamp.close')}><Icon name="close" size={18} stroke={2.2} /></button>
  </header>

  {#if picking}
    {#if !reamp.loaded}
      <p class="warn">{t('level.no_sound')}</p>
    {:else if reamp.st && !reamp.st.available}
      <p class="warn">{t('reamp.unavailable')}</p>
    {/if}
    <ul class="hints">
      <li>{t('level.hint_exp')}</li>
      <li>{t('level.hint_quiet')}</li>
      <li>{t('level.hint_where')}</li>
    </ul>

    <div class="quick">
      <span class="n">{t('level.pick')}</span>
      <button class="chip" onclick={() => level.setPicked(here)}>{t('level.pick_bank', { bank: presetLabel(here[0]).slice(0, 2) })}</button>
      <button class="chip" onclick={() => level.setPicked(all)}>{t('level.pick_all', { n: all.length })}</button>
      <button class="chip" onclick={() => level.setPicked([])}>{t('level.pick_none')}</button>
    </div>
    <div class="banks">
      {#each banks as { b, list } (b)}
        {@const on = list.every((i) => level.picked.includes(i))}
        <div class="bank">
          <button class="num" class:on onclick={() => toggleBank(list)} aria-pressed={on}
                  aria-label={t('level.bank_aria', { bank: String(b + 1).padStart(2, '0') })}>{String(b + 1).padStart(2, '0')}</button>
          {#each [0, 1, 2, 3] as k (k)}
            {@const i = b * 4 + k}
            {#if list.includes(i)}
              <button class="pre" class:on={level.picked.includes(i)} aria-pressed={level.picked.includes(i)} onclick={() => level.toggle(i)}>
                <span class="lab">{presetLabel(i)}</span>
                <span class="nm">{studio.presets[i]?.name || t('ctl.unnamed')}</span>
              </button>
            {:else}
              <span class="pre gap"></span>
            {/if}
          {/each}
        </div>
      {/each}
    </div>

    <footer>
      <p>{level.picked.length ? tn('level.plan', level.picked.length, { time: duration(level.plan?.total ?? 0) }) : t('level.pick_some')}</p>
      {#if level.rows.length}<button class="ghost" onclick={() => (picking = false)}>{t('level.back_results')}</button>{/if}
      <button class="primary" disabled={!level.picked.length || !reamp.loaded || reamp.st?.available === false} onclick={measure}>
        <Icon name="play" size={15} stroke={2.2} /> {tn('level.measure', level.picked.length)}
      </button>
    </footer>
  {:else}
    <div class="target">
      <label>
        <span class="n">{t('level.target')}</span>
        <span class="field">
          <input type="number" step="0.5" min="-60" max="0" value={level.target ?? ''}
                 oninput={(e) => { const v = Number(e.currentTarget.value); if (e.currentTarget.value !== '' && Number.isFinite(v)) level.target = v; }} />
          <i>LUFS</i>
        </span>
      </label>
      <label>
        <span class="n">{t('level.reference')}</span>
        <select value="" onchange={(e) => { level.reference(Number(e.currentTarget.value)); e.currentTarget.value = ''; }}>
          <option value="" disabled>{t('level.reference_pick')}</option>
          {#each level.rows.filter((r) => r.lufs !== null) as r (r.index)}
            <option value={String(r.index)}>{r.label} {r.name} · {num(r.lufs!)} LUFS</option>
          {/each}
        </select>
      </label>
      <p class="why">{t('level.target_hint')}</p>
    </div>

    <div class="table" role="table" aria-label={t('level.title')}>
      <div class="row head" role="row">
        <span role="columnheader"></span>
        <span role="columnheader">{t('level.col_preset')}</span>
        <span role="columnheader" class="r">{t('level.col_measured')}</span>
        <span role="columnheader" class="r">{t('level.col_volume')}</span>
        <span role="columnheader" class="r">{t('level.col_change')}</span>
        <span role="columnheader">{t('level.col_note')}</span>
      </div>
      {#each props as p (p.index)}
        {@const s = status(p)}
        {@const can = (p.status === 'ok' || p.status === 'limit') && p.next !== p.volume}
        <div class="row" role="row" class:off={!can || level.keep.includes(p.index)}>
          <span role="cell">
            <input type="checkbox" checked={can && !level.keep.includes(p.index)} disabled={!can}
                   aria-label={t('level.apply_row', { label: p.label })} onchange={() => level.toggleRow(p.index)} />
          </span>
          <span role="cell" class="who"><b>{p.label}</b> {p.name || t('ctl.unnamed')}</span>
          <span role="cell" class="r val">{p.lufs === null ? '—' : `${num(p.lufs)} LUFS`}</span>
          <span role="cell" class="r val">{p.volume}{#if p.next !== p.volume}<i> → </i><b>{p.next}</b>{/if}</span>
          <span role="cell" class="r val" class:up={p.change > 0.05} class:down={p.change < -0.05}>
            {p.status === 'silent' || p.status === 'zero' ? '—' : `${signed(p.change)} dB`}
          </span>
          <span role="cell" class="note {s.tone}">{s.text}</span>
        </div>
      {/each}
    </div>
    {#if level.cancelled}<p class="note-line">{t('level.partial')}</p>{/if}

    <footer>
      {#if level.undo}
        <button class="link" onclick={() => level.revert()} title={level.undo.created.replace('T', ' ')}>
          {tn('level.undo', level.undo.count)}
        </button>
      {/if}
      <p></p>
      <button class="ghost" onclick={() => (picking = true)}>{t('level.again')}</button>
      <button class="primary" disabled={!changes.length} onclick={() => level.apply()}>
        <Icon name="save" size={15} stroke={2.1} /> {tn('level.apply', changes.length)}
      </button>
    </footer>
  {/if}
</div>

<style>
  /* under the Reamp panel (55: a sound can be opened from here), the toasts (58) and the questions (60) */
  .veil { position: fixed; inset: 0; z-index: 51; background: rgba(5, 5, 4, 0.62); animation: fade 0.18s; }
  .sheet {
    position: fixed; z-index: 52; left: 50%; top: 50%; transform: translate(-50%, -50%);
    width: min(940px, calc(100vw - 48px)); height: min(760px, calc(100vh - 48px));
    display: flex; flex-direction: column; padding: 20px 24px 18px; border-radius: 14px;
    background: var(--raised); border: 1px solid var(--border-off); box-shadow: var(--float-shadow);
    animation: rise 0.24s var(--ease-out);
  }
  .sheet:focus { outline: none; }
  header { display: flex; align-items: center; gap: 16px; margin-bottom: 12px; }
  .title { display: flex; flex-direction: column; }
  .kicker { font: 600 12px var(--f-display); letter-spacing: 0.08em; text-transform: uppercase; color: var(--accent); }
  h3 { margin: 2px 0 0; font: 700 24px/1.1 var(--f-display); }
  .sound { display: flex; align-items: center; gap: 8px; margin-left: auto; min-width: 0; font: 500 13px var(--f-value); color: var(--label); }
  .sound span { overflow: hidden; text-overflow: ellipsis; white-space: nowrap; max-width: 260px; }
  .sound b { font-weight: 500; color: var(--off); white-space: nowrap; }
  .sound .none { color: var(--off); }
  .link { font: 600 13px var(--f-display); color: var(--accent); white-space: nowrap; }
  .link:hover { text-decoration: underline; }
  .close { display: grid; place-items: center; width: 34px; height: 34px; border-radius: var(--r-sm); color: var(--label); }
  .close:hover { background: var(--track); color: var(--text); }

  .warn { margin: 0 0 10px; font: 500 13.5px/1.4 var(--f-body); color: var(--error); }
  .hints { margin: 0 0 12px; padding: 10px 14px 10px 30px; border-radius: 10px; background: var(--bg);
           font: 400 13px/1.55 var(--f-body); color: var(--label); }
  .quick { display: flex; align-items: center; gap: 8px; margin-bottom: 8px; }
  .n { font: 600 12px var(--f-display); letter-spacing: 0.08em; text-transform: uppercase; color: var(--label); }
  .quick .n { margin-right: 4px; }
  .chip { height: 30px; padding: 0 12px; border-radius: 15px; border: 1px solid var(--border-off); font: 600 13px var(--f-display); }
  .chip:hover { background: var(--track); }

  .banks { flex: 1; min-height: 0; overflow-y: auto; border-top: 1px solid var(--line); }
  .bank { display: grid; grid-template-columns: 40px repeat(4, minmax(0, 1fr)); gap: 6px; padding: 4px 2px; border-bottom: 1px solid var(--line); }
  .num { font: 600 13px var(--f-value); color: var(--off); border-radius: var(--r-sm); }
  .num:hover { background: var(--track); color: var(--text); }
  .num.on { color: var(--accent); }
  .pre { display: flex; align-items: baseline; gap: 8px; min-width: 0; height: 32px; padding: 0 10px; border-radius: var(--r-sm);
         border: 1px solid transparent; text-align: left; }
  .pre:hover { background: var(--track); }
  .pre.on { border-color: var(--accent); background: color-mix(in srgb, var(--accent) 12%, transparent); }
  .pre.gap { pointer-events: none; }
  .lab { font: 600 12px var(--f-value); color: var(--label); }
  .nm { font: 600 14px var(--f-display); overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
  .pre:not(.on) .nm { color: var(--label); }

  .target { display: grid; grid-template-columns: auto minmax(220px, 320px) 1fr; gap: 18px; align-items: end; margin-bottom: 12px; }
  .target label { display: flex; flex-direction: column; gap: 5px; }
  .field { display: flex; align-items: center; gap: 6px; }
  .field input { width: 92px; height: 34px; padding: 0 8px; border-radius: var(--r-sm); border: 1px solid var(--border-off);
                 background: var(--bg); font: 600 15px var(--f-value); color: var(--text); }
  .field i { font: 500 13px var(--f-value); color: var(--label); font-style: normal; }
  .target select { height: 34px; }
  .why { margin: 0; font: 400 12.5px/1.45 var(--f-body); color: var(--off); }

  .table { flex: 1; min-height: 0; overflow-y: auto; border-top: 1px solid var(--line); }
  .row { display: grid; grid-template-columns: 28px minmax(160px, 1.4fr) 110px 96px 90px minmax(140px, 1fr); gap: 12px;
         align-items: center; min-height: 40px; padding: 4px 2px; border-bottom: 1px solid var(--line); }
  .row.head { position: sticky; top: 0; min-height: 32px; background: var(--raised); font: 600 11.5px var(--f-display);
              letter-spacing: 0.08em; text-transform: uppercase; color: var(--label); z-index: 1; }
  .row.off .who, .row.off .val { color: var(--off); }
  .row input[type='checkbox'] { accent-color: var(--accent); width: 16px; height: 16px; cursor: pointer; }
  .who { font: 600 14.5px var(--f-display); overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
  .who b { font: 600 12.5px var(--f-value); color: var(--label); margin-right: 6px; }
  .r { text-align: right; }
  .val { font: 500 14px var(--f-value); }
  .val i { font-style: normal; color: var(--off); }
  .val.up { color: var(--ok); }
  .val.down { color: var(--accent); }
  .note { font: 500 12.5px/1.35 var(--f-body); color: var(--label); }
  .note.warn { color: var(--warn, var(--accent)); }
  .note.muted { color: var(--off); }
  .note-line { margin: 8px 0 0; font: 500 13px var(--f-body); color: var(--label); }

  footer { display: flex; align-items: center; gap: 12px; margin-top: 14px; }
  footer p { margin: 0 auto 0 0; font: 500 13.5px/1.4 var(--f-body); color: var(--label); }
  .ghost, .primary { display: flex; align-items: center; gap: 7px; height: 38px; padding: 0 16px; border-radius: var(--r-md);
                     font: 700 14px var(--f-display); white-space: nowrap; }
  .ghost { border: 1px solid var(--border-off); }
  .ghost:hover { background: var(--track); }
  .primary { background: var(--accent); color: var(--accent-ink); }
  .primary:disabled { opacity: 0.4; cursor: default; }
  @keyframes fade { from { opacity: 0; } }
  @keyframes rise { from { opacity: 0; transform: translate(-50%, -48%); } }
  @media (prefers-reduced-motion: reduce) { .veil, .sheet { animation: none; } }
</style>
