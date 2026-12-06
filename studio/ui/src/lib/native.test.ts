// @vitest-environment jsdom
import { beforeEach, describe, expect, it, vi } from 'vitest';

function settles<T>(p: Promise<T>, ms = 200): Promise<T> {
  return Promise.race([
    p,
    new Promise<T>((_, reject) => setTimeout(() => reject(new Error('promise hung (thenable trap)')), ms)),
  ]);
}

describe('native bridge shim', () => {
  beforeEach(() => {
    vi.resetModules();
    delete (window as any).pywebview;
    delete (window as any).__waveodResolve;
    delete (window as any).__waveodReject;
    (window as any).WaveodAndroid = {
      invoke(id: number, method: string) {
        if (method === 'prefs') (window as any).__waveodResolve(id, '{"language":"en"}');
        else if (method === 'status') (window as any).__waveodResolve(id, '{"phase":"searching"}');
        else (window as any).__waveodReject(id, 'nope');
      },
    };
  });

  it('is not thenable and resolves the page backend', async () => {
    await import('./native');
    const api = (window as any).pywebview.api;
    await expect(settles(Promise.resolve(api))).resolves.toBe(api);
    await expect(settles(api.prefs())).resolves.toEqual({ language: 'en' });
    await expect(settles(api.status())).resolves.toEqual({ phase: 'searching' });
  });

  it('rejects methods that are not implemented yet', async () => {
    await import('./native');
    const api = (window as any).pywebview.api;
    await expect(settles(api.favorites())).rejects.toThrow('not implemented on Android yet');
  });
});
