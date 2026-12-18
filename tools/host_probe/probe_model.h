// The host probe's record of one process call and its test note pattern.
// Pure C++17: no SDK headers, so it builds and runs in uber_probe_tests. The
// plug-in glue (processor.cpp) copies the host's ProcessContext and events in,
// and checks with static_assert that the constants below equal the SDK's.
#pragma once

#include <cstdint>
#include <string>
#include <type_traits>

namespace UberHostProbe {

// The two classes in the bundle share one processor and one controller.
enum class Shape
{
    Instrument,
    Effect
};
const char* shapeName (Shape shape); // "instrument", "effect"

// Event::EventTypes values (ivstevents.h) the log names.
constexpr std::uint16_t kEventNoteOn = 0;
constexpr std::uint16_t kEventNoteOff = 1;

// ProcessContext::StatesAndFlags (ivstprocesscontext.h).
constexpr std::uint32_t kStatePlaying = 1u << 1;
constexpr std::uint32_t kStateCycleActive = 1u << 2;
constexpr std::uint32_t kStateRecording = 1u << 3;
constexpr std::uint32_t kStateSystemTimeValid = 1u << 8;
constexpr std::uint32_t kStateProjectTimeMusicValid = 1u << 9;
constexpr std::uint32_t kStateTempoValid = 1u << 10;
constexpr std::uint32_t kStateBarPositionValid = 1u << 11;
constexpr std::uint32_t kStateCycleValid = 1u << 12;
constexpr std::uint32_t kStateTimeSigValid = 1u << 13;
constexpr std::uint32_t kStateSmpteValid = 1u << 14;
constexpr std::uint32_t kStateClockValid = 1u << 15;
constexpr std::uint32_t kStateContTimeValid = 1u << 17;
constexpr std::uint32_t kStateChordValid = 1u << 18;

// One event as delivered (input) or emitted (output). Non-note events keep
// channel and pitch at -1, except poly pressure (velocity holds the pressure).
struct ProbeEvent
{
    std::uint16_t type;
    std::uint16_t flags;
    std::int32_t bus;
    std::int32_t sampleOffset;
    std::int16_t channel;
    std::int16_t pitch;
    float velocity;
    double ppqPosition;
};

constexpr std::uint32_t kProbeBlockVersion = 2;
constexpr std::uint32_t kMaxInputEvents = 32;
constexpr std::uint32_t kMaxOutputEvents = 8;

// One process call. Fixed size and trivially copyable: it is filled on the
// audio thread and copied byte for byte through the data exchange.
struct ProbeBlock
{
    std::uint32_t version;
    std::uint32_t blocksDroppedBefore; // blocks lost (queue full) since the last one sent
    std::uint64_t sequence;            // 1 for the instance's first process call
    std::uint32_t setProcessingCalls;  // setProcessing calls so far
    std::int32_t hasContext;           // 0 when ProcessData::processContext is null
    std::int32_t processMode;
    std::int32_t symbolicSampleSize;
    std::int32_t numSamples;

    // ProcessContext (PLAN §7.1, plus systemTime and samplesToNextClock).
    std::uint32_t state;
    double sampleRate;
    std::int64_t projectTimeSamples;
    std::int64_t continousTimeSamples;
    std::int64_t systemTime;
    double projectTimeMusic;
    double barPositionMusic;
    double cycleStartMusic;
    double cycleEndMusic;
    double tempo;
    std::int32_t timeSigNumerator;
    std::int32_t timeSigDenominator;
    std::int32_t samplesToNextClock;

    // Effect shape: peak of the main input and of the side-chain input.
    double mainInPeak;
    double auxInPeak;

    std::uint32_t inputEventCount;
    std::uint32_t inputEventsDropped; // events past kMaxInputEvents
    ProbeEvent inputEvents[kMaxInputEvents];

    std::uint32_t outputEventCount;
    std::uint32_t outputEventsDropped;
    std::int32_t outputList;         // 1 when ProcessData::outputEvents was given, 0 when not
    std::uint32_t outputAddsFailed;  // emitted events the host's list refused (addEvent not kResultOk)
    ProbeEvent outputEvents[kMaxOutputEvents];
};
static_assert (std::is_trivially_copyable<ProbeBlock>::value, "ProbeBlock is copied as bytes");

// Appends an input event; past kMaxInputEvents it only counts the drop.
// Returns whether the event was stored.
bool appendEvent (ProbeBlock& block, const ProbeEvent& event);

// The log's TSV header and one line per block (no trailing newline). The
// state is written as 0x%08x and as its flag names; doubles as %.17g.
std::string formatHeader ();
std::string formatBlock (const ProbeBlock& block);
// '#' lines for the main-thread lifecycle calls.
std::string formatSetupLine (std::int32_t processMode, std::int32_t symbolicSampleSize,
                             std::int32_t maxSamplesPerBlock, double sampleRate);
std::string formatActiveLine (bool active);

// --- Test pattern (instrument shape) -----------------------------------------
// While the transport plays: a note-on at every project sample k × P, with
// P = llround (sampleRate / 2) (a quarter at 120 BPM), length P / 2, pitches
// 60, 62, 64, 65 for floor-mod (k, 4), channel 0, velocity 100/127.

enum class StopNoteOff
{
    InStopBlock, // note-off at offset 0 of the first stopped block (default)
    Late,        // note-off once P samples of stopped blocks have passed
    Never        // no note-off; the note is forgotten
};
constexpr int kStopNoteOffCount = 3;
StopNoteOff stopNoteOffFromIndex (int index);

struct PatternBlock
{
    std::int64_t s0;         // projectTimeSamples at the block start
    std::int32_t numSamples;
    bool playing;            // kPlaying
};

struct PatternOut
{
    std::uint32_t count;
    std::uint32_t dropped; // events past kMaxOutputEvents
    ProbeEvent events[kMaxOutputEvents];
};

class TestPattern
{
public:
    void setup (double sampleRate); // also clears any sounding note
    std::int64_t period () const { return period_; }
    std::int64_t length () const { return length_; }
    void process (const PatternBlock& block, StopNoteOff rule, PatternOut& out);

private:
    void emit (PatternOut& out, std::uint16_t type, std::int64_t offset, std::int16_t pitch) const;

    std::int64_t period_ = 1;
    std::int64_t length_ = 0;
    bool sounding_ = false;
    std::int16_t soundingPitch_ = 0;
    std::int64_t noteOffAt_ = 0;     // project sample of the sounding note's note-off
    bool havePrevious_ = false;
    std::int64_t previousEnd_ = 0;   // s0 + numSamples of the last playing block
    std::int64_t stoppedSamples_ = 0; // samples of stopped blocks since the stop
};

} // namespace UberHostProbe
