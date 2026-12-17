# Über Engine: implementation plan

Status: **draft for Reuben's approval.** No code is written, and `uber_engine` is not made a git repository, until Reuben approves this plan (FEASIBILITY §2, decision 6). Every item marked **Reuben's call** is open and is not settled here; §19 lists them all.

Sources read for this plan:
- `docs/FEASIBILITY.md` (the approved feasibility study) and `Resources/Ubernome_Engine_Design.md` (the brief).
- Übernome at the tag `known-good-2026-12-15` (commit `bad05e19176ba8378967c0222e2be03b71e23691`), read from an export of the tag in `.agents/tasks/plan/ubernome-known-good/`, never from the working tree. Files are cited as `known-good-2026-12-15:<path>`.
- Übersub (`/Users/reuben/repos/personal/ubersub`): `AGENTS.md`, `docs/PLAN.md`, `docs/DESIGN-ui.md`, `CMakeLists.txt`, `plugin/processor.cpp`, `tests/test.h`, and the VST3 SDK headers in its `external/vst3sdk` submodule (tag `v3.8.1_build_84`).
- Übernome's tests at the tag, for how the goldens are loaded: `known-good-2026-12-15:test/golden.test.js` (`v4Of`), `test/compiler.test.js`, `test/notation.test.js` and `test/helpers/golden.js`.
- VSTGUI's font registration in Übersub's submodule (`vstgui4/vstgui/lib/platform/mac/cfontmac.mm`).
- Supporting notes: `.agents/tasks/plan/notes/evidence.md` (corpus counts, line counts, fixture schema versions, SDK facts) and `.agents/tasks/plan/notes/reference-probe.mjs` (the headless run of the reference compiler, §14.2).
- Revision 2 resolves the first review (`.agents/tasks/plan/review.md`).

## Contents

1. Goal and scope
2. Decisions
3. Architecture
4. Port map
5. Exact arithmetic
6. Clocks and the polytempo model
7. Host adapter
8. Real-time threading model
9. Pattern format, state and v8 import
10. Presets
11. Notation port
12. UI spike
13. Products: first prototypes
14. Testing strategy
15. Repository layout
16. House rules (proposed)
17. Milestones
18. Risks
19. Open decisions
20. Appendix: facts this plan relies on

## 1. Goal and scope

Über Engine is a portable C++17 rhythm and timing engine. It answers one question per audio block: which rhythmic events fall in this block, at which sample offsets, and where is each stream in its cycle. Four VST3 products are thin shells around it:

| Product | VST3 shape | What an event means |
|---|---|---|
| Übernome VST3 | Instrument, stereo audio out | A click |
| MIDI sequencer | Instrument with an event output bus | A note-on and its note-off |
| Übergate | Audio effect with MIDI in | A gate opening |
| Übertap | Audio effect with MIDI in | A delay tap |

In scope for this plan: the engine port from Übernome's `public/js/lib/` at the tag (schema v8), a new polytempo model on the host clock, the host adapter, the threading model, the pattern format and v8 import, presets, the notation port, a UI spike, a first prototype of each product, the testing strategy, the repository layout and house rules, and ordered milestones.

Out of scope: porting Übernome schema v9 or later (decision 4), Windows builds (designed for, built later, as Übersub PLAN §9), an Audio Unit, MIDI file export, Übertap pitch shifting and Übergate MIDI rhythm capture (brief: roadmap and stretch items), and any final product editor before the UI spike has been judged.

## 2. Decisions

### 2.1 Reuben's decisions (FEASIBILITY §2)

| # | Decision | What this plan does with it |
|---|---|---|
| 1 | One engine for instruments and effects | `engine/` and `host/` hold no VST3 code. Each product is a shell (§3, §15). |
| 2 | The Cubase clock is king; the engine may run at a ratio of it, per stream | Every stream position is a pure function of the host position (§6). |
| 3 | The UI is to be explored; the notation is kept | Notation is ported (§11). The editor follows a spike (§12). |
| 4 | Baseline is `known-good-2026-12-15` (schema v8); several polymeter and polytempo streams replace the newer Übernome work | v8 is the only import format (§9.4). Per-stream clocks are new work (§6). |
| 5 | Übernome may be read and run, at the tag only | The reference is a frozen export of the tag (§14.1). |
| 6 | `uber_engine` becomes a git repository only if the investigation is positive | `git init` is the first step of M0, after approval (§17). |

### 2.2 Choices this plan makes

These are engineering choices with one recommended answer each. Reuben can overturn any of them on review.

| Topic | Choice | Why |
|---|---|---|
| Repository | One repository, one CMake build, four product targets | The products share the engine, host adapter, state container, preset tool and notation view. One build keeps them in step. |
| SDK | VST3 SDK as a submodule pinned to `v3.8.1_build_84`, the tag Übersub uses | Proven toolchain, same quirks already solved in Übersub's `CMakeLists.txt`. |
| Fraction bound | Exact fractions in `int64_t` storage, but values bounded by 2^53 − 1 like JavaScript safe integers | Refusals then match the reference exactly (§5). The bound is one constant to raise later. |
| Driver axis | The engine maps a generic driver position (host quarter notes, or seconds for parity tests) to stream positions | Parity tests run the same code at a seconds driver, and D1 option (b) needs a seconds driver too (§6.1). |
| Import | v8 only. Older Übernome files are refused with "open it in Übernome and export it again" | Every bundled étude is v8 (§20), and Übernome at the tag writes v8. The one corpus with older documents is the golden fixtures: 61 of the 65 embed v1–v7 exercises (§20). Their inputs are migrated once by the frozen reference's own `migrate` and committed as v8 files (§14.3), so the C++ port does not need the v1–v7 migrations (`known-good-2026-12-15:public/js/lib/exercise.js`, `MIGRATIONS`). |
| Pattern format | A new JSON format, `uber-pattern` version 1, that separates rhythm from each product's interpretation (§9) | A rhythm authored once can be reused by every product (brief). JSON keeps it diffable and close to v8. |
| Count-in | Kept in the data, not played when host-synced | The host owns pre-roll and its own click. Only matters if D4 adds a self-clocked mode. |
| Live edits while playing | A new plan applies at the next reference bar line, as Übernome's default `tempoPolicy` `bar` (`known-good-2026-12-15:public/js/lib/prefs.js`) | Avoids mid-bar jumps; reuses a known behaviour. |
| Compilation thread | The main thread, synchronously, with a measured gate: if compiling the worst étude takes over 50 ms on this Mac, it moves to a worker `std::thread` | Simplest correct design first; the threshold makes the move a measured decision. |
| Click guard | The 20 ms per-stream spacing (`MIN_CLICK_INTERVAL_MS`) is enforced inside the block query at run time, not only at validation | The host tempo is not known at compile time, and the guard is what bounds the event buffer (§6.6, §6.7). |

## 3. Architecture

```
 pattern JSON / v8 JSON ─► engine/io (parse, validate, import) ─► engine model (Pattern)
                                                                        │ compile (main thread)
                                                                        ▼
 ProcessContext ─► host/ adapter ─► BlockTime ─► engine query on an immutable Plan ─► EventBuffer
                                                                        │                 │
                                     products/<p>/dsp (click, gate, taps, MIDI) ◄─────────┘
 engine/notation (model, layout, draw list) ─► ui/ renderer (VSTGUI or web view, §12)
```

| Layer | Contents | Rules |
|---|---|---|
| `engine/core` | Fractions, limits, note values, ratios and modulations, meters, musical time, tempo maps, stream clocks, the compiler and the block query | Pure C++17, no SDK, no globals, no platform APIs. The query path does not allocate, lock, log or throw. |
| `engine/io` | JSON parser and writer, the `uber-pattern` reader and writer, the v8 importer, validation | Pure C++17. Allocates; main thread only. |
| `engine/notation` | Notation model, layout and SMuFL metrics, output as a renderer-neutral draw list | Pure C++17. Main thread only. |
| `host/` | ProcessContext adapter on a plain struct, discontinuity detection, sample offsets, plan exchange | Pure C++17 (the SDK struct is copied into a plain struct by the shell), so it runs in offline tests. |
| `shell/` | Shared VST3 glue: state container, IBStream I/O, parameter table helpers, DataExchange live state, preset tool library | VST3 SDK allowed. |
| `ui/` | Shared VSTGUI views (or the web-view bridge after D5) | VSTGUI allowed. |
| `products/<p>/` | Each product's IDs, parameters, processor, controller, factory and pure `dsp/` | `dsp/` is pure C++17 like `engine/core`. |

Dependencies point downward only: products → ui, shell → host → engine. `engine/` never includes `host/`, `shell/`, `ui/` or `products/`. A CMake check (each library links only what its layer allows) and a header test (§14.6) enforce it.

## 4. Port map

### 4.1 Module by module

Line counts are from `wc -l` on `known-good-2026-12-15:public/js/lib/*.js` (11,669 lines in total). "Port" means a faithful translation tested against the reference; "redesign" means the concept carries over but the code does not; "drop" means nothing is ported.

| Übernome module (`known-good-2026-12-15:public/js/lib/`) | Lines | Action | C++ target | Notes |
|---|---|---|---|---|
| `limits.js` | 105 | Port | `engine/core/limits.h` | Import-free leaf, as in Übernome. `MAX_STREAMS` becomes the product limit; a separate compile-time capacity sizes buffers (D3). |
| `fraction.js` | 214 | Port | `engine/core/fraction.{h,cpp}` | Cross-reduce, checked arithmetic, overflow is an error, never rounding (§5). |
| `note-values.js` | 450 | Port (maths), port later (formatters) | `engine/core/note_values` and `engine/notation/format` | `convert`, `secondsPerWhole`, `unitInfo`, `meterUnit` are timing. `formatTempo`, `formatMeter` and the other formatters feed notation marks and the UI. |
| `tempo-ratio.js` | 343 | Port | `engine/core/tempo_ratio` | Ratio parser (`parseTempoRatio`, `ratioFactor`), free-text modulation parser (`parseModulation`, `modulationFactor`) and the note glyph table. Messages port as error codes plus English text. |
| `musical-time.js` | 538 | Port and generalise | `engine/core/musical_time`, `tempo_map`, `stream_cycle` | Layout, coordinates, swing offsets, stream cycles, pass shifts, training gains, tempo map. Seconds become a generic driver axis (§6.1). |
| `exercise.js` | 2,864 | Split | `engine/io/validate`, `engine/core/meter`, `engine/core/tempo_resolve`; editing deferred | Port the document model, meter parsing (`parseMeterText`, `meterIssue`), `resolveTempo`, `timingIssue`, `exactnessLcm` and `validateExercise`. Defer the edit operations (`setMeter`, `setDivisions`, …) to the editor milestone (M10), after the UI spike. Drop `migrate` and v1–v7 from the C++ code; the reference's `migrate` still produces the v8 inputs of the ported goldens (§2.2, §14.3). |
| `compiler.js` | 600 | Port and generalise | `engine/core/compiler`, `engine/core/query` | `compileScore`, `planRoute`, pass table, k-way stream merge, coincidence, `firstBoundaryAtOrAfter`, `checkPlayable`. The lazy generator becomes a cursor over an immutable plan that writes into a caller-owned buffer (§6.6). |
| `streams.js` | 901 | Split | `engine/core` (cycle and coincidence maths); editing deferred | Port `barsCoincide`, `firstBarCoincidence`, `streamsCoincide`, `realignInfo` (cycle and realignment display). Defer the edit operations (`addPolyStream`, `setStreamOffset`, …) to M10. |
| `timeline.js` | 987 | Split | `engine/core` (read side); editing deferred | Port `flatten`, `governingTempo` and `startBar`. Defer bar, section, tempo and loop editing to M10. |
| `scheduler-core.js` | 376 | Redesign | `host/` and `engine/core/query` | The look-ahead timer is replaced by the per-block query. Keep: apply points at bar or beat lines, `isStructural`, the per-stream guard (`STREAM_GUARD_S`). |
| `voices.js` | 88 | Port | `products/ubernome/dsp/voices` | Click voice table, `voiceParams`, `panCompensation`. The limiter is reimplemented as a plug-in limiter; `LIMITER` constants are a starting point, not a parity target (Web Audio's compressor is not portable). |
| `examples.js` | 206 | Port | `engine/io/etude_index` | `parseExampleIndex`, `exampleMatches`, `groupExamples`, `filterChoices`, `sourceLine` for the étude browser (§10.1). |
| `notes-format.js` | 69 | Port | `engine/io/notes_format` | Splits étude notes into What it is / Listen for / Try / Source / Attribution. |
| `notation.js` | 938 | Port | `engine/notation/model` | §11. |
| `notation-layout.js` | 455 | Port | `engine/notation/layout` | §11. |
| `smufl.js` | 158 | Port | `engine/notation/smufl` | Bravura 1.482 metrics (`BRAVURA_VERSION`). |
| `notation-svg.js` | 325 | Redesign | `engine/notation/draw_list` plus a renderer in `ui/` | The SVG node tree becomes a draw list; an SVG writer is kept only if D5 picks the web view. |
| `notation-highlight.js` | 93 | Port | `engine/notation/highlight` | Live note highlight from held attacks. |
| `cycle-window.js` | 171 | Redesign | `ui/` after the spike | Cycle view window maths; its successor depends on the UI. |
| `beat-layout.js` | 129 | Redesign | `ui/` after the spike | Rhythm bar cell widths. |
| `tap-tempo.js` | 49 | Drop | – | The host owns the tempo. Revisit only if D4 adds a self-clocked mode. |
| `storage.js`, `bundle.js`, `interop.js`, `prefs.js`, `history.js` | 345, 152, 106, 137, 95 | Drop (concepts reused) | – | Browser storage and bundles are replaced by VST3 state and presets (§9, §10). `loadExercise`'s order (migrate, validate, check playable) is kept in the importer. Undo history is redesigned with the editor. |
| `templates.js`, `attack-nav.js`, `shortcuts.js`, `panel-state.js` | 154, 74, 313, 172 | Redesign later | `ui/` (M10) | Editing helpers, keyboard model and Simple/Advanced/Bonkers visibility. Reused as references when the editor is built. |
| `theme.js`, `branding.js`, `escape.js` | 22, 29, 11 | Drop | – | Web-only. |

The DOM and Web Audio glue in `known-good-2026-12-15:public/js/` (7,082 lines, `main.js`, `audio-engine.js`, `notation-view.js` and others) is not ported. `audio-engine.js` and `notation-view.js` are read as behaviour references for the click chain and the notation rebuild rules.

### 4.2 Layer dependencies in C++

The C++ layering keeps Übernome's rules (its AGENTS.md "Layer dependencies" rule) wherever a module survives:

| C++ module | May include |
|---|---|
| `limits.h` | nothing (leaf) |
| `fraction` | `limits.h` |
| `tempo_ratio` | `fraction`, `limits.h` |
| `note_values` | `fraction`, `tempo_ratio` |
| `meter` | `fraction`, `note_values`, `limits.h` |
| `musical_time` | `fraction` |
| `tempo_map`, `stream_cycle` | `fraction`, `musical_time` |
| `stream_clock` (new, §6) | `fraction`, `musical_time`, `tempo_map` |
| `pattern` (model types) | `fraction`, `note_values`, `meter`, `limits.h` |
| `tempo_resolve` | `pattern`, `tempo_ratio` |
| `compiler`, `query` | `fraction`, `musical_time`, `tempo_map`, `stream_cycle`, `stream_clock` (never `pattern` or `engine/io`, mirroring "compiler.js must not import exercise.js") |
| `engine/io/*` | any `engine/core` module |
| `engine/notation/model` | `fraction`, `musical_time`, `note_values`, `limits.h`, `stream_clock` (never `pattern` editing code) |
| `engine/notation/layout` | `fraction`, `smufl` |
| `engine/notation/smufl` | nothing (leaf) |

The compiler takes a validated, lowered `ScoreInput` struct, not the document, exactly as `compileScore` takes a validated document and reads only what it needs. The lowering from `Pattern` to `ScoreInput` lives in `engine/io`.

## 5. Exact arithmetic

- **Fractions.** A `Fraction` is `{ int64_t n, d }`, reduced, `d > 0`. Every operation cross-reduces before multiplying, as `known-good-2026-12-15:public/js/lib/fraction.js` does.
- **Overflow checks mirror the reference step by step.** `fraction.js` checks each intermediate, not only results: every value it passes to `safe()` is checked against `kFractionBound = 2^53 − 1` in the same order in C++. That covers `frac`'s inputs; `add`'s `da·b.d`, `a.n·db`, `b.n·da` and their sum (lines 95–96); `mul`'s two cross-reduced products (lines 108–109); `lcmInt` (line 164); and everything built on them. So `div` and `floorDiv` (through `mul`), `mod` (through `sub`, `mul` and `frac`) and `cmp` (through `sub` when the denominators differ) overflow exactly where the reference does, which means a *comparison* can be "too complex". `cmp`'s equal-denominator path (`a.n − b.n`, unchecked in the reference) cannot overflow `int64_t` for values within the bound. Unit tests pick operands so that one intermediate lands exactly on 2^53 − 1 (accepted) or just above it (refused), for `add`, `mul`, `cmp`, `floorDiv` and `mod`, and the reference dumps record the same cases (§14.2, §14.6). Products are checked with a portable division test, not compiler built-ins (`CMAKE_CXX_EXTENSIONS OFF`, MSVC later). Overflow returns an error status; it never rounds and never throws on the audio thread. On the main thread, compile and validate report it as "too complex", like `checkPlayable`'s `TOO_COMPLEX`.
- **Why the JavaScript bound.** With the same bound, a document the reference refuses as too complex is refused here too, so the differential tests (§14.2) cover refusals as well as events. Raising the bound later is one constant and a new set of tests.
- **Time.** Übernome's `Time = { exact, approx }` (`known-good-2026-12-15:public/js/lib/musical-time.js`) is kept: an exact rational part plus a float part that only ramp interiors contribute. On the driver axis it becomes `DriverTime { Fraction exact; double approx; }`.
- **Bounded magnitudes.** Long runs never form unbounded fractions. Pass shifts go through `splitShift` (Δ = q·C + rest), and pass start times are one multiplication each, never a running sum (DESIGN-phase4 §4.4, `known-good-2026-12-15:docs/DESIGN-phase4.md`).
- **Floats only at the boundary.** A float appears only when an exact driver position is converted to a sample offset, when a ramp's logarithm is evaluated, and in notation layout. Nothing accumulates in floats.

## 6. Clocks and the polytempo model

### 6.1 Axes

There is one physical clock, the host, and three kinds of musical axis:

| Axis | Unit | Source |
|---|---|---|
| Driver axis `h` | Host quarter notes (`projectTimeMusic`) in host-synced mode. Seconds in parity tests, and in host-seconds mode if D1 picks it | The host adapter, per block |
| Reference axis `x` | Whole notes of the pattern's timeline (Übernome's `abs`) | The reference clock maps `h → (pass, x)` |
| Stream axis `s_i` | Whole notes of stream i's own cycle | Stream i's clock |

In Übernome the reference tempo map gives seconds from `x` (`secondsAt`, `segmentElapsed`), and every extra stream shares the reference's `x` axis: a poly or meter stream is a cycle laid on `x` with an offset and a pass shift (`known-good-2026-12-15:public/js/lib/compiler.js`, `streamItems`). There is no per-stream tempo at the tag.

### 6.2 The reference clock

The reference clock is a port of Übernome's tempo map with the unit generalised. Übernome's constant segment gives elapsed seconds `60·Δx / rate` (rate in whole notes per minute); a ramp gives `C·ln(1 + u)` with exact `C` and `u` (`segmentElapsed`). The port replaces the constant `60` by a driver scale `k`:

- Seconds driver: `k = 60` (identical to Übernome, used for parity).
- Host-quarter driver: `k = 4·R`, where `R` is a reference rate in whole notes per minute. The elapsed span in host quarters is then `Δh = 4·R·Δx / rate`: at a pattern rate equal to `R`, one pattern whole note lasts four host quarter notes, and at twice `R` it lasts two. The ramp formula takes the same `k`.

Pass structure (lead, loop repeats, tail, the forever cycle) is ported unchanged from `planRoute`: each pass's start on the driver axis is one exact multiplication from the pass index, as `passInfo` does. Locating into the middle of a cue is a lookup: the pass containing `h` comes from `passIndexAt` (a float search followed by exact checks), and `x` from the segment containing it.

The route used under the host is the canonical playthrough from bar 1 (`startBar` 0, `loopsDone` 0, no count-in), anchored at a host position `hAnchor` (default 0, the project start; a product parameter can move it). Before `hAnchor`, the pattern is silent; a stream with an offset still wraps into the first bar, as in Übernome.

What `R` is, and so what an absolute BPM inside a pattern means, is **D1 (Reuben's call)**. The clock code is the same under every D1 option; only how `R` and the driver are chosen differs (§6.8).

### 6.3 Stream clocks

Each stream has a clock that maps the driver axis to its own axis. Three clock kinds cover v8 and every polytempo option under discussion:

| Clock kind | Stream position | Covers |
|---|---|---|
| `reference` | `s = x` (the stream shares the reference axis, with offset and pass shift as in v8) | Every v8 stream. The spec's "follows main". |
| `linked` | `s = a + (p/q)·x`, an exact linear map of the reference position | A live ratio to the main tempo: the stream keeps p:q of the reference tempo through reference ramps and tempo events, exactly. |
| `own` | `s` from the stream's own tempo map against the driver axis | A stream with its own tempo, ratio events, modulations and ramps, independent of the reference's tempo events. A constant own tempo is the spec's "stable initial ratio" or "independent BPM" (D1 decides which). |

A `linked` clock is cheap and exact because the reference already resolves to `x`; the stream never integrates anything itself. An `own` clock is a second tempo map of the same type as the reference's, keyed by the stream's own position.

Phase rules carried over from Übernome: offsets are phase shifts in the stream's own whole notes (`0 ≤ offset < C`), training gains use the stream's cycle index, mute and solo never touch timing (DESIGN-phase4 §5.2, §5.3). For `own` clocks the pass shift Δ comes from the stream's own position, not the reference's passes, so a global loop does not reset an `own` stream unless the loop says so (the spec's "local pattern repetition" default, `known-good-2026-12-15:Resources/ubernome-polytempo-spec-v1.md` §5). How a pattern loop treats `own` streams (preserve phase or reset all) is part of D2.

### 6.4 Stream tempo events

Übernome tempo maps are keyed by the axis they time: the reference map by `x`. A stream's `own` map is therefore naturally keyed by its own position `s` (stream-local events). Events at host positions, or at reference positions, are the alternative (spec §4.3). Where stream tempo events live is **D2 (Reuben's call)**. The engine does not need the answer to be built:

- Stream-local events go straight into the stream's own map.
- Events at reference or host positions are converted at compile time to the stream's own positions by mapping the event position through the stream's clock up to that point. For constant segments this is exact. For a ramp that ends at a host position, the end is found with the float inverse (Übernome's `segmentPositionAt` form) and the event is refused if it cannot be made exact; that refusal rule is part of D2.

Either way the run-time representation is one tempo map per `own` stream. The ratio language carries over unchanged: `a:b` is previous:new (new = previous × b/a, `known-good-2026-12-15:public/js/lib/tempo-ratio.js`), relative to the immediately preceding effective tempo of the same stream (spec §3).

### 6.5 Ramps

Übernome ramps are linear in position (`rateIn`: rate linear in `x`) with curve `beats`, timed by `C·ln(1 + u)` and inverted for display by `expm1` (`segmentPositionAt`). The port keeps this form on the driver axis: the forward map (position → driver) is used to place events, so events stay exact in position and float only in driver time; the inverse is used only to find the stream's phase at a block start and for display. Host tempo ramps need no special code, because the driver axis is host quarter notes: a stream at a fixed ratio follows whatever Cubase does.

### 6.6 The block query

The compiler produces an immutable `Plan`: the reference layout and attacks, the pass table, the tempo maps, each stream's cycle (attacks sorted by cycle offset, as `streamCycle`) and clock.

The query returns every event whose sample index falls in the block, in strict order (by driver position, ties by stream index, as `scorePassEvents`), written into a caller-owned fixed-capacity buffer. Its signature and cursor are below.

- Per stream it finds the first cycle at or after the window start (one inverse, then exact forward checks), then walks attacks forward, like `streamItems`.
- Each event carries Übernome's fields (`pass`, `abs`, `coord`, `kind`, `level`, `downbeat`, `attack`, `barIndex`, `stream`, `streamCoord`, `cycle`, `train`, `coincident`) plus three new ones: its driver time, its absolute sample index (§7.2) and its `span`, the exact planned distance to the next attack of the same stream (the gate and sequencer need a duration; Übernome events have none). `span` comes from the plan and is not changed by the guard below.

The query is resumable and keeps its state in a caller-owned cursor:

`query(plan, cursor, window, out) → { count, done }`

- `window` is the block's sample range `[s0, s0 + numSamples)` with the conversion from driver positions to absolute samples (§7.2). Internally it searches the driver range widened by δ on each side (§7.2), but the sample index is the only test of membership.
- `cursor` holds, per stream, the next attack to consider, the last emitted event's identity (`pass`, `cycle`, attack index) and its absolute sample index. A flush resets it (§7.3).
- **The 20 ms guard runs inside the query.** Per stream, an event whose sample index is less than the last emitted index plus `guardSamples = ceil(MIN_CLICK_INTERVAL_MS / 1000 × sampleRate)` is dropped and counted. This is Übernome's `STREAM_GUARD_S` rule moved from the scheduler into the query, so every product gets it and the buffer bound below holds whatever the host tempo or a stream's ratio.
- **Capacity.** `capacity = kMaxStreams × (ceil(maxSamplesPerBlock / guardSamples) + 1)` events, with `maxSamplesPerBlock` and `sampleRate` from `setupProcessing`, where the buffer is allocated. With the guard in the query, one block can never hold more events than that.
- **Nothing is dropped for space.** If `out` fills before the window is done (only possible when a caller passes a smaller buffer, as the tests do on purpose), the query returns with the cursor where it stopped and the caller calls again until `done` is true.
- Coincidence is computed per group of equal positions across streams, as Übernome does, but only among streams on the same axis. Across axes (polytempo), exact coincidence needs equal driver positions, which constant exact ratios give and ramps do not; the plan computes it where it is exact and marks it unknown otherwise.

### 6.7 Limits under a host clock

Übernome validates click spacing at the pattern's own tempo (`timingIssue`, `minIntervalOk`). Under the host, the tempo can change at any time, so:

- Validation runs at the reference host tempo implied by D1, so imports behave as in Übernome.
- At run time the block query applies a per-stream minimum spacing of `MIN_CLICK_INTERVAL_MS` (20 ms) in samples (§6.6): an event closer than that to the previous emitted event of the same stream is dropped and counted, as `STREAM_GUARD_S` drops clicks across apply points. The rule is the same for every product, because it is also what bounds the event buffer. Each product's live state shows the drop count, so a user who pushes the host tempo too far sees why events vanish.
- Parity runs (§14.2) assert zero guard drops: every étude passes Übernome's own spacing check at its own tempo, so a drop there is a port bug.
- `MAX_CLICKS` (4096) bounds compile cost per pass, independent of tempo.

### 6.8 How the open decisions plug in

| Decision | Engine impact |
|---|---|
| D1 absolute BPM | Chooses `R` and the driver for each clock. Option (a): `R` is fixed per pattern (for an imported étude, its first tempo), driver = host quarters. Option (b): driver = host seconds since `hAnchor`. Both use the same clock code. |
| D2 event placement | Chooses which event positions the format accepts and how loops treat `own` streams. One run-time map either way. |
| D3 stream count | Raises the product limit up to the compile-time capacity; parameter ID blocks are reserved per stream slot (§13.1). |
| D4 self-clocked mode | Adds a driver from an internal sample counter. No engine change. |

## 7. Host adapter

### 7.1 What it reads

The adapter declares its needs through `IProcessContextRequirements` (`ivstaudioprocessor.h`: `kNeedProjectTimeMusic`, `kNeedTempo`, `kNeedCycleMusic`, `kNeedTransportState`, `kNeedTimeSignature`, `kNeedBarPositionMusic`, `kNeedContinousTimeSamples`) and reads, per block, from `ProcessContext` (`ivstprocesscontext.h`): `state` (`kPlaying`, `kCycleActive`, and the validity flags), `sampleRate`, `projectTimeSamples`, `continousTimeSamples`, `projectTimeMusic`, `cycleStartMusic`, `cycleEndMusic`, `tempo`, `timeSigNumerator`, `timeSigDenominator` and `barPositionMusic`. The shell copies these into a plain `HostBlock` struct, so `host/` has no SDK dependency and runs offline.

Übersub reads only the play state (`plugin/processor.cpp`, `process`: `kPlaying` edge → `allNotesOff`), so everything below is new.

### 7.2 Block time

For each block the adapter produces `BlockTime { s0, numSamples, h0, samplesPerQuarter, playing, seek, wrap }`:

- `s0 = projectTimeSamples`; `h0 = projectTimeMusic`; `samplesPerQuarter = 60 · sampleRate / tempo`. The host's `h0` is taken as truth for every block; the adapter never carries a predicted `h1` forward.
- If `kProjectTimeMusicValid` is missing, `h0` is derived from `projectTimeSamples` and `tempo` (correct only at a constant host tempo; logged as a degraded mode). If `kTempoValid` is missing, the last valid tempo is held; with none, the product stays silent.
- **Sample index.** An event at driver position `hE` gets the absolute sample position `a = s0 + (hE − h0) · samplesPerQuarter` and the absolute sample index `ceil(a − ε)` with `ε = 1e-6` samples. The exact `hE` (a fraction, or a `DriverTime` with a float part) is converted to `double` once, and the comparison is made on doubles; nothing is converted back to a fraction.
- **Membership is the sample index alone.** The query searches the driver range `[h0 − δ, h0 + numSamples / samplesPerQuarter + δ)`, with δ two samples' worth of quarters, and keeps an event only if `s0 ≤ index < s0 + numSamples`. Searching wider than the block means an event that the host's next `h0` moves across a block edge is still seen.
- **No doubles, no losses.** The per-stream cursor (§6.6) holds the last emitted event. An event at or before it is skipped, so an event seen by two widened windows is emitted once. An event after it whose index is below `s0` (it fell between blocks because the host's `h0` moved by less than δ) is emitted at offset 0, never lost. A flush resets the cursor.
- Targets: identical sample indices for every block size at a constant tempo; under host tempo changes, at most one sample of difference between block sizes. Both are measured by the tests in §14.4, not assumed.

### 7.3 Discontinuities

Jumps are detected in the sample domain. A host tempo change makes `projectTimeMusic` drift from any prediction by an amount that grows with block size and the size of the change (for example, about 3.6e-4 quarters per 1024-sample block at 48 kHz with a 1 BPM step per block), so music-time differences are information, never a reason to flush.

| Condition | Detection | Engine action |
|---|---|---|
| Start | `kPlaying` rises | Reset the cursor; query from the block. Nothing is replayed (every position is a lookup). |
| Stop | `kPlaying` falls | Product flush (§7.4). No events while stopped (unless D4 adds a self-clocked mode). |
| Seek or jump | Playing, and `projectTimeSamples ≠ prev.projectTimeSamples + prev.numSamples`. When `kContTimeValid` is set, `continousTimeSamples` advancing by exactly `prev.numSamples` while project time jumps confirms a seek rather than a dropout; the M0 probe records which Cubase sends | Flush, reset the cursor, query from the new block. |
| Cycle (loop) wrap at a block edge | A seek (above) whose new `projectTimeMusic` is within one block of `cycleStartMusic` while `kCycleActive` | Same as a seek; recorded as a wrap for the tests. |
| Cycle wrap inside a block | `kCycleActive` and the block's music end `h0 + numSamples / samplesPerQuarter` passes `cycleEndMusic` with sample continuity | Split the block at the wrap sample: query up to the wrap, flush, query from `cycleStartMusic` for the rest. Whether Cubase ever delivers a wrap inside a block is measured in M0 (§17); the split is implemented either way. |
| Pre-roll | `h0 < hAnchor` (negative project time during pre-roll) | Silence before the anchor; no flush needed. |
| Tempo change, including tempo-track ramps | `tempo` differs from the previous block, or `projectTimeMusic` drifts, with sample continuity | Never a discontinuity, whatever the size of the drift: positions are in host quarters and the host's `h0` is truth. |
| Music jump with continuous samples | Sample continuity, but `projectTimeMusic` jumps by more than a block (for example the tempo track edited while playing) | No flush. The cursor skips events already emitted; events skipped by a forward jump are not played. Counted in the probe and tests. |
| Offline render | `processMode == kOffline` | Same code path. Acceptance is Übersub's null test (export equals playback, Übersub PLAN §10). |

### 7.4 Flush rules

Each product implements `flush(atSample)`, called on stop, seek and wrap; the adapter resets the query cursor (§6.6) at the same sample:

- Metronome: clicks already sounding decay on their own envelopes (the longest decay in `known-good-2026-12-15:public/js/lib/voices.js` is 0.060 s); no new clicks before the new position.
- Sequencer: a note-off for every held note at `atSample`, before any new note-on in the same block.
- Gate: close with the release time from the current level, then follow the new position (a position inside an open step opens with the attack time, never a jump in gain).
- Delay: queued taps are cancelled and recomputed from the new position. What happens to tails already in the buffer on a host seek or loop is **D19 (Reuben's call)**.

## 8. Real-time threading model

| Thread | Does | Never does |
|---|---|---|
| Audio (`process`) | Read parameters (atomics), take a new plan if one is pending, run the adapter, query events, run product DSP, handle MIDI commands, send live state | Allocate, free, lock, log, throw, parse, compile, file I/O |
| Main (host UI thread) | `setState`/`getState`, controller, editor, `IMessage` handling, parsing, validation, compilation, preset loading, notation layout | Touch audio buffers |
| Worker (only if the 50 ms gate fails, §2.2) | Compilation | Anything else |

**Plan exchange.** A single-producer, single-consumer handoff with four slots. Two are atomic pointers shared between the threads; two belong to the audio thread alone:

| Slot | Kind | Written by | Holds |
|---|---|---|---|
| `pending` | atomic | main (store), audio (take) | A published plan the audio thread hasn't taken |
| `staged` | plain, audio only | audio | A taken plan waiting for the next reference bar line |
| `active` | plain, audio only | audio | The plan the query runs on |
| `retired` | atomic | audio (store), main (take) | A plan the audio thread has finished with |

Audio thread, at block start:

```
if retired == null and (p = pending.exchange(null)) != null:
    if staged != null: retired.store(staged)        // a newer plan replaces the staged one
    staged = p
// if retired != null, pending is left alone this block: the main thread hasn't collected yet
if staged != null and (stopped or this block reaches the next bar line of active):
    if retired == null:
        split the block at the bar-line sample (immediately when stopped)
        events before the split come from active, events from the split on from staged
        retired.store(active); active = staged; staged = null
        reset the query cursor at the split (no product flush)
    else:
        keep staged; it applies at the following bar line once retired is free
```

Main thread:

- Before every publish: `delete retired.exchange(null)`, then `delete pending.exchange(newPlan)`. The second delete is safe because a plan still in `pending` was never seen by the audio thread.
- Also collect `retired` in `notify` (any `IMessage`), in `setState`, in `setActive(false)` (after processing has stopped, when `staged` and `active` are also freed) and in the destructor.

At most four plans exist at once, so memory stays bounded. While `retired` is full, nothing new is taken and nothing is retired, so the audio thread never stores into a full slot and the main thread never deletes a plan the audio thread still reads. A plan can apply one bar late if the main thread hasn't collected; a publish always collects first, so this only happens when two publishes land inside one bar.

**Slot banks** (Übergate, Übertap, §10.4) use the same exchange with a `Bank` in place of a `Plan`: an immutable object that owns the 16 compiled slot plans. A MIDI recall selects a plan inside the active bank, which is an index change with no ownership change. Changing one slot builds a new bank on the main thread (the unchanged plans are deep-copied there) and publishes it; bank memory is measured in M6 (§18).

**Parameters** follow Übersub: an array of atomics written by `setNormalised`, read at block start, with a `stateChanged` flag on `setState` (`plugin/processor.cpp`, `setState` and `loadSharedValues`).

**Live state** to the editor (per-stream position, cycle and phase, the held attacks for the notation highlight) goes through the SDK's `DataExchangeHandler`, one fixed-size block per audio block, as Übersub's `sendLiveState` does. The processor sends it only while the editor is open (Übersub's `kEditorOpenMessage`).

**Pattern edits** reach the processor as an `IMessage` carrying the pattern bytes (main thread to main thread), and the processor compiles in `notify`. The controller reads the same bytes in `setComponentState`, as Übersub's controller does.

**Checks.** An allocation counter (a replaced global `operator new` in the test binary) asserts zero allocations across the query and every product's process path. A ThreadSanitizer build of a stress test publishes plans in a tight loop while a fake audio thread consumes them (TSan is a compiler feature, not a dependency).

## 9. Pattern format, state and v8 import

### 9.1 `uber-pattern` version 1

A UTF-8 JSON document:

```json
{
  "format": "uber-pattern",
  "version": 1,
  "title": "…",
  "notes": "…",
  "timeline": { "sections": [], "loops": [], "countIn": { "bars": 0 }, "swing": {}, "distinctDownbeat": true },
  "streams": [
    { "id": "ref", "name": "", "kind": "reference", "training": null, "clock": { "kind": "reference" } },
    { "id": "st2", "name": "", "kind": "meter", "offset": "0", "swing": {}, "bars": [], "training": null, "clock": { "kind": "reference" } }
  ]
}
```

- `timeline.sections` keeps v8's sections, bars, beats, rhythms, levels, meters (irrational and additive, with `terms`) and tempo events (`bpm`, `unit`, `ratio`, `modulation`, `ramp`) unchanged, so the v8 validator rules port one for one.
- `streams[*]` keeps v8's stream fields except `audio`, which is sound, not rhythm (§9.3). `distinctDownbeat` moves into the timeline because it changes event levels (`eventLevel` in `compiler.js`), not only sound.
- `clock` is new. Version 1 accepts `{ "kind": "reference" }` only. `linked` and `own` (§6.3) are added in the format version that follows D1 and D2, with their exact fields decided then. A reader refuses a clock kind it does not know.
- Fractions are strings `"n"` or `"n/d"`, as in Übernome.
- Size and depth limits (`known-good-2026-12-15:public/js/lib/limits.js`): one pattern is at most `MAX_EXERCISE_BYTES` (2 MiB). `MAX_FILE_BYTES` (8 MiB) applies only to an imported or exported `.json` file. A component state or `.vstpreset` holds up to 17 patterns (`PATN` plus 16 `SLOT` chunks, §9.3), so it is capped at `17 × MAX_EXERCISE_BYTES` plus 1 MiB of product data; a reader refuses a larger stream before parsing any chunk, and the writer refuses to save past the cap with a message (a new constant, `MAX_STATE_BYTES`, in `limits.h`).

### 9.2 JSON parser

A small strict parser written for the engine (RFC 8259, UTF-8 validated, duplicate keys refused, depth limit 64, numbers kept as text until a field asks for an integer or fraction). It runs on the main thread only. It is tested on its own (§14.6) before any pattern code uses it.

### 9.3 Product data and state container

Each product's component state is one versioned binary container, extending Übersub's layout (`docs/PLAN.md` §7: magic, uint32 version, records of uint32 ID and float64 value):

```
magic (4 ASCII bytes, one per product) · uint32 container version · chunks…
chunk = uint32 tag · uint32 length · bytes
  'PRMS'  parameter records { uint32 id, float64 plain value }  (Übersub's record layout)
  'PATN'  the uber-pattern JSON
  'PROD'  the product's own JSON (mix, per-attack overlays, MIDI map, …)
  'SLOT'  one performance slot (Übergate, Übertap): its pattern and product JSON
```

Readers skip unknown tags and default missing ones, the Übersub rule. Product data that refers to the rhythm (a gate length per attack, a MIDI note per stream) is keyed by stream id and `streamCoord` (`bar`, `beat`, `attack`), so it survives edits that keep those coordinates and is dropped, with a count shown, when they vanish.

### 9.4 v8 import

The importer reads a v8 exercise (`schemaVersion` 8) and:

1. Refuses any other `schemaVersion` with a message: older ones "open it in Übernome and export it again"; 9 or later "made by a newer Übernome; this version reads v8". These refusals (path `/schemaVersion`) deliberately differ from the reference, whose `migrate` migrates older files and words the newer-version refusal its own way (`known-good-2026-12-15:public/js/lib/exercise.js`, `migrate`). They are excluded from the refusal dumps (§14.2).
2. Validates it with the ported v8 rules (`validateExercise` and `checkPlayable`, in that order, as `loadExercise` in `known-good-2026-12-15:public/js/lib/storage.js`), returning the same paths and messages as the reference for every other problem.
3. Converts it: timeline and streams as §9.1 with every clock `reference`; `stream.audio` (kit, pitch, gain, pan, mute, solo) and `sound` (kit, mix) into the Übernome product's `PROD` data; title and `metadata.notes` kept.
4. Applies D1's rule for absolute tempo. Under option (a) the first tempo becomes `R`, so later absolute and relative events become ratios to it, and the étude plays as written when Cubase runs at `R` expressed in quarter notes per minute (for example 55z's ♪ = 400 is 200 quarter notes per minute). Under option (b) the tempo map stays absolute against host seconds.

Round trip: `uber-pattern` → `uber-pattern` is byte-stable: the writer always emits the validated, normalised form, as `canonical` in `known-good-2026-12-15:public/js/lib/exercise.js` serialises the validator's output. v8 export is not planned; nothing needs it.

## 10. Presets

### 10.1 The Example Études

At the tag, `known-good-2026-12-15:public/presets/` holds `index.json` (format `ubernome-examples` version 2) and 70 études, all schema v8, in 2 collections ("Showcase" and "Rhythms You Should Know") and 18 categories, with tiers Simple 22, Advanced 35 and Bonkers 13. Search matches every term against title, summary, tags and attribution (`exampleMatches`); browsing groups by collection, category and tier (`groupExamples`).

Plan:
- **Bundled library.** `tools/reference/export.sh` copies the index and the 70 études once, unmodified, from the frozen reference into `resource/etudes/`, which is committed. The default build copies them from there into each product bundle that can use them (`Contents/Resources/Etudes/`), so a clean clone builds without Node, the reference or the sibling Übernome repository. The byte-for-byte check of `resource/etudes/` against `reference/` runs under the `reference-drift` ctest label, which is skipped when `reference/` is absent (§14.2). The études are read on the main thread when the browser opens.
- **Open as a copy.** Opening an étude gives an unsaved pattern, as in Übernome (`known-good-2026-12-15:AGENTS.md`, Examples), so a user preset is always a separate file.
- **Searchable and categorised.** The browser ports `parseExampleIndex`, `exampleMatches`, `groupExamples` and `filterChoices` (§4.1), so search and grouping behave as in Übernome. Tiers stay a property of the étude, independent of the UI's Simple / Advanced / Bonkers modes (Übernome keeps the two apart, its AGENTS.md "Example difficulty levels are a separate concept").
- **Before the custom editor** (M4), études are reachable as generated `.vstpreset` files, one per étude, in folders by collection and category, so Cubase's own preset browser lists and searches them. Whether that stays the delivery, or the in-plugin browser replaces it, or both ship, is **D15 (Reuben's call)**. Which études suit Übergate, Übertap and the sequencer is part of D15 too: some études are clicks-only ideas (training fades, for example).
- **New polytempo études.** The spec's Simple, Advanced and Bonkers studies (spec §9) are authored in `uber-pattern` once D1 and D2 are decided, with hand-derived timing checks from spec §10.

### 10.2 Factory presets per product

As Übersub (`docs/PLAN.md` §7, "As built in M3"): sources in `presets/<product>/source/` in a readable text form (pattern JSON plus `Parameter = value` lines), generated `.vstpreset` files committed in `presets/<product>/factory/`, a `preset_tool write` and `check` pair with a ctest drift check, and installation to `~/Library/Audio/Presets/Reuben Durham/<Product>/` only from the main checkout (the `SMTG_CREATE_PLUGIN_LINK` rule). What the factory presets contain for each product is **D18 (Reuben's call)**, as Übersub's six presets were.

### 10.3 User presets

User presets are host `.vstpreset` files of the component state (§9.3), saved and loaded through Cubase. No controller chunk is written, so loading a preset never changes the view (Übersub's rule). A pattern can also be exported and imported as an `uber-pattern` `.json` file through a VSTGUI file selector, which is the first candidate for cross-product sharing (§10.5).

### 10.4 Performance slots (Übergate, Übertap)

From the brief: a working bank of 16 slots, each holding a loaded preset ready for MIDI-note recall, with a recall mode per slot, Start Over or Continue, and recall and Manual Trigger notes on the same MIDI channel (Übertap adds Clear Delay Buffer).

- **Storage.** Each slot is a `SLOT` chunk in the component state (pattern plus product JSON), so a project recalls its bank.
- **Recall.** Slot plans are compiled when the slot is loaded (§8). A recall note-on switches the active plan at its sample offset.
  - **Continue** keeps `hAnchor`, so every stream is where it would have been against the DAW timeline (a lookup).
  - **Start Over** sets `hAnchor` to the recall position, so the pattern starts from step one there.
- **Assignable notes and channel** are parameters (permanent IDs), with MIDI learn through `IMidiLearn` (`ivstmidilearn.h`) later.
- **Open, Reuben's call (D17):** whether recall waits for a beat or bar (quantised) or happens at the note's sample; for Start Over, whether the anchor is the note's sample or that quantised point; whether the bank grows past 16 and how; whether a slot embeds a copy of a preset or refers to a preset file; what Übertap does with tails across a recall (its Cut / Spillover / Spill Under modes, §13.4).
- **Simultaneous commands** (recall, Manual Trigger and Clear at the same sample offset) are **D10 (Reuben's call)**.

### 10.5 Sharing a rhythm across products

The pattern carries the rhythm only; each product's interpretation lives in its `PROD` chunk (§9.3). Any product can therefore read any pattern. How a user moves one between products is **D16 (Reuben's call)**:

| Option | For | Against |
|---|---|---|
| Export and import an `uber-pattern` file | Cross-platform through VSTGUI's `CNewFileSelector` (`vstgui4/vstgui/lib/cfileselector.h`); no new rules | A file step per transfer |
| Copy and paste through the clipboard | Fast in a session | VSTGUI's `CFrame` has clipboard calls (`vstgui4/vstgui/lib/cframe.h`); that they carry pattern text in Cubase is to be verified in the spike |
| A shared user library folder | One library for every product | Needs a per-user folder outside the preset folders; the house rule "paths come from the SDK" would need an exception |
| Read another product's `.vstpreset` | No new file type | Each product's presets carry its own class ID, so the host won't offer them; the import would parse the container directly |

Also part of D16: whether product overlays (gate lengths, MIDI notes) travel with the shared rhythm, or only the rhythm does.

## 11. Notation port

### 11.1 Pipeline

Übernome's pipeline (`known-good-2026-12-15:docs/DESIGN-notation.md` §1) is model → layout → SVG → view, all pure before the DOM. The port keeps the first two stages and replaces the third:

| Stage | Übernome | Über Engine |
|---|---|---|
| Model | `notation.js`: exact staves, measures, spelled cells, tuplets, rests, ties, marks | `engine/notation/model`, exact fractions |
| Layout | `notation-layout.js`: shared axis (§5.2), bands, floats from here | `engine/notation/layout` |
| Glyphs | `smufl.js`: code points and Bravura metrics | `engine/notation/smufl` |
| Output | `notation-svg.js`: SVG node tree | `engine/notation/draw_list`: glyph runs, lines, beams as polygons, text |
| Highlight | `notation-highlight.js` | `engine/notation/highlight`, fed by live state (§8) |
| View | `js/notation-view.js` (DOM, rebuild rules) | `ui/` renderer drawing the draw list (VSTGUI `CDrawContext`, or SVG if D5 picks the web view) |

Rules kept from DESIGN-notation: the view never touches the engine's audio path; rebuilds are deferred and coalesced on the main thread; the limits `NOTATION_MAX` (32), `NOTATION_MAX_EVENTS` (8192) and `NOTATION_LIVE_EVENTS` (2048) apply; Bravura is vendored unmodified with its licence and SHA-256.

**Font file.** VSTGUI on macOS registers only `ttf`, `ttc` and `otf` files from the bundle's `Contents/Resources/Fonts` (`vstgui4/vstgui/lib/platform/mac/cfontmac.mm` line 45, `RegisterBundleFonts`; Übersub `docs/DESIGN-ui.md` §9: "VSTGUI registers only `.ttf`, `.otf` and `.ttc` from that folder"). Übernome vendors only `Bravura.woff2` (`known-good-2026-12-15:public/fonts/bravura/README.md`), and converting it would break the "vendored unmodified" rule. So the plug-ins vendor the OTF from the same release, `steinbergmedia/bravura` `bravura-1.482` (the source URL in Übernome's README), unmodified, with `OFL.txt` and a README giving its SHA-256. The release lists more assets than Übernome uses, but their names could not be read in this session, so M5 confirms that an OTF is among them before vendoring; if it is not, M5 stops and asks Reuben. `smufl` ports Übernome's metric table unchanged (`BRAVURA_VERSION`), and the spike's snapshots check that glyphs drawn from the OTF line up with it. That glyphs above U+FFFF (Bravura's note symbols, for example U+1D161) draw through VSTGUI remains the spike's first check.

### 11.2 Port order and tests

1. `smufl` and the draw-list types.
2. The model at the reference axis, tested against the Übernome notation goldens (`known-good-2026-12-15:test/fixtures/golden-notation-*.json`, 9 hand-derived fixtures whose exercises are schema 4, loaded through their migrated v8 inputs as §14.3) and against differential dumps of `notationScore` for every étude.
3. The layout, tested against dumps of `layoutScore` (positions within a float tolerance) and the property tests of DESIGN-notation §12.3 (monotonic x, equal x for equal positions across staves).
4. The renderer, checked by offscreen snapshots (§14.7).

### 11.3 Polytempo staves

Übernome lays every stave on one shared axis in reference whole notes (DESIGN-notation §5.2): "spacing is proportional to musical length, never to seconds". Streams with `reference` and `linked` clocks still fit that axis (a linked stream's positions map exactly to reference positions). `own`-clock streams do not: their bar lines don't line up with the reference's. How they are spaced is **D6 (Reuben's call)**:

| Option | For | Against |
|---|---|---|
| (a) Shared host-time axis: every stave's positions mapped to host quarters, then laid out by the §5.2 algorithm | Vertical alignment means simultaneity, which is what polytempo is about | Each stave's spacing is no longer proportional to its own note values; ramps give float positions |
| (b) Own axis per polytempo stave, as a separate system | Each stave reads as normal notation | Nothing lines up vertically; coincidences have to be marked another way |
| (c) Hybrid: reference-axis streams share a system; each `own` stream gets its own system plus host-time tick marks | Readable and still shows alignment | The most layout code; two kinds of system to explain |

The model stage needs no change for any option; only layout differs. M5 builds option (a) as a prototype beside the existing shared axis, so Reuben can compare a screenshot before deciding.

## 12. UI spike

The UI is open (decision 3). The spike answers **D5 (Reuben's call)**: VSTGUI native or an embedded web view, and whether Objective-C or a web-view dependency is acceptable.

**What both arms build.** One polytempo-ready notation stave (the ported draw list, Bravura glyphs), one step lane (segmented steps with per-step length, the brief's Übergate display), a text field for a ratio such as `2:3`, and a searchable étude list. Same data, same size, both themes.

| Arm | How | Constraint |
|---|---|---|
| VSTGUI | Custom `CView`s as Übersub's `plugin/editor/views.cpp`; Bravura registered from the bundle | None: house rules already allow it |
| Web view | WKWebView on macOS (Objective-C++), the notation drawn by an SVG writer, a message bridge to the controller | The VST3 SDK has no web view (no WKWebView or WebView2 in the SDK tree). Übersub's rule is "No Objective-C or macOS APIs in `core/` or `plugin/`". The arm is a throwaway in `spikes/`, outside every shipped target, and it is built only if Reuben agrees to a throwaway Objective-C++ prototype for evaluation. Agreeing to the prototype does not settle D5. |

**Judged on** (by Reuben, on screenshots and in Cubase): glyph quality and alignment at 100 % and 200 %; editing feel (text entry, drag, search); keyboard focus and shortcuts in Cubase; resizing and zoom; build complexity and size; the Windows path (VSTGUI uses Direct2D, Übersub DESIGN-ui §16; a web view needs WebView2 there); and how much of Übernome's existing UI work each could reuse.

The spike does not design the Simple / Advanced / Bonkers modes the brief asks for. They come with the editors (M10) as a view-only preference, as in Übernome (`known-good-2026-12-15:public/js/lib/panel-state.js`) and Übersub (its PLAN §2, "Simple / Advanced"): a mode changes what is shown, never what a hidden control does.

Both arms are captured with Übersub's screenshot conventions (`.agents/tasks/screens/<chunk>-<slug>/`, an `INDEX.md`, versioned names). At least one capture per arm is taken in the SDK's `editorhost`.

## 13. Products: first prototypes

Each prototype is the smallest thing that settles its product's open DSP and MIDI questions in Cubase. All use the generic host UI until the editor milestone, except where a display is needed to judge the idea.

### 13.1 Übernome VST3 (metronome)

- **Shape.** Instrument (`kInstrument`), one stereo output, one MIDI input (unused at first, kept so later slot recall needs no bus change).
- **Sound.** A port of `voices.js`: click and beep kits, four voices (downbeat, accent, normal, eighth), triangle or sine with a noise transient and an exponential decay, pitch ±`MAX_STREAM_PITCH` semitones, mix levels, training gain. The noise uses a seeded PRNG so renders are deterministic in tests. Per-stream bus with `panCompensation` and gain, then a limiter when more than one stream plays (Übernome's topology, DESIGN-phase4 §5.4; the limiter itself is new code).
- **Parameters.** Master level; per stream: mute, solo, gain, pan, pitch, kit. IDs are reserved in blocks per stream slot (for example a block of 32 IDs per slot) so raising the stream count (D3) never renumbers anything.
- **Patterns.** Loaded from saved state and from dev `.vstpreset` études (§10.1).
- **Acceptance (brief checkpoint 1):** in Cubase, a loaded étude clicks in sync with a cue through host tempo changes, a mid-cue start, a seek and a cycle loop; an offline export nulls against a real-time recording.

### 13.2 MIDI sequencer

- **Shape.** Instrument with an event output bus (`addEventOutput`). Whether Cubase routes an instrument's MIDI output to another track is checked first, in M0 (FEASIBILITY §5).
- **Mapping.** Per stream: MIDI channel, note number, velocity per level (accent, normal, sub, downbeat), note length as a percentage of the event's `span` (§6.6). Muted levels send nothing.
- **Note handling.** Every note-on has its note-off, scheduled from a fixed-size pending list. A repeated note at the same pitch sends the note-off first at the same offset. Flush on stop, seek and wrap (§7.4).
- **First audition** (brief): straight kick and snare against a tuplet hi-hat stream, driving a drum instrument on another track.
- **Open, Reuben's call (D14):** the mapping model (per stream or per attack), how overlapping notes on one pitch combine, and MIDI file export. The prototype exposes both same-pitch options as a switch: retrigger (note-off, then the new note-on at the same offset) or merge (extend the held note). Per-attack mapping is left out of the prototype because it needs an editor to assign notes to attacks, and MIDI file export is left out because the brief puts it on the roadmap; both omissions are Reuben's call, and he can ask for either before deciding D14.
- **Capacity.** The pending note-off list holds `kMaxStreams × 128` entries (one per pitch per stream), allocated in `setupProcessing`. A new note on a pitch already held follows the same-pitch switch, so the list cannot overflow; if a product bug ever filled it, the oldest held note is ended early, and a test asserts this never happens.

### 13.3 Übergate

- **Shape.** Audio effect (`kFxDynamics` category), stereo in and out, MIDI input.
- **Envelope.** Each sounding event opens the gate at its position and closes it at `position + length% × span × globalLength`. Openings and closings are both events on the driver axis, mapped to samples (§7.2), so edges are sample-accurate. Attack and Release shape each edge (minimum times as Übersub's click-safety rule); Mix blends dry and gated signal. Adjacent full-length steps join into one opening; shortened steps rearticulate (brief: around 95 % as the audition start). The edge list (openings and closings waiting to happen) holds twice the query's event capacity (§6.6), allocated in `setupProcessing`; when it is full the oldest pending closing is applied early, which shortens a gate rather than leaving it open, and a test asserts this never happens with valid patterns.
- **Lanes.** How overlapping streams combine is **D8 (Reuben's call)**. The prototype implements every §19 option as a switchable parameter, so Reuben can audition them (brief: "Union and coincidence are ideas to audition"): union (open while any lane is open), coincidence (open only while at least two lanes are open), per-lane sum with a ceiling, and priority (the highest-priority open lane alone sets the gain, with a per-lane priority parameter).
- **Manual Trigger.** Note-on opens with the current envelope, note-off releases. How it interacts with the running sequence is **D9 (Reuben's call)**; the prototype offers all three as a switch: union with the sequence, override while held, and replace until the next recall.
- **Slots.** The 16-slot bank (§10.4) is first built here. For D17 the prototype switches recall between immediate (the note's sample) and quantised to the next beat or bar, and Start Over's anchor between the note's sample and the quantised point. Growth past 16 slots and whether a slot embeds or refers to a preset are not auditionable; the M6 report sets them out for Reuben to decide in discussion.
- **Simultaneous commands.** For D10 the prototype switches between the three §19 options (a fixed priority order, MIDI arrival order, last wins), so Reuben can hear recall, Manual Trigger and Clear landing on one offset.
- **Display.** A simple step view (shortened gates, joined openings, Global Length as a percentage) is drawn with the spike's winning approach, or with a minimal VSTGUI view if D5 is still open.
- **Audition** (brief): a sustained orchestral swell (Beethoven Djent) and a held distorted chord.

### 13.4 Übertap

- **Shape.** Audio effect (`kFxDelay`), stereo in and out, MIDI input. One ring buffer per channel, sized in `setupProcessing` for the longest supported delay (allocated there, never in `process`).
- **Taps.** How a pattern becomes taps is **D12 (Reuben's call)**. The prototype offers two models to audition:
  - (a) delay times: each event's position after the cycle start is a tap's delay, so one source yields the pattern's echoes;
  - (b) grid reads: at each event time, a tap plays the buffer from a fixed look-back.
  The model is selectable per lane, which also covers D12's per-lane option. The brief leaves the buffer read open ("Quantisation and the exact buffer read behavior need to be defined in the prototype"), so both stay open.
- **Sound.** Regen, Mix and HF Roll-Off, with the roll-off inside the feedback loop as the starting design (brief). Delay times follow host tempo changes; whether a changing delay is crossfaded or slewed is a prototype measurement.
- **Spill Under first.** Built before the other transitions, with the brief's test: a chord ringing in feedback, no new input, a switch from straight eighths to quintuplets. Cut clears; Spillover runs the old tap set on its own buffer with no new input while new audio enters the new set; Spill Under keeps the feedback buffer and swaps the tap set without restarting the decay. This needs two tap engines and two buffers at most.
- **Manual Trigger** plays one tap from the current buffer on the active grid with current settings. Its quantisation is **D11 (Reuben's call)**; the prototype offers all three as a switch: immediate, next grid step of the active pattern, and nearest step (early or late).
- **Clear Delay Buffer** clears queued taps and feedback tails with a short wet fade (brief: "a tiny wet fade").
- **Stereo placement** (per-tap pan, lane pan, global width) and what carries across a transition is **D13 (Reuben's call)**; the prototype exposes all three together: a pan per tap (keyed by `streamCoord` in the product data, §9.3), a pan per lane and a global width, plus a switch for whether pan in Spill Under follows the old or the new pattern.
- **Tails on host stop, seek and loop** are **D19 (Reuben's call)**; the prototype switches between keep ringing, fade and clear (§7.4).

### 13.5 Packaging

Whether Übergate and Übertap ship as two plug-ins or one effect with modes is **D7 (Reuben's call)**. The prototypes are separate targets because that is cheapest to build; a combined shell would reuse both `dsp/` libraries unchanged.

## 14. Testing strategy

### 14.1 The frozen reference

`tools/reference/export.sh` exports the tag with `git -C /Users/reuben/repos/personal/ubernome archive known-good-2026-12-15 public/js/lib public/presets public/fonts test docs Resources/ubernome-polytempo-spec-v1.md | tar -x -C reference/ubernome-known-good` and records the commit (`bad05e19176ba8378967c0222e2be03b71e23691`). `test` is the whole folder: M1 reads expectations from `test/tempo-ratio.test.js` and `test/modulation-text.test.js`, and the dump runner follows `test/helpers/golden.js` and `test/golden.test.js`. `reference/` is git-ignored and never edited. The script only reads Übernome. It also refreshes `resource/etudes/` (§10.1) when asked to, never on a normal run.

### 14.2 Differential tests against the reference

- **Runner.** `tools/reference/dump.mjs` runs under Node with built-ins only, imports the frozen reference and writes JSON dumps: for every étude, the events of the first passes (or the first N events of an endless route), serialized with the fields of Übernome's `serializeEvent` (`known-good-2026-12-15:test/helpers/golden.js`); plus `notationScore` and `layoutScore` output for the notation port; plus the migrated golden inputs (§14.3); plus refusals (path and message) for the refusal corpus below. The headless run already works: the probe in `.agents/tasks/plan/notes/reference-probe.mjs` loads all 70 études with `loadExercise` and walks `compilePlan(...).events()`.
- **Committed dumps.** The dumps are committed under `tests/reference/`. ctest compares the C++ engine with them and does not need Node. A separate ctest label `reference-drift` re-runs Node when it is installed and fails if a dump, a migrated golden input or a file in `resource/etudes/` differs from what the reference gives; it is skipped when Node or `reference/` is absent. These dumps come from the reference implementation, not the code under test, so they are not golden fixtures and are kept apart from them.
- **Equality.** Positions, coordinates, levels, cycles and training gains equal fraction for fraction; exact times equal exactly; float times (ramps) within `RAMP_TOLERANCE_S` (1e-9 s), Übernome's own tolerance. The C++ engine runs with the seconds driver for these tests (§6.1), so it is compared on Übernome's own terms, and asserts zero guard drops (§6.7).
- **Refusal corpus.** Hand-written invalid documents in `tests/reference/refusals/*.json`. Each is a named v8 étude (or a minimal v8 document) with one stated mutation, recorded in the file beside the document: at least one case per `ctx.add` site reached from `validateExercise` (`known-good-2026-12-15:public/js/lib/exercise.js`; 169 lines of the file contain `ctx.add`, not all inside the validator), one per `checkPlayable` outcome (`TOO_COMPLEX` and the generic "This exercise cannot be played."), and `TOO_COMPLEX` cases that overflow inside `add`, `mul` and `cmp` (§5). The documents are written by hand; only the expected path and message come from the reference dump. `dump.mjs` also lists every `ctx.add` site that no corpus file reaches, and that list is part of the M2 report.
- **Excluded from refusal parity:** refusals of `schemaVersion` (path `/schemaVersion`), which differ from the reference on purpose (§9.4). Every other refusal matches path and message.

### 14.3 Hand-derived golden fixtures

- **Ported.** Übernome's compiler goldens (56 files `known-good-2026-12-15:test/fixtures/golden-*.json` other than the 9 notation ones, each with a written `derivation`) and its 9 notation goldens are copied into `tests/fixtures/` with their provenance and run against the C++ engine.
- **Their inputs are migrated once by the reference.** Only 4 of the 65 fixtures embed a v8 exercise; the others are v1 (11), v2 (9), v3 (6), v4 (26, including all 9 notation fixtures), v5 (8) and v7 (1) (§20). Übernome's own tests migrate them before compiling (`known-good-2026-12-15:test/golden.test.js`, `v4Of`: `migrate`, except `golden-two-sections.json`, which `migrate` refuses and which goes through the explicit chain `v1ToV2` … `v7ToV8`). `dump.mjs` applies exactly that path, validates the result with `validateExercise` and writes it with `canonical` to `tests/fixtures/<name>.v8.json`. Before writing, it compiles the migrated input with the reference and checks that the events equal the fixture's hand-written events (Übernome's golden test, re-run), so a migration that changed timing is caught at the source. The expected events and the `derivation` stay the hand-written originals, copied unchanged.
- **Why this keeps the golden rule.** The migrated input comes from the frozen reference, not from the code under test, and the expected values are still the hand-derived ones. The C++ importer then reads the `.v8.json` input like any other v8 document. The `reference-drift` label checks these files too.
- **New, written by hand, never generated:** the host-quarter driver (the same fixtures re-derived in host quarters at stated host tempos); polytempo from spec §10 (A at ♩ = 100 and B at ♩ = 150 in 4/4: quarter intervals 600 ms and 400 ms, bars 2400 ms and 1600 ms, first joint downbeat at 4800 ms after 2 and 3 bars; B receiving `4:5` becomes 187.5 while A stays at 100; 4/4 at 100, 5/4 at 125 and 5/5 at reference ♩ = 100 all 2.4 s per bar with a fifth-note interval of 0.48 s); and the brief's relative chain 100 → 2:3 (150) → 4:5 (125) → 5:4 (100).

### 14.4 Offline host-condition tests

`host/` and every product run under a fake host that feeds `HostBlock` sequences:

- Block sizes 1, 2, 7, 64, 333, 512, 1024 and 4096; sample rates 44.1, 48, 88.2, 96, 176.4 and 192 kHz.
- Events exactly on block boundaries and within δ of them, with the host's `h0` perturbed by less than δ; events spaced exactly at the 20 ms guard and just under it.
- Host tempo steps between blocks and stepped ramps; the result compared with a block-size-1 render. A Cubase-style tempo-track ramp from 60 to 180 BPM over 8 bars at block sizes 64, 512 and 4096 produces zero flushes.
- The query called with a deliberately small output buffer produces the same events as with a full one (the resumable cursor, §6.6).
- Cycle wraps at a block edge and inside a block; seeks forwards and backwards; stop and start; pre-roll from negative positions; missing `kProjectTimeMusicValid` and missing `kTempoValid`.
- Assertions: identical sample indices across block sizes at constant tempo; at most one sample of difference under tempo changes; no event lost or doubled across a block edge or a split; a flush counter equal to the number of stops, seeks and wraps fed in, and no more; every product's flush rule (no stuck MIDI notes, gate closes through its release, no clicks above a derived bound).
- Long runs: hours of simulated playback at a forever loop with every fraction bounded (§5).

### 14.5 Product DSP tests

Click voice shapes against hand-derived values; gate edge timing and joins; tap positions in samples; MIDI on/off pairing invariants; slot recall in Start Over and Continue; state round trips with unknown and missing chunks; preset drift checks; all through the house test runner.

### 14.6 Engine unit tests

Fraction arithmetic and overflow, the JSON parser (valid, invalid, limits), ratio and modulation parsing (expectations taken from the Übernome tests by reading them, `known-good-2026-12-15:test/tempo-ratio.test.js` and `test/modulation-text.test.js`), meters, tempo maps, and the layer check (each header compiles with only the headers §4.2 allows).

### 14.7 Plug-in and editor checks

The SDK validator after every build (Übersub's `smtg_target_run_vst_validator` and the `vst3-validator` test); `lipo -info` for both architectures; offscreen editor snapshots and checks through an `editor_snapshot` tool like Übersub's; zero allocations in `process` (§8).

### 14.8 Cubase acceptance (manual, Reuben)

One checklist per product milestone, as Übersub's `docs/CUBASE-ACCEPTANCE.md`: sync through tempo changes, mid-cue start, seeks, cycle loops, offline export null test, recall after reopening, and the product's own audition from the brief.

### 14.9 Test runner

Übersub's minimal runner (`tests/test.h`: `TEST`, `CHECK`, `CHECK_NEAR`, a substring filter), one executable per layer, all run by ctest. After a test passes, it is broken on purpose once to prove it can fail (Übersub AGENTS.md, Workflow).

## 15. Repository layout

```
uber_engine/
  CMakeLists.txt               one build: SDK, engine, host, shell, ui, products, tools, tests
  external/vst3sdk/            submodule pinned to v3.8.1_build_84 (never edited)
  engine/
    core/include/uber/…        limits, fraction, note_values, tempo_ratio, meter, musical_time,
    core/src/…                 tempo_map, stream_cycle, stream_clock, pattern, tempo_resolve, compiler, query
    io/                        json, pattern_v1, import_v8, validate, etude_index, notes_format
    notation/                  smufl, model, layout, draw_list, highlight, format
  host/                        HostBlock, BlockTime adapter, discontinuities, plan exchange
  shell/                       state container, stream_io, params helpers, live state, preset tool library
  ui/                          shared VSTGUI views (notation, lanes, étude browser)
  products/
    ubernome/  sequencer/  ubergate/  ubertap/
      ids.h params.* processor.* controller.* factory.cpp version.h dsp/ editor/
  presets/<product>/source/, presets/<product>/factory/
  resource/fonts/bravura/      Bravura OTF 1.482 (unmodified), OFL.txt, README with version, source URL and SHA-256
  resource/etudes/             committed copy of the étude index and the 70 études (byte check under reference-drift)
  tests/                       test.h runner, engine/, host/, products/, fixtures/ (hand-derived), reference/ (dumps)
  tools/
    reference/                 export.sh, dump.mjs (Node built-ins only)
    preset_tool/  editor_snapshot/  host_probe/
  spikes/                      throwaway UI spike code, outside every shipped target
  reference/                   git-ignored frozen Übernome export
  docs/                        PLAN.md, FEASIBILITY.md, DESIGN-*.md, HOST-NOTES.md, CUBASE-ACCEPTANCE-*.md
  Resources/                   briefs (read only)
  AGENTS.md  README.md  .gitignore
```

## 16. House rules (proposed)

These become `AGENTS.md` in M0. They copy Übersub's (its AGENTS.md) and add the engine's own.

- **Dependencies.** None beyond the VST3 SDK submodule. No JUCE, no test framework, no package manager. Node is used only by `tools/reference/` to produce committed dumps; no build or ctest default target needs it.
- **Pure layers.** `engine/`, `host/` and `products/*/dsp/` are pure C++17: no SDK headers, no host types, no globals, no platform APIs. The layer table in §4.2 and §3 is enforced by CMake and a test.
- **Real time.** Nothing in `process`, the query or product DSP allocates, frees, locks, logs or throws. Plans are immutable and handed over by the plan exchange (§8).
- **Exact musical time.** Fractions within `kFractionBound`; overflow is an error, never rounding; floats only at the sample, ramp and display boundaries; nothing accumulates in floats.
- **Reference.** The frozen Übernome export is read only and comes only from the tag through `tools/reference/export.sh`. Never read Übernome's working tree for engine behaviour. Never write to, commit in, or create worktrees in `ubernome` or `ubersub`.
- **Golden values** are hand-derived with a written derivation and never generated by the code under test. Reference dumps are a separate category and are labelled as such.
- **Permanent IDs.** Each product's class FUIDs and parameter IDs never change, are never reused, and new parameters default to the old sound. Stream parameters use reserved ID blocks per stream slot.
- **State** is the versioned chunk container (§9.3): readers skip unknown chunks and default missing ones.
- **Click safety** as Übersub: minimum attack 1 ms and release 2 ms, continuous parameters smoothed, flush rules per product (§7.4).
- **Portability** as Übersub: CMake only, no compiler extensions, warnings are errors for our targets, no `-ffast-math` on our targets, no Objective-C or macOS APIs outside `spikes/` unless D5 changes this rule.
- **Fonts** vendored unmodified with licence and SHA-256, checked by a test (Übernome's rule for Bravura, Übersub's for IBM Plex).
- **Resources/** is read only.
- **Workflow** as Übersub: one chunk per worktree under `.worktrees/<name>` configured with `-DSMTG_CREATE_PLUGIN_LINK=OFF`; rebase and `--ff-only` to the main branch; report after each milestone and wait for the go-ahead; screenshots for editor work as Übersub's conventions.
- **Commits.** Conventional commits with a body, no AI-attribution footer, files staged by name, never pushed without being asked.
- **No ticket tracking** of any kind for this project.
- **Never guess identifiers.** No commit hash, tag, file name, count or quoted fact is written before it has been read from a real result.

## 17. Milestones

Each milestone ends with a report and waits for Reuben's go-ahead. Sizes are relative (S, M, L, XL). "Needs" lists the decisions that must be made before the milestone starts.

| # | Milestone | Depends on | Needs | Done when |
|---|---|---|---|---|
| M0 | Repository and probe: `git init`, CMake skeleton from Übersub's `CMakeLists.txt`, SDK submodule, test runner, `AGENTS.md`, `README.md`, `reference/` export, an empty instrument and an empty effect, a host-probe plug-in that records `ProcessContext` per block through DataExchange to the controller, which writes a log on the main thread (S–M) | Plan approval | – | Both empty plug-ins build universal, pass the validator and load in Cubase. Reuben has run the probe checklist: instrument MIDI output routed to another track, note-offs on stop and seek, cycle wraps (block edge or inside), pre-roll values, tempo-track ramps, offline export, a side-chain or insert route for the effects. Findings in `docs/HOST-NOTES.md`. |
| M1 | Engine foundations: `limits`, `fraction` (with the step-by-step overflow checks of §5), `tempo_ratio`, `note_values` (maths), `meter`, the JSON parser (M) | M0 | – | Unit tests pass, each shown able to fail once; the §5 overflow cases accept and refuse on the same intermediate as the reference; ratio and modulation parsing match reference dumps for every ratio and modulation string in the études and in `test/tempo-ratio.test.js` and `test/modulation-text.test.js` of the export. |
| M2 | Score and compiler at the seconds driver: model, v8 importer and validation, `musical_time`, tempo map, stream cycles, compiler, resumable block query with the guard (L) | M1 | – | The 65 migrated golden inputs (`tests/fixtures/*.v8.json`) exist and the reference reproduces each fixture's hand-written events from them; every ported compiler golden passes on the C++ engine; reference dumps match for all 70 études with zero guard drops; a refusal dump exists for every refusal-corpus file and matches path and message (`/schemaVersion` excluded); the report lists the `ctx.add` sites no corpus file reaches; the fraction overflow cases of §5 refuse as the reference does; no allocation in the query. |
| M3 | Host adapter and stream clocks: host-quarter driver, sample-domain seek detection, `reference` / `linked` / `own` clocks (both D2 placements), the four-slot plan exchange, offline host-condition matrix (M) | M2 | – | §14.4 passes, including zero flushes through the tempo-track ramp; spec §10 polytempo fixtures pass on the engine representation; TSan stress test clean, including a newer plan replacing a staged one and a publish while `retired` is full; zero allocations. |
| M4 | Übernome VST3 minimal: click voices, buses, limiter, parameters, state container, études as dev `.vstpreset` files (M) | M3 | D1 | Brief checkpoint 1 in Cubase (§13.1 acceptance); offline export null test; Reuben signs off. |
| M5 | Notation port and UI spike: Bravura OTF vendored (§11.1), model, layout, draw list, highlight; option (a) polytempo axis prototype; both spike arms if Reuben agrees to the web-view arm (L) | M2 (model), M4 (live highlight) | Agreement to the web-view throwaway | The OTF is confirmed as a 1.482 release asset and its checksum test passes (or M5 has stopped and asked Reuben); notation goldens and dumps pass; screenshots of both arms; Reuben decides D5 and D6. |
| M6 | Übergate prototype with the slot bank (M) | M3 | D7 can stay open | All four D8 lane modes, all three D9 Manual Trigger modes, the D10 switch and the D17 recall switches auditionable in Cubase; slot recall Start Over and Continue work; host-condition tests pass; Reuben decides D8 and D9, and D10 and D17 for the gate. |
| M7 | Sequencer prototype (S–M) | M3, M0 probe result | – | Kick, snare and tuplet hi-hat drive a drum instrument; no stuck notes on stop, seek and loop; both same-pitch modes auditionable; Reuben decides D14 (or asks for the omitted per-attack mapping first, §13.2). |
| M8 | Übertap prototype, Spill Under first (L) | M3, M6 (slots) | – | Spill Under test from the brief auditioned; Manual Trigger with all three D11 quantisations and Clear work; both D12 tap models, the D13 pan controls and the three D19 tail modes auditionable; Reuben decides D11, D12, D13 and D19. |
| M9 | Polytempo in the format: `linked` and `own` clocks in `uber-pattern`, the spec's polytempo études with hand-derived checks (M) | M3, M4 | D1, D2, D3 | Polytempo études play in Cubase as their derivations say. |
| M10 | Product editors on the chosen UI, the edit model port (timeline, streams and exercise edit operations), the étude browser, undo (XL) | M5 and the prototypes it serves | D5, D6, D15, D16, D18 | Per-product editor chunks, each with its own design document and acceptance. |
| M11 | Hardening and release preparation: factory presets, help, Cubase acceptance for each product; Windows later (M) | M10 | D7, D18 | Reuben signs each product off. |

M6, M7 and M8 depend only on M3 (and M0 for MIDI routing), so they can run before, after or between M4 and M5. Execution is one chunk at a time; "can run" means the order is Reuben's choice.

## 18. Risks

| Risk | Effect | Mitigation |
|---|---|---|
| The port is large: `exercise.js` alone is 2,864 lines of rules | Subtle behaviour differences | Port read-side only first; differential dumps over all 70 études and refusals; ported goldens |
| Host behaviour is not known in detail (wraps inside blocks, pre-roll, tempo-track ramps, `projectTimeMusic` precision) | Events off by samples or doubled at wraps | M0 probe before any adapter code; adapter handles both wrap cases; offline matrix |
| An instrument's MIDI output may not route in Cubase as hoped | The sequencer shape changes | M0 probe; the sequencer prototype waits for it |
| Effects on instrument tracks need a side-chain route (FEASIBILITY §5) | Workflow friction for the gate and delay | M0 probe of the insert and side-chain routes |
| Ramps are float in driver time | Ramp events are not bit-exact | Same 1e-9 s tolerance as Übernome; exact positions; forward map for events, inverse only for phase |
| Run-time tempo can break validation-time spacing | Clicks closer than 20 ms | Run-time per-stream guard (§6.7) |
| Web view needs Objective-C++ and WebView2 later | Breaks a house rule; more platforms to support | Throwaway spike only with Reuben's agreement; D5 decides |
| VSTGUI drawing of Bravura (code points above U+FFFF; an OTF must exist in the 1.482 release) | Notation glyphs missing | M5 confirms the OTF asset before vendoring; the spike checks supplementary-plane glyphs first; offscreen font check like Übersub's `editor-fonts` |
| Spill Under is new DSP | The hardest product idea may not sound right | Built first in M8 with the brief's test case |
| Editor scope | M10 could dominate | Spike first; one design document and chunk per editor |
| Übernome keeps changing | Reference drift | Tag and commit pinned; dumps committed; `reference-drift` label |
| Memory for 16 slot plans | Large plans × 16 | Plans are bounded by `MAX_CLICKS` and `MAX_BARS`; measure in M6 |

## 19. Open decisions

Every row is **Reuben's call**. None is settled by this plan. "Needed by" is the first milestone that cannot finish without it.

| # | Decision | Options and trade-offs | Needed by |
|---|---|---|---|
| D1 | What an absolute BPM inside a pattern means when the host clock is king | (a) A ratio against a reference host tempo `R` (for an étude, its first tempo): follows the host when it moves; an étude plays as written when Cubase runs at `R`. FEASIBILITY recommends it. (b) Locked to host seconds: keeps 137 BPM whatever the host does, but a musical anchor such as "bar 33" needs the host tempo map, which VST3 doesn't expose. (c) Both, chosen per stream: most flexible, most to explain. | M4 |
| D2 | Where stream tempo events live | Host positions: simple to explain against the DAW, but a stream's bar lines drift away from its events. Stream-local positions: natural for the stream's own music and Übernome's map shape, but harder to line up with a cue. Both: most power, two placements to show and store. Includes how a pattern loop treats `own` streams (preserve phase or reset) and the refusal rule for ramps ending at host positions. | M9 (M3 builds both) |
| D3 | More than 4 streams | Keep 4 (Übernome's `MAX_STREAMS`, the spec's "four-stream architecture"): proven UI and notation density. Raise it: cheap for the engine; costs notation height, mixer space and parameter count. | M9 |
| D4 | A self-clocked practice mode (brief: "an option to evaluate") | No: one clock, simplest. Yes: practice without the transport running, uses count-in and maybe tap tempo; a second clock to explain. | M4 (optional) |
| D5 | VSTGUI native or an embedded web view; whether Objective-C++ or a web-view dependency is acceptable | VSTGUI: proven in Übersub, portable, no dependency, slower to build rich editing. Web view: fast UI work in HTML and CSS, SVG notation; needs WKWebView and later WebView2, a bridge, focus and resize handling, and a rule change. | M10 |
| D6 | How polytempo staves are spaced in notation | (a) shared host-time axis; (b) own axis per stave; (c) hybrid. §11.3 lists the trade-offs. | M10 |
| D7 | Packaging: separate gate and delay plug-ins, or one effect with modes | Separate: simpler UI and presets per product, two installs. One: one insert to learn, a larger UI, mode switching rules. | M11 |
| D8 | How overlapping gate lanes combine | Union, coincidence, sum with ceiling, or priority. Auditioned in M6. | M6 |
| D9 | Gate Manual Trigger against the running sequence | Union with the sequence, override it while held, or replace it until the next recall. | M6 |
| D10 | Simultaneous MIDI commands (recall, Manual Trigger, Clear at one offset; a recall arriving during another) | A fixed priority order, MIDI arrival order, or last wins. | M6 |
| D11 | Übertap Manual Trigger quantisation | Immediate, next grid step of the active pattern, or the nearest step (late or early). | M8 |
| D12 | Übertap buffer reads: how a pattern becomes taps and what one tap reads | (a) delay times from cycle start; (b) grid reads at a fixed look-back; possibly per-lane. | M8 |
| D13 | Übertap stereo placement and carry-over across transitions | Per-tap pan, per-lane pan, global width, or a mix; whether pan follows the old or new pattern in Spill Under. | M8 |
| D14 | Sequencer MIDI mapping and formats | Per stream or per attack notes; overlapping same-pitch notes; MIDI file export later or never. | M7 |
| D15 | How the études are delivered and which apply to which product | In-plugin browser, Cubase `.vstpreset` folders, or both; all 70 in every product or a chosen subset per product. | M10 |
| D16 | Sharing a rhythm across products | File export and import, clipboard, shared library folder, or reading another product's preset (§10.5); whether product overlays travel with the rhythm. | M10 |
| D17 | Slot recall details | Recall at the note's sample or quantised to a beat or bar; Start Over's anchor; growth past 16 slots; slots embed a copy or refer to a preset; Übertap tails across a recall. | M6 |
| D18 | Factory preset content per product | Reuben chooses, as for Übersub. | M11 |
| D19 | Übertap tails on host stop, seek and loop | Keep ringing, fade, or clear. | M8 |

## 20. Appendix: facts this plan relies on

Read in this session from the sources named; details in `.agents/tasks/plan/notes/evidence.md`.

- `known-good-2026-12-15` resolves to commit `bad05e19176ba8378967c0222e2be03b71e23691`.
- `known-good-2026-12-15:public/js/lib/` has 33 modules and 11,669 lines (§4.1 table).
- `known-good-2026-12-15:public/js/lib/exercise.js`: `CURRENT_SCHEMA_VERSION = 8`, `EXACTNESS_BUDGET = 1e10`, migrations v1 to v8 in `MIGRATIONS`.
- `known-good-2026-12-15:public/js/lib/limits.js`: `MAX_STREAMS = 4`, `MAX_CLICKS = 4096`, `MIN_CLICK_INTERVAL_MS = 20`, `MIN_TEMPO_BPM = 10`, `MAX_TEMPO_BPM = 800`, `NOTATION_MAX = 32`, `NOTATION_MAX_EVENTS = 8192`, `NOTATION_LIVE_EVENTS = 2048`, `MAX_EXERCISE_BYTES = 2 MiB`, `MAX_FILE_BYTES = 8 MiB`, `MAX_STREAM_PITCH = 12`.
- `known-good-2026-12-15:public/js/lib/compiler.js` imports only `fraction.js` and `musical-time.js`; it times events in seconds through `secondsAt` and merges streams in `scorePassEvents`.
- `known-good-2026-12-15:public/js/lib/musical-time.js`: ramps are linear in position, timed by `C·ln(1+u)`, inverted for display with `expm1`; `RAMP_TOLERANCE_S = 1e-9`.
- `known-good-2026-12-15:public/presets/`: 70 études, all schema v8; 2 collections, 18 categories; tiers 22 / 35 / 13; 84 tempo events (5 ratio, 5 modulation, 4 ramp); 12 loops; 8 count-ins; streams per étude: one 27, two 34, three 7, four 2.
- The reference loads and compiles all 70 études headless under Node v25.9.0 (`reference-probe.mjs`).
- `known-good-2026-12-15:test/fixtures/golden-*.json`: 65 fixtures (56 compiler, 9 notation). The `exercise` each embeds is schema v1 in 11, v2 in 9, v3 in 6, v4 in 26 (17 compiler and all 9 notation), v5 in 8, v7 in 1 and v8 in 4. `test/golden.test.js` (`v4Of`) migrates them with `migrate`, except `golden-two-sections.json` (the `BEYOND_V1` set), which goes through `v1ToV2` … `v7ToV8`.
- `known-good-2026-12-15:public/js/lib/fraction.js` checks each intermediate with `safe()` (`add` lines 95–96, `mul` lines 108–109, `lcmInt` line 164); `cmp` goes through `sub` when the denominators differ.
- `known-good-2026-12-15:public/js/lib/exercise.js`: `migrate` refuses a newer schema with "This exercise was made by a newer version of Übernome (schema ${v}). Update the app to open it." (line 2239); 169 lines contain `ctx.add`. `compiler.js` `checkPlayable` has two refusals: `TOO_COMPLEX` ("Tempo is too complex to play exactly.") and "This exercise cannot be played."
- VSTGUI registers only `ttf`, `ttc` and `otf` bundle fonts on macOS (`vstgui4/vstgui/lib/platform/mac/cfontmac.mm` line 45); Übersub `docs/DESIGN-ui.md` line 320 says the same.
- `ivstprocesscontext.h`: `kContTimeValid` marks `continousTimeSamples`, documented as "project time, without loop".
- `known-good-2026-12-15:public/fonts/bravura/README.md`: Bravura 1.482, `Bravura.woff2`, OFL 1.1.
- Übersub: VST3 SDK submodule at `v3.8.1_build_84`; `processor.cpp` reads only `kPlaying` from `ProcessContext`; live state uses `DataExchangeHandler`; state is magic, version and ID/value records (Übersub PLAN §7); presets generated by `preset_tool` with a ctest drift check.
- VST3 SDK at that tag: `ivstprocesscontext.h` fields and flags as §7.1; `IProcessContextRequirements` in `ivstaudioprocessor.h`; categories `kFxDelay`, `kFxDynamics`, `kInstrument`; `ivstmidilearn.h` (`IMidiLearn`) and `ivstdataexchange.h` present; no WKWebView or WebView2 in the tree; VSTGUI has `CNewFileSelector` (`cfileselector.h`) and clipboard calls in `cframe.h`.
