// scene_pinata_foodsource_search, native: finding the closest food source in the scene's partition, by type and
// region or through the full custom search (who may eat it, what it is attached to, the eater's requirements and a
// callback of the caller's own).

#include <cmath>
#include <cstdint>
#include <limits>

#include "game/modding/variants/variant_meals.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/requirements/requirements.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_pinata_foodsource_pending.h"
#include "game/scene/scene_types.h"
#include "core/native.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::scene {

namespace {

constexpr int32_t kAnyType = -1;
constexpr uint32_t kRegionGarden = 2;
constexpr uint32_t kRegionSimpleSearch = 3;

// The classes whose sources are asked whether they can be eaten (message 284, the answer at +4): fruit trees and
// flower heads.
constexpr int32_t kClassFruitTree = 21;
constexpr int32_t kClassFlowerHead = 35;
constexpr uint32_t kMsgCanBeEaten = 284;

struct AnswerMsg {
  obj::objMsg_s head;
  int32_t answer;
};

constexpr float kNoRadius = std::numeric_limits<float>::max();       // 0x82161304: FLT_MAX

// The source a partition entry stands for.
scenePinataFoodSource_s* SourceOf(const scenePartitionInst_s* entry) {
  void* const object = entry->object;
  return static_cast<scenePinataFoodSource_s*>(object);
}

// The garden an avatar belongs to (its juice's), null for none.
garden::gardenMain_s* AvatarGarden(const avatar::avatarInst_s* avatar) {
  const pinatajuice::pinatajuiceInst_s* const juice = avatar::avatarInstGetJuice(avatar);
  return juice != nullptr ? juice->garden.get() : nullptr;
}

// The region workspace of a garden's scene, which the garden's regions are tested against.
sceneRegionWorkspace_s* GardenRegions(const garden::gardenMain_s* garden) {
  return &garden::gardenMainGetScene(garden)->region;
}

// The flags a source must have to be found: in the partition, valid and enabled.
bool Findable(uint32_t flags) {
  return (flags & kFoodSourceExists) != 0 && (flags & kFoodSourceValid) != 0 && (flags & kFoodSourceEnabled) != 0;
}

// The source's type matches, or any type is wanted.
bool TypeMatches(uint32_t flags, int32_t type) {
  return type == kAnyType || static_cast<int32_t>(flags >> kFoodSourceTypeShift) == type;
}

}  // namespace

// meCustomCallback(entry, data): whether the custom search keeps the source: findable, not invalid when asked (the
// skip test is on scenePinataFoodSourceGetValid's 1), its avatar in a scene and not the eater, attached to the wanted
// avatar (and that one no decoy), of the type, in the garden, edible for a fruit tree or flower head, meeting the
// eater's requirements, and kept by the caller's callback.
int32_t meCustomCallback(scenePartitionInst_s* entry, void* data) {
  const auto* const search = static_cast<const scenePinataFoodSourceSearch_s*>(data);
  scenePinataFoodSource_s* const source = SourceOf(entry);
  avatar::avatarInst_s* const eater = search->eater;
  avatar::avatarInst_s* const attachedTo = search->attachedTo;
  if (source == nullptr || !Findable(source->flags)) {
    return 0;
  }
  if (search->skipInvalid != 0 && scenePinataFoodSourceGetValid(source) != 0) {
    return 0;
  }
  avatar::avatarInst_s* const avatar = source->avatar;
  if (avatar::avatarInstGetScene(avatar) == nullptr || avatar == eater) {
    return 0;
  }
  // Native only: what a mod's variant is made of may be food the player has to give, which comes with what it is on.
  if (attachedTo == nullptr && eater != nullptr && modding::variants::EatenOnlyWhenFed(eater->_pinata.tag, avatar->_pinata.tag)) {
    return 0;
  }
  if (attachedTo != nullptr) {
    if (attachedTo != avatar && support::supportPinataMsg_Send_GetParentAttachedTo(avatar, 0) != attachedTo) {
      return 0;
    }
    if (support::supportPinataObjIsDecoy(attachedTo) != 0) {
      return 0;
    }
  }
  if (!TypeMatches(source->flags, search->type)) {
    return 0;
  }
  ml::mlVec pos;
  avatar::avatarPosGet(avatar, &pos);
  if (garden::gardenRegionContainsPosition(GardenRegions(AvatarGarden(avatar)), &pos, kRegionGarden) == 0) {
    return 0;
  }
  const int32_t avatarClass = static_cast<int32_t>(avatar::avatarInstGetClass(avatar));
  if (avatarClass == kClassFruitTree || avatarClass == kClassFlowerHead) {
    AnswerMsg msg{};
    obj::objMsgInit(&msg.head, kMsgCanBeEaten);
    msg.answer = 0;
    obj::objInstSendMsg(reinterpret_cast<obj::objInst_s*>(avatar), &msg.head);
    if (msg.answer == 0) {
      return 0;
    }
  }
  if (requirements::requirementsMet(AvatarGarden(avatar), search->requirements, avatar, search->requirementsData, eater, nullptr) == 0) {
    return 0;
  }
  if (search->callback == nullptr) {
    return 1;
  }
  return search->callback(source, search->callbackData) != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_82540028, meCustomCallback);

// scenePinataFoodSourceSearchFindClosestCustom(avatar, pos, distanceOut, radius, requirements, requirementsData, type,
// attachedTo, unused, callback, callbackData): the closest source within radius (any distance for none above zero) of
// pos (the avatar's position without one) that meCustomCallback keeps; *distanceOut its distance when asked. Null for
// none.
scenePinataFoodSource_s* scenePinataFoodSourceSearchFindClosestCustom(avatar::avatarInst_s* avatar, const ml::mlVec* pos, float* distanceOut, float radius, const requirements::reqAnimal_Structure_s* requirements, uint32_t requirementsData, int32_t type, avatar::avatarInst_s* attachedTo, [[maybe_unused]] uint32_t unused, scenePinataFoodSourceSearchFunc callback, void* callbackData) {
  const uint32_t mask = type == kFoodSourceTypeDrink ? kFoodSourceDrinkListMask : kFoodSourceListMask;
  scenePinataFoodSourceSearch_s search{};
  search.eater = avatar;
  search.requirements = requirements;
  search.requirementsData = requirementsData;
  search.type = type;
  search.attachedTo = attachedTo;
  search.skipInvalid = 1;
  search.callback = callback;
  search.callbackData = callbackData;
  ml::mlVec at;
  if (pos != nullptr) {
    at = *pos;
  } else {
    avatar::avatarPosGet(avatar, &at);
  }
  if (!(radius > 0.0f)) {
    radius = kNoRadius;
  }
  // The original's third argument is a 1 left from the search's set up; the partition search does not read it.
  const scenePartitionInst_s* const found = scenePartitionFindClosest(&avatar::avatarInstGetScene(avatar)->partition, &at, 1, mask, meCustomCallback, &search, radius);
  if (found == nullptr) {
    return nullptr;
  }
  scenePinataFoodSource_s* const source = SourceOf(found);
  if (source == nullptr || distanceOut == nullptr) {
    return source;
  }
  const ml::mlVec& base = source->partition.cylinder.base;
  const float sum = DistanceSq(at, base);
  *distanceOut = std::sqrt(sum);
  return source;
}
DETIP_NATIVE(sub_82540208, scenePinataFoodSourceSearchFindClosestCustom);

// meCheckTypeCallback(entry, data): whether the type search keeps the source: findable, of the type, and for a region
// one whose test of the source's position against its avatar's garden does not give the rejecting answer.
int32_t meCheckTypeCallback(scenePartitionInst_s* entry, void* data) {
  const auto* const search = static_cast<const scenePinataFoodSourceSearch_s*>(data);
  const scenePinataFoodSource_s* const source = SourceOf(entry);
  if (search == nullptr || source == nullptr) {
    return 0;
  }
  const uint32_t flags = source->flags;
  if (!Findable(flags) || !TypeMatches(flags, search->type)) {
    return 0;
  }
  const uint32_t region = search->region;
  const ml::mlVec pos = source->partition.cylinder.base;
  const avatar::avatarInst_s* const avatar = source->avatar;
  if (region == 0) {
    return 1;
  }
  int32_t answer;
  if (search->exclusive != 0) {
    answer = garden::gardenRegionContainsPositionMutuallyExclusive(AvatarGarden(avatar), region, &pos);
  } else {
    answer = garden::gardenRegionContainsPosition(GardenRegions(AvatarGarden(avatar)), &pos, region);
  }
  return answer == search->rejectAnswer ? 0 : 1;
}
DETIP_NATIVE(sub_82540340, meCheckTypeCallback);

// scenePinataFoodSourceSearchFindClosestSimpleByType(scene, pos, distanceOut, unused, unused, exclusive, rejectAnswer):
// the closest drink (type 9) to pos at any distance that meCheckTypeCallback keeps, tested against region 3;
// *distanceOut its distance when asked. Null for none.
scenePinataFoodSource_s* scenePinataFoodSourceSearchFindClosestSimpleByType(app::appScene_s* scene, const ml::mlVec* pos, float* distanceOut, [[maybe_unused]] uint32_t unused3, [[maybe_unused]] uint32_t unused4, int32_t exclusive, int32_t rejectAnswer) {
  scenePinataFoodSourceSearch_s search{};
  search.exclusive = exclusive;
  search.rejectAnswer = rejectAnswer;
  search.region = kRegionSimpleSearch;
  search.type = kFoodSourceTypeDrink;
  // The original's third argument is the caller's distanceOut; the partition search does not read it.
  const scenePartitionInst_s* const found = scenePartitionFindClosest(&scene->partition, pos, 0, kFoodSourceDrinkListMask, meCheckTypeCallback, &search, kNoRadius);
  if (found == nullptr) {
    return nullptr;
  }
  scenePinataFoodSource_s* const source = SourceOf(found);
  if (source == nullptr || distanceOut == nullptr) {
    return source;
  }
  const ml::mlVec& base = source->partition.cylinder.base;
  const float sum = DistanceSq(*pos, base);
  *distanceOut = std::sqrt(sum);
  return source;
}
DETIP_NATIVE(sub_82540470, scenePinataFoodSourceSearchFindClosestSimpleByType);

}  // namespace detip::native::scene
