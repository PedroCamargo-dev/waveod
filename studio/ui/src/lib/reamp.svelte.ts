// Re-amping: a sound file looped into the pedal's effects chain over USB (waveod_studio/reamp.py), to try tones
// without playing. The page decodes the file (any format the browser reads), at 44.1 kHz and in mono, and sends
// the samples; the backend plays them on the pedal's USB playback 3, which joins the guitar into the chain. It
// works from every screen: the status bar's button opens the panel (ReampPanel.svelte).

import { errorText } from './api';
import { t } from './i18n.svelte';
import { studio } from './store.svelte';
import type { ReampInfo, ReampState } from './types';

export const RATE = 44100;
const MAX_SECONDS = 300;                    // reamp.py MAX_SECONDS
const CHUNK = 1 << 18;                      // samples per piece sent (1 MB)
const POLL_MS = 120;

/** float32 samples as base64 (little-endian, as the backend reads them) */
function base64(x: Float32Array): string {
  const u8 = new Uint8Array(x.buffer, x.byteOffset, x.byteLength);
  let s = '';
  for (let i = 0; i < u8.length; i += 0x8000) s += String.fromCharCode(...u8.subarray(i, i + 0x8000));
  return btoa(s);
}

/** any sound file the browser reads, at 44.1 kHz, its channels mixed to one */
async function decode(file: File): Promise<Float32Array> {
  const buf = await new OfflineAudioContext(1, 1, RATE).decodeAudioData(await file.arrayBuffer());
  const out = new Float32Array(buf.length);
  for (let c = 0; c < buf.numberOfChannels; c++) {
    const x = buf.getChannelData(c);
    for (let i = 0; i < x.length; i++) out[i] += x[i] / buf.numberOfChannels;
  }
  return out;
}

class Reamp {
  open = $state(false);
  info = $state<ReampInfo | null>(null);
  st = $state<ReampState | null>(null);
  loading = $state<number | null>(null);      // 0..1 while a file is decoded and sent
  private timer: ReturnType<typeof setInterval> | null = null;
  private started = false;

  get playing() { return !!this.st?.playing; }
  get loaded() { return !!this.info?.frames; }

  /** what the backend holds (the last file stays loaded between runs) */
  async start() {
    if (this.started) return;
    this.started = true;
    try {
      this.info = await studio.direct((b) => b.reampInfo());
      this.st = this.info;
    } catch {
      this.started = false;
    }
  }

  toggle() {
    this.open = !this.open;
    if (this.open) void this.start();
    this.follow();
  }

  async load(file: File) {
    this.loading = 0;
    try {
      const x = await decode(file);
      if (!x.length) throw new Error(t('reamp.empty_file'));
      if (x.length > MAX_SECONDS * RATE) throw new Error(t('reamp.too_long', { minutes: MAX_SECONDS / 60 }));
      await studio.direct((b) => b.reampBegin(file.name, x.length));
      for (let i = 0; i < x.length; i += CHUNK) {
        await studio.direct((b) => b.reampChunk(base64(x.subarray(i, i + CHUNK))));
        this.loading = Math.min(1, (i + CHUNK) / x.length);
      }
      this.info = await studio.direct((b) => b.reampEnd());
      this.st = this.info;
    } catch (e) {
      const m = errorText(e);
      studio.say(e instanceof DOMException ? t('reamp.decode_error', { name: file.name }) : m, 'error');
    } finally {
      this.loading = null;
    }
  }

  async play(on = !this.playing) {
    try {
      this.st = await studio.direct((b) => b.reampPlay(on));
    } catch (e) {
      studio.say(errorText(e), 'error');
    }
    this.follow();
  }

  async seek(pos: number) {
    try {
      this.st = await studio.direct((b) => b.reampSeek(Math.round(pos)));
    } catch (e) {
      studio.say(errorText(e), 'error');
    }
  }

  async region(start: number, end: number) {
    try {
      this.info = await studio.direct((b) => b.reampRegion(Math.round(start), Math.round(end)));
      this.st = this.info;
    } catch (e) {
      studio.say(errorText(e), 'error');
    }
  }

  async gain(db: number) {
    if (this.info) this.info.gain_db = db;
    try {
      this.st = await studio.direct((b) => b.reampGain(db));
    } catch (e) {
      studio.say(errorText(e), 'error');
    }
  }

  /** the position and the meter while it plays (or the panel is open); quiet otherwise */
  private follow() {
    const want = this.playing || this.open;
    if (want && !this.timer) {
      this.timer = setInterval(async () => {
        try {
          const s = await studio.direct((b) => b.reampState());
          if (this.st?.playing && !s.playing && s.error) studio.say(s.error, 'error');
          this.st = s;
        } catch { /* the next tick */ }
        if (!this.playing && !this.open) this.follow();
      }, POLL_MS);
    } else if (!want && this.timer) {
      clearInterval(this.timer);
      this.timer = null;
    }
  }
}

export const reamp = new Reamp();
