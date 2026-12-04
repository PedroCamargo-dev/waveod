// Original hardware reference guide and 3 personalized starting-point configurations for every built-in
// QME-200 / WaveOD Studio effect, amp, and Boutique Pro ELF module.
// Intentionally excluded for Cab blocks (menu 5, which use the interactive CabMicStage),
// User IRs (menu 6), and User Captures / Clone / NAM (menu 11).

import type { Param } from './types';

export interface GearPreset {
  name: string;
  /** Semantic or exact knob targets; applied adaptively to whatever parameters the live block exposes. */
  values: Record<string, number>;
}

export interface GearGuide {
  ref: string;
  character: string;
  presets: [GearPreset, GearPreset, GearPreset];
}

// ---------------------------------------------------------------------------
// Adaptive parameter matcher: translates exact & semantic keys into real pedal knobs
// while respecting each parameter's actual [min, max, step] physical units.
// ---------------------------------------------------------------------------
const KEY_ALIASES: Record<string, RegExp> = {
  gain: /^(gain|drive|overdrive|od|dist|distortion|pre|preamp|sustain|fuzz|comp|compression|amount|intensity|saturation)$/i,
  tone: /^(tone|filter|tilt|color|bright|contour|shape|voice)$/i,
  tonecut: /^(tone cut|cut)$/i,
  voice: /^(voice|character|contour|shape|body|mid shift|presence)$/i,
  volume: /^(volume|vol|level|output|out|master|post)$/i,
  bass: /^(bass|low|lo|bottom|sub)$/i,
  mid: /^(mid|middle|mids)$/i,
  treble: /^(treble|high|hi|top|brilliance)$/i,
  presence: /^(presence|pres)$/i,
  tight: /^(tight)$/i,
  mix: /^(mix|wet|blend|effect|e\.?\s*level|fx level|dry\/wet|dly mix)$/i,
  dry: /^(dry|direct|dry lvl)$/i,
  time: /^(time|delay|dly time|decay|length|size)$/i,
  feedback: /^(feedback|fb|repeat|repeats|regen|resonance|res)$/i,
  rate: /^(rate|speed|freq|frequency|mod rate|lfo)$/i,
  depth: /^(depth|width|range|mod depth|sweep|sens|sensitivity)$/i,
  q: /^(q|peak|resonance)$/i,
  position: /^(position|pedal)$/i,
  sense: /^(sense|sens|sensitivity)$/i,
  predelay: /^(pre delay|predelay)$/i,
  threshold: /^(threshold|thresh|gate)$/i,
  range: /^(range)$/i,
  ratio: /^(ratio)$/i,
  makeup: /^(makeup)$/i,
  attack: /^(attack|att)$/i,
  hold: /^(hold)$/i,
  release: /^(release|rel)$/i,
  width: /^(width|spread)$/i,
  balance: /^(balance|bal)$/i,
  boost: /^(boost|gain|level|volume|drive)$/i,
  lowcut: /^(low cut|lo cut|low damp|hpf|hp)$/i,
  highcut: /^(high cut|hi cut|hi damp|high damp|lpf|lp|damping|damp)$/i,
  send: /^(send|send level)$/i,
  ret: /^(return|return level|ret)$/i,
  // Specialized physical units (evaluated BEFORE generic 0..100 keys)
  timeMs: /^(time|time a|delay|timing)$/i,
  timeBMs: /^(time b)$/i,
  attackMs: /^(attack|att)$/i,
  decaySec: /^(time|decay)$/i,
  rateHz: /^(rate|speed|low rate|phs rate|flg rate|trm rate|pan rate|mod rate)$/i,
  eqLow: /^(33|50|63|80|100|120|125|150|160|200|240)\s*hz$/i,
  eqMid: /^(400|500|600|630|750|800|1k|1\.2k|1\.6k)/i,
  eqHigh: /^(2k|2\.2k|2\.5k|3k|3\.2k|4k|4\.5k|5k|6k|6\.4k|6\.6k|8k|10k|12k)/i,
};

function snap(v: number, p: Param): number {
  const clamped = Math.max(p.min, Math.min(p.max, v));
  if (p.step > 0) {
    const snapped = p.min + Math.round((clamped - p.min) / p.step) * p.step;
    return Number(Math.max(p.min, Math.min(p.max, snapped)).toFixed(3));
  }
  return Math.round(clamped);
}

/** True when a parameter is a negative-only dB range (e.g. Gate SC -90..0 dB, Comp SC -60..0 dB). */
const isNegDb = (p: Param) => p.min < 0 && p.max <= 0 && !/pitch/i.test(p.name);
/** True when a parameter is an asymmetric bipolar dB level/gain range (e.g. -60..20 dB, -24..12 dB). */
const isBipolarDb = (p: Param) => p.min <= -12 && p.max > 0 && p.max <= 24 && Math.abs(p.min) !== Math.abs(p.max);
/** True when a parameter is symmetric bipolar (e.g. Feedback -100..100, Detune -50..50, Lo End -50..50). */
const isSymBipolar = (p: Param) => p.min < 0 && p.max > 0 && Math.abs(p.min) === Math.abs(p.max);
/** True when a parameter is milliseconds (e.g. Delay Time 20..4000, Slapback 20..300). */
const isMsTime = (p: Param) => /^(time|time a|time b|delay|timing)$/i.test(p.name) && p.max >= 250;
/** True when an Attack parameter is milliseconds (e.g. Gate 3 1..500 ms, Auto Swell 10..2000 ms). */
const isMsAttack = (p: Param) => /^(attack|att)$/i.test(p.name) && p.max >= 200;
/** True when a parameter is seconds (WaveOD Reverb/Plate/Spring Time 0.1..100). */
const isSecDecay = (p: Param) => /^(time|decay)$/i.test(p.name) && p.min > 0 && p.min < 1 && p.max >= 10;
/** True when a parameter is Hz modulation rate (e.g. 0.1..10 Hz, 0.2..20 Hz). */
const isHzRate = (p: Param) => /^(rate|speed|low rate|phs rate|flg rate|trm rate|pan rate|mod rate)$/i.test(p.name) && p.max <= 25;

const PHYS_KEYS = new Set(['timeMs', 'timeBMs', 'attackMs', 'decaySec', 'rateHz']);

const normKey = (s: string) => s.toLowerCase().replace(/\s+/g, '');

/** Resolve a preset's semantic/exact values onto the actual live Param[] of a block. */
export function resolvePresetValues(
  params: Param[],
  values: Record<string, number>,
): Array<{ param: Param; value: number }> {
  const out: Array<{ param: Param; value: number }> = [];
  const used = new Set<number>();

  // Pass 1: physical-unit keys FIRST so ms / s / Hz always win over generic 0..100 keys
  for (const [key, raw] of Object.entries(values)) {
    if (!PHYS_KEYS.has(key)) continue;
    const rx = KEY_ALIASES[key];
    for (const p of params) {
      if (used.has(p.k) || p.options.length > 0 || !rx.test(p.name)) continue;
      if ((key === 'timeMs' || key === 'timeBMs') && isMsTime(p)) {
        used.add(p.k);
        out.push({ param: p, value: snap(raw, p) });
        break;
      }
      if (key === 'attackMs') {
        used.add(p.k);
        const mapped = isMsAttack(p) ? raw : p.min + Math.min(1, raw / 1500) * (p.max - p.min);
        out.push({ param: p, value: snap(mapped, p) });
        break;
      }
      if (key === 'decaySec' && isSecDecay(p)) {
        used.add(p.k);
        out.push({ param: p, value: snap(raw, p) });
        break;
      }
      if (key === 'rateHz' && isHzRate(p)) {
        used.add(p.k);
        out.push({ param: p, value: snap(raw, p) });
        if (!/^(flg|trm|phs|pan)\s*rate$/i.test(p.name)) break;
      }
    }
  }

  // Pass 2: exact normalized parameter name match (includes listed/enum params like Mode / Bright / Midrange!)
  for (const [key, raw] of Object.entries(values)) {
    if (PHYS_KEYS.has(key)) continue;
    const lk = normKey(key);
    const exact = params.find((p) => !used.has(p.k) && normKey(p.name) === lk);
    if (!exact) continue;
    if (exact.options.length > 0) {
      const hi = Math.min(exact.max, exact.min + exact.options.length - 1);
      const idx = Math.max(exact.min, Math.min(hi, Math.round(raw)));
      used.add(exact.k);
      out.push({ param: exact, value: idx });
      continue;
    }
    if (isMsTime(exact) && raw <= 100 && exact.max >= 1000) continue;
    if (isSecDecay(exact) && raw > 25 && exact.max === 100) continue;
    if (isHzRate(exact) && raw > exact.max) continue;
    if (isNegDb(exact) && raw > 0) continue;
    if (isBipolarDb(exact) && raw > exact.max) continue;
    if (/^makeup$/i.test(exact.name) && raw > exact.max) continue;
    used.add(exact.k);
    out.push({ param: exact, value: snap(raw, exact) });
  }

  // Pass 3: semantic alias match with unit-aware range adaptation
  for (const [key, raw] of Object.entries(values)) {
    if (PHYS_KEYS.has(key)) continue;
    const rx = KEY_ALIASES[key];
    if (!rx) continue;
    for (const p of params) {
      if (used.has(p.k) || p.options.length > 0 || !rx.test(p.name)) continue;
      if ((key === 'volume' || key === 'gain') && isBipolarDb(p)) continue;
      if (isNegDb(p)) {
        const mapped = raw <= 0 ? raw : p.min * 0.8 + (raw / 100) * (Math.abs(p.min) * 0.45);
        used.add(p.k);
        out.push({ param: p, value: snap(mapped, p) });
        break;
      }
      if (key === 'time' && isMsTime(p)) {
        const mapped = Math.min(p.max, 90 + (raw / 100) * 560);
        used.add(p.k);
        out.push({ param: p, value: snap(mapped, p) });
        break;
      }
      if (key === 'time' && isSecDecay(p)) {
        const mapped = 0.8 + (raw / 100) * 6.5;
        used.add(p.k);
        out.push({ param: p, value: snap(mapped, p) });
        break;
      }
      if (key === 'rate' && isHzRate(p)) {
        const mapped = p.min + (raw / 100) * Math.min(6, p.max - p.min);
        used.add(p.k);
        out.push({ param: p, value: snap(mapped, p) });
        break;
      }
      // Centered bipolar EQ bands (-50..+50 or -12..+12): interpret 50 as 0 dB
      if (key.startsWith('eq') && isSymBipolar(p)) {
        const mapped = ((raw - 50) / 50) * (p.max * 0.65);
        used.add(p.k);
        out.push({ param: p, value: snap(mapped, p) });
        continue;
      }
      // Symmetric bipolar non-EQ knobs (e.g. Delay Feedback -100..100, Spread -100..100, Detune -50..50): direct value!
      if (isSymBipolar(p)) {
        used.add(p.k);
        out.push({ param: p, value: snap(raw, p) });
        break;
      }
      const mapped = p.min === 0 && p.max === 100 ? raw : p.min + (raw / 100) * (p.max - p.min);
      used.add(p.k);
      out.push({ param: p, value: snap(mapped, p) });
      if (!key.startsWith('eq')) break;
    }
  }

  out.sort((a, b) => a.param.k - b.param.k);
  return out;
}

const SHORT_LABEL: Array<[RegExp, string]> = [
  [/^(gain|drive|overdrive|distortion|dist|sustain|fuzz|saturation)$/i, 'G'],
  [/^gain\s*1$/i, 'G1'],
  [/^gain\s*2$/i, 'G2'],
  [/^input$/i, 'In'],
  [/^(tone|filter)$/i, 'T'],
  [/^tone\s*cut$/i, 'Cut'],
  [/^(volume|vol|level|master|output)$/i, 'V'],
  [/^(voice|character|contour|shape)$/i, 'Vc'],
  [/^(tight)$/i, 'Tgt'],
  [/^(bass|low)$/i, 'B'],
  [/^(middle|mid)$/i, 'M'],
  [/^(treble|high)$/i, 'A'],
  [/^(presence|pres)$/i, 'P'],
  [/^(mix|wet|blend|dly mix)$/i, 'Mix'],
  [/^(dry)$/i, 'Dry'],
  [/^(time|delay|decay|time a)$/i, 'Tm'],
  [/^(time b)$/i, 'TmB'],
  [/^(feedback|repeat|repeats|feedback a)$/i, 'Fb'],
  [/^(rate|speed|phs rate|flg rate)$/i, 'Rt'],
  [/^(depth|width|phs depth|flg depth)$/i, 'Dp'],
  [/^(q)$/i, 'Q'],
  [/^(position)$/i, 'Pos'],
  [/^(sense)$/i, 'Sns'],
  [/^(threshold|thresh)$/i, 'Th'],
  [/^(range)$/i, 'Rng'],
  [/^(ratio)$/i, 'Rat'],
  [/^(makeup)$/i, 'Mk'],
  [/^(attack)$/i, 'At'],
  [/^(hold)$/i, 'Hld'],
  [/^(release)$/i, 'Rel'],
  [/^(balance)$/i, 'Bal'],
  [/^(boost)$/i, 'Bst'],
];

/** Format a single resolved parameter value (shows option text for listed/enum params). */
export function formatResolvedValue(param: Param, value: number): string {
  if (param.options.length > 0) {
    const idx = Math.round(value - param.min);
    const opt = param.options[idx] ?? param.options[Math.round(value)];
    if (opt) return opt;
  }
  return Number.isInteger(value) ? String(value) : value.toFixed(1);
}

/** Short preview string for a suggestion button (e.g. "G 78 · T 62 · V 66" or "HP · G 58 · T 56"). */
export function formatPresetPreview(resolved: Array<{ param: Param; value: number }>, maxItems = 3): string {
  const ordered = [...resolved].sort((a, b) => (b.param.options.length > 0 ? 1 : 0) - (a.param.options.length > 0 ? 1 : 0));
  return ordered
    .slice(0, maxItems)
    .map(({ param, value }) => {
      if (param.options.length > 0) {
        const idx = Math.round(value - param.min);
        const opt = param.options[idx] ?? param.options[Math.round(value)];
        if (opt) return opt;
      }
      const hit = SHORT_LABEL.find(([rx]) => rx.test(param.name));
      const abbr = hit ? hit[1] : param.name.length > 4 ? param.name.slice(0, 3).trim() : param.name;
      const v = Number.isInteger(value) ? String(value) : value.toFixed(1);
      return `${abbr} ${v}`;
    })
    .join(' · ');
}

// ---------------------------------------------------------------------------
// Per-model personalized catalog (keyed by exact model name, case-insensitive)
// Every built-in model has verified real-world reference + 3 bespoke musical presets!
// ---------------------------------------------------------------------------
const BY_NAME: Record<string, GearGuide> = {
  // ======================== MENU 0: DYNAMICS & BOOST ========================
  'comp 1': {
    ref: 'Ross / MXR Dyna Comp',
    character: 'Compressor OTA clássico de 2 knobs: entrega o estalo percussivo de Nashville/funk e sustain cantado nos solos.',
    presets: [
      { name: 'Cola Sutil', values: { sustain: 32, volume: 62 } },
      { name: 'Nashville Snap', values: { sustain: 64, volume: 66 } },
      { name: 'Gilmour Sustain', values: { sustain: 82, volume: 68 } },
    ],
  },
  'comp 2': {
    ref: 'Keeley C4 4-Knob Compressor',
    character: 'Evolução boutique do Ross com Attack dedicado (preserva a palhetada) e Clipping calibrável para humbuckers ou singles.',
    presets: [
      { name: 'Clean Articulado', values: { sustain: 38, attack: 68, volume: 62, clipping: 60 } },
      { name: 'Funk Percussivo', values: { sustain: 66, attack: 35, volume: 65, clipping: 50 } },
      { name: 'Lead Infinito', values: { sustain: 82, attack: 48, volume: 68, clipping: 72 } },
    ],
  },
  'comp 3': {
    ref: 'Empress Studio Compressor',
    character: 'Compressor de estúdio em formato pedal com controle paralelo (Blend), Tone, Attack/Release independentes e Ratio fino.',
    presets: [
      { name: 'Paralelo 50/50', values: { threshold: 46, ratio: 45, attack: 55, release: 45, tone: 56, blend: 52, volume: 64 } },
      { name: 'Estúdio Polido', values: { threshold: 58, ratio: 60, attack: 40, release: 50, tone: 60, blend: 80, volume: 65 } },
      { name: 'Limitador Solo', values: { threshold: 72, ratio: 85, attack: 25, release: 62, tone: 54, blend: 92, volume: 66 } },
    ],
  },
  'm-boost': {
    ref: 'MXR M133 Micro Amp',
    character: 'Clean boost clássico de 1 knob usado para igualar guitarras diferentes ou acordar a entrada de um amp valvulado.',
    presets: [
      { name: 'Buffer Quente', values: { gain: 22 } },
      { name: 'Empurrar Crunch', values: { gain: 54 } },
      { name: 'Salto de Solo', values: { gain: 80 } },
    ],
  },
  'e-boost': {
    ref: 'Xotic EP Booster (Echoplex Preamp)',
    character: 'Pré-amp JFET discreto do lendário Echoplex EP-3 com chaves internas +3dB e Bright para brilho tridimensional.',
    presets: [
      { name: 'Always-On 3D', values: { gain: 20, '+3db': 0, bright: 1 } },
      { name: 'Sparkle Clean', values: { gain: 46, '+3db': 1, bright: 1 } },
      { name: 'Fat Lead Push', values: { gain: 74, '+3db': 1, bright: 0 } },
    ],
  },
  'ac-boost': {
    ref: 'Xotic AC Booster',
    character: 'Booster quente com granulação aberta estilo Vox/Marshall leve e equalização ativa de Graves e Agudos.',
    presets: [
      { name: 'Esquentar Valvulado', values: { gain: 28, volume: 68, bass: 52, treble: 58 } },
      { name: 'Crunch Orgânico', values: { gain: 58, volume: 62, bass: 54, treble: 60 } },
      { name: 'Solo Encorpado', values: { gain: 80, volume: 64, bass: 58, treble: 56 } },
    ],
  },
  'bb-boost': {
    ref: 'Xotic BB Preamp',
    character: 'Pré-amp/overdrive cremoso inspirado no timbre Bluesbreaker + Marshall, famoso pela compressão fluida de Andy Timmons.',
    presets: [
      { name: 'Push Dinâmico', values: { gain: 30, volume: 68, bass: 52, treble: 56 } },
      { name: 'Timmons Neck', values: { gain: 62, volume: 64, bass: 58, treble: 54 } },
      { name: 'Sustain Líquido', values: { gain: 82, volume: 64, bass: 54, treble: 60 } },
    ],
  },
  'rc-boost': {
    ref: 'Xotic RC Booster (Really Clean)',
    character: 'Clean boost ultratransparente de até +20 dB com EQ ativo de 2 bandas que preserva 100% da identidade da guitarra.',
    presets: [
      { name: 'Cristal Puro', values: { gain: 24, volume: 66, bass: 50, treble: 56 } },
      { name: 'Engordar Single', values: { gain: 42, volume: 68, bass: 66, treble: 48 } },
      { name: 'Clarear Humbucker', values: { gain: 48, volume: 68, bass: 40, treble: 68 } },
    ],
  },
  'fat boost': {
    ref: 'Fulltone Fat-Boost FB-3',
    character: 'Pré-amp FET classe A que adiciona peso harmônico de válvula, controle de graves/agudos e filtro Low Cut.',
    presets: [
      { name: 'Corpo Vintage', values: { bass: 62, treble: 54, volume: 66, lowcut: 0 } },
      { name: 'Tight Push', values: { bass: 46, treble: 64, volume: 74, lowcut: 1 } },
      { name: 'Solo Gordo', values: { bass: 68, treble: 60, volume: 82, lowcut: 0 } },
    ],
  },
  'ac woody': {
    ref: 'Zoom AC-2 / Ressonador Acústico',
    character: 'Modelador rápido de caixa acústica que transforma captadores elétricos em timbres amadeirados através do contorno Shape.',
    presets: [
      { name: 'Parlor Equilibrado', values: { shape: 42 } },
      { name: 'Folk Dreadnought', values: { shape: 64 } },
      { name: 'Jumbo Brilhante', values: { shape: 84 } },
    ],
  },
  'ac sim': {
    ref: 'Boss AC-3 Acoustic Simulator',
    character: 'Simulador acústico completo com 4 perfis de violão (Standard, Jumbo, Enhanced, Piezo) e ajuste independente de Tampo e Corpo.',
    presets: [
      { name: 'Standard Estúdio', values: { mode: 0, body: 58, top: 52, volume: 68 } },
      { name: 'Jumbo Cheio', values: { mode: 1, body: 74, top: 58, volume: 66 } },
      { name: 'Piezo Brilhante', values: { mode: 3, body: 44, top: 76, volume: 65 } },
    ],
  },
  'gate 1': {
    ref: 'ISP Decimator Noise Reduction',
    character: 'Supressor inteligente de 1 knob que acompanha o envelope da nota sem cortar bends longos nem abafar ataques rápidos.',
    presets: [
      { name: 'Hiss de Single', values: { threshold: 26 } },
      { name: 'Hard Rock', values: { threshold: 48 } },
      { name: 'Metal Silêncio', values: { threshold: 70 } },
    ],
  },
  'gate 2': {
    ref: 'TC Electronic Sentry / Studio Gate',
    character: 'Noise gate progressivo com Attack e Release dedicados para calibrar a velocidade de abertura e o decaimento natural.',
    presets: [
      { name: 'Blues / Clean', values: { threshold: 28, attack: 18, release: 62 } },
      { name: 'Crunch Firme', values: { threshold: 48, attack: 10, release: 40 } },
      { name: 'Riff Estacato', values: { threshold: 68, attack: 5, release: 18 } },
    ],
  },
  'gate 3': {
    ref: 'Drawmer DS201 / Rack Expander Gate',
    character: 'Porta de ruído cirúrgica de estúdio com Ratio, Attack (ms), Hold e Release para controle absoluto em alto ganho.',
    presets: [
      { name: 'Expansor Suave', values: { threshold: 26, ratio: 35, attack: 12, hold: 110, release: 260 } },
      { name: 'Rock Articulado', values: { threshold: 44, ratio: 65, attack: 5, hold: 55, release: 140 } },
      { name: 'Djent Cirúrgico', values: { threshold: 64, ratio: 95, attack: 1, hold: 20, release: 60 } },
    ],
  },
  'gate sc': {
    ref: 'Fortin Zuul Sidechain Gate (WaveOD)',
    character: 'Lê o sinal puro da entrada da guitarra antes dos drives para abrir no milissegundo exato e trancar ruídos de alto ganho.',
    presets: [
      { name: 'Single Silencioso', values: { threshold: -62, range: 65, attack: 2.0, hold: 70, release: 160 } },
      { name: 'High-Gain Natural', values: { threshold: -52, range: 85, attack: 1.0, hold: 45, release: 110 } },
      { name: 'Djent Trancado', values: { threshold: -42, range: 90, attack: 0.4, hold: 20, release: 55 } },
    ],
  },
  'comp sc': {
    ref: 'Compressor Sidechain de Estúdio (WaveOD)',
    character: 'Compressor VCA/Sidechain de alta precisão com Threshold em dB, Ratio real, Makeup e Mix paralelo.',
    presets: [
      { name: 'Cola Paralela', values: { threshold: -18, ratio: 3.0, attack: 12, release: 180, makeup: 2.5, mix: 65 } },
      { name: 'Funk Percussivo', values: { threshold: -24, ratio: 5.5, attack: 4, release: 110, makeup: 5.0, mix: 90 } },
      { name: 'Sustain Infinito', values: { threshold: -30, ratio: 8.0, attack: 8, release: 240, makeup: 7.5, mix: 100 } },
    ],
  },

  // ======================== MENU 1: FX / PITCH / SYNTH ========================
  'filter': {
    ref: 'ZVEX Seek Wah / 4-Step Filter Sequencer',
    character: 'Sequenciador rítmico de 4 filtros ressonantes (Step 1–4): cria arpejos vocais hipnóticos e grooves eletrônicos na guitarra.',
    presets: [
      { name: 'Escada Crescente', values: { step1: 18, step2: 42, step3: 68, step4: 92, rate: 44, sync: 0 } },
      { name: 'Groove Alternado', values: { step1: 85, step2: 24, step3: 65, step4: 32, rate: 58, sync: 0 } },
      { name: 'Pulso Robótico', values: { step1: 12, step2: 90, step3: 15, step4: 78, rate: 72, sync: 0 } },
    ],
  },
  'octaver': {
    ref: 'Boss OC-3 / EHX Micro POG Octaver',
    character: 'Gerador de oitava grave (-1 Oct) e oitava aguda (+1 Oct) combinadas ao som seco para riffs gigantes ou timbre de 12 cordas.',
    presets: [
      { name: 'Riff Sub-Grave', values: { lowoct: 68, highoct: 0, dry: 88 } },
      { name: 'Órgão / 12 Cordas', values: { lowoct: 45, highoct: 58, dry: 80 } },
      { name: 'Synth Bass Puro', values: { lowoct: 95, highoct: 18, dry: 0 } },
    ],
  },
  'dual melody': {
    ref: 'Eventide PitchFactor Dual Pitch',
    character: 'Duas vozes independentes em semitons (+0..+24 e -24..0) com volumes separados para criar quintas, oitavas e texturas largas.',
    presets: [
      { name: 'Quinta + Oitava', values: { hipitch: 7, lowpitch: -12, dry: 85, hivol: 55, lowvol: 45 } },
      { name: '12 Cordas + Sub', values: { hipitch: 12, lowpitch: -12, dry: 82, hivol: 62, lowvol: 52 } },
      { name: 'Quarta Moderna', values: { hipitch: 5, lowpitch: -7, dry: 88, hivol: 50, lowvol: 42 } },
    ],
  },
  'pitch': {
    ref: 'Boss PS-5 Dual Pitch Shifter',
    character: 'Transpositor duplo de ±12 semitons com balanço Wet/Dry e controle de precisão Range para dobras e drop-tuning criativo.',
    presets: [
      { name: 'Oitava Acima', values: { hipitch: 12, lowpitch: 0, wet: 52, dry: 88, range: 60 } },
      { name: 'Sub + Quinta', values: { hipitch: 7, lowpitch: -12, wet: 56, dry: 84, range: 70 } },
      { name: 'Drop 1 Oitava', values: { hipitch: 0, lowpitch: -12, wet: 95, dry: 0, range: 80 } },
    ],
  },
  'harmony d': {
    ref: 'Boss PS-6 Harmonist Diatônico',
    character: 'Harmonizador inteligente em duas vozes que respeita o tom (Key) e a escala (Mode) para solos estilo Iron Maiden e Thin Lizzy.',
    presets: [
      { name: 'Terça Twin Lead', values: { mix: 46, key: 0, mode: 0, interval1: 8, interval2: 6, smooth: 1 } },
      { name: 'Terça + Quinta', values: { mix: 52, key: 9, mode: 1, interval1: 8, interval2: 9, smooth: 1 } },
      { name: 'Coro Harmônico', values: { mix: 58, key: 4, mode: 1, interval1: 8, interval2: 13, smooth: 1 } },
    ],
  },
  'pitch s': {
    ref: 'DigiTech Whammy Pitch Pedal',
    character: 'O lendário pedal vermelho de pitch expressivo (Tom Morello / Jack White): controle o salto de afinação via Position.',
    presets: [
      { name: 'Morello +1 Oct', values: { range: 1, position: 100, mix: 100, level: 78 } },
      { name: 'Harmony +Oct/Dry', values: { range: 0, position: 100, mix: 52, level: 80 } },
      { name: 'Dive Bomb Grave', values: { range: 3, position: 100, mix: 100, level: 80 } },
    ],
  },
  'ring mod': {
    ref: 'Moogerfooger MF-102 Ring Modulator',
    character: 'Modulador em anel analógico que soma e subtrai frequências criando de tremolos vintage até sinos metálicos sci-fi.',
    presets: [
      { name: 'Tremolo Vintage', values: { mix: 38, freq: 12, fine: 0, tone: 54 } },
      { name: 'Sino Jazz/Fusion', values: { mix: 48, freq: 56, fine: 8, tone: 62 } },
      { name: 'Robô Sci-Fi', values: { mix: 76, freq: 82, fine: -18, tone: 74 } },
    ],
  },
  'tape mod': {
    ref: 'Strymon Deco Tape Saturation',
    character: 'Deck de fita magnética de estúdio que adiciona compressão quente de óxido (Saturation) e amacia agudos ríspidos (High Cut).',
    presets: [
      { name: 'Calor 2-Polegadas', values: { saturation: 34, mix: 65, volume: 66, highcut: 28 } },
      { name: 'Fita Empurrada', values: { saturation: 64, mix: 82, volume: 64, highcut: 42 } },
      { name: 'Cassete Saturado', values: { saturation: 88, mix: 95, volume: 60, highcut: 65 } },
    ],
  },
  'pitch pedal': {
    ref: 'DigiTech Whammy 5 / Boss S-Bend (WaveOD Splice)',
    character: 'Pitch shifter expressivo de baixa latência (±2 oitavas do Heel ao Toe) com rampa automática Rise/Fall para solos e dive-bombs limpos.',
    presets: [
      { name: 'Whammy +1 Oitava', values: { pedal: 100, toe: 12, heel: 0, rise: 0, fall: 0, mix: 100, level: 0 } },
      { name: 'Dive Bomb -1 Oct', values: { pedal: 100, toe: -12, heel: 0, rise: 180, fall: 220, mix: 100, level: 1 } },
      { name: 'S-Bend +2 Oct', values: { pedal: 100, toe: 24, heel: 0, rise: 320, fall: 280, mix: 65, level: 0.5 } },
    ],
  },
  'poly shift': {
    ref: 'DigiTech Whammy DT Chords / EHX Pitch Fork+',
    character: 'Pitch shifter polifônico multirresolução que transpõe acordes inteiros sem embolar, com controle Response e pedal contínuo.',
    presets: [
      { name: 'Drop Tune -2 st', values: { pedal: 100, toe: -2, heel: 0, rise: 0, fall: 0, mix: 100, level: 0.5, response: 0 } },
      { name: 'Capo +5 Acordes', values: { pedal: 100, toe: 5, heel: 0, rise: 0, fall: 0, mix: 100, level: 0.5, response: 1 } },
      { name: 'Swell +1 Oct Acordes', values: { pedal: 100, toe: 12, heel: 0, rise: 450, fall: 500, mix: 55, level: 0, response: 2 } },
    ],
  },
  'poly octave': {
    ref: 'Electro-Harmonix POG2 / Boss OC-5 Polifônico',
    character: 'Gerador polifônico de 4 oitavas simultâneas (-2, -1, +1 e +2) que acompanha acordes complexos com timbre de 12 cordas ou órgão.',
    presets: [
      { name: '12 Cordas + Sub', values: { dry: 90, sub2: 0, sub1: 45, up1: 68, up2: 18, level: 0, response: 1 } },
      { name: 'Riff Sub-Grave POG', values: { dry: 85, sub2: 32, sub1: 92, up1: 15, up2: 0, level: 1, response: 0 } },
      { name: 'Catedral Shimmer', values: { dry: 70, sub2: 28, sub1: 65, up1: 75, up2: 52, level: 0, response: 2 } },
    ],
  },
  'poly harmony': {
    ref: 'Eventide H9 / PitchFactor Dual Poly Harmonizer',
    character: 'Duas vozes polifônicas em intervalos fixos com ajuste fino em cents, Pan estéreo independente e preservação de formante.',
    presets: [
      { name: 'Quinta + Oitava L/R', values: { dry: 90, v1interval: 7, v1fine: -4, v1level: 65, v1pan: -65, v2interval: 12, v2fine: 4, v2level: 55, v2pan: 65, formant: 1, level: 0, response: 1 } },
      { name: 'MicroPitch Estéreo 80s', values: { dry: 100, v1interval: 0, v1fine: -9, v1level: 68, v1pan: -85, v2interval: 0, v2fine: 9, v2level: 68, v2pan: 85, formant: 1, level: 0, response: 0 } },
      { name: 'Quartas + Sub Grave', values: { dry: 85, v1interval: 5, v1fine: 0, v1level: 62, v1pan: -50, v2interval: -12, v2fine: 0, v2level: 58, v2pan: 50, formant: 1, level: 0.5, response: 1 } },
    ],
  },
  'scale harmony': {
    ref: 'Boss PS-6 Harmonist / Eventide Diatonic Twin Lead',
    character: 'Harmonizador diatônico inteligente de 2 vozes em 9 escalas musicais com abertura estéreo para solos dobrados estilo Iron Maiden e Queen.',
    presets: [
      { name: 'Twin Lead Am (+3ª)', values: { dry: 95, key: 9, scale: 1, v1interval: 8, v1level: 72, v1pan: 35, v2interval: 10, v2level: 0, v2pan: -35, level: 0 } },
      { name: 'Tríade Épica Em (3ª+5ª)', values: { dry: 90, key: 4, scale: 1, v1interval: 8, v1level: 68, v1pan: -60, v2interval: 10, v2level: 60, v2pan: 60, level: 0 } },
      { name: 'Dueto Maior G (+3ª/-6ª)', values: { dry: 92, key: 7, scale: 0, v1interval: 8, v1level: 65, v1pan: -45, v2interval: 2, v2level: 52, v2pan: 45, level: 0 } },
    ],
  },
  'poly organ': {
    ref: 'Hammond B3 / Electro-Harmonix B9 Tonewheel Organ',
    character: 'Órgão eletromecânico polifônico de 9 drawbars reais (16\' a 1\') tocado direto na guitarra com Attack, Release, Tone e Sustain.',
    presets: [
      { name: 'Jazz Soul B3 (888)', values: { dry: 0, "16'": 8, "51/3'": 8, "8'": 8, "4'": 0, "22/3'": 0, "2'": 0, "13/5'": 0, "11/3'": 0, "1'": 0, tone: 52, attack: 8, release: 140, sustain: 55, level: 1 } },
      { name: 'Rock & Gospel Full', values: { dry: 15, "16'": 8, "51/3'": 8, "8'": 8, "4'": 6, "22/3'": 4, "2'": 5, "13/5'": 3, "11/3'": 4, "1'": 6, tone: 72, attack: 5, release: 180, sustain: 68, level: 0.5 } },
      { name: 'Pad Catedral Suave', values: { dry: 25, "16'": 8, "51/3'": 4, "8'": 8, "4'": 7, "22/3'": 0, "2'": 5, "13/5'": 0, "11/3'": 3, "1'": 4, tone: 44, attack: 220, release: 750, sustain: 80, level: 0 } },
    ],
  },
  'poly synth': {
    ref: 'Roland Juno-60 / Boss SY-300 Polyphonic Synth',
    character: 'Sintetizador polifônico de até 6 vozes independentes (Saw, Square, Pulse, Soft) com Sub-oscilador, Detune e filtro ressonante por palhetada.',
    presets: [
      { name: '80s Brass Polysynth', values: { dry: 15, wave: 0, sub: 35, detune: 14, cutoff: 34, resonance: 38, envamt: 68, decay: 380, attack: 18, release: 240, sustain: 65, gate: -58, level: 1 } },
      { name: 'Analog Strings Pad', values: { dry: 30, wave: 3, sub: 25, detune: 22, cutoff: 48, resonance: 22, envamt: 35, decay: 900, attack: 240, release: 850, sustain: 82, gate: -60, level: 0.5 } },
      { name: 'Cyber Funk Pluck', values: { dry: 10, wave: 2, sub: 60, detune: 8, cutoff: 24, resonance: 56, envamt: 82, decay: 190, attack: 0, release: 120, sustain: 28, gate: -56, level: 1.5 } },
    ],
  },

  // ======================== MENU 2: WAH & ENVELOPE ========================
  'voks wah': {
    ref: 'Vox V847 Clyde McCoy Wah',
    character: 'O primeiro wah clássico: garganta vocal doce, graves abertos e agudos sedosos imortalizados por Hendrix e Clapton.',
    presets: [
      { name: 'Vocal Hendrix', values: { range: 64, q: 52, position: 54, volume: 68 } },
      { name: 'Cocked Médio', values: { range: 58, q: 66, position: 46, volume: 70 } },
      { name: 'Brilho Funk', values: { range: 78, q: 58, position: 68, volume: 68 } },
    ],
  },
  'cry wah': {
    ref: 'Dunlop Cry Baby GCB95',
    character: 'Varredura incisiva nos médios-agudos com mordida clássica que corta qualquer mix de hard rock ou groove funk.',
    presets: [
      { name: 'Shaft Funk', values: { range: 74, q: 62, position: 62, volume: 68 } },
      { name: 'Slash / Schenker', values: { range: 66, q: 74, position: 48, volume: 72 } },
      { name: 'Lead Agressivo', values: { range: 86, q: 68, position: 58, volume: 70 } },
    ],
  },
  'rack wah': {
    ref: 'Dunlop DCR-2SR Cry Baby Rack',
    character: 'Wah custom de rack com Q largo, chave EQ ativa e varredura estendida usada em palcos de metal e hard rock.',
    presets: [
      { name: 'Petrucci Throat', values: { range: 72, q: 64, position: 46, volume: 70, eq: 1 } },
      { name: 'Kirk Lead Sweep', values: { range: 85, q: 72, position: 58, volume: 72, eq: 1 } },
      { name: 'Modern Wide', values: { range: 78, q: 48, position: 52, volume: 68, eq: 0 } },
    ],
  },
  'bass wah': {
    ref: 'Dunlop 105Q Cry Baby Bass Wah',
    character: 'Filtra apenas os médios e harmônicos superiores mantendo os subgraves intactos para linhas pesadas e slap.',
    presets: [
      { name: 'Funk Bass Quack', values: { range: 68, q: 64, position: 58, volume: 70 } },
      { name: 'Cliff Lead Wah', values: { range: 84, q: 76, position: 52, volume: 74 } },
      { name: 'Filtro Grave', values: { range: 54, q: 56, position: 36, volume: 68 } },
    ],
  },
  'touch wah': {
    ref: 'Mu-Tron III / Boss TW-1 Touch Wah',
    character: 'Filtro controlado pela dinâmica da mão direita: toque suave para som fechado e ataque forte para o estalo funk.',
    presets: [
      { name: 'Stevie / Funk Up', values: { sense: 68, range: 66, q: 62, mix: 90, mode: 0 } },
      { name: 'Jerry Garcia', values: { sense: 74, range: 72, q: 70, mix: 95, mode: 0 } },
      { name: 'Down Filter Groove', values: { sense: 66, range: 64, q: 68, mix: 88, mode: 1 } },
    ],
  },
  'auto wah': {
    ref: 'Boss AW-3 / LFO Auto-Wah',
    character: 'Filtro wah cíclico movido por oscilador LFO com limites independentes de grave (Low) e agudo (High).',
    presets: [
      { name: 'Pulso Funk', values: { depth: 72, rateHz: 2.2, q: 62, low: 32, high: 76, volume: 68 } },
      { name: 'Varredura Lenta', values: { depth: 64, rateHz: 0.55, q: 54, low: 25, high: 68, volume: 68 } },
      { name: 'Rítmico Rápido', values: { depth: 82, rateHz: 4.6, q: 72, low: 38, high: 84, volume: 68 } },
    ],
  },

  // ======================== MENU 3: OVERDRIVE / DIST / FUZZ ========================
  'skreamer': {
    ref: 'Ibanez TS808 Tube Screamer',
    character: 'O pedal verde mais famoso da história (chip JRC4558): enxuga graves soltos e projeta médios vocais cremosos.',
    presets: [
      { name: 'SRV Amp Push', values: { gain: 16, tone: 58, volume: 82 } },
      { name: 'Texas Blues', values: { gain: 52, tone: 54, volume: 64 } },
      { name: 'Tight Metal Boost', values: { gain: 8, tone: 64, volume: 90 } },
    ],
  },
  'skreamer 9': {
    ref: 'Ibanez TS9 Tube Screamer',
    character: 'Saída mais aberta e brilhante que o TS808, com mordida extra nos médios-agudos que fura qualquer banda ao vivo.',
    presets: [
      { name: 'Boost Cortante', values: { gain: 20, tone: 56, volume: 80 } },
      { name: 'Rock Crunch 80s', values: { gain: 58, tone: 58, volume: 64 } },
      { name: 'Lead Cantado', values: { gain: 80, tone: 62, volume: 66 } },
    ],
  },
  'butter od': {
    ref: 'Mad Professor Sweet Honey OD',
    character: 'Overdrive boutique de baixa compressão: limpa apenas aliviando a palhetada e satura quando você ataca com força.',
    presets: [
      { name: 'Toque Sensível', values: { gain: 34, volume: 68 } },
      { name: 'Blues Amanteigado', values: { gain: 60, volume: 64 } },
      { name: 'Tweed Rasgado', values: { gain: 84, volume: 60 } },
    ],
  },
  'warm od': {
    ref: 'Klon Centaur Professional Overdrive',
    character: 'Circuito lendário que soma sinal limpo em paralelo aos diodos de germânio: encorpa o timbre com brilho nobre.',
    presets: [
      { name: 'Clean Dourado', values: { gain: 20, tone: 58, volume: 74 } },
      { name: 'Mayer Edge', values: { gain: 48, tone: 60, volume: 66 } },
      { name: 'Centaur Roar', values: { gain: 78, tone: 62, volume: 60 } },
    ],
  },
  'super od': {
    ref: 'Boss SD-1 Super OverDrive',
    character: 'Clipagem assimétrica rica em harmônicos pares: o parceiro clássico de Zakk Wylde e Eddie para empurrar Marshalls.',
    presets: [
      { name: 'Marshall Push', values: { gain: 18, tone: 56, volume: 84 } },
      { name: 'Hard Crunch', values: { gain: 56, tone: 54, volume: 64 } },
      { name: 'Solo Assimétrico', values: { gain: 82, tone: 60, volume: 66 } },
    ],
  },
  'blues od': {
    ref: 'Boss BD-2 Blues Driver',
    character: 'Estágios JFET discretos que respondem exatamente como um combo valvulado: graves inteiros e dinâmica explosiva.',
    presets: [
      { name: 'Clean Estalado', values: { gain: 26, tone: 54, volume: 68 } },
      { name: 'Blues Expressivo', values: { gain: 54, tone: 50, volume: 62 } },
      { name: 'Garage Quase-Fuzz', values: { gain: 86, tone: 44, volume: 58 } },
    ],
  },
  'full od': {
    ref: 'Fulltone OCD (HP / LP)',
    character: 'Clipagem MOSFET com enorme faixa dinâmica: LP mantém transparência estilo Fender; HP entrega rugido britânico.',
    presets: [
      { name: 'LP Breakup Aberto', values: { gain: 30, tone: 58, volume: 68, mode: 0 } },
      { name: 'HP British Crunch', values: { gain: 56, tone: 56, volume: 60, mode: 1 } },
      { name: 'HP Arena Lead', values: { gain: 82, tone: 60, volume: 62, mode: 1 } },
    ],
  },
  'breaker od': {
    ref: 'Marshall Bluesbreaker MkI (1992)',
    character: 'O pai dos overdrives transparentes (Morning Glory / King of Tone): brilho vítreo e saturação leve sem comprimir.',
    presets: [
      { name: 'Glass Always-On', values: { gain: 36, tone: 60, volume: 72 } },
      { name: 'Worship Edge', values: { gain: 58, tone: 58, volume: 68 } },
      { name: 'Clapton Blues', values: { gain: 82, tone: 54, volume: 66 } },
    ],
  },
  'gerden od': {
    ref: 'Hermida Audio Zendrive',
    character: 'O som de um Dumble Overdrive Special em pedal: Voice regula o ataque e a doçura vocal dos médios.',
    presets: [
      { name: 'Dumble Edge', values: { gain: 28, tone: 54, volume: 70, voice: 46 } },
      { name: 'Carlton Fusion', values: { gain: 54, tone: 52, volume: 62, voice: 60 } },
      { name: 'Robben Vocal Lead', values: { gain: 76, tone: 56, volume: 64, voice: 72 } },
    ],
  },
  'timmy od': {
    ref: 'Paul Cochrane Timmy Overdrive',
    character: 'EQ pré/pós inteligente (Bass enxuga antes da distorção; Treble lapida depois) com 3 modos de clipagem simétrica/assimétrica.',
    presets: [
      { name: 'Puro Transparente', values: { gain: 30, bass: 44, treble: 56, volume: 68, mode: 0 } },
      { name: 'Mordida Assimétrica', values: { gain: 56, bass: 48, treble: 58, volume: 64, mode: 1 } },
      { name: 'Drive Comprimido', values: { gain: 76, bass: 42, treble: 54, volume: 62, mode: 2 } },
    ],
  },
  'master od': {
    ref: 'Marshall Guv’nor MkI',
    character: 'O primeiro “Marshall in a Box” com EQ ativo de 3 bandas: transforma qualquer amp limpo numa parede britânica.',
    presets: [
      { name: 'JTM Crunch', values: { gain: 44, bass: 56, middle: 58, treble: 56, volume: 64 } },
      { name: 'Gary Moore Lead', values: { gain: 78, bass: 60, middle: 68, treble: 58, volume: 64 } },
      { name: '80s British Rhythm', values: { gain: 68, bass: 58, middle: 52, treble: 64, volume: 60 } },
    ],
  },
  'solar fuzz': {
    ref: 'Sola Sound Tone Bender MkII',
    character: 'Fuzz inglês de 3 transistores de germânio (Jimmy Page / Jeff Beck): ataque rasgado, médios presentes e zero lama.',
    presets: [
      { name: 'Yardbirds 66', values: { fuzz: 52, volume: 66 } },
      { name: 'Zeppelin I Riff', values: { fuzz: 76, volume: 64 } },
      { name: 'Sustain Rasgado', values: { fuzz: 94, volume: 66 } },
    ],
  },
  'fuzz cream': {
    ref: 'Electro-Harmonix Big Muff Pi',
    character: 'Quatro estágios em cascata para paredes densas de fuzz e solos com sustain de violino estilo Gilmour e Smashing Pumpkins.',
    presets: [
      { name: 'Gilmour Violin', values: { sustain: 74, tone: 46, volume: 66 } },
      { name: '90s Alt Wall', values: { sustain: 86, tone: 58, volume: 62 } },
      { name: 'Stoner Grave', values: { sustain: 80, tone: 32, volume: 64 } },
    ],
  },
  'red fuzz': {
    ref: 'Dallas Arbiter Fuzz Face',
    character: 'Fuzz redondo e peludo que interage diretamente com a guitarra: abaixe o volume do instrumento para um clean cintilante.',
    presets: [
      { name: 'Blues Peludo', values: { fuzz: 58, volume: 68 } },
      { name: 'Woodstock 69', values: { fuzz: 86, volume: 66 } },
      { name: 'Fuzz no Talo', values: { fuzz: 98, volume: 64 } },
    ],
  },
  'jp dist': {
    ref: 'Boss DS-1 Distortion (1978)',
    character: 'Ataque imediato e granulação clássica (Cobain / Vai / Satriani): brilha tanto sozinho quanto empurrando um amp levemente sujo.',
    presets: [
      { name: 'Grunge 91', values: { gain: 72, tone: 46, volume: 64 } },
      { name: 'Satriani Lead', values: { gain: 82, tone: 38, volume: 68 } },
      { name: 'Crunch Cortante', values: { gain: 44, tone: 48, volume: 64 } },
    ],
  },
  'dark mouse': {
    ref: 'ProCo RAT 2 (LM308)',
    character: 'Do overdrive áspero ao fuzz maciço: lembre-se que o knob Filter funciona ao contrário (subir deixa mais escuro e gordo!).',
    presets: [
      { name: 'Indie Crunch', values: { gain: 36, filter: 52, volume: 66 } },
      { name: 'Hard Rock 80s', values: { gain: 66, filter: 44, volume: 62 } },
      { name: 'Doom / FuzzRAT', values: { gain: 90, filter: 64, volume: 58 } },
    ],
  },
  'plexi dist': {
    ref: 'Wampler Plexi-Drive Deluxe',
    character: 'Captura a compressão elástica e o rugido de um stack Marshall 1959 Super Lead de 100W com EQ completo de 3 bandas.',
    presets: [
      { name: 'AC/DC Rhythm', values: { gain: 48, bass: 54, middle: 64, treble: 60, volume: 64 } },
      { name: '70s Arena Stack', values: { gain: 70, bass: 58, middle: 66, treble: 62, volume: 60 } },
      { name: 'Hot-Rod Lead', values: { gain: 86, bass: 52, middle: 72, treble: 64, volume: 64 } },
    ],
  },
  'master dist': {
    ref: 'Marshall ShredMaster (1991)',
    character: 'Distorção britânica eternizada por Jonny Greenwood (Radiohead) e metal anos 90: o knob Contour esculpe toda a região média.',
    presets: [
      { name: 'OK Computer Alt', values: { gain: 64, bass: 56, contour: 44, treble: 60, volume: 62 } },
      { name: '90s Metal Scoop', values: { gain: 82, bass: 66, contour: 78, treble: 66, volume: 60 } },
      { name: 'Solo Britânico', values: { gain: 78, bass: 54, contour: 28, treble: 58, volume: 66 } },
    ],
  },
  'dist plus': {
    ref: 'MXR M104 Distortion+',
    character: 'Clipagem de germânio crua e explosiva consagrada por Randy Rhoads na frente de amplificadores valvulados quentes.',
    presets: [
      { name: '70s Classic Rock', values: { gain: 58, volume: 68 } },
      { name: 'Rhoads Boost', values: { gain: 78, volume: 74 } },
      { name: 'Raw Punk Bite', values: { gain: 92, volume: 66 } },
    ],
  },
  'shark': {
    ref: 'MI Audio Crunch Box',
    character: 'JCM800 hot-rodded de altíssimo ganho em formato compacto: médios ferozes, harmônicos fáceis e sustain imediato.',
    presets: [
      { name: '800 Hot Crunch', values: { gain: 50, tone: 56, volume: 62 } },
      { name: 'Shred 80s', values: { gain: 76, tone: 60, volume: 60 } },
      { name: 'Sustain Máximo', values: { gain: 90, tone: 54, volume: 62 } },
    ],
  },
  'strive': {
    ref: 'Suhr Riot Distortion',
    character: 'High-gain boutique com pegada de amplificador 100W e chave Voice de 3 modos (natural dinâmico, comprimido suave e simétrico).',
    presets: [
      { name: 'Amp-Like Aberto', values: { gain: 56, tone: 56, volume: 62, mode: 0 } },
      { name: 'Fusion Líquido', values: { gain: 76, tone: 54, volume: 62, mode: 1 } },
      { name: 'Modern Tight', values: { gain: 84, tone: 62, volume: 60, mode: 2 } },
    ],
  },
  'sardar dist': {
    ref: 'Friedman BE-OD Overdrive/Distortion',
    character: 'Todo o rugido do cabeçote Friedman BE-100 num pedal: graves calibrados pelo knob Tight e presença de válvula.',
    presets: [
      { name: 'Sunset Strip 80s', values: { gain: 52, bass: 56, treble: 58, presence: 56, tight: 50, volume: 60 } },
      { name: 'Riff Tight Moderno', values: { gain: 74, bass: 52, treble: 64, presence: 64, tight: 82, volume: 58 } },
      { name: 'Brown Sound Solo', values: { gain: 84, bass: 58, treble: 56, presence: 60, tight: 62, volume: 64 } },
    ],
  },
  'bass od': {
    ref: 'Boss ODB-3 / Aguilar Agro Bass OD',
    character: 'Overdrive dedicado ao contrabaixo com controle Blend (preserva o subgrave limpo!) e 3 modos de caráter tonal.',
    presets: [
      { name: 'Valvulado Quente', values: { gain: 34, tone: 48, blend: 45, volume: 66, mode: 0 } },
      { name: 'Rock Pick Grit', values: { gain: 62, tone: 58, blend: 60, volume: 64, mode: 1 } },
      { name: 'Fuzz Bass Blend', values: { gain: 84, tone: 64, blend: 70, volume: 62, mode: 2 } },
    ],
  },
  'bass dist': {
    ref: 'Darkglass Microtubes B7K Bass Dist',
    character: 'A referência moderna do baixo rock/metal: clank metálico articulado nos agudos com subgraves monolíticos via Blend.',
    presets: [
      { name: 'Growl Moderno', values: { gain: 46, blend: 52, bass: 58, treble: 58, volume: 64 } },
      { name: 'Djent Clank', values: { gain: 74, blend: 65, bass: 62, treble: 72, volume: 62 } },
      { name: 'Stoner Pesado', values: { gain: 86, blend: 72, bass: 68, treble: 50, volume: 60 } },
    ],
  },
  'dark pulse': { ref: 'Rig Gilmour — Era Pulse (1994)', character: 'Cadeia inspirada no timbre de arena de David Gilmour em 1994: sustain líquido e médios cantantes.', presets: [
    { name: 'Shine On Lead', values: { gain: 58, tone: 54, volume: 64 } },
    { name: 'Sorrow Riff', values: { gain: 74, tone: 58, volume: 62 } },
    { name: 'Pulse Comfortably', values: { gain: 86, tone: 62, volume: 66 } },
  ]},
  'dark pompeii': { ref: 'Rig Gilmour — Live at Pompeii (1971)', character: 'Fuzz de silício ardido combinado à abertura dinâmica vintage de Pompeia.', presets: [
    { name: 'Echoes Funky', values: { gain: 46, tone: 56, volume: 66 } },
    { name: 'Echoes Fuzz', values: { gain: 78, tone: 58, volume: 64 } },
    { name: 'One of These Days', values: { gain: 88, tone: 64, volume: 64 } },
  ]},
  'dark wall': { ref: 'Rig Gilmour — The Wall (1979)', character: 'Ram’s Head Muff empurrado e equalizado para solos épicos que cortam a mix.', presets: [
    { name: 'Mother Solo', values: { gain: 68, tone: 54, volume: 64 } },
    { name: 'Young Lust Crunch', values: { gain: 56, tone: 60, volume: 64 } },
    { name: 'Comfortably Numb', values: { gain: 86, tone: 60, volume: 68 } },
  ]},
  'dark comp': { ref: 'MXR Dyna Comp Script (Gilmour)', character: 'Compressão vintage aveludada para sustentar bends limpos e lap steel.', presets: [
    { name: 'Brick Pt.2 Funk', values: { gain: 58, attack: 35, volume: 65 } },
    { name: 'Shine On Intro', values: { gain: 72, attack: 48, volume: 68 } },
    { name: 'Clean Sutil', values: { gain: 34, attack: 55, volume: 62 } },
  ]},
  'dark tube driver': { ref: 'BK Butler Tube Driver (12AX7)', character: 'Overdrive valvulado real usado por Gilmour e Eric Johnson para timbres vocais aveludados.', presets: [
    { name: 'Blues Quente', values: { gain: 38, tone: 54, volume: 66 } },
    { name: 'Cliffs of Dover', values: { gain: 64, tone: 46, volume: 64 } },
    { name: 'Division Bell', values: { gain: 78, tone: 56, volume: 66 } },
  ]},
  'dark muff': { ref: 'EHX 1973 Violet Ram’s Head Muff', character: 'O Big Muff mais cobiçado para solos: sustain infinito com separação superior de cordas.', presets: [
    { name: 'Time Solo 73', values: { gain: 74, tone: 56, volume: 64 } },
    { name: 'Animals Lead', values: { gain: 84, tone: 62, volume: 66 } },
    { name: 'Fuzz Encorpado', values: { gain: 78, tone: 42, volume: 62 } },
  ]},
  'dark muff lite': { ref: 'EHX Ram’s Head Muff (CPU Lite)', character: 'Mesma assinatura vocal do Ram’s Head 73 com consumo mínimo de DSP.', presets: [
    { name: 'Lead Clássico', values: { gain: 74, tone: 56, volume: 64 } },
    { name: 'Wall Sostenuto', values: { gain: 86, tone: 60, volume: 66 } },
    { name: 'Riff Denso', values: { gain: 78, tone: 44, volume: 62 } },
  ]},
  'pulse rig': { ref: 'Workstation Gilmour — Pulse', character: 'Timbre completo da era 1994 pronto para solos de estádio.', presets: [
    { name: 'Coming Back', values: { gain: 54, tone: 56, volume: 64 } },
    { name: 'High Hopes', values: { gain: 72, tone: 58, volume: 64 } },
    { name: 'Pulse Finale', values: { gain: 86, tone: 62, volume: 68 } },
  ]},
  'pompeii rig': { ref: 'Workstation Gilmour — Pompeii', character: 'Textura psicodélica crua e orgânica do anfiteatro de 1971.', presets: [
    { name: 'Groove 71', values: { gain: 48, tone: 56, volume: 64 } },
    { name: 'Pompeii Lead', values: { gain: 78, tone: 58, volume: 66 } },
    { name: 'Fuzz Psicodélico', values: { gain: 90, tone: 62, volume: 64 } },
  ]},
  'wall rig': { ref: 'Workstation Gilmour — The Wall', character: 'Sustain monumental com recorte cirúrgico inspirado no álbum de 1979.', presets: [
    { name: 'Hey You Lead', values: { gain: 68, tone: 56, volume: 64 } },
    { name: 'Run Like Hell', values: { gain: 46, tone: 62, volume: 66 } },
    { name: 'Numb Solo II', values: { gain: 88, tone: 60, volume: 68 } },
  ]},
  'green drive': { ref: 'Ibanez TS808 (Modelagem Analógica)', character: 'Circuito físico do Tube Screamer com resposta não-linear autêntica.', presets: [
    { name: 'Clean Tight', values: { gain: 15, tone: 60, volume: 82 } },
    { name: 'Blues Quente', values: { gain: 54, tone: 54, volume: 64 } },
    { name: 'Solo Vocal', values: { gain: 78, tone: 58, volume: 66 } },
  ]},
  'rodent dist': { ref: 'ProCo RAT (Modelagem Analógica)', character: 'Modelagem física do operacional LM308 com filtro reverso autêntico.', presets: [
    { name: 'Drive Áspero', values: { gain: 38, tone: 44, volume: 66 } },
    { name: 'Alt Rock 90s', values: { gain: 68, tone: 48, volume: 60 } },
    { name: 'Fuzz Pesado', values: { gain: 88, tone: 36, volume: 58 } },
  ]},
  'round fuzz': { ref: 'Dallas Arbiter Fuzz Face (Circuito)', character: 'Par de transistores casados que limpam cristalinos no volume da guitarra.', presets: [
    { name: 'Jimi Clean-Up', values: { gain: 62, tone: 56, volume: 68 } },
    { name: 'Band of Gypsys', values: { gain: 84, tone: 54, volume: 66 } },
    { name: 'Fuzz Saturado', values: { gain: 95, tone: 48, volume: 64 } },
  ]},
  'treble boost': { ref: 'Dallas Rangemaster Treble Booster', character: 'O segredo de Tony Iommi, Brian May e Rory Gallagher: transforma amps escuros em lâminas de rock.', presets: [
    { name: 'Clapton Beano', values: { boost: 52, gain: 52, tone: 58, volume: 72 } },
    { name: 'Brian May Chime', values: { boost: 72, gain: 72, tone: 66, volume: 78 } },
    { name: 'Sabbath Riff', values: { boost: 86, gain: 86, tone: 54, volume: 82 } },
  ]},

  // ======================== MENU 4: AMPLIFIERS ========================
  'twd deluxe': {
    ref: 'Fender ’57 Tweed Deluxe (5E3)',
    character: 'Combo 12W revestido em tweed (Neil Young / Don Felder): médios amadeirados que rasgam deliciosamente ao subir o Gain.',
    presets: [
      { name: 'Clean Amadeirado', values: { gain: 26, tone: 58, volume: 72 } },
      { name: 'Hotel California', values: { gain: 56, tone: 62, volume: 64 } },
      { name: 'Neil Young Melt', values: { gain: 86, tone: 66, volume: 58 } },
    ],
  },
  'b-man n': {
    ref: 'Fender ’59 Bassman 4x10 (Normal)',
    character: 'O avô de todos os Marshalls: canal Normal encorpado, quente e elástico — uma das melhores plataformas de pedais já criadas.',
    presets: [
      { name: 'Plataforma Limpa', values: { gain: 28, bass: 50, middle: 56, treble: 60, presence: 56, volume: 68 } },
      { name: 'Chicago Blues', values: { gain: 58, bass: 46, middle: 62, treble: 62, presence: 58, volume: 60 } },
      { name: 'Tweed no Talo', values: { gain: 82, bass: 40, middle: 68, treble: 66, presence: 62, volume: 56 } },
    ],
  },
  'b-man bri': {
    ref: 'Fender ’59 Bassman 4x10 (Bright)',
    character: 'Canal Bright do Bassman 59: ataque estalado, graves mais enxutos e harmônicos vivos para country, rockabilly e blues-rock.',
    presets: [
      { name: 'Twang Estalado', values: { gain: 30, bass: 52, middle: 54, treble: 60, presence: 54, volume: 66 } },
      { name: 'Buddy Guy Bite', values: { gain: 58, bass: 48, middle: 62, treble: 62, presence: 58, volume: 60 } },
      { name: 'Proto-Plexi 59', values: { gain: 80, bass: 44, middle: 68, treble: 64, presence: 62, volume: 58 } },
    ],
  },
  'dark double': {
    ref: 'Fender ’65 Twin Reverb (Blackface)',
    character: '85W de headroom cristalino: médios levemente cavados, graves profundos e chave Bright para o brilho surf/funk definitivo.',
    presets: [
      { name: 'Clean Cristalino', values: { gain: 28, bass: 52, middle: 48, treble: 60, bright: 1, volume: 68 } },
      { name: 'Wes Jazz Warm', values: { gain: 24, bass: 56, middle: 62, treble: 36, bright: 0, volume: 70 } },
      { name: 'SRV Loud Clean', values: { gain: 54, bass: 50, middle: 58, treble: 62, bright: 1, volume: 62 } },
    ],
  },
  'dark deluxe': {
    ref: 'Fender ’65 Deluxe Reverb (AB763)',
    character: 'O amplificador mais gravado de Nashville e Los Angeles: 22W 6V6 com transição mágica entre vidro limpo e breakup doce.',
    presets: [
      { name: 'Estúdio LA Clean', values: { gain: 32, bass: 50, treble: 62, volume: 68 } },
      { name: 'Nashville Edge', values: { gain: 56, bass: 46, treble: 64, volume: 62 } },
      { name: '6V6 Empurrado', values: { gain: 78, bass: 42, treble: 60, volume: 58 } },
    ],
  },
  'supero 2 cl': {
    ref: 'Supro 1624T Dual-Tone (Clean)',
    character: 'Combo americano classe A dos anos 60 com médios pronunciados, compressão elástica e charme retrô inconfundível.',
    presets: [
      { name: '60s Soul Clean', values: { gain: 30, tone: 58, volume: 68 } },
      { name: 'Delta Slide', values: { gain: 52, tone: 54, volume: 64 } },
      { name: 'Breakup Vintage', values: { gain: 72, tone: 62, volume: 60 } },
    ],
  },
  'supero 2 od': {
    ref: 'Supro 1624T Dual-Tone (Canais 1+2)',
    character: 'Os dois canais do Supro somados em paralelo (Jimmy Page no Led Zeppelin I): misture Gain 1 gordo com Gain 2 cortante!',
    presets: [
      { name: 'Communication Riff', values: { gain1: 58, tone1: 48, gain2: 66, tone2: 68, volume: 62 } },
      { name: 'Zeppelin I Solo', values: { gain1: 76, tone1: 52, gain2: 82, tone2: 72, volume: 60 } },
      { name: 'Blues Rasgado', values: { gain1: 46, tone1: 44, gain2: 52, tone2: 62, volume: 64 } },
    ],
  },
  'voks 15tb': {
    ref: 'Vox AC15C1 Top Boost (EL84)',
    character: '15W de válvulas EL84 sem feedback negativo: chime britânico ágil onde o Tone Cut amacia o topo quando você sobe.',
    presets: [
      { name: 'Chime Indie/Pop', values: { gain: 32, bass: 50, treble: 64, tonecut: 28, volume: 68 } },
      { name: 'Worship Edge', values: { gain: 56, bass: 48, treble: 62, tonecut: 36, volume: 62 } },
      { name: 'EL84 Saturado', values: { gain: 80, bass: 44, treble: 58, tonecut: 48, volume: 58 } },
    ],
  },
  'voks 30n': {
    ref: 'Vox AC30/6 (Canal Normal)',
    character: 'O canal direto e musculoso do AC30 (Rory Gallagher / Brian May): aceita treble boosters e drives como nenhum outro.',
    presets: [
      { name: 'Clean Encorpado', values: { gain: 30, tonecut: 30, bright: 1, volume: 68 } },
      { name: 'Beatles 1964', values: { gain: 54, tonecut: 34, bright: 1, volume: 62 } },
      { name: 'Bohemian Roar', values: { gain: 84, tonecut: 46, bright: 0, volume: 58 } },
    ],
  },
  'voks 30tb': {
    ref: 'Vox AC30 Top Boost',
    character: 'O som cintilante de Liverpool, U2 e Radiohead: agudos cristalinos, harmônicos complexos e chave Char (Cool / Hot).',
    presets: [
      { name: 'The Edge Chime', values: { gain: 38, bass: 48, treble: 66, tonecut: 26, char: 0, volume: 66 } },
      { name: 'Brit Rock Crunch', values: { gain: 64, bass: 50, treble: 62, tonecut: 38, char: 1, volume: 60 } },
      { name: 'Top Boost Lead', values: { gain: 84, bass: 46, treble: 58, tonecut: 48, char: 1, volume: 58 } },
    ],
  },
  'jazz 120': {
    ref: 'Roland JC-120 Jazz Chorus',
    character: 'Ícone solid-state desde 1975 (Andy Summers / Metallica cleans / Dream Pop): zero distorção e clareza hi-fi absoluta.',
    presets: [
      { name: '80s New Wave', values: { gain: 45, bass: 52, middle: 48, treble: 64, bright: 1 } },
      { name: 'Jazz Acústico', values: { gain: 42, bass: 58, middle: 56, treble: 40, bright: 0 } },
      { name: 'Clean Metallica', values: { gain: 50, bass: 56, middle: 42, treble: 66, bright: 1 } },
    ],
  },
  'superb cl': {
    ref: 'Dumble Overdrive Special (Clean)',
    character: 'Clean tridimensional milionário (John Mayer / Robben Ford): graves rápidos, médios sedosos e headroom elástico.',
    presets: [
      { name: 'Continuum Clean', values: { gain: 30, bass: 54, middle: 56, treble: 60, presence: 54, volume: 68 } },
      { name: 'Jazz-Fusion Silk', values: { gain: 26, bass: 56, middle: 62, treble: 46, presence: 42, volume: 68 } },
      { name: 'Dynamic Bloom', values: { gain: 52, bass: 50, middle: 60, treble: 58, presence: 56, volume: 62 } },
    ],
  },
  'superb od': {
    ref: 'Dumble Overdrive Special (OD)',
    character: 'Saturação vocal inconfundível onde as notas inflam em harmônicos sem perder definição nos acordes complexos.',
    presets: [
      { name: 'Larry Carlton', values: { gain: 52, bass: 48, middle: 64, treble: 56, presence: 52, volume: 62 } },
      { name: 'Robben Ford Lead', values: { gain: 70, bass: 46, middle: 68, treble: 58, presence: 56, volume: 62 } },
      { name: 'Europa Sustain', values: { gain: 84, bass: 50, middle: 72, treble: 54, presence: 50, volume: 64 } },
    ],
  },
  'calif star cl': {
    ref: 'Mesa/Boogie Lone Star (Clean)',
    character: 'O clean mais exuberante da Mesa (Andy Timmons): mistura a doçura Blackface com peso e autoridade boutique.',
    presets: [
      { name: 'Electric Gypsy', values: { gain: 34, bass: 54, middle: 52, treble: 62, presence: 56, volume: 68 } },
      { name: 'Texas Warm Clean', values: { gain: 46, bass: 56, middle: 58, treble: 56, presence: 50, volume: 64 } },
      { name: 'Sparkle Arpejo', values: { gain: 28, bass: 48, middle: 46, treble: 68, presence: 62, volume: 68 } },
    ],
  },
  'calif star od': {
    ref: 'Mesa/Boogie Lone Star (Drive)',
    character: 'Dois estágios cascateados (Input + Gain) para ir do blues espesso ao lead aveludado de Andy Timmons.',
    presets: [
      { name: 'Blues Aveludado', values: { input: 48, gain: 44, bass: 50, middle: 58, treble: 58, presence: 54, volume: 62 } },
      { name: 'Timmons Cry For You', values: { input: 68, gain: 68, bass: 46, middle: 64, treble: 60, presence: 58, volume: 62 } },
      { name: 'Fusion espesso', values: { input: 78, gain: 76, bass: 44, middle: 68, treble: 56, presence: 54, volume: 60 } },
    ],
  },
  'bog sv cl': {
    ref: 'Bogner Shiva EL34 (Clean)',
    character: 'Clean de piano com peso de palco (Jerry Cantrell): som grande e polido que nunca soa magro mesmo em volumes altos.',
    presets: [
      { name: 'Piano Clean', values: { gain: 30, bass: 54, treble: 60, presence: 54, bright: 1, volume: 68 } },
      { name: 'Warm Humbucker', values: { gain: 34, bass: 50, treble: 64, presence: 58, bright: 1, volume: 66 } },
      { name: 'Edge Encorpado', values: { gain: 58, bass: 52, treble: 58, presence: 52, bright: 0, volume: 62 } },
    ],
  },
  'bog sv od': {
    ref: 'Bogner Shiva EL34 (Drive)',
    character: 'Crunch britânico refinado com graves musculosos e agudos amanteigados sem nenhuma rispidez.',
    presets: [
      { name: '90s Rock Rhythm', values: { gain: 54, bass: 56, middle: 60, treble: 60, presence: 56, volume: 60 } },
      { name: 'Cantrell Heavy', values: { gain: 74, bass: 60, middle: 64, treble: 62, presence: 58, volume: 58 } },
      { name: 'Shiva Singing Lead', values: { gain: 82, bass: 54, middle: 68, treble: 58, presence: 56, volume: 62 } },
    ],
  },
  'bog xt blue': {
    ref: 'Bogner Ecstasy 101B (Canal Blue)',
    character: 'Eleito por lendas de estúdio como o crunch Plexi definitivo: orgânico, tridimensional e cheio de punch.',
    presets: [
      { name: 'LA Session Crunch', values: { gain: 50, bass: 54, middle: 62, treble: 60, presence: 56, volume: 62 } },
      { name: 'Lukather Rhythm', values: { gain: 68, bass: 56, middle: 64, treble: 62, presence: 60, volume: 60 } },
      { name: 'Blue Hot Lead', values: { gain: 84, bass: 52, middle: 68, treble: 62, presence: 60, volume: 62 } },
    ],
  },
  'bog xt red': {
    ref: 'Bogner Ecstasy 101B (Canal Red)',
    character: 'Alto ganho líquido e majestoso (Steve Vai / Lukather): sustain interminável que parece tocar sozinho nos ligados.',
    presets: [
      { name: 'Hard Rock Moderno', values: { gain: 62, bass: 54, middle: 58, treble: 62, presence: 58, volume: 58 } },
      { name: 'Vai Legato Lead', values: { gain: 80, bass: 52, middle: 68, treble: 60, presence: 58, volume: 62 } },
      { name: 'High-Gain Denso', values: { gain: 86, bass: 58, middle: 56, treble: 64, presence: 62, volume: 58 } },
    ],
  },
  'doctor cl': {
    ref: 'Dr. Z Maz 38 Sr. (Clean)',
    character: 'Quarteto de EL84 boutique (Brad Paisley / Joe Walsh): une o estalo rápido de Nashville ao chime britânico.',
    presets: [
      { name: 'Paisley Tele Snap', values: { gain: 30, bass: 52, middle: 54, treble: 64, tonecut: 28, volume: 68 } },
      { name: 'Americana Clean', values: { gain: 42, bass: 54, middle: 58, treble: 58, tonecut: 38, volume: 64 } },
      { name: 'Warm Jazz/Pop', values: { gain: 26, bass: 58, middle: 60, treble: 48, tonecut: 54, volume: 68 } },
    ],
  },
  'doctor od': {
    ref: 'Dr. Z Maz 38 Sr. (Drive)',
    character: 'Crunch explosivo e imediato na palhetada onde cada corda de um acorde aberto soa separada e cristalina.',
    presets: [
      { name: 'Country-Rock Grit', values: { gain: 48, bass: 52, middle: 58, treble: 62, tonecut: 34, volume: 62 } },
      { name: 'Joe Walsh Classic', values: { gain: 68, bass: 54, middle: 64, treble: 60, tonecut: 42, volume: 60 } },
      { name: 'Boutique EL84 Lead', values: { gain: 82, bass: 50, middle: 66, treble: 58, tonecut: 48, volume: 62 } },
    ],
  },
  'dragon cl': {
    ref: 'Framus Dragon (Clean)',
    character: 'Canal limpo alemão quente e equilibrado, desenhado para transitar sem degraus para timbres pesados.',
    presets: [
      { name: 'Clean Equilibrado', values: { gain: 30, bass: 54, middle: 52, treble: 60, volume: 68 } },
      { name: 'Arpejo Prog', values: { gain: 26, bass: 50, middle: 46, treble: 66, volume: 68 } },
      { name: 'Quente Empurrado', values: { gain: 56, bass: 52, middle: 58, treble: 58, volume: 62 } },
    ],
  },
  'dragon cl b': {
    ref: 'Framus Dragon (Clean Bright)',
    character: 'Variação brilhante do Framus Dragon: destaca harmônicos superiores em guitarras de 7 cordas ou humbuckers escuros.',
    presets: [
      { name: 'Cristal 7-Cordas', values: { gain: 28, bass: 48, middle: 48, treble: 64, volume: 68 } },
      { name: 'Funk Moderno', values: { gain: 34, bass: 52, middle: 52, treble: 66, volume: 66 } },
      { name: 'Glass Breakup', values: { gain: 54, bass: 50, middle: 56, treble: 62, volume: 62 } },
    ],
  },
  'dragon od': {
    ref: 'Framus Dragon (Crunch / Lead)',
    character: 'Rosnado alemão agressivo nos médios-graves com corte rápido para post-hardcore, prog e metal moderno.',
    presets: [
      { name: 'Crunch Alemão', values: { gain: 52, bass: 54, middle: 60, treble: 62, volume: 60 } },
      { name: 'Metalcore Riff', values: { gain: 74, bass: 56, middle: 54, treble: 66, volume: 58 } },
      { name: 'Prog Lead', values: { gain: 82, bass: 52, middle: 66, treble: 62, volume: 62 } },
    ],
  },
  'sol 100 cl': {
    ref: 'Soldano SLO-100 (Normal Clean)',
    character: 'O canal limpo com leve mordida de válvula 5881 do lendário Soldano SLO (Clapton / Knopfler anos 90).',
    presets: [
      { name: 'Knopfler Clean', values: { gain: 28, bass: 54, middle: 54, treble: 60, presence: 54, volume: 68 } },
      { name: 'Journeyman Blues', values: { gain: 52, bass: 52, middle: 60, treble: 58, presence: 56, volume: 62 } },
      { name: 'Clean Brilhante', values: { gain: 24, bass: 48, middle: 48, treble: 66, presence: 60, volume: 68 } },
    ],
  },
  'sol 100 od': {
    ref: 'Soldano SLO-100 (Crunch)',
    character: 'Modo Crunch do SLO-100: ataque explosivo, harmônicos ricos e o rugido clássico de Warren Haynes e Mick Mars.',
    presets: [
      { name: 'Southern Crunch', values: { gain: 52, bass: 54, middle: 62, treble: 58, presence: 54, volume: 60 } },
      { name: '80s Sunset Riff', values: { gain: 70, bass: 56, middle: 60, treble: 64, presence: 60, volume: 58 } },
      { name: 'Haynes Slide', values: { gain: 78, bass: 54, middle: 68, treble: 56, presence: 52, volume: 62 } },
    ],
  },
  'sol 100 ld': {
    ref: 'Soldano SLO-100 (Overdrive Lead)',
    character: 'O pai de todo o high-gain moderno: saturação cremosa em cascata onde cada nota salta da caixa com clareza cirúrgica.',
    presets: [
      { name: 'Riff Articulado', values: { gain: 60, bass: 54, middle: 58, treble: 62, presence: 58, volume: 58 } },
      { name: 'SLO Arena Solo', values: { gain: 76, bass: 52, middle: 66, treble: 60, presence: 58, volume: 62 } },
      { name: 'Liquid Shred', values: { gain: 86, bass: 54, middle: 62, treble: 64, presence: 62, volume: 60 } },
    ],
  },
  'brit 45': {
    ref: 'Marshall JTM45 (KT66)',
    character: 'O primeiro Marshall de 1962 (Clapton Bluesbreakers / Young): graves redondos, médios doces e dinâmica orgânica.',
    presets: [
      { name: 'Wind Cries Clean', values: { gain: 34, bass: 48, middle: 58, treble: 62, presence: 56, volume: 66 } },
      { name: 'Beano Blues 66', values: { gain: 64, bass: 44, middle: 66, treble: 64, presence: 60, volume: 60 } },
      { name: 'Malcolm Rhythm', values: { gain: 52, bass: 46, middle: 62, treble: 62, presence: 58, volume: 62 } },
    ],
  },
  'brit 45+': {
    ref: 'Marshall JTM45 (Hot-Mod)',
    character: 'JTM45 com estágio extra de ganho e graves mais firmes para classic rock encorpado.',
    presets: [
      { name: '70s Classic Crunch', values: { gain: 48, bass: 50, middle: 62, treble: 60, presence: 56, volume: 62 } },
      { name: 'Kossoff Vibrato', values: { gain: 70, bass: 52, middle: 68, treble: 60, presence: 58, volume: 60 } },
      { name: 'Hot Blues Lead', values: { gain: 82, bass: 48, middle: 70, treble: 62, presence: 60, volume: 62 } },
    ],
  },
  'brit 45jp': {
    ref: 'Marshall JTM45 (Canais Jumpeados)',
    character: 'Cabo patch ligando High Treble (Gain 1) e Normal (Gain 2): combine o corte brilhante com o corpo gordo dos anos 60!',
    presets: [
      { name: 'Hendrix Clean/Grit', values: { gain1: 48, gain2: 34, bass: 46, middle: 60, treble: 64, presence: 58, volume: 64 } },
      { name: 'Cream Crossroads', values: { gain1: 74, gain2: 56, bass: 44, middle: 68, treble: 64, presence: 60, volume: 60 } },
      { name: 'Full Stack Grosso', values: { gain1: 78, gain2: 72, bass: 40, middle: 66, treble: 66, presence: 62, volume: 58 } },
    ],
  },
  'brit 50': {
    ref: 'Marshall 1987X Plexi 50W',
    character: '50W EL34 que saturam mais cedo e com mais compressão elástica que o irmão de 100W — puro rock anos 70.',
    presets: [
      { name: 'All Right Now', values: { gain: 48, bass: 52, middle: 64, treble: 60, presence: 56, volume: 62 } },
      { name: 'Thin Lizzy Crunch', values: { gain: 68, bass: 54, middle: 66, treble: 62, presence: 60, volume: 60 } },
      { name: '70s Lead Quente', values: { gain: 82, bass: 50, middle: 70, treble: 64, presence: 60, volume: 62 } },
    ],
  },
  'brit 50+': {
    ref: 'Marshall 1987X Plexi (Jose Mod)',
    character: 'Plexi 50W modificado estilo Califórnia anos 80: mais mordida harmônica e sustentação para hard rock.',
    presets: [
      { name: '80s Hard Rhythm', values: { gain: 56, bass: 54, middle: 62, treble: 62, presence: 58, volume: 60 } },
      { name: 'Sunset Brown', values: { gain: 74, bass: 56, middle: 66, treble: 64, presence: 62, volume: 58 } },
      { name: 'Modded Solo', values: { gain: 86, bass: 52, middle: 70, treble: 62, presence: 60, volume: 62 } },
    ],
  },
  'brit 50jp': {
    ref: 'Marshall 1987X Plexi 50W (Jumped)',
    character: 'Canais I (Gain 1 brilhante) e II (Gain 2 encorpado) somados para esculpir o equilíbrio exato de peso e ataque.',
    presets: [
      { name: 'Angus Back in Black', values: { gain1: 58, gain2: 40, bass: 50, middle: 64, treble: 62, presence: 58, volume: 62 } },
      { name: 'Page Live 73', values: { gain1: 72, gain2: 52, bass: 48, middle: 66, treble: 64, presence: 60, volume: 60 } },
      { name: 'Plexi Rugindo', values: { gain1: 86, gain2: 64, bass: 46, middle: 70, treble: 66, presence: 62, volume: 58 } },
    ],
  },
  'brit slp': {
    ref: 'Marshall 1959SLP Super Lead 100W',
    character: 'O monumento de 100W de Woodstock e Van Halen I: soco descomunal no peito, ataque relâmpago e brilho feroz.',
    presets: [
      { name: 'Hendrix Woodstock', values: { gain: 54, bass: 50, middle: 62, treble: 64, presence: 58, volume: 62 } },
      { name: '1978 Brown Sound', values: { gain: 82, bass: 56, middle: 66, treble: 68, presence: 66, volume: 58 } },
      { name: 'Arena Riff 70s', values: { gain: 68, bass: 54, middle: 64, treble: 62, presence: 60, volume: 60 } },
    ],
  },
  'brit 800': {
    ref: 'Marshall JCM800 2203 (100W)',
    character: 'O rei absoluto do hard rock e heavy metal anos 80 (Slash / Zakk / Slayer): graves secos e médios que rasgam a mix.',
    presets: [
      { name: 'Hard Rock 1984', values: { gain: 56, bass: 56, middle: 64, treble: 60, presence: 56, volume: 60 } },
      { name: 'Appetite Riff', values: { gain: 74, bass: 58, middle: 66, treble: 64, presence: 62, volume: 58 } },
      { name: '800 Arena Solo', values: { gain: 86, bass: 54, middle: 72, treble: 62, presence: 60, volume: 62 } },
    ],
  },
  'brit 900': {
    ref: 'Marshall JCM900 4100 Hi-Gain',
    character: 'Mais ganho e clipagem rápida que o 800: o som dos anos 90 do punk californiano (Green Day / Offspring) ao rock alternativo.',
    presets: [
      { name: '90s Punk Pop', values: { gain: 64, bass: 58, middle: 58, treble: 64, presence: 60, volume: 60 } },
      { name: 'Brit Alt-Rock', values: { gain: 54, bass: 56, middle: 64, treble: 60, presence: 56, volume: 60 } },
      { name: '900 High-Gain Lead', values: { gain: 82, bass: 56, middle: 66, treble: 62, presence: 60, volume: 62 } },
    ],
  },
  'flyman 1': {
    ref: 'Friedman BE-100 (Canal BE)',
    character: 'O Plexi/800 dos sonhos de Dave Friedman: graves firmes, zero aspereza nos agudos e equilíbrio pronto de estúdio.',
    presets: [
      { name: 'Plexi Boutique', values: { gain: 48, bass: 54, middle: 62, treble: 60, presence: 56, volume: 62 } },
      { name: 'LA Hard Rock', values: { gain: 68, bass: 56, middle: 64, treble: 62, presence: 60, volume: 60 } },
      { name: 'Cantrell / Stevens', values: { gain: 78, bass: 58, middle: 66, treble: 60, presence: 58, volume: 60 } },
    ],
  },
  'flyman 2': {
    ref: 'Friedman BE-100 (BE Voice Aberto)',
    character: 'Voicing mais aberto e percussivo do canal BE para riffs modernos que exigem ataque rápido de palheta.',
    presets: [
      { name: 'Crunch Percussivo', values: { gain: 52, bass: 52, middle: 60, treble: 64, presence: 60, volume: 60 } },
      { name: 'Modern Rock Riff', values: { gain: 72, bass: 54, middle: 62, treble: 64, presence: 62, volume: 58 } },
      { name: 'Solo Articulado', values: { gain: 82, bass: 52, middle: 68, treble: 62, presence: 60, volume: 62 } },
    ],
  },
  'flyman+ 1': {
    ref: 'Friedman BE-100 (Canal HBE)',
    character: 'Hairy Brown Eye: mais uma tríodo 12AX7 em cascata para saturação monumental mantendo definição de acordes.',
    presets: [
      { name: 'Heavy Rhythm', values: { gain: 64, bass: 56, middle: 60, treble: 62, presence: 60, volume: 58 } },
      { name: 'HBE Shred Solo', values: { gain: 80, bass: 54, middle: 68, treble: 60, presence: 58, volume: 62 } },
      { name: 'Drop-D Moderno', values: { gain: 74, bass: 52, middle: 56, treble: 66, presence: 64, volume: 58 } },
    ],
  },
  'flyman+ 2': {
    ref: 'Friedman BE-100 (HBE Voice Tight)',
    character: 'Versão mais seca nos subgraves e agressiva nos médios-agudos do HBE para afinações baixas e metal.',
    presets: [
      { name: 'Tight Chug', values: { gain: 68, bass: 50, middle: 58, treble: 66, presence: 64, volume: 58 } },
      { name: 'Prog Metal Riff', values: { gain: 76, bass: 52, middle: 62, treble: 64, presence: 62, volume: 58 } },
      { name: 'Searing Lead', values: { gain: 86, bass: 52, middle: 68, treble: 62, presence: 62, volume: 62 } },
    ],
  },
  'calif iic+ 1': {
    ref: 'Mesa/Boogie Mark IIC+ (Crunch)',
    character: 'O Santo Graal de 1984 (Metallica / Petrucci): EQ pré-ganho ultra seco onde Bass baixo mantém os graves rápidos como tiro.',
    presets: [
      { name: 'Tight 80s Rhythm', values: { gain: 58, bass: 32, middle: 48, treble: 68, presence: 58, volume: 60 } },
      { name: 'Fusion Articulado', values: { gain: 68, bass: 38, middle: 62, treble: 64, presence: 54, volume: 60 } },
      { name: 'Crunch Californiano', values: { gain: 48, bass: 42, middle: 54, treble: 64, presence: 56, volume: 62 } },
    ],
  },
  'calif iic+ 2': {
    ref: 'Mesa/Boogie Mark IIC+ (Lead Pull)',
    character: 'Modo Lead clássico do IIC+: ataque cirúrgico nos riffs rápidos e sustain líquido de violoncelo nos solos.',
    presets: [
      { name: 'Master of Puppets', values: { gain: 74, bass: 28, middle: 38, treble: 72, presence: 62, volume: 58 } },
      { name: 'Images & Words', values: { gain: 78, bass: 34, middle: 58, treble: 68, presence: 58, volume: 62 } },
      { name: 'Santana Boogie', values: { gain: 72, bass: 44, middle: 70, treble: 58, presence: 48, volume: 62 } },
    ],
  },
  'calif iic+ 3': {
    ref: 'Mesa/Boogie Mark IIC+ (EQ V-Scoop)',
    character: 'IIC+ já esculpido com peso extra para paredes de thrash e metal progressivo de 7 cordas.',
    presets: [
      { name: 'Justice Dry Thrash', values: { gain: 78, bass: 34, middle: 34, treble: 72, presence: 64, volume: 58 } },
      { name: 'Prog 7-Cordas', values: { gain: 74, bass: 30, middle: 52, treble: 68, presence: 62, volume: 58 } },
      { name: 'Liquid Soloist', values: { gain: 84, bass: 38, middle: 66, treble: 64, presence: 58, volume: 62 } },
    ],
  },
  'calif iv ld 1': {
    ref: 'Mesa/Boogie Mark IV (Lead Mid-Gain)',
    character: 'Canal Lead do Mark IV em modo harmônico suave (Lamb of God / Chevelle / Fusion): redondo, denso e ultra definido.',
    presets: [
      { name: '90s Prog Rhythm', values: { gain: 64, bass: 36, middle: 54, treble: 66, presence: 58, volume: 58 } },
      { name: 'Fusion Cremoso', values: { gain: 74, bass: 40, middle: 66, treble: 60, presence: 52, volume: 62 } },
      { name: 'Groove Metal', values: { gain: 76, bass: 34, middle: 46, treble: 70, presence: 62, volume: 58 } },
    ],
  },
  'calif iv ld 2': {
    ref: 'Mesa/Boogie Mark IV (Lead Harmonics)',
    character: 'Ataque mais agressivo nos médios-agudos para riffs sincopados rápidos estilo Lamb of God e Petrucci.',
    presets: [
      { name: 'Sacrament Riff', values: { gain: 76, bass: 32, middle: 50, treble: 70, presence: 62, volume: 58 } },
      { name: 'Tech Thrash', values: { gain: 80, bass: 30, middle: 42, treble: 72, presence: 66, volume: 56 } },
      { name: 'Mark IV Solo', values: { gain: 84, bass: 38, middle: 66, treble: 66, presence: 58, volume: 62 } },
    ],
  },
  'calif iv ld 3': {
    ref: 'Mesa/Boogie Mark IV (Extreme Lead)',
    character: 'Saturação máxima do Mark IV com presença aberta e sustain infinito.',
    presets: [
      { name: 'Modern Heavy Wall', values: { gain: 80, bass: 36, middle: 44, treble: 70, presence: 64, volume: 56 } },
      { name: 'Shred Virtuoso', values: { gain: 86, bass: 38, middle: 68, treble: 64, presence: 60, volume: 62 } },
      { name: 'Drop-C Punch', values: { gain: 74, bass: 30, middle: 52, treble: 68, presence: 64, volume: 58 } },
    ],
  },
  'calif dual v': {
    ref: 'Mesa/Boogie Dual Rectifier (Orange Vintage)',
    character: 'Modo Vintage High-Gain do Rectifier: mais quente, elástico e focado nos médios — perfeito para solos gordos e rock 2000s.',
    presets: [
      { name: 'Foo / Post-Grunge', values: { gain: 58, bass: 54, middle: 60, treble: 62, presence: 56, volume: 60 } },
      { name: 'Recto Fat Lead', values: { gain: 78, bass: 52, middle: 68, treble: 60, presence: 54, volume: 62 } },
      { name: 'Punk Californiano', values: { gain: 68, bass: 56, middle: 56, treble: 64, presence: 60, volume: 58 } },
    ],
  },
  'calif dual m': {
    ref: 'Mesa/Boogie Dual Rectifier (Red Modern)',
    character: 'A parede sonora dos anos 90/2000 (Linkin Park / Rammstein / Creed): subgraves sísmicos e agudos ferozes.',
    presets: [
      { name: 'Parede 2000s', values: { gain: 72, bass: 58, middle: 44, treble: 66, presence: 62, volume: 56 } },
      { name: 'Industrial Chug', values: { gain: 78, bass: 54, middle: 48, treble: 68, presence: 66, volume: 56 } },
      { name: 'Tight Modern Riff', values: { gain: 66, bass: 46, middle: 56, treble: 66, presence: 62, volume: 58 } },
    ],
  },
  'tanger r100': {
    ref: 'Orange Rockerverb 100 MkIII',
    character: 'Rugido britânico espesso e encorpado nos médios-graves (Mastodon / Slipknot / Stoner Rock): pesado sem soar estéril.',
    presets: [
      { name: 'Brit Alt Crunch', values: { gain: 54, bass: 56, middle: 62, treble: 60, volume: 60 } },
      { name: 'Mastodon Sludge', values: { gain: 76, bass: 62, middle: 64, treble: 58, volume: 58 } },
      { name: 'Rockerverb Lead', values: { gain: 84, bass: 56, middle: 68, treble: 62, volume: 62 } },
    ],
  },
  'halen 51': {
    ref: 'Peavey 5150 Block Letter / EVH',
    character: 'O padrão mundial do metal moderno e hard rock (EVH / In Flames / Machine Head): ganho brutal e ataque percussivo.',
    presets: [
      { name: '90s Balance EVH', values: { gain: 58, bass: 58, middle: 54, treble: 60, presence: 60, volume: 60 } },
      { name: 'Gothenburg Metal', values: { gain: 72, bass: 56, middle: 48, treble: 66, presence: 66, volume: 56 } },
      { name: '5150 Searing Lead', values: { gain: 80, bass: 54, middle: 64, treble: 62, presence: 62, volume: 62 } },
    ],
  },
  'eng 120': {
    ref: 'ENGL Savage 120',
    character: 'Engenharia alemã cirúrgica: palm-mutes ultra rápidos que soam já mixados sem precisar de boost na frente.',
    presets: [
      { name: 'Power Metal Riff', values: { gain: 66, bass: 54, middle: 56, treble: 64, presence: 62, volume: 58 } },
      { name: 'Cirúrgico 7-Str', values: { gain: 74, bass: 48, middle: 58, treble: 66, presence: 64, volume: 58 } },
      { name: 'Savage Lead', values: { gain: 82, bass: 52, middle: 66, treble: 62, presence: 60, volume: 62 } },
    ],
  },
  'eng 120+': {
    ref: 'ENGL Savage 120 (Contour Boost)',
    character: 'Savage 120 com injeção extra de ganho e agressividade nos médios-altos para metal extremo.',
    presets: [
      { name: 'Thrash Moderno', values: { gain: 72, bass: 52, middle: 52, treble: 66, presence: 64, volume: 56 } },
      { name: 'Djent Alemão', values: { gain: 76, bass: 46, middle: 60, treble: 68, presence: 66, volume: 56 } },
      { name: 'Shred Extremo', values: { gain: 86, bass: 52, middle: 66, treble: 64, presence: 62, volume: 60 } },
    ],
  },
  'dizzy vh': {
    ref: 'Diezel VH4 (Canal 3 Mega)',
    character: 'O lendário Canal 3 de Adam Jones (Tool) e James Hetfield: punch seco gigantesco nos graves-médios e autoridade única.',
    presets: [
      { name: 'Lateralus Prog', values: { gain: 66, bass: 58, middle: 64, treble: 62, presence: 58, volume: 58 } },
      { name: 'Stadium Heavy', values: { gain: 74, bass: 60, middle: 56, treble: 64, presence: 62, volume: 58 } },
      { name: 'VH4 Articulado', values: { gain: 58, bass: 54, middle: 62, treble: 62, presence: 58, volume: 60 } },
    ],
  },
  'dizzy vh s': {
    ref: 'Diezel VH4 (Canal 3 Tight/Silver)',
    character: 'Voicing mais enxuto nos subgraves do VH4 Canal 3 para afinações Drop-B / 7 e 8 cordas.',
    presets: [
      { name: 'Drop-Tune Seco', values: { gain: 68, bass: 48, middle: 60, treble: 66, presence: 64, volume: 58 } },
      { name: 'Syncopated Riff', values: { gain: 76, bass: 50, middle: 56, treble: 66, presence: 64, volume: 56 } },
      { name: 'Lead Hi-Fi', values: { gain: 82, bass: 52, middle: 66, treble: 62, presence: 60, volume: 62 } },
    ],
  },
  'dizzy vh+': {
    ref: 'Diezel VH4 (Canal 4 Ultra Lead)',
    character: 'Canal 4 do VH4: compressão maciça e sustain infinito para solos épicos e leads melódicos.',
    presets: [
      { name: 'Lead Infinito', values: { gain: 78, bass: 54, middle: 66, treble: 62, presence: 58, volume: 62 } },
      { name: 'Wall of Doom', values: { gain: 82, bass: 62, middle: 58, treble: 60, presence: 56, volume: 56 } },
      { name: 'Modern Soloist', values: { gain: 86, bass: 52, middle: 68, treble: 64, presence: 62, volume: 62 } },
    ],
  },
  'dizzy vh+ s': {
    ref: 'Diezel VH4 (Canal 4 Tight)',
    character: 'Máxima saturação do Canal 4 combinada a ataque imediato sem sobra de graves.',
    presets: [
      { name: 'Tech Metal Riff', values: { gain: 76, bass: 46, middle: 58, treble: 66, presence: 64, volume: 56 } },
      { name: 'Brutal Chug', values: { gain: 82, bass: 48, middle: 52, treble: 68, presence: 66, volume: 56 } },
      { name: 'Laser Shred', values: { gain: 86, bass: 50, middle: 66, treble: 64, presence: 62, volume: 62 } },
    ],
  },
  'a bassvt': {
    ref: 'Ampeg SVT Classic 300W (Baixo)',
    character: 'O rei absoluto dos palcos de baixo com chave seletora Midrange real de 5 frequências (220Hz a 3kHz)!',
    presets: [
      { name: 'Finger Groove', values: { gain: 38, bass: 62, middle: 58, midrange: 1, treble: 48, volume: 68 } },
      { name: 'Rock Palheta', values: { gain: 68, bass: 58, middle: 66, midrange: 2, treble: 62, volume: 62 } },
      { name: 'Slap Estalado', values: { gain: 42, bass: 66, middle: 36, midrange: 2, treble: 72, volume: 66 } },
    ],
  },
  'voks bass': {
    ref: 'Vox AC100 / T.60 Foundation Bass',
    character: 'Timbre britânico anos 60 (Paul McCartney): graves redondos, quentes e melódicos perfeitos com cordas flatwound.',
    presets: [
      { name: 'Abbey Road 69', values: { bass: 66, treble: 42, volume: 70 } },
      { name: 'Indie Bass', values: { bass: 56, treble: 62, volume: 68 } },
      { name: 'Sub Redondo', values: { bass: 74, treble: 32, volume: 70 } },
    ],
  },
  'calif bass': {
    ref: 'Mesa/Boogie Bass 400+',
    character: '12 válvulas 6L6 de potência (Geddy Lee / Justin Chancellor): punch articulado com rosnado harmônico de alta definição.',
    presets: [
      { name: 'Prog Articulado', values: { gain: 54, bass: 58, middle: 62, treble: 64, volume: 64 } },
      { name: 'Clean Punchy', values: { gain: 34, bass: 62, middle: 52, treble: 58, volume: 68 } },
      { name: 'Modern Growl', values: { gain: 74, bass: 60, middle: 66, treble: 66, volume: 60 } },
    ],
  },
  'a bassft': {
    ref: 'Ampeg B-15N Portaflex Flip-Top',
    character: 'O som eterno de James Jamerson na Motown: graves amanteigados de estúdio que abraçam o bumbo da bateria.',
    presets: [
      { name: 'Motown Jamerson', values: { bass: 68, treble: 38, volume: 70 } },
      { name: 'Soul & R&B', values: { bass: 62, treble: 50, volume: 68 } },
      { name: 'Vintage Quente', values: { bass: 72, treble: 44, volume: 70 } },
    ],
  },
  'f-2bass': {
    ref: 'Fender Bassman 100 / Studio Bass',
    character: 'Contrabaixo americano limpo e rápido com chave Bright dedicada para destacar ataque de dedos, slap ou palheta.',
    presets: [
      { name: 'Fender Jazz Clean', values: { bass: 60, middle: 54, treble: 58, bright: 1, volume: 68 } },
      { name: 'Precision Quente', values: { bass: 64, middle: 62, treble: 44, bright: 0, volume: 68 } },
      { name: 'Funk Slap Snap', values: { bass: 66, middle: 38, treble: 70, bright: 1, volume: 66 } },
    ],
  },
  'ac preamp': {
    ref: 'LR Baggs Venue DI / Acoustic Preamp',
    character: 'Pré-amplificador de estúdio para violão com filtro semiparamétrico (EQ Freq, Q e Gain) para eliminar ressonâncias de palco.',
    presets: [
      { name: 'Violão Natural', values: { volume: 68, tone: 56, balance: 50, eqfreq: 45, eqq: 40, eqgain: 52 } },
      { name: 'Corte de Sobra', values: { volume: 68, tone: 60, balance: 54, eqfreq: 28, eqq: 72, eqgain: 34 } },
      { name: 'Dedilhado Brilho', values: { volume: 70, tone: 68, balance: 58, eqfreq: 72, eqq: 45, eqgain: 62 } },
    ],
  },
  'ac preamp 2': {
    ref: 'Avalon U5 / Pré-Amp Acústico Valvulado',
    character: 'Pré-amp acústico aveludado que doma a dureza de captadores piezo entregando madeira quente e brilho sedoso.',
    presets: [
      { name: 'Domar Piezo', values: { volume: 68, tone: 46, balance: 48, eqfreq: 62, eqq: 55, eqgain: 38 } },
      { name: 'Strumming Mix', values: { volume: 68, tone: 62, balance: 56, eqfreq: 35, eqq: 50, eqgain: 42 } },
      { name: 'Solo Fingerpicking', values: { volume: 72, tone: 58, balance: 52, eqfreq: 52, eqq: 42, eqgain: 60 } },
    ],
  },

  // ======================== MENU 7: EQUALIZERS ========================
  'guitar eq 1': {
    ref: 'Boss GE-7 Graphic Equalizer (Guitarra)',
    character: 'Bandas clássicas (125Hz, 400Hz, 800Hz, 1.6kHz, 4kHz) perfeitas para salto de solo em 800Hz/1.6kHz ou limpeza de lama.',
    presets: [
      { name: 'Salto de Solo', values: { '125hz': -4, '400hz': 4, '800hz': 14, '1.6khz': 10, '4khz': 4, volume: 58 } },
      { name: 'Limpar Graves', values: { '125hz': -12, '400hz': -4, '800hz': 4, '1.6khz': 6, '4khz': 5, volume: 52 } },
      { name: 'Encorpar Single', values: { '125hz': 10, '400hz': 8, '800hz': 4, '1.6khz': -2, '4khz': -6, volume: 54 } },
    ],
  },
  'guitar eq 2': {
    ref: 'MXR Studio 5-Band Guitar EQ',
    character: 'Centros abertos (100Hz, 500Hz, 1kHz, 3kHz, 6kHz) ideais pós-amp/cab para polimento final de ar e presença.',
    presets: [
      { name: 'Polimento Estúdio', values: { '100hz': -6, '500hz': -3, '1khz': 3, '3khz': 8, '6khz': 10, volume: 52 } },
      { name: 'Médios Vocais', values: { '100hz': -4, '500hz': 8, '1khz': 12, '3khz': 4, '6khz': -4, volume: 56 } },
      { name: 'Amaciar Fizz', values: { '100hz': 4, '500hz': 4, '1khz': 2, '3khz': -6, '6khz': -14, volume: 52 } },
    ],
  },
  'bass eq 1': {
    ref: 'Boss GEB-7 Bass Equalizer',
    character: 'Espectro completo de contrabaixo (33Hz subgrave até 8kHz ar de cordas novas).',
    presets: [
      { name: 'Sub + Definição', values: { '33hz': 8, '150hz': 6, '600hz': -4, '2khz': 8, '8khz': 4, volume: 54 } },
      { name: 'Slap Moderno', values: { '33hz': 10, '150hz': 4, '600hz': -14, '2khz': 10, '8khz': 12, volume: 54 } },
      { name: 'P-Bass Vintage', values: { '33hz': 4, '150hz': 10, '600hz': 8, '2khz': -4, '8khz': -10, volume: 54 } },
    ],
  },
  'bass eq 2': {
    ref: 'Aguilar / Studio Bass Graphic EQ',
    character: 'Bandas focadas no punch de mixagem do baixo (50Hz, 120Hz, 400Hz, 800Hz e 4.5kHz).',
    presets: [
      { name: 'Punch no Bumbo', values: { '50hz': 6, '120hz': 10, '400hz': -6, '800hz': 6, '4.5khz': 4, volume: 54 } },
      { name: 'Rosnado 800Hz', values: { '50hz': 4, '120hz': 4, '400hz': 6, '800hz': 14, '4.5khz': 8, volume: 54 } },
      { name: 'Dub Subgrave', values: { '50hz': 16, '120hz': 10, '400hz': -6, '800hz': -12, '4.5khz': -18, volume: 56 } },
    ],
  },
  'calif eq': {
    ref: 'Mesa/Boogie Mark 5-Band Graphic EQ',
    character: 'As 5 frequências exatas dos amplificadores Mesa Mark (80Hz, 240Hz, 750Hz, 2.2kHz, 6.6kHz) — coloque pós-amp!',
    presets: [
      { name: 'Clássico V Mesa', values: { '80hz': 18, '240hz': 6, '750hz': -18, '2.2khz': 8, '6.6khz': 14 } },
      { name: 'Petrucci Lead', values: { '80hz': 12, '240hz': 4, '750hz': -6, '2.2khz': 10, '6.6khz': 8 } },
      { name: 'Mid-Forward Rock', values: { '80hz': 6, '240hz': 2, '750hz': 8, '2.2khz': 10, '6.6khz': 4 } },
    ],
  },

  // ======================== MENU 8: MODULATION ========================
  'e-chorus': {
    ref: 'EHX Small Clone / Boss CE-2 Ensemble',
    character: 'Chorus BBD analógico líquido e profundo (Nirvana / The Police / 80s Clean): aquece arpejos instantaneamente.',
    presets: [
      { name: 'Arpejo 80s Lush', values: { depth: 56, rateHz: 0.8, volume: 68 } },
      { name: 'Come As You Are', values: { depth: 78, rateHz: 1.9, volume: 70 } },
      { name: 'Brilho Discreto', values: { depth: 36, rateHz: 0.5, volume: 66 } },
    ],
  },
  'd-chorus': {
    ref: 'Boss DC-2 Dimension C',
    character: 'O lendário chorus espacial de 4 botões: abre o campo estéreo sem o balanço de afinação de um LFO comum!',
    presets: [
      { name: 'Modo 1 (Sutil 3D)', values: { mode: 0 } },
      { name: 'Modo 2 (Clean 80s)', values: { mode: 1 } },
      { name: 'Modo 4 (Ultra Wide)', values: { mode: 3 } },
    ],
  },
  'b-chorus': {
    ref: 'Boss CEB-3 Bass Chorus',
    character: 'Chorus com filtro crossover interno: preserva o peso sólido das notas graves enquanto ilumina os harmônicos e fretless.',
    presets: [
      { name: 'Fretless Jaco', values: { depth: 62, rateHz: 0.9, volume: 70 } },
      { name: 'Duff 80s Bass', values: { depth: 54, rateHz: 1.5, volume: 70 } },
      { name: 'Abertura Suave', values: { depth: 38, rateHz: 0.6, volume: 68 } },
    ],
  },
  'm-chorus': {
    ref: 'DyTronics CS-5 Tri-Stereo Chorus',
    character: 'O rack secreto dos estúdios de Los Angeles nos anos 80 (Landau / Lukather): 3 linhas BBD independentes (L, Center, R)!',
    presets: [
      { name: 'LA Studio Clean', values: { mix: 48, rateHz: 0.6, filter: 58, depthl: 68, depthc: 52, depthr: 72 } },
      { name: 'Lukather Lush', values: { mix: 62, rateHz: 0.85, filter: 64, depthl: 82, depthc: 68, depthr: 86 } },
      { name: 'Seda Cristalina', values: { mix: 38, rateHz: 0.45, filter: 72, depthl: 48, depthc: 36, depthr: 52 } },
    ],
  },
  'flanger': {
    ref: 'MXR M117 Flanger',
    character: 'Do brilho metálico estilo The Police até a turbina de avião clássica de Barracuda e Unchained.',
    presets: [
      { name: 'Walking On Moon', values: { depth: 46, rateHz: 0.35, predelay: 38, feedback: 32 } },
      { name: 'Unchained Jet', values: { depth: 76, rateHz: 0.25, predelay: 22, feedback: 78 } },
      { name: 'Metálico Rápido', values: { depth: 62, rateHz: 1.6, predelay: 30, feedback: 64 } },
    ],
  },
  'flanger n': {
    ref: 'A/DA & Thru-Zero Negative Flanger',
    character: 'Realimentação de fase invertida que produz uma varredura oca, tubular e vocal.',
    presets: [
      { name: 'Tubo Psicodélico', values: { depth: 68, rateHz: 0.3, predelay: 28, feedback: 72 } },
      { name: 'Chorus Oco', values: { depth: 44, rateHz: 0.55, predelay: 45, feedback: 42 } },
      { name: 'Sweep Vocal', values: { depth: 82, rateHz: 0.9, predelay: 20, feedback: 84 } },
    ],
  },
  'trem jet': {
    ref: 'Flanger + Tremolo Rítmico Duplo',
    character: 'Combina varredura de jato (Flg) com pulsação rítmica de volume (Trm) para introduções cinematográficas.',
    presets: [
      { name: 'Boulevard Pulse', values: { flgdepth: 45, flgrate: 0.3, feedback: 40, trmdepth: 74, trmrate: 4.2 } },
      { name: 'Jet + Pulso Suave', values: { flgdepth: 72, flgrate: 0.25, feedback: 70, trmdepth: 42, trmrate: 2.8 } },
      { name: 'Helicóptero Sci-Fi', values: { flgdepth: 80, flgrate: 0.8, feedback: 78, trmdepth: 88, trmrate: 6.5 } },
    ],
  },
  'bass jet': {
    ref: 'Boss BF-2B / Justin Bass Flanger',
    character: 'Flanger calibrado para graves (Tool / The Cure): faz os harmônicos metálicos do baixo flutuarem na mix.',
    presets: [
      { name: '46 & 2 Groove', values: { depth: 62, rateHz: 0.35, predelay: 34, feedback: 64 } },
      { name: 'Post-Punk Cure', values: { depth: 54, rateHz: 0.65, predelay: 42, feedback: 46 } },
      { name: 'Jet Profundo', values: { depth: 80, rateHz: 0.25, predelay: 24, feedback: 78 } },
    ],
  },
  'vibrato': {
    ref: 'Boss VB-2 Vibrato Analógico',
    character: 'Modulação pura de pitch (Mac DeMarco / Graham Coxon / Indie): dá vida orgânica de vinil a qualquer acorde limpo.',
    presets: [
      { name: 'Vinil Nostálgico', values: { depth: 28, rateHz: 1.6, volume: 68 } },
      { name: 'Indie Dream Pop', values: { depth: 48, rateHz: 3.4, volume: 68 } },
      { name: 'Vibrato Expressivo', values: { depth: 68, rateHz: 5.2, volume: 70 } },
    ],
  },
  'bbd roto': {
    ref: 'Leslie 147 / Boss RT-20 Rotary BBD',
    character: 'Efeito Doppler quente de caixa giratória: devagar soa tridimensional como igreja; rápido entrega soul e blues.',
    presets: [
      { name: 'Chorale Lento', values: { depth: 58, rateHz: 0.85 } },
      { name: 'SRV Cold Shot', values: { depth: 72, rateHz: 3.8 } },
      { name: 'Leslie Rápido', values: { depth: 82, rateHz: 6.4 } },
    ],
  },
  'ce-roto': {
    ref: 'Boss CE-1 Vibrato / Arion SCH-1',
    character: 'O lendário modo rápido do CE-1 usado por Michael Landau e Scott Henderson para simular caixa Leslie orgânica.',
    presets: [
      { name: 'Blues-Fusion Swirl', values: { depth: 64, rateHz: 4.4, volume: 70 } },
      { name: 'Chorale Aveludado', values: { depth: 52, rateHz: 1.1, volume: 68 } },
      { name: 'Órgão Giratório', values: { depth: 78, rateHz: 6.2, volume: 70 } },
    ],
  },
  'phaser': {
    ref: 'MXR M101 Phase 90',
    character: 'O clássico laranja de 1 único knob: de varreduras lentas em arpejos limpos ao turbo nos solos de Eddie Van Halen!',
    presets: [
      { name: 'EVH Atomic Solo', values: { rateHz: 0.85 } },
      { name: 'Shine On Slow', values: { rateHz: 0.35 } },
      { name: 'Funk Groove 70s', values: { rateHz: 2.1 } },
    ],
  },
  'bbd phaser': {
    ref: 'Ibanez PT9 / MXR Phase 100 Analógico',
    character: 'Phaser analógico aveludado com ajuste dedicado de profundidade (Depth) e velocidade (Rate).',
    presets: [
      { name: 'Sutil Aveludado', values: { depth: 46, rateHz: 0.55 } },
      { name: 'Classic Rock 70s', values: { depth: 72, rateHz: 1.1 } },
      { name: ' Líquido Rápido', values: { depth: 82, rateHz: 2.8 } },
    ],
  },
  'phaser st': {
    ref: 'Electro-Harmonix Small Stone',
    character: 'Phaser OTA líquido (Jean-Michel Jarre / Tame Impala / Radiohead) com a famosa chave Color de ressonância profunda!',
    presets: [
      { name: 'Small Stone Suave', values: { color: 0, rateHz: 0.5 } },
      { name: 'Tame Impala Color', values: { color: 1, rateHz: 0.75 } },
      { name: 'Psicodélico Vivo', values: { color: 1, rateHz: 1.9 } },
    ],
  },
  'pan phaser': {
    ref: 'Ibanez FP-777 Flying Pan (Phaser + Pan)',
    character: 'Combina phaser analógico com autopan estéreo independente para fazer a guitarra passear entre as caixas L e R.',
    presets: [
      { name: 'Viagem Estéreo', values: { phsdepth: 64, phsrate: 0.5, pandepth: 75, panrate: 1.2 } },
      { name: 'Pulso Sincronizado', values: { phsdepth: 72, phsrate: 1.4, pandepth: 85, panrate: 1.4 } },
      { name: 'Brisa Espacial', values: { phsdepth: 52, phsrate: 0.3, pandepth: 55, panrate: 0.6 } },
    ],
  },
  'vibe': {
    ref: 'Shin-Ei Uni-Vibe Compact',
    character: 'Pulso assimétrico hipnótico de fotocélulas: o batimento cardíaco de Breathe e Machine Gun.',
    presets: [
      { name: 'Breathe Gilmour', values: { depth: 68, rateHz: 1.1 } },
      { name: 'Machine Gun Jimi', values: { depth: 82, rateHz: 2.6 } },
      { name: 'Robin Trower', values: { depth: 78, rateHz: 1.7 } },
    ],
  },
  'u-vibe': {
    ref: 'Shin-Ei / Dunlop Uni-Vibe Completo',
    character: 'Emulação completa de 4 fotocélulas com chave autêntica Chorus (fase úmida+seca) / Vibrato (pitch puro) e Volume.',
    presets: [
      { name: 'Chorus Hendrix', values: { mode: 0, depth: 78, rateHz: 2.2, volume: 70 } },
      { name: 'Gilmour Slow Vibe', values: { mode: 0, depth: 66, rateHz: 1.0, volume: 68 } },
      { name: 'Uni-Vibrato Vintage', values: { mode: 1, depth: 72, rateHz: 3.8, volume: 70 } },
    ],
  },
  'tremolo': {
    ref: 'Fender Blackface Optical Tremolo',
    character: 'Tremolo óptico clássico de combos americanos anos 60: pulsação firme e musical.',
    presets: [
      { name: 'Balada Vintage', values: { depth: 46, rateHz: 2.8 } },
      { name: 'Bang Bang Surf', values: { depth: 72, rateHz: 4.8 } },
      { name: 'How Soon Is Now', values: { depth: 90, rateHz: 6.6 } },
    ],
  },
  'sine trem': {
    ref: 'Tremolo Senoidal de Estúdio',
    character: 'Onda senoidal perfeitamente redonda sem cliques — ideal para dedilhados limpos e trilhas.',
    presets: [
      { name: 'Ondulação Doce', values: { depth: 44, rateHz: 2.4, volume: 68 } },
      { name: 'Blues Noturno', values: { depth: 64, rateHz: 3.8, volume: 70 } },
      { name: 'Pulso Profundo', values: { depth: 82, rateHz: 5.4, volume: 72 } },
    ],
  },
  'triangle trem': {
    ref: 'Vox Repeat Percussion / Triangle Trem',
    character: 'Onda triangular simétrica com picos bem marcados que mantém o tempo rítmico preciso na música.',
    presets: [
      { name: 'Groove Marcado', values: { depth: 58, rateHz: 3.4, volume: 68 } },
      { name: 'Indie Rítmico', values: { depth: 74, rateHz: 5.2, volume: 70 } },
      { name: 'Corte Rápido', values: { depth: 88, rateHz: 7.4, volume: 72 } },
    ],
  },
  'bias trem': {
    ref: 'Fender Princeton Bias Tremolo',
    character: 'Modula diretamente o bias das válvulas de saída: o parâmetro Bias ajusta a assimetria quente da pulsação!',
    presets: [
      { name: 'Princeton 64', values: { depth: 56, rateHz: 3.2, bias: 58, volume: 68 } },
      { name: 'Swamp Blues', values: { depth: 74, rateHz: 4.4, bias: 72, volume: 70 } },
      { name: 'Pulsar Suave', values: { depth: 42, rateHz: 2.2, bias: 45, volume: 68 } },
    ],
  },
  'detune': {
    ref: 'Eventide H910 / H3000 MicroPitch',
    character: 'Micro-desafinação fixa em cents (-50..+50): engorda solos e bases limpas nos anos 80/90 sem oscilar.',
    presets: [
      { name: 'EVH 1984 Wide', values: { detune: 9, wet: 48, dry: 90 } },
      { name: '80s Clean Lush', values: { detune: 14, wet: 58, dry: 85 } },
      { name: 'Dobra Espessa', values: { detune: -18, wet: 62, dry: 85 } },
    ],
  },
  'lofi bit': {
    ref: 'Meris Ottobit Jr. / Bitcrusher Lo-Fi',
    character: 'Degradador digital criativo com sample-rate (Krush), resolução de bits (Bit) e filtros de rádio antigo.',
    presets: [
      { name: 'Rádio AM Antigo', values: { mix: 68, krush: 22, bit: 18, hicut: 62, locut: 55 } },
      { name: 'Arcade 8-Bit', values: { mix: 76, krush: 58, bit: 64, hicut: 35, locut: 25 } },
      { name: 'Industrial Fuzz', values: { mix: 88, krush: 82, bit: 84, hicut: 28, locut: 20 } },
    ],
  },

  // ======================== MENU 9: DELAY ========================
  'warm': {
    ref: 'Boss DM-2 Delay Analógico',
    character: 'Repetições escuras e aveludadas que colam o solo na mix sem jamais brigar com a nota que você está tocando.',
    presets: [
      { name: 'Slapback Quente', values: { timeMs: 125, feedback: 18, mix: 30 } },
      { name: 'Solo Colado', values: { timeMs: 365, feedback: 36, mix: 34 } },
      { name: 'Cama Analógica', values: { timeMs: 520, feedback: 56, mix: 42 } },
    ],
  },
  'pure': {
    ref: 'Boss DD-3 / Delay Digital Puro',
    character: 'Cópia cristalina de estúdio: essencial para colcheias pontuadas rítmicas (U2 / Worship) e solos de alta precisão.',
    presets: [
      { name: 'Dotted 8th (375ms)', values: { timeMs: 375, feedback: 42, mix: 38 } },
      { name: 'Lead Eric Johnson', values: { timeMs: 440, feedback: 34, mix: 30 } },
      { name: 'Ambient Cristal', values: { timeMs: 640, feedback: 58, mix: 44 } },
    ],
  },
  'mag': {
    ref: 'Roland RE-201 Space Echo (Fita)',
    character: 'Fita magnética clássica: cada repetição perde agudos progressivamente ganhando compressão quente e orgânica.',
    presets: [
      { name: 'Rockabilly Tape', values: { timeMs: 115, feedback: 16, mix: 32 } },
      { name: 'Gilmour Echo', values: { timeMs: 440, feedback: 44, mix: 36 } },
      { name: 'Dub Espacial', values: { timeMs: 560, feedback: 66, mix: 46 } },
    ],
  },
  'tube': {
    ref: 'Maestro Echoplex EP-2 Valvulado',
    character: 'Eco de fita movido a válvulas 12AX7: caudas ricas em harmônicos pares com calor vintage anos 60/70.',
    presets: [
      { name: 'Page Slap Echo', values: { timeMs: 135, feedback: 20, mix: 30 } },
      { name: '70s Arena Lead', values: { timeMs: 390, feedback: 40, mix: 35 } },
      { name: 'Swell Valvulado', values: { timeMs: 580, feedback: 60, mix: 44 } },
    ],
  },
  'bbd': {
    ref: 'EHX Stereo Memory Man BBD',
    character: 'Delay BBD estéreo com subdivisão direita (Time R%), abertura Spread e Feedback bipolar (+ normal / - fase oca)!',
    presets: [
      { name: 'Estéreo Dourado', values: { timeMs: 380, feedback: 42, 'timer%': 75, spread: 80, mix: 36, level: 80 } },
      { name: 'Largo Analógico', values: { timeMs: 460, feedback: 52, 'timer%': 66, spread: 100, mix: 42, level: 80 } },
      { name: 'Fase Invertida', values: { timeMs: 340, feedback: -48, 'timer%': 50, spread: -85, mix: 38, level: 80 } },
    ],
  },
  'ping pong': {
    ref: 'TC 2290 Ping-Pong Stereo Delay',
    character: 'Rebate cada repetição alternadamente entre L e R — espetacular em fones, gravação ou linha estéreo no PA!',
    presets: [
      { name: 'Solo Panorâmico', values: { timeMs: 410, feedback: 40, mix: 36 } },
      { name: 'Rítmico 375ms', values: { timeMs: 375, feedback: 48, mix: 42 } },
      { name: 'Catedral PingPong', values: { timeMs: 620, feedback: 64, mix: 48 } },
    ],
  },
  'slapback': {
    ref: 'Sun Studio 50s Tape Slapback (20–300ms)',
    character: 'Eco curtíssimo dedicado a dar corpo tridimensional imediato para country, rockabilly, surf e solos secos.',
    presets: [
      { name: 'Memphis 56 (95ms)', values: { timeMs: 95, feedback: 10, mix: 34 } },
      { name: 'Country Chicken', values: { timeMs: 130, feedback: 16, mix: 28 } },
      { name: 'Engordar Solo (65ms)', values: { timeMs: 65, feedback: 8, mix: 36 } },
    ],
  },
  'sweep': {
    ref: 'Line 6 DL4 Sweep Echo',
    character: 'Um filtro ressonante varre lentamente as repetições criando caudas sintetizadas cheias de movimento.',
    presets: [
      { name: 'Varredura Suave', values: { timeMs: 420, feedback: 46, sweepdepth: 52, sweeprate: 28, mix: 38 } },
      { name: 'Ambient Filter', values: { timeMs: 560, feedback: 64, sweepdepth: 76, sweeprate: 22, mix: 48 } },
      { name: 'Groove Rítmico', values: { timeMs: 360, feedback: 48, sweepdepth: 68, sweeprate: 56, mix: 42 } },
    ],
  },
  'ring': {
    ref: 'Delay com Ring Modulator nas Caudas',
    character: 'Seu som direto permanece limpo e afinado, enquanto as repetições ganham sinos metálicos e texturas espaciais!',
    presets: [
      { name: 'Sinos Sutis', values: { dlymix: 36, timeMs: 440, feedback: 44, ringmix: 34, freq: 42, tone: 48 } },
      { name: 'Cristal Metálico', values: { dlymix: 44, timeMs: 520, feedback: 56, ringmix: 58, freq: 64, tone: 62 } },
      { name: 'Órbita Sci-Fi', values: { dlymix: 52, timeMs: 620, feedback: 68, ringmix: 82, freq: 78, tone: 70 } },
    ],
  },
  'multi tape': {
    ref: 'Binson Echorec / Multi-Head Tape (12 Modos)',
    character: '12 combinações de cabeçotes magnéticos para padrões sincopados instantâneos estilo Pink Floyd!',
    presets: [
      { name: 'Time / Floyd (M4)', values: { timeMs: 440, feedback: 46, tone: 56, mode: 4, mix: 40 } },
      { name: 'Galope Triplo (M7)', values: { timeMs: 380, feedback: 42, tone: 60, mode: 7, mix: 42 } },
      { name: 'Nuvem 4-Heads (M11)', values: { timeMs: 560, feedback: 62, tone: 48, mode: 11, mix: 48 } },
    ],
  },
  'sweet': {
    ref: 'Mad Professor Deep Blue / Sweet Delay',
    character: 'Delay musical com filtragem calibrada para soar doce tanto na frente do amp quanto no loop de efeitos.',
    presets: [
      { name: 'Blues Natural', values: { timeMs: 340, feedback: 30, mix: 30 } },
      { name: 'Solo Melódico', values: { timeMs: 430, feedback: 42, mix: 36 } },
      { name: 'Eco Profundo', values: { timeMs: 580, feedback: 58, mix: 44 } },
    ],
  },
  '999 echo': {
    ref: 'Maxon AD-999 Analog Delay',
    character: 'Oito chips BBD em série: graves redondos, calor analógico denso e zero artefato digital.',
    presets: [
      { name: 'Slap Gordo', values: { timeMs: 140, feedback: 20, mix: 32 } },
      { name: 'Lead Cremoso', values: { timeMs: 395, feedback: 40, mix: 35 } },
      { name: 'Auto-Oscilação Quase', values: { timeMs: 520, feedback: 72, mix: 44 } },
    ],
  },
  'rack': {
    ref: 'Korg SDD-3000 / TC 2290 Modulated Rack',
    character: 'O delay de rack dos anos 80 (The Edge / Lukather): repetições cristalinas enriquecidas com modulação Mod e filtro Tone!',
    presets: [
      { name: 'Streets Have No Name', values: { timeMs: 365, feedback: 46, mod: 44, tone: 66, mix: 42 } },
      { name: '80s Ballad Solo', values: { timeMs: 460, feedback: 40, mod: 36, tone: 58, mix: 36 } },
      { name: 'Chorus Echo Lush', values: { timeMs: 580, feedback: 58, mod: 68, tone: 52, mix: 46 } },
    ],
  },
  'lo-fi': {
    ref: 'Strymon Timeline Lo-Fi / Bit Delay',
    character: 'Repetições nostálgicas degradadas por Crush e Bit para trilhas indie, pós-rock e intros atmosféricas.',
    presets: [
      { name: 'Fita Cassete', values: { timeMs: 380, feedback: 42, crush: 24, bit: 20, mix: 38 } },
      { name: 'Rádio Antigo', values: { timeMs: 460, feedback: 52, crush: 54, bit: 48, mix: 44 } },
      { name: 'Glitch Espacial', values: { timeMs: 540, feedback: -62, crush: 76, bit: 72, mix: 50 } },
    ],
  },
  'reverse': {
    ref: 'Danelectro / Boss Reverse Delay',
    character: 'Inverte os envelopes das repetições estilo Castles Made of Sand e shoegaze moderno.',
    presets: [
      { name: 'Hendrix Psicodélico', values: { timeMs: 440, feedback: 36, mix: 44, level: 80 } },
      { name: 'Swell Shoegaze', values: { timeMs: 620, feedback: 58, mix: 54, level: 82 } },
      { name: 'Textura Curta', values: { timeMs: 280, feedback: 28, mix: 38, level: 80 } },
    ],
  },
  'eko d': {
    ref: 'Strymon DIG Dual Digital Delay',
    character: 'Dois delays digitais independentes (A + B): combine semínima + colcheia pontuada ou proporção áurea para paredes rítmicas!',
    presets: [
      { name: 'Dotted 8th + Semínima', values: { mixa: 38, timeMs: 375, feedbacka: 42, mixb: 34, timeBMs: 500, feedbackb: 38 } },
      { name: 'Proporção Áurea', values: { mixa: 40, timeMs: 380, feedbacka: 48, mixb: 36, timeBMs: 615, feedbackb: 46 } },
      { name: 'Cascata Solo', values: { mixa: 34, timeMs: 320, feedbacka: 34, mixb: 28, timeBMs: 640, feedbackb: 42 } },
    ],
  },
  'ice delay': {
    ref: 'Strymon Ice / Eventide Crystals Delay',
    character: 'Fatia e transpõe as repetições em cristais cintilantes de oitava acima com modulação e cortes Low/High Cut.',
    presets: [
      { name: 'Cristal Sutil', values: { timeMs: 420, feedback: 42, modrate: 0.8, moddepth: 40, lowcut: 1, highcut: 1, mix: 34, level: 80 } },
      { name: 'Worship Shimmer', values: { timeMs: 540, feedback: 58, modrate: 1.1, moddepth: 58, lowcut: 2, highcut: 1, mix: 46, level: 82 } },
      { name: 'Aurora Boreal', values: { timeMs: 680, feedback: 70, modrate: 0.6, moddepth: 72, lowcut: 2, highcut: 2, mix: 54, level: 82 } },
    ],
  },

  // ======================== MENU 10: REVERB ========================
  'studio': {
    ref: 'Lexicon PCM Studio Room',
    character: 'Sala tratada de gravação com Pre Delay, amortecimento Low/Hi Damp e Mod: dá ar tridimensional aos gabinetes.',
    presets: [
      { name: 'Cab Air (Sempre On)', values: { mix: 18, predelay: 12, decay: 26, lowdamp: 45, hidamp: 40, mod: 20 } },
      { name: 'Sala Viva LA', values: { mix: 28, predelay: 24, decay: 44, lowdamp: 38, hidamp: 35, mod: 32 } },
      { name: 'Solo Estúdio', values: { mix: 36, predelay: 35, decay: 58, lowdamp: 42, hidamp: 30, mod: 40 } },
    ],
  },
  'club': {
    ref: 'Ambiência de Clube / Palco de Madeira',
    character: 'Reflexões iniciais quentes de casa de jazz/blues: coloca o amplificador num palco real na sua frente.',
    presets: [
      { name: 'Blues Bar Íntimo', values: { mix: 22, predelay: 16, decay: 32, lowdamp: 40, hidamp: 48, mod: 22 } },
      { name: 'Palco Médio', values: { mix: 32, predelay: 28, decay: 48, lowdamp: 44, hidamp: 42, mod: 30 } },
      { name: 'Noite Jazz', values: { mix: 38, predelay: 20, decay: 56, lowdamp: 35, hidamp: 56, mod: 35 } },
    ],
  },
  'room': {
    ref: 'Acústica Natural de Sala Média',
    character: 'Reverb direto e orgânico que preenche pausas secas sem empurrar a guitarra para o fundo da mix.',
    presets: [
      { name: 'Quarto Seco', values: { mix: 20, predelay: 15, decay: 28 } },
      { name: 'Sala de Ensaio', values: { mix: 30, predelay: 25, decay: 46 } },
      { name: 'Room Grande 70s', values: { mix: 40, predelay: 38, decay: 64 } },
    ],
  },
  'hall': {
    ref: 'Lexicon 480L Concert Hall',
    character: 'Sala sinfônica majestosa e aberta — o padrão para solos épicos, violões e baladas limpas.',
    presets: [
      { name: 'Hall Equilibrado', values: { mix: 28, predelay: 24, decay: 48 } },
      { name: 'Arena Ballad Solo', values: { mix: 38, predelay: 36, decay: 66 } },
      { name: 'Sinfônico Longo', values: { mix: 48, predelay: 48, decay: 82 } },
    ],
  },
  'church': {
    ref: 'Catedral de Pedra / Grande Nave',
    character: 'Reflexões densas e cauda monumental para intros atmosféricas, swells de volume e worship.',
    presets: [
      { name: 'Capela Suave', values: { mix: 32, predelay: 25, decay: 56 } },
      { name: 'Catedral Gótica', values: { mix: 44, predelay: 40, decay: 76 } },
      { name: 'Infinito Celestial', values: { mix: 58, predelay: 55, decay: 92 } },
    ],
  },
  'plate': {
    ref: 'EMT 140 Vintage Studio Plate',
    character: 'Chapa metálica suspensa de estúdio: ataque imediato e brilho sedoso (High Damp) que destaca guitarras sem embolar.',
    presets: [
      { name: 'Van Halen I Plate', values: { mix: 24, decay: 38, highdamp: 32 } },
      { name: 'Lead Vocal Plate', values: { mix: 34, decay: 56, highdamp: 40 } },
      { name: 'Placa Dourada Longa', values: { mix: 46, decay: 76, highdamp: 48 } },
    ],
  },
  'spring': {
    ref: 'Fender ’63 6G15 Tube Spring Tank',
    character: 'Tanque de molas com o característico estalo líquido (“drip”) do surf rock, blues texano e indie retrô.',
    presets: [
      { name: 'Combo Blues', values: { mix: 24, decay: 38, tone: 52 } },
      { name: 'Dick Dale Surf!', values: { mix: 46, decay: 68, tone: 68 } },
      { name: 'Spaghetti Western', values: { mix: 54, decay: 78, tone: 58 } },
    ],
  },
  'sky': {
    ref: 'Strymon BigSky Cloud Reverb',
    character: 'Nuvem algorítmica aveludada que transforma acordes simples num colchão cinematográfico gigante.',
    presets: [
      { name: 'Nuvem Discreta', values: { mix: 32, decay: 56 } },
      { name: 'Worship Cloud', values: { mix: 48, decay: 78 } },
      { name: 'Horizonte Infinito', values: { mix: 62, decay: 92 } },
    ],
  },
  'sea': {
    ref: 'Reverb Oceânico Profundo',
    character: 'Ambiência escura, líquida e envolvente com movimento interno suave estilo maré.',
    presets: [
      { name: 'Brisa Marinha', values: { mix: 30, decay: 50 } },
      { name: 'Mergulho Profundo', values: { mix: 46, decay: 74 } },
      { name: 'Abismo Ambiental', values: { mix: 60, decay: 90 } },
    ],
  },
  'mod reverb': {
    ref: 'Lexicon 224 Modulated Hall',
    character: 'Hall com chorus interno sedoso e escultura tonal Lo End / Hi End (-50..+50) na cauda.',
    presets: [
      { name: 'Clean 80s Lush', values: { mix: 34, predelay: 24, decay: 56, loend: -10, hiend: 8 } },
      { name: 'Pad Quente', values: { mix: 48, predelay: 36, decay: 78, loend: 8, hiend: -14 } },
      { name: 'Cristal Modulado', values: { mix: 54, predelay: 42, decay: 86, loend: -18, hiend: 16 } },
    ],
  },
  'shimmer': {
    ref: 'Brian Eno / Strymon Shimmer Reverb',
    character: 'Realimenta oitavas harmônicas na cauda do reverb: use Hi End negativo para um pad tipo cordas ou positivo para brilho angelical!',
    presets: [
      { name: 'Cordas Suaves', values: { mix: 36, predelay: 28, decay: 68, loend: -8, hiend: -18 } },
      { name: 'Worship Angelical', values: { mix: 48, predelay: 36, decay: 82, loend: -14, hiend: 6 } },
      { name: 'Catedral Cintilante', values: { mix: 58, predelay: 45, decay: 92, loend: -10, hiend: 18 } },
    ],
  },
  'haze': {
    ref: 'Shoegaze / Dream-Pop Diffused Reverb',
    character: 'Névoa espacial densa e modulada (Slowdive / My Bloody Valentine) que funde ataques num tapete etéreo.',
    presets: [
      { name: 'Dream Pop Suave', values: { mix: 36, predelay: 30, decay: 60, lowdamp: 38, hidamp: 48, mod: 46 } },
      { name: 'Slowdive Wash', values: { mix: 52, predelay: 48, decay: 82, lowdamp: 44, hidamp: 55, mod: 68 } },
      { name: 'Parede Etérea', values: { mix: 64, predelay: 60, decay: 92, lowdamp: 50, hidamp: 62, mod: 80 } },
    ],
  },

  // ======================== MENU 12..15: ROUTING & UTILITY ========================
  'fx loop': {
    ref: 'Loop de Efeitos Externos (WaveOD)',
    character: 'Insere seus pedais físicos em qualquer ponto da cadeia sem cliques, com Mix contínuo (50 = paralelo) e inversão de fase!',
    presets: [
      { name: 'Série 100%', values: { sendlevel: 50, returnlevel: 50, mix: 100, returnphase: 0 } },
      { name: 'Paralelo 50/50', values: { sendlevel: 50, returnlevel: 50, mix: 50, returnphase: 0 } },
      { name: 'Boost Retorno', values: { sendlevel: 50, returnlevel: 72, mix: 100, returnphase: 0 } },
    ],
  },
  'snd': {
    ref: 'Envio Dedicado FX Send (WaveOD)',
    character: 'Envia o sinal deste ponto da cadeia para o jack FX SEND (ex.: alimentar amp real no palco antes do Cab/IR).',
    presets: [
      { name: 'Nível Instrumento', values: { sendlevel: 50 } },
      { name: 'Envio Suave', values: { sendlevel: 35 } },
      { name: 'Linha Forte', values: { sendlevel: 78 } },
    ],
  },
  'rtn': {
    ref: 'Retorno Dedicado FX Return (WaveOD)',
    character: 'Injeta na cadeia o sinal vindo do jack FX RETURN com controle de nível, mistura paralela/série e fase.',
    presets: [
      { name: 'Série 100%', values: { returnlevel: 50, mix: 100, returnphase: 0 } },
      { name: 'Mistura Paralela', values: { returnlevel: 50, mix: 50, returnphase: 0 } },
      { name: 'Retorno Forte', values: { returnlevel: 75, mix: 100, returnphase: 0 } },
    ],
  },
  'volume': {
    ref: 'Pedal de Volume / Booster Limpo',
    character: 'Controle puro de nível — perfeito para swells no pedal de expressão ou salto limpo de volume entre cenas C1–C4.',
    presets: [
      { name: 'Base Rítmica', values: { volume: 72 } },
      { name: 'Nominal', values: { volume: 86 } },
      { name: 'Destaque Solo', values: { volume: 100 } },
    ],
  },
  'stereo util': {
    ref: 'Utilitário Estéreo / Mid-Side & Fase (WaveOD)',
    character: 'Ferramenta de estúdio para alargar o estéreo (Width até 200%), checar mono, corrigir fase L/R ou ajustar ganho em dB.',
    presets: [
      { name: 'Estéreo Natural', values: { gain: 0, balance: 0, width: 100 } },
      { name: 'Super Wide 150%', values: { gain: 0, balance: 0, width: 150 } },
      { name: 'Mono Focado', values: { gain: 0, balance: 0, width: 0 } },
    ],
  },

  // ======================== WAVEOD EXTRA & BOUTIQUE PRO MODULES ========================
  'chorus': {
    ref: 'Chorus Estéreo Multi-Voicing (WaveOD)',
    character: 'Motor de chorus de alta definição inspirado nos clássicos CE-1, Small Clone e Dimension.',
    presets: [
      { name: 'Clean 80s', values: { rate: 28, rateHz: 0.85, depth: 54, mix: 46 } },
      { name: 'Estéreo Largo', values: { rate: 20, rateHz: 0.55, depth: 74, mix: 58 } },
      { name: 'Rotary Vibrato', values: { rate: 68, rateHz: 3.8, depth: 64, mix: 54 } },
    ],
  },
  'rotary': {
    ref: 'Leslie 122 / 147 Rotary Speaker (WaveOD)',
    character: 'Caixa giratória com aceleração independente de tambor grave e corneta aguda.',
    presets: [
      { name: 'Chorale Suave', values: { rate: 18, rateHz: 0.8, depth: 56, mix: 66 } },
      { name: 'Blues Clássico', values: { rate: 48, rateHz: 4.2, depth: 70, mix: 76 } },
      { name: 'Tremolo Rápido', values: { rate: 76, rateHz: 6.8, depth: 82, mix: 84 } },
    ],
  },
  'delay': {
    ref: 'Motor de Delay Multi-Tipo (WaveOD)',
    character: 'Delay de estúdio versátil com algoritmos Digital, Analógico, Fita e Ping-Pong.',
    presets: [
      { name: 'Slapback', values: { time: 20, timeMs: 120, feedback: 18, mix: 28 } },
      { name: 'Solo Espacial', values: { time: 48, timeMs: 420, feedback: 38, mix: 34 } },
      { name: 'Ambient Longo', values: { time: 68, timeMs: 620, feedback: 62, mix: 48 } },
    ],
  },
  'reverb': {
    ref: 'Motor de Reverb de Estúdio (WaveOD)',
    character: 'Reverb algorítmico denso para salas, placas e grandes halls.',
    presets: [
      { name: 'Sala Natural', values: { time: 28, decaySec: 1.4, mix: 22 } },
      { name: 'Palco Aberto', values: { time: 52, decaySec: 3.2, mix: 34 } },
      { name: 'Pad / Worship', values: { time: 82, decaySec: 7.5, mix: 54 } },
    ],
  },
  'synth': {
    ref: 'Moog Minimoog / Roland GR-300 Mono Guitar Synth',
    character: 'Sintetizador monofônico expressivo de 12 formas de onda com 2º oscilador em intervalo, Glide, filtro ressonante e modo Drone/Hold.',
    presets: [
      { name: 'Minimoog Funk Bass', values: { wave: 0, octave: -1, osc2: 65, interval: 0, detune: 10, gate: -66, glide: 25, cutoff: 28, resonance: 48, envamt: 72, attack: 0, decay: 260, mode: 0, mix: 100, level: 1.5 } },
      { name: 'GR-300 Fusion Lead', values: { wave: 7, octave: 0, osc2: 55, interval: 12, detune: 8, gate: -68, glide: 35, cutoff: 58, resonance: 24, envamt: 42, attack: 15, decay: 650, mode: 0, mix: 85, level: 1 } },
      { name: 'Supersaw Pad / Hold', values: { wave: 8, octave: 0, osc2: 80, interval: 7, detune: 22, gate: -70, glide: 60, cutoff: 64, resonance: 32, envamt: 48, attack: 180, decay: 1200, mode: 2, mix: 90, level: 0 } },
    ],
  },
  'auto swell': {
    ref: 'Boss SG-1 Slow Gear / Auto Volume Swell',
    character: 'Remove o ataque inicial da palhetada e cria crescendos suaves estilo violino.',
    presets: [
      { name: 'Violino Rápido', values: { attackMs: 260, curve: 1 } },
      { name: 'Swell Ambiental', values: { attackMs: 650, curve: 0 } },
      { name: 'Pad Longo', values: { attackMs: 1200, curve: 1 } },
    ],
  },
  'tape delay s': {
    ref: 'Strymon El Capistan / RE-201 Stereo Tape',
    character: 'Delay de fita estéreo com modulação orgânica, saturação de pré-amp e abertura espacial.',
    presets: [
      { name: 'Slapback Vintage', values: { timeMs: 120, feedback: 18, mix: 28, drive: 18 } },
      { name: 'Solo Estéreo', values: { timeMs: 420, feedback: 38, mix: 34, spread: 85, drive: 12 } },
      { name: 'Fita Ambiental', values: { timeMs: 620, feedback: 60, mix: 46, spread: 100, drive: 24 } },
    ],
  },
  'digital delay s': {
    ref: 'TC Electronic 2290 / Delay Digital Estéreo',
    character: 'Delay digital estéreo cristalino com controle de abertura espacial e alta definição.',
    presets: [
      { name: 'Dotted 8th', values: { timeMs: 375, feedback: 42, mix: 36 } },
      { name: 'Solo Limpo', values: { timeMs: 440, feedback: 36, mix: 32 } },
      { name: 'Ambient Wide', values: { timeMs: 620, feedback: 60, mix: 46 } },
    ],
  },
  'classic stereolizer': {
    ref: 'Haas / Roland Dimension Estéreo',
    character: 'Alarga o campo estéreo da guitarra mantendo foco e compatibilidade no centro.',
    presets: [
      { name: 'Abertura Sutil', values: { depth: 32, mix: 42, width: 55 } },
      { name: 'Estéreo Clássico', values: { depth: 56, mix: 62, width: 80 } },
      { name: 'Palco Gigante', values: { depth: 80, mix: 82, width: 100 } },
    ],
  },
  'tube spring': {
    ref: 'Fender ’63 Tube Spring Reverb Tank',
    character: 'Tanque de molas valvulado vintage com ataque elástico (“drip”) e calor analógico.',
    presets: [
      { name: 'Blues Sutil', values: { time: 30, decaySec: 1.8, mix: 24 } },
      { name: 'Surf Clássico', values: { time: 56, decaySec: 3.6, mix: 42 } },
      { name: 'Molas Profundas', values: { time: 78, decaySec: 6.0, mix: 56 } },
    ],
  },
  'empire od': {
    ref: 'Tonebone / British Boutique OD',
    character: 'Overdrive britânico encorpado com médios musculosos e resposta de válvula saturada.',
    presets: [
      { name: 'Crunch Britânico', values: { gain: 46, tone: 56, volume: 64 } },
      { name: 'Riff Encorpado', values: { gain: 68, tone: 58, volume: 60 } },
      { name: 'Lead Quente', values: { gain: 82, tone: 62, volume: 64 } },
    ],
  },
  'precise od': {
    ref: 'Horizon Devices Precision Drive',
    character: 'Overdrive moderno desenhado por Misha Mansoor para enxugar subgraves em 7/8 cordas e alto ganho.',
    presets: [
      { name: 'Djent Tight Boost', values: { gain: 12, tone: 68, volume: 88 } },
      { name: 'Modern Metal Push', values: { gain: 28, tone: 62, volume: 80 } },
      { name: 'Crunch Seco', values: { gain: 58, tone: 58, volume: 66 } },
    ],
  },
  'scream od': {
    ref: 'Maxon OD808 / Tube Screamer Mod',
    character: 'Clássico mid-hump japonês calibrado para empurrar amplificadores valvulados e destacar solos.',
    presets: [
      { name: 'Boost de Amp', values: { gain: 16, tone: 58, volume: 84 } },
      { name: 'Blues Quente', values: { gain: 54, tone: 54, volume: 64 } },
      { name: 'Solo Cantante', values: { gain: 78, tone: 60, volume: 66 } },
    ],
  },
  '3:tube': {
    ref: 'BK Butler Tube Driver',
    character: 'Saturação suave estilo tríodo 12AX7 para leads expressivos e sustentação líquida.',
    presets: [
      { name: 'Breakup Doce', values: { gain: 32, tone: 56, volume: 68 } },
      { name: 'Fusion Vocal', values: { gain: 62, tone: 52, volume: 64 } },
      { name: 'Arena Sustain', values: { gain: 82, tone: 58, volume: 66 } },
    ],
  },
  'penesas': {
    ref: 'Boutique Transparent Overdrive',
    character: 'Overdrive harmônico aberto altamente sensível à dinâmica da mão direita.',
    presets: [
      { name: 'Brilho Limpo', values: { gain: 24, tone: 58, volume: 70 } },
      { name: 'Edge Dinâmico', values: { gain: 52, tone: 56, volume: 64 } },
      { name: 'Drive Aberto', values: { gain: 76, tone: 60, volume: 60 } },
    ],
  },
  'sonic exciter': {
    ref: 'BBE Sonic Maximizer / Aphex Aural Exciter',
    character: 'Abre o timbre como se tirasse um cobertor do gabinete: dá peso firme nos graves (Lo Contour) e brilho de estúdio (Process).',
    presets: [
      { name: 'Peso 4x12 (Punch)', values: { locontour: 82, process: 55, tune: 2200, mix: 100, level: 0 } },
      { name: 'Ar de Estúdio', values: { locontour: 42, process: 84, tune: 3400, mix: 100, level: 0 } },
      { name: 'Destaque Solo', values: { locontour: 55, process: 88, tune: 1700, mix: 100, level: 3 } },
    ],
  },

  // ---- Boutique Pro Vol. 1 & Vol. 2 (65 ELF Modules) ----
  'vocal autotune': {
    ref: 'Antares Auto-Tune / TC-Helicon VoiceTone C1',
    character: 'Correção de afinação vocal em tempo real (75–1050 Hz) com pré-amp de microfone (+48 dB), Detune, 12 tons, 5 escalas e Humanize.',
    presets: [
      { name: 'Natural Ao Vivo', values: { scale: 0, speed: 48, humanize: 55, preamp: 18, detune: 0, gate: -60, mix: 100 } },
      { name: 'Pop / Sertanejo', values: { scale: 1, speed: 78, humanize: 25, preamp: 24, detune: 0, gate: -58, mix: 100 } },
      { name: 'Hard Trap / Headset', values: { scale: 2, speed: 100, humanize: 0, preamp: 38, detune: 0, gate: -65, mix: 100 } },
    ],
  },
  'h3000 micropitch': {
    ref: 'Eventide H3000 MicroPitch Detune',
    character: 'Clássico de estúdio dos anos 80/90 (Van Halen / Lukather / Vai): desafinação estéreo fixa (-/+ cents) com micro-delays independentes.',
    presets: [
      { name: '80s Studio Wide', values: { detune: 11, delayl: 12, delayr: 24, feedback: 15, tone: 7200, mix: 46 } },
      { name: 'Slap Pitch Wall', values: { detune: 18, delayl: 65, delayr: 115, feedback: 42, tone: 4200, mix: 55 } },
      { name: 'Cascata Cósmica', values: { detune: 32, delayl: 145, delayr: 210, feedback: 74, tone: 2800, mix: 62 } },
    ],
  },
  'emt 140 plate': {
    ref: 'EMT 140 Vintage Steel Plate Reverb',
    character: 'Reverb de placa de aço de estúdio com ataque imediato, brilho metálico clássico e corte de graves.',
    presets: [
      { name: 'Rock Clássico', values: { decay: 1.6, damp: 6800, predelay: 10, locut: 160, width: 80, mix: 30 } },
      { name: 'Solo Vocal/Lead', values: { decay: 2.8, damp: 8400, predelay: 24, locut: 200, width: 95, mix: 40 } },
      { name: 'Placa Longa', values: { decay: 5.2, damp: 5200, predelay: 35, locut: 140, width: 100, mix: 52 } },
    ],
  },
  'ambient bloom': {
    ref: 'Strymon NightSky / Ambient Bloom Reverb',
    character: 'Reverb cinematográfico com auto-swell: segura o ataque da palhetada e faz a cauda crescer atrás do acorde com shimmer opcional.',
    presets: [
      { name: 'Worship Pad', values: { bloom: 260, decay: 82, shimmer: 40, tone: 5800, mod: 55, mix: 48 } },
      { name: 'Post-Rock Swell', values: { bloom: 520, decay: 90, shimmer: 15, tone: 4200, mod: 70, mix: 60 } },
      { name: 'Catedral Shimmer', values: { bloom: 380, decay: 94, shimmer: 78, tone: 7400, mod: 65, mix: 58 } },
    ],
  },
  'reverse & glitch': {
    ref: 'Red Panda Particle / Chase Bliss Mood',
    character: 'Delay criativo em 3 modos: Reverso suave sem cliques, Stutter Glitch rítmico estéreo e Rev+Oct psicodélico.',
    presets: [
      { name: 'Reverso Suave', values: { mode: 0, timeMs: 420, feedback: 46, glitch: 50, tone: 5400, mix: 48 } },
      { name: 'Stutter Glitch', values: { mode: 1, timeMs: 320, feedback: 52, glitch: 72, tone: 6800, mix: 55 } },
      { name: 'Cristal Reverso', values: { mode: 2, timeMs: 480, feedback: 58, glitch: 60, tone: 7600, mix: 52 } },
    ],
  },
  'echoplex ep-3': {
    ref: 'Maestro Echoplex EP-3 Tape Delay',
    character: 'Eco de fita de cabeçote único com pré-amp JFET sempre ativo, calor de óxido (Tape Age) e modulação orgânica de capstan (Flutter).',
    presets: [
      { name: 'Slapback Rock', values: { timeMs: 125, repeats: 24, preamp: 55, tapeage: 35, flutter: 25, mix: 34 } },
      { name: 'Solo 70s Quente', values: { timeMs: 380, repeats: 48, preamp: 65, tapeage: 48, flutter: 40, mix: 40 } },
      { name: 'Fita Envelhecida', values: { timeMs: 540, repeats: 68, preamp: 75, tapeage: 82, flutter: 75, mix: 48 } },
    ],
  },
  'oil can delay': {
    ref: 'Tel-Ray / Catalinbread Adineko Oil Can',
    character: 'Delay vintage de tambor de óleo com dois cabeçotes assimétricos, filtro escuro líquido e modulação hipnótica.',
    presets: [
      { name: 'Surf Sombrio', values: { timing: 240, reverb: 42, viscosity: 45, balance: 45, mix: 38 } },
      { name: 'Pulso Psicodélico', values: { timing: 380, reverb: 62, viscosity: 72, balance: 60, mix: 50 } },
      { name: 'Wash Líquido', values: { timing: 520, reverb: 80, viscosity: 88, balance: 50, mix: 58 } },
    ],
  },
  'electric mistress': {
    ref: 'EHX Electric Mistress Flanger + Filter Matrix',
    character: 'Flanger analógico BBD de timbre metálico cristalino (Gilmour / Andy Summers) com modo Filter Matrix de pente estático.',
    presets: [
      { name: 'Gilmour Wall', values: { mode: 0, rateHz: 0.35, range: 60, color: 66, mix: 50 } },
      { name: 'Jet Airplane', values: { mode: 0, rateHz: 0.75, range: 82, color: 84, mix: 64 } },
      { name: 'Filter Matrix', values: { mode: 1, rateHz: 0.4, range: 54, color: 78, mix: 62 } },
    ],
  },
  'vb-2 vibrato': {
    ref: 'Boss VB-2W / Diamond Analog Vibrato',
    character: 'Vibrato 100% pitch analógico sem cancelamento de fase, com controle Rise para entrar suavemente no sustain das notas.',
    presets: [
      { name: 'Indie Dreamy', values: { rateHz: 3.4, depth: 46, rise: 260, mode: 0 } },
      { name: 'Jazz Expressivo', values: { rateHz: 4.8, depth: 38, rise: 480, mode: 1 } },
      { name: 'Leslie Pitch', values: { rateHz: 6.8, depth: 74, rise: 60, mode: 1 } },
    ],
  },
  'mu-tron env flt': {
    ref: 'Mu-Tron III / EHX Q-Tron Envelope Filter',
    character: 'Filtro de envelope funky clássico com modos LP/BP/HP, varredura Up ou Down e quack vocal responsivo à palhetada.',
    presets: [
      { name: 'Funk Clássico', values: { mode: 1, drive: 0, sens: 70, peak: 66, range: 0, mix: 88 } },
      { name: 'Jerry Garcia Hi', values: { mode: 0, drive: 0, sens: 76, peak: 72, range: 1, mix: 92 } },
      { name: 'Sub Quack Down', values: { mode: 0, drive: 1, sens: 74, peak: 76, range: 0, mix: 90 } },
    ],
  },
  'oc-2 sub-octaver': {
    ref: 'Boss OC-2 Analog Flip-Flop Sub-Octaver',
    character: 'Oitavador analógico quente (-1 e -2 oitavas) com envelope natural e Sub Drive para linhas gordas estilo synth/baixo.',
    presets: [
      { name: 'Sub Bass Groove', values: { direct: 85, 'oct-1': 78, 'oct-2': 20, tone: 480, subdrive: 18 } },
      { name: 'Royal Blood Riff', values: { direct: 90, 'oct-1': 92, 'oct-2': 45, tone: 760, subdrive: 65 } },
      { name: 'Synth Monofônico', values: { direct: 10, 'oct-1': 95, 'oct-2': 70, tone: 540, subdrive: 45 } },
    ],
  },
  'acoustic sim': {
    ref: 'Boss AC-3 Acoustic Guitar Simulator',
    character: 'Transforma guitarra elétrica em violão de aço com ressonador de madeira em 4 modos, compensação de captador e ambiência.',
    presets: [
      { name: 'Folk Dreadnought', values: { mode: 0, body: 64, top: 68, pickup: 0, reverb: 28, level: 105 } },
      { name: 'Jumbo Encorpado', values: { mode: 1, body: 82, top: 62, pickup: 1, reverb: 34, level: 108 } },
      { name: 'Piezo de Palco', values: { mode: 3, body: 48, top: 82, pickup: 0, reverb: 22, level: 105 } },
    ],
  },
  'tight metal gate': {
    ref: 'Fortin Zuul / ISP Decimator Smart Gate',
    character: 'Noise gate ultrarrápido com detector passa-alta (ignora hum de 60 Hz) e modos Smooth (solos) ou Chug (palm-mute seco).',
    presets: [
      { name: 'Clean / Crunch', values: { threshold: -54, release: 120, hold: 45, range: -50, mode: 0 } },
      { name: 'High-Gain Lead', values: { threshold: -44, release: 75, hold: 30, range: -68, mode: 0 } },
      { name: 'Djent / Chug', values: { threshold: -36, release: 20, hold: 10, range: -80, mode: 1 } },
    ],
  },
  'zen dumble od': {
    ref: 'Hermida Zendrive (Dumble ODS)',
    character: 'Overdrive boutique estilo Dumble com controle Voice que molda os médios vocais e saturação MOSFET/Germânio cremosa.',
    presets: [
      { name: 'Blues Fusion', values: { gain: 42, voice: 52, tone: 56, volume: 64 } },
      { name: 'Robben Ford Lead', values: { gain: 68, voice: 72, tone: 52, volume: 66 } },
      { name: 'Sustain Violin', values: { gain: 84, voice: 82, tone: 48, volume: 62 } },
    ],
  },
  'bd-2 blues drv': {
    ref: 'Boss BD-2 Blues Driver (Keeley Phat Mod)',
    character: 'Overdrive discreto estilo FET super dinâmico na palhetada, indo do clean estalado ao fuzz de garagem, com chave Phat Mod.',
    presets: [
      { name: 'Edge of Breakup', values: { gain: 28, tone: 58, level: 68, mod: 0 } },
      { name: 'Blues Encorpado', values: { gain: 54, tone: 54, level: 64, mod: 1 } },
      { name: 'Garage Fuzz', values: { gain: 86, tone: 48, level: 60, mod: 1 } },
    ],
  },
  'ocd mosfet od': {
    ref: 'Fulltone OCD v1.4 (HP/LP MOSFET)',
    character: 'Overdrive MOSFET assimétrico com pegada Marshall/Fender encorpada e chave de pico HP (britânico) ou LP (aberto).',
    presets: [
      { name: 'LP Clean Push', values: { drive: 34, tone: 60, volume: 68, peak: 1 } },
      { name: 'HP Crunch Rock', values: { drive: 58, tone: 58, volume: 62, peak: 0 } },
      { name: 'HP High-Gain', values: { drive: 84, tone: 54, volume: 60, peak: 0 } },
    ],
  },
  'vintage fuzzface': {
    ref: 'Dallas Arbiter Fuzz Face (Ge/Si + Sag)',
    character: 'Fuzz vintage que limpa no volume da guitarra, alternando entre Germânio cremoso e Silício cortante com bateria variável (Volts).',
    presets: [
      { name: 'Hendrix Ge 9V', values: { fuzz: 82, volume: 66, volts: 8.6, type: 0, tone: 54 } },
      { name: 'Gilmour Silicon', values: { fuzz: 88, volume: 64, volts: 9.0, type: 1, tone: 62 } },
      { name: 'Bateria Fraca 5V', values: { fuzz: 92, volume: 68, volts: 5.2, type: 0, tone: 48 } },
    ],
  },
  'velcro gate fuzz': {
    ref: 'ZVEX Fuzz Factory (Velcro Gate Fuzz)',
    character: 'Fuzz experimental de bias faminto com Gate (efeito velcro rasgado), Comp (sustain esmagado) e Stab (harmônicos synth).',
    presets: [
      { name: 'Velcro Clássico', values: { drive: 78, gate: 48, comp: 52, stab: 62, tone: 58, volume: 60 } },
      { name: 'Synth Esmagado', values: { drive: 92, gate: 65, comp: 85, stab: 35, tone: 64, volume: 56 } },
      { name: 'Fuzz Aberto Raw', values: { drive: 82, gate: 12, comp: 25, stab: 90, tone: 55, volume: 60 } },
    ],
  },
  'ep preamp boost': {
    ref: 'Xotic EP Booster (Echoplex JFET Preamp)',
    character: 'Pré-amp JFET always-on que acrescenta calor 3D, brilho e peso ao som limpo ou empurra drives com chaves Bright e Vintage.',
    presets: [
      { name: 'Always-On 3D', values: { boost: 22, bright: 1, vintage: 1, presence: 55 } },
      { name: 'Clean Sparkle', values: { boost: 45, bright: 1, vintage: 0, presence: 72 } },
      { name: 'Solo Fat Boost', values: { boost: 78, bright: 0, vintage: 1, presence: 58 } },
    ],
  },
  'cloud shimmer': {
    ref: 'Strymon BigSky Cloud / Shimmer',
    character: 'Reverb cloud Dattorro modulado com pitch shimmer (+Oct, +Oct+5th, +2 Oct ou Cloud puro) dentro do tanque de feedback.',
    presets: [
      { name: 'Cloud Puro', values: { decay: 76, shimmer: 0, mode: 3, predelay: 24, tone: 6400, mod: 50, mix: 44 } },
      { name: 'Angelic +Oct', values: { decay: 82, shimmer: 60, mode: 0, predelay: 20, tone: 7200, mod: 48, mix: 48 } },
      { name: 'Pad +Oct+5th', values: { decay: 90, shimmer: 72, mode: 1, predelay: 30, tone: 6000, mod: 60, mix: 56 } },
    ],
  },
  'blackhole space': {
    ref: 'Eventide Blackhole Cosmic Reverb',
    character: 'Reverb cósmico de grande escala com knob Gravity bipolar: positivo gera caudas infinitas; negativo cria sucção reversa.',
    presets: [
      { name: 'Espaço Aberto', values: { gravity: 62, size: 95, mod: 48, hicut: 7200, locut: 120, mix: 42 } },
      { name: 'Cosmos Infinito', values: { gravity: 92, size: 135, mod: 68, hicut: 6200, locut: 140, mix: 56 } },
      { name: 'Gravidade Inversa', values: { gravity: -76, size: 110, mod: 58, hicut: 6800, locut: 150, mix: 52 } },
    ],
  },
  'vintage spring': {
    ref: 'Fender 6G15 / SurfyBear Spring Tank',
    character: 'Tanque de 3 molas Accutronics com 12 estágios dispersivos de chirp/drip autêntico para surf rock, blues e indie.',
    presets: [
      { name: 'Blues Combo', values: { dwell: 44, drip: 42, tone: 3600, mix: 30, level: 100 } },
      { name: 'Surf Drip 63', values: { dwell: 76, drip: 88, tone: 4800, mix: 48, level: 105 } },
      { name: 'Molas Cavernosas', values: { dwell: 92, drip: 78, tone: 3200, mix: 58, level: 105 } },
    ],
  },
  'micro clouds': {
    ref: 'Mutable Instruments Clouds / Microcosm',
    character: 'Sintetizador granular estéreo em tempo real com Freeze infinito, pitch (±12 st), densidade e textura difusa.',
    presets: [
      { name: 'Nuvem +1 Oct', values: { freeze: 0, pitch: 12, size: 170, density: 70, position: 22, texture: 68, mix: 48 } },
      { name: 'Micro-Looper', values: { freeze: 0, pitch: 0, size: 75, density: 82, position: 35, texture: 25, mix: 52 } },
      { name: 'Drone Congelado', values: { freeze: 1, pitch: 7, size: 280, density: 85, position: 45, texture: 82, mix: 65 } },
    ],
  },
  'space echo 201': {
    ref: 'Roland RE-201 Space Echo',
    character: 'Eco de fita lendário com 3 cabeçotes rítmicos, saturação analógica quente e wow/flutter orgânico.',
    presets: [
      { name: 'Modo 1 Clássico', values: { mode: 0, timeMs: 360, intensity: 44, 'wow/flut': 35, tone: 3600, mix: 38 } },
      { name: 'Multi-Head Dub', values: { mode: 4, timeMs: 440, intensity: 68, 'wow/flut': 55, tone: 2800, mix: 48 } },
      { name: 'Fita + Reverb', values: { mode: 5, timeMs: 480, intensity: 60, 'wow/flut': 48, tone: 3400, mix: 46 } },
    ],
  },
  'memory bbd': {
    ref: 'EHX Deluxe Memory Man (BBD Analog Delay)',
    character: 'Delay analógico BBD quente com modulação Chorus/Vibrato nas repetições e escurecimento orgânico (Darkness).',
    presets: [
      { name: 'U2 / The Edge', values: { timeMs: 375, feedback: 52, modmode: 0, moddepth: 42, darkness: 38, blend: 44 } },
      { name: 'Analog Vibrato', values: { timeMs: 440, feedback: 58, modmode: 1, moddepth: 56, darkness: 52, blend: 46 } },
      { name: 'Slap Escuro', values: { timeMs: 135, feedback: 28, modmode: 0, moddepth: 22, darkness: 62, blend: 34 } },
    ],
  },
  'dual ping-pong': {
    ref: 'Strymon TimeLine Dual / Dotted-8th Delay',
    character: 'Delay estéreo sincronizável por BPM com subdivisões independentes L/R, ping-pong amplo e modulação.',
    presets: [
      { name: 'Dotted 8th U2', values: { tempo: 120, subl: 0, subr: 1, feedback: 48, pingpong: 85, mod: 28, hicut: 5200, mix: 42 } },
      { name: 'Wide Dual Solo', values: { tempo: 112, subl: 0, subr: 2, feedback: 54, pingpong: 65, mod: 36, hicut: 4600, mix: 40 } },
      { name: 'Ambient PingPong', values: { tempo: 96, subl: 1, subr: 2, feedback: 74, pingpong: 100, mod: 55, hicut: 3800, mix: 52 } },
    ],
  },
  'crystal pitch dly': {
    ref: 'Eventide Crystals / Shimmer Pitch Delay',
    character: 'Delay de pitch em cascata (+Oct, +5th, -Oct, MicroDetune) para atmosferas cristalinas e solos épicos.',
    presets: [
      { name: 'Cristal +1 Oct', values: { mode: 0, timeMs: 380, feedback: 52, spread: 70, tone: 6800, mix: 44 } },
      { name: 'Quinta Etérea', values: { mode: 1, timeMs: 440, feedback: 56, spread: 75, tone: 5600, mix: 46 } },
      { name: 'Oitava Grave', values: { mode: 2, timeMs: 340, feedback: 46, spread: 60, tone: 3600, mix: 44 } },
    ],
  },
  'king of tone': {
    ref: 'AnalogMan King of Tone',
    character: 'Overdrive boutique dual-voicing transparente com seleção Boost, OD ou Dist e controle Presence.',
    presets: [
      { name: 'Clean Boost', values: { drive: 32, tone: 58, volume: 72, mode: 0, presence: 56 } },
      { name: 'OD Transparente', values: { drive: 54, tone: 56, volume: 64, mode: 1, presence: 54 } },
      { name: 'Red Side Dist', values: { drive: 78, tone: 52, volume: 62, mode: 2, presence: 60 } },
    ],
  },
  'morning glory': {
    ref: 'JHS Morning Glory (Bluesbreaker)',
    character: 'Overdrive estilo Bluesbreaker super dinâmico com chave de ganho extra e chave Hi-Cut para guitarras brilhantes.',
    presets: [
      { name: 'Glass Clean OD', values: { drive: 34, tone: 62, volume: 68, gain: 0, 'hi-cut': 0 } },
      { name: 'Worship Crunch', values: { drive: 58, tone: 56, volume: 64, gain: 1, 'hi-cut': 0 } },
      { name: 'Lead Quente', values: { drive: 76, tone: 50, volume: 62, gain: 1, 'hi-cut': 1 } },
    ],
  },
  'friedman be-od': {
    ref: 'Friedman BE-OD (British High-Gain)',
    character: 'Distorção high-gain estilo Marshall BE-100 hot-rodded com controle Tight pré-ganho, EQ de 2 bandas e Presence.',
    presets: [
      { name: '80s Hard Rock', values: { gain: 52, tight: 55, bass: 54, treble: 58, presence: 56, volume: 60 } },
      { name: 'Modern Tight', values: { gain: 74, tight: 82, bass: 52, treble: 62, presence: 66, volume: 58 } },
      { name: 'Solo Incendiário', values: { gain: 86, tight: 68, bass: 58, treble: 56, presence: 62, volume: 64 } },
    ],
  },
  'vintage rat': {
    ref: 'ProCo RAT (LM308 + Reverse Filter)',
    character: 'Distorção clássica LM308 com 3 clippings (Vintage, Turbo LED, Dirty) e o tradicional controle Filter reverso.',
    presets: [
      { name: 'Crunch Alternativo', values: { dist: 40, filter: 45, volume: 68, clip: 0 } },
      { name: 'Turbo Rock 90s', values: { dist: 68, filter: 40, volume: 64, clip: 1 } },
      { name: 'Dirty Fuzz Wall', values: { dist: 88, filter: 55, volume: 62, clip: 2 } },
    ],
  },
  // Note: ELF module Timmy OD shares name 'timmy od' — Pass 2/3 handles both Stock (Mode) and ELF (Clip)!
  'op-amp muff': {
    ref: 'EHX Op-Amp Big Muff Pi (1978)',
    character: 'Parede maciça de fuzz estilo Smashing Pumpkins com controle Mids dedicado e chave Tone Bypass.',
    presets: [
      { name: 'Siamese Wall', values: { sustain: 82, tone: 58, mids: 42, volume: 62, tonesw: 0 } },
      { name: 'Solo Recortado', values: { sustain: 78, tone: 54, mids: 72, volume: 66, tonesw: 0 } },
      { name: 'Tone Bypass Raw', values: { sustain: 86, tone: 50, mids: 55, volume: 60, tonesw: 1 } },
    ],
  },
  'dimension d': {
    ref: 'Roland SDD-320 Dimension D',
    character: 'Chorus estéreo de estúdio em 4 botões: cria largura tridimensional imóvel sem o efeito enjoativo de desafinação.',
    presets: [
      { name: 'Botão 1 (Sutil)', values: { mode: 1, mix: 55, width: 78 } },
      { name: 'Botão 3 (80s)', values: { mode: 3, mix: 68, width: 92 } },
      { name: 'Botão 4 (Wide)', values: { mode: 4, mix: 78, width: 100 } },
    ],
  },
  'ce-1 chorus': {
    ref: 'Boss CE-1 Chorus Ensemble (1976)',
    character: 'O primeiro chorus analógico da história: pré-amp quente com modos Chorus largo e Vibrato profundo.',
    presets: [
      { name: 'Clean 80s Lush', values: { mode: 0, rateHz: 0.55, depth: 62, preamp: 35, mix: 52 } },
      { name: 'Pré Quente + Ch', values: { mode: 0, rateHz: 0.85, depth: 74, preamp: 68, mix: 58 } },
      { name: 'CE-1 Vibrato', values: { mode: 1, rateHz: 4.2, depth: 68, preamp: 45, mix: 88 } },
    ],
  },
  'optical uni-vibe': {
    ref: 'Shin-Ei Optical Uni-Vibe (1968)',
    character: 'Phaser óptico de 4 estágios assimétricos (Hendrix / Gilmour) com pulsar orgânico (Throb) e modos Chorus/Vibrato.',
    presets: [
      { name: 'Breathe Slow', values: { mode: 0, rateHz: 1.4, intensity: 72, throb: 62, volume: 72 } },
      { name: 'Hendrix Pulse', values: { mode: 0, rateHz: 3.6, intensity: 86, throb: 78, volume: 74 } },
      { name: 'Optical Vibrato', values: { mode: 1, rateHz: 4.8, intensity: 76, throb: 55, volume: 72 } },
    ],
  },
  'harmonic trem': {
    ref: 'Fender Brownface Harmonic Tremolo',
    character: 'Tremolo clássico em 3 topologias: Harmonic (graves e agudos em antifase estilo Brownface), Opto e Bias.',
    presets: [
      { name: 'Brownface Warm', values: { mode: 0, rateHz: 3.2, depth: 68, stereo: 72, level: 104 } },
      { name: 'Blackface Opto', values: { mode: 1, rateHz: 4.6, depth: 74, stereo: 35, level: 104 } },
      { name: 'Tweed Bias Pulse', values: { mode: 2, rateHz: 5.8, depth: 82, stereo: 50, level: 105 } },
    ],
  },
  'phase 90 script': {
    ref: 'MXR Phase 90 (Script 74 / Block Logo)',
    character: 'Phaser analógico de 4 estágios: Script 74 suave e líquido ou Block com ressonância mais pronunciada.',
    presets: [
      { name: 'Script 74 Slow', values: { rateHz: 0.65, logo: 0, depth: 78, mix: 52 } },
      { name: 'EVH Sweep', values: { rateHz: 1.35, logo: 0, depth: 86, mix: 58 } },
      { name: 'Block Chewy', values: { rateHz: 2.4, logo: 1, depth: 92, mix: 64 } },
    ],
  },
  'cali76 fet comp': {
    ref: 'Origin Effects Cali76 (1176 FET Comp)',
    character: 'Compressor FET ultrarrápido estilo 1176 com Dry Blend paralelo (mantém o ataque natural!) e modo All-Btn.',
    presets: [
      { name: 'Country Snap', values: { 'in/comp': 54, out: 62, dryblend: 35, ratio: 1, attack: 3.5, release: 160 } },
      { name: 'Parallel Clean', values: { 'in/comp': 66, out: 64, dryblend: 55, ratio: 1, attack: 6.0, release: 240 } },
      { name: 'All-Btn Sustain', values: { 'in/comp': 78, out: 60, dryblend: 20, ratio: 3, attack: 0.8, release: 120 } },
    ],
  },
  'la-2a opto comp': {
    ref: 'Teletronix LA-2A Optical Leveler',
    character: 'Compressor óptico T4B musical de 2 estágios de release: nivela acordes e solos com calor valvulado sem achatar.',
    presets: [
      { name: 'Clean Suave', values: { peakred: 42, gain: 58, mode: 0, blend: 75, warmth: 45 } },
      { name: 'Lead Nivelado', values: { peakred: 64, gain: 64, mode: 0, blend: 90, warmth: 62 } },
      { name: 'Limitador Quente', values: { peakred: 76, gain: 62, mode: 1, blend: 100, warmth: 75 } },
    ],
  },
  'nobels odr-1x': {
    ref: 'Nobels ODR-1X Nashville Natural OD',
    character: 'Overdrive gordo de Nashville com controle Spectrum ativo (graves + presença) e Bass Cut variável.',
    presets: [
      { name: 'Nashville Warm', values: { drive: 48, spectrum: 56, level: 64, basscut: 20, gainmode: 0 } },
      { name: 'Humbucker Tight', values: { drive: 60, spectrum: 64, level: 62, basscut: 58, gainmode: 0 } },
      { name: 'High-Gain Lead', values: { drive: 74, spectrum: 62, level: 60, basscut: 42, gainmode: 1 } },
    ],
  },
  'grid slammer': {
    ref: 'Mesa/Boogie Grid Slammer Overdrive',
    character: 'Overdrive de médios agressivos e controle Tight para deixar riffs e solos firmes e definidos.',
    presets: [
      { name: 'Boost de Amp', values: { gain: 24, tone: 62, level: 78, tight: 68 } },
      { name: 'Crunch Médios', values: { gain: 58, tone: 58, level: 64, tight: 55 } },
      { name: 'Solo Cortante', values: { gain: 78, tone: 64, level: 68, tight: 72 } },
    ],
  },
  'gold centaur': {
    ref: 'Klon Centaur Professional Overdrive',
    character: 'O lendário clean-blend de germânio: mistura sinal limpo cristalino com saturação cremosa de médios.',
    presets: [
      { name: 'Clean Sweetener', values: { gain: 22, treble: 58, output: 72 } },
      { name: 'Klon Clássico', values: { gain: 54, treble: 60, output: 64 } },
      { name: 'Lead Cremoso', values: { gain: 82, treble: 56, output: 62 } },
    ],
  },
  'sweet honey od': {
    ref: 'Mad Professor Sweet Honey Overdrive',
    character: 'Overdrive super responsivo ao toque (Focus ajusta sensibilidade dinâmica e brilho de baixa compressão).',
    presets: [
      { name: 'Touch Clean', values: { drive: 32, focus: 55, volume: 68 } },
      { name: 'Blues Dinâmico', values: { drive: 58, focus: 64, volume: 64 } },
      { name: 'Crunch Quente', values: { drive: 82, focus: 42, volume: 62 } },
    ],
  },
  'metal zone pro': {
    ref: 'Boss MT-2 Metal Zone (Parametric Mid)',
    character: 'High-gain extremo com EQ semiparamétrico de médios (Mid + Mid Freq) para ir do thrash cavado ao lead moderno.',
    presets: [
      { name: 'Thrash Scoop', values: { dist: 78, level: 62, high: 5, low: 6, mid: -7, midfreq: 780 } },
      { name: 'Modern Tight', values: { dist: 84, level: 62, high: 4, low: 3, mid: 2, midfreq: 1450 } },
      { name: 'Lead Pesado', values: { dist: 88, level: 66, high: 3, low: 4, mid: 5, midfreq: 1100 } },
    ],
  },
  '10-band eq': {
    ref: 'MXR M108S 10-Band Graphic EQ',
    character: 'Equalizador gráfico de 10 bandas reais calibradas (31 Hz a 16 kHz) com Level independente de ±12 dB.',
    presets: [
      { name: 'Destaque Solo', values: { '62hz': -2, '125hz': -1, '500hz': 2, '1khz': 4, '2khz': 3, '4khz': 2, level: 2.5 } },
      { name: 'V-Scoop Metal', values: { '62hz': 4, '125hz': 3, '500hz': -4, '1khz': -5, '4khz': 4, '8khz': 3, level: 0 } },
      { name: 'Corte de Lama', values: { '31hz': -6, '62hz': -3, '250hz': -3.5, '2khz': 2, '4khz': 2.5, level: 0.5 } },
    ],
  },
  'drop tune': {
    ref: 'DigiTech Drop (Polyphonic Drop Tune)',
    character: 'Afinação polifônica instantânea de -1 semitom até -1 oitava (com modo Octave+Dry) sem trocar de guitarra.',
    presets: [
      { name: 'Meio Tom (Eb)', values: { drop: 0, feel: 0, tone: 9000, level: 100 } },
      { name: '1 Tom (D Std)', values: { drop: 1, feel: 0, tone: 8500, level: 100 } },
      { name: 'Octave + Dry', values: { drop: 8, feel: 1, tone: 7200, level: 105 } },
    ],
  },
  'freeze pad': {
    ref: 'EHX Freeze / Gamechanger Plus Pedal',
    character: 'Congela qualquer nota ou acorde num pad infinito suave com ataque/release configuráveis e modo Auto ou Hold.',
    presets: [
      { name: 'Pad Infinito', values: { hold: 1, mode: 0, attackMs: 260, release: 650, tone: 4200, padlvl: 74, drylvl: 95 } },
      { name: 'Auto Drone', values: { hold: 0, mode: 1, attackMs: 420, release: 900, tone: 3400, padlvl: 68, drylvl: 95 } },
      { name: 'Sustain Quente', values: { hold: 1, mode: 0, attackMs: 140, release: 450, tone: 2800, padlvl: 80, drylvl: 90 } },
    ],
  },
  'freqout fdbk': {
    ref: 'DigiTech FreqOut Natural Feedbacker',
    character: 'Gera feedback harmônico natural em qualquer volume (Sub, 1st, 2nd, 3rd, 5th ou Natural) com tempo de entrada ajustável.',
    presets: [
      { name: 'Feedback Natural', values: { type: 5, onset: 420, gain: 68, dry: 1, tone: 5400 } },
      { name: 'Oitava Alta', values: { type: 2, onset: 320, gain: 74, dry: 1, tone: 6200 } },
      { name: 'Sub Sustain', values: { type: 0, onset: 480, gain: 72, dry: 1, tone: 3200 } },
    ],
  },
  'sl-2 slicer': {
    ref: 'Boss SL-2 Slicer (Rhythmic Tremolo)',
    character: 'Fatiador rítmico estéreo com 10 padrões sincronizáveis por BPM, Duty cycle, Attack e 3 modos de panorama estéreo.',
    presets: [
      { name: 'Pulso 16th', values: { pattern: 0, tempo: 120, duty: 52, attack: 6, stereo: 1, mix: 85 } },
      { name: 'Groove Syncopado', values: { pattern: 4, tempo: 118, duty: 46, attack: 8, stereo: 2, mix: 90 } },
      { name: 'Trance Gate', values: { pattern: 7, tempo: 128, duty: 38, attack: 3, stereo: 2, mix: 95 } },
    ],
  },
  'slow gear swell': {
    ref: 'Boss SG-1 Slow Gear (Auto-Swell)',
    character: 'Remove o ataque da palhetada automaticamente para criar efeitos de violino/swell sem precisar usar pedal de volume.',
    presets: [
      { name: 'Violino Suave', values: { attackMs: 360, sens: 62, curve: 0, mix: 100, level: 105 } },
      { name: 'Pad Lento', values: { attackMs: 780, sens: 68, curve: 1, mix: 100, level: 110 } },
      { name: 'Swell Rápido', values: { attackMs: 180, sens: 58, curve: 0, mix: 95, level: 102 } },
    ],
  },
  'smart hps': {
    ref: 'Intelligent Diatonic Pitch Harmonizer',
    character: 'Harmonizador inteligente por tonalidade e escala (Maior/Menor/Pentatônica) que dobra solos em 3ª, 5ª ou oitavas.',
    presets: [
      { name: 'Duetos em 3ª (C)', values: { key: 0, scale: 0, harmony: 2, mix: 44, tone: 6800, level: 102 } },
      { name: 'Twin Lead Am', values: { key: 9, scale: 1, harmony: 2, mix: 48, tone: 6400, level: 104 } },
      { name: 'Power 5ª', values: { key: 4, scale: 1, harmony: 4, mix: 45, tone: 7200, level: 104 } },
    ],
  },
  'whammy pitch': {
    ref: 'DigiTech Whammy / Expressive Pitch',
    character: 'Pitch shifter expressivo contínuo (±2 oitavas) para bends radicais, mergulhos e oitavas.',
    presets: [
      { name: '+1 Oitava', values: { pedal: 100, target: 12, mix: 52, tone: 8200, level: 102 } },
      { name: 'Dive -1 Oct', values: { pedal: 100, target: -12, mix: 100, tone: 6800, level: 104 } },
      { name: '+2 Oct Solo', values: { pedal: 100, target: 24, mix: 58, tone: 7600, level: 102 } },
    ],
  },
  'poly guitar synth': {
    ref: 'Boss SY-1 / EHX Synth9 Poly Synth',
    character: 'Sintetizador polifônico para guitarra em 5 vozes (Lead, Organ, Strings, Pad, Bass) com filtro ressonante e envelope.',
    presets: [
      { name: '80s Analog Lead', values: { voice: 0, filter: 3200, resonance: 3.6, envdepth: 68, direct: 25, synth: 85 } },
      { name: 'Lush Strings', values: { voice: 2, filter: 4200, resonance: 2.0, envdepth: 45, direct: 35, synth: 82 } },
      { name: 'B3 Organ Blend', values: { voice: 1, filter: 5000, resonance: 1.5, envdepth: 20, direct: 45, synth: 78 } },
    ],
  },
  'vent rotary 122': {
    ref: 'Neo Ventilator / Strymon Lex (Leslie 122)',
    character: 'Simulação de caixa giratória Leslie 122 de dois rotores com aceleração real, saturação valvulada e distância de microfone.',
    presets: [
      { name: 'Chorale Lento', values: { speed: 0, fasthz: 6.2, accel: 55, drive: 34, distance: 45, horn: 56, mix: 92 } },
      { name: 'Tremolo Rápido', values: { speed: 1, fasthz: 6.8, accel: 50, drive: 48, distance: 40, horn: 62, mix: 95 } },
      { name: 'Rock Overdrive', values: { speed: 1, fasthz: 7.4, accel: 65, drive: 72, distance: 32, horn: 58, mix: 95 } },
    ],
  },
  'leslie rotary': {
    ref: 'Vintage Horn + Drum Rotary Speaker',
    character: 'Caixa rotatória clássica com balanço de corneta/tambor e drive quente.',
    presets: [
      { name: 'Slow Swirl', values: { speed: 24, drive: 28, hornbal: 54, depth: 72, mix: 88 } },
      { name: 'Fast Leslie', values: { speed: 78, drive: 44, hornbal: 60, depth: 82, mix: 92 } },
      { name: 'Dirty Organ', values: { speed: 68, drive: 74, hornbal: 52, depth: 78, mix: 94 } },
    ],
  },
  'lo-fi vinyl warp': {
    ref: 'Chase Bliss Warped Vinyl / Lo-Fi Junky',
    character: 'Textura lo-fi de vinil e fita gasta com oscilação de pitch (Warp), compressão vintage e chiado/estalinhos sutis.',
    presets: [
      { name: 'Indie Warm Tape', values: { warp: 38, rateHz: 1.2, comp: 45, tone: 48, vinyl: 22, mix: 68 } },
      { name: 'Disco Antigo', values: { warp: 58, rateHz: 0.75, comp: 68, tone: 32, vinyl: 62, mix: 86 } },
      { name: 'Warped Vibrato', values: { warp: 76, rateHz: 2.4, comp: 52, tone: 44, vinyl: 30, mix: 88 } },
    ],
  },
  'mimiq doubler': {
    ref: 'TC Electronic Mimiq Stereo Doubler',
    character: 'Simula 1 a 3 guitarras dobradas em estúdio com micro-variações humanas de tempo e afinação (Tightness + Spread).',
    presets: [
      { name: 'Double Tight', values: { tightness: 76, dubs: 0, effect: 72, dry: 85, spread: 88 } },
      { name: 'Parede de Riffs', values: { tightness: 64, dubs: 1, effect: 82, dry: 85, spread: 100 } },
      { name: '3 Dubs Solto', values: { tightness: 42, dubs: 2, effect: 86, dry: 80, spread: 100 } },
    ],
  },
  'rev/gate verb': {
    ref: 'Alesis Midiverb / Boss RV-500 Rev & Gated',
    character: 'Reverb icônico dos anos 80 com modos Reverse, Gated (corte seco de caixa/riff) e Bloom.',
    presets: [
      { name: 'Shoegaze Reverse', values: { mode: 0, timeMs: 420, predelay: 18, tone: 5400, mix: 54, level: 105 } },
      { name: '80s Gated Punch', values: { mode: 1, timeMs: 280, predelay: 12, tone: 6200, mix: 46, level: 105 } },
      { name: 'Ambient Bloom', values: { mode: 2, timeMs: 580, predelay: 32, tone: 4800, mix: 52, level: 105 } },
    ],
  },
  'chrome wah': {
    ref: 'Vox V847 / CryBaby Chrome Inductor Wah',
    character: 'Wah clássico de indutor com controle contínuo do pedal, pico vocal (Peak) e ajuste de faixa (Range).',
    presets: [
      { name: 'Cocked Wah Solo', values: { pedal: 58, peak: 6.5, range: 55, mix: 90, level: 100 } },
      { name: 'Grave Vocal', values: { pedal: 28, peak: 5.5, range: 42, mix: 95, level: 100 } },
      { name: 'Brilho Funk', values: { pedal: 76, peak: 7.8, range: 72, mix: 95, level: 100 } },
    ],
  },
  'hd studio hall': {
    ref: 'Lexicon / Studio HD Concert Hall',
    character: 'Hall estéreo de alta definição com controles independentes de cauda grave, amortecimento agudo e pré-delay.',
    presets: [
      { name: 'Sala Média', values: { predelay: 18, decay: 2.2, lowdecay: 1.8, hidamp: 5800, tone: 7600, mix: 32, level: 102 } },
      { name: 'Concert Hall', values: { predelay: 32, decay: 4.4, lowdecay: 3.6, hidamp: 5200, tone: 6800, mix: 42, level: 104 } },
      { name: 'Catedral Lush', values: { predelay: 48, decay: 8.5, lowdecay: 6.5, hidamp: 4400, tone: 6200, mix: 52, level: 105 } },
    ],
  },
  'zita studio hall': {
    ref: 'Zita-Rev1 FDN Studio Hall',
    character: 'Reverb FDN estéreo ultra-denso e limpo de estúdio com decaimento independente para graves e médios.',
    presets: [
      { name: 'Studio Room', values: { predelay: 16, lowdecay: 1.8, middecay: 1.6, hfdamp: 6200, mix: 28 } },
      { name: 'Lush Hall', values: { predelay: 28, lowdecay: 4.2, middecay: 3.8, hfdamp: 5400, mix: 40 } },
      { name: 'Big Ambient', values: { predelay: 45, lowdecay: 8.5, middecay: 7.5, hfdamp: 4200, mix: 54 } },
    ],
  },
  'jpverb ambient': {
    ref: 'JPverb Lush Modulated Ambient Hall',
    character: 'Reverb algorítmico ambiental modulado de cauda longa e aveludada para timbres espaçosos e worship.',
    presets: [
      { name: 'Ambient Suave', values: { decay: 4.2, size: 1.4, damp: 45, diffusion: 0.72, moddepth: 0.35, rateHz: 0.8, mix: 38 } },
      { name: 'Worship Wide', values: { decay: 7.5, size: 1.9, damp: 38, diffusion: 0.82, moddepth: 0.55, rateHz: 0.6, mix: 48 } },
      { name: 'Pad Infinito', values: { decay: 14.0, size: 2.5, damp: 30, diffusion: 0.90, moddepth: 0.65, rateHz: 0.45, mix: 58 } },
    ],
  },
  'greyhole space': {
    ref: 'Greyhole Diffused Delay-Reverb',
    character: 'Híbrido espacial de delay difuso e reverb profundo com modulação etérea.',
    presets: [
      { name: 'Echo Verb', values: { delay: 0.35, feedback: 46, diffusion: 0.62, size: 1.2, damp: 35, moddepth: 0.25, rateHz: 0.7, mix: 40 } },
      { name: 'Deep Space', values: { delay: 0.55, feedback: 68, diffusion: 0.80, size: 1.8, damp: 30, moddepth: 0.45, rateHz: 0.5, mix: 50 } },
      { name: 'Nebula Wash', values: { delay: 0.85, feedback: 82, diffusion: 0.90, size: 2.4, damp: 24, moddepth: 0.65, rateHz: 0.4, mix: 58 } },
    ],
  },
};

// ---------------------------------------------------------------------------
// Category fallbacks (ensures community / future custom .elf modules always work)
// ---------------------------------------------------------------------------
const BY_MENU: Record<number, GearGuide> = {
  0: {
    ref: 'Processador de Dinâmica / Boost',
    character: 'Controla picos, sustentação e ruído mantendo a resposta natural do instrumento.',
    presets: [
      { name: 'Sutil', values: { gain: 30, threshold: 30, attack: 50, volume: 62, mix: 65 } },
      { name: 'Presente', values: { gain: 58, threshold: 50, attack: 35, volume: 66, mix: 85 } },
      { name: 'Intenso', values: { gain: 78, threshold: 68, attack: 25, volume: 70, mix: 95 } },
    ],
  },
  1: {
    ref: 'Efeito Especial / Pitch / Filtro',
    character: 'Expande o timbre da guitarra com filtros, oitavas, harmonias ou texturas criativas.',
    presets: [
      { name: 'Sutil', values: { mix: 35, depth: 40, rate: 30, tone: 55, volume: 64 } },
      { name: 'Equilibrado', values: { mix: 55, depth: 60, rate: 48, tone: 58, volume: 64 } },
      { name: 'Intenso', values: { mix: 80, depth: 82, rate: 68, tone: 64, volume: 66 } },
    ],
  },
  2: {
    ref: 'Pedal de Wah / Filtro Dinâmico',
    character: 'Realça frequências vocais com varredura expressiva para funk, groove e solos.',
    presets: [
      { name: 'Vocal Médio', values: { range: 62, q: 60, position: 48, sense: 64, mix: 90, volume: 68 } },
      { name: 'Funk Aberto', values: { range: 76, q: 66, position: 64, sense: 72, mix: 95, volume: 68 } },
      { name: 'Lead Intenso', values: { range: 84, q: 72, position: 54, sense: 76, mix: 95, volume: 70 } },
    ],
  },
  3: {
    ref: 'Pedal de Overdrive / Distorção',
    character: 'Adiciona saturação harmônica e compressão musical para bases encorpadas ou solos.',
    presets: [
      { name: 'Boost / Edge', values: { gain: 24, tone: 56, volume: 74 } },
      { name: 'Crunch Base', values: { gain: 56, tone: 55, volume: 62 } },
      { name: 'Lead Cheio', values: { gain: 80, tone: 60, volume: 64 } },
    ],
  },
  4: {
    ref: 'Amplificador Modelado',
    character: 'Pré-amplificador e estágio de potência com resposta dinâmica ao toque.',
    presets: [
      { name: 'Clean / Edge', values: { gain: 34, bass: 52, mid: 56, treble: 60, presence: 56, volume: 66 } },
      { name: 'Crunch Rock', values: { gain: 62, bass: 54, mid: 62, treble: 62, presence: 58, volume: 60 } },
      { name: 'High-Gain Lead', values: { gain: 80, bass: 52, mid: 66, treble: 62, presence: 60, volume: 62 } },
    ],
  },
  7: {
    ref: 'Equalizador Gráfico / Paramétrico',
    character: 'Ajusta o equilíbrio de graves, médios e agudos para encaixar o timbre na mix.',
    presets: [
      { name: 'Destaque Solo', values: { eqLow: 46, eqMid: 68, eqHigh: 56, volume: 56 } },
      { name: 'Corte de Lama', values: { eqLow: 36, eqMid: 54, eqHigh: 58, volume: 52 } },
      { name: 'Brilho Estúdio', values: { eqLow: 48, eqMid: 50, eqHigh: 66, volume: 54 } },
    ],
  },
  8: {
    ref: 'Modulação Analógica / Estéreo',
    character: 'Cria movimento, largura estéreo e textura clássica sobre o timbre base.',
    presets: [
      { name: 'Sutil', values: { rate: 26, rateHz: 0.7, depth: 46, mix: 44 } },
      { name: 'Clássico', values: { rate: 40, rateHz: 1.4, depth: 66, mix: 56 } },
      { name: 'Profundo', values: { rate: 64, rateHz: 3.2, depth: 82, mix: 68 } },
    ],
  },
  9: {
    ref: 'Delay / Eco de Estúdio',
    character: 'Adiciona profundidade espacial e repetições rítmicas ao timbre.',
    presets: [
      { name: 'Slapback', values: { time: 20, timeMs: 120, feedback: 18, mix: 28 } },
      { name: 'Solo Espacial', values: { time: 48, timeMs: 420, feedback: 38, mix: 34 } },
      { name: 'Ambient Longo', values: { time: 68, timeMs: 620, feedback: 60, mix: 46 } },
    ],
  },
  10: {
    ref: 'Reverb / Ambiência',
    character: 'Recria reflexões acústicas naturais de salas, placas e grandes espaços.',
    presets: [
      { name: 'Sala Curta', values: { time: 28, decaySec: 1.5, mix: 22 } },
      { name: 'Hall Médio', values: { time: 52, decaySec: 3.4, mix: 34 } },
      { name: 'Ambient Longo', values: { time: 82, decaySec: 7.5, mix: 52 } },
    ],
  },
  12: {
    ref: 'FX Loop Externo',
    character: 'Insere pedais externos na cadeia com controle de envio, retorno e mix.',
    presets: [
      { name: 'Série 100%', values: { send: 50, ret: 50, mix: 100 } },
      { name: 'Paralelo 50%', values: { send: 50, ret: 50, mix: 50 } },
      { name: 'Boost Retorno', values: { send: 50, ret: 70, mix: 100 } },
    ],
  },
  15: {
    ref: 'Utilitário de Volume / Sinal',
    character: 'Controle limpo de ganho e largura estéreo para balancear presets e cenas.',
    presets: [
      { name: 'Base', values: { volume: 72, width: 100 } },
      { name: 'Nominal', values: { volume: 86, width: 100 } },
      { name: 'Solo', values: { volume: 100, width: 120 } },
    ],
  },
};

/**
 * Look up the reference guide & 3 personalized suggestions for a block.
 * Returns null for Cab (5), User IR (6), and User Captures / Clone / NAM (11).
 */
export function getGearGuide(menu: number, name: string): GearGuide | null {
  if (menu === 5 || menu === 6 || menu === 11) return null;
  const key = name.trim().toLowerCase();
  const direct = BY_NAME[`${menu}:${key}`] ?? BY_NAME[key];
  if (direct) return direct;
  if (/swell|slow\s*gear/.test(key)) return BY_NAME['auto swell'];
  if (/tape.*delay|tape.*echo/.test(key)) return BY_NAME['tape delay s'];
  if (/digital.*delay/.test(key)) return BY_NAME['digital delay s'];
  if (/stereolizer|stereo\s*wid/.test(key)) return BY_NAME['classic stereolizer'];
  if (menu === 10 && /spring/.test(key)) return BY_NAME['tube spring'];
  if (menu === 10 && /shimmer/.test(key)) return BY_NAME['shimmer'];
  if (menu === 10 && /plate/.test(key)) return BY_NAME['plate'];
  if (menu === 10 && /hall/.test(key)) return BY_NAME['hall'];
  if (menu === 3 && /fuzz/.test(key)) return BY_NAME['fuzz cream'];
  if ((menu === 0 || menu === 3) && /boost/.test(key)) return BY_NAME['m-boost'];
  return BY_MENU[menu] ?? null;
}
