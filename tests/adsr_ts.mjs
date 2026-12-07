// lib/adsr.ts against the engine's values (ref.json from adsr_ref.c): the same scenarios, the worst difference.
// node tests/adsr_ts.mjs studio/ui/src/lib/adsr.ts REF.json (tools/check_adsr_ts.py does both)
import { readFileSync } from 'node:fs';
import { pathToFileURL } from 'node:url';

const [, , tsPath, refPath] = process.argv;
const A = await import(pathToFileURL(tsPath).href);
const ref = JSON.parse(readFileSync(refPath, 'utf8').replace(/^\uFEFF/, ''));

const base = (a, d, s, r, hold, trig, c, retrig) => ({ attack: a, decay: d, sustain: s, release: r, hold, trig, curve: c, retrig });
const held = [[0, 'd'], [300, 'u']];
const cases = {
  hold_linear: [base(100, 200, 50, 300, 0, 'hold', [0, 0, 0], 0), held, 600],
  hold_curves: [base(100, 200, 50, 300, 0, 'hold', [-100, 60, 100], 0), held, 600],
  shot: [base(80, 120, 40, 250, 150, 'shot', [50, -50, 20], 0), held, 600],
  again_here: [base(300, 100, 70, 400, 0, 'hold', [30, 0, -30], 0), [[0, 'd'], [100, 'u'], [150, 'd'], [400, 'u']], 800],
  again_zero: [base(300, 100, 70, 400, 0, 'hold', [30, 0, -30], 1), [[0, 'd'], [100, 'u'], [150, 'd'], [400, 'u']], 800],
  latch: [base(50, 50, 80, 200, 0, 'latch', [0, 0, 0], 0), [[0, 'd'], [50, 'u'], [200, 'd'], [210, 'u']], 500],
  tap_in_hold: [base(40, 60, 60, 100, 200, 'hold', [0, 0, 0], 0), [[0, 't']], 400],
  zero_times: [base(0, 0, 30, 0, 0, 'hold', [0, 0, 0], 0), held, 320],
  blip: [base(20, 20, 50, 60, 0, 'hold', [0, 0, 0], 0), [[10, 'd'], [10, 'u']], 120],
};
let fail = 0;
for (const [name, [m, ev, n]] of Object.entries(cases)) {
  const got = A.run(m, ev, n), want = ref[name];
  let worst = 0, at = -1;
  got.forEach((v, i) => { const d = Math.abs(v - want[i]); if (d > worst) { worst = d; at = i; } });
  const ok = got.length === want.length && worst < 5e-4;   // the engine's exp2 is a fast approximation (sdk/wvfx.h)
  if (!ok) fail++;
  console.log(`${ok ? 'ok  ' : 'FAIL'} ${name.padEnd(12)} worst ${worst.toExponential(2)} at block ${at}; ` +
              `peak ${Math.max(...got).toFixed(4)}, last ${got[got.length - 1].toFixed(4)}`);
}
console.log(fail ? `${fail} failed` : 'all match');
process.exit(fail ? 1 : 0);


