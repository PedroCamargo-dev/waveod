// The one place the page talks to fwports' Python side (fwports/fwports/app.py, pywebview's js_api).

export interface Effect {
  id: string;
  name: string;
  category: string;
  menu: string | null;          // the waveod menu's tag (DYN, FX, ...)
  source: string;               // menu.index in the firmware
  status: 'new' | 'on pedal' | 'skipped';
  why: string;
  params: number;
}

export interface Recipe {
  key: string;
  name: string;                 // the unit
  maker: string;
  version: string;
  file: string;                 // the update file's usual name
  sha256: string;
  new: number;                  // effects the QME-200 lacks
  path: string | null;          // where it was last read from
}

export interface Scan {
  path: string;
  key: string;
  recipe: string;
  version: string;
  effects: Effect[];
}

export interface Made {
  id: string;
  name: string;
  status: 'ok' | 'failed';
  file: string | null;
  block_id: string | null;
  bytes: number;
  iram: number;
  sram: number;
  same: boolean | null;
  why: string;
}

export interface Run {
  running: boolean;
  done: number;
  total: number;
  items: Made[];
  log: string[];
  error: string;
  outdir: string;
}

export interface Hello {
  deps: Record<string, boolean>;
  out: string;
}

interface Py {
  hello(): Promise<Hello>;
  recipes(): Promise<Recipe[]>;
  pick_firmware(key: string): Promise<string | null>;
  pick_folder(start: string): Promise<string | null>;
  open_folder(path: string): Promise<void>;
  scan(path: string): Promise<Scan>;
  convert(path: string, outdir: string, ids: string[], check: boolean): Promise<void>;
  progress(): Promise<Run | null>;
  cancel(): Promise<void>;
}

declare global {
  interface Window { pywebview?: { api: Py } }
}

async function py(): Promise<Py> {
  for (let i = 0; i < 100 && !window.pywebview?.api; i++)
    await new Promise((r) => setTimeout(r, 50));
  if (!window.pywebview?.api)
    throw new Error('fwports runs in its window: python -m fwports');
  return window.pywebview.api;
}

/** pywebview's errors come as objects with a message */
export function why(e: unknown): string {
  if (e && typeof e === 'object' && 'message' in e) return String((e as { message: unknown }).message);
  return String(e);
}

export const api = {
  hello: async () => (await py()).hello(),
  recipes: async () => (await py()).recipes(),
  pickFirmware: async (key = '') => (await py()).pick_firmware(key),
  pickFolder: async (start: string) => (await py()).pick_folder(start),
  openFolder: async (path: string) => (await py()).open_folder(path),
  scan: async (path: string) => (await py()).scan(path),
  convert: async (path: string, outdir: string, ids: string[], check: boolean) =>
    (await py()).convert(path, outdir, ids, check),
  progress: async () => (await py()).progress(),
  cancel: async () => (await py()).cancel(),
};
