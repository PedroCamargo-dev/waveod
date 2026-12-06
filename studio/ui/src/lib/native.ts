// The Android app's bridge: the page keeps calling window.pywebview.api (snake_case), and this shim
// forwards each call to the Kotlin Activity. In a plain browser it does nothing.

type Pending = { resolve: (value: unknown) => void; reject: (error: Error) => void };

const pending = new Map<number, Pending>();
let next = 1;

function call(method: string, ...args: unknown[]): Promise<unknown> {
  return new Promise((resolve, reject) => {
    const id = next++;
    const timer = setTimeout(() => {
      if (pending.delete(id)) reject(new Error(`the Android backend did not answer ${method} in 15 s`));
    }, 15000);
    pending.set(id, {
      resolve: (value) => { clearTimeout(timer); resolve(value); },
      reject: (error) => { clearTimeout(timer); reject(error); },
    });
    (window as any).WaveodAndroid.invoke(id, method, JSON.stringify(args));
  });
}

const methods: Record<string, (...args: any[]) => Promise<unknown>> = {
  prefs: () => call('prefs'),
  set_prefs: (changes: unknown) => call('set_prefs', changes),
  set_language: (code: string) => call('set_language', code),
  status: () => call('status'),
  retry: () => call('retry'),
  hello: () => call('hello'),
  rig: () => call('rig'),
  block: (slot: number) => call('block', slot),
  catalog: (menu: number) => call('catalog', menu),
  edit: (op: number, a: number, b: number, c: number, value: number, text: string | null) =>
    call('edit', op, a, b, c, value, text),
  presets: () => call('presets'),
  load: (index: number) => call('load', index),
};

export function installNativeBridge(): void {
  if (!(window as any).WaveodAndroid) return;
  document.documentElement.dataset.native = 'android';
  const meta = document.querySelector('meta[name="viewport"]');
  if (meta) meta.setAttribute('content', 'width=1200, initial-scale=1, viewport-fit=cover');

  (window as any).__waveodResolve = (id: number, json: string) => {
    const p = pending.get(id);
    if (!p) return;
    pending.delete(id);
    try { p.resolve(JSON.parse(json)); } catch (e) { p.reject(e as Error); }
  };
  (window as any).__waveodReject = (id: number, message: string) => {
    const p = pending.get(id);
    if (!p) return;
    pending.delete(id);
    p.reject(new Error(message));
  };

  // every other PyApi method is not implemented on Android yet: reject instead of crashing the page
  const api = new Proxy(methods, {
    get(target, prop) {
      // a Proxy that answers `then` would be a thenable: awaiting the api itself would hang forever
      if (prop === 'then' || prop === 'catch' || prop === 'finally') return undefined;
      if (typeof prop === 'string' && prop in target) return target[prop];
      return () => Promise.reject(new Error(`not implemented on Android yet: ${String(prop)}`));
    },
  });
  (window as any).pywebview = { api };
  window.dispatchEvent(new Event('pywebviewready'));
}

installNativeBridge();
