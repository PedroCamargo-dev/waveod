// The status bar's meters: the pedal's IN and OUT peaks, the preset's RMS before MASTER (PRESET, from a firmware
// that sends it) and its DSP load (protocol 21, 0x1F000028), drawn with
// the ballistics of the pedal's top bar (src/ui/widgets/top_bar.c): -48..0 dBFS, the level falls back, a peak
// marker drops slowly, the DSP load falls back too; the effects' memory (its fullest pool); then the CPU's
// temperature and clock (GLOBAL › SYSTEM's); and (protocol 24) where the modulators have the parameters they move,
// which the knobs draw.
// Read beside the other calls (never queued behind one: the backend answers null while the pedal is busy).

import { studio } from './store.svelte';
import { paramKey } from './scenes';
import type { ModNow } from './types';

export const METERS_PROTOCOL = 21;
const POLL_MS = 100;
const FLOOR_DB = 48;
// the pedal's are per 50 ms update; these per POLL_MS
const FALL = 0.85 ** 2, PEAK_FALL = 0.024, DSP_FALL = 0.9 ** 2;

/** 0..1 on the meter's dB scale (top_bar_meter_pos) */
const pos = (peak: number) =>
  peak <= 0 ? 0 : Math.min(1, Math.max(0, (20 * Math.log10(peak) + FLOOR_DB) / FLOOR_DB));

class MeterState {
  level = $state([0, 0, 0]);           // IN, PRESET, OUT: 0..1 of the scale
  peak = $state([0, 0, 0]);
  preset = $state(false);              // the firmware sends the PRESET meter
  dsp = $state(0);                     // %
  live = $state(false);                // readings coming in
  temp = $state<number | null>(null);  // C
  mhz = $state(0);
  pools = $state<{ used: number; size: number }[] | null>(null);   // the effects' memory (protocol.meters)
  /** protocol 24: the parameters the modulators move, by paramKey(slot, knob) (the knobs draw them) */
  mods = $state<Map<string, ModNow>>(new Map());
  private timer: ReturnType<typeof setTimeout> | null = null;

  start() {
    if (this.timer) return;
    const tick = async () => {
      try {
        const m = await studio.direct((b) => b.meters());
        if (m) {
          this.preset = m.preset_rms != null;
          this.take([m.in_peak, m.preset_rms ?? 0, m.out_peak], m.period_ms > 0 ? (100 * m.worst_ms) / m.period_ms : 0);
          this.temp = m.temp_c;
          this.mhz = m.core_mhz;
          this.pools = m.pools ?? null;
          this.takeMods(m.mods ?? []);
        }
      } catch { /* the pedal away: the link's own status says so */ }
      if (this.timer) this.timer = setTimeout(tick, POLL_MS);
    };
    this.timer = setTimeout(tick, 0);
  }

  stop() {
    if (this.timer) clearTimeout(this.timer);
    this.timer = null;
    this.level = [0, 0, 0];
    this.peak = [0, 0, 0];
    this.preset = false;
    this.dsp = 0;
    this.live = false;
    this.temp = null;
    this.mhz = 0;
    this.pools = null;
    this.mods = new Map();
  }

  private takeMods(list: ModNow[]) {
    if (!list.length && !this.mods.size) return;
    const next = new Map<string, ModNow>();
    for (const m of list) next.set(paramKey(m.slot, m.knob), m);   // two on one parameter: the last one plays
    this.mods = next;
  }

  private take(levels: number[], dsp: number) {
    const v = levels.map(pos);
    const level = this.level.map((l, i) => Math.max(v[i], l * FALL));
    this.peak = this.peak.map((p, i) => Math.max(level[i], p - PEAK_FALL));
    this.level = level;
    this.dsp = Math.max(Math.min(100, dsp), this.dsp * DSP_FALL);
    this.live = true;
  }
}

export const meters = new MeterState();
