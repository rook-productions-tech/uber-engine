#include "controller.h"
#include "ids.h"
#include "processor.h"
#include "version.h"

#include "public.sdk/source/main/pluginfactory.h"

// Display name in UTF-16 so hosts can show the umlaut. Bundle and file names
// stay ASCII ("UberEmptyEffect").
#define kPluginNameU u"Über Empty Effect"
#define kCompanyNameU u"Reuben Durham"

#define UB_CONCAT(prefix, text) prefix##text
#define UB_U(text) UB_CONCAT (u, text)

using namespace Steinberg;
using namespace Steinberg::Vst;

BEGIN_FACTORY_DEF (stringCompanyName, stringCompanyWeb, stringCompanyEmail)

    DEF_CLASS_W2 (INLINE_UID_FROM_FUID (UberEmptyEffect::kProcessorUID),
                  PClassInfo::kManyInstances,
                  kVstAudioEffectClass,
                  kPluginNameU,
                  Vst::kDistributable,
                  UberEmptyEffectVST3Category,
                  kCompanyNameU,
                  UB_U (FULL_VERSION_STR),
                  UB_U (kVstVersionString),
                  UberEmptyEffect::Processor::createInstance)

    DEF_CLASS_W2 (INLINE_UID_FROM_FUID (UberEmptyEffect::kControllerUID),
                  PClassInfo::kManyInstances,
                  kVstComponentControllerClass,
                  kPluginNameU u" Controller",
                  0,
                  "",
                  kCompanyNameU,
                  UB_U (FULL_VERSION_STR),
                  UB_U (kVstVersionString),
                  UberEmptyEffect::Controller::createInstance)

END_FACTORY
