# Evidence for the pass-4 fixes (revision 3, resolving review pass 4)

All Übernome lines were read in this session from the tag export `.agents/tasks/plan/ubernome-known-good/` (`known-good-2026-12-15`).

## Roles (finding 1)
- `public/js/lib/musical-time.js` lines 128–131, `eventLevel`: mute → `mute`; accent → `downbeat` only when `k === 0 && cellIndex === 0 && distinctDownbeat`, else `accent`; otherwise `k === 0 ? 'normal' : 'sub'`.
- Line 157 (poly branch): `level: eventLevel(parts[k].level, 0, k, distinct), downbeat: k === 0, attack: 0`. Line 156: `streamCoord: freeze({ bar: 0, beat: k, attack: 0 }), kind: 'beat'`.
- Lines 170–171 (meter stream): `streamCoord: freeze({ bar: j, beat: i, attack: k })`, `eventLevel(parts[k].level, k, i, distinct)`.
- `node notes/pass5-check.mjs` output: over the reference and meter streams of the 70 études, 289 accents at k = 0 of a cell other than cell 0 and 56 accents at k > 0, in 9 files (reference only: 227, 41, 7 files).

## Attack ids (finding 2)
- `public/js/lib/compiler.js` line 134: `layout.forEach((entry, barIndex) => {` (flat index over the whole layout); line 144: `coord: freeze({ section: entry.section, bar: entry.bar, beat: i, offset })`; line 148: `attack: k`; line 149: `barIndex`; line 109 comment: "attacks carry `barIndex` (flat)".
- `musical-time.js` lines 80 and 90: `buildLayout` iterates `section.bars.forEach((bar, b) => …)` and pushes `bar: b` (section-relative).
- `pass5-check.mjs`: 11 of 70 études have more than one section; ids `"<barIndex>.<beat>.<attack>"` (conductor) and `"<bar>.<beat>.<attack>"` from `streamCoord` (extra streams) give 0 duplicates within any stream; the section-relative form gives 1733 duplicates, in 11 files.

## Tuplet validation (finding 4)
- `public/js/lib/exercise.js` line 35: `DIVISIONS_MAX = 16`; lines 1704–1706: `against` must be an integer from 1 to `DIVISIONS_MAX`, or null.
- `docs/DESIGN-notation.md` line 212: §4.2 rule 3, "the ratio rule".

## Loops on bar lines (finding 5)
- `AGENTS.md` line 21 at the tag (Phase 4 scope rule): "Still out: … beat-level snap and mid-bar loops, …".
