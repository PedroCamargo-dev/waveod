// TONE3000's catalog (waveod_studio/tone3000.py) as a source of files for the NAM and IRs screens: the catalog opens in
// a window of the Studio, the user signs in there and picks a tone, and this sheet lists the tone's models; the one
// chosen is downloaded and handed to the screen as a file picked on disk would be (its draft sheet does the rest).

import { errorText } from './api';
import { studio } from './store.svelte';
import type { IrFile, NamFile, T3kKind, T3kState } from './types';

export const SITE = 'https://www.tone3000.com';
const POLL_MS = 500;

class T3k {
  kind = $state<T3kKind>('nam');
  /** the sheet's state; null: no sheet */
  st = $state<T3kState | null>(null);
  /** the catalog is in a window of the Studio (else in the computer's browser) */
  inWindow = $state(true);
  /** the model being downloaded */
  busy = $state<number | null>(null);
  private timer = 0;
  private onfile: ((f: NamFile | IrFile) => void) | null = null;

  /** the catalog for a NAM capture or an IR; onfile gets the downloaded file */
  async begin(kind: T3kKind, onfile: (f: NamFile | IrFile) => void) {
    this.stopPolling();
    this.kind = kind;
    this.onfile = onfile;
    this.busy = null;
    this.st = { state: 'waiting' };
    try {
      const r = await studio.direct((b) => b.t3kBegin(kind));
      this.inWindow = r.window;
      this.timer = window.setInterval(() => void this.poll(), POLL_MS);
    } catch (e) {
      this.st = null;
      studio.say(errorText(e), 'error');
    }
  }

  private async poll() {
    try {
      const s = await studio.direct((b) => b.t3kState());
      if (!this.st || this.busy !== null) return;
      if (s.state === 'canceled' || s.state === 'idle') {
        this.close();                           // the window closed, nothing picked: the sheet goes with it
        return;
      }
      this.st = s;
      if (s.state === 'tone' || s.state === 'error') this.stopPolling();
    } catch (e) {
      this.close();
      studio.say(errorText(e), 'error');
    }
  }

  private stopPolling() {
    if (this.timer) window.clearInterval(this.timer);
    this.timer = 0;
  }

  /** a model of the tone: downloaded, then the screen's draft */
  async pick(id: number) {
    if (this.busy !== null) return;
    this.busy = id;
    try {
      const f = await studio.direct((b) => b.t3kFetch(id));
      const take = this.onfile;
      this.close();
      take?.(f);
    } catch (e) {
      studio.say(errorText(e), 'error');
    } finally {
      this.busy = null;
    }
  }

  show() { void studio.direct((b) => b.t3kShow()); }

  open(url: string) {
    if (url) void studio.direct((b) => b.t3kOpen(url)).catch((e) => studio.say(errorText(e), 'error'));
  }

  /** another tone: the catalog again */
  again() {
    if (this.onfile) void this.begin(this.kind, this.onfile);
  }

  close() {
    this.stopPolling();
    this.st = null;
    void studio.direct((b) => b.t3kCancel()).catch(() => undefined);
  }
}

export const t3k = new T3k();
