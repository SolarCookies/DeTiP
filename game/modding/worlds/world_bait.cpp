#include "game/modding/worlds/world_bait.h"

#include <algorithm>

#include "game/app/app_access.h"
#include "game/app/app_scene.h"
#include "game/garden/garden.h"
#include "game/modding/worlds/mod_worlds.h"
#include "game/support/support_pinata_msg.h"

namespace detip::native::modding::worlds {

namespace {

// The visitors of the mod's world the player is in; null anywhere else, and for a world without a list.
const std::vector<WorldVisitor>* VisitorsHere() {
  const app::appScene_s* const scene = garden::gardenMainGetTopMostGardenScene();
  const ModWorld* const world = scene != nullptr ? ModWorldOfScene(app::appSceneGetThreadId(scene)) : nullptr;
  return world != nullptr && world->file.visitors ? &*world->file.visitors : nullptr;
}

}  // namespace

bool IsBaitOnlyWorld() {
  const std::vector<WorldVisitor>* const visitors = VisitorsHere();
  return visitors != nullptr && !visitors->empty() && std::ranges::none_of(*visitors, [](const WorldVisitor& visitor) { return visitor.baitTags.empty(); });
}

std::vector<int32_t> BaitsHere() {
  std::vector<int32_t> baits;
  const std::vector<WorldVisitor>* const visitors = VisitorsHere();
  if (visitors == nullptr) {
    return baits;
  }
  const bool isWholeBag = IsBaitOnlyWorld();
  for (const WorldVisitor& visitor : *visitors) {
    for (const int32_t tag : visitor.baitTags) {
      if (!std::ranges::contains(baits, tag) && (isWholeBag || support::supportPinataTagIsBait(tag) == 0)) {
        baits.push_back(tag);
      }
    }
  }
  return baits;
}

bool IsBaitHere(int32_t tag) {
  const std::vector<WorldVisitor>* const visitors = VisitorsHere();
  return visitors != nullptr && std::ranges::any_of(*visitors, [tag](const WorldVisitor& visitor) { return std::ranges::contains(visitor.baitTags, tag); });
}

}  // namespace detip::native::modding::worlds
