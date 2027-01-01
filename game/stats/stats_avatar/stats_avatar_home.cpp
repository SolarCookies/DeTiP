// stats_avatar_home, native: what kind of home a home's stats describe, from its name.

#include <cstddef>
#include <cstring>
#include <string_view>

#include "game/stats/stats.h"
#include "game/support/support_pinata_msg.h"
#include "game/tags/tags.h"
#include "core/native.h"

namespace detip::native::stats {

namespace {

constexpr const char* kHelperHome = "helperhome";  // 0x8213CDD4
constexpr const char* kAnimalGym = "animalgym";    // 0x8213CDE0
constexpr const char* kHelperMine = "helpermine";  // 0x8213CDEC
constexpr const char* kShed = "shed";              // 0x8213CDF8

bool StartsWith(const char* name, const char* prefix) {
  return std::strncmp(name, prefix, std::strlen(prefix)) == 0;
}

// Native only: a mod's home is of the kind of the game's it starts from, whose tags are called as their models are, whatever
// model it has. One that starts from none is a pinata's.
uint32_t ModsHomeType(int32_t tag) {
  const int32_t base = tags::BehaviourTag(tag);
  const std::string_view name = base != tag ? support::supportPinataTagGetShortestName(base) : "";
  if (name.starts_with(kHelperHome)) {
    return 1;
  }
  if (name.starts_with(kAnimalGym)) {
    return 2;
  }
  if (name.starts_with(kHelperMine)) {
    return 3;
  }
  return name.ends_with(kShed) ? 4 : 0;
}

}  // namespace

// statsAvatarHomeGetType(stats): statsAvatarHomeType_e from the name: a helper home 1, an animal gym 2, a helper mine
// 3, a name ending in "shed" 4, else 0, the name being the stats' asset model. Its last four characters are found from
// the record's start, so a name shorter than four reaches back into the stats' name before it, as in the original.
uint32_t statsAvatarHomeGetType(const statsCommon_s* stats) {
  if (stats->ownTag >= tags::kFirstModTag) {
    return ModsHomeType(stats->ownTag);
  }
  const char* name = stats->assetModel;
  if (StartsWith(name, kHelperHome)) {
    return 1;
  }
  if (StartsWith(name, kAnimalGym)) {
    return 2;
  }
  if (StartsWith(name, kHelperMine)) {
    return 3;
  }
  const size_t length = std::strlen(name);
  const char* ending = reinterpret_cast<const char*>(stats) + offsetof(statsCommon_s, assetModel) - 4 + length;
  return StartsWith(ending, kShed) ? 4u : 0u;
}
DETIP_NATIVE(sub_8254BB38, statsAvatarHomeGetType);

}  // namespace detip::native::stats
