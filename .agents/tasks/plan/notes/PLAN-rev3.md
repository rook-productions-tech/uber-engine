# Über Engine: implementation plan

Status: **draft for Reuben's approval, revision 3.** No code is written, and `uber_engine` is not made a git repository, until Reuben approves this plan (FEASIBILITY §2, decision 6). Every item marked **Reuben's call** is open and is not settled here; §19 lists them all. Revision 3 also challenges the foundations inherited from Übernome (§21). Where that challenge departs from a decision in §2 or in FEASIBILITY §2, it is marked **Proposal for Reuben's approval** (P1–P6, summarised in §2.3) and is not settled either; each proposal says what the plan does instead if Reuben turns it down.

Sources read for this plan:
- `docs/FEASIBILITY.md` (the approved feasibility study) and `Resources/Ubernome_Engine_Design.md` (the brief).
- Übernome at the tag `known-good-2026-12-15` (commit `bad05e19176ba8378967c0222e2be03b71e23691`), read from an export of the tag in `.agents/tasks/plan/ubernome-known-good/`, never from the working tree. Files are cited as `known-good-2026-12-15:<path>`.
- Übersub (`/Users/reuben/repos/personal/ubersub`): `AGENTS.md`, `docs/PLAN.md`, `docs/DESIGN-ui.md`, `CMakeLists.txt`, `plugin/processor.cpp`, `tests/test.h`, and the VST3 SDK headers in its `external/vst3sdk` submodule (tag `v3.8.1_build_84`).
- Übernome's tests at the tag, for how the goldens are loaded: `known-good-2026-12-15:test/golden.test.js` (`v4Of`), `test/compiler.test.js`, `test/notation.test.js` and `test/helpers/golden.js`.
- VSTGUI's font registration in Übersub's submodule (`vstgui4/vstgui/lib/platform/mac/cfontmac.mm`).
- Supporting notes: `.agents/tasks/plan/notes/evidence.md` (corpus counts, line counts, fixture schema versions, SDK facts) and `.agents/tasks/plan/notes/reference-probe.mjs` (the headless run of the reference compiler, §14.2).
- Revision 2 resolved the first review. Revision 3 resolves the second (pass 2, findings 1–8), adds the foundation challenge (§21), and checks the presets against Reuben's preset requirements (§10). This edition of revision 3 also resolves the third review (`.agents/tasks/plan/review.md`, pass 3, findings 1–11); the lines it relies on are in `.agents/tasks/plan/notes/evidence-pass4.md`. It also resolves the fourth review (pass 4, findings 1–6); the lines and counts for those fixes are in `.agents/tasks/plan/notes/evidence-pass5.md`, and the counts come from `.agents/tasks/plan/notes/pass5-check.mjs`.
- For the challenge, at the tag: `docs/FEASIBILITY-free-stream.md`, `docs/DESIGN-phase2.md` (§4–§5), `docs/DESIGN-phase4.md` (§4, §9, §14), `docs/DESIGN-notation.md` (§4.2), `Resources/Backlog.md`, `Resources/backlog_priorities_nov_2026.md`, `Resources/ubernome-polytempo-spec-v1.md`, and the code they cite. Three documents the change request names, `docs/DESIGN-rhythm-architecture.md`, `docs/DESIGN-nested-tuplets.md` and `Resources/cross_barline_tuplets.md`, are not at the tag (`git cat-file -e` fails for each) and were not read, because this plan reads Übernome only at the tag. §21.1 says what that leaves out. Notes: `.agents/tasks/plan/notes/evidence-pass3.md`.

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
20. Facts this plan relies on
21. Foundations: inherited assumptions challenged

## 1. Goal and scope

Über Engine is a portable C++17 rhythm and timing engine. It answers one question per audio block: which rhythmic events fall in this block, at which sample offsets, and where is each stream in its cycle. Four VST3 products are thin shells around it:

| Product | VST3 shape | What an event means |
|---|---|---|
| Übernome VST3 | Instrument, stereo audio out | A click |
| MIDI sequencer | Instrument with an event output bus | A note-on and its note-off |
| Übergate | Audio effect with MIDI in | A gate opening |
| Übertap | Audio effect with MIDI in | A delay tap |

In scope for this plan: the rhythm model (§21 proposes a more open foundation than Übernome's, for Reuben's approval), the port of Übernome's maths, rules and tests from `public/js/lib/` at the tag (schema v8, which stays the import format and the parity baseline), a new polytempo model on the host clock, the host adapter, the threading model, the pattern format and v8 import, presets, the notation port, a UI spike, a first prototype of each product, the testing strategy, the repository layout and house rules, and ordered milestones.

Out of scope: porting Übernome schema v9 or later (decision 4), Windows builds (designed for, built later, as Übersub PLAN §9), an Audio Unit, MIDI file export, Übertap pitch shifting and Übergate MIDI rhythm capture (brief: roadmap and stretch items), and any final product editor before the UI spike has been judged.

## 2. Decisions

### 2.1 Reuben's decisions (FEASIBILITY §2)

| # | Decision | What this plan does with it |
|---|---|---|
| 1 | One engine for instruments and effects | `engine/` and `host/` hold no VST3 code. Each product is a shell (§3, §15). |
| 2 | The Cubase clock is king; the engine may run at a ratio of it, per stream | Every stream position is a pure function of the host position (§6). |
| 3 | The UI is to be explored; the notation is kept | Notation is ported (§11). The editor follows a spike (§12). |
| 4 | Baseline is `known-good-2026-12-15` (schema v8); several polymeter and polytempo streams replace the newer Übernome work | v8 is the only import format (§9.4) and the parity baseline (§14.2); known-good is the source of reusable code and test material. Per-stream clocks are new work (§6). Revision 3 reads the decision as fixing the behaviour baseline, not the data model: proposal P1 (§21.2) delivers nested and cross-bar tuplets in the model itself rather than through streams, which goes beyond FEASIBILITY §2's consequence for decision 4 and is for Reuben's approval (§21.4). |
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
| Pattern format | A new JSON format, `uber-pattern` version 1, that separates rhythm from each product's interpretation (§9) | A rhythm authored once can be reused by every product (brief). JSON keeps it diffable. Revision 2 also kept it "close to v8"; revision 3 replaces that part with proposals P1–P3 (§2.3, §21.2), which change the shape of the format and are for Reuben's approval. |
| Count-in | Kept in the data, not played when host-synced | The host owns pre-roll and its own click. Only matters if D4 adds a self-clocked mode. |
| Live edits while playing | A new plan applies at the next reference bar line, as Übernome's default `tempoPolicy` `bar` (`known-good-2026-12-15:public/js/lib/prefs.js`) | Avoids mid-bar jumps for streams on the main clock; reuses a known behaviour. For streams on other clocks (M3 onwards) the conductor's bar line can fall mid-bar; version 1 still switches the whole plan there, and a per-stream apply point is a D2 option (§21.3 A28). |
| Compilation thread | The main thread, synchronously, with a measured gate: if compiling the worst étude takes over 50 ms on this Mac, it moves to a worker `std::thread` | Simplest correct design first; the threshold makes the move a measured decision. |
| Click guard | The 20 ms per-stream spacing (`MIN_CLICK_INTERVAL_MS`) is enforced inside the block query at run time, for every stream, the reference included, all the time | A new rule, broader than Übernome's. `STREAM_GUARD_S` (`known-good-2026-12-15:public/js/lib/scheduler-core.js`, `guardDrops`, lines 137–150) drops only extra-stream events at an apply point, until that stream's first kept event in the new segment. Über Engine drops any event closer than `guardSamples` to the previous emitted event of the same stream, because the host tempo is not known at compile time and the guard is what bounds the event buffer (§6.6, §6.7). At an étude's own tempo the two agree, since validation already enforces the spacing. Listed as a behaviour difference in §18. |

### 2.3 Proposals for Reuben's approval

§21 challenges what this plan would otherwise inherit from Übernome. Six proposals came out of it. None is settled: each is written into the plan as the recommended path and marked where it applies, and each names what the plan does instead if Reuben turns it down. P1–P4 and P6 are needed before M2 builds the model (§17); P5 is needed before M3 builds the clocks.

| # | Proposal | Departs from | If turned down |
|---|---|---|---|
| P1 | Rhythm as a recursive duration tree laid on a stream's axis, independent of bar lines; meter as a separate track on the same axis (§21.2) | §2.2 "close to v8"; FEASIBILITY §2 decision 4's consequence that streams cover nested tuplets and spans | Bars own cells, cells own flat parts, as v8 (revision 2). Nested and cross-bar tuplets stay out, or come later through Übernome's reserved nesting key |
| P2 | Stable attack ids in the pattern, used by product data and carried on every event (§21.2) | Revision 2's §9.3 (product data keyed by `streamCoord`; not a §2 decision, marked for approval because it changes the format) | Product data keyed by `streamCoord` (`bar`, `beat`, `attack`), as revision 2 |
| P3 | One stream shape for every stream (meter track, rhythm, clock, phase rule, end rule); poly, meter and free streams become settings, not kinds (§21.2) | §2.2 "close to v8" (v8's reference/poly/meter split) | v8's three stream shapes, with `clock` added (revision 2) |
| P4 | Tempo events at any exact position on their clock's axis; v8's bar-line events are a subset (§21.2) | v8's rule "Tempo changes must be on a bar line" (inherited, not a §2 decision; marked for approval because it changes the format) | Tempo events on bar lines only |
| P5 | Clocks form a tree: each clock's tempo map is relative to its parent (`host` or `main` in version 1, a tree of depth 2); reference, linked and own clocks are positions in that tree (§21.2) | §6.3's three fixed clock kinds (revision 2) | The three kinds of §6.3, with a linked clock limited to one constant ratio |
| P6 | Limits in three tiers: engine invariants, v8 import limits (all of Übernome's, for parity), and product limits set per product (§21.2) | §4.1 `limits.js` row ("port", one table) | One `limits.h` with Übernome's values for everything |

## 3. Architecture

```
 pattern JSON / v8 JSON ─► engine/io (parse, validate, import, lower) ─► engine model (Pattern: streams, meter tracks, rhythm trees, clocks; P1–P5)
                                                                        │ compile (main thread)
                                                                        ▼
 ProcessContext ─► host/ adapter ─► BlockTime ─► engine query on an immutable Plan ─► EventBuffer
                                                                        │                 │
                                     products/<p>/dsp (click, gate, taps, MIDI) ◄─────────┘
 engine/notation (model, layout, draw list) ─► ui/ renderer (VSTGUI or web view, §12)
```

| Layer | Contents | Rules |
|---|---|---|
| `engine/core` | Fractions, limits, note values, ratios and modulations, meters and meter tracks, rhythm trees (P1), musical time, tempo maps, stream clocks, the compiler and the block query | Pure C++17, no SDK, no globals, no platform APIs. The query path does not allocate, lock, log or throw. |
| `engine/io` | JSON parser and writer, the `uber-pattern` reader, writer and validator, the v8 importer (the ported v8 validator, then the lowering of v8 into the model, §9.4) | Pure C++17. Allocates; main thread only. |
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
| `limits.js` | 105 | Port, split in three tiers (P6) | `engine/core/limits.h`, `engine/io/v8_limits.h`, `products/<p>/limits.h` | Import-free leaves. Engine invariants (exactness bound, `MIN_CLICK_INTERVAL_MS`, the compile-time stream capacity that sizes buffers) in `limits.h`; every Übernome value kept unchanged for the v8 importer in `v8_limits.h`; product and editor limits (`MAX_STREAMS` as a product limit, D3) per product. Under P6 turned down: one `limits.h` as revision 2. |
| `fraction.js` | 214 | Port | `engine/core/fraction.{h,cpp}` | Cross-reduce, checked arithmetic, overflow is an error, never rounding (§5). |
| `note-values.js` | 450 | Port (maths), port later (formatters) | `engine/core/note_values` and `engine/notation/format` | `convert`, `secondsPerWhole`, `unitInfo`, `meterUnit` are timing. `formatTempo`, `formatMeter` and the other formatters feed notation marks and the UI. |
| `tempo-ratio.js` | 343 | Port | `engine/core/tempo_ratio` | Ratio parser (`parseTempoRatio`, `ratioFactor`), free-text modulation parser (`parseModulation`, `modulationFactor`) and the note glyph table. Messages port as error codes plus English text. |
| `musical-time.js` | 538 | Port and generalise | `engine/core/musical_time`, `rhythm`, `tempo_map`, `stream_cycle` | Layout, coordinates, swing offsets, stream cycles, pass shifts, training gains, tempo map. Seconds become a generic driver axis (§6.1). Under P1, `buildLayout`'s bar-and-cell arithmetic becomes the v8 lowering (§9.4), `attackOffsets` and `swingApplies` become the swing rule of a tree node (applied exactly as Übernome applies them to a cell), and `eventLevel` becomes the role rule of §21.2 P1, which gives the same levels on every lowered v8 document. |
| `exercise.js` | 2,864 | Split | `engine/io/v8_validate`, `engine/core/meter`, `engine/core/tempo_resolve`; editing deferred | Port meter parsing (`parseMeterText`, `meterIssue`), `resolveTempo` (with an incoming-tempo argument, which a clock's own tempo list needs, as `known-good-2026-12-15:docs/FEASIBILITY-free-stream.md` §1 notes), `timingIssue`, `exactnessLcm` and `validateExercise`. Under P1–P3 the ported `validateExercise` is the v8 import validator, kept rule for rule for refusal parity, and the native format gets its own, smaller validator built on the same core modules (§9.1). Defer the edit operations (`setMeter`, `setDivisions`, …) to the editor milestone (M10), after the UI spike. Drop `migrate` and v1–v7 from the C++ code; the reference's `migrate` still produces the v8 inputs of the ported goldens (§2.2, §14.3). |
| `compiler.js` | 600 | Port and generalise | `engine/core/compiler`, `engine/core/query` | `compileScore`, `planRoute` with its full route `{ startBar, loopsDone, countInBars }` including the count-in events (`compiler.js` lines 187–202), pass table, k-way stream merge, coincidence, `firstBoundaryAtOrAfter`, `checkPlayable`. The host uses the canonical route (§6.2); the golden tests use the others, and D4 would if chosen. The lazy generator becomes a cursor over an immutable plan that writes into a caller-owned buffer (§6.6). Under P1 and P3 the compiler expands each stream's rhythm tree to an attack table on that stream's axis instead of walking bars and cells. |
| `streams.js` | 901 | Split | `engine/core` (cycle and coincidence maths); editing deferred | Port `barsCoincide`, `firstBarCoincidence`, `streamsCoincide`, `realignInfo` (cycle and realignment display). Defer the edit operations (`addPolyStream`, `setStreamOffset`, …) to M10. |
| `timeline.js` | 987 | Split | `engine/core` (read side); editing deferred | Port `flatten`, `governingTempo` and `startBar`. Defer bar, section, tempo and loop editing to M10. |
| `scheduler-core.js` | 376 | Redesign | `host/` and `engine/core/query` | The look-ahead timer is replaced by the per-block query. Keep: apply points at bar or beat lines, `isStructural`. The per-stream guard is replaced by a broader rule (§2.2 "Click guard", §6.6). |
| `voices.js` | 88 | Port | `products/ubernome/dsp/voices` | Click voice table, `voiceParams`, `panCompensation`. The limiter is reimplemented as a plug-in limiter; `LIMITER` constants are a starting point, not a parity target (Web Audio's compressor is not portable). |
| `examples.js` | 206 | Port | `engine/io/etude_index` | `parseExampleIndex`, `exampleMatches`, `groupExamples`, `filterChoices`, `sourceLine` for the étude browser (§10.1). |
| `notes-format.js` | 69 | Port | `engine/io/notes_format` | Splits étude notes into What it is / Listen for / Try / Source / Attribution. |
| `notation.js` | 938 | Port, then extend (P1) | `engine/notation/model` | §11. `barModel`, `spellCell` and `polyModel` are ported for the bars a v8 document can produce (each node exactly one beat of a metered bar, or the single node of an unmetered bar, equal leaves); other bars are drawn unspelled until their new code exists (§11.1, §11.2). |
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
| `meter` (meters and meter tracks) | `fraction`, `note_values`, `limits.h` |
| `musical_time` | `fraction` |
| `rhythm` (rhythm trees, attack ids, swing and role rules; P1, P2) | `fraction`, `musical_time`, `meter`, `limits.h` |
| `tempo_map`, `stream_cycle` | `fraction`, `musical_time` |
| `stream_clock` (new, §6) | `fraction`, `musical_time`, `tempo_map` |
| `pattern` (model types) | `fraction`, `note_values`, `meter`, `rhythm`, `limits.h` |
| `tempo_resolve` | `pattern`, `tempo_ratio` |
| `compiler`, `query` | `fraction`, `musical_time`, `rhythm`, `tempo_map`, `stream_cycle`, `stream_clock` (never `pattern` or `engine/io`, mirroring "compiler.js must not import exercise.js") |
| `engine/io/*` | any `engine/core` module |
| `engine/notation/model` | `fraction`, `musical_time`, `note_values`, `meter`, `rhythm`, `limits.h`, `stream_clock` (never `pattern` editing code) |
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

The route used under the host is the canonical playthrough from bar 1 (`startBar` 0, `loopsDone` 0, no count-in), anchored at a host position `hAnchor` (default 0, the project start; a product parameter can move it). Before `hAnchor`, the pattern is silent; a stream with an offset still wraps into the first bar, as in Übernome. `planRoute` itself is ported with its full route `{ startBar, loopsDone, countInBars }`, including the count-in events: the host uses only the canonical route, while the ported goldens run the others (§14.3), and D4, if chosen, would too.

Under P3 and P5 the pass structure belongs to the conductor (stream 0) and its clock, `main`: the conductor's loops and count-in build the pass table exactly as `planRoute` does, and the main clock's tempo map is keyed by the conductor's position, as Übernome's is keyed by `x`. A stream on the main clock takes its phase from the conductor's passes (v8's rule, §6.3); a stream on any other clock has a continuous axis of its own.

What `R` is, and so what an absolute BPM inside a pattern means, is **D1 (Reuben's call)**. The clock code is the same under every D1 option; only how `R` and the driver are chosen differs (§6.8).

### 6.3 Stream clocks

Each stream has a clock that maps the driver axis to its own axis. Three clock kinds cover v8 and every polytempo option under discussion:

| Clock kind | Stream position | Covers |
|---|---|---|
| `reference` | `s = x` (the stream shares the reference axis, with offset and pass shift as in v8) | Every v8 stream. The spec's "follows main". |
| `linked` | `s = a + (p/q)·X`, an exact linear map of the reference's canonical position `X = x + Δ(p)` (below) | A live ratio to the main tempo: the stream keeps p:q of the reference tempo through reference ramps and tempo events, exactly. |
| `own` | `s` from the clock's continuous axis: the clock's tempo map gives the clock position from the driver, and the stream lays its cycles on that axis with its offset | A stream with its own tempo, ratio events, modulations and ramps, independent of the reference's tempo events. A constant own tempo is the spec's "stable initial ratio" or "independent BPM" (D1 decides which). |

A `linked` clock is cheap and exact because the reference already resolves to `x`; the stream never integrates anything itself. An `own` clock is a second tempo map of the same type as the reference's, keyed by the clock's own continuous axis (whole notes of the clock since `hAnchor`). Several streams may name one clock (§9.1), each with its own cycle length, so the map is never keyed by one stream's position; streams on the clock lay their cycles on that axis.

**The end of an own clock's map.** The main clock's map is keyed by the conductor's position, so it restarts on every traversal and a loop repeat restores it: ratios "resolve once along the score" and "repeats never compound" (`known-good-2026-12-15:docs/DESIGN-tempo.md`, decision 5). An own clock's axis is continuous, so its map has no traversal to restart with, and what happens after its last tempo event is open in Übernome too: "repeat its own map (a cycle in seconds), hold its last bar, or stop" (`known-good-2026-12-15:docs/FEASIBILITY-free-stream.md` §3, line 48). The options here are: the map runs once and its last tempo holds; it repeats with a stated period; or it stops the streams on it. This is part of **D2 (Reuben's call)**, beside D21, which covers what a stream's *content* does after its last attack. M3 builds "runs once, last tempo holds" and "repeats with a period" behind the same internal switch as the loop behaviours, so both can be auditioned; neither is the decision. A linked clock with events of its own (P5) has its own option set, which adds "restarts with the conductor's passes" (below).

**Proposal P5 (for Reuben's approval): the three kinds as one clock tree.** Each clock names a parent (in version 1 the host or `main`, below) and has a tempo map whose rates are relative to the parent's rate. `main` has the host as parent and its map is the pattern's tempo list (as D1 resolves it). A `reference` stream sits on `main`. A `linked` clock has `main` as parent, so its map holds ratios to the main tempo: one constant ratio is revision 2's `s = a + (p/q)·X`, and further ratio events or ramps in it give a stream that keeps following the main tempo while changing its own relation to it (the spec's live ratio-to-main combined with "stream-local relative events", spec §3 and §10). An `own` clock has the host as parent. The run-time code is one tempo-map type evaluated parent first. Trade-offs: one code path and one more capability than revision 2, against a composed map that is float wherever a ramp sits under another clock (forward placement stays exact in the stream's position; only the driver time is float, as for any ramp, §6.5) and one more idea to explain. Version 1 bounds the tree at depth 2: a clock's parent is `host` or `main`, and nothing else. So every linked clock follows `main` through `X = x + Δ(p)`, every own clock follows the host, and a clock under an own clock is refused; allowing one (for example "any clock whose own parent is `host`", which would give a linked clock under an own clock its parent's continuous axis in place of `X`) is a later format version. M3's test matrix covers the three allowed placements: on `main`, linked to `main`, and own under the host. Under P5 turned down, the plan keeps revision 2's three kinds and a linked clock holds one constant ratio.

For a linked clock the parent axis is the conductor's canonical position `X = x + Δ(p)` (the music played since bar 1, continuous through loops), not `x`, so a reference loop does not jump a linked stream back unless the loop behaviour says so.

**A linked clock with its own events (P5).** Under P5 a linked clock's tempo list may hold ratio events and ramps of its own, relative to `main`. Four things are stated for them, as for own clocks:

- **Axis.** The linked clock's map is keyed by its own position `s` and gives the parent position `X` from it, the same map type and key rule as every other clock (`main` is keyed by the conductor's position, an own clock by its own axis) and the same form as Übernome's maps, keyed by the axis they time. A constant ratio `p/q` from `X0` is `X = X0 + (q/p)·(s − s0)`, which is revision 2's `s = a + (p/q)·X`. A ramp has the form of §6.5 (ratio linear in `s`, `X` from `C·ln(1 + u)`), so attack positions stay exact in `s` and only `X`, and so the driver time, is float inside a ramp. The stream's position at a block start comes from `X` through the map's inverse, as an own clock's does (§6.5). An event's `at` is therefore a position on `s`. Events placed at conductor positions (on `X`) or at host positions are converted at compile time to positions on `s`, as §6.4 converts them for own clocks; which placements the format offers is D2's placement question for this clock kind too.
- **Passes.** `X` never restarts, so the list needs a pass rule. The options are: (i) it runs once along `X`, so a ratio change takes effect once in the whole playback and a conductor loop does not restore the earlier relation; (ii) it restarts with the conductor's passes, so at each pass start the clock's ratio and ramp state return to the start of its list and loop repeats never compound, the A43 rule that `main` follows (the stream's phase still follows the loop behaviour switch, preserve or reset, below); (iii) it repeats with a stated period of its own; (iv) it stops the streams on it.
- **After the last event.** Under (i) and (ii) the last ratio holds until the list ends or the pass restarts it; (iii) and (iv) are as for own clocks.
- **Exactness.** `X` grows without bound, so the linked clock's position is kept as an exact offset from its last tempo event (under (ii), from the current pass start) plus that event's or pass's start, converted to `double` once per event, and `X` itself as the pass start plus the in-pass position, `Δ(p)` being one multiplication (§5). §21.2 P6's open technical item covers it.

The pass rule and what follows the last event are part of **D2 (Reuben's call)**. M3 builds (i) and (ii) behind the same internal switch as the loop and own-clock map-end behaviours, so both can be auditioned; neither is the decision. Under P5 turned down, a linked clock holds one constant ratio and none of this applies.

Phase rules carried over from Übernome: offsets are phase shifts in the stream's own whole notes (`0 ≤ offset < C`), training gains use the stream's cycle index, mute and solo never touch timing (DESIGN-phase4 §5.2, §5.3). For `own` and linked clocks the stream's phase comes from its own continuous position, not the reference's passes, which is the spec's "local pattern repetition" default (`known-good-2026-12-15:Resources/ubernome-polytempo-spec-v1.md` §5). How a pattern loop treats these streams (preserve phase, or reset all at the loop start) is part of D2. No loop field for it exists in the format until D2 is decided. M3 builds both behaviours behind an internal switch, not a format field: preserve phase (the spec §5 default) and reset all.

### 6.4 Stream tempo events

Übernome tempo maps are keyed by the axis they time: the reference map by `x`. An `own` clock's map is therefore naturally keyed by the clock's own continuous axis (clock-local events, §6.3), on which its streams lay their cycles. Events at host positions, or at reference positions, are the alternative (spec §4.3). Where stream tempo events live is **D2 (Reuben's call)**. The engine does not need the answer to be built:

- Clock-local events go straight into the clock's map.
- Events at reference or host positions are converted at compile time to positions on the clock's axis by mapping the event position through the clock up to that point. For constant segments this is exact. For a ramp that ends at a host position, the end is found with the float inverse (Übernome's `segmentPositionAt` form) and the event is refused if it cannot be made exact; that refusal rule is part of D2.

Either way the run-time representation is one tempo map per `own` clock, and under P5 one per linked clock with events of its own, keyed the same way by the clock's own position (§6.3). The ratio language carries over unchanged: `a:b` is previous:new (new = previous × b/a, `known-good-2026-12-15:public/js/lib/tempo-ratio.js`), relative to the immediately preceding effective tempo of the same clock (the spec's "same stream", §3, since a stream's tempo is its clock's).

### 6.5 Ramps

Übernome ramps are linear in position (`rateIn`: rate linear in `x`) with curve `beats`, timed by `C·ln(1 + u)` and inverted for display by `expm1` (`segmentPositionAt`). The port keeps this form on the driver axis: the forward map (position → driver) is used to place events, so events stay exact in position and float only in driver time; the inverse is used only to find the stream's phase at a block start and for display. Host tempo ramps need no special code, because the driver axis is host quarter notes: a stream at a fixed ratio follows whatever Cubase does.

### 6.6 The block query

The compiler produces an immutable `Plan`: the conductor's layout and attacks, the pass table, the tempo maps, each stream's attack table (attacks sorted by position on the stream's axis, as `streamCycle` sorts a cycle) and clock. Under P1 the attack tables come from expanding each stream's rhythm tree; under P1 turned down, from bars and cells as in Übernome. Nothing below depends on which.

The query returns every event whose sample index falls in the block, in strict order (by driver position, ties by stream index, as `scorePassEvents`), written into a caller-owned fixed-capacity buffer. Its signature and cursor are below.

- Per stream it finds the first cycle at or after the window start (one inverse, then exact forward checks), then walks attacks forward, like `streamItems`.
- Each event carries Übernome's fields (`pass`, `abs`, `coord`, `kind`, `level`, `downbeat`, `attack`, `barIndex`, `stream`, `streamCoord`, `cycle`, `train`, `coincident`) plus four new ones: its attack id (P2; under P2 turned down, `streamCoord` alone identifies the attack), its driver time, its absolute sample index (§7.2) and its `span`, the exact planned distance to the next attack of the same stream (the gate and sequencer need a duration; Übernome events have none). `span` comes from the plan and is not changed by the guard below. Übernome's fields are kept so the parity dumps compare like for like (§14.2); for a lowered v8 document the lowering records each attack's v8 `coord` or `streamCoord` (§9.4).

The query is resumable and keeps its state in a caller-owned cursor:

`query(plan, cursor, window, out) → { count, done }`

- `window` is the block's sample range `[s0, s0 + numSamples)` with the conversion from driver positions to absolute samples (§7.2). Internally it searches the driver range widened by δ on each side (§7.2), but the sample index is the only test of membership.
- `cursor` holds, per stream, the next attack to consider and the last emitted event's identity (`pass`, `cycle`, attack ordinal). The guard's state, each stream's last emitted absolute sample index, sits beside it (below).
- **Order.** The order of events is the driver-position order above: (pass, driver position, stream index). Within one stream, that order is the same as the order of identities (pass, cycle, attack ordinal), because a stream's attacks are sorted by position inside a cycle, cycles follow each other, and passes follow each other (a stream on its own continuous axis, §6.3, has pass 0 throughout). The cursor skips any event of a stream at or before that stream's last emitted identity in this order. The sample index is never used to decide "already emitted".
- **Membership.** While samples are continuous, each stream's walk resumes from its cursor, not from `h0`. An event not yet emitted is kept if its sample index is below `s0 + numSamples`. If its index is below `s0`, it fell between blocks because the host's music position moved from the prediction (by less than δ at a steady tempo, by up to the drift of a tempo ramp, §7.3): it is emitted at offset 0, provided its driver position is no more than μ (the margin of §7.3) before `h0`. An event further back than that was skipped by a forward music jump and is not played (§7.3). After a reset at a split (a plan switch, a slot recall or a wrap inside the block), the walk starts at the split's exact driver position and only samples from the split on belong to it; after any other reset, the walk starts from `h0 − δ` (or from `cycleStartMusic` at a block-edge wrap, §7.3).
- **Reset points.** The cursor is reset (emptied, so the next query starts from the window) on: a start (§7.3), a seek or a backward music jump (§7.3), a wrap split (§7.3), a plan switch (§8), a slot recall in either mode (§10.4), and any change of `hAnchor` (a product parameter or Start Over). A reset never causes a product flush by itself; a product flushes only where §7.4 says so, or where it asks for one (Übertap's Cut on a recall, for example).
- **The 20 ms guard runs inside the query.** Per stream, an event whose sample index is less than the last emitted index plus `guardSamples = ceil(MIN_CLICK_INTERVAL_MS / 1000 × sampleRate)` is dropped and counted. This is a new rule, broader than Übernome's (§2.2 "Click guard"): Übernome's `guardDrops` drops only extra-stream events at an apply point, while this guard covers every stream, the reference included, all the time, so every product gets it and the buffer bound below holds whatever the host tempo or a stream's ratio. The guard keeps each stream's last emitted sample index apart from the cursor's identities: a reset at a plan switch or a recall clears the identities but keeps that index, so the guard also spans the switch, as Übernome's does across an apply point. A start or a seek clears both.
- **Capacity.** `capacity = kMaxStreams × (ceil(maxSamplesPerBlock / guardSamples) + 1)` events, with `maxSamplesPerBlock` and `sampleRate` from `setupProcessing`, where the buffer is allocated. With the guard in the query, one block can never hold more events than that.
- **Nothing is dropped for space.** If `out` fills before the window is done (only possible when a caller passes a smaller buffer, as the tests do on purpose), the query returns with the cursor where it stopped and the caller calls again until `done` is true.
- Coincidence is computed per group of equal positions across streams, as Übernome does, but only among streams on the same axis. Across axes (polytempo), exact coincidence needs equal driver positions, which constant exact ratios give and ramps do not; the plan computes it where it is exact and marks it unknown otherwise.

### 6.7 Limits under a host clock

Übernome validates click spacing at the pattern's own tempo (`timingIssue`, `minIntervalOk`). Under the host, the tempo can change at any time, so:

- Validation runs at the reference host tempo implied by D1, so imports behave as in Übernome.
- At run time the block query applies a per-stream minimum spacing of `MIN_CLICK_INTERVAL_MS` (20 ms) in samples (§6.6): an event closer than that to the previous emitted event of the same stream is dropped and counted. This is a new rule, broader than Übernome's apply-point guard (§2.2 "Click guard"), and it changes behaviour: at a high host tempo the sequencer and the gate lose reference events that Übernome would have played (§18). The rule is the same for every product, because it is also what bounds the event buffer. Each product's live state shows the drop count, so a user who pushes the host tempo too far sees why events vanish.
- Parity runs (§14.2) assert zero guard drops: every étude passes Übernome's own spacing check at its own tempo, so a drop there is a port bug.
- `MAX_CLICKS` (4096) bounds compile cost per pass, independent of tempo.

### 6.8 How the open decisions plug in

| Decision | Engine impact |
|---|---|
| D1 absolute BPM | Chooses `R` and the driver for each clock. Option (a): `R` is fixed per pattern (for an imported étude, its first tempo), driver = host quarters. Option (b): driver = host seconds since `hAnchor`. Option (c): (a) or (b) per stream; the same clock code, with the driver chosen per clock. All three use the same clock code. |
| D2 event placement | Chooses which event positions the format accepts, how loops treat `own` and linked streams, what an own clock's map does after its last event, the pass rule of a linked clock's own events (§6.3), and whether live edits apply per stream on other clocks (§21.3 A28). One run-time map per clock either way. |
| D3 stream count | Raises the product limit up to the compile-time capacity; parameter ID blocks are reserved per stream slot (§13.1). |
| D4 self-clocked mode | Adds a driver from an internal sample counter. No engine change. |
| D21 stream end rules and regions | Chooses the end rules a through-composed stream may use and whether streams may enter and leave at chosen positions (§9.1). Under P3 the compiler represents an end rule as the stream's attack table plus a rule for what follows its last attack; no clock change. |

## 7. Host adapter

### 7.1 What it reads

The adapter declares its needs through `IProcessContextRequirements` (`ivstaudioprocessor.h`: `kNeedProjectTimeMusic`, `kNeedTempo`, `kNeedCycleMusic`, `kNeedTransportState`, `kNeedTimeSignature`, `kNeedBarPositionMusic`, `kNeedContinousTimeSamples`) and reads, per block, from `ProcessContext` (`ivstprocesscontext.h`): `state` (`kPlaying`, `kCycleActive`, and the validity flags), `sampleRate`, `projectTimeSamples`, `continousTimeSamples`, `projectTimeMusic`, `cycleStartMusic`, `cycleEndMusic`, `tempo`, `timeSigNumerator`, `timeSigDenominator` and `barPositionMusic`. The shell copies these into a plain `HostBlock` struct, so `host/` has no SDK dependency and runs offline.

Übersub reads only the play state (`plugin/processor.cpp`, `process`: `kPlaying` edge → `allNotesOff`), so everything below is new.

### 7.2 Block time

For each block the adapter produces `BlockTime { s0, numSamples, h0, samplesPerQuarter, playing, seek, wrap }`:

- `s0 = projectTimeSamples`; `h0 = projectTimeMusic`; `samplesPerQuarter = 60 · sampleRate / tempo`. The host's `h0` is taken as truth for every block; the adapter never carries a predicted `h1` forward.
- If `kProjectTimeMusicValid` is missing, `h0` is derived from `projectTimeSamples` and `tempo` (correct only at a constant host tempo; logged as a degraded mode). If `kTempoValid` is missing, the last valid tempo is held; with none, the product stays silent.
- **Sample index.** An event at driver position `hE` gets the absolute sample position `a = s0 + (hE − h0) · samplesPerQuarter` and the absolute sample index `ceil(a − ε)` with `ε = 1e-6` samples. The exact `hE` (a fraction, or a `DriverTime` with a float part) is converted to `double` once, and the comparison is made on doubles; nothing is converted back to a fraction.
- **Membership.** The query searches up to `h0 + numSamples / samplesPerQuarter + δ`, with δ two samples' worth of quarters, from each stream's cursor (after a reset, from the split's driver position or from `h0 − δ`, as §6.6 says). Searching past the block end means an event that the host's next `h0` moves back across a block edge is still seen. The rule for what is kept is §6.6's, stated once there.
- **No doubles, no losses.** The per-stream cursor (§6.6) skips any event at or before the stream's last emitted identity, so an event seen by two widened windows is emitted once, and an event that fell between blocks because the host's `h0` moved from the prediction (by less than μ) is emitted at offset 0, never lost. The cursor's reset points are listed in §6.6.
- Targets: identical sample indices for every block size at a constant tempo; under host tempo changes, at most one sample of difference between block sizes, except an event emitted late at offset 0 after drift, which is at most μ late. All are measured by the tests in §14.4, not assumed.

### 7.3 Discontinuities

Jumps are detected in the sample domain. A host tempo change makes `projectTimeMusic` drift from any prediction by an amount that grows with block size and the size of the change (for example, about 3.6e-4 quarters per 1024-sample block at 48 kHz with a 1 BPM step per block), so music-time differences are information, never a reason to flush.

| Condition | Detection | Engine action |
|---|---|---|
| Start | `kPlaying` rises | Reset the cursor; query from the block. Nothing is replayed (every position is a lookup). |
| Stop | `kPlaying` falls | Product flush (§7.4). No events while stopped (unless D4 adds a self-clocked mode). |
| Seek or jump | Playing, and `projectTimeSamples ≠ prev.projectTimeSamples + prev.numSamples`. When `kContTimeValid` is set, `continousTimeSamples` advancing by exactly `prev.numSamples` while project time jumps confirms a seek rather than a dropout; the M0 probe records which Cubase sends | Flush, reset the cursor, query from the new block. |
| Cycle (loop) wrap at a block edge | A seek (above) whose new `projectTimeMusic` is within one block of `cycleStartMusic`, while `kCycleActive` with `cycleStartMusic < cycleEndMusic`, and which is not the expected continuation of a split (next row) | Same as a seek, except that when `h0` is no more than μ after `cycleStartMusic` the query searches from `cycleStartMusic` rather than `h0 − δ`, so events between the cycle start and `h0` are emitted at offset 0 (§6.6 membership) rather than lost. Recorded as a wrap for the tests. |
| Cycle wrap inside a block | `inCycle` (defined below this table), sample continuity, and `cycleEndMusic < hEnd − μ`, where `hEnd = h0 + numSamples / samplesPerQuarter` is the predicted music end and μ is the margin defined below this table | Split the block at the wrap sample: query up to the wrap, flush, reset the cursor, query from `cycleStartMusic` for the rest (`tail` quarters). Record the expected continuation: the next block starts at sample `s0 + numSamples` and music `cycleStartMusic + tail`. If the next block arrives as a "seek" whose `projectTimeMusic` is within μ of that expected position, it is a continuation: no flush and no cursor reset. Whether Cubase ever delivers a wrap inside a block is measured in M0 (§17); the split is implemented either way. |
| Pre-roll | `h0 < hAnchor` (negative project time during pre-roll) | Silence before the anchor; no flush needed. |
| Tempo change, including tempo-track ramps | `tempo` differs from the previous block, or `projectTimeMusic` drifts, with sample continuity | Never a discontinuity, whatever the size of the drift: positions are in host quarters and the host's `h0` is truth. |
| Forward music jump with continuous samples | Sample continuity, but `projectTimeMusic` jumps forward by more than a block (for example the tempo track edited while playing) | No flush, no reset. Events more than μ before the new `h0` were skipped by the jump and are not played (§6.6 membership); none is played late in a burst. Counted in the probe and tests. |
| Backward music jump with continuous samples | Sample continuity, but `projectTimeMusic` moves backward by more than a block's worth of quarters | Treated as a seek: flush, reset the cursor, query from the new block. The host's `h0` is truth, so the music it now reports is played again. (The alternative, playing nothing until the music passes the last emitted event, would leave a silent gap whose length depends on how far the host jumped.) A tempo-ramp drift is far smaller than a block, so this never fires on a ramp. |
| Offline render | `processMode == kOffline` | Same code path. Acceptance is Übersub's null test (export equals playback, Übersub PLAN §10). |

**Margin μ (wraps and drift).** The prediction `hEnd` uses the block's start tempo, so on a host tempo ramp it drifts (about 3.6e-4 quarters per 1024-sample block in the example above, more at larger blocks). δ (two samples) is smaller than that drift, so the margin is a separate constant, used both here and for how late a drifted event may still be played (§6.6 membership): μ starts at 1 ms of music at the block's tempo (`0.001 × tempo / 60` quarters, 0.002 quarters at 120 BPM) and is set from the drift the M0 probe measures on a Cubase tempo-track ramp at block size 4096.

**In the cycle.** Both the split and the margin rule apply only when the block starts inside a real cycle range:

```
inCycle = kCycleActive and cycleStartMusic < cycleEndMusic
          and cycleStartMusic − μ ≤ h0 < cycleEndMusic
```

Outside that range the cycle is ignored. Playback that starts after the right locator with cycle on, or a seek past it, plays on without splits, flushes or silence, exactly as with cycle off; an empty or inverted cycle (`cycleEndMusic ≤ cycleStartMusic`) is ignored the same way.

Three rules make the margin safe both ways: while `inCycle`, the query never emits an event at or after `cycleEndMusic` before a wrap; a block whose real wrap falls less than μ before its end is therefore not split, and the next block's seek is a block-edge wrap that searches from `cycleStartMusic`, so the events at the cycle start come at offset 0 of that block, at most μ late; and a split followed by its expected continuation never flushes twice.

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
        reset the query cursor at the split (no product flush); staged's walk starts at the split's driver position (§6.6)
    else:
        keep staged; it applies at the following bar line once retired is free
```

"The next bar line of active" is the conductor's. The switch is one atomic change for every stream, so for a stream on an own clock or a linked clock with a ratio it can fall mid-bar or inside a node; that stream's walk starts at the split like any other (§6.6). A per-stream apply point is a D2 option (§21.3 A28).

Main thread:

- Before every publish: `delete retired.exchange(null)`, then `delete pending.exchange(newPlan)`. The second delete is safe because a plan still in `pending` was never seen by the audio thread.
- Also collect `retired` in `notify` (any `IMessage`), in `setState`, in `setActive(false)` (after processing has stopped, when `staged` and `active` are also freed) and in the destructor.
- **A collection timer.** Nothing else on the main thread is guaranteed to run between two bar lines: the editor's live state goes to the controller through `DataExchangeHandler` (Übersub `plugin/processor.cpp` line 76), not through the processor's `notify`. So the processor owns a `Steinberg::Timer` from the SDK's `base/source/timer.h` (`Timer::create (ITimerCallback*, uint32 intervalMilliseconds)`, line 136; `stop ()`, line 138), which the house rules allow because it is part of the SDK:

```
Main thread, processor (an ITimerCallback):
  setActive(true):  collectTimer = Timer::create(this, 50)
  onTimer:          delete retired.exchange(null)
  setActive(false): collectTimer->stop(); release it; then free retired, staged and active
```

At most four plans exist at once, so memory stays bounded. While `retired` is full, nothing new is taken and nothing is retired, so the audio thread never stores into a full slot and the main thread never deletes a plan the audio thread still reads. Bound: a staged plan applies at most one bar plus one timer interval (50 ms) late. Trace of the worst case, two publishes inside one bar: P1 is taken (`staged = P1`); P2 is taken (`retired = P1`, `staged = P2`); at the bar line `retired` is full, so P2 waits; the timer collects `retired` within 50 ms; P2 applies at the next bar line. M3's TSan test runs exactly this trace with no further publish and asserts that P2 is active within one bar plus 50 ms.

**Slot banks** (Übergate, Übertap, §10.4) use the same exchange with a `Bank` in place of a `Plan`: an immutable object that owns the 16 compiled slot plans. A MIDI recall selects a plan inside the active bank, which is an index change with no ownership change; it resets the query cursor at the recall sample (§6.6), in either recall mode. Changing one slot builds a new bank on the main thread (the unchanged plans are deep-copied there) and publishes it; bank memory is measured in M6 (§18).

**Parameters** follow Übersub: an array of atomics written by `setNormalised`, read at block start, with a `stateChanged` flag on `setState` (`plugin/processor.cpp`, `setState` and `loadSharedValues`).

**Live state** to the editor (per-stream position, cycle and phase, the held attacks for the notation highlight) goes through the SDK's `DataExchangeHandler`, one fixed-size block per audio block, as Übersub's `sendLiveState` does. The processor sends it only while the editor is open (Übersub's `kEditorOpenMessage`).

**Pattern edits** reach the processor as an `IMessage` carrying the pattern bytes (main thread to main thread), and the processor compiles in `notify`. The controller reads the same bytes in `setComponentState`, as Übersub's controller does.

**Checks.** An allocation counter (a replaced global `operator new` in the test binary) asserts zero allocations across the query and every product's process path. A ThreadSanitizer build of a stress test publishes plans in a tight loop while a fake audio thread consumes them (TSan is a compiler feature, not a dependency).

## 9. Pattern format, state and v8 import

### 9.1 `uber-pattern` version 1

This section describes the format under proposals P1–P3 (§2.3, §21.2), for Reuben's approval. If they are turned down, version 1 has revision 2's shape instead: a `timeline` holding v8's `sections`, `loops`, `countIn`, `swing` and `distinctDownbeat` unchanged, and `streams` with v8's fields (less `audio`) plus a `clock`, so the v8 validator rules port one for one and serve as the native validator too. The bullets below on clocks, fractions and sizes hold either way.

A UTF-8 JSON document. A 4/4 conductor whose first beat is a triplet, and a 3-against-2 polyrhythm over one whole note:

```json
{
  "format": "uber-pattern",
  "version": 1,
  "title": "…",
  "notes": "…",
  "distinctDownbeat": true,
  "clocks": [ { "id": "main", "parent": "host", "tempo": [ { "at": "0", "bpm": "100", "unit": "1/4" } ] } ],
  "streams": [
    { "id": "ref", "name": "", "clock": "main", "phase": "conductor", "end": "repeat",
      "meter": [ { "meter": { "num": 4, "den": 4 }, "groups": [4], "beats": [1, 1, 1, 1] } ],
      "rhythm": [
        { "span": "1/4", "children": [ { "id": "a1", "level": "accent" }, { "id": "a2", "level": "normal" }, { "id": "a3", "level": "normal" } ] },
        { "span": "1/4", "children": [ { "id": "a4", "level": "normal" } ] },
        { "span": "1/2", "children": [ { "id": "a5", "level": "normal", "weight": 2 }, { "id": "a6", "level": "normal" } ] }
      ],
      "sections": [ { "name": "", "fromBar": 0, "beatUnit": "1/4" } ],
      "loops": [], "countIn": { "bars": 0 }, "swing": { "ratio": "1/2", "unit": "1/8" }, "training": null },
    { "id": "st2", "name": "", "clock": "main", "phase": { "offset": "0" }, "end": "repeat",
      "meter": [ { "span": "1", "beats": 3 } ],
      "rhythm": [ { "span": "1", "tuplet": { "n": 3, "m": 2 },
                    "children": [ { "id": "b1", "level": "accent" }, { "id": "b2", "level": "normal" }, { "id": "b3", "level": "normal" } ] } ],
      "swing": null, "training": null }
  ]
}
```

- **Streams all have one shape (P3).** Every stream has a `meter` track, a `rhythm`, a `clock`, a `phase` rule and an `end` rule. Stream 0 is the conductor (`"phase": "conductor"`): it alone holds `sections`, `loops` and `countIn`, and its passes are v8's (§6.2). Every other stream on the main clock takes its phase from the conductor's passes with `offset` (`0 ≤ offset < C`), exactly as a v8 extra stream does (DESIGN-phase4 §4.4), including a loop's `streamPhase` continue or restart. Polymeter, polyrhythm and a long through-composed part are settings of this shape, not kinds.
- **Meter track.** A list of bars laid end to end on the stream's axis. A metered bar is `{ meter, groups, beats }`: the v8 meter (irrational and additive, with `terms`), groups, and the beat cells' pulses that v8 stored in each cell. An unmetered bar is `{ span, beats }`: a length with N equal beats, which is how a v8 poly stream's one-bar cycle is written. The meter track carries no rhythm.
- **Rhythm (P1).** A list of top-level nodes laid end to end from position 0, each with an exact `span`. A node's `children` divide its span by weight (`weight`, a positive integer, default 1): child span = parent span × weight / Σ weights. A child is a node (nesting) or a leaf (`id`, `level` `accent`, `normal` or `mute`). The top-level spans must add up to the meter track's length; a node may cross a bar line of the meter track (a cross-bar tuplet). `tuplet: { n, m }` is optional notation intent ("n in the time of m"), never used for timing, which is Übernome's poly `against` (DESIGN-phase4 §4.2) generalised to any node. Its validation: `tuplet.n` equals the sum of the node's children's weights (so the weighted triplet of §14.3, weights 2 and 1, has `n` 3), and `tuplet.m` is an integer from 1 to `DIVISIONS_MAX` (a product-tier limit, P6, starting at Übernome's 16, the range v8 gives `against`, `known-good-2026-12-15:public/js/lib/exercise.js` lines 1704–1706). A node without `tuplet` gets its N:M from the notation's ratio rule (`known-good-2026-12-15:docs/DESIGN-notation.md` §4.2 rule 3). A v8 cell lowers to a top-level node of span `pulses × unit` with N leaves of weight 1, so every v8 rhythm is a one-level tree whose nodes end on bar lines.
- **Swing** stays at stream level with v8's shape and v8's rule, applied to every node rather than every cell: a node swings when its children are N equal-weight leaves, N is even and the child span equals the swing unit (`swingApplies` and `attackOffsets`, `known-good-2026-12-15:public/js/lib/musical-time.js` lines 102 and 111). Per-node swing is an extension point, not version 1. Each stream's `swing` is its own; `null` means no swing. A stream never inherits the conductor's swing, so the lowering writes every stream's swing explicitly (§9.4).
- **Roles** (the voice level of each attack) are derived, as Übernome derives them (`eventLevel`, lines 128–131). The rule is ordered; the first line that matches wins:

  ```
  level(leaf) =
    mute      if leaf.level = mute
    downbeat  if leaf.level = accent, the leaf is at a bar start of the meter track, and distinctDownbeat is on
    accent    if leaf.level = accent (any other position, or distinctDownbeat off)
    normal    if leaf.level = normal and the leaf is at a beat start of the meter track
    sub       otherwise (a normal leaf not at a beat start)
  ```

  An accent is never `sub`. `eventLevel` returns `accent` for every accent except the first attack of cell 0 with Distinct downbeat on, at any attack index and in any cell, and the études rely on it: across the reference and meter streams of the 70 études, 289 accents sit on the first attack of a cell other than cell 0 and 56 on a later attack, in 9 files (`.agents/tasks/plan/notes/pass5-check.mjs`). On a lowered v8 document the rule gives the same level for every attack, because a v8 cell's first attack is the only one at its beat start (Übernome never swings attack 0) and cell 0's first attack is the only one at the bar start. A poly stream's attacks all sit on beat starts of its unmetered bar and its first attack on the bar start, which is what Übernome's poly branch gives them (`eventLevel(parts[k].level, 0, k, distinct)`, `musical-time.js` line 157): normal leaves keep the beat voice, the first accent is the downbeat with Distinct downbeat on, and other accents stay accents.
- **Kind and downbeat** are derived the same way: `kind` is `beat` for a leaf at a beat start of the meter track, else `sub`; `downbeat` is true for a leaf at a bar start of the meter track. On a lowered v8 document these equal Übernome's values: the reference and meter streams set `kind` to `beat` for k = 0 and `downbeat` for the first attack of cell 0 (`known-good-2026-12-15:public/js/lib/compiler.js` lines 145 and 147, `musical-time.js` lines 170–171), and a poly stream sets `kind: 'beat'` for every attack and `downbeat` for the first (`musical-time.js` lines 156–157), which are the beat starts and the bar start of its unmetered bar. Count-in events are not leaves; they keep `planRoute`'s fields (`compiler.js` line 332).
- **Attack ids (P2).** Each leaf has an `id`, unique within its stream: a string of 1 to 32 characters from `A–Z a–z 0–9 . _ -`. The v8 importer derives them deterministically, in decimal, so the same v8 file always gives the same ids. For the conductor the id is `"<barIndex>.<beat>.<attack>"`: the event's flat `barIndex`, counted across all sections (`known-good-2026-12-15:public/js/lib/compiler.js` line 149, from `layout.forEach((entry, barIndex) …)` at line 134), the cell index and the attack ordinal `k` (`attack: k`, line 148). The reference's `coord` is not used for this: its `bar` is the index inside the section (`buildLayout` pushes `bar: b` from `section.bars.forEach((bar, b) …)`, `musical-time.js` lines 80 and 90) and it has no attack field, so it repeats across sections. For an extra stream the id is `"<bar>.<beat>.<attack>"` from its `streamCoord`, whose `bar` is the bar of the stream's one cycle (`musical-time.js` lines 156 and 170). For example `"3.1.2"`. Over the 70 études these ids are unique within every stream; the section-relative form would repeat in all 11 études that have more than one section (`.agents/tasks/plan/notes/pass5-check.mjs`), and M2 checks uniqueness on every lowered étude and golden (§14.2). Ids that an editor mints always start with a letter (`n` followed by a decimal number one above the largest such number already in the stream), so they can never equal a v8-derived id, which starts with a digit; an editor keeps the ids of leaves it does not touch. Hand-written patterns may use any id that starts with a letter, as the example above does. Product data (§9.3) refers to attacks by stream id and attack id, and every event carries its attack id (§6.6).
- **Clocks (P5).** `clocks` lists clocks with a `parent` and a `tempo` list. Version 1 accepts exactly one clock, `main`, with parent `host`, and every stream must name it, which is revision 2's "`reference` only" rule in this shape. Further clocks (linked and own, §6.3) come in the format version that follows D1 and D2, with their fields decided then. A reader refuses a clock or parent it does not know.
- **Tempo events (P4)** are `{ at, bpm, unit }` plus v8's optional `ratio`, `modulation` and `ramp`, with `at` an exact position on the clock's axis (for `main`, the conductor's position in whole notes) rather than v8's `{ bar, beat, offset }` with the bar-line rule. v8's events lower to the position of their bar line. Apply points for live edits stay at bar lines (§2.2).
- **End rule.** Version 1 accepts `"end": "repeat"` only: a stream's content repeats as v8's cycles do, and the conductor repeats the whole pattern as v8 does after its last pass. Other end rules (hold, stop) and regions (a stream entering and leaving at chosen positions) are **D21 (Reuben's call)**; the field exists so adding them is not a shape change.
- **Loops** keep v8's fields and semantics on the conductor, with `from` and `to` in the conductor's meter-track bars. A new rule: a loop boundary may not fall inside a rhythm node. The count is a product limit (P6), one in version 1, as v8.
- `audio` (kit, pitch, gain, pan, mute, solo) is sound, not rhythm, and lives in the product data (§9.3). `distinctDownbeat` stays in the pattern because it changes event levels, not only sound.
- Fractions are strings `"n"` or `"n/d"`, as in Übernome.
- **Validation.** The native validator checks the shape above, the meter rules (ported), tempo events (ported resolver, `resolveTempo`), the 20 ms rule and the exactness budget on each clock segment, and the limits of P6. It is new code: the v8 validator's rules are written against v8's shape and stay in the importer (§9.4). A property test lowers every étude and checks that the result passes the native validator and compiles to the same events (§14.2).
- Size and depth limits (`known-good-2026-12-15:public/js/lib/limits.js`): one pattern is at most `MAX_EXERCISE_BYTES` (2 MiB). `MAX_FILE_BYTES` (8 MiB) applies only to an imported or exported `.json` file. A component state or `.vstpreset` holds up to 17 patterns (`PATN` plus 16 `SLOT` chunks, §9.3), so it is capped at `17 × MAX_EXERCISE_BYTES` plus 1 MiB of product data; a reader refuses a larger stream before parsing any chunk, and the writer refuses to save past the cap with a message (a new constant, `MAX_STATE_BYTES`, in `limits.h`). A rhythm tree is at most `MAX_RHYTHM_DEPTH` levels deep (a new product-tier constant, P6; its value is set in M2 from the notation's spelling depth and the parser's depth limit of 64).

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

Readers skip unknown tags and default missing ones, the Übersub rule. Product data that refers to the rhythm (a gate length per attack, a pan per tap, a MIDI note per stream) is keyed by stream id and attack id (P2), so it survives every edit that keeps the attack, including inserting a bar before it or nesting it inside a new tuplet, and is dropped, with a count shown, when the attack is deleted. Under P2 turned down it is keyed by `streamCoord` (`bar`, `beat`, `attack`), as revision 2, and is lost whenever an edit shifts those coordinates.

### 9.4 v8 import

The importer reads a v8 exercise (`schemaVersion` 8) and:

1. Refuses any other `schemaVersion` with a message: older ones "open it in Übernome and export it again"; 9 or later "made by a newer Übernome; this version reads v8". These refusals (path `/schemaVersion`) deliberately differ from the reference, whose `migrate` migrates older files and words the newer-version refusal its own way (`known-good-2026-12-15:public/js/lib/exercise.js`, `migrate`). They are excluded from the refusal dumps (§14.2).
2. Validates it with the ported v8 rules (`validateExercise` and `checkPlayable`, in that order, as `loadExercise` in `known-good-2026-12-15:public/js/lib/storage.js`), returning the same paths and messages as the reference for every other problem.
3. Lowers it into the model of §9.1, every stream on the `main` clock. The reference becomes the conductor: its bars become the meter track (meter, groups, cell pulses as beats), each cell becomes a top-level node of N leaves, its sections become section labels (name, first bar, `beatUnit`), its tempo events go to `main` at their bar-line positions, and `loops`, `countIn` and the exercise `swing` move onto it. A `meter` stream lowers the same way; a `poly` stream becomes one unmetered bar of `span` with N beats and one node of N leaves with `tuplet: { n: N, m: against }` when `against` is set. Swing: the conductor takes the exercise `swing`, as the reference does (`resolveSwing(doc.swing, …)`, `compiler.js` line 120); a meter stream takes its own `swing`; a meter stream without `swing`, and every poly stream (v8 has no `swing` key for poly, `exercise.js` line 1608), lower with `swing: null`, because the reference applies none to them (`resolveSwing(stream.swing, …)` in `streamCycle`, `musical-time.js` line 168, and none in the poly branch). Attack ids are `"<barIndex>.<beat>.<attack>"` for the conductor (flat bar index across sections, cell index, attack ordinal) and `"<bar>.<beat>.<attack>"` from `streamCoord` for an extra stream (§9.1). For every attack the lowering also records the v8 `coord` (reference) or `streamCoord` (extra stream) that the parity dumps compare (§14.2). `stream.audio` (kit, pitch, gain, pan, mute, solo) and `sound` (kit, mix) go into the Übernome product's `PROD` data; title and `metadata.notes` are kept. Under P1–P3 turned down, the conversion is revision 2's: timeline and streams copied with every clock `reference`.
4. Applies D1's rule for absolute tempo. Under option (a) the first tempo becomes `R`, so later absolute and relative events become ratios to it, and the étude plays as written when Cubase runs at `R` expressed in quarter notes per minute (for example 55z's ♪ = 400 is 200 quarter notes per minute). Under option (b) the tempo map stays absolute against host seconds.

Round trip: `uber-pattern` → `uber-pattern` is byte-stable: the writer always emits the validated, normalised form, as `canonical` in `known-good-2026-12-15:public/js/lib/exercise.js` serialises the validator's output. v8 export is not planned; nothing needs it.

## 10. Presets

Reuben's preset requirements, and where this plan meets each:

| Requirement | Where | How |
|---|---|---|
| The Übernome Example Études as a bundled library, searchable and categorised as the brief describes (the Übernome VST3 has "searchable, categorised Example Études") | §10.1 | A committed copy of the 70 études and their index, shipped in the bundle, with the in-plugin browser porting Übernome's search and grouping. Generated `.vstpreset` folders bridge the time before the editor. |
| Factory presets, user presets and VST3 `.vstpreset` files for each product, as Übersub does | §10.2, §10.3 | All four products: sources, generated and committed `.vstpreset` files written through the SDK's `PresetFile`, a drift check, installation from the main checkout; user presets through the host. |
| The 16-slot performance bank with MIDI-note recall, Start Over or Continue, for Übergate and Übertap | §10.4 | Slots as state chunks, compiled ahead, recalled by assignable notes on one channel, a recall mode per slot. Built in M6 (Übergate) and reused in M8 (Übertap). |
| Sharing a rhythm across products ("A rhythm authored once should be reusable across those applications", brief) | §10.5 | The pattern holds the rhythm only, so every product reads every pattern; the transfer mechanism is D16. |
| Open preset behaviour listed as open decisions | §10.6 | D10, D15, D16, D17, D18 and D20. |

### 10.1 The Example Études

At the tag, `known-good-2026-12-15:public/presets/` holds `index.json` (format `ubernome-examples` version 2) and 70 études, all schema v8, in 2 collections ("Showcase" and "Rhythms You Should Know") and 18 categories, with tiers Simple 22, Advanced 35 and Bonkers 13. Each index entry has `attribution`, `categories`, `id`, `sourceType`, `summary`, `tags`, `tier` and `title`. Search matches every term against title, summary, tags and attribution (`exampleMatches`); browsing groups by collection, category and tier (`groupExamples`).

Plan:
- **Bundled library.** `tools/reference/export.sh` copies the index and the 70 études once, unmodified, from the frozen reference into `resource/etudes/`, which is committed. The default build copies them from there into each product bundle that can use them (`Contents/Resources/Etudes/`), so a clean clone builds without Node, the reference or the sibling Übernome repository. The byte-for-byte check of `resource/etudes/` against `reference/` runs under the `reference-drift` ctest label, which is skipped when `reference/` is absent (§14.2). The études are read on the main thread when the browser opens and go through the v8 importer (§9.4), so the committed files stay byte-identical to Übernome's and the web and plug-in versions can be compared on the same files (brief: "Example Études should provide a familiar way to compare web and plugin playback").
- **Open as a copy.** Opening an étude gives an unsaved pattern, as in Übernome (`known-good-2026-12-15:AGENTS.md`, Examples), so a user preset is always a separate file.
- **Searchable and categorised: the in-plugin browser.** The browser ports `parseExampleIndex`, `exampleMatches`, `groupExamples` and `filterChoices` (§4.1), so search over title, summary, tags and attribution and grouping by collection, category and tier behave as in Übernome. `notes_format` splits each étude's notes into What it is / Listen for / Try / Source / Attribution for its detail view. Tiers stay a property of the étude, independent of the UI's Simple / Advanced / Bonkers modes (Übernome keeps the two apart, its AGENTS.md "Example difficulty levels are a separate concept"). The UI spike builds a searchable étude list in both arms (§12); the Übernome VST3's editor in M10 ships the full browser, which is what meets the brief.
- **Before the custom editor** (M4 to M10), études are reachable as generated `.vstpreset` files, one per étude, in folders by collection and category, so Cubase's own preset browser lists them. That Cubase can also search the summaries, tags and attribution of these files is not verified, so the folders alone are a bridge, not the brief's searchable library. How the études are finally delivered (the in-plugin browser, the `.vstpreset` folders, or both), and which études each of Übergate, Übertap and the sequencer offers (some études are clicks-only ideas, training fades for example), is **D15 (Reuben's call)**. The plan builds the browser for the Übernome VST3 in M10 because it is the only option shown to meet the brief's search; if Reuben picks the folders alone, M10 drops it.
- **New études.** The spec's Simple, Advanced and Bonkers polytempo studies (spec §9) are authored in `uber-pattern` once D1 and D2 are decided, with hand-derived timing checks from spec §10. If P1 is approved, nested and cross-bar études can be authored in the same way; which ones is Reuben's choice when the editor exists.

### 10.2 Factory presets per product

Every product has factory presets, built as Übersub builds its own (`docs/PLAN.md` §7, "As built in M3"):

| Part | Übersub (read) | Über Engine, each of the four products |
|---|---|---|
| Sources | `presets/source/<Preset Name>.txt`, one `Parameter Name = value` line per setting | `presets/<product>/source/<Preset Name>.txt` with the same parameter lines, plus the preset's pattern as `uber-pattern` JSON beside it, or the id of a bundled étude |
| Generated files | `presets/factory/<Preset Name>.vstpreset`, committed, component state only (no controller chunk), written through the SDK's `PresetFile` (`public.sdk/source/vst/vstpresetfile.h`) | The same, in `presets/<product>/factory/`; the component state is the chunk container of §9.3, and for Übergate and Übertap it may hold a whole bank (§10.4) |
| Tool and drift check | `preset_tool write` and `check`; ctest `preset-drift` | One `preset_tool` serving every product, one drift test per product |
| Tests | Each committed file read with `PresetFile` as a host reads it, decoded against hand-written values, class ID checked against `ids.h` | The same per product |
| Install | `~/Library/Audio/Presets/Reuben Durham/Übersub/`, the display name with its umlaut, only from the main checkout (`SMTG_CREATE_PLUGIN_LINK`) | `~/Library/Audio/Presets/Reuben Durham/<display name>/` (Übernome, Übergate, Übertap, and the sequencer's name once it has one), with the umlaut, only from the main checkout |

What the factory presets contain for each product, including whether Übergate and Übertap ship factory banks, is **D18 (Reuben's call)**, as Übersub's six presets were.

### 10.3 User presets

Every product's user presets are host `.vstpreset` files of the component state (§9.3), saved and loaded through Cubase. No controller chunk is written, so loading a preset never changes the view (Übersub's rule). For Übergate and Übertap the component state includes the slot bank, so a user preset recalls a whole bank. A pattern can also be exported and imported as an `uber-pattern` `.json` file through a VSTGUI file selector, which is the first candidate for cross-product sharing (§10.5). What happens when a preset is loaded while the transport runs is **D20 (Reuben's call)** (§10.6).

### 10.4 Performance slots (Übergate, Übertap)

From the brief: a working bank of 16 slots, each holding a loaded preset ready for MIDI-note recall, with a recall mode per slot, Start Over or Continue, and recall and Manual Trigger notes on the same MIDI channel (Übertap adds Clear Delay Buffer). "The working count can grow after use."

- **Storage.** Each slot is a `SLOT` chunk in the component state (pattern plus product JSON plus its recall mode), so a project and a user preset recall the bank.
- **Filling a slot.** From a factory or user `.vstpreset` chosen in the plug-in (read with the SDK's `PresetFile`, keeping its `PATN` and `PROD` chunks), from an étude, or from the pattern currently playing. A preset of another product is refused unless D16 allows it. A preset that itself holds a bank (`SLOT` chunks, §10.2, §10.3) fills the slot from its `PATN` and `PROD` chunks; its `SLOT` chunks are ignored, and the plug-in shows a note that the bank in that preset was not loaded. Loading a whole bank stays a preset load through the host. Whether a slot embeds the preset or refers to it is still D17.
- **Recall.** Slot plans are compiled when the slot is filled (§8). A recall note-on switches the active plan at its sample offset and resets the query cursor there (§6.6).
  - **Continue** keeps `hAnchor`, so every stream is where it would have been against the DAW timeline (a lookup).
  - **Start Over** sets `hAnchor` to the recall position, so the pattern starts from step one there. Recalling the same slot twice in a row starts it over twice; §14.5 tests it.
- **Assignable notes and channel** are parameters (permanent IDs): one recall note per slot, the Manual Trigger note, Übertap's Clear note, and one shared channel. MIDI learn through `IMidiLearn` (`ivstmidilearn.h`) comes later.
- **Open, Reuben's call (D17):** whether recall waits for a beat or bar (quantised) or happens at the note's sample; for Start Over, whether the anchor is the note's sample or that quantised point; whether the bank grows past 16 and how; whether a slot embeds a copy of a preset or refers to a preset file; what Übertap does with tails across a recall (its Cut / Spillover / Spill Under modes, §13.4).
- **Simultaneous commands** (recall, Manual Trigger and Clear at the same sample offset) are **D10 (Reuben's call)**.

### 10.5 Sharing a rhythm across products

The pattern carries the rhythm only; each product's interpretation lives in its `PROD` chunk (§9.3). Any product can therefore read any pattern, and under P1 and P3 every product sees the same model, nested and cross-bar rhythms included. Under P2, overlays keyed by attack id can travel with the rhythm and still find their attacks after edits. How a user moves a rhythm between products is **D16 (Reuben's call)**:

| Option | For | Against |
|---|---|---|
| Export and import an `uber-pattern` file | Cross-platform through VSTGUI's `CNewFileSelector` (`vstgui4/vstgui/lib/cfileselector.h`); no new rules | A file step per transfer |
| Copy and paste through the clipboard | Fast in a session | VSTGUI's `CFrame` has clipboard calls (`vstgui4/vstgui/lib/cframe.h`); that they carry pattern text in Cubase is to be verified in the spike |
| A shared user library folder | One library for every product | Needs a per-user folder outside the preset folders; the house rule "paths come from the SDK" would need an exception |
| Read another product's `.vstpreset` | No new file type | Each product's presets carry its own class ID, so the host won't offer them; the import would parse the container directly |

Also part of D16: whether product overlays (gate lengths, MIDI notes, tap pans) travel with the shared rhythm, or only the rhythm does.

### 10.6 Open preset behaviour

Every open point about presets is in §19, and none is settled here:

| # | Open point |
|---|---|
| D10 | Simultaneous recall, Manual Trigger and Clear commands |
| D15 | How the études are delivered (in-plugin browser, `.vstpreset` folders, or both); which études each product offers |
| D16 | How a rhythm moves between products; whether overlays travel with it |
| D17 | Recall quantisation, Start Over's anchor, bank growth, embed or refer, Übertap tails across a recall |
| D18 | Factory preset content per product, including factory banks |
| D20 | A preset or a bank loaded while the transport runs: applied at the next conductor bar line like a live edit (§2.2), at once with a flush, or only when stopped |

## 11. Notation port

### 11.1 Pipeline

Übernome's pipeline (`known-good-2026-12-15:docs/DESIGN-notation.md` §1) is model → layout → SVG → view, all pure before the DOM. The port keeps the first two stages and replaces the third:

| Stage | Übernome | Über Engine |
|---|---|---|
| Model | `notation.js`: exact staves, measures, spelled cells, tuplets, rests, ties, marks | `engine/notation/model`, exact fractions; input is each stream's meter track and rhythm tree under P1 |
| Layout | `notation-layout.js`: shared axis (§5.2), bands, floats from here | `engine/notation/layout` |
| Glyphs | `smufl.js`: code points and Bravura metrics | `engine/notation/smufl` |
| Output | `notation-svg.js`: SVG node tree | `engine/notation/draw_list`: glyph runs, lines, beams as polygons, text |
| Highlight | `notation-highlight.js` | `engine/notation/highlight`, fed by live state (§8) |
| View | `js/notation-view.js` (DOM, rebuild rules) | `ui/` renderer drawing the draw list (VSTGUI `CDrawContext`, or SVG if D5 picks the web view) |

**Model input under P1.** Übernome spells per cell: a tuplet is "N notes of value v under one tuplet N:M covering the cell" (`known-good-2026-12-15:docs/DESIGN-notation.md` §4.2 rule 3), and a cell cannot cross a bar line, so its notation can't express a nested or cross-bar tuplet. Under P1 the model reads measures from the meter track and notes from the rhythm tree, so the two are joined at layout time rather than by containment. Übernome's bar model is built from cells: `barModel` builds a bar's rest units and beam units from its cells, and `cellModel` spells each with `spellCell` (`known-good-2026-12-15:public/js/lib/notation.js`: `spellCell` line 94, `cellModel` line 122, `barModel` line 138), so it assumes every cell starts and ends on the meter's beats. A v8 poly cycle is drawn by `polyModel` instead (line 272: one cell over the whole span, `meter` and `den` null, which gives the "N in ‹span›" label), with a `cycle` bar end (line 636). So the ported code is used only where its assumptions hold:

- A **metered bar** of the meter track goes through the ported `barModel` when its nodes are exactly its beats: every node starts at one beat start and ends at the next beat start of that bar (so it is a v8 cell of that beat's pulses), and every node's children are equal-weight leaves. Each node is then spelled by `spellCell`'s six rules unchanged.
- An **unmetered bar** goes through the ported `polyModel` when it holds a single node whose children are equal-weight leaves. This is how every lowered poly stream is drawn, so the three notation goldens with poly streams (`golden-notation-phase-lab.json`, `golden-notation-prime-tower.json`, `golden-notation-shrapnel.json`) still apply.
- **Every other bar** is drawn unspelled under rule 6 (noteheads at their exact positions under a dashed bracket and a note, as Übernome already draws any cell it cannot spell): bars with weighted children, nested nodes, a node that starts off a beat or spans several beats, a node that crosses a bar line (both bars), and an unmetered bar with more than one node. Nothing is passed to the ported bar model that it was not written for, so nothing is drawn wrongly in the meantime.

Every lowered v8 document meets the first two conditions, so the notation goldens and dumps apply unchanged (§11.2). The unspelled cases become new code one by one (§11.2 step 5): weighted children (written values from the weights, under the node's bracket), off-beat and multi-beat nodes inside a bar (their own rest and beam units), nested nodes (one bracket per node level, each with its own N:M, from `tuplet` or the ratio rule), and nodes that cross a bar line (notes split at the bar line with ties, one bracket running across it). Under P1 turned down, the model ports `notation.js` as it is.

Rules kept from DESIGN-notation: the view never touches the engine's audio path; rebuilds are deferred and coalesced on the main thread; the limits `NOTATION_MAX` (32), `NOTATION_MAX_EVENTS` (8192) and `NOTATION_LIVE_EVENTS` (2048) apply; Bravura is vendored unmodified with its licence and SHA-256.

**Font file.** VSTGUI on macOS registers only `ttf`, `ttc` and `otf` files from the bundle's `Contents/Resources/Fonts` (`vstgui4/vstgui/lib/platform/mac/cfontmac.mm` line 45, `RegisterBundleFonts`; Übersub `docs/DESIGN-ui.md` §9: "VSTGUI registers only `.ttf`, `.otf` and `.ttc` from that folder"). Übernome vendors only `Bravura.woff2` (`known-good-2026-12-15:public/fonts/bravura/README.md`), and converting it would break the "vendored unmodified" rule. So the plug-ins vendor the OTF from the same release, `steinbergmedia/bravura` `bravura-1.482` (the source URL in Übernome's README), unmodified, with `OFL.txt` and a README giving its SHA-256. The release lists more assets than Übernome uses, but their names could not be read in this session, so M5 confirms that an OTF is among them before vendoring; if it is not, M5 stops and asks Reuben. `smufl` ports Übernome's metric table unchanged (`BRAVURA_VERSION`), and the spike's snapshots check that glyphs drawn from the OTF line up with it. That glyphs above U+FFFF (Bravura's note symbols, for example U+1D161) draw through VSTGUI remains the spike's first check.

### 11.2 Port order and tests

1. `smufl` and the draw-list types.
2. The model at the reference axis, tested against the Übernome notation goldens (`known-good-2026-12-15:test/fixtures/golden-notation-*.json`, 9 hand-derived fixtures whose exercises are schema 4, loaded through their migrated v8 inputs as §14.3) and against differential dumps of `notationScore` for every étude.
3. The layout, tested against dumps of `layoutScore` (positions within a float tolerance) and the property tests of DESIGN-notation §12.3 (monotonic x, equal x for equal positions across staves).
4. The renderer, checked by offscreen snapshots (§14.7).
5. Under P1: weighted nodes, off-beat and multi-beat nodes inside a bar, nested nodes and cross-bar nodes, in that order, each with hand-derived notation fixtures written for it (new goldens, never generated), and each falling back to the unspelled drawing until it passes. This step is after M5's port and spike; it is sized with the editor work (M10) because the editor is what first produces such nodes beyond hand-written test patterns.

### 11.3 Polytempo staves

Übernome lays every stave on one shared axis in reference whole notes (DESIGN-notation §5.2): "spacing is proportional to musical length, never to seconds". Streams with `reference` and constant-ratio `linked` clocks still fit that axis (their positions map exactly to reference positions); a linked clock with its own ramps (P5) does not, and is treated like an `own` clock here. `own`-clock streams do not: their bar lines don't line up with the reference's. How they are spaced is **D6 (Reuben's call)**:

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
- **First audition** (brief): straight kick and snare against a tuplet hi-hat stream, driving a drum instrument on another track. A stream is one monophonic line (§21.3 A44), so the audition uses three of the four streams, and a drum part with more simultaneous voices than D3 allows is out of version 1.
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
- **Stereo placement** (per-tap pan, lane pan, global width) and what carries across a transition is **D13 (Reuben's call)**; the prototype exposes all three together: a pan per tap (keyed by attack id in the product data, or by `streamCoord` under P2 turned down, §9.3), a pan per lane and a global width, plus a switch for whether pan in Spill Under follows the old or the new pattern.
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
- **Through the lowering (P1–P3).** Every étude goes v8 → importer → lowering → native model → compiler, and its events are compared on Übernome's fields, with `coord` and `streamCoord` taken from what the lowering recorded (§9.4). So the parity tests check the new model and the lowering together, not a second copy of Übernome's compiler. A property test also writes each lowered étude as `uber-pattern`, reads it back through the native validator, and checks that it compiles to the same events. A further check asserts that the derived attack ids (§9.1) of every lowered étude and every migrated golden input are unique within each stream, so a multi-section document can never produce the same id twice.
- **Refusal corpus.** Hand-written invalid documents in `tests/reference/refusals/*.json`. Each is a named v8 étude (or a minimal v8 document) with one stated mutation, recorded in the file beside the document: at least one case per `ctx.add` site reached from `validateExercise` (`known-good-2026-12-15:public/js/lib/exercise.js`; 169 lines of the file contain `ctx.add`, not all inside the validator), one per `checkPlayable` outcome (`TOO_COMPLEX` and the generic "This exercise cannot be played."), and `TOO_COMPLEX` cases that overflow inside `add`, `mul` and `cmp` (§5). The documents are written by hand; only the expected path and message come from the reference dump. `dump.mjs` also lists every `ctx.add` site that no corpus file reaches, and that list is part of the M2 report.
- **Excluded from refusal parity:** refusals of `schemaVersion` (path `/schemaVersion`), which differ from the reference on purpose (§9.4). Every other refusal matches path and message.

### 14.3 Hand-derived golden fixtures

- **Ported.** Übernome's compiler goldens (56 files `known-good-2026-12-15:test/fixtures/golden-*.json` other than the 9 notation ones, each with a written `derivation`) and its 9 notation goldens are copied into `tests/fixtures/` with their provenance and run against the C++ engine.
- **Their inputs are migrated once by the reference.** Only 4 of the 65 fixtures embed a v8 exercise; the others are v1 (11), v2 (9), v3 (6), v4 (26, including all 9 notation fixtures), v5 (8) and v7 (1) (§20). Übernome's own tests migrate them before compiling (`known-good-2026-12-15:test/golden.test.js`, `v4Of`: `migrate`, except `golden-two-sections.json`, which `migrate` refuses and which goes through the explicit chain `v1ToV2` … `v7ToV8`). `dump.mjs` applies exactly that path, validates the result with `validateExercise` and writes it with `canonical` to `tests/fixtures/<name>.v8.json`. For a `cases` fixture it writes one migrated document per case that has its own `loops`, spliced into the exercise as Übernome's `v4Cases` does (`known-good-2026-12-15:test/golden.test.js` from line 571), as `tests/fixtures/<name>.case<i>.v8.json`. Before writing, it re-runs Übernome's own check for each fixture's kind, so a migration that changed timing or drawing is caught at the source:
  - The 56 compiler fixtures come in four shapes: 42 with `events` only, 6 with `events` and `route`, 6 with `events`, `route` and `end`, and 2 with a `cases` list (`golden-v4-offset.json` and `golden-v4-tail-delta.json`, whose third case also has `loops`). For each route (the fixture's, or each case's), merged over `defaultRoute(doc)` as `v4Cases` does, the reference compiles the migrated input and must equal the hand-written `events` and, where given, `end`. The routes include `{"countInBars":1}` (`golden-v3-count-in-7-8.json`) and `{"startBar":2}` (`golden-v3-loop-inside-start.json`), so the C++ compiler must port `planRoute`'s full route and the count-in events (§4.1, §6.2).
  - The 9 notation fixtures have `expected`, `labels`, `period` and `periodText` instead of events, and are compared as `known-good-2026-12-15:test/notation.test.js` compares them (from line 579).

  The expected values and the `derivation` stay the hand-written originals, copied unchanged. The C++ harness runs the same checks in the same shapes: every route and every case for the compiler fixtures, and the notation fields for the notation fixtures.
- **Why this keeps the golden rule.** The migrated input comes from the frozen reference, not from the code under test, and the expected values are still the hand-derived ones. The C++ importer then reads the `.v8.json` input like any other v8 document. The `reference-drift` label checks these files too.
- **New, written by hand, never generated:** the host-quarter driver (the same fixtures re-derived in host quarters at stated host tempos); polytempo from spec §10 (A at ♩ = 100 and B at ♩ = 150 in 4/4: quarter intervals 600 ms and 400 ms, bars 2400 ms and 1600 ms, first joint downbeat at 4800 ms after 2 and 3 bars; B receiving `4:5` becomes 187.5 while A stays at 100; 4/4 at 100, 5/4 at 125 and 5/5 at reference ♩ = 100 all 2.4 s per bar with a fifth-note interval of 0.48 s); and the brief's relative chain 100 → 2:3 (150) → 4:5 (125) → 5:4 (100). Under P1 and P4, also: a nested tuplet (a 5 inside the second note of a quarter-note triplet), a weighted node (quarter plus eighth under one triplet), a triplet of half notes across a 4/4 bar line, and a tempo change in the middle of a bar, each with its positions and times derived by hand in the fixture's `derivation`.

### 14.4 Offline host-condition tests

`host/` and every product run under a fake host that feeds `HostBlock` sequences:

- Block sizes 1, 2, 7, 64, 333, 512, 1024 and 4096; sample rates 44.1, 48, 88.2, 96, 176.4 and 192 kHz.
- Events exactly on block boundaries and within δ of them, with the host's `h0` perturbed by less than δ; events spaced exactly at the 20 ms guard and just under it.
- Host tempo steps between blocks and stepped ramps; the result compared with a block-size-1 render. A Cubase-style tempo-track ramp from 60 to 180 BPM over 8 bars at block sizes 64, 512 and 4096 produces zero flushes.
- The query called with a deliberately small output buffer produces the same events as with a full one (the resumable cursor, §6.6).
- Cycle wraps at a block edge and inside a block; seeks forwards and backwards; stop and start; pre-roll from negative positions; missing `kProjectTimeMusicValid` and missing `kTempoValid`.
- A cycle end that falls exactly on a block edge during a host tempo ramp, at block sizes 512 and 4096: exactly one flush per wrap and no doubled event at the cycle start (§7.3, wrap margin). A real inside-block wrap less than μ before the block end: no split, and the cycle-start events arrive at offset 0 of the next block, at most μ late. A split followed by its expected continuation: one flush, not two.
- Outside the cycle range (§7.3, `inCycle`): playback that starts after the right locator with cycle on, a seek past the right locator while playing, and an empty cycle (`cycleStartMusic = cycleEndMusic`) and an inverted one. In each, no split, no flush and the same events as the same blocks with cycle off.
- A forward music jump with continuous samples: no flush, skipped events not played. A backward music jump with continuous samples: one flush, then the events from the new position (§7.3).
- An event whose sample index falls below `s0` because the host's `h0` moved by less than δ, and one that falls below `s0` because of tempo-ramp drift (less than μ): each emitted once, at offset 0 (§6.6 membership). On the 60 → 180 BPM ramp, no event is lost and none is more than μ late.
- Assertions: identical sample indices across block sizes at constant tempo; at most one sample of difference under tempo changes; no event lost or doubled across a block edge or a split; a flush counter equal to the number of stops, seeks and wraps fed in, and no more; every product's flush rule (no stuck MIDI notes, gate closes through its release, no clicks above a derived bound).
- Long runs: hours of simulated playback at a forever loop with every fraction bounded (§5).

### 14.5 Product DSP tests

Click voice shapes against hand-derived values; gate edge timing and joins; tap positions in samples; MIDI on/off pairing invariants; slot recall in Start Over and Continue, including Start Over recalled twice in a row on the same slot (the second recall plays from step one again, because a recall resets the cursor, §6.6) and a recall that changes `hAnchor` mid-block; the guard across a recall (no event closer than `guardSamples` to the last one before it); a slot filled from a preset that holds a bank (the slot gets that preset's `PATN` and `PROD`, its `SLOT` chunks are ignored, the note is shown, and the bank in play is unchanged, §10.4); state round trips with unknown and missing chunks; preset drift checks; all through the house test runner.

### 14.6 Engine unit tests

Fraction arithmetic and overflow, the JSON parser (valid, invalid, limits), the native validator's refusals (including a `tuplet` whose `n` is not the sum of its children's weights and one whose `m` is 0 or above `DIVISIONS_MAX`, and duplicate attack ids in one stream), ratio and modulation parsing (expectations taken from the Übernome tests by reading them, `known-good-2026-12-15:test/tempo-ratio.test.js` and `test/modulation-text.test.js`), meters, tempo maps, and the layer check (each header compiles with only the headers §4.2 allows).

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
    core/include/uber/…        limits, fraction, note_values, tempo_ratio, meter, musical_time, rhythm,
    core/src/…                 tempo_map, stream_cycle, stream_clock, pattern, tempo_resolve, compiler, query
    io/                        json, pattern_v1 (reader, writer, validator), v8_limits, v8_validate, import_v8 (lowering),
                               etude_index, notes_format
    notation/                  smufl, model, layout, draw_list, highlight, format
  host/                        HostBlock, BlockTime adapter, discontinuities, plan exchange
  shell/                       state container, stream_io, params helpers, live state, preset tool library
  ui/                          shared VSTGUI views (notation, lanes, étude browser)
  products/
    ubernome/  sequencer/  ubergate/  ubertap/
      ids.h params.* limits.h processor.* controller.* factory.cpp version.h dsp/ editor/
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
- **The model is the engine's own.** Under P1–P3 only `engine/io/import_v8` and the `v8_*` files know v8's shape; everything else works on the model of §9.1.
- **No ticket tracking** of any kind for this project.
- **Never guess identifiers.** No commit hash, tag, file name, count or quoted fact is written before it has been read from a real result.

## 17. Milestones

Each milestone ends with a report and waits for Reuben's go-ahead. Sizes are relative (S, M, L, XL). "Needs" lists the decisions that must be made before the milestone starts.

| # | Milestone | Depends on | Needs | Done when |
|---|---|---|---|---|
| M0 | Repository and probe: `git init`, CMake skeleton from Übersub's `CMakeLists.txt`, SDK submodule, test runner, `AGENTS.md`, `README.md`, `reference/` export, an empty instrument and an empty effect, a host-probe plug-in that records `ProcessContext` per block through DataExchange to the controller, which writes a log on the main thread (S–M) | Plan approval | – | Both empty plug-ins build universal, pass the validator and load in Cubase. Reuben has run the probe checklist: instrument MIDI output routed to another track, note-offs on stop and seek, cycle wraps (block edge or inside), playing past the right locator with cycle on (started there and after a seek), pre-roll values, tempo-track ramps, offline export, a side-chain or insert route for the effects. Findings in `docs/HOST-NOTES.md`. |
| M1 | Engine foundations: `limits`, `fraction` (with the step-by-step overflow checks of §5), `tempo_ratio`, `note_values` (maths), `meter`, the JSON parser (M) | M0 | – | Unit tests pass, each shown able to fail once; the §5 overflow cases accept and refuse on the same intermediate as the reference; ratio and modulation parsing match reference dumps for every ratio and modulation string in the études and in `test/tempo-ratio.test.js` and `test/modulation-text.test.js` of the export. |
| M2 | Model and compiler at the seconds driver: the model of §9.1 (meter tracks, rhythm trees, attack ids, one stream shape, under P1–P3), the v8 importer (ported v8 validator, then the lowering), the native validator, `musical_time`, tempo map, stream cycles, compiler with `planRoute`'s full route and count-in, resumable block query with the guard (L) | M1 | P1, P2, P3, P4 and P6 approved or turned down (each changes what M2 builds, §2.3) | The 65 migrated golden inputs (`tests/fixtures/*.v8.json`, plus one per `cases` entry with its own `loops`) exist and the reference reproduces each fixture's hand-written values from them; the C++ harness runs every `route` and every `cases` entry of the 56 compiler goldens and passes; reference dumps match for all 70 études, through the lowering, with zero guard drops; every lowered étude round-trips through `uber-pattern` and the native validator to the same events, and its derived attack ids are unique within each stream; a refusal dump exists for every refusal-corpus file and matches path and message (`/schemaVersion` excluded); the report lists the `ctx.add` sites no corpus file reaches; the fraction overflow cases of §5 refuse as the reference does; under P1 and P4 the hand-written nested, weighted, cross-bar and mid-bar-tempo fixtures pass (§14.3); no allocation in the query. |
| M3 | Host adapter and stream clocks: host-quarter driver, sample-domain seek detection with the wrap margin and continuation rule (§7.3), `reference` / `linked` / `own` clocks (as the clock tree if P5 is approved, else the three kinds), both D2 placements, both loop behaviours for `own` and linked streams (preserve phase, the spec §5 default, and reset all), two map-end behaviours for own clocks (runs once with the last tempo held, and repeats with a period, §6.3) and, under P5, two pass rules for a linked clock with its own events (runs once along `X`, and restarts with the conductor's passes, §6.3), all behind an internal switch, not a format field, clock parents `host` or `main` only (§6.3), the four-slot plan exchange with the collection timer (§8), offline host-condition matrix (M) | M2 | P5 approved or turned down | §14.4 passes, including zero flushes through the tempo-track ramp, the wrap-on-a-block-edge-during-a-ramp case, both music-jump cases and the outside-the-cycle cases; the long-run exactness test passes for the main clock, for an own clock under both map-end behaviours, and, under P5, for a linked clock with at least one ratio event and one ramp under both pass rules (§21.2 P6); spec §10 polytempo fixtures pass on the engine representation; TSan stress test clean, including a newer plan replacing a staged one, a publish while `retired` is full, and two publishes inside one bar followed by no publish, with the second plan active within one bar plus 50 ms; zero allocations. |
| M4 | Übernome VST3 minimal: click voices, buses, limiter, parameters, state container, études as dev `.vstpreset` files (M) | M3 | D1 | Brief checkpoint 1 in Cubase (§13.1 acceptance); offline export null test; Reuben signs off. |
| M5 | Notation port and UI spike: Bravura OTF vendored (§11.1), model, layout, draw list, highlight; option (a) polytempo axis prototype; both spike arms if Reuben agrees to the web-view arm (L) | M2 (model), M4 (live highlight) | Agreement to the web-view throwaway | The OTF is confirmed as a 1.482 release asset and its checksum test passes (or M5 has stopped and asked Reuben); notation goldens and dumps pass; screenshots of both arms and of the option (a) axis are ready for Reuben to decide D5 and D6 before M10. |
| M6 | Übergate prototype with the slot bank (M) | M3 | D7 can stay open | All four D8 lane modes, all three D9 Manual Trigger modes, the D10 switch and the D17 recall switches auditionable in Cubase; slot recall Start Over and Continue work; host-condition tests pass; Reuben decides D8 and D9, and D10 and D17 for the gate. |
| M7 | Sequencer prototype (S–M) | M3, M0 probe result | – | Kick, snare and tuplet hi-hat drive a drum instrument; no stuck notes on stop, seek and loop; both same-pitch modes auditionable; Reuben decides D14 (or asks for the omitted per-attack mapping first, §13.2). |
| M8 | Übertap prototype, Spill Under first (L) | M3, M6 (slots) | – | Spill Under test from the brief auditioned; Manual Trigger with all three D11 quantisations and Clear work; both D12 tap models, the D13 pan controls and the three D19 tail modes auditionable; Reuben decides D11, D12, D13 and D19, and the Übertap part of D17 (tails across a recall). |
| M9 | Polytempo in the format: `linked` and `own` clocks in `uber-pattern` (as clock-tree entries if P5 is approved), the spec's polytempo études with hand-derived checks (M) | M3, M4 | D1, D2, D3 | Polytempo études play in Cubase as their derivations say. |
| M10 | Product editors on the chosen UI, the edit model (Übernome's timeline, streams and exercise edit operations as references, rewritten against the model of §9.1), the in-plugin étude browser (§10.1), undo; under P1, the notation of weighted, nested and cross-bar nodes (§11.2 step 5) (XL) | M5 and the prototypes it serves | D5, D6, D15, D16, D21 | Per-product editor chunks, each with its own design document and acceptance. |
| M11 | Hardening and release preparation: factory presets, help, Cubase acceptance for each product; Windows later (M) | M10 | D7, D18, D20 | Reuben signs each product off. |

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
| Behaviour difference: the run-time guard is broader than Übernome's (§2.2 "Click guard", §6.6) | At a high host tempo the sequencer and the gate lose events, reference events included, that Übernome would have played | The drop count is in every product's live state (§6.7); parity runs assert zero drops at each étude's own tempo; Reuben hears it in the M6 and M7 auditions |
| P1–P3 make the compiler and the notation model new code over a ported core, rather than a straight port | More code without a line-by-line reference; a lowering bug looks like a compiler bug | Every étude and every golden runs through the lowering against the reference (§14.2, §14.3); the round-trip property test; the v8 validator is still a straight port; nested and cross-bar notation falls back to Übernome's unspelled drawing until each case has hand-written fixtures (§11.1) |
| Two validators under P1–P3 (the ported v8 one and the native one) | Rules drift apart | Both call the same core modules for meters, tempo, the 20 ms rule and exactness; the round-trip test runs every lowered étude through the native validator |
| A generalised model admits patterns no one has tested (deep nesting, long cross-bar nodes, many clocks) | Exactness overflow or unreadable notation | Engine invariants stay strict (§5, `MAX_CLICKS`, the exactness budget per clock segment); product limits (P6) start at Übernome's values and grow only with tests |

## 19. Open decisions

Every row is **Reuben's call**. None is settled by this plan. "Needed by" is the first milestone that cannot finish without it. The six foundation proposals (P1–P6) are Reuben's call as well; §2.3 lists them with what each departs from and what happens if it is turned down, and §21 gives the reasoning.

| # | Decision | Options and trade-offs | Needed by |
|---|---|---|---|
| D1 | What an absolute BPM inside a pattern means when the host clock is king | (a) A ratio against a reference host tempo `R` (for an étude, its first tempo): follows the host when it moves; an étude plays as written when Cubase runs at `R`. FEASIBILITY recommends it. (b) Locked to host seconds: keeps 137 BPM whatever the host does, but a musical anchor such as "bar 33" needs the host tempo map, which VST3 doesn't expose. (c) Both, chosen per stream: most flexible, most to explain. | M4 |
| D2 | Where stream tempo events live | Host positions: simple to explain against the DAW, but a stream's bar lines drift away from its events. Clock-local positions (the clock's own continuous axis, on which its streams lay their cycles, §6.3): natural for the stream's own music and Übernome's map shape, but harder to line up with a cue. Both: most power, two placements to show and store. Includes how a pattern loop treats `own` and linked streams (preserve phase or reset), the unit of such a stream's offset (its own bars and beats, host quarters, or seconds; spec §4.2 warns against reinterpreting it), the refusal rule for ramps ending at host positions, and what an own clock's map does after its last event: runs once and holds its last tempo (no compounding, like Übernome's "repeats never compound", but nothing restores the tempo either), repeats with a stated period (a cycle of tempo changes, which may compound if its ratios don't return to the start), or stops the streams on it (overlaps D21's stop rule). Under P5, the same questions for a linked clock with ratio events or ramps of its own (§6.3): whether its list runs once along the conductor's never-restarting position `X`, restarts with the conductor's passes (loop repeats never compound, as for `main`), repeats with a period, or stops its streams, and where its events may be placed. Also the live-edit apply point for streams on other clocks: the whole plan at the conductor's next bar line (version 1, which may fall mid-bar for those streams, §21.3 A28), or each stream at its own next bar line. | M9 (M3 builds both placements, both loop behaviours, the first two own-clock map-end behaviours, and the runs-once and restarts-with-passes behaviours for linked clocks) |
| D3 | More than 4 streams | Keep 4 (Übernome's `MAX_STREAMS`, the spec's "four-stream architecture"): proven UI and notation density. Raise it: cheap for the engine; costs notation height, mixer space and parameter count. Because a stream is one monophonic line (§21.3 A44), the stream count also bounds the sequencer's drum voices and Übergate's lanes, the conductor included: four streams are at most four simultaneous voices or lanes. | M9 |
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
| D15 | How the études are delivered and which apply to which product | In-plugin browser (ports Übernome's search over title, summary, tags and attribution, and its grouping; meets the brief's "searchable, categorised"), Cubase `.vstpreset` folders (no editor needed; whether Cubase can search their summaries and tags is unverified, so alone they may not meet the brief), or both; all 70 in every product or a chosen subset per product. | M10 |
| D16 | Sharing a rhythm across products | File export and import, clipboard, shared library folder, or reading another product's preset (§10.5); whether product overlays travel with the rhythm. | M10 |
| D17 | Slot recall details | Recall at the note's sample or quantised to a beat or bar; Start Over's anchor; growth past 16 slots; slots embed a copy or refer to a preset; Übertap tails across a recall. | M6 (gate parts), M8 (Übertap tails) |
| D18 | Factory preset content per product | Reuben chooses, as for Übersub. | M11 |
| D19 | Übertap tails on host stop, seek and loop | Keep ringing, fade, or clear. | M8 |
| D20 | A preset or a slot bank loaded while the transport runs (§10.3, §10.6) | At the next conductor bar line, like a live edit (§2.2): no jump mid-bar, but the load is heard up to a bar late. At once, with a product flush: immediate, but a mid-bar jump and a flush (note-offs, gate release). Only while stopped: simplest, but a preset change during a cue does nothing until stop. Until Reuben decides, the prototypes (M4–M8) use the first option because it is the §2.2 live-edit rule they already have; that interim is not the decision. | M11 |
| D21 | Stream end rules and regions (§9.1) | Repeat only (v8's behaviour, all that version 1 accepts): nothing new to explain. Add hold-the-last-bar and stop: a through-composed stream (Übernome's Free Stream study chose hold as its default, `known-good-2026-12-15:docs/FEASIBILITY-free-stream.md`, decisions): more expressive, one more rule per stream. Regions (enter and leave at chosen positions, deferred in DESIGN-phase4 §14): streams that come and go in an arrangement, at the cost of a gate in the query and in notation. What an own clock's tempo map does after its last event is part of D2, not this row (§6.3); the two should be decided together, since a clock that stops and a stream that stops overlap. | M10 |

## 20. Facts this plan relies on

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
- Revision 3 additions, read in this pass (details in `.agents/tasks/plan/notes/evidence-pass3.md`): `known-good-2026-12-15:public/js/lib/exercise.js` has `NUM_MAX = 32` (line 32), `DIVISIONS_MAX = 16` (line 35), `POLY_SPAN_DEN_MAX = 64` (line 39), `NESTED` "Nested subdivisions aren't supported yet." (line 71), `BAR_LINE` "Tempo changes must be on a bar line in this version." (line 1117, raised at lines 1131 and 1133), "An exercise has at most one loop in this version." (line 1307), `PULSE_KEY` (line 1621) and a power-of-two rule on poly spans (lines 1701–1703). `musical-time.js`: `swingApplies` (line 102), `attackOffsets` (line 111), `eventLevel` (line 128), `streamCycle` (line 146). `scheduler-core.js`: `STREAM_GUARD_S` (line 27), `GUARD_EPS_S = 1e-9` (line 29), `guardDrops` (lines 137–150, extra streams only, at an apply point). `compiler.js` `planRoute` (lines 187–202) takes `{ startBar, loopsDone, countInBars }`.
- `known-good-2026-12-15:test/fixtures/golden-*.json` shapes: 42 with `events` only, 6 with `events` and `route`, 6 with `events`, `route` and `end`, 2 with `cases`, 9 notation fixtures with `expected`, `labels`, `period` and `periodText`.
- `known-good-2026-12-15:Resources/Backlog.md`: nested tuplets "planned; no specification yet" (line 36); cross-barline tuplets specified in `Resources/cross_barline_tuplets.md`, which is not at the tag (line 40); Free Stream "is how polytempo ships" (line 47); mid-bar tempo changes (line 104). `Resources/backlog_priorities_nov_2026.md` ranks nested tuplets, irrational time signatures and polytempo as Priority 1, and "Reusable pattern library" and "Rhythm transformations" as Priority 3.
- The SDK in Übersub's submodule has `Steinberg::Timer` and `ITimerCallback` in `base/source/timer.h` (`Timer::create` line 136, `stop` line 138) and `PresetFile` in `public.sdk/source/vst/vstpresetfile.h` (line 92). Übersub installs presets to `~/Library/Audio/Presets/Reuben Durham/Übersub/`, the display name with its umlaut (its `docs/PLAN.md` §7).

- Read for the pass-4 fixes (details in `.agents/tasks/plan/notes/evidence-pass5.md`): `known-good-2026-12-15:public/js/lib/compiler.js` gives each reference attack a flat `barIndex` (line 149, from `layout.forEach` at line 134) beside a section-relative `coord.bar` (line 144; `musical-time.js` lines 80 and 90). Over the 70 études, 11 have more than one section, and the reference and meter streams hold 289 accents at the first attack of a cell other than cell 0 and 56 at a later attack, in 9 files (`pass5-check.mjs`). `AGENTS.md` at the tag keeps "beat-level snap and mid-bar loops" out (line 21).

## 21. Foundations: inherited assumptions challenged

Reuben asked for the foundations to be challenged rather than ported: "Ubernome grew organically with features added, and some future features (nested tuplets, Free Stream, cross-bar tuplets) turned out to be harder because of the way the application was designed from the start." This section goes through every place where revision 2 carried an Übernome model, structure or rule over as given, says what it cost Übernome, and either keeps it, changes it (a proposal for Reuben's approval) or leaves it open (a decision in §19). Known-good stays the reference for parity testing and the source of reusable code and test material in every case: a proposal changes what the engine's model looks like, never what a v8 étude sounds like.

### 21.1 Why the newer features were hard in Übernome

Read at the tag (cited files are `known-good-2026-12-15:`; line numbers in `.agents/tasks/plan/notes/evidence-pass3.md`):

- **Nested tuplets.** The rhythm lives inside the bar: a bar's beat cells partition it ("the cells partition the bar", `docs/DESIGN-phase2.md` §4.1), and each cell holds one flat node of 1–16 equal parts, each only a `level` (DESIGN-phase2 §5.1). Nesting was reserved from the start as a part holding its own `rhythm` (DESIGN-phase2 §5.1), but the validator still refuses it ("Nested subdivisions aren't supported yet.", `exercise.js`), Phase 4 deferred it again (`docs/DESIGN-phase4.md` §14), and at the tag it is Priority 1 with "no specification yet" (`Resources/Backlog.md`). The reserved key was easy; what it touches was not. Attack coordinates are one index per level (`{ bar, beat, attack }`); voice roles come from the part index inside the cell (`eventLevel(partLevel, k, cellIndex, …)`); swing is decided per cell (`swingApplies(span, n, swing)`); the notation spells one tuplet per cell ("N notes of value v under one tuplet N:M covering the cell", `docs/DESIGN-notation.md` §4.2 rule 3). Each of these assumes a cell is one level deep. *(That each would need changing for nesting is this plan's inference from those definitions, not a finding of an Übernome document at the tag.)*
- **Cross-barline tuplets.** "tuplet boundaries independent of measure boundaries" (`Resources/Backlog.md`, from Berklee faculty feedback) cannot exist in a model where cells partition bars. A poly stream can sound N over a span that crosses the reference's bar lines, but only as a separate stream with its own cycle (`docs/DESIGN-phase4.md` §4.2), not inside one stream's own bars, and its span must have a power-of-two denominator (`exercise.js`).
- **Free Stream.** `docs/FEASIBILITY-free-stream.md` names the cause: "the whole engine and every view measure time on one musical axis, the reference's whole-note position `abs`", and ranks "The single-axis assumption" as risk 1. Every stream shares the reference's tempo map (`docs/DESIGN-phase4.md` §4.1); the reference has a different shape from the extra streams (its rhythm is `sections`, its kit `sound.kit`, its swing the exercise's); and poly and meter streams have two more shapes. A stream with its own bars and tempo was to be a third kind, and later "Free Stream is how polytempo ships … there will be no separate polytempo stream kind" (`Resources/Backlog.md`).
- **Mid-bar tempo changes.** A tempo event's `at` already has `{ bar, beat, offset }`, but the validator refuses anything but a bar line ("Tempo changes must be on a bar line in this version.", `exercise.js`), and the backlog still asks for beat-anchored events.
- **Limits set for a browser metronome.** Four streams because "four rows of up to 16 attacks stay legible, and 4 × 25 clicks/s is a light audio load"; 16 stream bars to bound "the editor list" (`docs/DESIGN-phase4.md` §4.8); one loop "in this version". These are good reasons in Übernome's UI, and not reasons for an engine.

**Evidence gap.** The change request also names `docs/DESIGN-rhythm-architecture.md`, `docs/DESIGN-nested-tuplets.md` and `Resources/cross_barline_tuplets.md`. None is at the tag, and this plan reads Übernome only at the tag, so they were not read. They may hold conclusions Übernome reached after the tag, which could support or contradict the proposals below. If Reuben wants them used, he can name a later Übernome commit to read them at, and the review can compare.

### 21.2 The proposals

Each proposal states the inherited approach, the alternatives considered, the trade-offs, what is reused, and what happens if it is turned down. All are **Proposals for Reuben's approval** (§2.3).

**P1. Rhythm as a duration tree on the stream's axis; meter as a separate track.**
- *Inherited:* bar → beat cells (partitioning the bar) → flat equal parts (v8).
- *Proposed:* each stream has a meter track (bars with meter, groups and beat pulses, or unmetered bars of a span with N beats) and, separately, a rhythm: top-level nodes laid end to end on the stream's axis, each node's span divided among its children by integer weights, a child being a node or a leaf (§9.1). The two are joined only where something needs both: roles (the ordered rule of §9.1: mute stays mute; an accent is the downbeat at a bar start with Distinct downbeat on and an accent everywhere else; a normal leaf is normal at a beat start and sub elsewhere) and notation (measures from the meter track, notes from the tree).
- *Alternatives considered:*
  - (a) Keep v8's shape and add Übernome's reserved nesting key later. Cheapest and closest to Übernome's own roadmap. It gives nesting inside a cell, but not cross-bar tuplets (a node owned by a bar cannot cross it), and a quarter-plus-eighth triplet still needs either a tie mechanism or a nested level.
  - (b) An explicit event list: each attack at a stored exact position, no tree. The most open (any microtiming, any grouping), but the tuplet intent is lost, which the polytempo spec forbids ("Do not silently transform one representation into the other", spec §2) and which leaves the notation guessing from positions, the problem Phase 4 avoided by storing poly intent "instead of guessing from timestamps" (`docs/DESIGN-phase4.md` §15).
  - (c) A flat list of durations with tuplet spans as start and stop markers, the notation-software model (MusicXML's time modification on each note, with tuplet start and stop marks). It keeps the tuplet intent and allows a tuplet across a bar line without a tree, so it sits between (b) and (d). The tree is still preferred: nesting is the structure itself rather than markers that have to be paired, and spans over a flat list need their own validation that markers pair up, nest properly and never overlap, which the tree gives by construction. Its strength, that a duration list is close to what notation writes, is kept by the tree too, because the notation model walks the tree in order.
  - (d) The tree (proposed): intent and timing in one structure.
- *For:* nested tuplets, weighted divisions and cross-bar tuplets in every stream, with no special case; poly spans need not be note values; the tuplet's N:M intent is stored where it applies (`tuplet`), generalising v8's poly `against`; Übernome's Priority 3 "Rhythm transformations" and "Reusable pattern library" operate naturally on subtrees.
- *Against:* the compiler's expansion and the notation model become new code built from ported pieces rather than a line-by-line port; the native format needs its own validator beside the ported v8 one (§9.1, §18); the role rule is restated (shown equal on every v8 document, §9.1); notation for weighted, nested and cross-bar nodes is new design and code (§11.1); the editor (M10) edits a tree, which is harder than toggling cells; any weight puts new primes into denominators, so the exactness checks matter more; and separating meter from rhythm costs a reflow. In v8 a meter edit rebuilds the bar's cells from defaults (`setMeter`, `known-good-2026-12-15:public/js/lib/exercise.js` line 2412), so the rhythm can never disagree with the meter. Under P1 the top-level spans must add up to the meter track's length, so every meter edit must also change the rhythm tree (extend or trim the last node, add or remove nodes, or re-split nodes at the new bar lines), or the pattern fails validation. That reflow is new editor code in M10 with its own rules, and it is where users will see the separation most.
- *Reused:* meter parsing and all meter rules, `attackOffsets` and `swingApplies` as the node swing rule, `eventLevel` as the role rule, `barModel`, `spellCell`'s six rules and `polyModel` for the bars a v8 document can produce (§11.1), every golden and étude through the lowering (§14.2, §14.3).
- *If turned down:* revision 2's v8-shaped format and port; nested and cross-bar tuplets stay out of the engine (or follow Übernome's reserved key later).

**P2. Stable attack ids.**
- *Inherited:* attacks are addressed by position in the structure (`coord`, `streamCoord`: bar, beat, attack).
- *Proposed:* each leaf has an id, unique in its stream, stored in the pattern (§9.1); product data is keyed by it (§9.3) and every event carries it (§6.6). The query cursor orders by attack ordinal, which a compiled plan fixes, so ids never need comparing on the audio thread.
- *Alternative:* path coordinates (bar, then the index path down the tree): nothing stored, but just as fragile, because inserting a bar or nesting a node renumbers every later path.
- *For:* a gate length, a MIDI note or a tap pan stays on its attack through structural edits and through sharing between products (§10.5).
- *Against:* ids in the file (larger, noisier diffs), uniqueness to validate, and an editor that must keep them; v8 import must derive them deterministically.
- *If turned down:* `streamCoord` keys, as revision 2; overlays are dropped or misplaced when an edit shifts coordinates.

**P3. One stream shape.**
- *Inherited:* three shapes (reference with its rhythm in `sections`, `poly`, `meter`) and a fourth planned (Free Stream).
- *Proposed:* every stream has a meter track, a rhythm, a clock, a phase rule and an end rule (§9.1). Stream 0 is the conductor and alone owns sections, loops and count-in, because v8's pass table, the goldens and the "apply at the next bar line" rule all hang on one stream's bars. Polymeter, polyrhythm and through-composed streams are settings, not kinds.
- *Alternatives considered:* keep the kinds and add `clock` (revision 2); or no conductor at all, with every stream owning its own loops. The second is the most symmetric, but it throws away v8's loop semantics, which the goldens test, and leaves live edits with no common bar line to apply at.
- *For:* any capability added to streams reaches all of them (a polymeter stream gets nesting and cross-bar tuplets with no extra work); Free Stream becomes "a stream on its own clock with an end rule", which is the shape Übernome's backlog arrived at; no per-kind code paths in the compiler.
- *Against:* the conductor is still special, so the symmetry is partial; "polyrhythm N over a span" is no longer a stored kind, so the editor has to recognise and present it; per-kind limits (`MAX_STREAM_BARS`, `MAX_POLY_SPAN`) become product limits (P6).
- *If turned down:* revision 2's kinds with a `clock` field.

**P4. Tempo events at any exact position.**
- *Inherited:* tempo events on bar lines only (v8 validation).
- *Proposed:* `at` is an exact position on the clock's axis (§9.1); v8's events are the bar-line subset.
- *Alternative:* beat-anchored events (`{ bar, beat }`, the backlog's wording). Simpler to edit, but under P1 a position inside a cross-bar node has no beat address.
- *For:* mid-bar tempo changes and modulations at a beat or inside a tuplet; Übernome's tempo map is already keyed by position, so the engine change is small.
- *Against:* the 20 ms and exactness checks run per tempo segment rather than per bar (new validation code); notation draws marks mid-bar; a tempo change inside a node stretches that node's children unevenly, which is defined but may surprise.
- *If turned down:* bar-line events only.

**P5. A clock tree.** Described in §6.3. *Alternatives:* revision 2's three kinds (simplest to explain, but a linked stream holds one constant ratio and cannot have its own ratio events while following the main tempo); a tree of any depth (most general, but ramps compose and the float error and the explanation grow with depth). *Proposed:* depth 2, with a clock's parent `host` or `main` only (§6.3); every clock's map keyed by that clock's own position (an own clock's continuous axis; a linked clock's `s`, giving the conductor position `X`), with what happens after an own clock's last event, and the pass rule of a linked clock's own events (runs once along `X`, restarts with the conductor's passes, repeats or stops), left to D2 (§6.3). *Against, beyond §6.3:* a linked clock with its own events raises the A43 question again (does a ratio after a loop compound?), which a constant-ratio linked clock never does. *If turned down:* the three kinds.

**P6. Limits in three tiers.**
- *Inherited:* one `limits.js` mixing exactness rules (`EXACTNESS_BUDGET`, the safe-integer bound), real-time rules (`MIN_CLICK_INTERVAL_MS`, `MAX_CLICKS`) and browser-UI rules (`MAX_STREAMS`, `MAX_STREAM_BARS`, `MAX_POLY_SPAN`, the poly span's power-of-two denominator, `NUM_MAX`, `DIVISIONS_MAX`, one loop).
- *Proposed:* engine invariants in `limits.h`; every Übernome value unchanged in the v8 importer, for refusal parity; product and editor limits per product, starting at Übernome's values where they still mean something under P1 (`DIVISIONS_MAX` per node, `NUM_MAX` beats per bar) and dropped where P1 removes the reason (the power-of-two span rule, which exists because a v8 poly span had to be "made of note values").
- *For:* a product can move a limit (more streams, more loops) without touching the engine or the parity tests.
- *Against:* more constants and more tests; patterns beyond Übernome's limits are untested until someone writes the tests (§18).
- *Open technical item:* Übernome's exactness budget is justified in seconds ("the times of 24 hours of playback (86 400 s × 10¹⁰ < 2⁵³) never overflow", `docs/DESIGN-phase2.md` §5.5). On the host-quarter driver the same argument fails at high host tempos: at 800 quarter notes per minute, 24 hours is 1,152,000 quarters, and 1,152,000 × 10¹⁰ is more than 2⁵³ − 1 (about 9.007 × 10¹⁵). M3 re-derives the bound for the driver axis. The intended remedy is to keep driver positions as an exact in-pass offset plus a pass start that is converted to `double` once per event, never as one growing fraction; M3 confirms it with the long-run test (§14.4). The same applies to own clocks, whose axis is continuous and never restarts (§6.3): an own clock's position is kept as an exact offset from its last tempo event (or, if its map repeats, from the start of the current period) plus that event's or period's start, converted to `double` once; the long-run test covers an own clock under both map-end behaviours M3 builds. Under P5 the same holds for a linked clock with events of its own, whose parent position `X` also grows without bound: its position is kept as an exact offset from its last tempo event (or from the current pass start, if its list restarts with the conductor's passes) plus that start, `X` as the pass start plus the in-pass position, each converted to `double` once (§6.3); the long-run test covers a linked clock with at least one ratio event and one ramp under both pass rules M3 builds.
- *If turned down:* one `limits.h` with Übernome's values for everything; the exactness item above applies either way.

### 21.3 Register of inherited assumptions

| # | Inherited from Übernome (known-good) | Verdict | Why |
|---|---|---|---|
| A1 | Rhythm is contained in bars: cells partition each bar, parts partition each cell | Changed (P1) | Blocks cross-bar tuplets by construction and makes nesting touch every cell-level rule (§21.1) |
| A2 | A cell's parts are equal (N divisions) | Changed (P1: integer weights) | Weighted divisions (quarter plus eighth in a triplet) without ties or an extra level |
| A3 | Nesting reserved as a part holding a `rhythm`, refused today | Changed (P1) | Nesting is the tree itself rather than an exception inside a cell |
| A4 | Tuplet N:M intent stored only on poly streams (`against`) | Changed (P1: `tuplet` on any node) | Notation needs the intent wherever a tuplet is written |
| A5 | Attacks addressed by position (`coord`, `streamCoord`) | Changed (P2) | Product data and identity must survive structural edits |
| A6 | Three stream shapes (reference, poly, meter), a fourth planned (Free Stream) | Changed (P3) | Every capability had to be added per kind |
| A7 | The reference's rhythm, kit and swing live outside `streams` | Changed (P3) | Same as A6; kit moves to product data (§9.4) |
| A8 | One conductor owns loops, count-in and the pass table | Kept | v8 loop semantics, the goldens and the bar-line apply point depend on it (P3) |
| A9 | Every stream shares the reference's tempo map and its whole-note axis `abs` | Changed in revision 2 (driver axis, stream clocks, §6); refined by P5 | Übernome's risk 1 for Free Stream; the host clock makes per-stream clocks natural |
| A10 | Clock kinds fixed as reference, linked, own (revision 2's own design) | Changed (P5) | One mechanism covers follow-main, live ratio with its own events, and own tempo |
| A11 | Tempo events on bar lines only | Changed (P4) | Mid-bar changes; positions inside cross-bar nodes have no bar or beat address |
| A12 | Tempo lists belong to sections | Changed (P3, P5: tempo lists belong to clocks) | A stream on its own clock needs its own list; sections become labels |
| A13 | Ratio language: `a:b` is previous:new, relative to the same chain's preceding tempo | Kept | Reuben's convention; carried into every clock's list unchanged (§6.4) |
| A14 | Ramps linear in position, timed by `C·ln(1 + u)` | Kept | Exact positions, closed-form times, a known tolerance (§6.5) |
| A15 | Seconds are the time axis; a look-ahead scheduler plays events | Changed in revision 2 (driver axis, per-block query) | The host clock is king (decision 2) |
| A16 | Offsets are phase shifts in whole notes, `0 ≤ offset < C` | Kept for streams on the main clock; open for other clocks (D2) | v8 parity; the spec warns against reinterpreting offsets when tempos differ (spec §4.2) |
| A17 | Pass shift Δ is the same for every stream | Kept for streams on the main clock; changed for other clocks (continuous axis, §6.3) | v8 parity; polytempo's "local pattern repetition" default |
| A18 | A loop resets or continues extra streams (`streamPhase`) | Kept for the main clock; open for other clocks (D2) | v8 parity; D2 owns the rest |
| A19 | At most one loop | Changed (P6: a product limit, one in version 1) | The "in this version" limit was Übernome's UI scope, not a model limit |
| A20 | Streams cycle forever; no regions; Free Stream's end rule undecided | Open (D21) | The format has an `end` field so adding rules is not a shape change |
| A21 | Swing per exercise or stream, decided per cell; per-bar and per-beat swing reserved | Kept at stream level, applied per node (P1); per-node swing an extension point | v8 parity; the tree gives the reserved levels a natural home later |
| A22 | Voice roles derived from position (downbeat, accent, normal, sub) | Kept, restated for trees (P1) | Same levels on every v8 document (§9.1) |
| A23 | Three stored levels (accent, normal, mute); a rest is an event | Kept | Products map levels to their own parameters; a rest keeps its place for gates and taps. A leaf may later carry a velocity or gain key (Übernome's Free Stream study proposed per-bar gain) without a shape change |
| A24 | Events have no duration | Changed in revision 2 (`span`, §6.6) | The gate and sequencer need lengths |
| A25 | No microtiming or groove | Open (outside this plan's scope; Übernome's Priority 2 "Groove & microtiming") | P1 leaves room: a leaf can later carry an exact displacement; nothing in version 1 |
| A26 | Coincidence is exact equality of positions | Kept, per axis (§6.6) | Exactness is the point; across ramping axes it is marked unknown rather than faked |
| A27 | Count-in belongs to the reference and the main tempo | Kept | Spec §4.4 asks the same; the host owns pre-roll |
| A28 | Live edits apply at the next reference bar (or beat) line, which avoids mid-bar jumps | Kept for the main clock (§2.2); open for other clocks (D2) | A shared, audible point; under P3 the conductor's bar line. "Avoids mid-bar jumps" holds only for streams on the main clock. A stream on an own clock, or on a linked clock with a ratio, has bar lines that do not line up with the conductor's, so the conductor's bar line can fall mid-bar, or inside one of its nodes. The behaviour there is defined (positions are lookups, and the walk starts at the split, §6.6), and version 1 still switches the whole plan atomically at the conductor's bar line (§8). Applying each stream at its own next bar line is an option for D2; it would need a per-stream split in the plan exchange |
| A29 | Fractions bounded by 2⁵³ − 1 | Kept (§5) | Refusal parity; one constant to raise later |
| A30 | Exactness budget 10¹⁰ justified by 24 hours in seconds | Changed (P6 open technical item) | The argument does not hold in host quarters at high tempos; re-derived in M3 |
| A31 | `MIN_CLICK_INTERVAL_MS` enforced at validation, guard only at apply points for extra streams | Changed (§2.2 "Click guard") | The host tempo is unknown at compile time and the guard bounds the buffer |
| A32 | `MAX_CLICKS` bounds compile cost per pass | Kept as an engine invariant (P6) | Bounds plans and banks (§18) |
| A33 | Stream, bar, span and division limits set for the browser UI | Changed (P6) | Product limits, separate from engine invariants and v8 parity |
| A34 | Meters: irrational and additive, groups fixed by additive terms | Kept (ported) | Recent, tested and general enough; a meter track bar holds them unchanged |
| A35 | A document holds every stream; there is no unit smaller than an exercise | Kept for version 1 | A library of reusable cells (Übernome Priority 3) can store P1 subtrees later; not needed by any product prototype |
| A36 | Schema evolves by version bumps with migrations; unknown keys are refused | Kept | Deterministic reading; the plan's format refuses unknown kinds and keys the same way, and only v8 is imported (§2.2) |
| A37 | Validation messages are English text with JSON paths | Kept for v8 parity; the native validator uses error codes plus English | Refusal parity needs the reference's exact messages; codes let a product word its own |
| A38 | Every edit revalidates and recompiles the whole document | Open, measured | The 50 ms compile gate (§2.2) measures it; per-stream reuse of unchanged attack tables is the first remedy if it fails. Übernome already found edit latency over budget on its worst case (`docs/FEASIBILITY-free-stream.md` §7) |
| A39 | Notation: one single-line stave per stream on one shared whole-note axis, spelled per cell | Spelling changed (P1, §11.1); the axis question open (D6) | Cross-bar and nested spelling need the tree; the polytempo axis is Reuben's call |
| A40 | The notation pipeline split (model, layout, glyphs, output, view) and the SMuFL metrics | Kept (§11) | Pure, portable and tested |
| A41 | Example difficulty tiers are separate from the UI's Simple / Advanced / Bonkers modes | Kept (§10.1) | Übernome's rule, and still the right one |
| A42 | Golden fixtures are hand-derived, never generated | Kept (§14.3) | The discipline that makes parity mean something |
| A43 | Tempo resolves once along the score; loop repeats restore the state at the loop start and never compound (`docs/DESIGN-tempo.md`, decision 5) | Kept for `main`; open for other clocks (D2, the map-end option set and the linked-clock pass rule, §6.3) | v8 parity on the conductor. An own clock's axis is continuous, so "once along the score" has no score to follow; whether its map holds, repeats or stops is Reuben's call. A linked clock with its own events (P5) follows the conductor's never-restarting `X`, so whether its list runs once or restarts with the conductor's passes (keeping "repeats never compound") is Reuben's call too |
| A44 | A stream is one monophonic line: its attacks are sorted positions in one cycle and two attacks of one stream never coincide, so simultaneous voices need separate streams | Kept for version 1; open with D3 and D14 | Coincidence (§6.6), the guard, the cursor order (pass, position, stream) and the notation's single-line stave all rely on it, and P1's tree keeps it (siblings are laid end to end). The cost: the stream count also bounds the sequencer's drum voices and Übergate's lanes (D3). The extension, if the sequencer needs more voices than D3 allows, is a per-leaf lane or pitch key, which P2's ids make addressable from product data; chords as leaves and several voices per stream were weighed and set aside for version 1, because each breaks the one-line assumption the guard and the stave rely on |
| A45 | Training modes (reveal, fade, downbeats) per stream, counted in the stream's cycles (`trainGain`, `musical-time.js` line 247; DESIGN-phase4 §5.3) | Kept | A practice feature of the metronome, ported for the Übernome VST3 (§13.1); other products ignore the gain or map it to their own levels. For a stream on its own clock, "cycle" is its cycle on the clock's axis (§6.3) |
| A46 | `distinctDownbeat` is one pattern-wide flag that applies to every stream's bar starts and poly cycle starts (DESIGN-phase4 §5.1) | Kept, at pattern level (§9.1) | It changes event levels, so it belongs in the pattern; under P3 it applies to every stream's meter-track bar starts, which is the same set on every lowered v8 document. A per-stream flag is a later option with no shape change beyond a stream key |
| A47 | A beat is a cell: it is what the beat indicator lights, what the "next beat" apply policy counts and what roles are measured from (`docs/DESIGN-phase2.md` line 67) | Changed (P1): a beat is a beat of the meter track | Rhythm no longer partitions the bar, so the beat has to come from the meter track. On lowered v8 documents the meter track's beats are the v8 cells' pulses, so the indicator, the apply points and the roles are unchanged (§9.1). A rhythm node that spans several beats does not change where the beats are |
| A48 | Coincident attacks stack: every stream plays its own click; merged coincidence voicing was rejected and is out (DESIGN-phase4 §5.4 and §14) | Kept for the Übernome VST3; per product for the others | Übernome's reasons hold for a metronome (merging hides which layers meet and depends on mute and solo). The gate and the sequencer decide how coincident events combine themselves (D8 for gate lanes, D14 for same-pitch notes), so the engine flags `coincident` and leaves voicing to each product |
| A49 | Loop boundaries are bar lines of the reference: "beat-level snap and mid-bar loops" stay out (`known-good-2026-12-15:AGENTS.md`, the Phase 4 scope rule, line 21) | Kept for version 1 (§9.1: `from` and `to` in the conductor's meter-track bars); a loop at any position is open as a later extension | v8 parity: every v8 loop is bar-granular and the pass table, the goldens with loops and `streamPhase` are written against bar starts. P4 already places tempo events at any exact position, and the rule "a loop boundary may not fall inside a rhythm node" shows a boundary could equally be stated as a position. The extension is a loop at any exact position of the conductor's axis that falls outside every node, with the pass table unchanged (it is already keyed by positions). Not in version 1 because no product prototype needs it and the apply point for live edits (A28) would then need its own rule at a mid-bar loop end |

### 21.4 Decision 4 in this light

Decision 4 (FEASIBILITY §2): "The baseline is `known-good-2026-12-15`. Several polymeter and polytempo streams, each with its own programming, cover what the newer Übernome work (nested tuplets, spans, Free Stream) would add." Its consequence, "Skip schema v9 and later. Build per-stream tempo and cycles in instead", still holds: nothing after the tag is ported, and known-good is the parity baseline and the source of code and tests. What the challenge finds is that streams cover the *sound* of those features (a tuplet over any span against the reference, a stream with its own tempo) but not their *writing*: a nested tuplet, or a tuplet across a bar line inside one stream's own music, cannot be expressed by adding streams, and its notation cannot be drawn. P1 proposes that the model carry them natively. That goes beyond decision 4's consequence, so it is a proposal: if Reuben holds decision 4 as written, P1 is turned down and those rhythms are expressed only as extra streams.

### 21.5 What the plan keeps from Übernome, and why

The challenge kept more than it changed. Kept because they are correct and tested, not because they were inherited: exact fractions with step-by-step overflow checks (§5); the ratio and modulation language and parser; the ramp form and its tolerance; the pass table, `splitShift` and the bounded-magnitude rule; offsets and Δ for streams on the main clock; exact coincidence; training modes; the click voices; irrational and additive meters; the étude index, search and grouping; the notation pipeline and Bravura metrics; Übernome's limits as the v8 import rules; and the golden discipline. Every one of them is either ported line for line or used as the reference that the new code is tested against.

### 21.6 If proposals are turned down

Each proposal is independent except that P2's attack ids are most useful with P1 and P3. Turning any of them down returns the affected part to revision 2's approach, which each section names where it applies (§2.3, §4.1, §6.3, §9.1, §9.3, §9.4, §11.1). The milestones that change are M2 (what the model is), M3 (P5), M9 (the clock fields) and M10 (the notation of new node kinds, §11.2 step 5); M0, M1 and M4–M8 are the same either way.
