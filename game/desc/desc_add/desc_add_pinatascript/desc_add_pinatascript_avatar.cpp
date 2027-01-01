// desc_add_pinatascript_avatar, native: a player profile's script component (type 7, version 15): its four words, its
// script stats' first array and its id.

#include <cstring>

#include "core/native.h"
#include "game/desc/desc.h"
#include "game/desc/desc_pending.h"
#include "game/desc/desc_support.h"
#include "game/pinatascript/pinatascript_player/pinatascript_player_stat/pinatascript_player_stat_mods.h"
#include "game/pinatascript/pinatascript_types.h"
#include "game/player/player_types.h"
#include "game/tags/tags_save.h"

namespace detip::native::desc {

namespace {

constexpr uint32_t kVersion = 15;
constexpr uint32_t kDescWords = kDescData;   // the profile's four words (+0x08 .. +0x14)
constexpr uint32_t kDescStats = 84;          // the stats' first bit array, as many bytes as the workspace says
constexpr uint32_t kDescProfileId = 7084;    // the profile's 8 byte id

}  // namespace

// descAddPinatascriptAvatar(profile, a, list): a script component added to the list: the profile's words +0x08 to
// +0x14, its stats' first bit array and its id. The original answers the component (or 0); the callers ignore it.
// Natively the counts of the mods' tags are handed to the profile's tag section, which the save appends after this list.
void descAddPinatascriptAvatar(const void* object, [[maybe_unused]] uint32_t unused, descList_s* desc) {
  uint8_t* entry = descComAdd(desc, kDescPinatascriptAvatar, kVersion);
  if (entry == nullptr) {
    return;
  }
  const auto* profile = static_cast<const player::profileInst_s*>(object);
  std::memcpy(entry + kDescProfileId, profile->id, sizeof(profile->id));
  At<uint32_t>(entry, kDescWords + 0) = profile->unknown_08;
  At<uint32_t>(entry, kDescWords + 4) = profile->unknown_0C;
  At<uint32_t>(entry, kDescWords + 8) = profile->unknown_10;
  At<uint32_t>(entry, kDescWords + 12) = profile->unknown_14;
  const uint32_t size = pinatascript::pinatascriptPlayerStatGetArrayBytes();
  const uint8_t* source = profile->stats->arrays[0]->base.get();
  if (size != 0 && entry + kDescStats != source) {
    std::memcpy(entry + kDescStats, source, size);
  }
  tags::ProfileModStats() = pinatascript::ModStatsOf(profile->stats->arrays[0]);
}
DETIP_NATIVE(sub_822EEDC0, descAddPinatascriptAvatar);

}  // namespace detip::native::desc
