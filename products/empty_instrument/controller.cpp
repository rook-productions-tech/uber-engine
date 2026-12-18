#include "controller.h"

using namespace Steinberg;

namespace UberEmptyInstrument {

// The processor saves nothing, so there is nothing to read.
tresult PLUGIN_API Controller::setComponentState (IBStream*)
{
    return kResultOk;
}

} // namespace UberEmptyInstrument
