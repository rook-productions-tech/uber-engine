// Pass-5 checks over the 70 études at the tag export (read only).
import { readFileSync, readdirSync } from 'node:fs';
const dir = new URL('../ubernome-known-good/public/presets/', import.meta.url);
const files = readdirSync(dir).filter((f) => f.startsWith('example-') && f.endsWith('.json'));
let mK0 = 0, mK = 0, mFiles = new Set();
let multi = 0, accK0 = 0, accK = 0, accFiles = new Set(), dupNew = 0, dupOld = 0, oldFiles = new Set();
for (const f of files) {
  const doc = JSON.parse(readFileSync(new URL(f, dir)));
  if (doc.sections.length > 1) multi++;
  const idsNew = new Set(), idsOld = new Set();
  let barIndex = 0;
  doc.sections.forEach((s) => s.bars.forEach((bar, b) => {
    bar.beats.forEach((beat, i) => beat.rhythm.parts.forEach((p, k) => {
      if (p.level === 'accent') { if (k === 0 && i > 0) accK0++; if (k > 0) { accK++; accFiles.add(f); } }
      const n = `${barIndex}.${i}.${k}`, o = `${b}.${i}.${k}`;
      if (idsNew.has(n)) dupNew++; idsNew.add(n);
      if (idsOld.has(o)) { dupOld++; oldFiles.add(f); } idsOld.add(o);
    }));
    barIndex++;
  }));
  for (const st of doc.streams ?? []) {
    const ids = new Set();
    const add = (id) => { if (ids.has(id)) dupNew++; ids.add(id); };
    if (st.kind === 'poly') st.poly.rhythm.parts.forEach((_, k) => add(`0.${k}.0`));
    else if (st.kind === 'meter') st.bars.forEach((bar, j) => bar.beats.forEach((beat, i) => beat.rhythm.parts.forEach((p, k) => {
      add(`${j}.${i}.${k}`);
      if (p.level === 'accent') { if (k === 0 && i > 0) mK0++; if (k > 0) { mK++; mFiles.add(f); } }
    })));
  }
}
console.log({ withMeterStreams: { accentK0NonFirstCell: accK0 + mK0, accentKgt0: accK + mK, accentKgt0Files: new Set([...accFiles, ...mFiles]).size }, files: files.length, multiSection: multi, accentK0NonFirstCell: accK0, accentKgt0: accK, accentKgt0Files: accFiles.size, dupIdsNewRule: dupNew, dupIdsOldRule: dupOld, filesWithOldRuleDups: oldFiles.size });
