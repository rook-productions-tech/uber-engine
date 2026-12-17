// Revision 5 checks over the 70 études at the tag export (read only).
//
// Reuben's D23 rule (revision 5): when the conductor has an explicit (enabled) loop, its
// repeats restart every stream; when it has none, the whole pattern repeating continues every
// stream, as in v8. That is v8's own `streamPhase: "restart"` column (musical-time.js
// passShift: loop → 0, tail → 0, whole → traversal × scoreLength), applied to every loop.
// So an étude sounds different from v8 only if it has an enabled loop with streamPhase
// "continue". For each such étude this script rewrites the loop to "restart" (the reference's
// own rule for that case), validates the rewrite with the reference's loadExercise, compiles
// both with the reference (canonical route: startBar 0, no loops done, no count-in) and
// compares the events pass by pass: positions, times and levels (what is heard, "sound"),
// training gains (train), and the remaining bookkeeping fields (cycle counters and
// streamCoord, which change no sound).
//
// For comparison it also repeats revision 4's whole-repeat test (études without an enabled
// loop where a stream's cycle does not divide the score length), which no longer changes
// anything under the new rule.
//
// Run from the repository root: node .agents/tasks/plan/rev5-check.mjs
import { readFileSync, readdirSync } from 'node:fs';
const base = new URL('ubernome-known-good/public/', import.meta.url);
const { loadExercise } = await import(new URL('js/lib/storage.js', base));
const { compileScore, planRoute } = await import(new URL('js/lib/compiler.js', base));
const { mod, eq, fracToString } = await import(new URL('js/lib/fraction.js', base));
const dir = new URL('presets/', base);
const files = readdirSync(dir).filter((f) => f.startsWith('example-') && f.endsWith('.json')).sort();
const ROUTE = { startBar: 0, loopsDone: 0, countInBars: 0 };
const PASS_LIMIT = 12; // lead + several loop repeats (+ tail); finite loops end sooner
const EVENT_LIMIT = 200000;
const isZero = (f) => f.n === 0;

function eventsOf(score) {
  const plan = planRoute(score, ROUTE);
  const out = [];
  for (const e of plan.events()) {
    if (e.pass > PASS_LIMIT || out.length >= EVENT_LIMIT) break;
    out.push(e);
  }
  return out;
}
const key = (e) => `${e.pass}|${e.stream}|${fracToString(e.abs)}|${fracToString(e.time.exact)}|${e.time.approx}|${e.level}`;
const coordKey = (e) => JSON.stringify(e.streamCoord);

let withExtra = 0;
const oldWholeDiff = [];
const enabledLoops = [], restartLoops = [], continueLoops = [], finiteLoops = [];
const phaseDiff = [], trainDiff = [], cycleOnlyDiff = [], coordOnlyDiff = [], rewriteRefused = [], withTraining = [];
for (const f of files) {
  const raw = JSON.parse(readFileSync(new URL(f, dir), 'utf8'));
  const res = loadExercise(raw);
  if (!res.ok) throw new Error(`reference refuses ${f}`);
  const score = compileScore(res.value);
  const extra = score.streams.slice(1);
  if (extra.length > 0) withExtra++;
  const training = score.streams.some((s) => s.training);
  if (training) withTraining.push(f);
  const loop = score.loop && score.loop.enabled ? score.loop : null;
  if (!loop) {
    if (extra.some((s) => !isZero(mod(score.scoreLength, s.cycle)))) oldWholeDiff.push(f);
    continue;
  }
  enabledLoops.push(f);
  if (loop.repeats !== null) finiteLoops.push(`${f} (${extra.length + 1} streams, ${loop.repeats} repeats, after: ${loop.after})`);
  if (score.streamPhase === 'restart') { restartLoops.push(f); continue; }
  continueLoops.push(`${f} (${extra.length + 1} streams${training ? ', training' : ''})`);
  const rewritten = structuredClone(raw);
  rewritten.loops[0].streamPhase = 'restart';
  const res2 = loadExercise(rewritten);
  if (!res2.ok) { rewriteRefused.push(`${f}: ${JSON.stringify(res2.errors ?? res2).slice(0, 160)}`); continue; }
  const a = eventsOf(score);
  const b = eventsOf(compileScore(res2.value));
  const sameTiming = a.length === b.length && a.every((e, i) => key(e) === key(b[i]));
  if (!sameTiming) { phaseDiff.push(f); continue; }
  const sameTrain = a.every((e, i) => eq(e.train, b[i].train));
  if (!sameTrain) { trainDiff.push(f); continue; }
  const sameCycle = a.every((e, i) => e.cycle === b[i].cycle);
  if (!sameCycle) cycleOnlyDiff.push(f);
  const sameCoord = a.every((e, i) => coordKey(e) === coordKey(b[i]));
  if (!sameCoord) coordOnlyDiff.push(f);
}
console.log(JSON.stringify({
  files: files.length,
  withExtraStreams: withExtra,
  enabledLoops: enabledLoops.length,
  restartLoops,
  continueLoops,
  finiteLoops,
  rewriteRefused,
  soundDiffers: { positionsTimesOrLevels: phaseDiff, trainingOnly: trainDiff, total: phaseDiff.length + trainDiff.length },
  sameSoundCycleCountersDiffer: cycleOnlyDiff,
  sameSoundStreamCoordDiffers: coordOnlyDiff,
  etudesWithTraining: withTraining,
  rev4WholeRepeatTestNowUnchanged: { count: oldWholeDiff.length, files: oldWholeDiff },
}, null, 2));
