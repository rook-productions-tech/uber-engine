#include "processor.h"

#include "ids.h"

#include <cstring>

using namespace Steinberg;
using namespace Steinberg::Vst;

namespace UberEmptyEffect {

Processor::Processor ()
{
    setControllerClass (kControllerUID);
}

tresult PLUGIN_API Processor::initialize (FUnknown* context)
{
    tresult result = AudioEffect::initialize (context);
    if (result != kResultOk)
        return result;
    addAudioInput (STR16 ("Stereo In"), SpeakerArr::kStereo);
    addAudioOutput (STR16 ("Stereo Out"), SpeakerArr::kStereo);
    addEventInput (STR16 ("MIDI In"), 16);
    return kResultOk;
}

tresult PLUGIN_API Processor::process (ProcessData& data)
{
    // 32-bit samples only (AudioEffect::canProcessSampleSize). Pass the main
    // input through; channels without an input are silenced.
    if (data.numOutputs < 1 || data.numSamples <= 0)
        return kResultOk;
    AudioBusBuffers& out = data.outputs[0];
    const AudioBusBuffers* in = data.numInputs > 0 ? &data.inputs[0] : nullptr;
    const size_t bytes = sizeof (Sample32) * static_cast<size_t> (data.numSamples);
    uint64 silence = 0;
    for (int32 ch = 0; ch < out.numChannels; ++ch)
    {
        Sample32* dst = out.channelBuffers32 ? out.channelBuffers32[ch] : nullptr;
        if (!dst)
            continue;
        const Sample32* src = (in && ch < in->numChannels && in->channelBuffers32)
                                  ? in->channelBuffers32[ch]
                                  : nullptr;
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

} // namespace UberEmptyEffect
