// 100% original procedural hardware visual themes for WaveOD Studio's Realistic Pedalboard mode.
// Maps every QME-200 / WaveOD / Boutique Pro block (menu + model name) to iconic, recognizable
// hardware aesthetics: enclosure silhouettes/motifs, amp tolex & grilles, knob styles, and pilot lamps.

import { menuInfo } from './menus';

export type GearForm = 'amp' | 'cab' | 'stomp' | 'eq' | 'wah' | 'nam' | 'loop';
export type KnobStyle =
  | 'marshall'
  | 'fender'
  | 'chicken'
  | 'boss'
  | 'mxr'
  | 'chrome'
  | 'cream'
  | 'oxblood'
  | 'modern';
export type FaceStyle =
  | 'gold'
  | 'blackface'
  | 'tweed'
  | 'diamond'
  | 'silver'
  | 'orange'
  | 'vox'
  | 'dark'
  | 'painted';
export type GrilleStyle = 'black' | 'wheat' | 'salt' | 'vox' | 'silver' | 'oxblood';
export type CabLayout = '4x12' | '2x12' | '1x12' | '4x10' | '2x10' | '1x15';
export type GearMotif =
  | 'boss'
  | 'screamer'
  | 'centaur'
  | 'muff'
  | 'fuzzface'
  | 'rat'
  | 'mxr'
  | 'plexi-pedal'
  | 'tape'
  | 'boutique'
  | 'marshall'
  | 'fender'
  | 'tweed'
  | 'vox'
  | 'mesa'
  | 'orange'
  | 'soldano'
  | 'svt';

export interface GearTheme {
  form: GearForm;
  motif: GearMotif;
  /** primary chassis/enclosure color (top -> bottom gradient) */
  bodyTop: string;
  bodyBot: string;
  /** border/bevel highlight */
  edge: string;
  /** faceplate style (especially for amps & rack/NAM) */
  face: FaceStyle;
  /** faceplate background (for amps/stomp panels) */
  panelBg: string;
  /** silkscreen ink & primary text on faceplate */
  ink: string;
  /** secondary muted silkscreen ink */
  inkDim: string;
  /** accent trim / indicator color */
  accent: string;
  /** status LED / jewel pilot lamp glow color */
  led: string;
  /** physical knob cap style */
  knob: KnobStyle;
  /** grille cloth pattern for amps & cabs */
  grille: GrilleStyle;
  /** speaker grid layout for cabinets */
  cabLayout: CabLayout;
  /** optional metallic sheen intensity */
  metallic?: boolean;
  /** number of decorative mini knobs on the chain thumbnail */
  miniKnobs: number;
}

const DEFAULT_AMP: GearTheme = {
  form: 'amp',
  motif: 'marshall',
  bodyTop: '#232220',
  bodyBot: '#11100f',
  edge: '#423f3a',
  face: 'gold',
  panelBg: 'linear-gradient(180deg, #e5c675 0%, #bd9540 55%, #997428 100%)',
  ink: '#181207',
  inkDim: '#4d3a13',
  accent: '#f0ce77',
  led: '#ff3b30',
  knob: 'marshall',
  grille: 'salt',
  cabLayout: '4x12',
  miniKnobs: 6,
};

function parseCabLayout(name: string): CabLayout {
  const n = name.toLowerCase();
  if (n.includes('4x12')) return '4x12';
  if (n.includes('4x10')) return '4x10';
  if (n.includes('2x12')) return '2x12';
  if (n.includes('2x10')) return '2x10';
  if (n.includes('1x15')) return '1x15';
  return '1x12';
}

function ampTheme(name: string): GearTheme {
  const n = name.toLowerCase();

  // Vox Bass before generic Vox so it gets vintage Vox diamond + bass vibe
  if (/brit|plexi|slp|800|900|flyman|watt/.test(n)) {
    const hbe = /flyman|900/.test(n);
    return {
      ...DEFAULT_AMP,
      motif: 'marshall',
      face: 'gold',
      panelBg: hbe
        ? 'linear-gradient(180deg, #dfc06e 0%, #b58d38 52%, #8c6922 100%)'
        : 'linear-gradient(180deg, #ebd084 0%, #c49c45 54%, #9e782b 100%)',
      ink: '#171106',
      inkDim: '#4b3811',
      accent: '#f5d57f',
      led: '#ff3328',
      knob: 'marshall',
      grille: /45|slp|plexi|50/.test(n) ? 'wheat' : 'salt',
      miniKnobs: 6,
    };
  }

  // Tweed / Bassman / Deluxe Tweed / Supro
  if (/twd|tweed|b-man|bman|supero/.test(n)) {
    const supro = /supero/.test(n);
    return {
      ...DEFAULT_AMP,
      motif: 'tweed',
      bodyTop: supro ? '#25436b' : '#d4a454',
      bodyBot: supro ? '#142640' : '#9c6f27',
      edge: supro ? '#4b74ab' : '#ecc578',
      face: supro ? 'silver' : 'tweed',
      panelBg: 'linear-gradient(180deg, #dfe3e8 0%, #b2b8c0 55%, #8f969f 100%)',
      ink: '#16181c',
      inkDim: '#454a52',
      accent: supro ? '#7cc4ff' : '#f0c878',
      led: '#ff4429',
      knob: 'chicken',
      grille: supro ? 'silver' : 'oxblood',
      miniKnobs: /twd|supero 2 cl/.test(n) ? 3 : 5,
    };
  }

  // Vox AC15 / AC30 / Voks Bass / Dr. Z (Doctor)
  if (/voks|vox|ac15|ac30|doctor/.test(n)) {
    const drz = /doctor/.test(n);
    return {
      ...DEFAULT_AMP,
      motif: 'vox',
      bodyTop: drz ? '#7a1f24' : '#261f1e',
      bodyBot: drz ? '#471013' : '#14100f',
      edge: drz ? '#ad373e' : '#5e4238',
      face: 'vox',
      panelBg: drz
        ? 'linear-gradient(180deg, #24262b 0%, #141519 100%)'
        : 'linear-gradient(180deg, #6b272c 0%, #45161a 100%)',
      ink: '#f7e8ca',
      inkDim: '#cbb086',
      accent: '#e8b468',
      led: '#ff3b30',
      knob: 'chicken',
      grille: drz ? 'salt' : 'vox',
      miniKnobs: 5,
    };
  }

  // Fender Blackface / Twin / Deluxe / Dumble (Superb) / Mesa Lone Star (Calif Star)
  if (/dark|deluxe|double|twin|vibra|silver|superb|calif star/.test(n)) {
    const dumble = /superb/.test(n);
    const lonestar = /calif star/.test(n);
    return {
      ...DEFAULT_AMP,
      motif: 'fender',
      bodyTop: lonestar ? '#2c3d59' : dumble ? '#2b2622' : '#202226',
      bodyBot: lonestar ? '#182233' : dumble ? '#171412' : '#101215',
      edge: lonestar ? '#4f6b99' : dumble ? '#52473d' : '#40454f',
      face: lonestar ? 'silver' : 'blackface',
      panelBg: lonestar
        ? 'linear-gradient(180deg, #ded7c8 0%, #b8ae99 100%)'
        : 'linear-gradient(180deg, #1d2024 0%, #0d0f12 100%)',
      ink: lonestar ? '#1e1912' : '#f2f5fa',
      inkDim: lonestar ? '#594e3f' : '#949ead',
      accent: lonestar ? '#d99b38' : dumble ? '#eab308' : '#7dd3fc',
      led: lonestar ? '#f59e0b' : '#ff3328',
      knob: lonestar ? 'cream' : 'fender',
      grille: lonestar ? 'wheat' : 'silver',
      miniKnobs: 6,
    };
  }

  // Mesa Dual Rectifier / Mark IIC+ / Mark IV / ENGL / Diezel / Framus Dragon
  if (/calif|dual|iic|iv |eng|dizzy|power|dragon/.test(n)) {
    const mark = /iic|iv /.test(n);
    const diezel = /dizzy/.test(n);
    const engl = /eng/.test(n);
    return {
      ...DEFAULT_AMP,
      motif: 'mesa',
      bodyTop: '#1d1f24',
      bodyBot: '#0e1013',
      edge: '#4d525e',
      face: mark ? 'blackface' : 'diamond',
      panelBg: mark
        ? 'linear-gradient(180deg, #1e2126 0%, #101216 100%)'
        : 'linear-gradient(180deg, #434852 0%, #272b33 52%, #191c22 100%)',
      ink: '#f4f6fb',
      inkDim: '#a3acb9',
      accent: diezel ? '#60a5fa' : engl ? '#ef4444' : '#fb923c',
      led: diezel ? '#3b82f6' : '#ff2929',
      knob: mark ? 'fender' : 'chrome',
      grille: 'black',
      miniKnobs: 6,
    };
  }

  // Orange Rockerverb (Tanger)
  if (/juice|tanger|orange/.test(n)) {
    return {
      ...DEFAULT_AMP,
      motif: 'orange',
      bodyTop: '#ea6c1e',
      bodyBot: '#b34809',
      edge: '#ff964f',
      face: 'orange',
      panelBg: 'linear-gradient(180deg, #fbf7ee 0%, #e4dac6 100%)',
      ink: '#1c1712',
      inkDim: '#5e5245',
      accent: '#ea6c1e',
      led: '#ff8c1a',
      knob: 'mxr',
      grille: 'wheat',
      miniKnobs: 5,
    };
  }

  // Roland JC-120
  if (/jazz/.test(n)) {
    return {
      ...DEFAULT_AMP,
      motif: 'fender',
      bodyTop: '#252930',
      bodyBot: '#14171c',
      edge: '#525968',
      face: 'silver',
      panelBg: 'linear-gradient(180deg, #cfd5de 0%, #9da6b3 100%)',
      ink: '#12161c',
      inkDim: '#3f4857',
      accent: '#38bdf8',
      led: '#ff3b30',
      knob: 'boss',
      grille: 'silver',
      miniKnobs: 5,
    };
  }

  // Soldano SLO-100 / Peavey 5150 (Halen) / Bogner Shiva & Ecstasy
  if (/sol|halen|bog|5150/.test(n)) {
    const bog = /bog/.test(n);
    const halen = /halen|5150/.test(n);
    return {
      ...DEFAULT_AMP,
      motif: 'soldano',
      bodyTop: '#212026',
      bodyBot: '#111015',
      edge: '#4f4b5c',
      face: bog ? 'dark' : 'silver',
      panelBg: bog
        ? 'linear-gradient(180deg, #2b2623 0%, #171412 100%)'
        : 'linear-gradient(180deg, #ccd1da 0%, #98a0ad 100%)',
      ink: bog ? '#f5ead6' : '#121418',
      inkDim: bog ? '#b5a489' : '#414652',
      accent: halen ? '#ef4444' : bog ? '#f59e0b' : '#c084fc',
      led: halen ? '#ff2e2e' : bog ? '#3b82f6' : '#a855f7',
      knob: bog ? 'chicken' : 'mxr',
      grille: bog ? 'wheat' : 'black',
      miniKnobs: 6,
    };
  }

  // Bass & Acoustic Preamps (Ampeg SVT, B-15 Flip-Top, Fender Bass, AC Preamp)
  if (/bass|svt|ft|ac preamp/.test(n)) {
    const ac = /ac preamp/.test(n);
    return {
      ...DEFAULT_AMP,
      motif: 'svt',
      bodyTop: ac ? '#3d2c1e' : '#1e242d',
      bodyBot: ac ? '#24180f' : '#10141a',
      edge: ac ? '#6e5038' : '#465468',
      face: ac ? 'gold' : 'silver',
      panelBg: ac
        ? 'linear-gradient(180deg, #2e241b 0%, #1c1510 100%)'
        : 'linear-gradient(180deg, #cfd6e0 0%, #9ca7b8 100%)',
      ink: ac ? '#f7ead6' : '#131821',
      inkDim: ac ? '#bfa888' : '#414d5e',
      accent: ac ? '#f5b041' : '#38bdf8',
      led: ac ? '#34d399' : '#38bdf8',
      knob: ac ? 'modern' : 'fender',
      grille: ac ? 'wheat' : 'silver',
      miniKnobs: 5,
    };
  }

  return DEFAULT_AMP;
}

function cabTheme(name: string, isIr: boolean): GearTheme {
  const n = name.toLowerCase();
  const cabLayout = parseCabLayout(name);
  let bodyTop = '#242321';
  let bodyBot = '#121110';
  let edge = '#45423d';
  let grille: GrilleStyle = 'black';
  let accent = '#e5c158';

  if (/twd|tweed|b-man|bman|chap|supero/.test(n)) {
    bodyTop = '#cc9c4e';
    bodyBot = '#916724';
    edge = '#e6c073';
    grille = 'oxblood';
    accent = '#f0ca78';
  } else if (/voks|vox|blue/.test(n)) {
    bodyTop = '#2b211e';
    bodyBot = '#16100e';
    edge = '#5e4236';
    grille = 'vox';
    accent = '#e3aa5f';
  } else if (/tanger|juice|orange/.test(n)) {
    bodyTop = '#e0661d';
    bodyBot = '#a64108';
    edge = '#f78d47';
    grille = 'wheat';
    accent = '#ff9c54';
  } else if (/dark|twin|prince|jazz|custom|dv |work|abass/.test(n)) {
    grille = 'silver';
    accent = '#7dd3fc';
  } else if (/brit|gn|green|td|md|ld|75|bk|halen|bog|sol/.test(n)) {
    grille = /gn|green|45|1x12/.test(n) ? 'wheat' : 'salt';
    accent = '#ebd07f';
  }

  return {
    form: 'cab',
    motif: 'marshall',
    bodyTop,
    bodyBot,
    edge,
    face: 'dark',
    panelBg: isIr
      ? 'linear-gradient(180deg, #242017 0%, #14120d 100%)'
      : 'linear-gradient(180deg, #1e1d1b 0%, #11100f 100%)',
    ink: '#f5f0e6',
    inkDim: '#a69f92',
    accent,
    led: isIr ? '#f5b041' : '#eab308',
    knob: 'modern',
    grille,
    cabLayout,
    miniKnobs: 0,
  };
}

function stomp(
  motif: GearMotif,
  bodyTop: string,
  bodyBot: string,
  edge: string,
  ink: string,
  inkDim: string,
  led: string,
  knob: KnobStyle,
  miniKnobs: number,
  accent?: string,
  panelBg?: string,
): GearTheme {
  return {
    form: 'stomp',
    motif,
    bodyTop,
    bodyBot,
    edge,
    face: 'painted',
    panelBg: panelBg ?? `linear-gradient(180deg, ${bodyTop} 0%, ${bodyBot} 100%)`,
    ink,
    inkDim,
    accent: accent ?? edge,
    led,
    knob,
    grille: 'black',
    cabLayout: '4x12',
    metallic: true,
    miniKnobs,
  };
}

function driveTheme(name: string): GearTheme {
  const n = name.toLowerCase();

  // Tube Screamer (TS808 / TS9 / Green Drive / Scream OD)
  if (/skream|green|scream/.test(n)) {
    return stomp('screamer', '#1ca858', '#0f6e36', '#4ade80', '#f4fff8', '#b9ebd0', '#ff3328', 'mxr', 3, '#6ee7b7');
  }
  // Klon Centaur (Warm OD / Gold Centaur) -> champagne cast gold + oxblood pointer knobs!
  if (/warm od|centaur/.test(n)) {
    return stomp(
      'centaur',
      '#dfc07c',
      '#ab8842',
      '#f5dd9d',
      '#3b1812',
      '#6b3828',
      '#ff3b30',
      'oxblood',
      3,
      '#7a1f1b',
      'linear-gradient(180deg, #e7cb8b 0%, #be9b52 100%)',
    );
  }
  // Boss SD-1 / ODB-3 (Super OD / Bass OD) -> iconic Boss yellow + black rubber stomp pad
  if (/super od|bass od/.test(n)) {
    return stomp('boss', '#eab318', '#b58409', '#fde047', '#1a1405', '#523f0d', '#ff2d20', 'boss', 3, '#1a1405');
  }
  // Boss DS-1 (JP Dist) -> iconic Boss tangerine orange!
  if (/jp dist/.test(n)) {
    return stomp('boss', '#ea681c', '#ad4409', '#fb923c', '#1a0d04', '#572a0c', '#ff2919', 'boss', 3, '#fff7ed');
  }
  // Boss BD-2 (Blues OD / BD-2 Blues Drv) -> deep metallic royal blue Boss stomp
  if (/blues/.test(n)) {
    return stomp('boss', '#2052ab', '#123270', '#60a5fa', '#f2f7ff', '#adc9f7', '#ff3328', 'boss', 3, '#facc15');
  }
  // Boss MT-2 (Metal Zone Pro) -> matte charcoal Boss pedal with orange lettering
  if (/metal zone/.test(n)) {
    return stomp('boss', '#26282e', '#14161a', '#525866', '#ff8533', '#b5bac7', '#ff2d20', 'boss', 4, '#ff7b24');
  }
  // Big Muff (Fuzz Cream / Dark Muff / Op-Amp Muff) -> brushed silver steel + crimson/black silkscreen!
  if (/fuzz cream|muff/.test(n)) {
    const opamp = /op-amp/.test(n);
    return stomp(
      'muff',
      opamp ? '#d9621f' : '#d6dce5',
      opamp ? '#993d0b' : '#9aa3b2',
      opamp ? '#fb923c' : '#f1f5f9',
      opamp ? '#fff7ed' : '#18181b',
      opamp ? '#fed7aa' : '#52525b',
      '#ff2a2a',
      'mxr',
      3,
      opamp ? '#fde047' : '#dc2626',
    );
  }
  // Fuzz Face / Tone Bender (Red Fuzz / Round Fuzz / Vintage FuzzFace / Solar Fuzz)
  if (/red fuzz|round fuzz|fuzzface|solar fuzz/.test(n)) {
    const solar = /solar/.test(n);
    return stomp(
      'fuzzface',
      solar ? '#52565e' : '#c8232c',
      solar ? '#2b2e34' : '#821117',
      solar ? '#8e95a3' : '#f87171',
      '#fff5f5',
      '#fecaca',
      '#ff4d4d',
      'mxr',
      2,
      '#fca5a5',
    );
  }
  // ProCo RAT (Dark Mouse / Rodent Dist / Vintage RAT)
  if (/mouse|rodent|\brat\b/.test(n)) {
    return stomp('rat', '#242529', '#111215', '#4c4f59', '#f4f4f6', '#a1a1aa', '#ff2626', 'mxr', 3, '#ef4444');
  }
  // Friedman BE-OD / Plexi Dist / Master OD / Master Dist / Breaker OD -> British Black & Gold!
  if (/sardar|be-od|plexi|master|breaker/.test(n)) {
    return stomp(
      'plexi-pedal',
      '#22201d',
      '#11100e',
      '#d4af37',
      '#f7e7be',
      '#bba46e',
      '#ff3328',
      'marshall',
      4,
      '#eab308',
      'linear-gradient(180deg, #211f1c 0%, #12110f 100%)',
    );
  }
  // Fulltone OCD (Full OD / OCD MOSFET) -> cream-ivory enclosure with dark ink
  if (/full od|ocd/.test(n)) {
    return stomp('mxr', '#f2eee4', '#cfc8b8', '#ffffff', '#171717', '#525252', '#ef4444', 'mxr', 3, '#2563eb');
  }
  // Timmy / King of Tone / Morning Glory / Zendrive / Sweet Honey / Nobels / Suhr Riot
  if (/timmy|king of tone|morning|gerden|zen|butter|honey|strive|shark|nobels|precise|grid/.test(n)) {
    if (/king/.test(n)) return stomp('boutique', '#5b266b', '#351340', '#a855f7', '#faf5ff', '#d8b4fe', '#fbbf24', 'mxr', 4, '#f59e0b');
    if (/morning/.test(n)) return stomp('boutique', '#d6bc7c', '#a38746', '#f2dc9c', '#1c1608', '#5c4b22', '#38bdf8', 'marshall', 3, '#1c1608');
    if (/strive/.test(n)) return stomp('boutique', '#7e2bc2', '#4c147d', '#c084fc', '#faf5ff', '#dfd0f5', '#38bdf8', 'modern', 3, '#e9d5ff');
    if (/butter|honey/.test(n)) return stomp('boutique', '#d97724', '#9c4b0c', '#fbbf24', '#fffbeb', '#fde68a', '#fef08a', 'cream', 3, '#fde047');
    if (/precise/.test(n)) return stomp('boutique', '#1e4e79', '#102c47', '#38bdf8', '#f0f9ff', '#bae6fd', '#38bdf8', 'modern', 3, '#38bdf8');
    return stomp('boutique', '#234c8a', '#132b52', '#60a5fa', '#eff6ff', '#bfdbfe', '#ff3b30', 'cream', 4, '#93c5fd');
  }
  // MXR Distortion+ -> classic mustard yellow MXR
  if (/dist plus/.test(n)) {
    return stomp('mxr', '#e0b022', '#a67d0c', '#fde047', '#1a1405', '#544210', '#ff2d20', 'mxr', 2, '#1a1405');
  }
  // Darkglass Bass Dist
  if (/bass/.test(n)) {
    return stomp('boutique', '#232a34', '#12161c', '#52637a', '#f1f5f9', '#94a3b8', '#38bdf8', 'modern', 4, '#38bdf8');
  }

  return stomp('boutique', '#9e2a35', '#63151d', '#f43f5e', '#fff1f2', '#fecdd3', '#ff3b30', 'mxr', 3, '#fda4af');
}

export function gearTheme(menu: number, name: string): GearTheme {
  const n = name.toLowerCase();

  switch (menu) {
    case 0: // DYN (Comp, Boost, Acoustic, Gate)
      if (/comp 1|dark comp/.test(n)) {
        // MXR Dyna Comp cherry red!
        return stomp('mxr', '#c8232c', '#851118', '#f87171', '#fff5f5', '#fecaca', '#ff3b30', 'mxr', 2, '#ffffff');
      }
      if (/la-2a|cali76/.test(n)) {
        return stomp('boutique', '#babfc9', '#8a919e', '#e2e8f0', '#16191f', '#464d59', '#f59e0b', 'chrome', 4, '#d97706');
      }
      if (/gate/.test(n)) {
        return stomp('boutique', '#232931', '#12161b', '#4d5b6b', '#eef6ff', '#94a8bd', '#22d3ee', 'modern', 3, '#22d3ee');
      }
      if (/e-boost|ep preamp/.test(n)) {
        return stomp('mxr', '#27292e', '#141519', '#525763', '#f1f5f9', '#9ca3af', '#38bdf8', 'mxr', 1, '#38bdf8');
      }
      if (/m-boost|rc-boost|ac sim|ac woody|acoustic/.test(n)) {
        const ac = /ac |acoustic|woody/.test(n);
        return stomp(
          ac ? 'boss' : 'mxr',
          ac ? '#c99b59' : '#ebe6da',
          ac ? '#8f6830' : '#bfb8a6',
          ac ? '#ebd09e' : '#ffffff',
          '#1c1812',
          '#574c3b',
          '#ff3b30',
          ac ? 'boss' : 'mxr',
          ac ? 3 : 2,
          ac ? '#fde047' : '#ef4444',
        );
      }
      return stomp('boutique', '#167c8c', '#0c4c57', '#38bdf8', '#f0fdff', '#a5e8f2', '#22d3ee', 'chrome', 4, '#67e8f9');

    case 1: // FX (Octaver, Pitch, Whammy, Harmony, Filter, Synth, Deco Tape)
      if (/pitch s|whammy|drop/.test(n)) {
        return stomp('boutique', '#c81e2b', '#800f18', '#fb7185', '#fff1f2', '#fecdd3', '#ff2e2e', 'modern', 3, '#ffffff');
      }
      if (/octav|oc-2/.test(n)) {
        return stomp('boss', '#5b3c2c', '#362116', '#9c6b4e', '#fdf6f0', '#d9bda9', '#ff3b30', 'boss', 3, '#f59e0b');
      }
      if (/tape mod/.test(n)) {
        return stomp('tape', '#9ba3b0', '#6d7582', '#d5dce6', '#16191f', '#454c59', '#fbbf24', 'mxr', 4, '#d97706');
      }
      if (/harmony|melod|hps/.test(n)) {
        return stomp('boss', '#2463eb', '#153b96', '#60a5fa', '#eff6ff', '#bfdbfe', '#38bdf8', 'boss', 4, '#93c5fd');
      }
      return stomp('boutique', '#6b348c', '#3f1b57', '#c084fc', '#faf5ff', '#d8b4fe', '#e879f9', 'modern', 4, '#e879f9');

    case 2: // WAH
      if (/touch|auto|mu-tron/.test(n)) {
        return stomp('boutique', '#2b4c7e', '#172b4a', '#60a5fa', '#f0f7ff', '#b3cff2', '#fb7185', 'chicken', 4, '#fb7185');
      }
      return {
        ...stomp(
          'mxr',
          /voks|chrome/.test(n) ? '#3a3d45' : '#222328',
          '#111216',
          /voks|chrome/.test(n) ? '#9ca3af' : '#4f525e',
          '#f4f4f6',
          '#a1a1aa',
          '#fb7185',
          'mxr',
          2,
          /voks|chrome/.test(n) ? '#e2e8f0' : '#fb7185',
        ),
        form: 'wah',
      };

    case 3: // DRV
      return driveTheme(name);

    case 4: // AMP
      return ampTheme(name);

    case 5: // CAB
      return cabTheme(name, false);

    case 6: // IR
      return cabTheme(name, true);

    case 7: // EQ
      return {
        ...stomp(
          /guitar eq 1|bass eq 1/.test(n) ? 'boss' : 'boutique',
          /calif/.test(n) ? '#22252b' : '#d6d2c7',
          /calif/.test(n) ? '#121418' : '#a8a293',
          /calif/.test(n) ? '#525966' : '#f2efe6',
          /calif/.test(n) ? '#eef2f7' : '#1a1916',
          /calif/.test(n) ? '#94a0b2' : '#524e45',
          '#4ade80',
          'modern',
          0,
          /calif/.test(n) ? '#4ade80' : '#16a34a',
        ),
        form: 'eq',
      };

    case 8: // MOD
      if (/phaser$|phase 90/.test(n)) {
        // Iconic MXR Phase 90 tangerine orange!
        return stomp('mxr', '#e66717', '#a84205', '#fb923c', '#fff7ed', '#fed7aa', '#ff2d20', 'mxr', 1, '#ffffff');
      }
      if (/phas/.test(n)) {
        return stomp('boutique', '#c24d19', '#7d2c08', '#fb923c', '#fff7ed', '#fed7aa', '#fbbf24', 'mxr', 2, '#fdba74');
      }
      if (/d-chorus|dimension/.test(n)) {
        return stomp('boss', '#8a68bd', '#583d82', '#c4b5fd', '#faf5ff', '#ddd6fe', '#f43f5e', 'boss', 4, '#e9d5ff');
      }
      if (/chorus/.test(n)) {
        return stomp('boss', '#3892cc', '#1d5b87', '#7dd3fc', '#f0f9ff', '#bae6fd', '#ff3328', 'boss', 3, '#e0f2fe');
      }
      if (/flang|jet|mistress/.test(n)) {
        return stomp('boss', '#7437ab', '#461b70', '#c084fc', '#faf5ff', '#d8b4fe', '#e879f9', 'boss', 4, '#e9d5ff');
      }
      if (/vibe|roto|rotary|leslie|vent/.test(n)) {
        return stomp('boutique', '#2f3842', '#191e24', '#6b7b8f', '#f4f7fa', '#a8b6c7', '#f59e0b', 'chicken', 3, '#fbbf24');
      }
      if (/trem|slicer/.test(n)) {
        return stomp('boss', '#1f7a5c', '#104a36', '#34d399', '#ecfdf5', '#a7f3d0', '#34d399', 'cream', 3, '#6ee7b7');
      }
      return stomp('boutique', '#364156', '#1d2432', '#7c8ba6', '#f1f5f9', '#aab6cc', '#a78bfa', 'modern', 3, '#c4b5fd');

    case 9: // DLY
      if (/mag|space echo|multi tape|echoplex|tape|oil/.test(n)) {
        return stomp(
          'tape',
          '#273d31',
          '#15241c',
          '#528268',
          '#f0fdf4',
          '#a7d9bc',
          '#4ade80',
          'cream',
          4,
          '#86efac',
          'linear-gradient(180deg, #24382d 0%, #14211a 100%)',
        );
      }
      if (/warm|999|bbd|memory/.test(n)) {
        return stomp('boss', '#9c223d', '#611022', '#f43f5e', '#fff1f2', '#fecdd3', '#ff3b30', 'cream', 3, '#fde047');
      }
      if (/pure|slapback|sweet/.test(n)) {
        return stomp('boss', '#e4e9f0', '#b3becc', '#ffffff', '#141c29', '#4a5970', '#ef4444', 'boss', 3, '#2563eb');
      }
      if (/eko d/.test(n)) {
        return stomp('boutique', '#c74b7a', '#85274b', '#f472b6', '#fdf2f8', '#fbcfe8', '#fde047', 'modern', 4, '#fbcfe8');
      }
      return stomp('boutique', '#1d4978', '#0f2947', '#60a5fa', '#eff6ff', '#bfdbfe', '#38bdf8', 'chrome', 4, '#7dd3fc');

    case 10: // RVB
      if (/spring/.test(n)) {
        return stomp('tape', '#5e4026', '#382413', '#a6764b', '#fef7ed', '#dec1a4', '#f59e0b', 'chicken', 3, '#fbbf24');
      }
      if (/plate|emt/.test(n)) {
        return stomp('boutique', '#47505e', '#282e38', '#8b98ad', '#f8fafc', '#cbd5e1', '#fbbf24', 'chrome', 3, '#fcd34d');
      }
      if (/shimmer|sky|cloud|bloom|blackhole|greyhole|jpverb/.test(n)) {
        return stomp('boutique', '#1a5678', '#0d3147', '#38bdf8', '#f0f9ff', '#bae6fd', '#38bdf8', 'chrome', 4, '#7dd3fc');
      }
      return stomp('boss', '#245954', '#133633', '#2dd4bf', '#f0fdfa', '#99f6e4', '#2dd4bf', 'boss', 4, '#5eead4');

    case 11: // CLN (Clone / NAM)
      return {
        form: 'nam',
        motif: 'boutique',
        bodyTop: '#262830',
        bodyBot: '#13151a',
        edge: '#525869',
        face: 'dark',
        panelBg: 'linear-gradient(180deg, #21242b 0%, #13151a 100%)',
        ink: '#f5f1e8',
        inkDim: '#9ea3b0',
        accent: '#fb923c',
        led: '#f5b041',
        knob: 'modern',
        grille: 'black',
        cabLayout: '4x12',
        metallic: true,
        miniKnobs: 4,
      };

    case 12:
    case 13:
    case 14:
      return {
        ...stomp('boutique', '#2a3359', '#161b33', '#6366f1', '#eef2ff', '#a5b4fc', '#818cf8', 'modern', 2, '#a5b4fc'),
        form: 'loop',
      };

    case 15:
      return {
        ...stomp('mxr', '#2e3326', '#191c14', '#65734e', '#f7fee7', '#bef264', '#a3e635', 'modern', 1, '#a3e635'),
        form: 'wah',
      };

    default: {
      const m = menuInfo(menu);
      return stomp('boutique', '#2a2d36', '#16181f', m.color, '#f1f5f9', '#94a3b8', m.color, 'modern', 3, m.color);
    }
  }
}

/** True when a parameter of an EQ block represents a frequency band that should render as a vertical fader */
export function isEqBandParam(paramName: string): boolean {
  return /\d+\s*(hz|k|khz)/i.test(paramName) || /^(low|mid|high|bass|treb|band)/i.test(paramName.trim());
}
