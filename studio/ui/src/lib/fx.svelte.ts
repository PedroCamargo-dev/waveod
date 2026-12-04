// The effects screen's state: waveod's effect library on the pedal (protocol 5), the module shown, and module
// files on their way in.

import { errorText } from './api';
import { num, t, tn } from './i18n.svelte';
import { studio } from './store.svelte';
import type { FxLibrary, FxModule, ModulePick } from './types';

class Effects {
  lib = $state<FxLibrary | null>(null);
  picked = $state<number | null>(null);         // module id
  picks = $state<ModulePick[] | null>(null);    // files chosen, before installing
  selected = $state<number[]>([]);              // module ids checked for batch removal
  private lastToggled: number | null = null;
  private readFor = -1;                         // the connection the library was read on
  private readGen = 0;                          // studio.libraryGen then (a pack installed modules since)

  get module(): FxModule | null {
    return this.lib?.modules.find((m) => m.id === this.picked) ?? null;
  }

  get selectedModules(): FxModule[] {
    if (!this.lib || !this.selected.length) return [];
    const set = new Set(this.selected);
    return this.lib.modules.filter((m) => set.has(m.id));
  }

  get selectedSize(): number {
    return this.selectedModules.reduce((sum, m) => sum + m.size, 0);
  }

  get allSelected(): boolean {
    const n = this.lib?.modules.length ?? 0;
    return n > 0 && this.selected.length === n;
  }

  isSelected(id: number): boolean {
    return this.selected.includes(id);
  }

  toggleSelect(id: number, orderedIds?: number[], shift = false) {
    const want = !this.selected.includes(id);
    if (shift && orderedIds && this.lastToggled !== null) {
      const a = orderedIds.indexOf(this.lastToggled);
      const b = orderedIds.indexOf(id);
      if (a >= 0 && b >= 0) {
        const [lo, hi] = a < b ? [a, b] : [b, a];
        const range = orderedIds.slice(lo, hi + 1);
        const set = new Set(this.selected);
        for (const r of range) {
          if (want) set.add(r);
          else set.delete(r);
        }
        this.selected = [...set];
        this.lastToggled = id;
        return;
      }
    }
    this.selected = want ? [...this.selected, id] : this.selected.filter((x) => x !== id);
    this.lastToggled = id;
  }

  toggleAll() {
    if (this.allSelected) {
      this.clearSelection();
    } else {
      this.selected = (this.lib?.modules ?? []).map((m) => m.id);
      this.lastToggled = null;
    }
  }

  clearSelection() {
    this.selected = [];
    this.lastToggled = null;
  }

  /** the screen is shown: the library read once per connection (it changes only through this screen) */
  async enter() {
    const c = studio.link?.connections ?? 0;
    if (this.lib && this.readFor === c && this.readGen === studio.libraryGen) return;
    try {
      const gen = studio.libraryGen;
      this.take(await studio.callLong(t('fx.reading'), (b) => b.library()));
      this.readFor = c;
      this.readGen = gen;
    } catch (e) {
      studio.say(errorText(e), 'error');
    }
  }

  private take(lib: FxLibrary) {
    if (this.lib) void studio.reloadCatalogs();   // the grid's browser lists the modules: read its menus again
    this.lib = lib;
    if (!lib.modules.some((m) => m.id === this.picked)) this.picked = lib.modules[0]?.id ?? null;
    const valid = new Set(lib.modules.map((m) => m.id));
    this.selected = this.selected.filter((id) => valid.has(id));
    if (this.lastToggled !== null && !valid.has(this.lastToggled)) this.lastToggled = null;
  }

  async pick() {
    try {
      const p = await studio.call((b) => b.pickModules());
      if (p?.length) this.picks = p;
    } catch (e) {
      studio.say(errorText(e), 'error');
    }
  }

  /** the module installed with the same id, if any (a file replaces it) */
  installed(id: number | undefined) {
    return id === undefined ? null : this.lib?.modules.find((m) => m.id === id) ?? null;
  }

  async install() {
    const good = (this.picks ?? []).filter((p) => !p.error);
    if (!good.length) return;
    this.picks = null;
    try {
      this.take(await studio.callLong(t('fx.writing'), (b) => b.installModules(good.map((p) => p.path))));
      this.picked = good[good.length - 1].id ?? this.picked;
      studio.say(t('fx.installed', { names: good.map((p) => p.name).join(', ') }));
    } catch (e) {
      studio.say(errorText(e), 'error');
    }
  }

  async remove(m: FxModule) {
    const id = await studio.ask({
      title: t('fx.remove_title', { name: m.name }),
      text: t('fx.remove_text', { name: m.name }),
      actions: [{ id: 'go', label: t('common.remove'), kind: 'danger' }, { id: 'cancel', label: t('common.cancel') }],
    });
    if (id !== 'go') return;
    try {
      this.take(await studio.callLong(t('fx.writing'), (b) => b.removeModules([m.id])));
      studio.say(t('fx.removed', { name: m.name }));
    } catch (e) {
      studio.say(errorText(e), 'error');
    }
  }

  async removeSelected() {
    const mods = this.selectedModules;
    if (!mods.length) return;
    if (mods.length === 1) {
      await this.remove(mods[0]);
      return;
    }
    const names = mods.length <= 6
      ? mods.map((m) => m.name).join(', ')
      : `${mods.slice(0, 5).map((m) => m.name).join(', ')} (+${mods.length - 5})`;
    const totalBytes = mods.reduce((sum, m) => sum + m.size, 0);
    const id = await studio.ask({
      title: tn('fx.remove_many_title', mods.length),
      text: t('fx.remove_many_text', { names, size: kb(totalBytes) }),
      actions: [
        { id: 'go', label: tn('fx.remove_n', mods.length), kind: 'danger' },
        { id: 'cancel', label: t('common.cancel') },
      ],
    });
    if (id !== 'go') return;
    try {
      this.take(await studio.callLong(t('fx.writing'), (b) => b.removeModules(mods.map((m) => m.id))));
      this.clearSelection();
      studio.say(tn('fx.removed_many', mods.length));
    } catch (e) {
      studio.say(errorText(e), 'error');
    }
  }
}

/** a value as the pedal writes it: the parameter's printf format ('%.1f dB', 'x%.2f', '%.0f%%') */
export function fxValue(unit: string, v: number) {
  if (!unit) return Number.isInteger(v) ? String(v) : v.toFixed(2);
  return unit.replace(/%\.?(\d*)f/, (_, n) => v.toFixed(n === '' ? 6 : Number(n))).replace('%%', '%');
}

export function kb(n: number) {
  return n < 1024 ? `${n} B` : n < 100 * 1024 ? `${num(n / 1024, 1)} KB` : `${Math.round(n / 1024)} KB`;
}

export const effects = new Effects();
