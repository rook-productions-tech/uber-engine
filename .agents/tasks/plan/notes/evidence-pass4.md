# Evidence for the pass-3 fixes (revision 3, resolving review pass 3)

All Übernome lines read in this session from the tag export `.agents/tasks/plan/ubernome-known-good/` (`known-good-2026-12-15`).

## Roles, kind, downbeat, swing (finding 7)
- `public/js/lib/compiler.js` line 145: reference attack `kind: k === 0 ? 'beat' : 'sub'`; line 147: `downbeat: i === 0 && k === 0`; line 120: `attackOffsets(b.span, divisions, resolveSwing(doc.swing, bar, beat))`; line 332: count-in events `kind: 'beat'`, `downbeat: false`.
- `public/js/lib/musical-time.js` line 157: poly attacks `kind: 'beat'`, `downbeat: k === 0`; lines 168–171: meter stream uses `resolveSwing(stream.swing, bar, beat)`, `kind: k === 0 ? 'beat' : 'sub'`, `downbeat: i === 0 && k === 0`; line 119: `resolveSwing` returns `beat?.swing ?? bar?.swing ?? docSwing`; line 247: `trainGain`.
- `public/js/lib/exercise.js` lines 1607–1609: `STREAM_KEYS`; poly has no `swing`, meter has `swing`.

## Notation (finding 3)
- `public/js/lib/notation.js`: `spellCell` line 94, `cellModel` line 122, `barModel` line 138, `polyModel` line 272 ("one cell of the whole span, no meter", `meter: null, den: null`), `m.end = poly ? 'cycle' : 'single'` line 636.
- Notation goldens containing `"poly"`: `golden-notation-phase-lab.json`, `golden-notation-prime-tower.json`, `golden-notation-shrapnel.json` (grep -l).

## Tempo once along the score, own-clock map end (finding 2)
- `docs/DESIGN-tempo.md` line 20, decision 5: "Ratios resolve once along the score. Each loop repeat restores the score state at the loop start (P3) … repeats never compound".
- `docs/FEASIBILITY-free-stream.md` line 48 (in §3 "Cycles, loops and phase"): "What happens after the free stream's last bar is undefined today and is a decision: repeat its own map (a cycle in seconds), hold its last bar, or stop."
- `Resources/Backlog.md` line 102: "Accelerando across loop repeats … loop repeats never compound."

## Register rows (finding 10)
- `docs/DESIGN-phase2.md` line 67: "A cell is what Phase 1 called a beat: it is what the beat indicator lights, what the 'On the next beat' policy counts, and what a subdivision divides."
- `docs/DESIGN-phase4.md` line 212 (§5.1): `sound.distinctDownbeat` stays exercise-wide and applies to each stream's bar starts and poly cycle starts; §5.3 Training modes (line 231); §5.4 Coincidence voicing (line 248: merged single accent "considered and rejected"); §14 line 709: "Merged coincidence voicing" deferred.

## P1 reflow (finding 11)
- `public/js/lib/exercise.js` line 2412: `setMeter` rebuilds bar 0's `beats` from `defaultCells(m)`.
