# Über Engine: feasibility plan

Status: second pass, light research, with Reuben's first answers (§2). A detailed plan comes before any implementation. `uber_engine` becomes a git repository if this investigation looks positive.

Sources:
- `Resources/Ubernome_Engine_Design.md`.
- A read-only look at Übernome (`/Users/reuben/repos/personal/ubernome`): its code at tag `known-good-2026-12-15` (schema v8) and `Resources/ubernome-polytempo-spec-v1.md`.
- A read-only look at Übersub (`/Users/reuben/repos/personal/ubersub`, M4 signed off).

## 1. Verdict

Feasible. Nothing found blocks it. Übersub has already proved the toolchain, and Übernome's timing code is already shaped the way a plug-in needs it. The real costs are:

1. **Porting the engine to C++.** About 7,000 of the 11,700 lines in Übernome's `public/js/lib/` are the pattern model, validation and timing (`exercise.js` alone is 2,900), and they must be rewritten. A plug-in can't run the JavaScript without an embedded interpreter, which would be a dependency. This is a large job, but it is mechanical work with an oracle to test against (§7).
2. **Adding polytempo.** Known-good has polyrhythm and polymeter streams against one tempo, but no stream with its own tempo. Under a host clock, polytempo turns out to be a natural fit (§4). It is new work, though, not a port.
3. **Porting the notation and designing a new UI.** The notation is kept, and its modules are pure and portable. The rest of the UI is open for a new design (§6).

## 2. Decisions so far

| # | Decision | Consequence |
|---|---|---|
| 1 | One engine, used by both instruments and effect processors | `engine/` is a library with no plug-in code. Each product is a thin VST3 shell around it (§5). |
| 2 | The Cubase clock is king. The engine may run internally at a ratio of the host tempo. | The host position and tempo drive everything. Pattern tempo is relative to the host and is never an independent clock (§4). |
| 3 | The UI is to be explored. The Übernome UI is not a requirement, but the notation is. | Port the notation pipeline. Design the editor afresh, after a spike (§6). |
| 4 | The baseline is `known-good-2026-12-15`. Several polymeter and polytempo streams, each with its own programming, cover what the newer Übernome work (nested tuplets, spans, Free Stream) would add. | Skip schema v9 and later. Build per-stream tempo and cycles in instead. |
| 5 | Investigating and running Übernome's code is fine, but Übernome is changing now | Take the reference code from the tag, not the working tree (§7). |
| 6 | `uber_engine` becomes a git repository if this looks positive | The repository and its house rules wait for the detailed plan. |

## 3. What already exists

**Übersub shows the plug-in side works:**
- VST3 SDK 3.8 with no JUCE, built by CMake as a universal binary that is signed and validated.
- A pure C++17 `core/` with no allocation, locks or throws in the render path.
- A versioned state format with permanent parameter IDs.
- A VSTGUI custom editor with embedded fonts and themes.
- Offscreen editor snapshots and an in-house test runner run by `ctest`.
- Use in Cubase 13 to 15.

Its `ProcessContext` handling is minimal (it reads the play state only), so host sync is new ground.

**Übernome at known-good shows the rhythm side works:**
- **Exact musical time.** Positions are reduced fractions held in JS safe integers. Overflow is refused, never rounded. Floats appear only at the playback boundary. C++ `int64_t` gives more headroom than the 53 bits JS has.
- **A pure pipeline.** The compiler turns a document into a score (bars, tempo map, loop), then a plan for one route (count-in, loop repeats, tail), then ordered events. Up to 4 streams are lowered to cycles and tagged per event. None of this touches the DOM or Web Audio.
- **Position lookup in both directions.** `secondsAt`, `positionAtSeconds` and `firstBoundaryAtOrAfter` find a musical position from a time and the reverse. Locating into the middle of a cue is a lookup, not a replay.
- **Separate concerns.** `scheduler-core.js` is pure and takes an injected clock. It shows the edit policies (apply at the next bar or beat) and the 20 ms per-stream guard.
- **Pure notation.** `notation.js`, `notation-layout.js`, `smufl.js` and `notation-svg.js` (about 1,900 lines) turn a pattern into staves, then glyph and line positions, then SVG. They don't use the DOM.
- **Test material.** Hand-derived golden fixtures, preset timing tests and 70 Example Études in a versioned JSON schema.

## 4. Clocks: the host is king, streams run at ratios

There is one physical clock: the Cubase transport, read from `ProcessContext` every block as `projectTimeMusic` (host quarter notes), the tempo, `projectTimeSamples` and the cycle (loop) markers. Every stream has its own musical clock, defined as a function of host position:

`streamPosition_i = anchor_i + ratio_i × (hostQuarters − hostAnchor)`

When there are ratio events or ramps inside the stream, this becomes a piecewise function with exact rational breakpoints.

The consequences are mostly good:

- **Seeks, loop wraps and mid-cue starts cost nothing.** Every stream's position is a pure function of the host position, with no history to replay. That meets the polytempo spec's rule to "recompute each stream's phase, not … whatever was playing" without extra work. The "Continue" recall mode for performance slots is the same lookup.
- **Host tempo changes and ramps pass straight through.** A stream at 3:2 stays at 3:2 of the host whatever Cubase does, because it is defined in host quarter notes, not seconds.
- **Übernome's relative tempo language carries over unchanged.** `a:b` means new = previous × b/a, compound ratios and free-text metric modulations all become ratio breakpoints. The parity chain 100 → 2:3 (150) → 4:5 (125) → 5:4 (100) is the host tempo × 3/2 × 5/6 × 4/5.
- **Polytempo fits.** The spec's main-follow mode is ratio 1. A stable initial ratio is a fixed ratio. A live ratio-to-main is the default here, because every ratio is live against the host.

What needs a decision in the detailed plan:

- **Absolute BPM inside a pattern** (Übernome tempo events, the spec's "independent 137 BPM"). If the host is king, an absolute tempo can only be one of these:
  - a ratio fixed against a reference host tempo, such as 137/100, which follows when the host tempo moves;
  - a stream locked to host seconds (`projectTimeSamples`), which keeps 137 BPM whatever the host does. This is still a pure function of position, but a musical anchor such as "bar 33" needs the host tempo map, which VST3 doesn't expose.

  Recommendation: the first option, with the second as a later option per stream.
- **Importing études.** Known-good études own their tempo. On import, their absolute tempo events become ratios against the first tempo, so an étude plays correctly when Cubase is set to its starting tempo.
- **Stream-local versus host-position events** (spec §4.3). The two are no longer equivalent once streams diverge. Both reduce to breakpoints in the formula above, so this is a model question, not a feasibility one.
- **Ramps.** A ratio ramp is a curve in host quarter notes. Übernome already integrates ramps exactly enough. Its maths has to be checked for conversion into the ratio domain.

**Exactness at the boundary.** Host positions arrive as doubles. Each block maps its start and end into each stream's exact musical time, finds the events in that range, and converts each one to a sample offset once. Nothing accumulates in floats.

## 5. Products and shape

| Layer | Contents | Notes |
|---|---|---|
| `engine/` (C++17, pure) | Fraction, note values, meters (irrational, additive), the ratio and modulation parser, streams with per-stream tempo functions, the compiler, the window query | A port of `fraction`, `note-values`, `tempo-ratio`, `musical-time`, `timeline`, `streams`, `compiler` and `limits`, plus polytempo. Same rules as Übersub `core/`. |
| `engine/io` | Pattern JSON reader and writer (a v8 import plus the engine's own format), validation | Its own small JSON parser, since dependencies aren't allowed. Runs off the audio thread only. |
| `engine/notation` | A port of the notation pipeline, output as glyphs and lines that any renderer can draw | Pure, like Übernome's. |
| `host/` | The `ProcessContext` adapter, seek and wrap detection, conversion to sample offsets, a flush on discontinuity, publishing plans | Shared by every plug-in. |
| Products | Thin VST3 shells | Each one decides what an event means. |

**Products:**
- **Übernome VST3 (metronome)** is an instrument with audio output.
- **The sequencer** is an instrument with an event output bus. Check first in Cubase that it can route an instrument's MIDI output to another track, and that note-offs are sent on stop, seek and loop.
- **Übergate** is an audio effect (`kFx`) with MIDI input.
- **Übertap** is also an audio effect with MIDI input.

An effect is needed for the gate and the delay because a Cubase instrument track has no audio input except through side-chain. Whether these are separate plug-ins or one effect with modes is a packaging choice for later. The engine doesn't care.

**The real-time path.** Compiling a pattern allocates and can fail, so it runs off the audio thread. The result is an immutable plan, published to the processor by an atomic pointer swap; the old plan is freed off the audio thread. Each block asks one question: "which events fall in this block, and where is each stream in its cycle?" That replaces Übernome's look-ahead timer. Event density is capped (`MAX_CLICKS` 4096, 20 ms spacing), so the CPU cost is negligible. Raising `MAX_STREAMS` above 4 is cheap for the engine. Notation and the UI set the real limit.

**Application notes:**
- *Gate.* A sample-accurate gain envelope driven by events. The DSP is simple. The open questions are design questions (how overlapping streams combine, how lengths join).
- *Delay.* A multi-tap read from one ring buffer at the event positions, with feedback and HF roll-off. Spill Under is the hardest DSP idea and needs an early prototype. Pitch shifting stays a stretch goal.
- *Performance slots.* "Continue" is the position lookup. "Start Over" moves the anchor to the recall point.
- *Discontinuities.* Every application needs a flush rule on stop, seek and loop, for MIDI notes in progress, open gates and queued taps.

## 6. UI and notation

The notation is kept. Übernome's pipeline is already split into a pure model, a pure layout and a thin SVG writer. Port the model and the layout to C++ and replace the SVG writer with a renderer, either VSTGUI drawing Bravura glyphs (Übersub already embeds fonts) or a web view. The SMuFL layout and Bravura are portable either way.

**New for notation:** polytempo staves. Übernome draws one stave per stream on a shared bar grid. Once streams run at different tempos, their bars don't line up, so the staves need either their own musical spacing or spacing by host time. This is a design question for the detailed plan.

**The rest of the UI is open.** It needs exploring for each product (sequencer lanes, gate steps, tap placement, slots), with the brief's smoked-glass and amber direction as a starting point.

| Option | For | Against |
|---|---|---|
| **VSTGUI native** | It is proven in Übersub, portable, and needs no dependencies. Bravura text drawing is straightforward. | Every view is custom-drawn. Rich editing (text fields, search, drag) is slower to build. |
| **Embedded web view** | Fast UI iteration with HTML and CSS. Notation could keep an SVG writer. | The VST3 SDK has no web view. It needs WKWebView (Objective-C) and WebView2 on Windows, or a third-party wrapper (a dependency). There is also a bridge to build, and host focus and resizing quirks. |

Proposed spike: one stave and one step lane in each option, judged by Reuben on a screenshot and on use in Cubase.

## 7. Testing and parity

- **A frozen reference.** Extract Übernome's `public/js/lib/` and `public/presets/` at the tag into a git-ignored folder in this repository (`git -C ubernome archive known-good-2026-12-15 … | tar -x -C …`). This only reads Übernome and is unaffected by work in progress there.
- **Differential tests.** A Node script runs the reference compiler on every étude and dumps exact event lists. The C++ engine must match them, fraction for fraction, at ratio 1. Polytempo has no reference in Übernome, so its fixtures are hand-derived, starting from the cases in the spec's §10.
- **Hand-derived golden fixtures** and the preset timing tests are ported to C++.
- **Host-condition tests:** block sizes 1 to 4096, sample rates 44.1 to 192 kHz, events exactly on block boundaries, host tempo changes and ramps, cycle wraps and seeks. The adapter takes a fake `ProcessContext`, so all of these run offline with no host.

## 8. Phasing (rough)

| Step | Outcome | Size |
|---|---|---|
| 0 | Repo scaffold from the Übersub patterns, the frozen reference, and the Cubase MIDI-out check | Small |
| 1 | C++ fraction, note values, ratios and modulations, meters, with tests | Medium |
| 2 | Compiler, streams and window query at ratio 1, with v8 import and étude parity | Large |
| 3 | Host adapter and the per-stream ratio clock (polytempo), with offline host-condition tests | Medium |
| 4 | Übernome VST3 minimal: generic UI, loads an étude, click in sync with Cubase through tempo changes, seeks and loops (brief checkpoint 1) | Medium |
| 5 | Notation port, and the UI spike (§6) | Large |
| 6 | Übergate prototype | Medium |
| 7 | Sequencer prototype | Small to medium |
| 8 | Übertap prototype, with Spill Under early | Large |
| 9 | Product editors on the chosen UI approach | Large to very large |

Steps 6 to 8 depend only on steps 1 to 4, so they can run before or alongside the UI work.

## 9. Open questions for the detailed plan

1. What an absolute BPM means inside a host-locked pattern: a ratio to a reference host tempo (recommended) or locked to host seconds (§4).
2. Where stream tempo events live: at host positions, at stream-local positions, or both.
3. How polytempo staves are spaced in the notation.
4. VSTGUI or a web view, after the spike. Is Objective-C or a web-view dependency acceptable if the spike favours it?
5. Packaging: separate plug-ins for the gate and the delay, or one effect with modes.
6. The stream count above 4, if one is wanted.
