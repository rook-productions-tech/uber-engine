// Host probe model: the test pattern, the block record and its log line, and
// the log file. Golden values are derived by hand in the comments, at
// sampleRate 48000: P = llround (48000 / 2) = 24000, length = 24000 / 2 = 12000,
// pitch for k = floor-mod (k, 4) in {60, 62, 64, 65}.
#include "../test.h"
#include "host_probe/probe_log.h"
#include "host_probe/probe_model.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <system_error>

using namespace UberHostProbe;

namespace {

PatternOut run (TestPattern& pattern, std::int64_t s0, std::int32_t numSamples, bool playing,
                StopNoteOff rule = StopNoteOff::InStopBlock)
{
    PatternOut out {};
    pattern.process (PatternBlock {s0, numSamples, playing}, rule, out);
    return out;
}

bool isEvent (const ProbeEvent& e, std::uint16_t type, std::int32_t offset, std::int16_t pitch)
{
    return e.type == type && e.sampleOffset == offset && e.pitch == pitch && e.channel == 0 && e.bus == 0;
}

// Tab count of a log line: every line has as many tabs as the header.
std::size_t tabs (const std::string& line)
{
    std::size_t n = 0;
    for (char c : line)
        n += c == '\t' ? 1 : 0;
    return n;
}

TestPattern pattern48k ()
{
    TestPattern pattern;
    pattern.setup (48000.0);
    return pattern;
}

} // namespace

TEST (pattern_period_and_length)
{
    TestPattern pattern = pattern48k ();
    CHECK (pattern.period () == 24000);
    CHECK (pattern.length () == 12000);
}

TEST (pattern_note_on_inside_block)
{
    // Block [23990, 24054): k = 1 at 24000, offset 24000 - 23990 = 10, pitch 62.
    TestPattern pattern = pattern48k ();
    const PatternOut out = run (pattern, 23990, 64, true);
    CHECK (out.count == 1);
    CHECK (isEvent (out.events[0], kEventNoteOn, 10, 62));
    CHECK_NEAR (out.events[0].velocity, 100.0 / 127.0, 1e-7);
}

TEST (pattern_note_off_after_length)
{
    // The note at 24000 ends at 24000 + 12000 = 36000. Contiguous blocks
    // [23990, 24054), [24054, 35990) (no grid point, no note-off), then
    // [35990, 36054): note-off at 36000 - 35990 = 10, pitch 62.
    TestPattern pattern = pattern48k ();
    run (pattern, 23990, 64, true);
    const PatternOut middle = run (pattern, 24054, 11936, true);
    CHECK (middle.count == 0);
    const PatternOut out = run (pattern, 35990, 64, true);
    CHECK (out.count == 1);
    CHECK (isEvent (out.events[0], kEventNoteOff, 10, 62));
}

TEST (pattern_note_on_at_block_start)
{
    // Block [48000, 48064): k = 2 at 48000, offset 0, pitch 64.
    TestPattern pattern = pattern48k ();
    const PatternOut out = run (pattern, 48000, 64, true);
    CHECK (out.count == 1);
    CHECK (isEvent (out.events[0], kEventNoteOn, 0, 64));
}

TEST (pattern_negative_positions)
{
    // Pre-roll: block [-24010, -23946): k = -1 at -24000, offset 10,
    // floor-mod (-1, 4) = 3, pitch 65.
    TestPattern pattern = pattern48k ();
    const PatternOut out = run (pattern, -24010, 64, true);
    CHECK (out.count == 1);
    CHECK (isEvent (out.events[0], kEventNoteOn, 10, 65));
}

TEST (pattern_jump_ends_sounding_note_first)
{
    // Pitch 62 sounds from 24000. The next block starts at 47990, not at
    // 24054: note-off at 0 (pitch 62), then k = 2 at 48000, offset 10, pitch 64.
    TestPattern pattern = pattern48k ();
    run (pattern, 23990, 64, true);
    const PatternOut out = run (pattern, 47990, 64, true);
    CHECK (out.count == 2);
    CHECK (isEvent (out.events[0], kEventNoteOff, 0, 62));
    CHECK (isEvent (out.events[1], kEventNoteOn, 10, 64));
}

TEST (pattern_stop_in_stop_block)
{
    // Stop while pitch 62 sounds: note-off at offset 0 of the first stopped
    // block, nothing after.
    TestPattern pattern = pattern48k ();
    run (pattern, 23990, 64, true);
    const PatternOut first = run (pattern, 24054, 256, false, StopNoteOff::InStopBlock);
    CHECK (first.count == 1);
    CHECK (isEvent (first.events[0], kEventNoteOff, 0, 62));
    const PatternOut second = run (pattern, 24054, 256, false, StopNoteOff::InStopBlock);
    CHECK (second.count == 0);
}

TEST (pattern_stop_late)
{
    // Note-off P = 24000 samples after the first stopped sample. With
    // 256-sample blocks: 24000 = 93 × 256 + 192, so stopped block 93
    // (0-based) at offset 192, and no other event.
    TestPattern pattern = pattern48k ();
    run (pattern, 23990, 64, true);
    int events = 0;
    for (int i = 0; i < 200; ++i)
    {
        const PatternOut out = run (pattern, 24054, 256, false, StopNoteOff::Late);
        events += static_cast<int> (out.count);
        if (i == 93)
        {
            CHECK (out.count == 1);
            CHECK (isEvent (out.events[0], kEventNoteOff, 192, 62));
        }
    }
    CHECK (events == 1);
}

TEST (pattern_stop_never)
{
    // No note-off in 10 s of stopped blocks: 48000 × 10 / 256 = 1875 blocks.
    TestPattern pattern = pattern48k ();
    run (pattern, 23990, 64, true);
    int events = 0;
    for (int i = 0; i < 1875; ++i)
        events += static_cast<int> (run (pattern, 24054, 256, false, StopNoteOff::Never).count);
    CHECK (events == 0);
}

TEST (append_event_counts_drops_past_32)
{
    // 40 appends: 32 stored (offsets 0 to 31), 8 counted as dropped.
    ProbeBlock block {};
    int stored = 0;
    for (int i = 0; i < 40; ++i)
    {
        ProbeEvent e {};
        e.sampleOffset = i;
        if (appendEvent (block, e))
            ++stored;
    }
    CHECK (stored == 32);
    CHECK (block.inputEventCount == 32);
    CHECK (block.inputEventsDropped == 8);
    CHECK (block.inputEvents[31].sampleOffset == 31);
}

TEST (format_block_line)
{
    // A hand-filled record and its line, written out by hand.
    ProbeBlock b {};
    b.version = kProbeBlockVersion;
    b.sequence = 7;
    b.blocksDroppedBefore = 2;
    b.setProcessingCalls = 1;
    b.hasContext = 1;
    b.processMode = 0;        // realtime
    b.symbolicSampleSize = 0; // 32
    b.numSamples = 64;
    b.state = kStatePlaying | kStateProjectTimeMusicValid | kStateTempoValid; // 0x2 | 0x200 | 0x400
    b.sampleRate = 48000.0;
    b.projectTimeSamples = 23990;
    b.continousTimeSamples = 23990;
    b.systemTime = 123456789;
    b.projectTimeMusic = 0.5;
    b.barPositionMusic = 0.0;
    b.cycleStartMusic = 0.0;
    b.cycleEndMusic = 16.0;
    b.tempo = 120.0;
    b.timeSigNumerator = 4;
    b.timeSigDenominator = 4;
    b.samplesToNextClock = 0;
    b.mainInPeak = 0.25;
    b.auxInPeak = 0.0;
    ProbeEvent in {};
    in.type = kEventNoteOn;
    in.flags = 1;
    in.bus = 0;
    in.sampleOffset = 10;
    in.channel = 0;
    in.pitch = 62;
    in.velocity = 0.5f;
    in.ppqPosition = 0.5;
    appendEvent (b, in);
    b.outputEventCount = 1;
    b.outputEvents[0] = ProbeEvent {};
    b.outputEvents[0].type = kEventNoteOn;
    b.outputEvents[0].sampleOffset = 10;
    b.outputEvents[0].pitch = 62;
    b.outputEvents[0].velocity = 0.75f;
    b.outputList = 1;
    b.outputAddsFailed = 0;

    const std::string expected =
        "7\t2\t1\t1\trealtime\t32\t64\t0x00000602\tPlaying|ProjectTimeMusicValid|TempoValid\t48000\t23990\t"
        "23990\t123456789\t0.5\t0\t0\t16\t120\t4\t4\t0\t0.25\t0\t1\t0\t"
        "on@10 bus=0 ch=0 pitch=62 vel=0.5 ppq=0.5 flags=0x0001\t1\t0\t1\t0\t"
        "on@10 bus=0 ch=0 pitch=62 vel=0.75 ppq=0 flags=0x0000";
    const std::string line = formatBlock (b);
    CHECK (line == expected);
    if (line != expected)
        std::fprintf (stderr, "  got:      %s\n  expected: %s\n", line.c_str (), expected.c_str ());
    CHECK (tabs (line) == tabs (formatHeader ()));
}

TEST (format_block_line_without_context)
{
    // No ProcessContext: the 14 context columns (state to
    // samples_to_next_clock) are "-", and the peaks keep their place after
    // them. Offline, 512 samples, an effect block with peaks 0.5 and 0.25,
    // no events, no output list.
    ProbeBlock b {};
    b.version = kProbeBlockVersion;
    b.sequence = 3;
    b.blocksDroppedBefore = 0;
    b.setProcessingCalls = 2;
    b.hasContext = 0;
    b.processMode = 2;        // offline
    b.symbolicSampleSize = 0; // 32
    b.numSamples = 512;
    b.mainInPeak = 0.5;
    b.auxInPeak = 0.25;
    b.outputList = 0;

    const std::string expected = "3\t0\t2\t0\toffline\t32\t512\t"
                                 "-\t-\t-\t-\t-\t-\t-\t-\t-\t-\t-\t-\t-\t-\t"
                                 "0.5\t0.25\t0\t0\t-\t0\t0\t0\t0\t-";
    const std::string line = formatBlock (b);
    CHECK (line == expected);
    if (line != expected)
        std::fprintf (stderr, "  got:      %s\n  expected: %s\n", line.c_str (), expected.c_str ());
    CHECK (tabs (line) == tabs (formatHeader ()));
}

TEST (probe_log_writes_lines_lazily)
{
    // A header and two lines into a temp subfolder; the file exists only
    // after the first line; read back, compared, then the folder is removed.
    std::error_code error;
    const std::filesystem::path root = std::filesystem::temp_directory_path (error) / "uber_probe_tests_log";
    std::filesystem::remove_all (root, error);
    const std::filesystem::path dir = root / "nested";
    {
        ProbeLog log (dir, "probe.tsv");
        CHECK (!std::filesystem::exists (log.path ()));
        CHECK (log.writeLine (formatHeader ()));
        CHECK (std::filesystem::exists (log.path ()));
        CHECK (log.writeLine ("a\tb"));
        CHECK (log.writeLine ("c\td"));
        log.close ();
        CHECK (!log.isOpen ());
    }
    std::ifstream file (dir / "probe.tsv", std::ios::binary);
    std::stringstream contents;
    contents << file.rdbuf ();
    file.close ();
    CHECK (contents.str () == formatHeader () + "\na\tb\nc\td\n");
    std::filesystem::remove_all (root, error);
    CHECK (!std::filesystem::exists (root));
}
