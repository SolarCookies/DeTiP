// desc_execute_playermvpentry, native: executing the player MVP entry, the profile script, the player vision and the
// points components, and two components' software versions.

#include <cstring>

#include "core/native.h"
#include "game/desc/desc.h"
#include "game/desc/desc_pending.h"
#include "game/desc/desc_support.h"
#include "game/pinatascript/pinatascript_player/pinatascript_player_stat/pinatascript_player_stat_mods.h"
#include "game/pinatascript/pinatascript_types.h"
#include "game/tags/tags_save.h"

namespace detip::native::desc {

namespace {

constexpr uint32_t kDescWords = kDescData;  // the profile script component's four words
constexpr uint32_t kDescStats = 84;         // its script stats' first bit array
constexpr uint32_t kDescProfileId = 7084;   // its profile id
constexpr uint32_t kPoints = 68;
constexpr uint32_t kPendingPoints = 72;
constexpr uint32_t kPointsValid = 76;

}  // namespace

// descExecutePlayerMVPEntry(garden, desc): the component's saved list given to the player's MVP lists.
uint32_t descExecutePlayerMVPEntry([[maybe_unused]] void* garden, uint8_t* desc, [[maybe_unused]] uint32_t flags) {
  player::playerMVPAddSavedEntry(DescPlayer()->profile->mvp, reinterpret_cast<const player::playerMVPSavedList_s*>(desc + kDescData));
  return 0;
}
DETIP_NATIVE(sub_822EF700, descExecutePlayerMVPEntry);

// descExecuteGetSoftwareVersion15() (name proposed): 15.
uint32_t descExecuteGetSoftwareVersion15() {
  return 15;
}
DETIP_NATIVE(sub_822EF768, descExecuteGetSoftwareVersion15);

// descExecutePinatascriptAvatar(garden, desc) (name proposed): the player profile set back from the script component:
// its four words, its script stats' first bit array and its id. Natively the counts of the mods' tags too, which the load
// has read from the profile's tag section before.
uint32_t descExecutePinatascriptAvatar([[maybe_unused]] void* garden, uint8_t* desc, [[maybe_unused]] uint32_t flags) {
  player::playerInst_s* player = DescPlayer();
  if (player == nullptr) {
    return 0;
  }
  player::profileInst_s* profile = player->profile;
  profile->unknown_08 = At<uint32_t>(desc, kDescWords + 0);
  profile->unknown_0C = At<uint32_t>(desc, kDescWords + 4);
  profile->unknown_10 = At<uint32_t>(desc, kDescWords + 8);
  profile->unknown_14 = At<uint32_t>(desc, kDescWords + 12);
  const uint32_t size = pinatascript::pinatascriptPlayerStatGetArrayBytes();
  uint8_t* stats = profile->stats->arrays[0]->base.get();
  if (size != 0 && stats != desc + kDescStats) {
    std::memcpy(stats, desc + kDescStats, size);
  }
  pinatascript::ModStatsOf(profile->stats->arrays[0]) = tags::ProfileModStats();
  std::memcpy(profile->id, desc + kDescProfileId, sizeof(profile->id));
  return 0;
}
DETIP_NATIVE(sub_822EF770, descExecutePinatascriptAvatar);

// descExecutePlayerProfile(garden, desc) (name proposed): the component's data copied into the player's vision block
// (the wildcard cards, +0x44 on the guest; playerInstSaveToProfile saves it as type 3).
uint32_t descExecutePlayerProfile([[maybe_unused]] void* garden, uint8_t* desc, [[maybe_unused]] uint32_t flags) {
  player::playerInst_s* player = DescPlayer();
  if (static_cast<void*>(&player->vision) != static_cast<void*>(desc + kDescData)) {
    std::memcpy(&player->vision, desc + kDescData, sizeof(player->vision));
  }
  return 0;
}
DETIP_NATIVE(sub_822EF888, descExecutePlayerProfile);

// descExecuteGetSoftwareVersion8() (name proposed): 8.
uint32_t descExecuteGetSoftwareVersion8() {
  return 8;
}
DETIP_NATIVE(sub_822EF920, descExecuteGetSoftwareVersion8);

// descExecutePoints(garden, desc) (name proposed): the player's points valid word and pending points set and its points
// set at once.
uint32_t descExecutePoints([[maybe_unused]] void* garden, uint8_t* desc, [[maybe_unused]] uint32_t flags) {
  player::playerInst_s* player = DescPlayer();
  player->pointsValid = At<uint32_t>(desc, kPointsValid);
  player->pendingPoints = At<uint32_t>(desc, kPendingPoints);
  player::meSetPlayerPoints(player, At<uint32_t>(desc, kPoints), 1u);
  return 0;
}
DETIP_NATIVE(sub_822EF928, descExecutePoints);

}  // namespace detip::native::desc
