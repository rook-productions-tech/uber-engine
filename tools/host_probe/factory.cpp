#include "controller.h"
#include "ids.h"
#include "processor.h"
#include "version.h"

#include "public.sdk/source/main/pluginfactory.h"

// Display names in UTF-16 so hosts can show the umlaut. Bundle and file names
// stay ASCII ("UberHostProbe").
#define kInstrumentNameU u"Über Probe Instrument"
#define kEffectNameU u"Über Probe Effect"
#define kCompanyNameU u"Reuben Durham"

#define UB_CONCAT(prefix, text) prefix##text
#define UB_U(text) UB_CONCAT (u, text)

using namespace Steinberg;
using namespace Steinberg::Vst;

BEGIN_FACTORY_DEF (stringCompanyName, stringCompanyWeb, stringCompanyEmail)

    DEF_CLASS_W2 (INLINE_UID_FROM_FUID (UberHostProbe::kInstrumentProcessorUID),
                  PClassInfo::kManyInstances,
                  kVstAudioEffectClass,
                  kInstrumentNameU,
                  Vst::kDistributable,
                  UberProbeInstrumentVST3Category,
                  kCompanyNameU,
                  UB_U (FULL_VERSION_STR),
                  UB_U (kVstVersionString),
                  UberHostProbe::Processor::createInstrument)

    DEF_CLASS_W2 (INLINE_UID_FROM_FUID (UberHostProbe::kInstrumentControllerUID),
                  PClassInfo::kManyInstances,
                  kVstComponentControllerClass,
                  kInstrumentNameU u" Controller",
                  0,
                  "",
                  kCompanyNameU,
                  UB_U (FULL_VERSION_STR),
                  UB_U (kVstVersionString),
                  UberHostProbe::Controller::createInstrument)

    DEF_CLASS_W2 (INLINE_UID_FROM_FUID (UberHostProbe::kEffectProcessorUID),
                  PClassInfo::kManyInstances,
                  kVstAudioEffectClass,
                  kEffectNameU,
                  Vst::kDistributable,
                  UberProbeEffectVST3Category,
                  kCompanyNameU,
                  UB_U (FULL_VERSION_STR),
                  UB_U (kVstVersionString),
                  UberHostProbe::Processor::createEffect)

    DEF_CLASS_W2 (INLINE_UID_FROM_FUID (UberHostProbe::kEffectControllerUID),
                  PClassInfo::kManyInstances,
                  kVstComponentControllerClass,
                  kEffectNameU u" Controller",
                  0,
                  "",
                  kCompanyNameU,
                  UB_U (FULL_VERSION_STR),
                  UB_U (kVstVersionString),
                  UberHostProbe::Controller::createEffect)

END_FACTORY
