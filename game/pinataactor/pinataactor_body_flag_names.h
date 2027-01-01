#pragma once

// pinataactor body flag names, native only: the original's names of the pinata body's 152 flags (pinataactorBodyFlagId_e,
// the name table at 0x82BBE2A0), for what names a flag in text: the custom strategies' conditions and the log.

#include <cstdint>
#include <string_view>

namespace detip::native::pinataactor {

// The answer of BodyFlagFind for a name that is no flag's.
inline constexpr uint32_t kNoBodyFlag = 0xFFFFFFFFu;

// The name of a flag without its prefix ("IsResident" for 13), empty for the guard entries between the groups and past
// the last flag.
std::string_view BodyFlagName(uint32_t flag);

// The flag of a name, in the capitals the original has.
uint32_t BodyFlagFind(std::string_view name);

}  // namespace detip::native::pinataactor
