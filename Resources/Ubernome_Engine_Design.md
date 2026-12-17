# Übernome Engine — design brief

## Build order and purpose

Ubersub is the first VST3 build and a chance to get comfortable with the Cubase plugin workflow. The first rhythm project is **Übernome VST3**. Recreate the existing Übernome engine and UI as faithfully as practical, then extract the timing and pattern logic into a portable engine that can serve Übergate, Übertap, and a MIDI sequencer. The first audience is the composer at work in Cubase. The plugin versions should earn their place in a cue or a practice session.

The engine calculates **when events happen and where each lane is in its cycle**. The metronome plays a click, the gate shapes audio gain, the delay places echoes, and the sequencer emits MIDI notes. A rhythm authored once should be reusable across those applications wherever its features carry over.

## Übernome VST3

Übernome is an advanced metronome and practice tool for tuplets, polyrhythms, polymeters, tempo changes, and metric modulation. The VST3 goal includes the familiar editor and playback experience, with the recently redesigned **Simple, Advanced, and Bonkers** modes and searchable, categorised Example Études. A useful early checkpoint is loading a saved pattern and hearing it in sync with a cue. The port target extends to the existing UI and editing workflows.

- **Streams.** Bring across the existing four-stream model, including mute, solo, gain, pan, pitch (±12 semitones), swing, and offsets. Preserve accents, rhythm definitions, and independent cycle lengths. Preserve training controls such as reveal, fade, and downbeats-only.
- **Arrangements.** Preserve the existing timeline, tempo events, ramps, metric modulation, and loops where practical. Preserve beat and bar position, notation, and the corresponding playhead. Example Études should provide a familiar way to compare web and plugin playback.
- **Host sync.** Follow the Cubase transport and project tempo when slaved to the host. Starting in the middle of a cue should pick up each lane in phase. Recognise seeks and loop wraps so the click resumes at the expected musical position.
- **Tempo design and roadmap.** Prior decisions include Tap Tempo and a 10–800 BPM master range, plus absolute and relative timeline events. Relative ratios apply to the preceding tempo. A chain such as 100 → 2:3 (150) → 4:5 (125) → 5:4 (100) is a useful parity example. Nested tuplets, irrational meters, independent stream tempo and polytempo, and transport meter controls are backlog items. Preserve room for them in the pattern model.
- **Clock ownership.** Decide how a host-synced plugin handles an imported arrangement with its own absolute tempo, ramps, or meter changes. The port should make it clear which clock governs playback. A self-clocked mode is an option to evaluate for practice and existing exercises.

## Portable rhythm engine

| Part | Responsibility |
|---|---|
| Pattern and arrangement | Store subdivisions, tuplets, accents, rests, offsets, swing, lane cycles, and relevant tempo and meter events in musical units. Preserve exact ratios where useful. |
| Timing | Given a position and span, find the events in that span and determine lane phase. Use one timing model for forward playback and for locating directly into the middle of a pattern. |
| Host adapter | Read transport, tempo, musical position, and loop state. Translate rhythmic events into sample offsets for plugin processing and handle transport discontinuities. |
| Application | Interpret events as clicks, gate openings, delay taps, or MIDI notes. Own parameters, audio or MIDI processing, and the meaning of effect-specific preset data. |
| UI and notation | Display the same rhythm the engine schedules. Reuse notation conversion and rendering where practical. Keep the timing engine independent of the editor and drawing code. |

**Reuse to investigate.** Review the existing repository for pure timing functions and any code that can enumerate events without playing a sound. Pattern JSON, known-good timing tests, the Example Études, and notation conversion are strong candidates for reuse or porting. Browser playback is tied to a different runtime and clock. Verify code boundaries before choosing what to lift directly. Compare the port against existing exercises, including a straightforward meter, tuplets, independent lane cycles, offsets, swing, and a relative tempo chain.

**Timing checks.** Use the same pattern to compare clicks, gate edges, echo positions, and outgoing MIDI. Check that results hold across audio block sizes and sample rates, especially at a block boundary, tempo change, loop wrap, or seek. Keep DSP and event dispatch suitable for the audio callback. Übertap also needs to express tap offsets from source audio and manual tap placement on a live grid. Those consume the shared timing vocabulary and require their own audio behavior.

## Shared performance behavior

Übergate and Übertap each have a working bank of **16 performance slots**. A slot holds a loaded saved preset ready for MIDI-note recall. The working count can grow after use. Each slot specifies a recall mode.

| Mode | Timing on recall |
|---|---|
| **Start Over** | Begin the new pattern from step one at the recall point. |
| **Continue** | Find the position each lane would have reached against the DAW timeline and pick up there. |

Preset recall and Manual Trigger use distinct assignable notes **on the same MIDI channel**. Übertap adds a separate Clear Delay Buffer note on that channel. This lets a single MIDI track perform changes and triggers above a sustained source. Exact handling of simultaneous commands and the interaction between manual and sequenced playback are open design points.

## Übergate — playable rhythmic gate

Feed it sustained guitar, a pad, strings, or a large orchestral swell. Run the host-synced sequencer or play the gate directly. The rhythm editor should make tuplets, polyrhythms, polymeters, and tempo ratios easy to compose and perform.

- **Articulation.** Mix takes the effect from subtle tremolo to hard staccato. Attack and Release shape the edges. Each active step has a gate length expressed as a percentage of its subdivision. Global Length scales the individual values together.
- **Adjacent steps.** Consecutive full-length active steps produce one continuous opening. Shortening to around 95% is an audition starting point for rearticulation. The actual dip depends on tempo, subdivision, and release time.
- **MIDI and automation.** Expose practical controls to host automation and MIDI CC. MIDI Learn is desirable. The Manual Trigger note opens the gate on note-on and releases on note-off, using the current envelope. How overlapping lanes combine remains open. Union and coincidence are ideas to audition.
- **Visual direction.** Follow the Übernome UI family. The mockups use a smoked-glass sequencer, segmented amber steps, distinct lane colours, green tempo and position readouts, and tactile preset buttons inspired by 1980s hi-fi and digital dashboards. Show shortened gates and joined openings in the display. Global Length reads as a percentage.
- **Later exploration.** An Übernome-style notation view for the rhythm. A stretch goal is MIDI rhythm capture, with a first pass recording one loop, snapping onsets to the chosen grid, and using held durations to populate step lengths.

**Beethoven Djent.** Send a sustained low-brass and string swell through the gate. Short openings give it the attack pattern and adjacent full steps let the orchestra bloom at the peak. The same workflow works on a held distorted guitar chord. Gatekeeper, ShaperBox, and Cubase MidiGate are reference points for auditioning the workflow. The design emphasis is on composing and switching explicit multi-lane rhythms, then controlling the articulation of the whole pattern.

## Übertap — playable rhythmic multi-tap delay

Use the same rhythmic model to place echoes. Different lanes can use different subdivisions and tempo ratios, and taps can form stereo answers to one source. Start by listening to the programmed pattern with Regen at zero, then audition how feedback changes the result.

- **Sound.** Regen, Mix, and HF Roll-Off are core controls. Putting the roll-off inside the feedback loop is a starting design so successive repeats can darken. Explore modulation. Stereo placement is a major design decision. Per-tap pan, lane pan, and global wet width are candidates, alongside tap level.
- **Manual Trigger.** One press plays **one tap** from the current delay buffer on the active grid, using the current Regen, HF Roll-Off, and other delay settings. This is how you finger-drum the buffer. Quantisation and the exact buffer read behavior need to be defined in the prototype.
- **Clear Delay Buffer.** An assignable command note clears queued taps and feedback tails, including tails carried across a switch. The current pattern and its timing stay active. Audition a tiny wet fade to avoid audible clicks.
- **Pitch manipulation is a stretch goal.** Explore a fixed shift on the wet output, cumulative shifting inside the feedback loop, or separate intervals per tap. Check rhythmic precision and sound quality on both short attacks and sustained chords.

| Transition mode | What happens to audio already in the delay |
|---|---|
| **Cut** | The previous echoes stop on recall. |
| **Spillover** | Previous echoes keep their original rhythm while decaying. New audio enters the new pattern. |
| **Spill Under** | Previous audio continues regenerating on the **new** pattern’s rhythm until it decays. The switch does not restart the decay. |

The transition mode can work with either Start Over or Continue. Prototype Spill Under with a chord ringing in feedback, no new input, and a switch from straight eighths to quintuplets. Decide by ear how tap pan and other settings carry across the handoff. Timeless 3 is a reference for custom taps, stereo placement, and feedback controls.

**Instant djent.** Clear Delay Buffer, play one palm-muted guitar chonk, finger-drum the Manual Trigger note in an odd rhythm, then clear and play a different chonk. Each press gives you one tap on the grid.

## MIDI sequencer — drive an external instrument

Use the same rhythmic engine to emit MIDI note events to an external drum plugin or other instrument. A lane can supply a drum voice and the rhythm can define its hits, rests, and accents. Pitch, velocity, and note duration belong to the sequencer’s interpretation of the pattern. Audition a simple use case with straight kick and snare against a tuplet hi-hat lane.

The first host feasibility check is routing outgoing MIDI from the VST3 to a separate instrument in the target Cubase setup. Check note-on and note-off handling when transport stops, seeks, or loops. Pattern mapping, live MIDI output, and MIDI file export are related roadmap items. Format and routing details are open.

## First development checkpoints

1. After Ubersub, port a representative Übernome pattern and run it in Cubase. Test tempo changes, locating mid-cue, and looping.
2. Recreate editing, stream controls, arrangement playback, notation, and the existing UI in the VST3. Use representative études to check parity with the web version.
3. Extract portable pattern and timing code as the boundaries become clear. Verify that the extracted engine still drives the metronome correctly.
4. Put the shared timing to work in an orchestral gate, a buffered manual tap with Spill Under, and an external drum instrument. Use those prototypes to settle the application-specific DSP and MIDI choices.
