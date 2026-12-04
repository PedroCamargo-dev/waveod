// The interface's state: the edited preset as the pedal reports it, what is selected, and the edits on their way.
//
// The pedal is the truth: every edit goes to it and the next poll brings its preset back (its own changes too:
// a knob turned on the pedal shows here). Edits go one at a time, in order; a knob being dragged sends only its
// latest value once the previous one is answered.

import { connectBackend, errorText, type Backend } from './api';
import { i18n, t, tn, type Choice, type MsgKey, isText } from './i18n.svelte';
import { appTheme, type AppThemeId } from './theme.svelte';
import { EDIT } from './types';
import type {
  CatalogItem, CtlTable, Favorite, Hello, LinkStatus, ModSettings, PackChoice, PackPlan, Param, PresetDetail, PresetEntry,
  Progress, Rig,
} from './types';
import { stepped, valueText } from './format';

export type DualInput = 0 | 1 | 2; // 0 = IN (guitar/mic), 1 = FX Return, 2 = AUX IN

/** Decode Dual L/R per-lane inputs + L/R output swap packed in route.joints[3] (mirrors src/model/route.h) */
export function decodeDualMix(mix: number): { inA: DualInput; inB: DualInput; swapped: boolean } {
  const swapped = mix >= 75;
  let code = 0;
  if (mix >= 1 && mix <= 8) code = mix;
  else if (mix >= 91 && mix <= 98) code = mix - 90;
  return {
    inA: Math.min(2, Math.floor(code / 3)) as DualInput,
    inB: (code % 3) as DualInput,
    swapped,
  };
}

/** Encode Dual L/R per-lane inputs + L/R output swap into route.joints[3] (mirrors src/model/route.h) */
export function encodeDualMix(inA: DualInput, inB: DualInput, swapped: boolean): number {
  const code = inA * 3 + inB;
  if (code === 0) return swapped ? 100 : 0;
  return swapped ? 90 + code : code;
}

export type Selection =
  | { kind: 'block'; slot: number }
  | { kind: 'cell'; cell: number }
  | { kind: 'joint'; which: 'split' | 'merge' | 'out_a' | 'out_b' | 'in_a' | 'in_b' }
  | null;

export interface CopiedEffect {
  menu: number;
  index: number;
  id: number;
  name: string;
  on: boolean;
  params: { k: number; value: number; synced: boolean }[];
}

export type Screen = 'grid' | 'presets' | 'drums' | 'pedal' | 'effects' | 'nam' | 'global' | 'irs' | 'perf';

/** a question in the middle of the window; the answer is the id of the action chosen, null for none */
export interface DialogSpec {
  title: string;
  text: string;
  actions: { id: string; label: string; kind?: 'primary' | 'danger' }[];
  input?: { value: string; max: number };     // a line to type (askText); Enter = the primary action
}

const POLL_MS = 450;
const LINK_MS = 1500, SEARCH_MS = 400;      // the connection asked: while connected; while waiting for the pedal
const AUTO_RETRY_MS = 1200;                 // wake the backend automatically while waiting (no need to click "Tentar agora")
const sleep = (ms: number) => new Promise((r) => setTimeout(r, ms));

/** nothing stored there: an empty place, or one of the original's that the factory left empty */
export const isVacant = (p: PresetEntry | undefined) => !p || p.place === 2 || p.origin === 2;

class Studio {
  screen = $state<Screen>('grid');
  hello = $state<Hello | null>(null);
  rig = $state<Rig | null>(null);
  params = $state<Param[]>([]);
  selection = $state<Selection>(null);
  presets = $state<PresetEntry[]>([]);
  catalogs = $state<Record<number, CatalogItem[]>>({});
  browseMenu = $state(3);
  presetSidebarOpen = $state(true);
  browserOpen = $state(true);
  dspPct = $state<number | null>(null);
  hoveringEffect = $state(false);
  browserHeight = $state<number | null>(null);
  visualMode = $state<'realistic' | 'classic'>('classic');
  playMode = $state<number>(0);       // 0 = PRESET, 1 = STOMP, 2 = CENAS
  gridZoom = $state(1);
  copiedEffect = $state<CopiedEffect | null>(null);
  toast = $state<{ text: string; kind: 'info' | 'error'; at: number; action?: { label: string; run: () => void } } | null>(null);
  dragging = $state(false);           // a knob is held: the poll leaves the parameters alone
  // the presets screen
  picked = $state<number | null>(null);                   // the preset shown in the details
  details = $state<Record<number, PresetDetail>>({});     // stored presets read so far
  placing = $state<{ op: 'move' | 'copy'; src: number } | null>(null);   // "Mover para…": waiting for a place
  renaming = $state(false);                               // the details' name is being edited
  progress = $state<Progress | null>(null);               // a long task (backup, restore)
  dialog = $state<(DialogSpec & { answer: (id: string | null) => void }) | null>(null);
  private prefetching = false;
  private epoch = 0;                  // bumped by every change of stored presets: older reads are dropped

  link = $state<LinkStatus | null>(null);                 // the connection (webapp.Api.status)
  private loadedFor = $state(0);      // the connection whose data are on screen (LinkStatus.connections)
  private started = false;
  private connecting = false;
  private polling = false;
  private lastRetry = 0;

  private backend: Backend | null = null;
  private queue: Promise<unknown> = Promise.resolve();
  private pending = 0;
  private ownGen = -1;
  private paramsFor = -1;
  private sending = new Map<string, number>();   // "slot/k" -> the latest value not yet sent
  /** JS fallback for drag-and-drop in macOS WKWebView where custom dataTransfer MIME types can be stripped */
  draggingModel: { menu: number; index: number } | null = null;
  draggingFav: number | null = null;

  get selectedBlock() {
    const s = this.selection;
    return s?.kind === 'block' ? this.rig?.blocks.find((b) => b.slot === s.slot) ?? null : null;
  }

  /** the window opened: follow the connection for good (the pedal may come, go and come back) */
  async start() {
    if (this.started) return;
    this.started = true;
    this.backend = await connectBackend();
    const b = this.backend;
    const prefs = await b.prefs().catch(() => ({} as Record<string, unknown>));
    i18n.persist = (choice, lang) => {
      void b.setPrefs({ language: choice }).catch(() => {});
      void b.setLanguage(lang).catch(() => {});
    };
    i18n.set(typeof prefs.language === 'string' ? (prefs.language as Choice) : 'system');
    if (prefs.visualMode === 'classic' || prefs.visualMode === 'realistic') {
      this.visualMode = prefs.visualMode;
    }
    if (typeof prefs.gridZoom === 'number' && prefs.gridZoom >= 0.5 && prefs.gridZoom <= 1.8) {
      this.gridZoom = prefs.gridZoom;
    }
    // Wake the backend right after the macOS webview/runloop is live so it connects automatically on open
    const wakeIfOffline = () => {
      if (!this.online && this.link?.phase !== 'updating' && this.link?.phase !== 'failed' && this.link?.phase !== 'old') {
        this.lastRetry = Date.now();
        void this.retryLink().catch(() => {});
      }
    };
    window.addEventListener('focus', wakeIfOffline);
    document.addEventListener('visibilitychange', () => { if (!document.hidden) wakeIfOffline(); });
    // Immediate first status check; if not already connected, trigger an immediate automatic retry
    await this.checkLink();
    if (!this.online) {
      this.lastRetry = Date.now();
      await b.retry().catch(() => {});
      await sleep(220);
    }
    void this.watchLink();
  }

  setVisualMode(mode: 'realistic' | 'classic') {
    this.visualMode = mode;
    void this.backend?.setPrefs({ visualMode: mode }).catch(() => {});
  }

  /** Switch Studio theme: Clássico uses flat classic mode (no 3D pedals/knobs); the 5 firmware themes enable 3D Pedalboard */
  selectTheme(id: AppThemeId) {
    appTheme.set(id);
    this.setVisualMode(id === 'classic' ? 'classic' : 'realistic');
  }

  async syncPlayMode() {
    if (!this.backend) return;
    try {
      const r = await this.run(() => this.backend!.edit(EDIT.PLAY_MODE, -1));
      if (r && r.result >= 0 && r.result <= 2) this.playMode = r.result;
    } catch { /* ignore older firmware */ }
  }

  async setPlayMode(mode: number) {
    if (mode < 0 || mode > 2) return;
    const prev = this.playMode;
    this.playMode = mode;
    const r = await this.edit(EDIT.PLAY_MODE, mode);
    if (r && r.result >= 0 && r.result <= 2) {
      this.playMode = r.result;
    } else {
      this.playMode = prev;
      this.say('Atualize o firmware QME-200_WaveOD_MOD.bin na pedaleira para trocar modos pelo App.', 'error');
    }
  }

  setGridZoom(z: number) {
    const clamped = Math.round(Math.max(0.5, Math.min(1.8, z)) * 100) / 100;
    this.gridZoom = clamped;
    void this.backend?.setPrefs({ gridZoom: clamped }).catch(() => {});
  }

  get online() { return this.link?.phase === 'connected'; }
  /** connected at least once in this window: the screens stay, dimmed, while the pedal is away */
  get everConnected() { return this.loadedFor > 0; }

  /** where the connection stands, asked again and again (it never waits for the pedal) */
  private async watchLink() {
    for (;;) {
      await this.checkLink();
      const phase = this.link?.phase;
      const shouldAutoRetry = !this.online && (!phase || phase === 'starting' || phase === 'searching' || phase === 'silent' || phase === 'busy');
      if (shouldAutoRetry && Date.now() - this.lastRetry >= AUTO_RETRY_MS) {
        this.lastRetry = Date.now();
        await this.backend?.retry().catch(() => {});
      }
      await sleep(this.online ? LINK_MS : SEARCH_MS);
    }
  }

  private async checkLink() {
    let s: LinkStatus;
    try {
      s = await this.backend!.status();
    } catch {
      return;
    }
    const wasOnline = this.online;
    this.link = s;
    if (s.phase === 'connected' && s.connections !== this.loadedFor && !this.connecting) {
      this.connecting = true;
      try {
        await this.connected(this.loadedFor > 0);
        this.loadedFor = s.connections;
      } catch (e) {
        this.say(errorText(e), 'error');
      } finally {
        this.connecting = false;
      }
    } else if (wasOnline && s.phase !== 'connected') {
      this.dialog?.answer(null);
      this.dragging = false;
    }
  }

  /** a pedal (again): everything read from it anew */
  private async connected(again: boolean) {
    const s = this.link!;
    this.hello = { connected: true, transport: s.transport, name: s.name, version: s.version, protocol: s.protocol };
    if (again) {                        // it may have changed while away (another firmware, the pedal's own edits)
      this.details = {};
      this.catalogs = {};
      this.selection = null;
      this.params = [];
      this.paramsFor = -1;
      this.rig = null;
    }
    await this.refresh(true);
    this.presets = await this.backend!.presets();
    if (this.screen === 'presets') this.show('presets');    // opened before the list came: read it now
    void this.loadCatalogs();
    void this.loadFavorites();
    void this.syncPlayMode();
    if (!this.polling) {
      this.polling = true;
      this.poll();
      void this.pollDsp();
    }
    if (again) this.say(t('store.reconnected'));
    else this.demoSetup();
  }

  /** the demonstration takes ?preset=N&select=SLOT&route=MODE&screen=…&pick=N (design reviews, screenshots) */
  private async demoSetup() {
    try {
      const q = new URLSearchParams(location.search);
      if (this.hello?.transport === 'demonstração') {
        const sc = q.get('screen');
        if (sc === 'presets' || sc === 'drums' || sc === 'pedal' || sc === 'effects' || sc === 'nam' || sc === 'global' || sc === 'irs' || sc === 'perf') this.show(sc);
        if (q.has('pick')) this.pick(Number(q.get('pick')));
        if (q.has('preset')) await this.load(Number(q.get('preset')));
        if (q.has('route')) await this.route(Number(q.get('route')));
        if (q.has('select')) await this.select({ kind: 'block', slot: Number(q.get('select')) });
        if (q.get('joint') === 'split' || q.get('joint') === 'merge') this.selection = { kind: 'joint', which: q.get('joint') as 'split' | 'merge' };
      }
    } catch (e) {
      this.say(errorText(e), 'error');
    }
  }

  private async loadCatalogs() {
    for (const m of [this.browseMenu, 4, 5, 12, 13, 14, 15, 8, 9, 10, 0, 1, 2, 6, 7, 11]) await this.ensureCatalog(m);
  }

  /** a menu's models, read once */
  async ensureCatalog(menu: number) {
    if (this.catalogs[menu] || !this.backend) return;
    try {
      const items = await this.run(() => this.backend!.catalog(menu));
      this.catalogs = { ...this.catalogs, [menu]: items };
    } catch { /* shown as still reading; the next selection tries again */ }
  }

  /** menus whose items changed on the pedal (an IR or a capture written or renamed, the module library replaced;
   *  all of them when not given) read again, the old list shown until the new one comes; then the chain, whose
   *  blocks may carry the names that changed */
  async reloadCatalogs(menus: number[] = [...Array(16).keys()]) {
    if (!this.backend) return;
    for (const m of menus) {
      try {
        const items = await this.run(() => this.backend!.catalog(m));
        this.catalogs = { ...this.catalogs, [m]: items };
      } catch { /* the old list stays */ }
    }
    try { await this.refresh(true); } catch { /* shown when an edit fails */ }
  }

  /** the progress box's Cancelar: a flash dump stops at once (nothing is lost); a firmware update is asked
   *  about first, then the backend stops at the next packet */
  async cancelLong() {
    if (this.progress?.task === 'dump' || this.progress?.task === 'level') {
      await this.backend?.cancelTask();
      return;
    }
    const id = await this.ask({
      title: t('store.cancel_update_title'),
      text: t('store.cancel_update_text'),
      actions: [{ id: 'go', label: t('store.cancel_update_go'), kind: 'danger' }, { id: 'no', label: t('store.cancel_update_keep') }],
    });
    if (id === 'go') await this.backend?.cancelUpdate();
  }

  /** look for the pedal now (the waiting screen's button) */
  async retryLink() {
    await this.backend?.retry();
    await sleep(250);
    await this.checkLink();
  }

  private poll() {
    setTimeout(async () => {
      if (this.pending === 0 && !document.hidden && this.online && !this.connecting) {
        try { await this.refresh(false); } catch { /* shown when an edit fails */ }
      }
      this.poll();
    }, POLL_MS);
  }

  /** the preset again; the selected block's parameters when something else changed them */
  private async refresh(force: boolean) {
    if (!this.backend) return;
    const before = this.rig;
    const r = await this.run(() => this.backend!.rig());
    if (!force && before && r.gen === before.gen && r.loads === before.loads) return;
    const loaded = !before || r.loads !== before.loads || r.index !== before.index;
    this.rig = r;
    const sel = this.selection;
    if (sel?.kind === 'block' && !r.blocks.some((b) => b.slot === sel.slot)) this.selection = null;
    if (loaded) {
      this.selection = null;
      this.params = [];
      this.paramsFor = -1;
      if (before) this.presets = await this.run(() => this.backend!.presets());
    }
    if (before && before.dirty && !r.dirty && r.index === before.index) this.forget([r.index]);   // saved on the pedal
    const blk = this.selectedBlock;
    if (blk && !this.dragging && (force || loaded || r.gen !== this.ownGen || this.paramsFor !== blk.slot))
      await this.fetchParams(blk.slot);
  }

  private async fetchParams(slot: number) {
    const ps = await this.run(() => this.backend!.block(slot));
    if (this.selectedBlock?.slot === slot) {
      this.params = ps;
      this.paramsFor = slot;
    }
  }

  /** a call to the pedal from another screen's store, in the same queue as every other */
  call<T>(fn: (b: Backend) => Promise<T>): Promise<T> {
    if (!this.backend) return Promise.reject(new Error(t('store.not_connected')));
    const b = this.backend;
    return this.run(() => fn(b));
  }

  /** a call that does not go to the pedal's port (re-amping: the computer's audio), never queued behind one */
  direct<T>(fn: (b: Backend) => Promise<T>): Promise<T> {
    if (!this.backend) return Promise.reject(new Error(t('store.not_connected')));
    return fn(this.backend);
  }

  /** a long call from another screen's store, with the pedal's progress shown over the window */
  callLong<T>(label: string, fn: (b: Backend) => Promise<T>): Promise<T> {
    if (!this.backend) return Promise.reject(new Error(t('store.not_connected')));
    const b = this.backend;
    return this.withProgress(label, () => fn(b));
  }

  /** calls to the pedal one at a time */
  private run<T>(fn: () => Promise<T>): Promise<T> {
    this.pending++;
    const p = this.queue.then(fn, fn);
    this.queue = p.catch(() => undefined);
    return p.finally(() => this.pending--);
  }

  private async edit(op: number, a = 0, b = 0, c = 0, v = 0, quiet = false, text?: string) {
    if (!this.backend) return null;
    try {
      const r = await this.run(() => this.backend!.edit(op, a, b, c, v, text));
      this.ownGen = r.gen;
      if (r.result < 0 && !quiet) this.say(t(EDIT_ERRORS[op] ?? 'store.edit_refused'), 'error');
      return r;
    } catch (e) {
      this.say(errorText(e), 'error');
      return null;
    }
  }

  say(text: string, kind: 'info' | 'error' = 'info', action?: { label: string; run: () => void }) {
    if (kind === 'error' && (!this.online || ['py.pedal_disconnected', 'py.pedal_gone', 'py.link_lost'].some((k) => isText(k as MsgKey, text)))) {
      void this.checkLink();            // the waiting screen says what happened; no toast for each failed call
      return;
    }
    this.toast = { text, kind, at: Date.now(), action };
  }

  /** Lightweight background DSP% poller for the active DSP meter in the header (zero impact on audio/UI) */
  private async pollDsp() {
    for (;;) {
      await sleep(1800);
      if (!this.online || this.dragging || this.pending > 0 || this.screen !== 'grid' || !this.backend) {
        if (!this.online) this.dspPct = null;
        continue;
      }
      const proto = this.hello?.protocol ?? 0;
      const tr = this.link?.transport ?? '';
      if (tr === 'emulador' || (proto < 11 && tr !== 'demonstração')) continue;
      try {
        const b = this.backend;
        const p = await this.run(() => b.perfProfile(false, 0));
        if (p) {
          const slots = p.slots.reduce((a, s) => a + s.mean, 0);
          const whole = p.sections.length ? p.sections.reduce((a, c) => a + c, 0) : slots;
          const budget = p.budget || (600e6 * 64) / 44100;
          const pct = Math.min(100, Math.max(0, Math.round((whole / budget) * 100)));
          if (this.dspPct === null || Math.abs(pct - this.dspPct) >= 2 || (pct >= 75 && this.dspPct < 75)) {
            this.dspPct = pct;
          }
        }
      } catch {
        // Ignore transient timeouts during preset switch
      }
    }
  }

  // ---------------------------------------------------------------- selection
  async select(sel: Selection) {
    this.selection = sel;
    if (sel?.kind === 'cell') {
      this.browserOpen = true;
      void this.ensureCatalog(this.browseMenu);
    } else if (sel?.kind === 'block') {
      this.browserOpen = true;
      const blk = this.selectedBlock;
      if (blk) {
        this.browseMenu = blk.menu;
        void this.ensureCatalog(blk.menu);
        if (this.paramsFor !== blk.slot) this.params = [];
        await this.fetchParams(blk.slot);
      }
    }
  }

  // ---------------------------------------------------------------- edits
  /** a knob moved: shown at once, sent coalesced */
  setParam(k: number, value: number) {
    const blk = this.selectedBlock;
    const p = this.params.find((x) => x.k === k);
    if (!blk || !p) return;
    const v = stepped(p, value);
    if (v === p.value) return;
    p.value = v;
    p.text = valueText(p, v);
    const key = `${blk.slot}/${k}`;
    const inFlight = this.sending.has(key);
    this.sending.set(key, v);
    if (!inFlight) void this.flushParam(blk.slot, k, key);
  }

  private async flushParam(slot: number, k: number, key: string) {
    while (this.sending.has(key)) {
      const v = this.sending.get(key)!;
      const r = await this.edit(EDIT.PARAM, slot, k, 0, v);
      if (this.sending.get(key) === v) this.sending.delete(key);
      const p = this.params.find((x) => x.k === k);
      if (r?.param && p && this.paramsFor === slot && !this.sending.has(key)) Object.assign(p, r.param);
    }
  }

  resetParam(k: number) {
    const p = this.params.find((x) => x.k === k);
    if (p) this.setParam(k, p.default);
  }

  async toggle(slot: number) {
    const blk = this.rig?.blocks.find((b) => b.slot === slot);
    if (!blk) return;
    blk.on = !blk.on;                       // shown at once; the poll confirms it
    await this.edit(EDIT.ON, slot, blk.on ? 1 : 0);
    await this.refresh(true);
  }

  async remove(slot: number) {
    await this.edit(EDIT.REMOVE, slot);
    this.selection = null;
    await this.refresh(true);
  }

  /** clear every block in the active preset's chain after explicit confirmation */
  async clearChain() {
    if (!this.backend || !this.rig) return false;
    const blocks = [...this.rig.blocks];
    if (!blocks.length) return false;
    const label = presetLabel(this.rig.index);
    const name = this.rig.name.trim() || t('ctl.unnamed');
    const ans = await this.ask({
      title: t('preset.clear_chain_title', { label }),
      text: t('preset.clear_chain_text', { n: blocks.length, name }),
      actions: [
        { id: 'clear', label: t('preset.clear_chain_go'), kind: 'danger' },
        { id: 'cancel', label: t('common.cancel') },
      ],
    });
    if (ans !== 'clear') return false;

    let removed = 0;
    for (const blk of blocks) {
      const r = await this.edit(EDIT.REMOVE, blk.slot, 0, 0, 0, true);
      if (r && r.result >= 0) removed++;
    }
    if (this.rig && this.rig.route.mode !== 0) {
      await this.edit(EDIT.ROUTE, 0, 0, 0, 0, true);
    }
    this.selection = null;
    this.params = [];
    this.paramsFor = -1;
    await this.refresh(true);
    if (removed > 0) {
      this.say(t('preset.clear_chain_done', { n: removed }));
      return true;
    }
    this.say(t('store.edit_refused'), 'error');
    return false;
  }

  async move(slot: number, cell: number) {
    const blk = this.rig?.blocks.find((b) => b.slot === slot);
    if (!blk || blk.cell === cell) return;
    const other = this.rig!.blocks.find((b) => b.cell === cell);
    if (other) other.cell = blk.cell;
    blk.cell = cell;
    await this.edit(EDIT.MOVE, slot, cell);
    await this.refresh(true);
  }

  /** whether the connected pedal supports 12-column flexible parallel / dual L/R routing (protocol 16) */
  get hasWideRoute() { return (this.hello?.protocol ?? 0) >= 16 || this.link?.transport === 'demonstração'; }

  /** cell stride per row in the current routing mode (6 in series or legacy fw; 12 in parallel/dual on MOD fw) */
  get routeCols() { return (this.rig?.route.mode ?? 0) === 0 ? 6 : this.hasWideRoute ? 12 : 6; }

  /** when shifting Row 0 blocks right by 1 in parallel/dual, widen split/merge so the lane grows cleanly */
  private async widenJointsForRow0Shift(targetCol: number, shiftedEndCol: number) {
    const r = this.rig?.route;
    if (!r || r.mode === 0) return;
    const cols = this.routeCols;
    let { split, merge } = r;
    if (targetCol <= split && split < cols - 1 && shiftedEndCol >= split) {
      split++;
      if (merge <= split || (r.mode === 1 && shiftedEndCol >= merge && merge < cols))
        merge = Math.min(cols, merge + 1);
    } else if (r.mode === 1 && targetCol >= split && targetCol <= merge && shiftedEndCol >= merge && merge < cols) {
      merge++;
    }
    if (split !== r.split || merge !== r.merge) {
      r.split = split;
      r.merge = merge;
      await this.edit(EDIT.ROUTE, r.mode, split, merge, 0, true);
    }
  }

  /** insert an existing block at boundary `insertIdx` (between cell insertIdx-1 and insertIdx),
   *  shifting neighboring blocks cleanly so it lands right between the two blocks */
  async insertMove(slot: number, insertIdx: number, row: number) {
    if (!this.rig) return;
    const blk = this.rig.blocks.find((b) => b.slot === slot);
    if (!blk || blk.cell < 0) return;
    const from = blk.cell;
    if (insertIdx === from || insertIdx === from + 1) return;

    const cols = this.routeCols;
    const maxCells = this.rig.route.mode === 0 ? 12 : cols * 2;
    const rowStart = row * cols;
    const rowEnd = rowStart + cols;
    const occ = new Map(this.rig.blocks.filter((b) => b.cell >= 0 && b.slot !== slot).map((b) => [b.cell, b]));

    const rightInRow = insertIdx < rowEnd && insertIdx >= rowStart;
    const leftInRow = insertIdx > rowStart && insertIdx <= rowEnd;
    if (rightInRow && !occ.has(insertIdx)) {
      await this.move(slot, insertIdx);
      return;
    }
    if (leftInRow && !occ.has(insertIdx - 1)) {
      await this.move(slot, insertIdx - 1);
      return;
    }

    let freeRight = -1;
    const limitRight = this.rig.route.mode === 0 ? maxCells : rowEnd;
    for (let c = insertIdx; c < limitRight; c++) {
      if (!occ.has(c)) { freeRight = c; break; }
    }
    let freeLeft = -1;
    const limitLeft = this.rig.route.mode === 0 ? 0 : rowStart;
    for (let c = insertIdx - 1; c >= limitLeft; c--) {
      if (!occ.has(c)) { freeLeft = c; break; }
    }

    const rSame = freeRight >= 0 && Math.floor(freeRight / cols) === row;
    const lSame = freeLeft >= 0 && Math.floor(freeLeft / cols) === row;
    let goRight: boolean;
    if (rSame && !lSame) goRight = true;
    else if (lSame && !rSame) goRight = false;
    else if (freeRight >= 0 && freeLeft >= 0) goRight = (freeRight - insertIdx) <= (insertIdx - 1 - freeLeft);
    else goRight = freeRight >= 0;

    if (goRight && freeRight >= 0) {
      const target = insertIdx;
      if (freeRight === from) {
        for (let c = from - 1; c >= target; c--) {
          const other = this.rig.blocks.find((b) => b.cell === c);
          if (other) other.cell = blk.cell;
          blk.cell = c;
          await this.edit(EDIT.MOVE, slot, c);
        }
      } else {
        for (let c = freeRight - 1; c >= target; c--) {
          const b = occ.get(c);
          if (!b) continue;
          b.cell = c + 1;
          await this.edit(EDIT.MOVE, b.slot, c + 1);
        }
        blk.cell = target;
        await this.edit(EDIT.MOVE, slot, target);
        if (row === 0 && freeRight < cols) await this.widenJointsForRow0Shift(target, freeRight);
      }
      await this.refresh(true);
      return;
    }

    if (freeLeft >= 0) {
      const target = insertIdx - 1;
      if (freeLeft === from) {
        for (let c = from + 1; c <= target; c++) {
          const other = this.rig.blocks.find((b) => b.cell === c);
          if (other) other.cell = blk.cell;
          blk.cell = c;
          await this.edit(EDIT.MOVE, slot, c);
        }
      } else {
        for (let c = freeLeft + 1; c <= target; c++) {
          const b = occ.get(c);
          if (!b) continue;
          b.cell = c - 1;
          await this.edit(EDIT.MOVE, b.slot, c - 1);
        }
        blk.cell = target;
        await this.edit(EDIT.MOVE, slot, target);
      }
      await this.refresh(true);
    }
  }

  /** insert a brand-new model from the browser at boundary `insertIdx`, shifting neighbors if needed */
  async insertPlace(menu: number, index: number, insertIdx: number, row: number) {
    if (!this.rig) return;
    const occ = new Map(this.rig.blocks.filter((b) => b.cell >= 0).map((b) => [b.cell, b]));
    if (occ.size >= 12) {
      this.say(t('store.chain_full'), 'error');
      return;
    }

    const cols = this.routeCols;
    const maxCells = this.rig.route.mode === 0 ? 12 : cols * 2;
    const rowStart = row * cols;
    const rowEnd = rowStart + cols;

    const rightInRow = insertIdx < rowEnd && insertIdx >= rowStart;
    const leftInRow = insertIdx > rowStart && insertIdx <= rowEnd;
    if (rightInRow && !occ.has(insertIdx)) {
      await this.choose(menu, index, insertIdx);
      return;
    }
    if (leftInRow && !occ.has(insertIdx - 1)) {
      await this.choose(menu, index, insertIdx - 1);
      return;
    }

    let freeRight = -1;
    const limitRight = this.rig.route.mode === 0 ? maxCells : rowEnd;
    for (let c = insertIdx; c < limitRight; c++) {
      if (!occ.has(c)) { freeRight = c; break; }
    }
    let freeLeft = -1;
    const limitLeft = this.rig.route.mode === 0 ? 0 : rowStart;
    for (let c = insertIdx - 1; c >= limitLeft; c--) {
      if (!occ.has(c)) { freeLeft = c; break; }
    }

    const rSame = freeRight >= 0 && Math.floor(freeRight / cols) === row;
    const lSame = freeLeft >= 0 && Math.floor(freeLeft / cols) === row;
    let goRight: boolean;
    if (rSame && !lSame) goRight = true;
    else if (lSame && !rSame) goRight = false;
    else if (freeRight >= 0 && freeLeft >= 0) goRight = (freeRight - insertIdx) <= (insertIdx - 1 - freeLeft);
    else goRight = freeRight >= 0;

    if (goRight && freeRight >= 0) {
      const target = insertIdx;
      for (let c = freeRight - 1; c >= target; c--) {
        const b = occ.get(c);
        if (!b) continue;
        b.cell = c + 1;
        await this.edit(EDIT.MOVE, b.slot, c + 1);
      }
      if (row === 0 && freeRight < cols) await this.widenJointsForRow0Shift(target, freeRight);
      await this.refresh(true);
      await this.choose(menu, index, target);
      return;
    }

    if (freeLeft >= 0) {
      const target = insertIdx - 1;
      for (let c = freeLeft + 1; c <= target; c++) {
        const b = occ.get(c);
        if (!b) continue;
        b.cell = c - 1;
        await this.edit(EDIT.MOVE, b.slot, c - 1);
      }
      await this.refresh(true);
      await this.choose(menu, index, target);
    }
  }

  /** open an empty cell immediately to the right of `cell`, shifting neighbors when needed, and select it */
  async insertAfter(cell: number) {
    if (!this.rig) return;
    const byCell = new Map(this.rig.blocks.filter((b) => b.cell >= 0).map((b) => [b.cell, b]));
    if (byCell.size >= 12) {
      this.say(t('store.chain_full'), 'error');
      return;
    }
    const cols = this.routeCols;
    const row = Math.floor(cell / cols);
    const limitRight = this.rig.route.mode === 0 ? 12 : (row + 1) * cols;
    const limitLeft = this.rig.route.mode === 0 ? 0 : row * cols;

    let freeRight = -1;
    for (let c = cell + 1; c < limitRight; c++) {
      if (!byCell.has(c)) { freeRight = c; break; }
    }
    if (freeRight >= 0) {
      const target = cell + 1;
      if (freeRight > target) {
        for (let c = freeRight - 1; c >= target; c--) {
          const blk = byCell.get(c);
          if (!blk) continue;
          blk.cell = c + 1;
          await this.edit(EDIT.MOVE, blk.slot, c + 1);
        }
      }
      if (row === 0 && this.rig.route.mode !== 0 && freeRight < cols) {
        const r = this.rig.route;
        if (target === r.split && r.split < cols - 1) {
          await this.widenJointsForRow0Shift(target, Math.max(freeRight, target));
        } else if (r.mode === 1 && target === r.merge && r.merge < cols) {
          await this.widenJointsForRow0Shift(target, Math.max(freeRight, target));
        } else if (freeRight > target) {
          await this.widenJointsForRow0Shift(target, freeRight);
        }
      }
      await this.refresh(true);
      await this.select({ kind: 'cell', cell: target });
      return;
    }
    let freeLeft = -1;
    for (let c = cell - 1; c >= limitLeft; c--) {
      if (!byCell.has(c)) { freeLeft = c; break; }
    }
    if (freeLeft >= 0) {
      for (let c = freeLeft + 1; c <= cell; c++) {
        const blk = byCell.get(c);
        if (!blk) continue;
        blk.cell = c - 1;
        await this.edit(EDIT.MOVE, blk.slot, c - 1);
      }
      await this.refresh(true);
      await this.select({ kind: 'cell', cell });
    }
  }

  /** a model chosen in the browser: into the selected block, or the selected (or given) empty cell */
  async choose(menu: number, index: number, cell?: number) {
    const sel = this.selection;
    if (cell === undefined && sel?.kind === 'block') {
      await this.edit(EDIT.REPLACE, sel.slot, menu, index);
      await this.refresh(true);
      return;
    }
    const target = cell ?? (sel?.kind === 'cell' ? sel.cell : this.firstFreeCell());
    if (target < 0) {
      this.say(t('store.chain_full'), 'error');
      return;
    }
    const r = await this.edit(EDIT.PLACE, target, menu, index);
    await this.refresh(true);
    if (r && r.result >= 0) await this.select({ kind: 'block', slot: r.result });
  }

  async replaceAt(slot: number, menu: number, index: number) {
    await this.edit(EDIT.REPLACE, slot, menu, index);
    await this.refresh(true);
  }

  /** copy an effect block from the chain along with its exact ON/OFF state and all parameter values */
  async copyBlock(slot: number) {
    if (!this.backend || !this.rig) return;
    const blk = this.rig.blocks.find((b) => b.slot === slot);
    if (!blk || blk.kind === 'missing') return;
    try {
      const ps = await this.run(() => this.backend!.block(slot));
      this.copiedEffect = {
        menu: blk.menu,
        index: blk.index,
        id: blk.id,
        name: blk.name,
        on: blk.on,
        params: ps.map((p) => ({ k: p.k, value: p.value, synced: p.synced })),
      };
      this.say(`Copiado: ${blk.name}`);
    } catch (e) {
      this.say(errorText(e), 'error');
    }
  }

  /** paste the previously copied effect (model + all parameters + ON/OFF state) into an empty cell or over a block */
  async pasteEffect(target: { kind: 'cell'; cell: number } | { kind: 'block'; slot: number }) {
    const clip = this.copiedEffect;
    if (!clip || !this.backend || !this.rig) return;

    const cat = this.catalogs[clip.menu];
    const match = cat?.find((c) => c.id === clip.id);
    const modelIndex = match ? match.index : clip.index;

    let slot = -1;
    if (target.kind === 'block') {
      const r = await this.edit(EDIT.REPLACE, target.slot, clip.menu, modelIndex);
      if (!r || r.result < 0) return;
      slot = target.slot;
    } else {
      const r = await this.edit(EDIT.PLACE, target.cell, clip.menu, modelIndex);
      if (!r || r.result < 0) return;
      slot = r.result;
    }

    // Apply non-synced parameters first (so SYNC toggles before synced TIME/RATE values)
    const ordered = [
      ...clip.params.filter((p) => !p.synced),
      ...clip.params.filter((p) => p.synced),
    ];
    for (const p of ordered) {
      await this.edit(EDIT.PARAM, slot, p.k, 0, p.value, true);
    }
    await this.edit(EDIT.ON, slot, clip.on ? 1 : 0, 0, 0, true);

    this.paramsFor = -1;
    await this.refresh(true);
    await this.select({ kind: 'block', slot });
    this.say(`Colado: ${clip.name}`);
  }

  // ---------------------------------------------------------------- favorites (protocol 17)
  favorites = $state<Favorite[]>([]);

  /** the pedal keeps favorites (protocol 17; the demonstration too) */
  get canFavorites() { return (this.hello?.protocol ?? 0) >= 17 || this.link?.transport === 'demonstração'; }

  async loadFavorites() {
    if (!this.backend || !this.canFavorites) {
      this.favorites = [];
      return;
    }
    try { this.favorites = await this.run(() => this.backend!.favorites()); } catch { /* the list stays */ }
  }

  /** a favorite's model as the catalog names it ('' while unread) */
  favoriteModel(f: Favorite) {
    return this.catalogs[f.menu]?.find((i) => i.id === f.id)?.name ?? '';
  }

  private async favCall(fn: (b: Backend) => Promise<Favorite[]>, done?: string) {
    try {
      this.favorites = await this.run(() => fn(this.backend!));
      if (done) this.say(done);
      return true;
    } catch (e) {
      this.say(errorText(e), 'error');
      return false;
    }
  }

  /** another favorite already has `name`: asked whether to replace it; its key, null for none, undefined = no */
  private async clashing(name: string, self: number | null) {
    const other = this.favorites.find((f) => f.name === name && f.key !== self);
    if (!other) return null;
    const id = await this.ask({
      title: t('fav.exists_title', { name }), text: t('fav.exists_text'),
      actions: [{ id: 'replace', label: t('fav.replace'), kind: 'danger' }, { id: 'cancel', label: t('common.cancel') }],
    });
    return id === 'replace' ? other.key : undefined;
  }

  /** the block in `slot` saved as a favorite, under a name asked for */
  async saveFavorite(slot: number) {
    const blk = this.rig?.blocks.find((b) => b.slot === slot);
    if (!blk || !this.canFavorites) return;
    const got = await this.askText({
      title: t('fav.save_title'), text: t('fav.save_text', { name: blk.name }),
      input: { value: blk.name.slice(0, 16), max: 16 },
      actions: [{ id: 'save', label: t('fav.save'), kind: 'primary' }, { id: 'cancel', label: t('common.cancel') }],
    });
    if (got?.id !== 'save' || !got.value) return;
    const key = await this.clashing(got.value, null);
    if (key === undefined) return;
    await this.favCall((b) => b.favoriteSave(slot, got.value, key), t('fav.saved', { name: got.value }));
  }

  /** a favorite into the selected block, the selected (or given) empty cell, or the first empty one */
  async applyFavorite(key: number, slot?: number, cell?: number) {
    const sel = this.selection;
    let s = slot ?? (sel?.kind === 'block' && cell === undefined ? sel.slot : -1);
    const c = s >= 0 ? -1 : cell ?? (sel?.kind === 'cell' ? sel.cell : this.firstFreeCell());
    if (s < 0 && c < 0) {
      this.say(t('store.chain_full'), 'error');
      return;
    }
    try {
      s = await this.run(() => this.backend!.favoriteApply(key, s, c));
    } catch (e) {
      this.say(errorText(e), 'error');
      return;
    }
    await this.refresh(true);
    await this.select({ kind: 'block', slot: s });
  }

  async renameFavorite(key: number) {
    const f = this.favorites.find((x) => x.key === key);
    if (!f) return;
    const got = await this.askText({
      title: t('fav.rename_title'), text: t('fav.rename_text', { name: f.name }), input: { value: f.name, max: 16 },
      actions: [{ id: 'save', label: t('fav.rename'), kind: 'primary' }, { id: 'cancel', label: t('common.cancel') }],
    });
    if (got?.id !== 'save' || !got.value || got.value === f.name) return;
    const other = await this.clashing(got.value, key);
    if (other === undefined) return;
    if (!(await this.favCall((b) => b.favoriteRename(key, got.value)))) return;
    if (other !== null) await this.favCall((b) => b.favoriteDelete(other));
  }

  async toggleFavoriteDefault(key: number) {
    const f = this.favorites.find((x) => x.key === key);
    if (!f) return;
    await this.favCall((b) => b.favoriteDefault(key, !f.default),
                       t(f.default ? 'fav.default_off' : 'fav.default_on', { name: f.name }));
  }

  async deleteFavorite(key: number) {
    const f = this.favorites.find((x) => x.key === key);
    if (!f) return;
    const id = await this.ask({
      title: t('fav.delete_title', { name: f.name }), text: t('fav.delete_text'),
      actions: [{ id: 'go', label: t('common.remove'), kind: 'danger' }, { id: 'cancel', label: t('common.cancel') }],
    });
    if (id === 'go') await this.favCall((b) => b.favoriteDelete(key), t('fav.deleted', { name: f.name }));
  }

  async exportFavorites(keys: number[]) {
    try {
      const r = await this.run(() => this.backend!.favoriteExport(keys));
      if (r) this.say(tn('fav.exported', r.count, { file: r.file }));
    } catch (e) {
      this.say(errorText(e), 'error');
    }
  }

  async importFavorites() {
    try {
      const r = await this.run(() => this.backend!.favoriteImport());
      if (!r) return;
      this.favorites = r.favorites;
      this.say(tn('fav.imported', r.added, { file: r.file }));
    } catch (e) {
      this.say(errorText(e), 'error');
    }
  }

  private firstFreeCell() {
    const used = new Set(this.rig?.blocks.map((b) => b.cell));
    const maxCells = (this.rig?.route.mode ?? 0) === 0 ? 12 : this.routeCols * 2;
    for (let c = 0; c < maxCells; c++) if (!used.has(c)) return c;
    return -1;
  }

  async route(mode: number, split?: number, merge?: number) {
    const r = this.rig?.route;
    if (!r) return;
    await this.edit(EDIT.ROUTE, mode, split ?? r.split, merge ?? r.merge, 0, true);
    await this.refresh(true);
  }

  async joint(k: number, value: number) {
    if (!this.rig) return;
    const v = Math.max(0, Math.min(100, Math.round(value)));
    this.rig.route.joints[k] = v;
    await this.edit(EDIT.JOINT, k, v);
  }

  /** Dual L/R helper: normalize legacy [mix=50, panA=50, panB=50] defaults before updating pan or L/R invert */
  private async ensureDualJointsInit() {
    const j = this.rig?.route.joints;
    if (!j || this.rig?.route.mode !== 2) return;
    if (j[3] === 50 && j[4] === 50 && j[5] === 50) {
      await this.joint(3, 0);
      await this.joint(4, 0);
      await this.joint(5, 100);
    }
  }

  async setDualPan(which: 'a' | 'b', value: number) {
    await this.ensureDualJointsInit();
    await this.joint(which === 'a' ? 4 : 5, value);
  }

  async toggleDualInvert() {
    await this.ensureDualJointsInit();
    const cur = decodeDualMix(this.rig?.route.joints[3] ?? 0);
    await this.joint(3, encodeDualMix(cur.inA, cur.inB, !cur.swapped));
  }

  async setDualInput(which: 'a' | 'b', src: DualInput) {
    await this.ensureDualJointsInit();
    const cur = decodeDualMix(this.rig?.route.joints[3] ?? 0);
    const nextA = which === 'a' ? src : cur.inA;
    const nextB = which === 'b' ? src : cur.inB;
    await this.joint(3, encodeDualMix(nextA, nextB, cur.swapped));
  }

  async resetDualInputs() {
    await this.ensureDualJointsInit();
    const cur = decodeDualMix(this.rig?.route.joints[3] ?? 0);
    await this.joint(3, encodeDualMix(0, 0, cur.swapped));
  }

  async resetDualOutputs() {
    const cur = decodeDualMix(this.rig?.route.joints[3] ?? 0);
    await this.joint(1, 100);
    await this.joint(2, 100);
    await this.joint(3, encodeDualMix(cur.inA, cur.inB, false));
    await this.joint(4, 0);
    await this.joint(5, 100);
  }

  /** the scene menu's edits (protocol 10; the demonstration has them too) */
  get canEditScenes() { return (this.hello?.protocol ?? 0) >= 10 || this.link?.transport === 'demonstração'; }

  /** a scene button: with the scene menu, the scene plays and edits go to it (as picking it in the pedal's menu) */
  async scene(n: number) {
    await this.edit(this.canEditScenes ? EDIT.SCENE_PICK : EDIT.SCENE, n);
    await this.refresh(true);
  }

  async sceneCopy(from: number, to: number) {
    const r = await this.edit(EDIT.SCENE_COPY, from, to);
    if (r && r.result >= 0) this.say(t('store.scene_copied', { from: from + 1, to: to + 1 }));
    await this.refresh(true);
  }

  async sceneRename(n: number, name: string) {
    await this.edit(EDIT.SCENE_NAME, n, 0, 0, 0, false, name.trim().toUpperCase().slice(0, 10));
    await this.refresh(true);
  }

  async sceneRevert(n: number) {
    const r = await this.edit(EDIT.SCENE_REVERT, n, 0, 0, 0, true);
    this.say(r && r.result >= 0 ? t('store.scene_reverted', { n: n + 1 }) : t('store.scene_not_saved'), r && r.result >= 0 ? 'info' : 'error');
    await this.refresh(true);
  }

  /** parameter k of slot: a value per scene, or the preset's again */
  async sceneParam(slot: number, k: number) {
    const r = await this.edit(EDIT.SCENE_PARAM, slot, k, 0, 0, true);
    if (r && r.result < 0) this.say(t('store.scene_param_full'), 'error');
    await this.refresh(true);
    await this.fetchParams(slot);
  }

  /** export one module's on/off state and parameter values from the active scene to `targets` scenes (0..3) */
  async exportBlockToScenes(slot: number, targets: number[]) {
    if (!this.backend || !this.rig) return false;
    const blk = this.rig.blocks.find((b) => b.slot === slot);
    if (!blk) return false;
    const srcScene = this.rig.scene.active;
    const dests = [...new Set(targets)].filter((n) => n >= 0 && n < 4 && n !== srcScene).sort();
    if (!dests.length) return false;

    const srcOn = blk.on;
    const srcName = blk.name;
    const sceneOp = this.canEditScenes ? EDIT.SCENE_PICK : EDIT.SCENE;
    const srcParams = await this.run(() => this.backend!.block(slot));

    try {
      for (const dst of dests) {
        await this.edit(sceneOp, dst);
        await this.edit(EDIT.ON, slot, srcOn ? 1 : 0);
        const dstParams = await this.run(() => this.backend!.block(slot));
        for (const sp of srcParams) {
          const dp = dstParams.find((x) => x.k === sp.k);
          if (!dp || Math.abs(dp.value - sp.value) > 1e-5) {
            await this.edit(EDIT.PARAM, slot, sp.k, 0, sp.value);
          }
        }
      }
    } finally {
      await this.edit(sceneOp, srcScene);
      await this.refresh(true);
      if (this.selectedBlock?.slot === slot) await this.fetchParams(slot);
    }

    const list = dests.map((n) => `C${n + 1}`).join(', ');
    this.say(t('params.export_scenes_done', { name: srcName, from: srcScene + 1, to: list }));
    return true;
  }

  /** export ALL blocks' on/off state and parameter values from the active scene to `targets` scenes (0..3) */
  async exportAllBlocksToScenes(targets: number[]) {
    if (!this.backend || !this.rig) return false;
    const blocks = [...this.rig.blocks];
    if (!blocks.length) return false;
    const srcScene = this.rig.scene.active;
    const dests = [...new Set(targets)].filter((n) => n >= 0 && n < 4 && n !== srcScene).sort();
    if (!dests.length) return false;

    const selSlot = this.selectedBlock?.slot ?? null;
    if (this.canEditScenes) {
      for (const dst of dests) {
        const r = await this.edit(EDIT.SCENE_COPY, srcScene, dst);
        if (!r || r.result < 0) return false;
      }
      await this.refresh(true);
      if (selSlot !== null) await this.fetchParams(selSlot);
    } else {
      const snap = await Promise.all(
        blocks.map(async (b) => ({
          slot: b.slot,
          on: b.on,
          params: await this.run(() => this.backend!.block(b.slot)),
        })),
      );
      try {
        for (const dst of dests) {
          await this.edit(EDIT.SCENE, dst);
          for (const item of snap) {
            await this.edit(EDIT.ON, item.slot, item.on ? 1 : 0);
            const dstParams = await this.run(() => this.backend!.block(item.slot));
            for (const sp of item.params) {
              const dp = dstParams.find((x) => x.k === sp.k);
              if (!dp || Math.abs(dp.value - sp.value) > 1e-5) {
                await this.edit(EDIT.PARAM, item.slot, sp.k, 0, sp.value);
              }
            }
          }
        }
      } finally {
        await this.edit(EDIT.SCENE, srcScene);
        await this.refresh(true);
        if (selSlot !== null) await this.fetchParams(selSlot);
      }
    }

    const list = dests.map((n) => `C${n + 1}`).join(', ');
    this.say(t('params.export_scenes_all_done', { n: blocks.length, from: srcScene + 1, to: list }));
    return true;
  }


  /** the edited preset's name goes with EDIT_SAVE (protocol 12; the demonstration has it too) */
  get canName() { return (this.hello?.protocol ?? 0) >= 12 || this.link?.transport === 'demonstração'; }

  /** the pedal's SAVE: the edited preset into `target` (its own place by default), under `name` when given (the
   *  save screen's NOME); it becomes the active one. True when stored. */
  async save(target?: number, name?: string) {
    if (!this.rig) return false;
    const from = this.rig.index;
    const i = target ?? from;
    const n = name?.trim().slice(0, 17);
    const renamed = n !== undefined && n !== this.rig.name.trim();
    if (renamed && this.canName) {
      const r = await this.edit(EDIT.NAME, 0, 0, 0, 0, false, n);
      if (!r || r.result < 0) return false;
    }
    const r = await this.edit(EDIT.SAVE, i);
    const ok = !!r && r.result >= 0;
    if (ok && renamed && !this.canName) {
      // an older firmware: the stored preset renamed after the save (the pedal reloads it; nothing unsaved is lost)
      await this.run(() => this.backend!.rename(i, n!)).catch((e) => this.say(errorText(e), 'error'));
    }
    if (ok) this.say(renamed ? t('store.saved_as', { label: presetLabel(i), name: n || t('ctl.unnamed') })
                             : t('store.saved', { label: presetLabel(i) }));
    this.forget([i, from]);
    await this.refresh(true);
    await this.reloadList();
    return ok;
  }

  async load(index: number) {
    if (!this.backend || index < 0 || index >= 240) return;
    await this.run(() => this.backend!.load(index));
    await this.refresh(true);
    this.presets = await this.run(() => this.backend!.presets());
  }

  // ---------------------------------------------------------------- screens and questions
  show(screen: Screen) {
    this.screen = screen;
    if (screen === 'presets') {
      if (this.picked === null && this.rig) this.pick(this.rig.index);
      void this.prefetch();
    }
  }

  ask(spec: DialogSpec): Promise<string | null> {
    this.dialog?.answer(null);
    return new Promise((resolve) => {
      this.dialog = { ...spec, answer: (id) => { this.dialog = null; resolve(id); } };
    });
  }

  askText(spec: DialogSpec & { input: { value: string; max: number } }): Promise<{ id: string; value: string } | null> {
    this.dialog?.answer(null);
    return new Promise((resolve) => {
      this.dialog = { ...spec, input: { ...spec.input }, answer: (id) => {
        const value = (this.dialog?.input?.value ?? '').trim();
        this.dialog = null;
        resolve(id === null ? null : { id, value });
      } };
    });
  }

  /** the active preset has edits the pedal has not stored: what to do with them before `what` */
  /** the active preset's unsaved edits before something that drops them: saved, let go (true) or cancelled */
  async keepEdits(what: string): Promise<boolean> {
    const r = this.rig;
    if (!r?.dirty) return true;
    const id = await this.ask({
      title: t('ctl.unsaved_title', { label: presetLabel(r.index) }),
      text: r.name ? t('store.unsaved_text_named', { label: presetLabel(r.index), name: r.name, what })
                   : t('store.unsaved_text', { label: presetLabel(r.index), what }),
      actions: [{ id: 'save', label: t('ctl.save_continue'), kind: 'primary' }, { id: 'discard', label: t('store.discard_continue') },
                { id: 'cancel', label: t('common.cancel') }],
    });
    if (id === 'save') await this.save();
    return id === 'save' || id === 'discard';
  }

  // ---------------------------------------------------------------- the presets screen
  pick(index: number) {
    if (index < 0 || index >= 240) return;
    this.picked = index;
    void this.prefetch();                 // reads the picked one first (and goes on with the rest)
  }

  /** a stored block's model name, from its menu's catalog (by id, else by its catalog index) */
  modelName(menu: number, id: number, index: number): string | null {
    const c = this.catalogs[menu];
    return c?.find((i) => i.id === id)?.name ?? c?.find((i) => i.index === index)?.name ?? null;
  }

  /** a stored preset's details, read once (forget() drops them when the preset changes) */
  async detail(index: number) {
    if (this.details[index] || !this.backend || isVacant(this.presets[index])) return;
    const epoch = this.epoch;
    try {
      const d = await this.run(() => this.backend!.preset(index));
      if (epoch === this.epoch) this.details = { ...this.details, [index]: d };   // else read before a change
    } catch (e) {
      if (index === this.picked) this.say(errorText(e), 'error');
    }
  }

  /** the details read so far, where a MOVE from src to dst put their presets */
  private slideDetails(src: number, dst: number) {
    const at = (i: number) =>
      i === src ? dst : src < i && i <= dst ? i - 1 : dst <= i && i < src ? i + 1 : i;
    const out: Record<number, PresetDetail> = {};
    for (const [k, d] of Object.entries(this.details)) {
      const i = at(Number(k));
      out[i] = { ...d, index: i };
    }
    this.details = out;
  }

  /** stored presets another screen's store changed: their details read again, the list and the rig too */
  async reread(indexes: number[] | 'all') {
    this.epoch++;
    this.forget(indexes);
    await this.refresh(true).catch(() => undefined);
    await this.reloadList().catch(() => undefined);
  }

  private forget(indexes: number[] | 'all') {
    if (indexes === 'all') { this.details = {}; return; }
    const d = { ...this.details };
    for (const i of indexes) delete d[i];
    this.details = d;
  }

  /** every stored preset's details in the background (the cards' chains), one at a time, when nothing else waits */
  private async prefetch() {
    if (this.prefetching) return;
    this.prefetching = true;
    try {
      while (this.screen === 'presets' && this.backend) {
        const want = (p: PresetEntry | undefined) => !!p && !isVacant(p) && !this.details[p.index];
        const picked = this.picked === null ? undefined : this.presets[this.picked];
        const next = want(picked) ? picked : this.presets.find(want);       // the one shown first
        if (!next) break;
        if (this.pending > 0 || this.dialog || this.progress) { await sleep(120); continue; }
        await this.detail(next.index);
      }
    } finally {
      this.prefetching = false;
    }
  }

  private async reloadList() {
    if (!this.backend) return;
    this.presets = await this.run(() => this.backend!.presets());
    if (this.screen === 'presets') void this.prefetch();
  }

  /** a pedal call that changes stored presets: its error shown, true when it went through */
  private async change(fn: () => Promise<unknown>) {
    this.epoch++;
    try {
      await this.run(fn);
      return true;
    } catch (e) {
      this.say(errorText(e), 'error');
      return false;
    } finally {
      await this.refresh(true).catch(() => undefined);
      await this.reloadList().catch(() => undefined);
    }
  }

  /** make `index` the pedal's preset; edits of the active one are dealt with first */
  async activate(index: number) {
    if (this.rig?.index === index) return true;
    if (!(await this.keepEdits(t('store.activate_loses', { label: presetLabel(index) })))) return false;
    await this.load(index);
    return true;
  }

  async renamePreset(index: number, name: string) {
    const n = name.trim();
    const p = this.presets[index];
    if (!this.backend || !p || n === p.name.trim()) return;
    if (this.rig?.index === index && this.rig.dirty &&
        !(await this.keepEdits(t('store.rename_reloads')))) return;
    let got = n;
    const ok = await this.change(async () => { got = await this.backend!.rename(index, n); });
    this.forget([index]);
    if (ok) this.say(t('store.renamed', { label: presetLabel(index), name: got }));
  }

  /** a preset's edited control table (and modulators) into the stored preset; the pedal reloads it when it is the
   *  active one, so its unsaved edits go: asked first. True when written. */
  async writeControls(index: number, table: CtlTable, mods: ModSettings[] | null) {
    if (!this.backend) return false;
    if (this.rig?.index === index && this.rig.dirty) {
      const id = await this.ask({
        title: t('ctl.unsaved_title', { label: presetLabel(index) }),
        text: t('store.controls_text'),
        actions: [{ id: 'go', label: t('store.write_anyway'), kind: 'danger' }, { id: 'cancel', label: t('common.cancel') }],
      });
      if (id !== 'go') return false;
    }
    let n = 0;
    const ok = await this.change(async () => { n = await this.backend!.writeControls(index, table, mods); });
    this.forget([index]);
    if (ok) this.say(tn('store.controls_saved', n, { label: presetLabel(index) }));
    return ok;
  }

  /** the pedal's MOVE: out of src, into dst, the presets between slide one place (undone by moving it back) */
  async movePreset(src: number, dst: number, undo = false) {
    if (!this.backend || src === dst) return;
    const name = this.presets[src]?.name || t('ctl.unnamed');
    const other = this.presets[dst]?.name || t('ctl.unnamed');
    const ok = await this.change(() => this.backend!.move(src, dst));
    if (!ok) {
      this.forget('all');
      return;
    }
    this.slideDetails(src, dst);
    this.picked = dst;
    if (undo) {
      this.say(t('store.moved_back', { name, label: presetLabel(dst) }));
      return;
    }
    const between = Math.abs(dst - src) === 1 ? t('store.move_swapped', { name: other })
      : src < dst ? t('store.move_slid_later', { from: presetLabel(src), to: presetLabel(dst - 1) })
                  : t('store.move_slid_earlier', { from: presetLabel(dst + 1), to: presetLabel(src) });
    this.say(t('store.moved', { name, from: presetLabel(src), to: presetLabel(dst), between }), 'info',
             { label: t('store.undo'), run: () => void this.movePreset(dst, src, true) });
  }

  async copyPreset(src: number, dst: number) {
    if (!this.backend || src === dst) return;
    const to = this.presets[dst];
    if (!isVacant(to)) {
      const live = this.rig?.index === dst && this.rig.dirty ? t('store.copy_live_lost') : '';
      const id = await this.ask({
        title: t('store.copy_over_title', { label: presetLabel(dst) }),
        text: t('store.copy_over_text', { dst: presetLabel(dst), dst_name: to.name || t('ctl.unnamed'), src: presetLabel(src),
                                          src_name: this.presets[src]?.name || t('ctl.unnamed'), live }),
        actions: [{ id: 'go', label: t('store.replace'), kind: 'danger' }, { id: 'cancel', label: t('common.cancel') }],
      });
      if (id !== 'go') return;
    }
    const ok = await this.change(() => this.backend!.copy(src, dst));
    this.forget([dst]);
    if (ok) {
      this.picked = dst;
      this.say(t('store.copied', { src: presetLabel(src), dst: presetLabel(dst) }));
    }
  }

  /** the preset into a file: a pack (.wvpack: the preset and the captures, IRs and modules it uses) or the preset
   *  alone (.wvp), as the save dialog's name says */
  async exportPreset(index: number) {
    if (!this.backend) return;
    try {
      const r = await this.withProgress(t('store.pack_exporting'), () => this.backend!.exportPreset(index), true);
      if (!r) return;
      if (!r.pack) {
        this.say(t('store.exported', { label: presetLabel(index), file: r.file }));
        return;
      }
      const parts = [r.clones ? tn('store.pack_n_clones', r.clones) : '', r.irs ? tn('store.pack_n_irs', r.irs) : '',
                     r.modules ? tn('store.pack_n_modules', r.modules) : ''].filter(Boolean);
      this.say(t('store.exported_pack', { label: presetLabel(index), file: r.file,
                                          what: parts.length ? parts.join(', ') : t('store.pack_preset_only') }) +
               (r.missing.length ? ' ' + t('store.export_missing', { list: r.missing.join(', ') }) : ''));
    } catch (e) {
      this.say(errorText(e), 'error');
    }
  }

  /** a pack on its way into a place (PackImport.svelte): where each thing it brings goes, the user's choices */
  pack = $state<{ index: number; path: string; plan: PackPlan; choices: Record<string, PackChoice>; busy: boolean } | null>(null);

  private async openPack(index: number, path: string) {
    try {
      const plan = await this.withProgress(t('store.pack_reading'), () => this.backend!.packPlan(index, path, {}, true), true);
      this.pack = { index, path, plan, choices: {}, busy: false };
    } catch (e) {
      this.say(errorText(e), 'error');
    }
  }

  async packChoose(key: string, value: PackChoice | null) {
    const pk = this.pack;
    if (!pk || !this.backend) return;
    const choices = { ...pk.choices };
    if (value === null) delete choices[key];
    else choices[key] = value;
    pk.busy = true;
    try {
      const plan = await this.run(() => this.backend!.packPlan(pk.index, pk.path, choices));
      if (this.pack === pk) Object.assign(pk, { plan, choices });
    } catch (e) {
      this.say(errorText(e), 'error');
    } finally {
      pk.busy = false;
    }
  }

  async packCommit() {
    const pk = this.pack;
    if (!pk || !this.backend || !pk.plan.ready) return;
    pk.busy = true;
    this.epoch++;
    const wrote = pk.plan.items.filter((it) => ['write', 'replace', 'install'].includes(it.action));
    try {
      await this.withProgress(t('store.pack_importing'), () => this.backend!.importPack(pk.index, pk.path, pk.choices));
      this.pack = null;
      this.say(t('store.pack_imported', { name: pk.plan.name || t('ctl.unnamed'), label: presetLabel(pk.index) }));
    } catch (e) {
      this.say(errorText(e), 'error');
      try {
        pk.plan = await this.run(() => this.backend!.packPlan(pk.index, pk.path, pk.choices, true));
      } catch { this.pack = null; }
      pk.busy = false;
    }
    const mods = wrote.some((it) => it.type === 'module');
    if (mods) this.libraryGen++;
    const menus = mods ? undefined : [...new Set(wrote.map((it) => (it.type === 'clone' ? 11 : 6)))];
    this.forget([pk.index]);
    await this.refresh(true).catch(() => undefined);
    await this.reloadList().catch(() => undefined);
    if (wrote.length) await this.reloadCatalogs(menus).catch(() => undefined);
  }

  /** moves when waveod's effect library was written outside the effects screen (a pack's modules) */
  libraryGen = $state(0);

  async importPreset(index: number) {
    if (!this.backend) return;
    let f;
    try {
      f = await this.backend.pickPreset();
    } catch (e) {
      this.say(errorText(e), 'error');
      return;
    }
    if (!f) return;
    if (f.pack) {
      await this.openPack(index, f.path);
      return;
    }
    const to = this.presets[index];
    if (!isVacant(to) || (this.rig?.index === index && this.rig.dirty)) {
      const id = await this.ask({
        title: t('store.import_over_title', { label: presetLabel(index) }),
        text: t('store.import_over_text', { name: f.name || t('ctl.unnamed'), file: f.file, label: presetLabel(index),
                                            old: to?.name || t('ctl.unnamed'),
                                            live: this.rig?.index === index && this.rig.dirty ? t('store.import_live_lost') : '' }),
        actions: [{ id: 'go', label: t('store.import'), kind: 'danger' }, { id: 'cancel', label: t('common.cancel') }],
      });
      if (id !== 'go') return;
    }
    const ok = await this.change(() => this.backend!.importPreset(index, f.path));
    this.forget([index]);
    if (ok) this.say(t('store.imported', { name: f.name, label: presetLabel(index) }));
  }

  /** a long call with the pedal's progress shown (the backend's progress() runs beside it) */
  private async withProgress<T>(label: string, fn: () => Promise<T>, lazy = false): Promise<T> {
    if (!lazy) this.progress = { label, done: 0, total: 0 };
    let on = true;
    void (async () => {
      while (on) {
        await sleep(200);
        const p = await this.backend!.progress().catch(() => null);
        if (on && p) this.progress = p;
      }
    })();
    try {
      return await this.run(fn);
    } finally {
      on = false;
      this.progress = null;
    }
  }

  async backup() {
    if (!this.backend) return;
    try {
      const r = await this.withProgress(t('store.backup'), () => this.backend!.backup());
      if (r) this.say(tn(r.global ? 'store.backup_done_global' : 'store.backup_done', r.presets, { file: r.file }));
    } catch (e) {
      this.say(errorText(e), 'error');
    }
  }

  async restore() {
    if (!this.backend) return;
    let b;
    try {
      b = await this.backend.pickBackup();
    } catch (e) {
      this.say(errorText(e), 'error');
      return;
    }
    if (!b?.path) return;
    const when = b.created ? t('store.restore_when', { date: b.created.replace('T', ' ') }) : '';
    const id = await this.ask({
      title: t('store.restore_title'),
      text: tn('store.restore_text', b.presets, { file: b.file, when }) +
            (b.global ? t('store.restore_global') : t('store.restore_no_global')),
      actions: [{ id: 'go', label: t('store.restore'), kind: 'danger' }, { id: 'cancel', label: t('common.cancel') }],
    });
    if (id !== 'go') return;
    const path = b.path;
    this.epoch++;
    try {
      const n = await this.withProgress(t('store.restoring'), () => this.backend!.restore(path));
      this.say(tn(b.global ? 'store.restored_global' : 'store.restored', n));
    } catch (e) {
      this.say(errorText(e), 'error');
    }
    this.forget('all');
    await this.refresh(true).catch(() => undefined);
    await this.reloadList().catch(() => undefined);
  }
}

const EDIT_ERRORS: Record<number, MsgKey> = {
  [EDIT.PLACE]: 'store.err_place',
  [EDIT.REPLACE]: 'store.err_replace',
  [EDIT.MOVE]: 'store.err_move',
  [EDIT.INSERT]: 'store.err_move',
  [EDIT.SAVE]: 'store.err_save',
  [EDIT.NAME]: 'store.err_name',
};

export function presetLabel(i: number) {
  return `${String(Math.floor(i / 4) + 1).padStart(2, '0')}${'ABCD'[i % 4]}`;
}

export const studio = new Studio();
