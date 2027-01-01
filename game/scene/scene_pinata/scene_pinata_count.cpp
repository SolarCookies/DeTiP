// scene_pinata_count, native: counting the pinata garden's objects: the candidates of a scene's actor or avatar list
// that pass a tag, class, search filter, residency, size, maturity, kind, garden region, value, logical size, accessory
// and tag limit test.

#include "game/scene/scene_region.h"

#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_region_pending.h"
#include "game/scene/scene_types.h"
#include "core/native.h"

namespace detip::native::scene {

namespace {

// The any values of the tests: the class (supportPinataTagClass_e 46, also no class), the tag, a residency that
// matches either, the maturity bit, the kind (a juice's owner), and the accessory message's "ask nothing".
constexpr int32_t kClassAny = 46;
constexpr int32_t kTagAny = 1;
constexpr int32_t kResidencyEither = 3;
constexpr uint32_t kMaturityAny = 1;
constexpr uint32_t kKindAny = 10;
constexpr uint32_t kKindNoJuice = 7;
constexpr int32_t kAccessoryAny = 1;

// The object type of the classes whose objects are on the scene's actor list (supportPinataTagClassObjType); the others
// are found on its avatar list.
constexpr int32_t kObjTypeActor = 1;

// The garden's regions a candidate has to stand in one of.
constexpr uint32_t kGardenRegions = 4;

// A juice whose size (pinatajuiceInst_s.health, +0x2C) is below one half is small (2), else large (1).
constexpr float kSmallSize = 0.5f;  // 0x820CC70C
constexpr int32_t kSizeLarge = 1;
constexpr int32_t kSizeSmall = 2;

// objMsgId_PinataActor_HasAccessory: whether the candidate has the accessory, answered at +8.
constexpr uint32_t kMsgHasAccessory = 501;
struct HasAccessoryMsg_s {
  obj::objMsg_s msg;
  int32_t accessory;
  int32_t answer;
};

// objMsgId_PinataObj_GetNumObjectsOnAvatar: how many objects the candidate counts for.
constexpr uint32_t kMsgGetNumObjectsOnAvatar = 640;
struct NumObjectsMsg_s {
  obj::objMsg_s msg;
  uint32_t count;
};

// Whether the avatar is waiting to be deleted (on the scene's delete list).
bool IsRemoving(const avatar::avatarInst_s* avatar) {
  return avatar::avatarInstGetDeleteListNode(avatar)->prevPtr != nullptr;
}

// The test and the count of one list of the scene, its nodes turned into their avatars by avatarOf: each candidate
// counts once, or what it answers to message 640 with countOnAvatar. The candidate test gets the counter's arguments and
// 0 for its tag limit test.
template <typename AvatarOf>
int32_t CountList(ds::dsLinkedListNode_s* node, AvatarOf avatarOf, int32_t tag, int32_t tagClass, const scenePinataSearchFlags_s* filter, uint32_t size, uint32_t residency, uint32_t maturity, uint32_t minValue, uint32_t minSize, uint32_t unused, uint32_t kind, uint32_t accessory, uint32_t countOnAvatar) {
  int32_t count = 0;
  while (node != nullptr && IsRemoving(avatarOf(node))) {
    node = node->nextPtr;
  }
  while (node != nullptr) {
    avatar::avatarInst_s* const object = avatarOf(node);
    if (scenePinataCountIsCandidateAcceptable(object, tag, tagClass, filter, static_cast<int32_t>(size), static_cast<int32_t>(residency), maturity, static_cast<int32_t>(minValue), unused, static_cast<int32_t>(minSize), kind, static_cast<int32_t>(accessory), 0) != 0) {
      if (countOnAvatar != 0) {
        NumObjectsMsg_s msg;
        obj::objMsgInit(&msg.msg, kMsgGetNumObjectsOnAvatar);
        msg.count = 0;
        obj::objInstSendMsg(reinterpret_cast<obj::objInst_s*>(object), &msg.msg);
        count += static_cast<int32_t>(msg.count);
      } else {
        ++count;
      }
    }
    node = node->nextPtr;
    while (node != nullptr && IsRemoving(avatarOf(node))) {
      node = node->nextPtr;
    }
  }
  return count;
}

}  // namespace

// scenePinataCountGetNumWithTag(sceneId, tag, filter, size, residency, maturity): the objects of the tag in the app
// scene with the id, for any class, value, logical size, kind and accessory, each counted once.
int32_t scenePinataCountGetNumWithTag(int32_t sceneId, int32_t tag, const scenePinataSearchFlags_s* filter, uint32_t size, uint32_t residency, uint32_t maturity) {
  return scenePinataCount_meCountSceneObjects(sceneId, tag, kClassAny, filter, size, residency, maturity, 0, 0, 0, kKindAny, kAccessoryAny, 0, 0);
}
DETIP_NATIVE(sub_8253D218, scenePinataCountGetNumWithTag);

// scenePinataCount_meCountSceneObjects(sceneId, tag, tagClass, filter, size, residency, maturity, minValue, minSize,
// unused, kind, accessory, countOnAvatar, unused2): the candidates in the app scene with the id that pass
// scenePinataCountIsCandidateAcceptable: its actors when the tag's class keeps them there, else its avatars. Each
// counts once, or what it answers to message 640 with countOnAvatar; 0 when no unit has the scene. unused is handed to
// the candidate test, which does not read it; unused2 is not read.
int32_t scenePinataCount_meCountSceneObjects(int32_t sceneId, int32_t tag, int32_t tagClass, const scenePinataSearchFlags_s* filter, uint32_t size, uint32_t residency, uint32_t maturity, uint32_t minValue, uint32_t minSize, uint32_t unused, uint32_t kind, uint32_t accessory, uint32_t countOnAvatar, [[maybe_unused]] uint32_t unused2) {
  const int32_t tagClassOfTag = support::supportPinataTagClassify(tag);
  const int32_t objType = tagClassOfTag != kClassAny ? support::supportPinataTagClassObjType(static_cast<uint32_t>(tagClassOfTag)) : 0;
  app::appScene_s* const scene = app::appSceneGetSceneById(sceneId);
  if (scene == nullptr) {
    return 0;
  }
  if (objType == kObjTypeActor) {
    return CountList(scene->obj.actorListSentinel.nextPtr, avatar::avatarInstFromSceneListNode, tag, tagClass, filter, size, residency, maturity, minValue, minSize, unused, kind, accessory, countOnAvatar);
  }
  return CountList(scene->obj.avatarListSentinel.nextPtr, avatar::avatarInstFromListNode, tag, tagClass, filter, size, residency, maturity, minValue, minSize, unused, kind, accessory, countOnAvatar);
}
DETIP_NATIVE(sub_8253D280, scenePinataCount_meCountSceneObjects);

// scenePinataCountIsCandidateAcceptable(avatar, tag, tagClass, filter, size, residency, maturity, minValue, unused,
// minSize, kind, accessory, tagLimited): whether the avatar passes every test given: its class (never the any class
// itself) and tag, the search filter against the host player, its residency (either matches), its size (1 large, 2
// small), its maturity (bit 1 any), its kind (its juice's owner, 10 any), that it stands in one of the garden's four
// regions, its value and logical size at least the minimums, its answer to message 501 for the accessory (1 asks
// nothing) and, with tagLimited, that its tag counts towards the tag limit. The size and the garden read the juice
// unchecked, as the original does.
int32_t scenePinataCountIsCandidateAcceptable(avatar::avatarInst_s* avatar, int32_t tag, int32_t tagClass, const scenePinataSearchFlags_s* filter, int32_t size, int32_t residency, uint32_t maturity, int32_t minValue, [[maybe_unused]] uint32_t unused, int32_t minSize, uint32_t kind, int32_t accessory, int32_t tagLimited) {
  const int32_t avatarClass = static_cast<int32_t>(avatar::avatarInstGetType(avatar));
  if (avatarClass == kClassAny) {
    return 0;
  }
  const int32_t avatarTag = avatar::avatarInstGetTag(avatar);
  if (tagClass != kClassAny && tagClass != avatarClass) {
    return 0;
  }
  if (tag != kTagAny && tag != avatarTag) {
    return 0;
  }
  player::playerInst_s* const host = player::playerMainGetHost();
  if (scenePinataSearchFlagsTestAvatarAgainst(avatar, filter, 0, host) == 0) {
    return 0;
  }
  if (residency != 0) {
    const int32_t actual = support::supportPinataObjGetResidency(avatar);
    if (actual != residency && actual != kResidencyEither) {
      return 0;
    }
  }
  if (size != 0) {
    const int32_t actual = avatar::avatarInstGetJuice(avatar)->health < kSmallSize ? kSizeSmall : kSizeLarge;
    if (actual != size) {
      return 0;
    }
  }
  if ((maturity & kMaturityAny) == 0) {
    const uint32_t actual = support::supportPinataObjGetMaturity(avatar);
    if ((actual & maturity) == 0 && actual != 0) {
      return 0;
    }
  }
  if (kind != kKindAny) {
    const pinatajuice::pinatajuiceInst_s* const juice = avatar::avatarInstGetJuice(avatar);
    const uint32_t actual = juice != nullptr ? static_cast<uint32_t>(juice->owner) : kKindNoJuice;
    if (kind != actual) {
      return 0;
    }
  }
  ml::mlVec pos;
  avatar::avatarPosGet(avatar, &pos);
  const pinatajuice::pinatajuiceInst_s* const juice = avatar::avatarInstGetJuice(avatar);
  const garden::gardenMain_s* const gardenMain = juice != nullptr ? juice->garden.get() : nullptr;
  bool inGarden = false;
  for (uint32_t region = 0; region < kGardenRegions; ++region) {
    if (garden::gardenRegionContainsPosition(&garden::gardenMainGetScene(gardenMain)->region, &pos, region) != 0) {
      inGarden = true;
      break;
    }
  }
  if (!inGarden) {
    return 0;
  }
  if (minValue != 0 && support::supportPinataMsg_Send_CalculateValue(avatar, 0, 0) < minValue) {
    return 0;
  }
  if (minSize != 0 && static_cast<int32_t>(support::supportPinataMsg_Send_GetLogicalSize(avatar)) < minSize) {
    return 0;
  }
  if (accessory != kAccessoryAny) {
    HasAccessoryMsg_s msg;
    obj::objMsgInit(&msg.msg, kMsgHasAccessory);
    msg.accessory = accessory;
    msg.answer = 0;
    obj::objInstSendMsg(reinterpret_cast<obj::objInst_s*>(avatar), &msg.msg);
    if (msg.answer == 0) {
      return 0;
    }
  }
  if (tagLimited != 0 && support::supportPinataTag_meCountsTowardsTagLimit(avatar::avatarInstGetTag(avatar)) == 0) {
    return 0;
  }
  return 1;
}
DETIP_NATIVE(sub_8253D540, scenePinataCountIsCandidateAcceptable);

}  // namespace detip::native::scene
