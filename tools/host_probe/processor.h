#pragma once

#include "probe_model.h"

#include "public.sdk/source/vst/utility/dataexchange.h"
#include "public.sdk/source/vst/vstaudioeffect.h"

#include <atomic>
#include <memory>

namespace UberHostProbe {

// One processor for both shapes. Each process call fills one ProbeBlock
// (ProcessContext, input events, the emitted pattern, input peaks) and sends
// it to the controller through the data exchange; nothing in process
// allocates, locks or logs. The instrument has a stereo output, a MIDI input
// and a MIDI output carrying the test pattern, and writes silence. The effect
// has a stereo input and output, a stereo side-chain and a MIDI input, and
// passes its main input through. No saved state.
class Processor : public Steinberg::Vst::AudioEffect
{
public:
    explicit Processor (Shape shape);

    static Steinberg::FUnknown* createInstrument (void*)
    {
        return static_cast<Steinberg::Vst::IAudioProcessor*> (new Processor (Shape::Instrument));
    }
    static Steinberg::FUnknown* createEffect (void*)
    {
        return static_cast<Steinberg::Vst::IAudioProcessor*> (new Processor (Shape::Effect));
    }

    Steinberg::tresult PLUGIN_API initialize (Steinberg::FUnknown* context) SMTG_OVERRIDE;
    Steinberg::tresult PLUGIN_API connect (Steinberg::Vst::IConnectionPoint* other) SMTG_OVERRIDE;
    Steinberg::tresult PLUGIN_API disconnect (Steinberg::Vst::IConnectionPoint* other) SMTG_OVERRIDE;
    Steinberg::tresult PLUGIN_API setupProcessing (Steinberg::Vst::ProcessSetup& setup) SMTG_OVERRIDE;
    Steinberg::tresult PLUGIN_API setActive (Steinberg::TBool state) SMTG_OVERRIDE;
    Steinberg::tresult PLUGIN_API setProcessing (Steinberg::TBool state) SMTG_OVERRIDE;
    Steinberg::tresult PLUGIN_API process (Steinberg::Vst::ProcessData& data) SMTG_OVERRIDE;
    Steinberg::tresult PLUGIN_API setState (Steinberg::IBStream* state) SMTG_OVERRIDE;
    Steinberg::tresult PLUGIN_API getState (Steinberg::IBStream* state) SMTG_OVERRIDE;

private:
    void recordContext (const Steinberg::Vst::ProcessData& data);
    void recordInputEvents (Steinberg::Vst::IEventList* events);
    void readParameters (Steinberg::Vst::IParameterChanges* changes);
    void writeAudio (Steinberg::Vst::ProcessData& data);
    void runPattern (Steinberg::Vst::ProcessData& data);
    void sendBlock ();

    const Shape shape_;
    std::unique_ptr<Steinberg::Vst::DataExchangeHandler> dataExchange_;
    std::atomic<Steinberg::uint32> setProcessingCalls_ {0};

    // Audio thread only.
    ProbeBlock block_ {};
    PatternOut patternOut_ {};
    TestPattern pattern_;
    StopNoteOff stopRule_ = StopNoteOff::InStopBlock;
    Steinberg::uint64 sequence_ = 0;
    Steinberg::uint32 dropped_ = 0;
};

} // namespace UberHostProbe
