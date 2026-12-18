# Host probe

The host probe is the M0 tool that records what Cubase gives a VST3 plug-in, block by block (PLAN §17 M0, §7.1, §7.5). It is one bundle, `UberHostProbe.vst3`, with two classes:

| Class | Category | Buses | Audio out |
|---|---|---|---|
| Über Probe Instrument | `Instrument` | stereo out, MIDI in (16 channels), MIDI out (16 channels) | silence |
| Über Probe Effect | `Fx` | stereo in, stereo side-chain (aux, inactive until routed), stereo out, MIDI in (16 channels) | the main input, unchanged |

Both record every `process` call. Only the instrument emits notes: the test pattern below, on its MIDI output. Neither has an editor or saved state; a project reopens with the parameter at its default.

Findings go to `docs/HOST-NOTES.md` after Reuben has run the checklist below. If Cubase does not call `process`, or does not deliver note events, while the transport is stopped, for either shape, the M0 report says so and D25 goes back to Reuben before M6 or M7 builds the internal clock (PLAN §7.5).

## Inserting each shape

- **Instrument:** add an Instrument track (or a rack instrument) with Über Probe Instrument. Its MIDI input is the track's MIDI input. Its MIDI output appears as a MIDI input source for other tracks (for example "Über Probe Instrument – MIDI Out").
- **Effect:** insert Über Probe Effect on an audio track. It also has a MIDI input, which Cubase lists as a MIDI output destination for MIDI tracks. Its side-chain input is enabled with the side-chain button in the plug-in window's header and is then fed from a send or a track's side-chain routing.

## The test pattern (instrument)

While `kPlaying` is set, the instrument emits a note-on at every project sample `k × P`, with `P = llround(sampleRate / 2)`: a quarter note at 120 BPM, whatever the project tempo. Each note lasts `P / 2` samples (integer division). Pitches go 60, 62, 64, 65 for `k mod 4` (floor modulo, so negative pre-roll positions continue the cycle). Channel 0 (MIDI channel 1), velocity 100/127. At 48 kHz: `P` = 24000 and a note lasts 12000 samples; note-ons fall at 0, 0.5 s, 1 s, ... of project time.

- A note-off comes before a note-on at the same offset.
- A playing block that does not continue the previous playing block (`projectTimeSamples` is not the previous one plus its `numSamples`: a seek, a cycle wrap, a restart elsewhere) ends a sounding note with a note-off at offset 0 first.
- When the transport stops while a note sounds, the **Stop note-off** parameter decides what happens.

The `out_events` column logs every event the instrument emitted, with its sample offset, so recorded positions can be compared with emitted ones. `out_list` and `out_failed` say whether those events reached the host: an event in `out_events` was delivered only when `out_list` is `1` and `out_failed` is `0`.

## The Stop note-off parameter

One list parameter (ID 0), in Cubase's generic editor or the automation list:

| Value | What the instrument does when the transport stops with a note sounding |
|---|---|
| In stop block (default) | Note-off at offset 0 of the first stopped block |
| Late | Note-off `P` samples after the first stopped sample (0.5 s at 48 kHz), counted over the stopped blocks, so it is sent after the transport has stopped |
| Never | No note-off: the note is left sounding and forgotten |

The effect has the parameter too, but emits nothing.

## The log

Each instance writes its own file:

```
~/Library/Logs/UberEngine/HostProbe/<shape>-<YYYYMMDD-HHMMSS>-<pid>-<n>.tsv
```

`<shape>` is `instrument` or `effect`, the time is when the instance wrote its first line (local time), `<pid>` is the host process and `<n>` counts the probe logs of that process. The file is made at the first line, so an instance that never processes or activates (a plug-in scan) leaves no file. If `HOME` is unset, the folder is under the system temporary folder. The build's validator runs leave no files. The log is written by the controller on the main thread from the blocks the processor sends through the data exchange (`dispatchOnBackgroundThread = false`); nothing is written in `process`.

The first line is the header. Lines starting with `#` are lifecycle calls on the main thread:

- `# setupProcessing` with `process_mode`, `sample_size`, `max_samples_per_block` and `sample_rate`;
- `# setActive` with `1` (activated) or `0` (deactivated).

The `#` lines and the block lines reach the controller by two separate routes (`#` lines as messages, blocks through the data-exchange queue), so they can be out of order against each other: for example `# setActive 0` can appear above the last blocks processed before the deactivation. Order the blocks by `seq`, and read a `#` line as "about here", not as an exact point in the block timeline.

Every other line is one `process` call, tab-separated:

| Column | Meaning |
|---|---|
| `seq` | Number of this `process` call in this instance, from 1. A gap in `seq` is blocks that were not logged; the next logged line's `dropped_before` counts them. |
| `dropped_before` | Blocks not logged since the previous logged one, because the data-exchange queue (512 blocks) was full. |
| `set_processing_calls` | How many times `setProcessing` has been called so far. |
| `has_context` | `1` when `ProcessData::processContext` was given, `0` when not (the 14 context columns are then `-`). |
| `process_mode` | `realtime`, `prefetch` (Cubase's ASIO-Guard is expected to show as this) or `offline` (export). |
| `sample_size` | `32` or `64` bit samples (the probe accepts only 32). |
| `num_samples` | Block length. |
| `state` | `ProcessContext::state` as `0x%08x`. |
| `state_flags` | The same, as names: `Playing`, `CycleActive`, `Recording`, `SystemTimeValid`, `ProjectTimeMusicValid`, `TempoValid`, `BarPositionValid`, `CycleValid`, `TimeSigValid`, `SmpteValid`, `ClockValid`, `ContTimeValid`, `ChordValid`; `-` when none. |
| `sample_rate` | `ProcessContext::sampleRate`. |
| `project_time_samples` | `projectTimeSamples`: the block's first sample on the project timeline. |
| `continuous_time_samples` | `continousTimeSamples` (valid with `ContTimeValid`). |
| `system_time` | `systemTime` in nanoseconds (valid with `SystemTimeValid`). |
| `project_time_music` | `projectTimeMusic` in quarter notes (valid with `ProjectTimeMusicValid`). |
| `bar_position_music` | `barPositionMusic`: the last bar start in quarter notes (valid with `BarPositionValid`). |
| `cycle_start_music`, `cycle_end_music` | The cycle (locators) in quarter notes (valid with `CycleValid`). |
| `tempo` | BPM (valid with `TempoValid`). |
| `time_sig_numerator`, `time_sig_denominator` | Valid with `TimeSigValid`. |
| `samples_to_next_clock` | MIDI clock (valid with `ClockValid`). |
| `main_in_peak`, `aux_in_peak` | Effect: the block's peak of the main input and of the side-chain input (0 for the instrument). |
| `in_count`, `in_dropped` | Input events stored (up to 32) and events past 32 that were only counted. |
| `in_events` | The input events, `; `-separated, each `<type>@<sampleOffset> bus=<b> ch=<c> pitch=<p> vel=<v> ppq=<ppqPosition> flags=0x<flags>`; `-` when none. Types: `on`, `off`, `polypressure` (vel holds the pressure), `data`, `noteexpvalue`, `noteexptext`, `noteexpint`, `chord`, `scale`, `midiccout`. `ch` and `pitch` are -1 for events without them. `flags=0x0001` is `kIsLive`. |
| `out_count`, `out_dropped` | Events the instrument emitted (up to 8 stored per block) and events past 8 that were only counted. |
| `out_list` | `1` when the host gave the block an output event list (`ProcessData::outputEvents`), `0` when not. With `0`, none of the block's `out_events` reached the host. The effect has no event output, so it is expected to show `0`. |
| `out_failed` | Emitted events the host's output list refused (`addEvent` did not return `kResultOk`). |
| `out_events` | The emitted events, in the same form as `in_events`. |

Doubles are written with `%.17g`, so values round-trip exactly. To read a log in a terminal: `column -t -s $'\t' < file.tsv | less -S`, or `cut -f1,7-11 file.tsv` for the timeline columns.

## M0 checklist (Reuben, in Cubase)

The items of the PLAN §17 M0 row, one step each. Unless a step says otherwise: 48 kHz project, 120 BPM, 4/4, Stop note-off at *In stop block*. "Small block size" means the audio device's buffer at 64 samples or below, "large" at 1024 or above; `num_samples` in the log shows the block sizes the plug-in actually got, and `process_mode` whether ASIO-Guard was in use. Note the log file of each instance as it appears. If a step's lines show a non-zero `dropped_before` (or a gap in `seq`) where the step reads its data, lines were lost: run the step again, and say so in the notes if it keeps happening.

1. **Load all four classes.** Load Über Empty Instrument and Über Probe Instrument on instrument tracks, Über Empty Effect and Über Probe Effect as inserts on an audio track. Each loads without an error and the two probe shapes each start a log.
2. **Instrument MIDI output routed to another track.** Set a MIDI track's input to the probe instrument's MIDI output, monitor it into any instrument, and play: the pattern (60, 62, 64, 65, a note every half second at 48 kHz) is heard and shown on the MIDI track's input meter.
3. **MIDI input reaching an instrument that also outputs MIDI, and an effect on an audio track.** Play notes into the probe instrument's track (keyboard or a MIDI part) while its MIDI output is routed as in step 2: the `in_events` column shows the notes while `out_events` keeps the pattern. Then route a MIDI track's output to the probe effect's MIDI input on the audio track: the effect's log shows the notes in `in_events`.
4. **Note-on sample offsets as delivered, at small and large block sizes.** Play a MIDI part with notes on known positions (for example every quarter at 120 BPM) into the probe instrument, first at a small then at a large block size. In the log, each note's block `project_time_samples` plus its `sampleOffset` is the note's sample position; note it for both block sizes.
5. **What each shape receives while the transport is stopped (D25, PLAN §7.5).** With the transport stopped, play a few notes on the keyboard into the probe instrument and into the probe effect (the audio track also receiving audio, for example monitored input or a playing source on another route). For each shape, read from its log: whether lines keep arriving while stopped (`process` is called), whether the notes appear in `in_events` with sample offsets, whether `state_flags` has `TempoValid` with a tempo and `ProjectTimeMusicValid` with a position, and whether the effect's `main_in_peak` is non-zero. A missing `process` call or missing notes for either shape sends D25 back to Reuben.
6. **Note-offs on stop and on seek.** This step asks what Cubase sends a plug-in, not what the probe sends.
   1. **Host note-offs into each shape.** Put a MIDI part with long notes (for example whole notes on bars 1 to 8) on the probe instrument's track, and another on a MIDI track routed to the probe effect's MIDI input. Play, stop the transport in the middle of a note, then play again and click the ruler to seek in the middle of a note. For each shape, at the stop and at the seek, read `in_events` around the stop block (`Playing` gone from `state_flags`) and the seek block (`project_time_samples` jumps): is there a note-off for the sounding note, in which block (the stop or seek block, the one before, a later one) and at which `sampleOffset`, or none? The probe has no MIDI controller mapping, so an all-notes-off sent as CC 123 would not appear: no note-off may mean that Cubase sent CC 123 instead.
   2. **Seek or dropout.** At each seek block, note `continuous_time_samples` against the previous block's `continuous_time_samples` plus its `num_samples`, and whether `ContTimeValid` is set. Equal while `project_time_samples` jumps means Cubase marks a seek this way (PLAN §7.3, seek against dropout).
   3. **The probe's own note-offs.** With the probe instrument's output routed as in step 2, stop the transport while a pattern note sounds (each Stop note-off value once), and seek once while playing. The log shows the probe's note-off in `out_events` with `out_list` `1` and `out_failed` `0`; step 2's MIDI track shows whether the note ended.
7. **Cycle wraps (at a block edge or inside a block), at small and large block sizes.** Turn cycle on with locators on bars 1 to 3 and play through several wraps, first at a small block size, then again at 4096 samples (a wrap inside a block is likelier at large blocks). Find the wrap blocks: `project_time_samples` jumps back to the left locator. For each block size, note whether the jump falls at a block edge or whether one block spans the wrap, and what `CycleActive`, `CycleValid`, `cycle_start_music` and `cycle_end_music` show.
8. **Playing past the right locator with cycle on.** With cycle on, start the transport after the right locator, and once after seeking there while playing. Note whether the transport wraps or plays on.
9. **Pre-roll values.** Turn pre-roll on (for example one bar) and start from bar 3. Note the first blocks' `project_time_samples` and `project_time_music` (negative or earlier positions) and when `Playing` is set.
10. **Tempo-track ramps, at block size 4096.** Set the audio device's buffer to 4096 samples (check that `num_samples` shows 4096), turn the tempo track on with a ramp (for example 120 to 180 BPM over two bars) and play through it from before the ramp to after it. Note how `tempo` changes per block during the ramp (per block, per bar, or in steps). The reading PLAN §7.3 needs for the margin μ is the drift: for each playing block after the first, `project_time_music` minus the value predicted from the previous block, `previous project_time_music + previous num_samples / previous sample_rate × previous tempo / 60`. Note the largest drift during the ramp, in quarter notes. This prints `seq`, `tempo` and the drift for each pair of consecutive playing blocks, with `file.tsv` the instrument's log of this step:

    ```sh
    awk -F'\t' 'NR > 1 && $1 !~ /^#/ { if (ok && $1 == seq + 1 && $4 == 1 && $9 ~ /Playing/) printf "%s\t%s\t%.17g\n", $1, $18, $14 - (ptm + n / sr * bpm / 60); seq = $1; ok = ($4 == 1 && $9 ~ /Playing/); ptm = $14; n = $7; sr = $10; bpm = $18 }' file.tsv
    ```

11. **Offline export.** Export an audio mixdown of a range containing both probes. The logs show `offline` in `process_mode`, the block sizes and the context during export.
12. **A side-chain or insert route for the effect.** Activate the probe effect's side-chain and feed it from another audio track's send (or side-chain routing). `aux_in_peak` follows the side-chain source while `main_in_peak` follows the track. Note the routing steps.
13. **Recording the instrument's MIDI output: the routing.** Record-enable the MIDI track of step 2 and record a few bars. Note the routing steps that work (they go into HOST-NOTES.md for the recording workflow).
14. **Recording: placement against the emitted offsets, at small and large block sizes.** Record at a small and at a large block size. Compare each recorded note's position with its emitted position (its block's `project_time_samples` plus the offset in `out_events`).
15. **Recording: a note-off sent after the transport stops.** Set Stop note-off to *Late*, record, and stop while a note sounds. Note what the recorded part holds for that note (length, missing note-off, or a note-off after the stop).
16. **Recording: a note still sounding at the stop.** Set Stop note-off to *Never*, record, and stop while a note sounds. Note what Cubase records for it.
17. **Recording: note-offs at a seek and across a cycle wrap while cycle recording.** Record with cycle on (cycle recording mode of your choice) through several wraps, and seek once while recording. Note how the recorded notes end at the seek and at each wrap, against the note-offs in `out_events`.
18. **Recording: where pre-roll puts the transport start relative to the recording start.** Record with pre-roll on. Compare the first block with `Playing` set and the first emitted note-on with where the recorded part and its first note begin.

When the checklist is done, the findings, including the routing steps for the recording workflow, go into `docs/HOST-NOTES.md`.
