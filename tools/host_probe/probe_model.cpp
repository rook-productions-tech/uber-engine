#include "probe_model.h"

#include <cinttypes>
#include <cmath>
#include <cstdarg>
#include <cstdio>

namespace UberHostProbe {

namespace {

// printf into a std::string (main thread only: the log is formatted in the
// controller, never in process).
void appendf (std::string& out, const char* format, ...)
{
    char buffer[256];
    va_list args;
    va_start (args, format);
    const int written = std::vsnprintf (buffer, sizeof (buffer), format, args);
    va_end (args);
    if (written > 0)
        out.append (buffer, static_cast<std::size_t> (written) < sizeof (buffer)
                                ? static_cast<std::size_t> (written)
                                : sizeof (buffer) - 1);
}

void appendDouble (std::string& out, double value)
{
    appendf (out, "%.17g", value);
}

const char* processModeName (std::int32_t mode)
{
    switch (mode)
    {
        case 0: return "realtime";
        case 1: return "prefetch";
        case 2: return "offline";
        default: return nullptr;
    }
}

const char* eventTypeName (std::uint16_t type)
{
    switch (type)
    {
        case 0: return "on";
        case 1: return "off";
        case 2: return "data";
        case 3: return "polypressure";
        case 4: return "noteexpvalue";
        case 5: return "noteexptext";
        case 6: return "chord";
        case 7: return "scale";
        case 8: return "noteexpint";
        case 65535: return "midiccout";
        default: return nullptr;
    }
}

struct FlagName
{
    std::uint32_t flag;
    const char* name;
};

const FlagName kStateNames[] = {
    {kStatePlaying, "Playing"},
    {kStateCycleActive, "CycleActive"},
    {kStateRecording, "Recording"},
    {kStateSystemTimeValid, "SystemTimeValid"},
    {kStateProjectTimeMusicValid, "ProjectTimeMusicValid"},
    {kStateTempoValid, "TempoValid"},
    {kStateBarPositionValid, "BarPositionValid"},
    {kStateCycleValid, "CycleValid"},
    {kStateTimeSigValid, "TimeSigValid"},
    {kStateSmpteValid, "SmpteValid"},
    {kStateClockValid, "ClockValid"},
    {kStateContTimeValid, "ContTimeValid"},
    {kStateChordValid, "ChordValid"},
};

void appendStateNames (std::string& out, std::uint32_t state)
{
    bool any = false;
    for (const auto& entry : kStateNames)
    {
        if ((state & entry.flag) == 0)
            continue;
        if (any)
            out += '|';
        out += entry.name;
        any = true;
    }
    if (!any)
        out += '-';
}

void appendEvents (std::string& out, const ProbeEvent* events, std::uint32_t count)
{
    if (count == 0)
    {
        out += '-';
        return;
    }
    for (std::uint32_t i = 0; i < count; ++i)
    {
        const ProbeEvent& e = events[i];
        if (i > 0)
            out += "; ";
        if (const char* name = eventTypeName (e.type))
            out += name;
        else
            appendf (out, "type%u", static_cast<unsigned> (e.type));
        appendf (out, "@%" PRId32 " bus=%" PRId32 " ch=%d pitch=%d vel=%.9g ppq=", e.sampleOffset, e.bus,
                 static_cast<int> (e.channel), static_cast<int> (e.pitch), static_cast<double> (e.velocity));
        appendDouble (out, e.ppqPosition);
        appendf (out, " flags=0x%04x", static_cast<unsigned> (e.flags));
    }
}

std::int64_t floorDiv (std::int64_t a, std::int64_t b)
{
    std::int64_t q = a / b;
    if ((a % b != 0) && ((a < 0) != (b < 0)))
        --q;
    return q;
}

std::int64_t floorMod (std::int64_t a, std::int64_t b)
{
    return a - floorDiv (a, b) * b;
}

constexpr std::int16_t kPitches[4] = {60, 62, 64, 65};
constexpr float kVelocity = 100.0f / 127.0f;

} // namespace

const char* shapeName (Shape shape)
{
    return shape == Shape::Instrument ? "instrument" : "effect";
}

bool appendEvent (ProbeBlock& block, const ProbeEvent& event)
{
    if (block.inputEventCount >= kMaxInputEvents)
    {
        ++block.inputEventsDropped;
        return false;
    }
    block.inputEvents[block.inputEventCount++] = event;
    return true;
}

std::string formatHeader ()
{
    return "seq\tdropped_before\tset_processing_calls\thas_context\tprocess_mode\tsample_size\t"
           "num_samples\tstate\tstate_flags\tsample_rate\tproject_time_samples\t"
           "continuous_time_samples\tsystem_time\tproject_time_music\tbar_position_music\t"
           "cycle_start_music\tcycle_end_music\ttempo\ttime_sig_numerator\ttime_sig_denominator\t"
           "samples_to_next_clock\tmain_in_peak\taux_in_peak\tin_count\tin_dropped\tin_events\t"
           "out_count\tout_dropped\tout_list\tout_failed\tout_events";
}

std::string formatBlock (const ProbeBlock& b)
{
    std::string out;
    out.reserve (512);
    appendf (out, "%" PRIu64 "\t%" PRIu32 "\t%" PRIu32 "\t%" PRId32 "\t", b.sequence, b.blocksDroppedBefore,
             b.setProcessingCalls, b.hasContext);
    if (const char* mode = processModeName (b.processMode))
        out += mode;
    else
        appendf (out, "%" PRId32, b.processMode);
    out += '\t';
    if (b.symbolicSampleSize == 0)
        out += "32";
    else if (b.symbolicSampleSize == 1)
        out += "64";
    else
        appendf (out, "size%" PRId32, b.symbolicSampleSize);
    appendf (out, "\t%" PRId32 "\t", b.numSamples);

    if (b.hasContext)
    {
        appendf (out, "0x%08" PRIx32 "\t", b.state);
        appendStateNames (out, b.state);
        out += '\t';
        appendDouble (out, b.sampleRate);
        appendf (out, "\t%" PRId64 "\t%" PRId64 "\t%" PRId64 "\t", b.projectTimeSamples, b.continousTimeSamples,
                 b.systemTime);
        appendDouble (out, b.projectTimeMusic);
        out += '\t';
        appendDouble (out, b.barPositionMusic);
        out += '\t';
        appendDouble (out, b.cycleStartMusic);
        out += '\t';
        appendDouble (out, b.cycleEndMusic);
        out += '\t';
        appendDouble (out, b.tempo);
        appendf (out, "\t%" PRId32 "\t%" PRId32 "\t%" PRId32 "\t", b.timeSigNumerator, b.timeSigDenominator,
                 b.samplesToNextClock);
    }
    else
    {
        // No ProcessContext: its 14 columns are "-".
        for (int i = 0; i < 14; ++i)
            out += "-\t";
    }

    appendDouble (out, b.mainInPeak);
    out += '\t';
    appendDouble (out, b.auxInPeak);
    appendf (out, "\t%" PRIu32 "\t%" PRIu32 "\t", b.inputEventCount, b.inputEventsDropped);
    appendEvents (out, b.inputEvents, b.inputEventCount < kMaxInputEvents ? b.inputEventCount : kMaxInputEvents);
    appendf (out, "\t%" PRIu32 "\t%" PRIu32 "\t%" PRId32 "\t%" PRIu32 "\t", b.outputEventCount,
             b.outputEventsDropped, b.outputList, b.outputAddsFailed);
    appendEvents (out, b.outputEvents,
                  b.outputEventCount < kMaxOutputEvents ? b.outputEventCount : kMaxOutputEvents);
    return out;
}

std::string formatSetupLine (std::int32_t processMode, std::int32_t symbolicSampleSize,
                             std::int32_t maxSamplesPerBlock, double sampleRate)
{
    std::string out = "# setupProcessing\tprocess_mode=";
    if (const char* mode = processModeName (processMode))
        out += mode;
    else
        appendf (out, "%" PRId32, processMode);
    appendf (out, "\tsample_size=%s\tmax_samples_per_block=%" PRId32 "\tsample_rate=",
             symbolicSampleSize == 0 ? "32" : (symbolicSampleSize == 1 ? "64" : "other"), maxSamplesPerBlock);
    appendDouble (out, sampleRate);
    return out;
}

std::string formatActiveLine (bool active)
{
    return active ? "# setActive\t1" : "# setActive\t0";
}

StopNoteOff stopNoteOffFromIndex (int index)
{
    switch (index)
    {
        case 1: return StopNoteOff::Late;
        case 2: return StopNoteOff::Never;
        default: return StopNoteOff::InStopBlock;
    }
}

// --- TestPattern ---------------------------------------------------------------

void TestPattern::setup (double sampleRate)
{
    period_ = static_cast<std::int64_t> (std::llround (sampleRate / 2.0));
    if (period_ < 1)
        period_ = 1;
    length_ = period_ / 2;
    sounding_ = false;
    havePrevious_ = false;
    previousEnd_ = 0;
    stoppedSamples_ = 0;
}

void TestPattern::emit (PatternOut& out, std::uint16_t type, std::int64_t offset, std::int16_t pitch) const
{
    if (out.count >= kMaxOutputEvents)
    {
        ++out.dropped;
        return;
    }
    ProbeEvent& e = out.events[out.count++];
    e = ProbeEvent {};
    e.type = type;
    e.bus = 0;
    e.sampleOffset = static_cast<std::int32_t> (offset);
    e.channel = 0;
    e.pitch = pitch;
    e.velocity = type == kEventNoteOn ? kVelocity : 0.0f;
}

void TestPattern::process (const PatternBlock& block, StopNoteOff rule, PatternOut& out)
{
    out.count = 0;
    out.dropped = 0;
    const std::int64_t n = block.numSamples;
    if (n <= 0)
        return;

    if (!block.playing)
    {
        if (sounding_)
        {
            switch (rule)
            {
                case StopNoteOff::InStopBlock:
                    emit (out, kEventNoteOff, 0, soundingPitch_);
                    sounding_ = false;
                    break;
                case StopNoteOff::Late:
                {
                    // P samples after the first stopped sample.
                    const std::int64_t at = period_ - stoppedSamples_;
                    if (at < n)
                    {
                        emit (out, kEventNoteOff, at, soundingPitch_);
                        sounding_ = false;
                    }
                    break;
                }
                case StopNoteOff::Never: sounding_ = false; break;
            }
        }
        stoppedSamples_ += n;
        return;
    }

    stoppedSamples_ = 0;
    const std::int64_t s0 = block.s0;
    const std::int64_t end = s0 + n;

    // A block that does not continue the previous one (a seek, a cycle wrap,
    // a restart elsewhere) ends the sounding note first.
    if (sounding_ && havePrevious_ && s0 != previousEnd_)
    {
        emit (out, kEventNoteOff, 0, soundingPitch_);
        sounding_ = false;
    }

    const std::int64_t kFirst = -floorDiv (-s0, period_); // ceil (s0 / P)
    const std::int64_t kLast = floorDiv (end - 1, period_);
    for (std::int64_t k = kFirst; k <= kLast; ++k)
    {
        const std::int64_t onset = k * period_;
        // Note-offs come before note-ons at one offset.
        if (sounding_ && noteOffAt_ <= onset)
        {
            emit (out, kEventNoteOff, noteOffAt_ - s0, soundingPitch_);
            sounding_ = false;
        }
        if (sounding_)
        {
            emit (out, kEventNoteOff, onset - s0, soundingPitch_);
            sounding_ = false;
        }
        soundingPitch_ = kPitches[floorMod (k, 4)];
        emit (out, kEventNoteOn, onset - s0, soundingPitch_);
        sounding_ = true;
        noteOffAt_ = onset + length_;
    }
    if (sounding_ && noteOffAt_ < end)
    {
        emit (out, kEventNoteOff, noteOffAt_ - s0, soundingPitch_);
        sounding_ = false;
    }

    havePrevious_ = true;
    previousEnd_ = end;
}

} // namespace UberHostProbe
