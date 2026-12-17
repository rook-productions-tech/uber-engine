# Reuben's decisions on PLAN.md revision 3

These are to be applied to the plan in one revision.

## D1: tempo when the host clock is king

- Tempo events are ratios to the host tempo. The default is 1:1. This is option (a).
- Fixed tempo events (for example ♩ = 100, held whatever the host does) are wanted, but rarely. They are not in the MVP. This is option (b), added later.
- Ratio ramps (for example 1:1 to 2:3 over 6 quarter notes) are wanted, but are not in the MVP.
- Fixed tempos, like all tempo events, are per stream (option (c)).

## D2: where stream tempo events live

- Tempo events are placed on the stream, at positions in the stream's own bars and beats.
- "Both" (also allowing an event anchored to a host or main-timeline position) appeals, but Reuben isn't sure how it would work in practice. Treat it as undecided. The plan should explain how it would work in practice and leave room for it in the format, without building it in the MVP unless Reuben decides otherwise.

## Études

- Études that use ramps can be left out of the MVP, or rewritten for the engine.
- Not every étude needs to come across. Some don't make much sense for the engine's purposes, so the bundled set is a selection, not full parity.

## P1–P6: approved, with these notes

- **P1, P2, P4 and P6** are approved as proposed.
- **P3.** Approved, with a conductor stream (stream 0). But every stream must also have its own loops. Per-stream loops are central to the engine's purpose, not an extra. The conductor keeps sections, count-in and its own loops. Other streams' loops are their own.
- **Loop interaction (P3 and P5).**
  - When the conductor stream loops, every other stream restarts with it, whatever its clock (linked or own).
  - When any other stream loops, that is its own business and affects no other stream.
  - So a linked stream's tempo events restart with the conductor's passes. They don't run on across a conductor loop, and nothing compounds across one.
  - The plan has to work through what this means for:
    - live-edit apply points (per-stream bar lines);
    - the polytempo spec's preserve-phase default, which this replaces for conductor loops;
    - cursors, seeks and parity tests.
- **P5.** Approved at depth 2. After an own-clock stream's last tempo event, the stream holds that tempo.

## The end product as Reuben pictures it (sequencer, trance gate)

- A MIDI note (for example C3) plays the pattern mapped to that note while the key is held.
- Retriggering the key starts the pattern again.
- A pattern either loops for as long as the key is held, or plays once as a phrase.
- A different note plays a different pattern, as set up in a mapping section.
- Example pattern 1:
  - a kick stream looping an ostinato in 5/4;
  - a snare stream with a 4/4 pattern and a snare on "3";
  - a hi-hat stream with a complicated arrangement of tuplets.
- Each stream loops on its own cycle within the pattern. That is how the polymeter comes about.

## Trigger behaviour (sequencer and gate)

- **Release.** Releasing the key stops the pattern immediately, or close to it. Sounding MIDI notes get note-offs, and the gate closes with its release time.
- **Start.** A key press starts the pattern immediately, or close to it. An optional input quantise (rounding the start to the host grid) would be a nice touch, but it's optional.
- **Overlapping keys.** Last-note priority. When the newer key is released while the older one is still held, playback hands back to the older key's pattern.
- **Latch mode** (press once to start, press again to stop) is wanted as well as hold-to-play.
- **Restart or Continue** is a user switch for now. It covers the hand-back to an older held key, and the brief's Continue mode (picking up where the Cubase timeline says a pattern would be). Reuben can see uses for both a clean restart and Continue. Build both behind the switch, and expect to revise the plan once it has been tried.

## Decisions on revision 4 (D22, D23, D24)

- **D23, whole-pattern repeats.**
  - If the conductor has an explicit loop, its repeats restart every stream.
  - If the conductor has no explicit loop, the pattern repeating does not restart the streams. Each stream continues with its own loops for as long as the pattern plays, as in Übernome. This includes a held `loop` mapping entry coming round.
  - This replaces the plan's reading that every whole-pattern repeat restarts every stream.
  - Still open in D23: the études that sound different from v8 at explicit conductor-loop repeats, and whether training counts restart with the conductor there.
- **D22: option (b).** A stream's tempo events replay with the stream's bars. Each repeat of the stream's own loop restores the tempo at its loop start, so every repeat is identical.
- **D24, part decided.** Restart or Continue is chosen per mapping entry, not product-wide. The rest of D24 stays open for the M6 and M7 trials.

## D3: stream count per product

- The stream limit is set per product (P6).
- **Sequencer:** probably 8 streams plus the conductor, for drum and percussion patterns. Beyond that, the user opens another sequencer instance.
- **Trance gate (Übergate):** 1 (stereo) or 2 (separate left and right gates) to start. Trying it out may suggest uses for more.
- **Delay (Übertap):** many more streams, each with its own pan. They sum to stereo by default. Multichannel or Atmos output (placement per stream) is an exciting later possibility, not a requirement now.
- **Metronome:** not stated; Übernome's 4 is the default reading.

## Sequencer note streams (feeds D14)

- **Fixed note:** every attack plays one note ("this stream is my kick").
- **Monophonic note:** each attack has its own pitch ("here is my bass line").
- **Polyphonic note:** attacks carry chords ("jazz chord apocalypse").
- **Polyphonic means a chord on each attack.** The stream's rhythm stays a single line, so A44 holds. A chord can have its own voicing and note lengths, and notes may ring over the next attack.
- Several voices with independent rhythms are built as several streams, which the UI may group as one instrument.

## D25 and D4: playing without the transport

- **D25.** A key press while the Cubase transport is stopped plays the pattern on an internal clock, at the best guess for the current tempo (the last tempo Cubase reported, or a default if none has been seen). The aim is to let the user audition patterns sensibly. With no input audio the gate won't make much sense, but that is the user's problem. The plan must define:
  - what happens when the transport starts during a held pattern;
  - the default tempo used before any host tempo has been seen.
  It also has to check this against M0's probe results.
- **D4: no self-clocked mode.** The Übernome metronome plays only with the transport.

## Decisions on revision 5, and approval

- **Revision 5 is accepted** (Reuben). The decisions below are still to be applied in the plan. Hold M0 and the first build until Reuben says he is ready: he is moving the laptop.
- **General rule (from D27).** Don't design anything specifically so that the études run as they are. Études can be rewritten for the new feature set. Parity tests against the reference stay a test tool. They are not a design constraint.
- **D27.** No étude-driven rule. Decide on the merits for native patterns (see the general rule).
- **D28.** When the transport starts or stops while a pattern plays, the pattern carries on from wherever it is in the pattern, if at all possible. It doesn't restart. Reading: on transport start, re-anchor (keep the position, move onto the host clock without a flush). For a transport stop, Reuben's words lean toward carrying on, or resuming from the stopped position. The plan should present this reading for Reuben to confirm.
- **D29.** The prototype interim choices are accepted:
  - before any host tempo has been seen, use the pattern's `nominalBpm`;
  - hold the tempo read at the press;
  - keep the last host tempo for the processor's lifetime.
- **D3, Übergate.** Present 2 streams plus the conductor for now. More may come later, for example for Atmos. Revise after trial.

## D28 rethink, and recording MIDI output

- **D28, revisited by Reuben.** Carrying on may not be possible. In Übernome there is no difference between triggering a pattern again and restarting it. Pending Reuben's confirmation of the follow-up question (whether a transport start during a held pattern should restart it in step with the transport, like a new trigger), treat the earlier D28 entry as superseded.
- **Recording MIDI output.** The sequencer should encourage users to record its MIDI output in Cubase for final editing and arrangement. The plan should:
  - make recording the sequencer's MIDI out onto a Cubase MIDI track a supported, tested workflow (M0 probe and M7 audition);
  - make the help and docs recommend it;
  - make sure the output is clean to record: no stuck or duplicated notes, and correct note-offs on stop, seek and loop.

## D28 resolved (Reuben: "lets go", taking the orchestrator's suggestion)

- **Transport start during a held pattern:** the pattern restarts in step with the transport start, like a new trigger at that moment. The recorded MIDI then lines up with where the transport started.
- **Transport stop during a held pattern:** keep playing on the internal clock, with no break. This is the orchestrator's reading of Reuben's earlier "carry on from wherever it is". Present it as the decided default, open to revision after the M7 trial.
- **M0 can start.** Reuben is parked.
