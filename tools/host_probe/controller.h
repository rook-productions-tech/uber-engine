#pragma once

#include "probe_log.h"
#include "probe_model.h"

#include "pluginterfaces/vst/ivstdataexchange.h"
#include "public.sdk/source/vst/utility/dataexchange.h"
#include "public.sdk/source/vst/vsteditcontroller.h"

#include <memory>
#include <string>

namespace UberHostProbe {

// One controller for both shapes. It receives the processor's ProbeBlocks on
// the main thread and writes one TSV line per block, plus '#' lines for
// setupProcessing and setActive, to
// $HOME/Library/Logs/UberEngine/HostProbe/<shape>-<YYYYMMDD-HHMMSS>-<pid>-<n>.tsv.
// The file is made at the first line, so an instance that receives nothing
// leaves no file. One parameter, "Stop note-off"; no editor, no state.
class Controller : public Steinberg::Vst::EditController, public Steinberg::Vst::IDataExchangeReceiver
{
public:
    explicit Controller (Shape shape) : shape_ (shape) {}

    static Steinberg::FUnknown* createInstrument (void*)
    {
        return static_cast<Steinberg::Vst::IEditController*> (new Controller (Shape::Instrument));
    }
    static Steinberg::FUnknown* createEffect (void*)
    {
        return static_cast<Steinberg::Vst::IEditController*> (new Controller (Shape::Effect));
    }

    Steinberg::tresult PLUGIN_API initialize (Steinberg::FUnknown* context) SMTG_OVERRIDE;
    Steinberg::tresult PLUGIN_API terminate () SMTG_OVERRIDE;
    Steinberg::tresult PLUGIN_API setComponentState (Steinberg::IBStream* state) SMTG_OVERRIDE;
    Steinberg::tresult PLUGIN_API notify (Steinberg::Vst::IMessage* message) SMTG_OVERRIDE;

    // IDataExchangeReceiver
    void PLUGIN_API queueOpened (Steinberg::Vst::DataExchangeUserContextID userContextID,
                                 Steinberg::uint32 blockSize,
                                 Steinberg::TBool& dispatchOnBackgroundThread) SMTG_OVERRIDE;
    void PLUGIN_API queueClosed (Steinberg::Vst::DataExchangeUserContextID userContextID) SMTG_OVERRIDE;
    void PLUGIN_API onDataExchangeBlocksReceived (Steinberg::Vst::DataExchangeUserContextID userContextID,
                                                  Steinberg::uint32 numBlocks,
                                                  Steinberg::Vst::DataExchangeBlock* blocks,
                                                  Steinberg::TBool onBackgroundThread) SMTG_OVERRIDE;

    OBJ_METHODS (Controller, EditController)
    DEFINE_INTERFACES
        DEF_INTERFACE (Steinberg::Vst::IDataExchangeReceiver)
    END_DEFINE_INTERFACES (EditController)
    REFCOUNT_METHODS (EditController)

private:
    void writeLine (const std::string& line);

    const Shape shape_;
    Steinberg::Vst::DataExchangeReceiverHandler dataExchange_ {this};
    std::unique_ptr<ProbeLog> log_; // main thread only
};

} // namespace UberHostProbe
