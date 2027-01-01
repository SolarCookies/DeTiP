#pragma once

// The record of a thing without a base before its own values are put in it (docs/native_fabric_pinatas.md 5.8): what the game's
// own things of its class share. It is worked out from the install when the first such thing of a class is made.
//
// A number is the middle one of all of theirs. A name (an asset, a tag) is the one more than half of them have, and none when
// each has its own, as a pinata's home or an icon.

#include <cstdint>
#include <string>
#include <vector>

#include "game/modding/things/thing_record.h"

namespace detip::native::modding::things {

// Its json is null for a class of which the game has no record.
const StatsRecord& ClassRecord(int32_t tagClass);

// The tag groups that name more than half of the game's things of a class, as the registry has them (tags.h, GroupChoice): a
// new fruit is food for what eats any fruit, not for what eats berries.
const std::vector<std::string>& ClassGroups(int32_t tagClass);

}  // namespace detip::native::modding::things
