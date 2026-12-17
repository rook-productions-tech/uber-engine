// Revision 4 checks over the 70 études at the tag export (read only).
// For each étude with extra streams: does Reuben's conductor-loop rule (every stream restarts
// when the conductor loops or the pattern repeats) change what is heard compared with v8
// (loops: streamPhase continue/restart; whole-pattern repeats: always continue)?
// A whole-pattern repeat exists in v8 only without an enabled loop: planRoute ends playback
// after a finite loop (after the loop, or after the tail with after: "continue") and never
// leaves a forever loop (compiler.js planRoute), so only études without an enabled loop count.
// A pass shift Δ changes a stream's phase only when Δ mod C ≠ 0, and changes its cycle
// counter (training) whenever Δ ≠ 0.
import { readFileSync, readdirSync } from 'node:fs';
const base = new URL('../ubernome-known-good/public/', import.meta.url);
const { loadExercise } = await import(new URL('js/lib/storage.js', base));
const { compileScore } = await import(new URL('js/lib/compiler.js', base));
const { mod, sub } = await import(new URL('js/lib/fraction.js', base));
const dir = new URL('presets/', base);
const files = readdirSync(dir).filter((f) => f.startsWith('example-') && f.endsWith('.json'));
const isZero = (f) => f.n === 0;
let multi = 0, wholeDiff = 0, loopsWithStreams = 0, loopContinue = 0, loopContinueDiff = 0, loopRestart = 0, training = 0, ramps = 0;
const wholeDiffFiles = [], loopDiffFiles = [], rampFiles = [];
for (const f of files) {
  const text = readFileSync(new URL(f, dir), 'utf8');
  const raw = JSON.parse(text);
  const hasRamp = raw.sections.some((s) => (s.tempo ?? []).some((t) => t.ramp));
  if (hasRamp) { ramps++; rampFiles.push(f); }
  const res = loadExercise(raw); if (!res.ok) throw new Error(f);
  const doc = res.value;
  const score = compileScore(doc);
  const extra = score.streams.slice(1);
  if (extra.length === 0) continue;
  multi++;
  if (score.streams.some((s) => s.training)) training++;
  const enabledLoop = Boolean(score.loop && score.loop.enabled);
  if (!enabledLoop && extra.some((s) => !isZero(mod(score.scoreLength, s.cycle)))) { wholeDiff++; wholeDiffFiles.push(f); }
  if (score.loop && score.loop.enabled) {
    loopsWithStreams++;
    if (score.streamPhase === 'restart') loopRestart++;
    else {
      loopContinue++;
      const l = sub(score.loop.toAbs, score.loop.fromAbs);
      if (extra.some((s) => !isZero(mod(l, s.cycle)))) { loopContinueDiff++; loopDiffFiles.push(f); }
    }
  }
}
console.log({ files: files.length, withExtraStreams: multi, withTraining: training,
  wholeRepeatPhaseDiffers: wholeDiff, loopsWithExtraStreams: loopsWithStreams, loopContinue, loopContinuePhaseDiffers: loopContinueDiff, loopRestart,
  etudesWithRamps: ramps, rampFiles, wholeDiffFiles, loopDiffFiles,
  overlap: wholeDiffFiles.filter((f) => loopDiffFiles.includes(f)),
  changedInAll: new Set([...wholeDiffFiles, ...loopDiffFiles]).size });
