// Preset volume levelling (waveod_studio/level.py): the presets picked are played one at a time with the re-amp
// loop, the loudness of what their chain gives back over USB is measured (ITU-R BS.1770, LUFS), and each preset
// volume is moved so all reach the same target. The volume is a plain gain after the chain (volume x 0.02, 50 =
// unity, 100 at most = +6 dB), so the new volume follows from one measurement. Nothing is written before
// "Aplicar"; the old volumes are kept for "Desfazer".

import { errorText } from './api';
import { t, tn } from './i18n.svelte';
import { reamp } from './reamp.svelte';
import { isVacant, presetLabel, studio } from './store.svelte';
import type { LevelPlan, LevelRow, LevelUndo } from './types';

export const VOL_MAX = 100;
export const SILENT = -60;                  // level.py SILENT: quieter than this is not levelled

export type LevelStatus = 'ok' | 'same' | 'limit' | 'silent' | 'zero';
export interface Proposal extends LevelRow {
  next: number;            // the volume proposed
  change: number;          // dB
  after: number | null;    // the loudness it will have
  status: LevelStatus;
}

const db = (a: number, b: number) => 20 * Math.log10(a / b);

/** the loudest a preset can be made (its volume at 100), or null when it is silent */
export function reach(r: LevelRow): number | null {
  return r.lufs === null || r.lufs < SILENT || !r.volume ? null : r.lufs + db(VOL_MAX, r.volume);
}

/** each row's volume for the target; the ones that cannot reach it stay at 100 and say so */
export function propose(rows: LevelRow[], target: number): Proposal[] {
  return rows.map((r) => {
    if (r.lufs === null || r.lufs < SILENT) return { ...r, next: r.volume, change: 0, after: r.lufs, status: 'silent' };
    if (!r.volume) return { ...r, next: 0, change: 0, after: r.lufs, status: 'zero' };
    const want = r.volume * 10 ** ((target - r.lufs) / 20);
    const next = Math.max(1, Math.min(VOL_MAX, Math.round(want)));
    const change = db(next, r.volume);
    const status: LevelStatus = want > VOL_MAX + 0.5 ? 'limit' : next === r.volume ? 'same' : 'ok';
    return { ...r, next, change, after: r.lufs + change, status };
  });
}

/** a target all of them can reach: the median loudness, no louder than the quietest preset's reach (0.5 LU steps) */
export function defaultTarget(rows: LevelRow[]): number | null {
  const loud = rows.map((r) => r.lufs).filter((v): v is number => v !== null && v >= SILENT).sort((a, b) => a - b);
  if (!loud.length) return null;
  const mid = loud.length % 2 ? loud[(loud.length - 1) / 2] : (loud[loud.length / 2 - 1] + loud[loud.length / 2]) / 2;
  const reaches = rows.map(reach).filter((v): v is number => v !== null);
  return Math.floor(Math.min(mid, ...reaches) * 2) / 2;
}

class Level {
  open = $state(false);
  picked = $state<number[]>([]);           // the presets to measure
  rows = $state<LevelRow[]>([]);           // what the last run measured
  target = $state<number | null>(null);
  keep = $state<number[]>([]);             // rows left out of "Aplicar"
  plan = $state<LevelPlan | null>(null);
  undo = $state<LevelUndo | null>(null);
  cancelled = $state(false);

  get proposals() { return this.target === null ? [] : propose(this.rows, this.target); }
  get changes() {
    return this.proposals.filter((p) => !this.keep.includes(p.index) && (p.status === 'ok' || p.status === 'limit')
                                        && p.next !== p.volume);
  }

  async show() {
    this.open = true;
    void reamp.start();
    if (!this.picked.length) {
      const at = studio.picked ?? studio.rig?.index ?? 0, bank = at - (at % 4);
      this.picked = [0, 1, 2, 3].map((k) => bank + k).filter((i) => !isVacant(studio.presets[i]));
    }
    await Promise.all([this.replan(), this.readUndo()]);
  }

  close() { this.open = false; }

  toggle(i: number) {
    this.picked = this.picked.includes(i) ? this.picked.filter((x) => x !== i) : [...this.picked, i].sort((a, b) => a - b);
    void this.replan();
  }
  setPicked(list: number[]) {
    this.picked = list.filter((i) => !isVacant(studio.presets[i]));
    void this.replan();
  }
  toggleRow(i: number) {
    this.keep = this.keep.includes(i) ? this.keep.filter((x) => x !== i) : [...this.keep, i];
  }

  async replan() {
    try {
      this.plan = await studio.direct((b) => b.levelPlan(this.picked.length));
    } catch {
      this.plan = null;
    }
  }

  async readUndo() {
    try { this.undo = await studio.direct((b) => b.levelUndoInfo()); } catch { this.undo = null; }
  }

  /** the picked presets measured (the pedal's unsaved edits are asked about first: loading presets drops them) */
  async measure() {
    if (!this.picked.length) return;
    if (!reamp.loaded) { studio.say(t('level.no_sound'), 'error'); return; }
    const dirty = !!studio.rig?.dirty;
    if (!(await studio.keepEdits(t('level.loses')))) return;
    try {
      const r = await studio.callLong(t('level.measuring'), (b) => b.levelMeasure([...this.picked], dirty));
      this.rows = r.rows;
      this.cancelled = r.cancelled;
      this.keep = [];
      this.target = defaultTarget(r.rows);
      if (r.cancelled) studio.say(t('level.cancelled', { n: r.rows.length }));
    } catch (e) {
      studio.say(errorText(e), 'error');
    } finally {
      await studio.reread([]);
    }
  }

  /** the reference: the target becomes that preset's loudness */
  reference(index: number) {
    const r = this.rows.find((x) => x.index === index);
    if (r?.lufs != null) this.target = Math.round(r.lufs * 10) / 10;
  }

  async apply() {
    const ch = this.changes.map((p) => ({ index: p.index, volume: p.next }));
    if (!ch.length) return;
    const live = studio.rig && ch.some((c) => c.index === studio.rig!.index) ? !!studio.rig.dirty : false;
    if (live && !(await studio.keepEdits(t('level.apply_reloads', { label: presetLabel(studio.rig!.index) })))) return;
    try {
      const n = await studio.call((b) => b.levelApply(ch, live));
      const by = new Map(this.proposals.map((p) => [p.index, p]));
      this.rows = this.rows.map((r) => {
        const c = ch.find((x) => x.index === r.index), p = by.get(r.index);
        return c && p ? { ...r, volume: c.volume, lufs: p.after } : r;
      });
      studio.say(tn('level.applied', n));
    } catch (e) {
      studio.say(errorText(e), 'error');
    } finally {
      await studio.reread(ch.map((c) => c.index));
      await this.readUndo();
    }
  }

  async revert() {
    const dirty = !!studio.rig?.dirty;
    if (dirty && !(await studio.keepEdits(t('level.undo_reloads')))) return;
    try {
      const r = await studio.call((b) => b.levelUndo(dirty));
      this.rows = [];
      this.target = null;
      studio.say(r.skipped ? t('level.undone_skipped', { n: r.restored, skipped: r.skipped })
                           : tn('level.undone', r.restored));
    } catch (e) {
      studio.say(errorText(e), 'error');
    } finally {
      await studio.reread('all');
      await this.readUndo();
    }
  }
}

export const level = new Level();
