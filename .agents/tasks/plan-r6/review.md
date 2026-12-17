# Review of docs/PLAN.md (revision 6, pass 1)

**Verdict: APPROVED** (0 HIGH, 0 MEDIUM, 2 NIT).

Compared `docs/PLAN.md` with `.agents/tasks/plan-r6/PLAN-r5.md` (`diff -u`, and a word diff), against `.agents/tasks/plan/reuben-decisions.md` from "Decisions on revision 5, and approval" onward, Reuben's quoted words, and pass-10's `review.json`. There is no earlier review in `plan-r6/`, so this is a fresh pass.

## Brief items

| Item | Result | Where |
|---|---|---|
| Revision 6, approved by Reuben; revision 5 accepted; M0 free to start | Done | Status line, sources bullet, §2.6 M0 row |
| General rule: études don't drive the design; parity is a test tool | Done | §2.1 row 4, §2.6, §6.3 "The end of a pattern" (reason restated on the merits, choice unchanged), §14.2, §16 new house rule, §19 D23 (noted, options left to Reuben) |
| D27 decided on its merits for native patterns | Done as a §2.2 engineering choice Reuben can overturn: a `loop` entry's repeat after a finite conductor loop restarts every stream. The reasons are about native patterns (explicit loop = request for restarts; D23 gives authors who want run-on a way to ask; identical traversals; one restart state per compile). Removed from §19; every "D27's interim" reference is gone (§4.1, §6.3, §6.8, §9.1, §10.4, §14.3, §14.4, §21.3 A20) | §2.2, §6.3 |
| D28 as resolved in "D28 resolved" | Done. Transport start: flush, run ends, pattern starts on the host clock as a press at the start sample would (§7.3 Start row, §7.5, §13.2 "Lining up"). Transport stop: carry on, no flush, presented as the decided default open to revision after M7, with revision 4's stop kept behind an internal switch for comparison. Re-anchor removed; the first D28 answer marked superseded (§2.6) | §2.6, §7.3, §7.4, §7.5, §17 M6/M7, §19 D28 |
| D29 interim choices accepted | Done: `nominalBpm` before any tempo, tempo held from the press, last tempo kept for the processor's lifetime and not saved in state. Removed from §19; M0 still probes `kTempoValid` while stopped | §7.2, §7.5, §2.6 |
| Übergate 2 streams plus the conductor | Done; "whether the conductor counts" removed from D3; §10.1 no longer says the 7 three-stream études are at risk; §1 lists more than 2 as out of scope until revised; D3 keeps the after-trial revision and the Atmos remark | §1, §10.1, §13.3, §19 D3 |
| Recording the sequencer's MIDI output | Done: §13.2 "Recording the output" (routing, clean-to-record rules, lining up, fake-recorder tests, help and docs); M0 probe items and a test note pattern on the probe's event output; M7 audition records a take; §14.4, §14.5, §14.8 tests and checklist; M11 help and README; new §18 risk; D14 notes file export stays open | §13.2, §14, §17, §18, §19 D14 |
| Pass-10 NIT 1 | Closed: "in the block that holds the press (or the stop sample under carry on, below), `s0 = −offset` … so `sInt` is 0 exactly at the press; each later block's `s0` is the previous one plus its `numSamples`", and `h0` is now written from the block's `s0`. With `s0 = −offset`, the press sample maps to `h = hStart`, which is correct | §7.5 "The clock" |
| No open decision settled | Held. D8–D26 untouched except D3 (narrowed per Reuben), D14 and D23 (notes only, options unchanged). New D28 sub-questions (input quantise at the restart; after M7, carry on vs stop and the note-offs at the stop) are listed open, with the plan's reading labelled as a reading | §19 |

## Findings

### 1. NIT: summaries of D28's open part are narrower than §19 D28

**Where.** §2.5 D25 row ("both decided in revision 6 except D28's Continue while stopped"), §2.6 D28 row ("What Continue means while stopped is not part of the resolution and stays open"), §19 intro ("resolved except Continue while stopped and the points to revisit after trial") and §21.4's closing paragraph ("D28 is resolved except for Continue while stopped").

**Problem.** §19 D28 lists three open items: Continue while stopped, whether input quantise rounds the restart at a transport start, and the after-M7 points (carry on vs stop; whether the sequencer's notes keep ending at the stop). The summaries name only the first, or the first and the trial points. A reader of §2.6 alone would think input quantise at the restart is settled.

**Fix.** Use one phrase everywhere, for example: "D28 stays open on what Continue means while stopped, whether input quantise rounds the restart at a transport start, and, after the M7 trial, the stop behaviour and the note-offs at the stop (§19 D28)". In §2.6's D28 row replace the last sentence with that phrase.

### 2. NIT: "first attack at the start sample" and "starts where the transport started" ignore the guard

**Where.** §14.4 ("the transport starting during a pattern on the internal clock (one flush at the start sample, then the pattern from step one under Restart, with its first attack at the start sample …)"), §13.2 "Lining up", §14.8 and §17 M7 ("starts where the transport started").

**Problem.** §6.6 keeps the rebased guard index across this restart, so if the last internal-clock event of a stream fell less than 20 ms before the transport start, that stream's step-one attack at the start sample is dropped (the same §14.4 paragraph requires the 19 ms case to be dropped). The two statements conflict for that case, and a test written from the first one would fail on it.

**Fix.** In §14.4 add "(unless the stream's last internal-clock event fell within `guardSamples` before it, when the guard drops it, the 19 ms case)", and in §13.2 "Lining up" add "apart from a first attack the 20 ms guard drops (§6.6)". If Reuben would rather the downbeat always sound, that is a separate choice (clearing the guard index at this restart) and should go to D28, not be made here.

## Verified assumptions

- Pass-10 `review.json` has exactly one finding, NIT 1 on §7.5's press-block `s0`; §7.5 now states it with the reviewer's wording.
- §6.6 guard text covers both §7.5 handovers: carry on at a stop, and the restart at a start "after a flush" with the rebased index kept; a pattern switch also keeps the index, so treating the restart "like a new trigger" is consistent with the existing rule.
- §7.4 flush rules carry the stop exception (no flush under carry on; the sequencer ends sounding notes), and §2.2's new row records that as an overturnable choice, with its revisit in §19 D28.
- §6.3 and §9.1 now describe a `loop` entry's repeat as a restart of every stream (Δ = 0), matching §2.2 and §10.4.
- §13.3 capacity reasoning still holds: Übergate's `streamLimit` is 3 with the conductor; §21.3 A44 refers to "Übergate's lanes" without a number.
- §10.1: with 2 streams plus the conductor (3 in total), only the 2 four-stream études are left out, as stated; §20's histogram is unchanged.
- §17 M0 still probes `kTempoValid` and `projectTimeMusic` while stopped, so D29's acceptance did not drop the probe.
- D29 "kept for the processor's lifetime" matches the decisions file; "not saved in the component state" follows from it.
- The earlier D28 reading (re-anchor on start) is superseded in the decisions file and removed from the plan except in history (§22.2).

## Unverified or wrong assumptions

- §2.2's reason "Cubase stops recording at the stop, so a note-off sent later may never reach the recorded part" is not verified; the plan hedges it ("may") and sends it to the M0 probe, which is enough.
- How Cubase records an instrument's MIDI output (placement, pre-roll, the stop case) is unverified by design and correctly made an M0 probe item and a §18 risk.
