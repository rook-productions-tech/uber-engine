#include "processor.h"

#include "ids.h"

#include <cstring>

using namespace Steinberg;
using namespace Steinberg::Vst;

namespace UberEmptyInstrument {

Processor::Processor ()
{
    setControllerClass (kControllerUID);
}

tresult PLUGIN_API Processor::initialize (FUnknown* context)
{
    tresult result = AudioEffect::initialize (context);
    if (result != kResultOk)
        return result;
    addAudioOutput (STR16 ("Stereo Out"), SpeakerArr::kStereo);
    addEventInput (STR16 ("MIDI In"), 16);
    return kResultOk;
}

tresult PLUGIN_API Processor::process (ProcessData& data)
{
    // 32-bit samples only (AudioEffect::canProcessSampleSize).
    for (int32 bus = 0; bus < data.numOutputs; ++bus)
    {
        AudioBusBuffers& out = data.outputs[bus];
        for (int32 ch = 0; ch < out.numChannels; ++ch)
            if (out.channelBuffers32 && out.channelBuffers32[ch] && data.numSamples > 0)
                std::memset (out.channelBuffers32[ch], 0,
                             sizeof (Sample32) * static_cast<size_t> (data.numSamples));
        out.silenceFlags = out.numChannels > 0 ? (uint64 (1) << out.numChannels) - 1 : 0;
    }
    return kResultOk;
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

} // namespace UberEmptyInstrument
