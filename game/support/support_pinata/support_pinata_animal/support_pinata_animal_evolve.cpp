// support_pinata_animal_evolve, native: whether and how an animal can change (evolve into a variant, or into one of the
// tutorial's nine garden species), and the default, sand and ice texture variants an animal's body can wear.

#include <cstdint>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/requirements/requirements.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_animal_support.h"
#include "game/support/support_pinata_animal_types.h"

namespace detip::native::support {

using namespace pinata_animal;

namespace {

// The pinata body flag that lets a resting or hungry animal still evolve and act (+1120).
constexpr uint32_t kFlagCanAct = 1120 - 1040;

constexpr const char* kSwapName = "swap";  // 0x8212E0FC: the texture the variant overrides

constexpr int32_t kClassAnimal = 0;
constexpr int32_t kClassHungryAnimal = 2;
constexpr int32_t kTagGardenSpeciesEvolver = 131;  // the animal that evolves into one of the garden's nine species
constexpr int32_t kTagNoEvolve = 29;
constexpr int32_t kGardenSpeciesCount = 9;

// The requirement ids the evolve checks look up: the evolution (10), the three variants (13 to 15), and the id a
// default requirement may stand in for (2).
constexpr uint32_t kRequirementEvolve = 10;
constexpr uint32_t kRequirementVariantFirst = 13;
constexpr uint32_t kRequirementDefault = 2;
constexpr int32_t kSetDragon = 32;
constexpr int32_t kSetAngry = 29;

// The index of the texture variant with this id, or kTextureVariantCount when there is none.
uint32_t FindVariant(uint32_t variant) {
  uint32_t i = 0;
  while (i < kTextureVariantCount && kTextureVariants[i].id != static_cast<int32_t>(variant)) {
    ++i;
  }
  return i;
}

}  // namespace

// supportPinataAnimalMayChange(actor) (native only, the start of supportPinataAnimalEvolveGetTypePossible as a question of
// its own): whether anything may happen, and a resting or hungry animal's body lets it change.
bool supportPinataAnimalMayChange(avatar::avatarInst_s* actor) {
  if (supportPinataScriptGetNothingHappens() != 0) {
    return false;
  }
  const int32_t tagClass = TagClassOf(actor);
  if (tagClass != kClassAnimal && tagClass != kClassHungryAnimal) {
    return true;
  }
  actor::actorBodyInst_s* body = Body(actor);
  return body == nullptr || BodyFlag(body, kFlagCanAct) != 0;
}

// supportPinataAnimalEvolveGetTypePossible(actor): what the animal can change into now. The garden species evolver
// gives 5 plus the first of the nine garden species whose requirements it meets; others give 2, 3 or 4 for the variant
// whose requirements they meet (variants themselves never), 1 when they meet the evolve requirements and the tag they
// evolve into is usable, and 0 for nothing (also while nothing may happen, while a resting or hungry animal's body
// says it cannot evolve, or without a player).
uint32_t supportPinataAnimalEvolveGetTypePossible(avatar::avatarInst_s* actor) {
  if (!supportPinataAnimalMayChange(actor)) {
    return 0;
  }
  player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  if (player == nullptr) {
    return 0;
  }
  player::playerHistory_s* progress = player::playerInstGetHistory(player);
  if (actor->_pinata.tag == kTagGardenSpeciesEvolver) {
    const garden::gardenMain_s* garden = garden::gardenMainGetGarden();
    for (int32_t i = 0; i < kGardenSpeciesCount; ++i) {
      const requirements::reqAnimal_Structure_s* requirement = garden::gardenMainGetSpeciesRequirement(garden, i);
      int32_t repeat = 0;
      if (requirement != nullptr && requirements::requirementsMet(ActorJuice(actor)->garden, requirement, nullptr, 0, actor, &repeat) != 0) {
        return static_cast<uint32_t>(i + 5);
      }
    }
    return 0;
  }
  if (supportPinataAnimalIsVariant(actor) == 0) {
    for (uint32_t i = 0; i < 3; ++i) {
      if (supportPinataAnimalEvolve_meCheckRequirements(actor, player, progress, kRequirementVariantFirst + i) != 0) {
        return i + 2;
      }
    }
  }
  if (supportPinataAnimalEvolve_meCheckRequirements(actor, player, progress, kRequirementEvolve) == 0) {
    return 0;
  }
  if (actor->_pinata.tag == kTagNoEvolve) {
    return 0;
  }
  return supportPinataTagIsUsable(stats::statsActorAnimalGetEvolveTag(ActorStats(actor))) != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_82559F98, supportPinataAnimalEvolveGetTypePossible);

// supportPinataAnimalEvolve_meCheckRequirements(actor, player, progress, id): requirementsMet on the requirement the
// id looks up, 0 when there is none. Id 2 on an animal that does not evolve by its own requirements (its juice's avatar
// is not mature), with no requirement set or one not of kind 32 or 29, uses the default requirement instead. player and
// progress are unused.
int32_t supportPinataAnimalEvolve_meCheckRequirements(avatar::avatarInst_s* actor, [[maybe_unused]] player::playerInst_s* player, [[maybe_unused]] player::playerHistory_s* progress, uint32_t id) {
  pinatajuice::pinatajuiceInst_s* juice = ActorJuice(actor);
  const requirements::requirementsManagerUnit_s* set = juice->requirementsUnit;
  bool lookUp = true;
  if (juice->avatar->_pinata.isMature == 0 && id == kRequirementDefault) {
    lookUp = set != nullptr && (set->tag == kSetDragon || set->tag == kSetAngry);
  }
  const requirements::reqAnimal_Structure_s* requirement = lookUp ? requirements::requirementsManagerLookUp(set, id) : requirements::requirementsGetWorkspace()->defaultRequirement.get();
  int32_t repeat = 0;
  if (requirement == nullptr) {
    return 0;
  }
  return requirements::requirementsMet(juice->garden, requirement, nullptr, 0, actor, &repeat);
}
DETIP_NATIVE(sub_8255A178, supportPinataAnimalEvolve_meCheckRequirements);

// meLoadTextureVariant(avatar, format, speciesName, variant) (name proposed): the variant's texture name printed from
// format and the species name into variant, a "swap" override made on the avatar's model and the texture opened into
// it. Retail quirk: when the texture cannot be opened and the override is null, the original still replaces and frees
// through the null override; a nonzero override is kept (and only the unit is cleared).
void meLoadTextureVariant(avatar::avatarInst_s* avatar, const char* format, const char* speciesName, entity::entityBodyPinataAnimalDragonTexture_s* variant) {
  asset::assetIdPrintf(variant->textureAid, format, speciesName);
  variant->texOverride = gl::glModelTexOverrideAlloc(avatar->_model.draw, kSwapName);
  void* unit = asset::assetManOpen(variant->textureAid);
  variant->data = unit;
  if (unit == nullptr) {
    if (variant->texOverride == nullptr) {
      gl::glModelTexOverrideReplaceTexture(nullptr, nullptr, 0);
      gl::glMemFree(nullptr);
      variant->texOverride = nullptr;
    }
    variant->data = nullptr;
    return;
  }
  gl::glModelTexOverrideReplaceTexture(variant->texOverride, unit, 0);
}
DETIP_NATIVE(sub_8255A3A8, meLoadTextureVariant);

// supportPinataAnimalSetTextureVariant(actor, body, variant) (name proposed): the body made to wear the texture variant
// with this id (1 default, 2 sand, 3 ice); nothing for an unknown id. Retail quirk: an actor without stats prints the
// species name from address 36.
void supportPinataAnimalSetTextureVariant(avatar::avatarInst_s* actor, entity::entityBodyPinataAnimalInst_s* body, uint32_t variant) {
  const uint32_t i = FindVariant(variant);
  if (i == kTextureVariantCount) {
    return;
  }
  meLoadTextureVariant(actor, kTextureVariants[i].format, ActorStats(actor)->assetModel, &body->textures[entity::kAnimalTextureVariant]);
}
DETIP_NATIVE(sub_8255A210, supportPinataAnimalSetTextureVariant);

// supportPinataAnimalGetTextureVariantIndex(actor) (name proposed): the index in the variant table of the texture the
// actor's body wears, 0 when it is none of them.
uint32_t supportPinataAnimalGetTextureVariantIndex(avatar::avatarInst_s* actor) {
  char name[entity::kAidTextSize];
  const char* speciesName = ActorStats(actor)->assetModel;
  for (uint32_t i = 0; i < kTextureVariantCount; ++i) {
    asset::assetIdPrintf(name, kTextureVariants[i].format, speciesName);
    if (gl::glStringCompare(AnimalBody(actor)->textures[entity::kAnimalTextureVariant].textureAid, name) == 0) {
      return i;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_8255A278, supportPinataAnimalGetTextureVariantIndex);

// supportPinataAnimalSetTextureVariantForTag(variant, avatar, tag, unit) (name proposed): the texture variant with this
// id for the species of tag loaded into unit for the avatar; nothing for an unknown id. Retail quirk: the stats unit is
// used and closed without a null check.
void supportPinataAnimalSetTextureVariantForTag(uint32_t variant, avatar::avatarInst_s* avatar, int32_t tag, entity::entityBodyPinataAnimalDragonTexture_s* unit) {
  const uint32_t i = FindVariant(variant);
  if (i == kTextureVariantCount) {
    return;
  }
  stats::statsManagerUnit_s* stats = StatsOpen(tag);
  meLoadTextureVariant(avatar, kTextureVariants[i].format, StatsData(stats)->assetModel, unit);
  StatsClose(stats);
}
DETIP_NATIVE(sub_8255A308, supportPinataAnimalSetTextureVariantForTag);

// supportPinataAnimalGetTextureVariant(actor) (name proposed): the id of the texture variant the actor's body wears, 0
// when it is none of them.
int32_t supportPinataAnimalGetTextureVariant(avatar::avatarInst_s* actor) {
  char name[entity::kAidTextSize];
  const char* speciesName = ActorStats(actor)->assetModel;
  for (uint32_t i = 0; i < kTextureVariantCount; ++i) {
    asset::assetIdPrintf(name, kTextureVariants[i].format, speciesName);
    if (gl::glStringCompare(AnimalBody(actor)->textures[entity::kAnimalTextureVariant].textureAid, name) == 0) {
      return kTextureVariants[i].id;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_8255A458, supportPinataAnimalGetTextureVariant);

// supportPinataAnimalGetBaseTag(tag) (name proposed): the species tag an animal tag shares its models and accessories
// with (ten animals map to another species); every other tag is its own.
int32_t supportPinataAnimalGetBaseTag(int32_t tag) {
  switch (tag) {
    case 4:
      return 54;
    case 31:
      return 3;
    case 35:
      return 113;
    case 37:
      return 16;
    case 41:
      return 101;
    case 47:
      return 43;
    case 48:
      return 96;
    case 49:
      return 85;
    case 50:
      return 52;
    case 51:
      return 121;
    default:
      return tag;
  }
}
DETIP_NATIVE(sub_8255A4E8, supportPinataAnimalGetBaseTag);

}  // namespace detip::native::support
