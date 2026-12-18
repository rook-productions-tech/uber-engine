// Class and parameter identifiers for the host probe (M0 tool). Each FUID was
// generated with its own uuidgen call for this plug-in alone; never reuse them
// for a product, and never change them while the probe exists (hosts use them
// to find it in saved projects).
#pragma once

#include "pluginterfaces/base/funknown.h"
#include "pluginterfaces/vst/vsttypes.h"

namespace UberHostProbe {

static const Steinberg::FUID kInstrumentProcessorUID (0x70BEB2FF, 0x85F84C43, 0x9C3ACC2A, 0xA30C44E8);
static const Steinberg::FUID kInstrumentControllerUID (0xC2AE5EB2, 0x32B746F6, 0x88D05172, 0x0F7A0636);
static const Steinberg::FUID kEffectProcessorUID (0x69F88C90, 0xC0D54884, 0xA166ADE9, 0x2105DA46);
static const Steinberg::FUID kEffectControllerUID (0x2523D219, 0x26964374, 0xA9834CB1, 0x80381A39);

#define UberProbeInstrumentVST3Category "Instrument"
#define UberProbeEffectVST3Category "Fx"

// "Stop note-off" (list: In stop block, Late, Never). Both shapes have it;
// only the instrument emits notes.
constexpr Steinberg::Vst::ParamID kStopNoteOffParam = 0;

// Lifecycle messages from the processor (main thread) to the controller.
constexpr const char* kSetupMessage = "UberProbeSetup";
constexpr const char* kActiveMessage = "UberProbeActive";

} // namespace UberHostProbe
