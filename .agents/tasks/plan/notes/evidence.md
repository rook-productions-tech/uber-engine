# Evidence gathered for docs/PLAN.md (planning pass 1)

All Übernome reads are from the export of `known-good-2026-12-15` in
`.agents/tasks/plan/ubernome-known-good/` (setup step). `git -C ubernome rev-parse
'known-good-2026-12-15^{commit}'` printed `bad05e19176ba8378967c0222e2be03b71e23691`.

## Reference compiler runs headless under Node

`reference-probe.mjs` (this folder) imports `public/js/lib/storage.js` (`loadExercise`) and
`public/js/lib/compiler.js` (`compilePlan`) from the export and walks the first events of every
`public/presets/example-*.json`. Run from the export root with Node v25.9.0:

```
example-55z.json 0@0 t=0+0 | 1@0 t=0+0 | 0@1/8 t=3/20+0
example-accent-shift.json 0@0 t=0+0 | 0@1/16 t=3/16+0 | 0@1/8 t=3/8+0
loaded 70 failed 0
```

## Corpus statistics (python over public/presets/)

- index.json: format `ubernome-examples` version 2, 2 collections, 18 categories, 70 examples;
  tiers simple 22, advanced 35, bonkers 13. Example keys: attribution, categories, id,
  sourceType, summary, tags, tier, title.
- Every étude file has schemaVersion 8.
- Streams per étude: 1 stream 27, 2 streams 34, 3 streams 7, 4 streams 2. Extra stream kinds:
  meter 47, poly 7.
- Tempo events: 84 in total; 70 plain `{at, bpm, unit}`, 5 with `ratio`, 5 with `modulation`,
  4 with `ramp`. Ratio and modulation events also store the resolved `bpm`.
- 12 loops, all with keys after, enabled, from, repeats, streamPhase, to. 8 études have a count-in.
- 6 études use a bottom number outside powers of two (irrational); 2 store additive `terms`.

## Line counts (wc -l public/js/lib/*.js)

exercise 2864, timeline 987, notation 938, streams 901, compiler 600, musical-time 538,
notation-layout 455, note-values 450, scheduler-core 376, storage 345, tempo-ratio 343,
notation-svg 325, shortcuts 313, fraction 214, examples 206, panel-state 172, cycle-window 171,
smufl 158, templates 154, bundle 152, prefs 137, beat-layout 129, interop 106, limits 105,
history 95, notation-highlight 93, voices 88, attack-nav 74, notes-format 69, tap-tempo 49,
branding 29, theme 22, escape 11. Total 11669.

## VST3 SDK facts (ubersub/external/vst3sdk, tag v3.8.1_build_84)

- `pluginterfaces/vst/ivstprocesscontext.h`: state flags kPlaying, kCycleActive, kRecording,
  kSystemTimeValid, kContTimeValid, kProjectTimeMusicValid, kBarPositionValid, kCycleValid,
  kTempoValid, kTimeSigValid, kChordValid, kSmpteValid, kClockValid; fields sampleRate,
  projectTimeSamples, systemTime, continousTimeSamples, projectTimeMusic, barPositionMusic,
  cycleStartMusic, cycleEndMusic, tempo, timeSigNumerator, timeSigDenominator, chord,
  smpteOffsetSubframes, frameRate, samplesToNextClock.
- `ivstaudioprocessor.h`: IProcessContextRequirements flags kNeedSystemTime …
  kNeedTransportState; plug-in categories include kFxDelay, kFxDynamics, kInstrument,
  kInstrumentDrum.
- No WKWebView or WebView2 anywhere in the SDK tree (grep, empty).
- `pluginterfaces/vst/` has ivstmidimapping2.h, ivstmidilearn.h, ivstdataexchange.h.

## Pass 2 additions (read while resolving review.md)

- Schema versions of the `exercise` embedded in `test/fixtures/golden-*.json` (node, 65 files):
  v1 11, v2 9, v3 6, v4 26 (17 compiler + all 9 notation), v5 8, v7 1, v8 4.
- `test/golden.test.js` `v4Of(g)`: full `migrate` for every fixture, except the `BEYOND_V1` set
  (golden-two-sections), which goes through `v7ToV8(v6ToV7(v5ToV6(v4ToV5(v3ToV4(v2ToV3(v1ToV2(…)))))))`
  because `migrate` refuses it. `test/compiler.test.js` lines 26–30 does the same with `v1ToV2` only.
  `test/notation.test.js` line 582: notation fixtures are schema 4, run through `migrate`.
- `fraction.js`: header says "checks each intermediate"; `safe()` at line 10; `add` lines 95–96,
  `mul` lines 108–109, `cmp` uses `sub` when denominators differ; `floorDiv` via `div`→`mul`;
  `mod` via `sub`, `mul`, `frac`; `lcmInt` line 164.
- `exercise.js` `migrate` (line 2232): newer schema message at line 2239; `MIGRATIONS` line 2224;
  `validateExercise` line 1816; `canonical` line 2787; 169 lines contain `ctx.add` (grep -c).
- `compiler.js` `checkPlayable`: two refusals, `TOO_COMPLEX` (path `/sections/0/tempo/0/bpm`,
  "Tempo is too complex to play exactly.") and path `''` "This exercise cannot be played."
- `storage.js` line 25: `loadExercise`.
- The export holds `test/` (helpers: fake-audio.js, fake-sink.js, golden.js, notation-golden.js,
  notation-worst-case.js).
- VSTGUI `vstgui4/vstgui/lib/platform/mac/cfontmac.mm` line 45 (`RegisterBundleFonts`) registers
  `ttf`, `ttc`, `otf` only. Übersub `docs/DESIGN-ui.md` line 320 says the same.
- Übernome `public/fonts/bravura/README.md`: source https://github.com/steinbergmedia/bravura/releases/tag/bravura-1.482,
  assets `Bravura.woff2` and `OFL.txt` only.
