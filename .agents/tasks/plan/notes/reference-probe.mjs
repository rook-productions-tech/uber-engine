import { readFileSync, readdirSync } from 'node:fs';
const base = process.cwd() + '/public/js/lib/';
const { loadExercise } = await import(base + 'storage.js');
const { compilePlan } = await import(base + 'compiler.js');
const { fracToString } = await import(base + 'fraction.js');
let ok = 0, bad = 0;
for (const f of readdirSync('public/presets').filter(f => f.startsWith('example-'))) {
  const r = loadExercise(JSON.parse(readFileSync('public/presets/' + f, 'utf8')));
  const doc = r.ok ? r.value : null;
  if (!r.ok) { bad++; console.log('FAIL', f, JSON.stringify(r).slice(0,200)); continue; }
  const plan = compilePlan(doc);
  const it = plan.events(); const evs = [];
  for (let i = 0; i < 3; i++) { const e = it.next().value; if (!e) break; evs.push(`${e.stream}@${fracToString(e.abs)} t=${fracToString(e.time.exact)}+${e.time.approx}`); }
  ok++; if (ok <= 2) console.log(f, evs.join(' | '));
}
console.log('loaded', ok, 'failed', bad);
