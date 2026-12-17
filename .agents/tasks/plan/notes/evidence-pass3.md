# Evidence gathered for docs/PLAN.md revision 3

All Übernome reads are from the export of `known-good-2026-12-15` in
`.agents/tasks/plan/ubernome-known-good/`. `git -C ubernome rev-parse 'known-good-2026-12-15^{commit}'`
printed `bad05e19176ba8378967c0222e2be03b71e23691` again in this pass.

## Documents the change request names that are not at the tag

`git cat-file -e known-good-2026-12-15:<path>` fails for all three, and none is in the export:
- `docs/DESIGN-rhythm-architecture.md`
- `docs/DESIGN-nested-tuplets.md`
- `Resources/cross_barline_tuplets.md`

This pass reads Übernome only at the tag, so they were not read. What the tag does hold about
the same features:
- `Resources/Backlog.md` line 36 (nested tuplets: "planned; no specification yet"), line 38
  (scope note), line 40 (cross-barline tuplets: "Tuplets that span bar lines without being
  interrupted, reset or altered: tuplet boundaries independent of measure boundaries", spec
  `Resources/cross_barline_tuplets.md`, "design the two together"), lines 46–47 (Free Stream;
  "Free Stream is how polytempo ships … there will be no separate polytempo stream kind"),
  line 104 (mid-bar tempo changes: "Tempo events and ratios still sit on bar lines only").
- `Resources/backlog_priorities_nov_2026.md`: Priority 1 is nested tuplets, irrational time
  signatures, polytempo / per-stream tempo, meter control in transport.
- `docs/FEASIBILITY-free-stream.md` (113 lines): "the whole engine and every view measure time on
  one musical axis, the reference's whole-note position `abs`" (Summary); risk 1 "The
  single-axis assumption" (line 80); the "Hardest UI question" (line 63); Reuben's decisions of
  22 November 2026 (line 102 onwards).

## Rhythm model at the tag (why nesting and cross-bar tuplets are hard)

- `docs/DESIGN-phase2.md` §4.1: a bar's `beats` are cells whose `pulses` sum to `num`, so "the
  cells partition the bar". §5.1: a cell holds one rhythm node, `divisions` 1–16 with exactly N
  `parts`, each only a `level`. Line 187: nesting reserved as a part holding a `rhythm`; line
  191: "Partial-span N:M (a tuplet over part of a cell) arrives with nesting".
- `public/js/lib/exercise.js`: `NUM_MAX = 32` (line 32), `DIVISIONS_MAX = 16` (line 35),
  `POLY_SPAN_DEN_MAX = 64` (line 39), `NESTED = "Nested subdivisions aren't supported yet."`
  (line 71, raised at line 1014), `validateBeat` allows only `pulses` and `rhythm` (line 1024
  onwards), `BAR_LINE = 'Tempo changes must be on a bar line in this version.'` (line 1117,
  raised at lines 1131 and 1133 for a non-zero `at.beat` or `at.offset`), "An exercise has at
  most one loop in this version." (line 1307), `PULSE_KEY` "A stream pulse relation isn't
  supported yet." (line 1621), poly span must have a power-of-two denominator up to 64 (lines
  1701–1703).
- `public/js/lib/musical-time.js`: `attackOffsets(span, n, swing)` (line 111) and
  `swingApplies` (line 102) work per cell; `eventLevel(partLevel, k, cellIndex,
  distinctDownbeat)` (line 128): mute; accent with k 0 and cell 0 → downbeat (when distinct);
  accent; k 0 → normal; else sub. `streamCycle` (line 146) lowers a poly stream to N cells of
  span/N with one division each.
- `docs/DESIGN-phase4.md` line 76: "All streams share the reference's tempo map"; §4.1 the
  reference's rhythm is `sections`, its kit `sound.kit`, its swing the exercise `swing`; §4.2 and
  §4.3 poly and meter streams have different shapes; §14 defers nested tuplets, mid-bar tempo
  changes, regions, scaled pulse, per-bar swing, more than one loop.
- `docs/DESIGN-notation.md` line 212 (§4.2 rule 3): a tuplet is spelled per cell, "N notes of
  value v under one tuplet N:M covering the cell"; line 215 (rule 6): anything else is drawn
  unspelled.
- `public/js/lib/limits.js`: `MAX_BARS 128` (line 10), `MAX_SECTIONS 32` (12), `MAX_CLICKS 4096`
  (17), `MAX_BAR_LENGTH 8` (35), `MAX_STREAMS 4` (47), `MAX_STREAM_BARS 16` (49),
  `MAX_POLY_SPAN 8` (51).
- `docs/DESIGN-phase4.md` §4.8 gives the reasons for the stream limits: legibility of four rows,
  "4 × 25 clicks/s is a light audio load", bounding "the editor list".

## Golden fixture shapes (python over `test/fixtures/golden-*.json`)

42 with `events` only; 6 with `events` and `route`; 6 with `events`, `route` and `end`; 2 with
`cases` (`golden-v4-offset.json`: two cases with `events`, `route`; `golden-v4-tail-delta.json`:
three cases with `end`, `events`, `route`, the third also `loops`); 9 notation fixtures with
`expected`, `labels`, `period`, `periodText`. Routes include `{"countInBars":1}`
(`golden-v3-count-in-7-8.json`) and `{"startBar":2}` (`golden-v3-loop-inside-start.json`).
`test/golden.test.js` `v4Cases` (from line 571) merges each route over `defaultRoute(doc)` and
splices a case's `loops`. `test/notation.test.js` (from line 579) migrates, validates and
compares `labels` and `period` among others.

## SDK facts (Übersub's submodule, read only)

- `base/source/timer.h`: `class ITimerCallback` with `virtual void onTimer (Timer* timer) = 0`
  (line 60); `class Timer` with `static Timer* create (ITimerCallback* callback, uint32
  intervalMilliseconds)` (line 136) and `virtual void stop () = 0` (line 138).
- `public.sdk/source/vst/vstpresetfile.h`: `class PresetFile` (line 92) with chunk types
  `kComponentState`, `kControllerState`, `kMetaInfo`, `kChunkList` (lines 70–74) and static
  `savePreset` / `loadPreset` (lines 177–186).

## Übersub presets (its `docs/PLAN.md` §7)

Sources `presets/source/<Preset Name>.txt` (`Parameter Name = value`), generated
`presets/factory/<Preset Name>.vstpreset` committed, component state only (no controller chunk,
so loading never changes the view), written through the SDK's `PresetFile`; `preset_tool write`
and `check`, ctest `preset-drift`; installed to `~/Library/Audio/Presets/Reuben Durham/Übersub/`
("The folder must be the display name with its umlaut").
