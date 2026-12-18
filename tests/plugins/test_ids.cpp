// Class IDs (FUIDs): every ID in every ids.h is distinct, and none is
// Übersub's. A new plug-in adds its ids.h include and its entries to kOurs.
#include "../test.h"

#include "empty_effect/ids.h"
#include "empty_instrument/ids.h"
#include "host_probe/ids.h"

#include <cstddef>

using Steinberg::FUID;

namespace {

struct Named
{
    const char* name;
    const FUID* id;
};

const Named kOurs[] = {
    {"UberEmptyInstrument processor", &UberEmptyInstrument::kProcessorUID},
    {"UberEmptyInstrument controller", &UberEmptyInstrument::kControllerUID},
    {"UberEmptyEffect processor", &UberEmptyEffect::kProcessorUID},
    {"UberEmptyEffect controller", &UberEmptyEffect::kControllerUID},
    {"UberHostProbe instrument processor", &UberHostProbe::kInstrumentProcessorUID},
    {"UberHostProbe instrument controller", &UberHostProbe::kInstrumentControllerUID},
    {"UberHostProbe effect processor", &UberHostProbe::kEffectProcessorUID},
    {"UberHostProbe effect controller", &UberHostProbe::kEffectControllerUID},
};

// Übersub's released IDs, copied from /Users/reuben/repos/personal/ubersub/plugin/ids.h
// only so that no ID here can ever equal them.
const FUID kUbersubProcessorUID (0x0F5ACAE2, 0x386B4558, 0x832763E3, 0x8E1792DC);
const FUID kUbersubControllerUID (0xD04F4C9A, 0xA20B4AA9, 0x8375BD77, 0xEAF7BEA6);
const FUID* const kDenied[] = {&kUbersubProcessorUID, &kUbersubControllerUID};

constexpr std::size_t kOursCount = sizeof (kOurs) / sizeof (kOurs[0]);

} // namespace

TEST (ids_are_valid)
{
    for (const auto& entry : kOurs)
        CHECK (entry.id->isValid ());
}

TEST (ids_are_distinct)
{
    for (std::size_t i = 0; i < kOursCount; ++i)
        for (std::size_t j = i + 1; j < kOursCount; ++j)
            CHECK (!(*kOurs[i].id == *kOurs[j].id));
}

TEST (ids_are_not_ubersubs)
{
    for (const auto& entry : kOurs)
        for (const FUID* denied : kDenied)
            CHECK (!(*entry.id == *denied));
}
