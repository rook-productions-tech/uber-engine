#pragma once

#include "public.sdk/source/vst/vsteditcontroller.h"

namespace UberEmptyInstrument {

// M0 scaffolding: no parameters, no editor, no state.
class Controller : public Steinberg::Vst::EditController
{
public:
    static Steinberg::FUnknown* createInstance (void*)
    {
        return static_cast<Steinberg::Vst::IEditController*> (new Controller ());
    }

    Steinberg::tresult PLUGIN_API setComponentState (Steinberg::IBStream* state) SMTG_OVERRIDE;
};

} // namespace UberEmptyInstrument
