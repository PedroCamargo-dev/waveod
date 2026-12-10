// The controls editor's state: a preset's control table (or the pedal's global one) as a draft, edited like the
// pedal's CONTROLES / PARA ONDE screens (lib/controls.ts). On the preset that plays (protocol 23: `live`) the pedal
// plays the draft as it changes, links and modulators heard at once, and Save stores it with the preset's other
// edits (the pedal's SAVE); elsewhere nothing reaches the pedal before Save writes the stored preset.

import { errorText } from './api';
import * as C from './controls';
import { t, tn } from './i18n.svelte';
import { presetLabel, studio, type Screen } from './store.svelte';
import type { CtlBlock, CtlLink, CtlTable, ModSettings } from './types';

export interface CtlOpen {
  kind: 'preset' | 'global';
  index: number;                    // the preset (-1 for the global table)
  name: string;
  own: boolean;                     // the preset stores a table of its own
  from: Screen;                     // the screen the editor replaces while open (Presets, or the GRID's live preset)
}

const snapshot = (t: CtlTable, mods: ModSettings[] | null) => JSON.stringify([
  t.links.filter((l) => !C.unset(l)), t.colour, t.label.map((s) => s.toUpperCase()), C.keymodes(t), C.sceneColours(t), mods,
]);

class Ctl {
  open = $state<CtlOpen | null>(null);
  loading = $state(false);
  busy = $state(false);
  table = $state<CtlTable>({ links: [], colour: [], label: [], keymode: [] });
  mods = $state<ModSettings[] | null>(null);
  glob = $state<CtlTable | null>(null);
  blocks = $state<CtlBlock[]>([]);
  knobs = $state<Record<string, number[]>>({});
  scenes = $state<string[]>(['', '', '', '']);
  bpm = $state(120);                  // the preset's tempo: the modulators' synced rates
  mode = $state(C.STOMP);
  key = $state(C.A);
  sel = $state<number | null>(null);
  extra = $state<number[]>([]);       // MIDI keys added here that have no link yet
  /** the preset that plays, edited live: every change goes to the pedal at once, unstored (protocol 23) */
  live = $state(false);
  /** it was live and another preset plays now: changes are no longer heard (shown in the header) */
  liveLost = $state(false);
  private base = '';
  private opened: { table: CtlTable; mods: ModSettings[] | null } | null = null;   // live: the table as opened
  private cleanAtOpen = false;        // live: the preset had no unsaved edits then (a discard loads it again)
  private sent = '';                  // live: the draft the pedal plays
  private sending = false;
  private failedSnap = '';            // live: the draft the pedal did not take (not sent again until it changes)
  private liveError = '';             // ... and why (told once)

  get isGlobal() { return this.open?.kind === 'global'; }
  get dirty() { return !!this.open && snapshot(this.table, this.mods) !== this.base; }
  /** the draft as the pedal would be told it (live: what goes out on each change) */
  get draft() { return snapshot(this.table, this.mods); }
  get link(): CtlLink | null { return this.sel === null ? null : this.table.links[this.sel] ?? null; }

  // ---------------------------------------------------------------- open, close, write
  /** the editor shows in place of this screen */
  showsOn(screen: Screen) { return this.open?.from === screen; }

  async openPreset(index: number, from: Screen = 'presets') {
    if (this.open && !(await this.close())) return;     // one opened on another screen, with changes
    const r = studio.rig;
    const live = studio.canLive && r?.index === index;
    if (!live && r?.index === index && r.dirty) {
      const id = await studio.ask({
        title: t('ctl.unsaved_title', { label: presetLabel(index) }),
        text: t('ctl.unsaved_text'),
        actions: [{ id: 'save', label: t('ctl.save_continue'), kind: 'primary' }, { id: 'go', label: t('ctl.continue') },
                  { id: 'cancel', label: t('common.cancel') }],
      });
      if (id === 'save') await studio.save();
      else if (id !== 'go') return;
    }
    this.reset({ kind: 'preset', index, name: studio.presets[index]?.name ?? '', own: false, from });
    this.loading = true;
    try {
      const d = await studio.call((b) => b.controls(index, live));
      if (this.open?.index !== index) return;
      this.open = { kind: 'preset', index, name: d.name, own: d.own, from };
      this.bpm = d.bpm && d.bpm > 0 ? d.bpm : 120;
      this.fill(d.table, d.mods, d.global, d.blocks, d.knobs, d.scenes);
      if (live && d.live !== false) {             // the pedal said which it read (older Studio backends: as asked)
        this.live = true;
        this.cleanAtOpen = !(d.modified ?? studio.rig?.dirty);
        this.opened = { table: C.copyTable(this.table), mods: this.copyMods() };
        this.sent = this.base;
      }
    } catch (e) {
      this.open = null;
      studio.say(errorText(e), 'error');
    } finally {
      this.loading = false;
    }
  }

  async openGlobal() {
    if ((studio.hello?.protocol ?? 0) < 3 && studio.link?.transport !== 'demonstração') {
      studio.say(t('ctl.no_global_fw'), 'error');
      return;
    }
    if (this.open && !(await this.close())) return;
    this.reset({ kind: 'global', index: -1, name: '', own: true, from: 'presets' });
    this.loading = true;
    try {
      const t = await studio.call((b) => b.globalControls());
      if (this.open?.kind !== 'global') return;
      this.fill(t, null, null, [], {}, ['', '', '', '']);
    } catch (e) {
      this.open = null;
      studio.say(errorText(e), 'error');
    } finally {
      this.loading = false;
    }
  }

  private reset(o: CtlOpen) {
    this.open = o;
    this.table = { links: [], colour: [0, 0, 0, 0, 0, 0], label: ['', '', '', '', '', ''], keymode: [0, 0, 0, 0, 0, 0],
                   sceneColour: [0, 0, 0, 0, 0, 0] };
    this.mods = null;
    this.glob = null;
    this.blocks = [];
    this.mode = C.STOMP;
    this.key = C.A;
    this.sel = null;
    this.extra = [];
    this.base = snapshot(this.table, null);
    this.live = false;
    this.liveLost = false;
    this.opened = null;
    this.cleanAtOpen = false;
    this.sent = '';
    this.failedSnap = '';
    this.liveError = '';
  }

  private copyMods() { return this.mods ? this.mods.map((m) => ({ ...$state.snapshot(m), step: [...m.step] })) : null; }

  /** the table as it is written: links not set yet left out, a global table's links that may not be global too */
  private written(): CtlTable {
    const global = this.open?.kind === 'global';
    return {
      links: this.table.links.filter((l) => !C.unset(l) && (!global || C.globalOk(l))).map(C.copyLink),
      colour: [...this.table.colour],
      label: this.table.label.map((s) => s.toUpperCase().slice(0, C.LABEL_LEN)),
      keymode: C.keymodes(this.table),
      sceneColour: C.sceneColours(this.table),
    };
  }

  // ---------------------------------------------------------------- live (protocol 23)
  /** the pedal plays the draft as it is now: one request at a time, the latest draft wins (the editor calls it on
   *  every change) */
  async sync() {
    const o = this.open;
    if (!this.live || !o || o.kind !== 'preset' || this.loading || this.sending) return;
    if (studio.rig && studio.rig.index !== o.index) {       // another preset plays now: not this one's table
      this.live = false;
      this.liveLost = true;
      return;
    }
    const snap = snapshot(this.table, this.mods);
    if (snap === this.sent || snap === this.failedSnap) return;
    this.sending = true;
    try {
      const table = this.written();
      const mods = this.mods ? $state.snapshot(this.mods) : null;
      await studio.call((b) => b.liveControls(o.index, table, mods));
      this.sent = snap;
      this.liveError = '';
      this.failedSnap = '';
    } catch (e) {
      // a draft the pedal would not take (a link still half set), or no answer: told, tried again at the next change;
      // another preset playing ends live mode above once the rig is read again
      const text = errorText(e);
      if (text !== this.liveError) studio.say(text, 'error');
      this.liveError = text;
      this.failedSnap = snap;
    } finally {
      this.sending = false;
    }
    const now = snapshot(this.table, this.mods);
    if (this.live && this.open === o && now !== this.sent && now !== this.failedSnap) void this.sync();
  }

  /** live: the pedal plays the draft as it is now */
  private get heard() { return snapshot(this.table, this.mods) === this.sent; }

  /** wait for the draft to be what the pedal plays */
  private async settle() {
    for (let i = 0; i < 100 && this.sending; i++) await new Promise((r) => setTimeout(r, 20));
    if (this.live && snapshot(this.table, this.mods) !== this.sent) await this.sync();
  }

  private fill(t: CtlTable, mods: ModSettings[] | null, glob: CtlTable | null, blocks: CtlBlock[],
               knobs: Record<string, number[]>, scenes: string[]) {
    this.table = C.copyTable(t);
    this.mods = mods ? mods.map((m) => ({ ...m, step: [...m.step] })) : null;
    this.glob = glob;
    this.blocks = blocks;
    this.knobs = knobs;
    this.scenes = scenes;
    this.base = snapshot(this.table, this.mods);
  }

  /** close, asking first when there are changes; true when closed */
  async close(): Promise<boolean> {
    if (this.busy) return false;
    const o = this.open;
    if (o && this.live && this.dirty) {
      // the pedal plays the changes already: kept as unsaved edits of the preset (like the chain's), saved, or undone
      const id = await studio.ask({
        title: t('ctl.live_close_title'),
        text: t('ctl.live_close_text'),
        actions: [{ id: 'save', label: t('ctl.live_save'), kind: 'primary' }, { id: 'keep', label: t('ctl.live_keep') },
                  { id: 'drop', label: t('ctl.live_undo'), kind: 'danger' }, { id: 'cancel', label: t('common.keep_editing') }],
      });
      if (id === 'save') {
        await this.write();
        if (this.dirty) return false;                     // not saved: the editor stays
      } else if (id === 'drop') {
        if (!(await this.undoLive())) return false;
      } else if (id !== 'keep') {
        return false;
      }
      this.open = null;
      this.live = false;
      return true;
    }
    if (o && this.live) await this.settle();
    if (this.dirty && !this.live) {
      const id = await studio.ask({
        title: t('ctl.discard_title'),
        text: t('ctl.discard_text'),
        actions: [{ id: 'drop', label: t('common.discard'), kind: 'danger' }, { id: 'cancel', label: t('common.keep_editing') }],
      });
      if (id !== 'drop') return false;
    }
    this.open = null;
    this.live = false;
    return true;
  }

  /** live: the preset back as the editor found it (loaded again when it had no unsaved edits then, else the table
   *  it had sent back); true when done */
  private async undoLive(): Promise<boolean> {
    const o = this.open;
    if (!o) return false;
    await this.settle();
    try {
      if (studio.rig?.index !== o.index) return true;     // another preset plays: nothing of this one's is left
      if (this.cleanAtOpen) {
        await studio.load(o.index);
      } else if (this.opened) {
        const { table, mods } = this.opened;
        await studio.call((b) => b.liveControls(o.index, table, mods));
      }
      return true;
    } catch (e) {
      studio.say(errorText(e), 'error');
      return false;
    }
  }

  async write() {
    const o = this.open;
    if (!o || this.busy) return;
    const table = this.written();
    this.busy = true;
    try {
      if (o.kind === 'preset' && this.live) {
        // the pedal plays the draft: its SAVE stores it with the preset's other edits; the editor stays open
        await this.settle();
        if (!this.live) return;                           // lost on the way (another preset plays)
        if (!this.heard) {                                // the pedal did not take the draft: nothing to save yet
          studio.say(this.liveError || t('ctl.live_not_heard'), 'error');
          return;
        }
        if (await studio.save()) {
          this.base = snapshot(this.table, this.mods);
          this.opened = { table: C.copyTable(this.table), mods: this.copyMods() };
          this.cleanAtOpen = true;
          this.open = { ...o, own: true };
        }
      } else if (o.kind === 'preset' && this.liveLost && !this.cleanAtOpen) {
        // read with the chain's unsaved edits, which are gone with the preset change: its links may point at blocks
        // the stored preset holds differently
        studio.say(t('ctl.live_lost_unsafe'), 'error');
      } else if (o.kind === 'global') {
        const n = await studio.call((b) => b.writeGlobalControls(table));
        studio.say(tn('ctl.global_saved', n));
        this.open = null;
      } else if (await studio.writeControls(o.index, table, this.mods ? $state.snapshot(this.mods) : null)) {
        this.open = null;
      }
    } catch (e) {
      studio.say(errorText(e), 'error');
    } finally {
      this.busy = false;
    }
  }

  // ---------------------------------------------------------------- keys and modes
  setMode(mode: number) {
    this.mode = mode;
    this.sel = null;
    if (this.key === C.AGAIN && mode !== C.PRESET) this.key = C.A;
  }

  setKey(key: number) {
    this.key = key;
    this.sel = null;
  }

  /** a footswitch ALTERNATE in the mode (two functions, press links only), as the pedal plays this table */
  alternateKey(key: number) { return C.alternate(this.table, this.glob, key, this.mode); }
  get alternate() { return this.alternateKey(this.key); }
  /** the picked key's mode here: 1 ALTERNATE, 0 FREE, -1 the global table's (a preset only) */
  get keyMode() { return C.keyMode(this.table, this.key, this.mode, this.isGlobal); }
  setKeyMode(v: number) {
    C.setKeyMode(this.table, this.key, this.mode, v);
    this.sel = null;
  }

  /** the keys the list shows, in the pedal's order, by group */
  get keyGroups(): { title: string; keys: number[] }[] {
    const fs = [C.A, C.B, C.C, C.D, C.BANK_DOWN, C.BANK_UP, C.EXT1, C.EXT2, C.COMBO, C.COMBO + 1, C.COMBO + 2, C.COMBO + 3];
    if (this.mode === C.PRESET && !this.isGlobal) fs.push(C.AGAIN);
    const out = [{ title: t('ctl.group_fs'), keys: fs }, { title: t('ctl.group_pedals'), keys: [C.TOE, C.EXP1A, C.EXP1B, C.EXP2] }];
    if (this.mods) out.push({ title: t('ctl.group_mods'), keys: [C.MOD1, C.MOD1 + 1, C.MOD1 + 2, C.MOD1 + 3] });
    const midi = new Set([...C.midiKeys(this.table), ...(this.glob ? C.midiKeys(this.glob) : []), ...this.extra]);
    if (C.isMidi(this.key)) midi.add(this.key);
    out.push({ title: t('ctl.group_midi'), keys: [...midi].sort((a, b) => a - b) });
    return out;
  }

  /** what a key does in the mode, for the rail: its first link in a word or two, whether that is a global one, how
   *  many more, and whether a NOTHING link silences the global ones */
  summary(key: number): { text: string; global: boolean; more: number; silenced: boolean } {
    const am = this.alternateKey(key), gate = C.gates(this.table, this.glob, key, this.mode, this.mods, am);
    const run = C.runs(this.table, this.glob, key, this.mode, false, am)
      .filter(([l]) => !C.unset(l) && !(gate && l.when === C.HOLD));       // a key holding a gate: no long press
    const silenced = !run.length && C.linksOf(this.table, key, this.mode).some((i) => this.table.links[i].action === C.NOTHING);
    return { text: run.length ? C.brief(run[0][0], this.blocks, this.mods) : '', global: !!run[0]?.[1], more: Math.max(0, run.length - 1), silenced };
  }

  /** a MIDI CC key (1-127 but 68 / 69, the tempo); false when it cannot be one */
  addCc(cc: number): boolean {
    if (!C.midiCcOk(cc)) return false;
    const key = C.MIDI_KEY + cc;
    if (!this.extra.includes(key)) this.extra = [...this.extra, key];
    this.setKey(key);
    return true;
  }

  // ---------------------------------------------------------------- links
  get own() { return this.ownOf(false); }
  get inherited() { return this.inheritedOf(false); }
  /** the key's links of its first function, or (alt) of its second one (an ALTERNATE footswitch's, CF_ALT) */
  ownOf(alt: boolean) { return C.linksOf(this.table, this.key, this.mode, alt); }
  inheritedOf(alt: boolean) { return C.inherited(this.table, this.glob, this.key, this.mode, alt, this.alternate); }
  private keyModes() { return C.everyMode(this.key) ? C.ALL : this.mode; }

  private guard(fn: () => void) {
    try {
      fn();
    } catch (e) {
      studio.say(errorText(e), 'error');
    }
  }

  /** a link picked: one shared by several modes becomes this mode's (the pedal's links screen does the same) */
  select(i: number) {
    this.guard(() => { this.sel = C.own(this.table, i, this.mode); });
  }

  /** a new link; alt: one of an ALTERNATE footswitch's second function (holding it 2 s on the pedal switches to it) */
  add(alt = false) {
    this.guard(() => {
      const g = this.glob, am = this.alternate;
      const a = alt && am;
      if (g && !C.group(this.table, this.key, this.mode, false, a, am).length && C.group(g, this.key, this.mode, false, a, am).length) {
        this.copyGroup(C.group(g, this.key, this.mode, false, a, am)[0], false);   // the new one joins the global ones
      }
      this.sel = C.add(this.table, C.newLink(this.key, this.mode, a));
      this.extra = this.extra.filter((k) => k !== this.key);
    });
  }

  /** a link out: of this mode on a preset; of every mode on the global table (a function off the key everywhere) */
  remove(i: number) {
    if (this.isGlobal) C.removeAlike(this.table, i);
    else C.remove(this.table, i, this.mode);
    this.sel = null;
  }

  /** the global links of gi's group copied into the preset (which then has that group); the copy of gi selected */
  copyGroup(gi: number, select = true) {
    const g = this.glob;
    if (!g) return;
    const hold = g.links[gi].when === C.HOLD;
    const alt = !!(g.links[gi].flags & C.CF_ALT);
    let at: number | null = null;
    this.guard(() => {
      for (const i of C.group(g, this.key, this.mode, hold, alt, this.alternate)) {
        const n = C.add(this.table, { ...g.links[i], modes: this.keyModes() });
        if (i === gi) at = n;
      }
    });
    if (select) this.sel = at;
  }

  /** the key does nothing here in this preset (a NOTHING link hides the global ones of its group) */
  nothing(gi: number) {
    const hold = this.glob?.links[gi].when === C.HOLD;
    const flags = (this.glob?.links[gi].flags ?? 0) & C.CF_ALT;
    this.guard(() => { C.add(this.table, { ...C.link(this.key, this.keyModes(), hold ? C.HOLD : C.PRESS, C.NOTHING), flags }); });
    this.sel = null;
  }

  // ---------------------------------------------------------------- the selected link
  get dests() { return C.dests(this.key, this.blocks, this.mods); }

  choicesOf(destId: string): C.Choice[] {
    const d = this.dests.find((x) => x.id === destId);
    return d ? C.choices(this.key, d, this.scenes, this.knobs, this.mods) : [];
  }

  pickDest(destId: string) {
    const first = this.choicesOf(destId).find((x) => x.id !== C.REMOVE_CHOICE);
    if (first && this.link) this.take(first, this.link);
  }

  pickChoice(destId: string, choiceId: string) {
    if (choiceId === C.REMOVE_CHOICE) {
      if (this.sel !== null) this.remove(this.sel);
      return;
    }
    const c = this.choicesOf(destId).find((x) => x.id === choiceId);
    if (c && this.link) this.take(c, this.link);
  }

  /** a choice taken; a trigger as the pedal's PARA ONDE makes one (scr_target.c trigger): a footswitch's holds the
   *  gate while down, an OFF modulator becomes an ADSR, another type is told */
  private take(c: C.Choice, l: CtlLink) {
    const was = l.action === C.MOD_TRIG ? l.arg : -1;
    c.apply(l);
    if (l.action !== C.MOD_TRIG || l.arg === was || !this.mods) return;
    if (l.key < C.FOOTSWITCH_KEYS && !this.alternate && !(l.flags & C.CF_ALT)) l.when = C.MOMENT;
    const n = l.arg & 3, m = this.mods[n];
    if (m.type === 'off') {
      this.mods[n] = C.modDefault('adsr');
      studio.say(t('ctl.mod_made_adsr', { n: n + 1 }));
    } else if (m.type !== 'adsr') {
      studio.say(t('ctl.mod_not_adsr', { n: n + 1 }), 'error');
    }
  }

  /** the table's triggers of modulator `mod` (indexes) */
  triggersOf(mod: number) {
    return this.table.links.flatMap((l, i) => (l.action === C.MOD_TRIG && (l.arg & 3) === mod && !C.isMod(l.key) ? [i] : []));
  }

  /** go to trigger i: its key, in one of its footswitch modes, the link picked */
  goTo(i: number) {
    const l = this.table.links[i];
    if (!l) return;
    if (!C.everyMode(l.key) && !(l.modes & this.mode)) this.setMode(C.MODES.find((m) => l.modes & m.mode)?.mode ?? this.mode);
    if (C.isMidi(l.key) && !this.extra.includes(l.key)) this.extra = [...this.extra, l.key];
    this.setKey(l.key);
    this.select(i);
  }

  /** the picked footswitch holds an ADSR's gate here: its long press links do nothing */
  get gates() { return C.gates(this.table, this.glob, this.key, this.mode, this.mods, this.alternate); }

  setWhen(v: number) {
    const l = this.link;
    if (!l) return;
    if (C.sweeps(l.key)) l.curve = v;
    else l.when = v;
  }

  // ---------------------------------------------------------------- the footswitch cards
  /** the key's own colour in the mode shown (scene mode has its own) */
  colourOf(key: number) { return C.colourOf(this.table, key, this.mode); }
  setColour(c: number) {
    if (this.mode !== C.SCENE) { this.table.colour[this.key] = c; return; }
    const sc = C.sceneColours(this.table);
    sc[this.key] = c;
    this.table.sceneColour = sc;
  }
  setLabel(text: string) { this.table.label[this.key] = text.toUpperCase().slice(0, C.LABEL_LEN); }

  // ---------------------------------------------------------------- modulators
  get mod(): ModSettings | null { return this.mods && C.isMod(this.key) ? this.mods[this.key - C.MOD1] : null; }

  setModType(type: ModSettings['type']) {
    const m = this.mod;
    if (!m || !this.mods) return;
    if (m.type === 'off' && type !== 'off') {
      this.mods[this.key - C.MOD1] = C.modDefault(type);
      return;
    }
    if (type === 'adsr' && m.type !== 'adsr') {            // the times the envelope left: the ADSR's own (scr_mods.c)
      const d = C.modDefault('adsr');
      Object.assign(m, { ...C.adsrOf({ ...d, ...m }), attack: d.attack, release: d.release });
    } else if (type === 'env') {                            // an ADSR's times may be out of the envelope's range
      m.attack = Math.min(2000, Math.max(1, m.attack));
      m.release = Math.min(5000, Math.max(10, m.release));
    }
    m.type = type;
  }
}

export const ctl = new Ctl();
