#include "game/modding/worlds/world_visitors.h"

#include <algorithm>
#include <vector>

#include "game/app/app_trap_areas.h"
#include "game/avatar/avatar_types.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/modding/pinatas/pinata_parts.h"
#include "game/modding/variants/variant_visitors.h"
#include "game/modding/worlds/mod_worlds.h"
#include "game/player/player.h"
#include "game/player/player_types.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_msg.h"
#include "game/tags/tags.h"
#include "game/traps_manager/traps_manager.h"
#include "game/traps_manager/traps_manager_types.h"
#include "platform/platform_log.h"

namespace detip::native::modding::worlds {

namespace {

// The weights of a list say of 100 traps how many catch each, as those of the game's table do; past 100 they share them.
constexpr int64_t kAllTraps = 100;

// The game's own records of a species, which a player has once: its Master Romancer award and its three variants.
uint32_t RecordOf(Need need) {
  switch (need) {
    case Need::kMasterRomancer: return 6;
    case Need::kVariant1: return 7;
    case Need::kVariant2: return 8;
    case Need::kVariant3: return 9;
  }
  return 0;
}

bool Has(int32_t species, Need need) {
  return support::supportPinataMsg_Send_QueryAutoPlayerStat(RecordOf(need), species, player::playerGetWorkspace()->localPlayer) != 0;
}

// Ten species are in the game a second time, as they come to its trap areas (the Bunnycomb of Pinarctic). An entry for every
// species means each once, so those come only where they are named.
bool IsOf(const WorldVisitor& visitor, int32_t species) {
  return visitor.species.empty() ? support::supportPinataAnimalGetBaseTag(species) == species : std::ranges::contains(visitor.tags, species);
}

// The list of a scene's world, null when the game's own ways hold there.
const std::vector<WorldVisitor>* ListOf(int32_t sceneId) {
  const ModWorld* const world = sceneId >= app::kFirstModTrapArea ? ModWorldOfScene(sceneId) : nullptr;
  return world != nullptr && world->file.visitors ? &*world->file.visitors : nullptr;
}

// The entry a species comes by: one that names it before one for every species.
const WorldVisitor* EntryOf(const std::vector<WorldVisitor>& visitors, int32_t species) {
  const WorldVisitor* found = nullptr;
  for (const WorldVisitor& visitor : visitors) {
    if (IsOf(visitor, species) && (found == nullptr || (found->species.empty() && !visitor.species.empty()))) {
      found = &visitor;
    }
  }
  return found;
}

// The entry, only while the player has what it needs and the garden may still have its variant.
const WorldVisitor* EntryNow(const std::vector<WorldVisitor>& visitors, int32_t species) {
  const WorldVisitor* const visitor = EntryOf(visitors, species);
  if (visitor == nullptr || !std::ranges::all_of(visitor->needs, [species](Need need) { return Has(species, need); })) {
    return nullptr;
  }
  return visitor->variant.empty() || variants::VariantAllowed(visitor->variant, species) ? visitor : nullptr;
}

// Whether a closed trap of the scene holds one of the species already, which isn't counted as caught before it is sent home.
bool IsInATrap(int32_t sceneId, int32_t species) {
  const ds::dsList2_s& list = *traps::trapsManagerGetTraps();
  const auto* const first = reinterpret_cast<const traps::trapData_s*>(list.base.get());
  return std::any_of(first, first + list.listSize, [&](const traps::trapData_s& trap) { return trap.sceneId == sceneId && trap.animalTrapped != 0 && trap.animalTag == species; });
}

}  // namespace

std::optional<bool> VisitorComes(int32_t sceneId, int32_t species) {
  const std::vector<WorldVisitor>* const visitors = ListOf(sceneId);
  return visitors != nullptr ? std::optional<bool>(EntryNow(*visitors, species) != nullptr) : std::nullopt;
}

bool AnyoneComes(const ModWorld& world) {
  if (!world.file.visitors) {
    return true;
  }
  for (uint32_t i = 0; i < tags::SpeciesCount(); ++i) {
    if (EntryNow(*world.file.visitors, tags::SpeciesTag(i)) != nullptr) {
      return true;
    }
  }
  return false;
}

void VisitorArrived(avatar::avatarInst_s* visitor, int32_t sceneId) {
  const std::optional<std::string> variant = VisitorVariant(sceneId, visitor->_pinata.tag);
  if (!variant) {
    return;
  }
  pinatas::GiveMissingParts(visitor);
  if (!variant->empty() && !variants::VariantGiveTo(visitor, *variant)) {
    platform::LogWarn("mods: a visitor of {} can't be {}", ModWorldOfScene(sceneId)->path, *variant);
  }
}

std::optional<bool> VisitorLikesBait(int32_t sceneId, int32_t species, int32_t baitTag) {
  const std::vector<WorldVisitor>* const visitors = ListOf(sceneId);
  if (visitors == nullptr) {
    return std::nullopt;
  }
  const WorldVisitor* const visitor = EntryNow(*visitors, species);
  if (visitor == nullptr || (!visitor->variant.empty() && IsInATrap(sceneId, species))) {
    return false;
  }
  return visitor->bait.empty() ? std::nullopt : std::optional<bool>(std::ranges::contains(visitor->baitTags, baitTag));
}

std::optional<int32_t> VisitorForTrap(int32_t sceneId, int32_t baitTag) {
  const std::vector<WorldVisitor>* const visitors = ListOf(sceneId);
  if (visitors == nullptr) {
    return std::nullopt;
  }
  struct Choice {
    int32_t species;
    int64_t upTo;
  };
  std::vector<Choice> choices;
  int64_t total = 0;
  for (uint32_t i = 0; i < tags::SpeciesCount(); ++i) {
    const int32_t species = tags::SpeciesTag(i);
    const WorldVisitor* const visitor = EntryNow(*visitors, species);
    if (visitor != nullptr && visitor->weight > 0 && (visitor->bait.empty() || std::ranges::contains(visitor->baitTags, baitTag))) {
      choices.push_back({species, total += visitor->weight});
    }
  }
  const double part = static_cast<double>(ml::mlRndInstStepOneToTwo(ml::mlRndGetGlobalPtr())) - 1.0;
  const double roll = part * static_cast<double>(std::max(total, kAllTraps));
  const auto caught = std::ranges::find_if(choices, [roll](const Choice& choice) { return roll < static_cast<double>(choice.upTo); });
  return caught != choices.end() ? caught->species : tags::kNullTag;
}

std::optional<std::string> VisitorVariant(int32_t sceneId, int32_t species) {
  if (sceneId < app::kFirstModTrapArea || ModWorldOfScene(sceneId) == nullptr) {
    return std::nullopt;
  }
  const std::vector<WorldVisitor>* const visitors = ListOf(sceneId);
  const WorldVisitor* const visitor = visitors != nullptr ? EntryNow(*visitors, species) : nullptr;
  return visitor != nullptr ? visitor->variant : std::string();
}

}  // namespace detip::native::modding::worlds
