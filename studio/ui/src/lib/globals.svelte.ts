// The GLOBAL tab's state: the pedal's settings and global EQ (protocol 9). A change shows at once and goes to the
// pedal coalesced (one call at a time, the newest value of each setting); the pedal answers with all of them.

import { errorText } from './api';
import { EQ_LEVEL, STAGES } from './globalset';
import { studio } from './store.svelte';
import type { Setting, SettingChanges, SettingsReply } from './types';

export interface EqPreset {
  name: string;
  on: number;
  values: number[];
}

const EQ_PREF_KEY = 'waveod_eq_presets_v1';

class Globals {
  values = $state<Record<string, Setting> | null>(null);
  eq = $state<Setting[]>([]);
  error = $state('');                    // why there is nothing to show (an older waveod)
  stage = $state(2);                     // the EQ stage picked
  section = $state('eq');                // the section shown (the sidebar): 'eq' or a card's id
  sending = $state(false);
  eqPresets = $state<(EqPreset | null)[]>([null, null, null]);
  activeEqPreset = $state<number | null>(null);
  private presetsLoaded = false;
  private pending: Record<string, number> = {};         // name, or 'eq.k'
  private flat = $state<number[] | null>(null);         // the EQ before FLAT (VOLTAR puts it back)
  get canUndoFlat() { return this.flat !== null; }

  async enter() {
    if (!this.presetsLoaded) void this.loadEqPresets();
    try {
      this.take(await studio.call((b) => b.settings()));
      this.error = '';
    } catch (e) {
      this.error = errorText(e);
    }
  }

  private normalizePresets(raw: unknown): (EqPreset | null)[] {
    const out: (EqPreset | null)[] = [null, null, null];
    if (!Array.isArray(raw)) return out;
    for (let i = 0; i < 3; i++) {
      const it = raw[i];
      if (it && typeof it === 'object' && Array.isArray((it as EqPreset).values)) {
        const p = it as EqPreset;
        out[i] = {
          name: String(p.name || `EQ ${i + 1}`).slice(0, 24),
          on: p.on ? 1 : 0,
          values: p.values.map((x) => Number(x) || 0),
        };
      }
    }
    return out;
  }

  async loadEqPresets() {
    this.presetsLoaded = true;
    try {
      const prefs = await studio.direct((b) => b.prefs());
      if (prefs && Array.isArray(prefs.eqPresets)) {
        this.eqPresets = this.normalizePresets(prefs.eqPresets);
        return;
      }
    } catch { /* fallback to localStorage */ }
    try {
      const s = localStorage.getItem(EQ_PREF_KEY);
      if (s) this.eqPresets = this.normalizePresets(JSON.parse(s));
    } catch { /* ignore */ }
  }

  private persistEqPresets() {
    const plain = this.eqPresets.map((p) => (p ? { name: p.name, on: p.on, values: [...p.values] } : null));
    try { localStorage.setItem(EQ_PREF_KEY, JSON.stringify(plain)); } catch { /* ignore */ }
    void studio.direct((b) => b.setPrefs({ eqPresets: plain })).catch(() => {});
  }

  saveEqPreset(idx: number) {
    if (idx < 0 || idx >= 3 || !this.eq.length) return;
    const prev = this.eqPresets[idx];
    const next: EqPreset = {
      name: prev?.name || `EQ ${idx + 1}`,
      on: this.value('eq_on') ? 1 : 0,
      values: this.eq.map((s) => s.value),
    };
    const arr = [...this.eqPresets];
    arr[idx] = next;
    this.eqPresets = arr;
    this.activeEqPreset = idx;
    this.persistEqPresets();
    studio.say(`Preset de EQ Global salvo em "${next.name}"`);
  }

  applyEqPreset(idx: number) {
    const p = this.eqPresets[idx];
    if (!p || !this.eq.length) return;
    this.set('eq_on', p.on ? 1 : 0);
    p.values.forEach((val, k) => {
      if (k < this.eq.length) this.setEq(k, val);
    });
    this.activeEqPreset = idx;
    studio.say(`EQ Global carregado: ${p.name}`);
  }

  async renameEqPreset(idx: number) {
    const cur = this.eqPresets[idx];
    const currentName = cur?.name || `EQ ${idx + 1}`;
    const got = await studio.askText({
      title: `Renomear Preset ${idx + 1}`,
      text: `Escolha um nome para o preset de EQ Global (ex.: Fone, PA, Caixa FRFR):`,
      input: { value: currentName, max: 20 },
      actions: [
        { id: 'save', label: 'Salvar', kind: 'primary' },
        { id: 'cancel', label: 'Cancelar' },
      ],
    });
    if (got?.id !== 'save' || !got.value) return;
    const arr = [...this.eqPresets];
    arr[idx] = cur
      ? { ...cur, name: got.value }
      : { name: got.value, on: this.value('eq_on') ? 1 : 0, values: this.eq.map((s) => s.value) };
    this.eqPresets = arr;
    this.persistEqPresets();
  }

  getEqPresetExport(idx: number | null): { filename: string; json: string; label: string } | null {
    const clean = (vals: number[]) => vals.map((v) => Number(Number(v).toFixed(2)));
    if (idx !== null && idx >= 0 && idx < 3) {
      const p = this.eqPresets[idx];
      if (!p) return null;
      const safe = (p.name || `EQ-${idx + 1}`).replace(/[^a-zA-Z0-9_-]+/g, '_');
      return {
        filename: `${safe}.json`,
        label: p.name,
        json: JSON.stringify({
          format: 'waveod-global-eq-preset',
          version: 1,
          name: p.name,
          on: p.on ? 1 : 0,
          values: clean(p.values),
        }, null, 2),
      };
    }
    return {
      filename: 'waveod-global-eq-atual.json',
      label: 'EQ Atual',
      json: JSON.stringify({
        format: 'waveod-global-eq-preset',
        version: 1,
        name: 'EQ Global Atual',
        on: this.value('eq_on') ? 1 : 0,
        values: clean(this.eq.map((s) => s.value)),
      }, null, 2),
    };
  }

  async importEqPresetsFromText(raw: string, targetSlot?: number) {
    try {
      const data = JSON.parse(raw) as {
        format?: string;
        presets?: unknown;
        current?: { on?: number; values?: number[] };
        values?: number[];
        name?: string;
        on?: number;
      };
      if (Array.isArray(data.presets)) {
        this.eqPresets = this.normalizePresets(data.presets);
        this.persistEqPresets();
        const firstIdx = this.eqPresets.findIndex((p) => p !== null);
        if (firstIdx >= 0) {
          this.applyEqPreset(firstIdx);
        } else if (data.current && Array.isArray(data.current.values)) {
          this.set('eq_on', data.current.on ? 1 : 0);
          data.current.values.forEach((v, k) => { if (k < this.eq.length) this.setEq(k, v); });
        }
        studio.say('Presets de EQ Global importados com sucesso');
        return;
      }
      if (Array.isArray(data.values)) {
        const slot = targetSlot !== undefined ? targetSlot : (this.activeEqPreset ?? 0);
        const arr = [...this.eqPresets];
        arr[slot] = { name: data.name || `EQ ${slot + 1}`, on: data.on ? 1 : 0, values: data.values.map((x) => Number(x) || 0) };
        this.eqPresets = arr;
        this.persistEqPresets();
        studio.say(`Preset "${arr[slot]!.name}" importado no Slot ${slot + 1}`);
        return;
      }
      throw new Error('Arquivo de EQ inválido');
    } catch (e) {
      studio.say(`Falha ao importar EQ: ${errorText(e)}`, 'error');
    }
  }

  private take(r: SettingsReply) {
    const { eq, ...rest } = r;
    const values = rest as Record<string, Setting>;
    if (!values.theme && values.cursor) {
      const encodedTheme = Math.max(0, Math.min(4, Math.round((values.cursor.step ?? 1) - 1)));
      values.theme = { value: encodedTheme, min: 0, max: 4, step: 1, ro: false };
    }
    for (const k of Object.keys(this.pending)) {         // still on its way: what the user set stays
      if (k.startsWith('eq.')) {
        const idx = Number(k.slice(3));
        if (eq[idx]) eq[idx].value = this.pending[k];
      } else if (values[k]) values[k].value = this.pending[k];
    }
    this.values = values;
    this.eq = eq;
  }

  value(name: string) { return this.values?.[name]?.value ?? 0; }

  // ---------------------------------------------------------------- SISTEMA: the CPU's temperature (model/sysmon.h)
  /** degrees C now, highest and lowest since the pedal started; null = unknown (no reading, or an older waveod) */
  temp(name: 'cpu_temp' | 'cpu_temp_max' | 'cpu_temp_min'): number | null {
    const v = this.values?.[name]?.value as number | null | undefined;
    return typeof v === 'number' ? v : null;
  }
  get hasTemp() { return !!this.values && 'cpu_temp' in this.values; }
  history = $state<{ t: number; v: number }[]>([]);     // readings while SISTEMA is open (this window)
  private watching = 0;

  /** SISTEMA open: the settings read again every two seconds (the temperature moves; the rest stays as it is) */
  async watchSystem() {
    const ticket = ++this.watching;
    while (ticket === this.watching && this.section === 'system' && studio.screen === 'global' && studio.online) {
      if (!this.sending && !Object.keys(this.pending).length) {
        try {
          this.take(await studio.call((b) => b.settings()));
          const t = this.temp('cpu_temp');
          if (t !== null) this.history = [...this.history, { t: Date.now(), v: t }].slice(-900);    // 30 min
        } catch { /* the next try */ }
      }
      await new Promise((r) => setTimeout(r, 2000));
    }
  }
  stopSystem() { this.watching++; }

  set(name: string, v: number) {
    const s = this.values?.[name];
    if (!s || s.ro) return;
    v = Math.min(s.max, Math.max(s.min, Math.round(v)));
    if (s.value === v && !(name in this.pending)) return;
    s.value = v;
    this.queue(name, v);
  }

  setEq(k: number, v: number) {
    const s = this.eq[k];
    if (!s) return;
    v = Math.min(s.max, Math.max(s.min, v));
    v = s.step >= 1 ? Math.round(v) : Math.round(v * 100) / 100;
    if (s.value === v) return;
    s.value = v;
    this.flat = null;
    this.queue(`eq.${k}`, v);
  }

  /** FLAT: every gain to 0 dB, both cuts off, the level to 50 (scr_eq.c); VOLTAR puts the EQ back */
  flatten() {
    const before = this.eq.map((s) => s.value);
    for (const st of STAGES) {
      if (st.g >= 0) this.setEq(st.g, 0);
      if (st.kind === 'lowcut' || st.kind === 'highcut') this.setEq(st.on, 0);
    }
    this.setEq(EQ_LEVEL, 50);
    this.flat = before;
  }

  undoFlat() {
    const f = this.flat;
    if (!f) return;
    f.forEach((v, k) => this.setEq(k, v));
    this.flat = null;
  }

  private queue(key: string, v: number) {
    this.pending[key] = v;
    if (!this.sending) void this.flush();
  }

  private async flush() {
    this.sending = true;
    try {
      while (Object.keys(this.pending).length) {
        const batch = this.pending;
        this.pending = {};
        const changes: SettingChanges = {};
        const eq: Record<number, number> = {};
        for (const [k, v] of Object.entries(batch)) {
          if (k === 'theme') eq[31] = v;
          else if (k.startsWith('eq.')) eq[Number(k.slice(3))] = v;
          else changes[k] = v;
        }
        if (Object.keys(eq).length) changes.eq = eq;
        try {
          this.take(await studio.call((b) => b.setSettings(changes)));
        } catch (e) {
          studio.say(errorText(e), 'error');
          await this.enter();                           // what the pedal really has
        }
      }
    } finally {
      this.sending = false;
    }
  }
}

export const globals = new Globals();
