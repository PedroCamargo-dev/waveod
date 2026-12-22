// An ADSR modulator as the pedal's engine plays it (src/engine/modulators.c, adsr()): the same stages, curves,
// trigger modes and retrigger, step by step on 64-sample blocks, so the editor's drawing is what the pedal does.
// No imports: tools/check_adsr_ts.py runs it under Node against the engine's own values.

export const ADSR_MS = 10000;                 // MOD_ADSR_MS: the longest stage
export const RATE = 44100;
export const BLOCK = 64;
export const TRIGS = ['hold', 'latch', 'shot', 'pick'] as const;
export type Trig = (typeof TRIGS)[number];

export interface AdsrSettings {
  attack: number; decay: number; sustain: number; release: number; hold: number;
  trig: Trig | string; curve: number[]; retrig: number;
}

export const IDLE = 0, ATTACK = 1, DECAY = 2, SUSTAIN = 3, RELEASE = 4;

/** a stage's bend at x 0..1, curve c -100 (slow start) .. 0 (straight) .. +100 (fast start) (mod_bend) */
export function bend(c: number, x: number): number {
  const k = c * 0.05;
  if (k > -1e-3 && k < 1e-3) return x;
  return (1 - Math.exp(-k * x)) / (1 - Math.exp(-k));
}

/** a stage's length in samples (at least one) */
export const samples = (ms: number) => Math.max(1, (Math.min(Math.max(ms, 0), ADSR_MS) * RATE) / 1000);

/** one ADSR running: trigger() for a key down / up or a tap, step() for the next block's value */
export class Adsr {
  m: AdsrSettings;
  stage = IDLE;
  shot = false;                               // plays through to the release on its own (SHOT, a tap)
  open = false;                               // the gate as HOLD / LATCH hold it
  start = 0;                                  // the value the stage started from
  t = 0;                                      // samples into the stage
  value = 0;

  constructor(m: AdsrSettings) { this.m = m; }

  private go(stage: number, from: number) { this.stage = stage; this.start = from; this.t = 0; }
  private attack(shot: boolean) { this.shot = shot; this.go(ATTACK, this.m.retrig ? 0 : this.value); }
  private release() {
    this.open = false;
    if (this.stage !== IDLE && this.stage !== RELEASE) this.go(RELEASE, this.value);
  }

  /** a key down (tap: a press with no release to follow) / up, as the trigger mode takes it */
  trigger(down: boolean, tap = false) {
    const trig = TRIGS.indexOf(this.m.trig as Trig);
    if (trig === 1) {                         // LATCH: each down toggles
      if (!down) return;
      if (this.open) this.release();
      else { this.open = true; this.attack(false); }
    } else if (trig === 2 || trig === 3 || tap) {   // SHOT, PICK (a key plays it as a SHOT too)
      if (down) this.attack(true);
    } else if (down) {
      this.open = true;
      this.attack(false);
    } else if (this.open) {
      this.release();
    }
  }

  /** the value after `frames` more samples */
  step(frames = BLOCK): number {
    const m = this.m, sus = Math.min(m.sustain, 100) / 100;
    let left = frames;
    for (;;) {
      let len: number, to: number, c: number;
      switch (this.stage) {
        case ATTACK: len = samples(m.attack) * (1 - this.start); to = 1; c = m.curve[0] ?? 0; break;
        case DECAY: len = samples(m.decay); to = sus; c = m.curve[1] ?? 0; break;
        case RELEASE: len = samples(m.release); to = 0; c = m.curve[2] ?? 0; break;
        case SUSTAIN: {
          this.value = sus;
          if (!this.shot) return sus;
          len = samples(m.hold);
          if (this.t + left < len) { this.t += left; return sus; }
          left -= len - this.t;
          this.go(RELEASE, sus);
          continue;
        }
        default:
          this.value = 0;
          return 0;
      }
      if (len < 1) len = 1;
      if (this.t + left < len) {
        this.t += left;
        this.value = this.start + (to - this.start) * bend(c, this.t / len);
        return this.value;
      }
      left -= len - this.t;
      this.value = to;
      this.go(this.stage === ATTACK ? DECAY : this.stage === DECAY ? SUSTAIN : IDLE, to);
    }
  }
}

export type AdsrEvent = [block: number, kind: 'd' | 'u' | 't'];

/** the value of each block of an ADSR on scripted triggers (key down / up, taps, by block: the engine takes a block's
 *  edges in order, then its taps as one) */
export function run(m: AdsrSettings, events: AdsrEvent[], blocks: number): number[] {
  const a = new Adsr(m), out: number[] = [];
  let e = 0;
  for (let b = 0; b < blocks; b++) {
    let tap = false;
    for (; e < events.length && events[e][0] === b; e++) {
      if (events[e][1] === 't') tap = true;
      else a.trigger(events[e][1] === 'd');
    }
    if (tap) a.trigger(true, true);
    out.push(a.step());
  }
  return out;
}

export const msToBlocks = (ms: number) => Math.round((ms * RATE) / 1000 / BLOCK);
