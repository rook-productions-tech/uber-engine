#include "processor.h"
#include "ids.h"

#include "pluginterfaces/vst/ivstevents.h"
#include "pluginterfaces/vst/ivstmessage.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"
#include "pluginterfaces/vst/ivstprocesscontext.h"

#include <cmath>
#include <cstring>

using namespace Steinberg;
using namespace Steinberg::Vst;

namespace UberHostProbe {

// The model's copies of the SDK constants must match the SDK.
static_assert (kEventNoteOn == Event::kNoteOnEvent, "note-on type");
static_assert (kEventNoteOff == Event::kNoteOffEvent, "note-off type");
static_assert (kStatePlaying == ProcessContext::kPlaying, "state flag");
static_assert (kStateCycleActive == ProcessContext::kCycleActive, "state flag");
static_assert (kStateRecording == ProcessContext::kRecording, "state flag");
static_assert (kStateSystemTimeValid == ProcessContext::kSystemTimeValid, "state flag");
static_assert (kStateProjectTimeMusicValid == ProcessContext::kProjectTimeMusicValid, "state flag");
static_assert (kStateTempoValid == ProcessContext::kTempoValid, "state flag");
static_assert (kStateBarPositionValid == ProcessContext::kBarPositionValid, "state flag");
static_assert (kStateCycleValid == ProcessContext::kCycleValid, "state flag");
static_assert (kStateTimeSigValid == ProcessContext::kTimeSigValid, "state flag");
static_assert (kStateSmpteValid == ProcessContext::kSmpteValid, "state flag");
static_assert (kStateClockValid == ProcessContext::kClockValid, "state flag");
static_assert (kStateContTimeValid == ProcessContext::kContTimeValid, "state flag");
static_assert (kStateChordValid == ProcessContext::kChordValid, "state flag");

namespace {

double busPeak (const ProcessData& data, int32 bus)
{
    if (bus >= data.numInputs || !data.inputs || data.numSamples <= 0)
        return 0.0;
    const AudioBusBuffers& in = data.inputs[bus];
    if (!in.channelBuffers32)
        return 0.0;
    float peak = 0.0f;
    for (int32 ch = 0; ch < in.numChannels; ++ch)
    {
        const Sample32* samples = in.channelBuffers32[ch];
        if (!samples)
            continue;
        for (int32 i = 0; i < data.numSamples; ++i)
            peak = std::fmax (peak, std::fabs (samples[i]));
    }
    return static_cast<double> (peak);
}

} // namespace

Processor::Processor (Shape shape) : shape_ (shape)
{
    setControllerClass (shape == Shape::Instrument ? kInstrumentControllerUID : kEffectControllerUID);
    // Ask for everything the host can give: the probe records what arrives.
    processContextRequirements.needSystemTime ()
        .needContinousTimeSamples ()
        .needProjectTimeMusic ()
        .needBarPositionMusic ()
        .needCycleMusic ()
        .needSamplesToNextClock ()
        .needTempo ()
        .needTimeSignature ()
        .needChord ()
        .needFrameRate ()
        .needTransportState ();
}

tresult PLUGIN_API Processor::initialize (FUnknown* context)
{
    tresult result = AudioEffect::initialize (context);
    if (result != kResultOk)
        return result;
    if (shape_ == Shape::Instrument)
    {
        addAudioOutput (STR16 ("Stereo Out"), SpeakerArr::kStereo);
        addEventInput (STR16 ("MIDI In"), 16);
        addEventOutput (STR16 ("MIDI Out"), 16);
    }
    else
    {
        addAudioInput (STR16 ("Stereo In"), SpeakerArr::kStereo);
        addAudioInput (STR16 ("Side-chain"), SpeakerArr::kStereo, kAux, 0);
        addAudioOutput (STR16 ("Stereo Out"), SpeakerArr::kStereo);
        addEventInput (STR16 ("MIDI In"), 16);
    }
    return kResultOk;
}

tresult PLUGIN_API Processor::connect (IConnectionPoint* other)
{
    tresult result = AudioEffect::connect (other);
    if (result == kResultTrue)
    {
        auto configCallback = [] (DataExchangeHandler::Config& config, const ProcessSetup&) {
            config.blockSize = static_cast<uint32> (sizeof (ProbeBlock));
            // 512 blocks (about 0.75 MB): at 32-sample blocks and 48 kHz
            // (1500 blocks/s) the queue holds a third of a second of blocks,
            // so a slow main-thread dispatch does not drop lines.
            config.numBlocks = 512;
            config.alignment = 32;
            config.userContextID = 0;
            return true;
        };
        dataExchange_ = std::make_unique<DataExchangeHandler> (this, configCallback);
        dataExchange_->onConnect (other, getHostContext ());
    }
    return result;
}

tresult PLUGIN_API Processor::disconnect (IConnectionPoint* other)
{
    if (dataExchange_)
    {
        dataExchange_->onDisconnect (other);
        dataExchange_.reset ();
    }
    return AudioEffect::disconnect (other);
}

tresult PLUGIN_API Processor::setupProcessing (ProcessSetup& setup)
{
    const tresult result = AudioEffect::setupProcessing (setup);
    // Main thread: tell the controller, which logs a '#' line.
    if (auto message = owned (allocateMessage ()))
    {
        message->setMessageID (kSetupMessage);
        if (auto attributes = message->getAttributes ())
        {
            attributes->setInt ("processMode", setup.processMode);
            attributes->setInt ("symbolicSampleSize", setup.symbolicSampleSize);
            attributes->setInt ("maxSamplesPerBlock", setup.maxSamplesPerBlock);
            attributes->setFloat ("sampleRate", setup.sampleRate);
        }
        sendMessage (message);
    }
    return result;
}

tresult PLUGIN_API Processor::setActive (TBool state)
{
    if (state)
    {
        pattern_.setup (processSetup.sampleRate);
        dropped_ = 0;
        if (dataExchange_)
            dataExchange_->onActivate (processSetup); // allocates the blocks
    }
    else if (dataExchange_)
    {
        dataExchange_->onDeactivate ();
    }
    if (auto message = owned (allocateMessage ()))
    {
        message->setMessageID (kActiveMessage);
        if (auto attributes = message->getAttributes ())
            attributes->setInt ("state", state ? 1 : 0);
        sendMessage (message);
    }
    return AudioEffect::setActive (state);
}

tresult PLUGIN_API Processor::setProcessing (TBool)
{
    // May be called on the audio thread: only count it; the next block
    // carries the count.
    setProcessingCalls_.fetch_add (1, std::memory_order_relaxed);
    return kResultOk;
}

tresult PLUGIN_API Processor::process (ProcessData& data)
{
    block_ = ProbeBlock {};
    block_.version = kProbeBlockVersion;
    block_.sequence = ++sequence_;
    block_.blocksDroppedBefore = dropped_;
    block_.setProcessingCalls = setProcessingCalls_.load (std::memory_order_relaxed);
    block_.processMode = data.processMode;
    block_.symbolicSampleSize = data.symbolicSampleSize;
    block_.numSamples = data.numSamples;
    block_.outputList = data.outputEvents ? 1 : 0;

    recordContext (data);
    recordInputEvents (data.inputEvents);
    readParameters (data.inputParameterChanges);
    if (shape_ == Shape::Effect)
    {
        block_.mainInPeak = busPeak (data, 0);
        block_.auxInPeak = busPeak (data, 1);
    }
    writeAudio (data);
    if (shape_ == Shape::Instrument)
        runPattern (data);
    sendBlock ();
    return kResultOk;
}

void Processor::recordContext (const ProcessData& data)
{
    const ProcessContext* context = data.processContext;
    if (!context)
        return;
    block_.hasContext = 1;
    block_.state = context->state;
    block_.sampleRate = context->sampleRate;
    block_.projectTimeSamples = context->projectTimeSamples;
    block_.continousTimeSamples = context->continousTimeSamples;
    block_.systemTime = context->systemTime;
    block_.projectTimeMusic = context->projectTimeMusic;
    block_.barPositionMusic = context->barPositionMusic;
    block_.cycleStartMusic = context->cycleStartMusic;
    block_.cycleEndMusic = context->cycleEndMusic;
    block_.tempo = context->tempo;
    block_.timeSigNumerator = context->timeSigNumerator;
    block_.timeSigDenominator = context->timeSigDenominator;
    block_.samplesToNextClock = context->samplesToNextClock;
}

void Processor::recordInputEvents (IEventList* events)
{
    if (!events)
        return;
    const int32 count = events->getEventCount ();
    for (int32 i = 0; i < count; ++i)
    {
        Event e {};
        if (events->getEvent (i, e) != kResultOk)
            continue;
        ProbeEvent p {};
        p.type = e.type;
        p.flags = e.flags;
        p.bus = e.busIndex;
        p.sampleOffset = e.sampleOffset;
        p.ppqPosition = e.ppqPosition;
        p.channel = -1;
        p.pitch = -1;
        switch (e.type)
        {
            case Event::kNoteOnEvent:
                p.channel = e.noteOn.channel;
                p.pitch = e.noteOn.pitch;
                p.velocity = e.noteOn.velocity;
                break;
            case Event::kNoteOffEvent:
                p.channel = e.noteOff.channel;
                p.pitch = e.noteOff.pitch;
                p.velocity = e.noteOff.velocity;
                break;
            case Event::kPolyPressureEvent:
                p.channel = e.polyPressure.channel;
                p.pitch = e.polyPressure.pitch;
                p.velocity = e.polyPressure.pressure;
                break;
            default: break;
        }
        appendEvent (block_, p);
    }
}

void Processor::readParameters (IParameterChanges* changes)
{
    if (!changes)
        return;
    const int32 count = changes->getParameterCount ();
    for (int32 i = 0; i < count; ++i)
    {
        IParamValueQueue* queue = changes->getParameterData (i);
        if (!queue || queue->getParameterId () != kStopNoteOffParam)
            continue;
        const int32 points = queue->getPointCount ();
        int32 offset = 0;
        ParamValue value = 0.0;
        if (points > 0 && queue->getPoint (points - 1, offset, value) == kResultOk)
            stopRule_ = stopNoteOffFromIndex (
                static_cast<int> (std::lround (value * static_cast<double> (kStopNoteOffCount - 1))));
    }
}

void Processor::writeAudio (ProcessData& data)
{
    // 32-bit samples only (AudioEffect::canProcessSampleSize).
    if (data.numOutputs < 1 || !data.outputs || data.numSamples <= 0)
        return;
    AudioBusBuffers& out = data.outputs[0];
    const AudioBusBuffers* in = (shape_ == Shape::Effect && data.numInputs > 0 && data.inputs) ? &data.inputs[0]
                                                                                                 : nullptr;
    const size_t bytes = sizeof (Sample32) * static_cast<size_t> (data.numSamples);
    uint64 silence = 0;
    for (int32 ch = 0; ch < out.numChannels; ++ch)
    {
        Sample32* dst = out.channelBuffers32 ? out.channelBuffers32[ch] : nullptr;
        if (!dst)
            continue;
        const Sample32* src =
            (in && ch < in->numChannels && in->channelBuffers32) ? in->channelBuffers32[ch] : nullptr;
        if (src)
        {
            if (src != dst)
                std::memmove (dst, src, bytes);
            if (in->silenceFlags & (uint64 (1) << ch))
                silence |= uint64 (1) << ch;
        }
        else
        {
            std::memset (dst, 0, bytes);
            silence |= uint64 (1) << ch;
        }
    }
    out.silenceFlags = silence;
}

void Processor::runPattern (ProcessData& data)
{
    const ProcessContext* context = data.processContext;
    PatternBlock in {};
    in.s0 = context ? context->projectTimeSamples : 0;
    in.numSamples = data.numSamples;
    in.playing = context && (context->state & ProcessContext::kPlaying) != 0;
    pattern_.process (in, stopRule_, patternOut_);

    block_.outputEventCount = patternOut_.count;
    block_.outputEventsDropped = patternOut_.dropped;
    for (uint32 i = 0; i < patternOut_.count; ++i)
    {
        const ProbeEvent& p = patternOut_.events[i];
        block_.outputEvents[i] = p;
        if (!data.outputEvents)
            continue;
        Event e {};
        e.busIndex = 0;
        e.sampleOffset = p.sampleOffset;
        e.type = p.type;
        if (p.type == kEventNoteOn)
        {
            e.noteOn.channel = p.channel;
            e.noteOn.pitch = p.pitch;
            e.noteOn.velocity = p.velocity;
            e.noteOn.length = 0;
            e.noteOn.noteId = -1;
        }
        else
        {
            e.noteOff.channel = p.channel;
            e.noteOff.pitch = p.pitch;
            e.noteOff.velocity = p.velocity;
            e.noteOff.noteId = -1;
        }
        if (data.outputEvents->addEvent (e) != kResultOk)
            ++block_.outputAddsFailed;
    }
}

void Processor::sendBlock ()
{
    if (!dataExchange_)
        return;
    const DataExchangeBlock exchange = dataExchange_->getCurrentOrNewBlock ();
    if (exchange.blockID == InvalidDataExchangeBlockID || !exchange.data || exchange.size < sizeof (ProbeBlock))
    {
        ++dropped_; // queue full: the next block sent carries the count
        return;
    }
    std::memcpy (exchange.data, &block_, sizeof (ProbeBlock));
    if (dataExchange_->sendCurrentBlock ())
        dropped_ = 0;
    else
        ++dropped_;
}

// No state: accept any stream and write nothing (Component returns
// kNotImplemented by default).
tresult PLUGIN_API Processor::setState (IBStream*)
{
    return kResultOk;
}

tresult PLUGIN_API Processor::getState (IBStream*)
{
    return kResultOk;
}

} // namespace UberHostProbe
