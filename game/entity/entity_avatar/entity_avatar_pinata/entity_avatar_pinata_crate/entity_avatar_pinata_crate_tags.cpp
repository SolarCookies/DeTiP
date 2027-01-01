// entity_avatar_pinata_crate_tags, native only: the mod tags in the create params a crate's units hold. See
// entity_avatar_pinata_crate_tags.h.

#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate_tags.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_biftree/entity_avatar_pinata_biftree_create.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bifplant/entity_avatar_pinata_bifplant_create.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bifplant/entity_avatar_pinata_bifplant_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate_create.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_egg/entity_avatar_pinata_egg.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_egg/entity_avatar_pinata_egg_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fruit/entity_avatar_pinata_fruit_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_produce/entity_avatar_pinata_produce_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_seed/entity_avatar_pinata_seed_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_vegetable/entity_avatar_pinata_vegetable_types.h"
#include "game/net/net_sync/net_sync_bif_parts.h"
#include "game/pinataactor/pinataactor_accessory_types.h"
#include "game/pinataavatar/pinataavatar_netsync.h"
#include "game/requirements/requirements_types.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_sweet.h"
#include "game/support/support_pinata_sweet_types.h"
#include "game/tags/tags.h"

namespace detip::native::entity {

namespace {

// The classes whose params hold tags of their own (obj_def.cpp's table).
constexpr uint32_t kDefIdPinataActor = 19;
constexpr uint32_t kDefIdFruit = 28;
constexpr uint32_t kDefIdEgg = 29;
constexpr uint32_t kDefIdProduce = 31;
constexpr uint32_t kDefIdSweet = 33;
constexpr uint32_t kDefIdTree = 37;
constexpr uint32_t kDefIdPlant = 38;
constexpr uint32_t kDefIdSeed = 40;
constexpr uint32_t kDefIdCrate = 45;
constexpr uint32_t kDefIdVegetable = 53;
constexpr uint32_t kDefIdLifeSweet = 54;

using tags::NoteWord;
using tags::RawRole;

void NoteActor(tags::RawTags* found, const uint8_t* bytes) {
  using Params = pinataactor::pinataactorDOV2CreateParams_s;
  const auto* params = reinterpret_cast<const Params*>(bytes);
  NoteWord(found, bytes, offsetof(Params, spawnTag), RawRole::kOwn);
  NoteWord(found, bytes, offsetof(Params, tag), RawRole::kOwn);
  for (uint32_t i = 0; i < pinataactor::kCreateAccessorySlots; ++i) {
    NoteWord(found, bytes, static_cast<uint32_t>(offsetof(Params, accessoryTags) + i * sizeof(int32_t)), RawRole::kAccessory);
  }
  NoteWord(found, bytes, offsetof(Params, transmutedFrom), RawRole::kReference);
  for (uint32_t i = 0; i < params->memoryCount && (i + 1) * sizeof(requirements::requirementsMemory_s) <= sizeof(params->memories); ++i) {
    NoteWord(found, bytes, static_cast<uint32_t>(offsetof(Params, memories) + i * sizeof(requirements::requirementsMemory_s) + offsetof(requirements::requirementsMemory_s, tag)), RawRole::kReference);
  }
}

void NoteAvatar(tags::RawTags* found, const uint8_t* bytes) {
  using Params = pinataavatar::pinataavatarDOV2NetSyncCreateParams_s;
  NoteWord(found, bytes, offsetof(Params, tag), RawRole::kOwn);
  NoteWord(found, bytes, static_cast<uint32_t>(offsetof(Params, juice) + offsetof(pinatajuice::pinatajuiceDOV2NetSyncCreateData_s, tagBeforeTransmute)), RawRole::kReference);
}

// What a tag field holds for no tag.
constexpr int32_t kTagNone = 1;
constexpr int32_t kTagNoAccessory = 1903;
constexpr int32_t kTagNotTamed = 0;

// The tags a crate's message may have for the game's own plain ones, which it makes a received crate for
// (_entityAvatarPinataCrateDOV2NetSyncCreateExecute).
constexpr int32_t kTagPlainA = 170;
constexpr int32_t kTagPlainB = 182;

constexpr int32_t kTagCoins = 2148;  // what a crate with coins has for an accessory

constexpr int32_t kClassAnimal = 0;
constexpr int32_t kClassAccessory = 4;

// Some tags of the game's are only names, for things that were never made.
bool HasStats(int32_t tag) {
  stats::statsManagerUnit_s* const unit = tags::IsTag(tag) ? stats::meLoadStats(tag) : nullptr;
  if (unit != nullptr) {
    --unit->refCount;
  }
  return unit != nullptr;
}

// A tag's stats while this lives, which a tag HasStats says yes to has.
class OpenStats {
 public:
  explicit OpenStats(int32_t tag) : unit_(stats::meLoadStats(tag)) {}
  ~OpenStats() { --unit_->refCount; }
  OpenStats(const OpenStats&) = delete;
  OpenStats& operator=(const OpenStats&) = delete;

  template <typename Stats>
  const Stats* As() const {
    return stats::StatsAs<Stats>(unit_->common.get());
  }

 private:
  stats::statsManagerUnit_s* unit_;
};

bool IsMadeOf(int32_t tag, uint32_t defId) {
  return HasStats(tag) && support::supportPinataCreateGetDefId(tag) == defId;
}

// Whether a tag's things are of a class, and the game packs them.
bool CanBePackedAs(int32_t tag, uint32_t defId) {
  return IsMadeOf(tag, defId) && support::supportPinataTagCanGoInCrate(tag, support::supportPinataTagClassify(tag));
}

bool IsCrateTag(int32_t tag) {
  return tag == kTagPlainA || tag == kTagPlainB || IsMadeOf(tag, kDefIdCrate);
}

bool LabelCanBeDrawn(const support::supportPinataLabelReceived_s& label) {
  return label.valid == 0 || support::supportPinataLabelCanBeDrawn(reinterpret_cast<const support::supportPinataLabelRawData_s*>(label.elements));
}

bool IsAccessory(int32_t tag, int32_t colour) {
  return HasStats(tag) && support::supportPinataTagClassify(tag) == kClassAccessory && colour >= 0 && colour < pinataactor::kAccessoryColours;
}

bool ActorCanBeMade(const pinataactor::pinataactorDOV2CreateParams_s* actor) {
  if (!CanBePackedAs(actor->spawnTag, kDefIdPinataActor) || (actor->tag != kTagNotTamed && !CanBePackedAs(actor->tag, kDefIdPinataActor))) {
    return false;
  }
  for (uint32_t slot = 0; slot < pinataactor::kCreateAccessorySlots; ++slot) {
    if (actor->accessoryTags[slot] != kTagNoAccessory && !IsAccessory(actor->accessoryTags[slot], actor->accessoryColours[slot])) {
      return false;
    }
  }
  if (actor->hasOriginalOwnersLabel != 0 && !support::supportPinataLabelCanBeDrawn(reinterpret_cast<const support::supportPinataLabelRawData_s*>(actor->originalOwnersLabel))) {
    return false;
  }
  return actor->memoryCount <= sizeof(actor->memories) / sizeof(requirements::requirementsMemory_s);
}

bool IsGrowthStageOf(int32_t stage, const stats::statsAvatarBifCommon_s& flora) {
  return stage >= 0 && stage <= flora.numGrowthStages;
}

// The modes only a vegetable is in, from its ripening to its old age (_entityAvatarPinataBifPlantInstSetMode); no other plant has
// the animations.
bool IsVegetableMode(int32_t mode) {
  return mode >= 6 && mode <= 9;
}

// The mode of a plant that is being eaten.
constexpr int32_t kPlantModeBeingEaten = 17;

// The modes of a class in which its things go away. One made in such a mode is deleted before the crate has it.
struct LeavingModes {
  uint32_t defId;
  size_t at;       // of the class's modes, one after the other, in its version 2 create params
  uint32_t count;  // of them
  std::vector<int32_t> modes;
};

const LeavingModes* LeavingModesOf(uint32_t defId) {
  static const std::vector<LeavingModes> classes = {
      {kDefIdFruit, offsetof(entityAvatarPinataFruitDOV2CreateParams_s, fruit.mode), 4, {kFruitModeDie, kFruitModeBeingEaten, kFruitModeDestroyed}},
      {kDefIdEgg, entityAvatarPinataEggDOV2ModeOffset(), 2, {kEggModeBreak, kEggModeBreakTwin, kEggModeSmashed, kEggModeEaten, kEggModeHatched, kEggModeGone}},
      {kDefIdProduce, offsetof(entityAvatarPinataProduceCreateParams_s, mode), 2, {kProduceModeBeingEaten}},
      {kDefIdSweet, offsetof(support::supportPinataAvatarSweetDOV2CreateParams_s, mode), 3, {support::kSweetModeBroken, support::kSweetModeEaten}},
      {kDefIdLifeSweet, offsetof(support::supportPinataAvatarSweetDOV2CreateParams_s, mode), 3, {support::kSweetModeBroken, support::kSweetModeEaten}},
      {kDefIdSeed, offsetof(entityAvatarPinataSeedDOV2CreateParams_s, seed.seed.mode), 4, {kSeedModeDie, kSeedModeBeingEaten}},
      {kDefIdVegetable, offsetof(entityAvatarPinataVegetableDOV2CreateParams_s, vegetable.part.mode), 4, {kVegetableModeKilled, kVegetableModeExploded, kVegetableModeEaten}},
  };
  const auto found = std::ranges::find(classes, defId, &LeavingModes::defId);
  return found != classes.end() ? &*found : nullptr;
}

bool IsLeaving(const obj::objNetSyncCreateParams_s* stored) {
  const LeavingModes* const leaving = LeavingModesOf(stored->defId);
  for (uint32_t i = 0; leaving != nullptr && i < leaving->count; ++i) {
    int32_t mode = 0;
    std::memcpy(&mode, reinterpret_cast<const uint8_t*>(stored) + leaving->at + i * sizeof(mode), sizeof(mode));
    if (std::ranges::contains(leaving->modes, mode)) {
      return true;
    }
  }
  return false;
}

bool PlantCanBeMade(int32_t tag, const plant::plantCreatePart_s& part) {
  const OpenStats open(tag);
  const auto* const plant = open.As<stats::statsAvatarBifPlant_s>();
  const bool isVegetable = (plant->plantMask & kBifPlantStatsVegetable) != 0;
  for (const int32_t mode : {part.mode, part.wantedMode, part.prevMode}) {
    if (mode == kPlantModeBeingEaten || (IsVegetableMode(mode) && !isVegetable)) {
      return false;
    }
  }
  return IsGrowthStageOf(part.curGrowthStage, plant->bifcommon);
}

bool TreeCanBeMade(int32_t tag, const entityAvatarPinataBifTreeCreatePart_s& part) {
  const OpenStats open(tag);
  return IsGrowthStageOf(part.curGrowthStage, open.As<stats::statsAvatarBifTree_s>()->bifcommon);
}

// An egg not placed yet has no baby, and takes its own kind's then.
bool EggCanBeMade(const obj::objNetSyncCreateParams_s* egg) {
  int32_t baby = 0;
  std::memcpy(&baby, reinterpret_cast<const uint8_t*>(egg) + entityAvatarPinataEggDOV2BabyTagOffset(), sizeof(baby));
  return baby == kTagNone || (HasStats(baby) && support::supportPinataTagClassify(baby) == kClassAnimal);
}

bool StoredCanBeMade(const obj::objNetSyncCreateParams_s* stored) {
  if (stored->defId == kDefIdPinataActor) {
    return ActorCanBeMade(reinterpret_cast<const pinataactor::pinataactorDOV2CreateParams_s*>(stored));
  }
  const auto* const avatar = reinterpret_cast<const pinataavatar::pinataavatarDOV2NetSyncCreateParams_s*>(stored);
  if (!CanBePackedAs(avatar->tag, stored->defId) || IsLeaving(stored) || !LabelCanBeDrawn(avatar->juice.label)) {
    return false;
  }
  switch (stored->defId) {
    case kDefIdEgg:
      return EggCanBeMade(stored);
    case kDefIdPlant:
      return PlantCanBeMade(avatar->tag, reinterpret_cast<const plant::plantDOV2CreateParams_s*>(stored)->part);
    case kDefIdTree:
      return TreeCanBeMade(avatar->tag, reinterpret_cast<const entityAvatarPinataBifTreeDOV2CreateParams_s*>(stored)->part);
    default:
      return true;
  }
}

}  // namespace

tags::RawTags CrateParamsTags(const obj::objNetSyncCreateParams_s* params) {
  tags::RawTags found;
  if (!tags::AnyModTags() || params == nullptr || params->versionNumber != obj::kNetSyncVersion2) {
    return found;
  }
  const uint8_t* const bytes = reinterpret_cast<const uint8_t*>(params);
  if (params->defId == kDefIdPinataActor) {
    NoteActor(&found, bytes);
    return found;
  }
  if (params->size < sizeof(pinataavatar::pinataavatarDOV2NetSyncCreateParams_s)) {
    return found;
  }
  NoteAvatar(&found, bytes);
  if (params->defId == kDefIdEgg) {
    NoteWord(&found, bytes, entityAvatarPinataEggDOV2BabyTagOffset(), RawRole::kOwn);
  } else if (params->defId == kDefIdPlant) {
    net::netSyncDOV2BifNoteTags(bytes, offsetof(plant::plantDOV2CreateParams_s, bif), &found);
  } else if (params->defId == kDefIdTree) {
    net::netSyncDOV2BifNoteTags(bytes, offsetof(entityAvatarPinataBifTreeDOV2CreateParams_s, bif), &found);
  }
  return found;
}

bool CrateParamsCanBeMade(const obj::objNetSyncCreateParams_s* crate) {
  const auto* const params = reinterpret_cast<const crate::crateDOV2CreateParams_s*>(crate);
  const bool holdsAccessory = params->accessoryTag != kTagNone && params->accessoryTag != kTagCoins;
  if (!IsCrateTag(params->tag) || !LabelCanBeDrawn(params->label) || (holdsAccessory && !IsAccessory(params->accessoryTag, params->accessoryColour))) {
    return false;
  }
  const uint32_t* const table = crate::StoredTable(crate, crate::kDOV2FixedSize);
  for (uint32_t i = 0; i < params->count; ++i) {
    if (!StoredCanBeMade(crate::StoredParams(crate, table[i]))) {
      return false;
    }
  }
  return true;
}

}  // namespace detip::native::entity
