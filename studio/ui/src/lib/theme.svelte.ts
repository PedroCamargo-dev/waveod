export type AppThemeId = 'classic' | 'blue-dark' | 'vivo' | 'contrast' | 'snow' | 'colorfull';

export interface AppThemeMeta {
  id: AppThemeId;
  name: string;
  short: string;
  bg: string;
  accent: string;
  amber: string;
  light?: boolean;
}

export const APP_THEMES: AppThemeMeta[] = [
  { id: 'classic',   name: 'Clássico',  short: 'CLÁ', bg: '#0d0f12', accent: '#38bdf8', amber: '#f5b041' },
  { id: 'blue-dark', name: 'Blue-Dark', short: 'BLU', bg: '#0d0f12', accent: '#38bdf8', amber: '#f5b041' },
  { id: 'vivo',      name: 'Vivo',      short: 'VIV', bg: '#000000', accent: '#00aeef', amber: '#ff8c00' },
  { id: 'contrast',  name: 'Contraste', short: 'CNT', bg: '#000000', accent: '#ffd600', amber: '#00f0ff' },
  { id: 'snow',      name: 'Snow',      short: 'SNW', bg: '#edf1f7', accent: '#0284c7', amber: '#d97706', light: true },
  { id: 'colorfull', name: 'Colorfull', short: 'NEO', bg: '#080412', accent: '#ff2ef5', amber: '#00f5ff' },
];

const STORAGE_KEY = 'waveod_studio_theme';
const VALID_IDS = new Set<AppThemeId>(APP_THEMES.map((t) => t.id));

function readStored(): AppThemeId {
  try {
    const v = localStorage.getItem(STORAGE_KEY) as AppThemeId | null;
    if (v && VALID_IDS.has(v)) return v;
  } catch { /* ignore */ }
  return 'classic';
}

function applyDom(id: AppThemeId) {
  if (typeof document === 'undefined') return;
  if (id === 'classic') {
    document.documentElement.removeAttribute('data-theme');
  } else {
    document.documentElement.setAttribute('data-theme', id);
  }
}

class AppThemeStore {
  id = $state<AppThemeId>(readStored());

  constructor() {
    applyDom(this.id);
  }

  get meta(): AppThemeMeta {
    return APP_THEMES.find((t) => t.id === this.id) ?? APP_THEMES[0];
  }

  set(id: AppThemeId) {
    if (!VALID_IDS.has(id)) return;
    this.id = id;
    applyDom(id);
    try {
      localStorage.setItem(STORAGE_KEY, id);
    } catch { /* ignore */ }
  }

  cycle() {
    const i = APP_THEMES.findIndex((t) => t.id === this.id);
    this.set(APP_THEMES[(i + 1) % APP_THEMES.length].id);
  }
}

export const appTheme = new AppThemeStore();
