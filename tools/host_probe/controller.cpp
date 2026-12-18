#include "controller.h"
#include "ids.h"

#include "pluginterfaces/vst/ivstmessage.h"
#include "public.sdk/source/vst/vstparameters.h"

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <system_error>

#if defined(_WIN32)
#include <process.h>
#define UBER_GETPID _getpid
#else
#include <unistd.h>
#define UBER_GETPID getpid
#endif

using namespace Steinberg;
using namespace Steinberg::Vst;

namespace UberHostProbe {

namespace {

// Numbers the logs of one process, so two instances that start logging in
// the same second get different files.
std::atomic<int> gLogCounter {0};

std::filesystem::path logDirectory ()
{
    if (const char* home = std::getenv ("HOME"); home && *home)
        return std::filesystem::path (home) / "Library" / "Logs" / "UberEngine" / "HostProbe";
    std::error_code error;
    return std::filesystem::temp_directory_path (error) / "UberEngine" / "HostProbe";
}

std::string logFileName (Shape shape)
{
    const std::time_t now = std::time (nullptr);
    char stamp[32] = "00000000-000000";
    if (const std::tm* local = std::localtime (&now))
        std::strftime (stamp, sizeof (stamp), "%Y%m%d-%H%M%S", local);
    char name[128];
    std::snprintf (name, sizeof (name), "%s-%s-%ld-%d.tsv", shapeName (shape), stamp,
                   static_cast<long> (UBER_GETPID ()), ++gLogCounter);
    return name;
}

} // namespace

tresult PLUGIN_API Controller::initialize (FUnknown* context)
{
    tresult result = EditController::initialize (context);
    if (result != kResultOk)
        return result;
    auto* stopNoteOff = new StringListParameter (STR16 ("Stop note-off"), kStopNoteOffParam);
    stopNoteOff->appendString (STR16 ("In stop block"));
    stopNoteOff->appendString (STR16 ("Late"));
    stopNoteOff->appendString (STR16 ("Never"));
    parameters.addParameter (stopNoteOff);
    return kResultOk;
}

tresult PLUGIN_API Controller::terminate ()
{
    log_.reset ();
    return EditController::terminate ();
}

// The processor saves nothing, so there is nothing to read.
tresult PLUGIN_API Controller::setComponentState (IBStream*)
{
    return kResultOk;
}

tresult PLUGIN_API Controller::notify (IMessage* message)
{
    // The SDK's receiver handler dereferences the message, so refuse a null one.
    if (message == nullptr)
        return kInvalidArgument;
    // On hosts without IDataExchangeHandler the blocks arrive as messages.
    if (dataExchange_.onMessage (message))
        return kResultTrue;
    IAttributeList* attributes = message->getAttributes ();
    if (attributes && FIDStringsEqual (message->getMessageID (), kSetupMessage))
    {
        int64 processMode = 0, sampleSize = 0, maxSamples = 0;
        double sampleRate = 0.0;
        attributes->getInt ("processMode", processMode);
        attributes->getInt ("symbolicSampleSize", sampleSize);
        attributes->getInt ("maxSamplesPerBlock", maxSamples);
        attributes->getFloat ("sampleRate", sampleRate);
        writeLine (formatSetupLine (static_cast<int32> (processMode), static_cast<int32> (sampleSize),
                                    static_cast<int32> (maxSamples), sampleRate));
        return kResultOk;
    }
    if (attributes && FIDStringsEqual (message->getMessageID (), kActiveMessage))
    {
        int64 state = 0;
        attributes->getInt ("state", state);
        writeLine (formatActiveLine (state != 0));
        return kResultOk;
    }
    return EditController::notify (message);
}

void PLUGIN_API Controller::queueOpened (DataExchangeUserContextID /*userContextID*/, uint32 /*blockSize*/,
                                         TBool& dispatchOnBackgroundThread)
{
    // The log is written on the main thread, so it needs no lock.
    dispatchOnBackgroundThread = false;
}

void PLUGIN_API Controller::queueClosed (DataExchangeUserContextID /*userContextID*/) {}

void PLUGIN_API Controller::onDataExchangeBlocksReceived (DataExchangeUserContextID /*userContextID*/,
                                                          uint32 numBlocks, DataExchangeBlock* blocks,
                                                          TBool /*onBackgroundThread*/)
{
    if (!blocks)
        return;
    for (uint32 i = 0; i < numBlocks; ++i)
    {
        if (!blocks[i].data || blocks[i].size < sizeof (ProbeBlock))
            continue;
        ProbeBlock block;
        std::memcpy (&block, blocks[i].data, sizeof (ProbeBlock));
        writeLine (formatBlock (block));
    }
}

void Controller::writeLine (const std::string& line)
{
    if (!log_)
    {
        log_ = std::make_unique<ProbeLog> (logDirectory (), logFileName (shape_));
        log_->writeLine (formatHeader ());
    }
    log_->writeLine (line);
}

} // namespace UberHostProbe
