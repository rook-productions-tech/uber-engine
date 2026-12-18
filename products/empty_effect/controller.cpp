#include "controller.h"

using namespace Steinberg;

namespace UberEmptyEffect {

// The processor saves nothing, so there is nothing to read.
tresult PLUGIN_API Controller::setComponentState (IBStream*)
{
    return kResultOk;
}

} // namespace UberEmptyEffect
