// pinatajuice_message, native: what a pinata answers when it is placed or carried: whether another avatar stops its
// placement, the hits that do, the intersection test of its volumes against the scene, and the cursor actions a
// carried pinata modifies.

#include <bit>

#include "game/ds/ds_list.h"
#include "game/ds/ds_list2.h"
#include "game/pinatajuice/pinatajuice_support.h"
#include "core/native.h"

namespace detip::native::pinatajuice {

namespace {

constexpr uint32_t kMsgPlacementBlocked = 634;

// The action slots a carried pinata modifies (group 6: the cursor's actions), the actions it gives them, and the tags
// of the pinata house and the treat.
constexpr uint32_t kActionGroupCursor = 6;
constexpr uint32_t kActionSlots = 3;
constexpr uint32_t kActionSlotIds[kActionSlots] = {0, 2, 3};
constexpr uint32_t kActionWords = 4;  // an action is 16 bytes
constexpr uint32_t kActionDefault = 17;
constexpr uint32_t kActionsHouse[kActionSlots] = {157, 158, 159};
constexpr uint32_t kActionTreat = 153;
constexpr int32_t kTagPinataHouse = 388;
constexpr int32_t kTagPinataTreat = 394;
constexpr uint32_t kPropertiesNoHouseActions = 0xE0;
constexpr uint32_t kPropertyNoTreatAction = 0x10;

// The intersection test: the volume kinds of each tag class (classes 5 and 24 test 1030; 6, 13, 18, 19 and 43 test
// 0x200006; the rest 6), and what the hits are tested against (0x200006).
constexpr uint32_t kVolumesDefault = 6;
constexpr uint32_t kVolumesClassA = 1030;
constexpr uint32_t kVolumesClassB = 0x200006;
constexpr uint32_t kHitMask = 0x200006;

constexpr float kTinyNegative = std::bit_cast<float>(0xB727C5ACu);  // -0.00001, 0x821613D4
constexpr float kTinyPositive = std::bit_cast<float>(0x3727C5ACu);  // 0.00001, 0x821613DC
constexpr float kTinyRadius = std::bit_cast<float>(0x3DCCCCCDu);    // 0.1, 0x8215C720
constexpr float kDropHeight = -50.0f;                               // 0x82161194

// The avatar types meDoesAvatarStopPlacement tests.
constexpr int32_t kTypeStore = 41;

uint32_t VolumeKinds(int32_t tagClass) {
  switch (tagClass) {
    case 5:
    case 24:
      return kVolumesClassA;
    case 6:
    case 13:
    case 18:
    case 19:
    case 43:
      return kVolumesClassB;
    default:
      return kVolumesDefault;
  }
}

// The hit's ignore list emptied.
void ClearIgnoreList(scene::sceneObjHitWorkspace_s* hit) {
  ds::dsList_s* list = *scene::sceneObjHitWorkspaceGetIgnoreList(hit);
  uint8_t* const first = list->base;
  list->listSize = 0;
  list->top = first;
}

// An avatar added to the hit's ignore list.
void Ignore(scene::sceneObjHitWorkspace_s* hit, avatar::avatarInst_s* avatar) {
  *static_cast<Ptr<avatar::avatarInst_s>*>(ds::dsListInsert(scene::sceneObjHitWorkspaceGetIgnoreList(hit))) = avatar;
}

}  // namespace

// meDoesAvatarStopPlacement(avatar, other): whether the other avatar blocks placing this one: not when it is this one
// or attached under it, a store that cannot pack this one's tag, or an avatar type this one's type ignores (the types
// 1, 3, 8 and 11 never block).
uint32_t meDoesAvatarStopPlacement(const avatar::avatarInst_s* avatar, avatar::avatarInst_s* other) {
  for (const avatar::avatarInst_s* parent = other; parent != nullptr; parent = avatar::avatarInstGetAttachParent(parent)) {
    if (parent == avatar) {
      return 0;
    }
  }
  const int32_t kind = static_cast<int32_t>(avatar::avatarInstGetType(other));
  if (kind == kTypeStore) {
    return entity::scenecontrol::entitySceneControlPinataStoreCanPackTag(avatar::avatarInstGetTag(avatar), 0) == 0 ? 1u : 0u;
  }
  switch (avatar::avatarInstGetType(avatar)) {
    case 28:
      if (kind == 29) {
        return 0;
      }
      break;
    case 18:
    case 19:
      if (support::supportPinataHouseBlockCanIgnoreAvatarWhenBeingPlaced(other) != 0) {
        return 0;
      }
      break;
    case 13:
    case 24:
      if (kind == 13 || kind == 24) {
        return 0;
      }
      break;
    default:
      break;
  }
  if (kind == 1 || kind == 3 || kind == 8 || kind == 11) {
    return 0;
  }
  return 1;
}
DETIP_NATIVE(sub_8251FE08, meDoesAvatarStopPlacement);

// meCheckHits(avatar, hit, count, notify, blockers): whether any of the hit's count avatars stops the placement. Each
// that does is told (when notify is set) and added to the blockers list (when there is one); with neither, the first
// one ends the search.
uint32_t meCheckHits(const avatar::avatarInst_s* avatar, const scene::sceneObjHitWorkspace_s* hit, int32_t count, uint32_t notify, ds::dsList2_s* blockers) {
  uint32_t found = 0;
  for (int32_t index = 0; index < count; ++index) {
    Ptr<avatar::avatarInst_s> other = scene::sceneObjHitWorkspaceGetContact(hit, index);
    if (meDoesAvatarStopPlacement(avatar, other) == 0) {
      continue;
    }
    found = 1;
    if (notify != 0) {
      pinatajuiceMsg1_s msg;
      obj::objMsgInit(&msg.header, kMsgPlacementBlocked);
      obj::objInstSendMsg(AsObjInst(other), &msg.header);
    }
    if (blockers != nullptr) {
      ds::dsList2InsertAndSetBlock(blockers, &other);
    }
    if (notify == 0 && blockers == nullptr) {
      break;
    }
  }
  return found;
}
DETIP_NATIVE(sub_8251FD48, meCheckHits);

// pinatajuiceGetIsIntersectingOtherAvatars(avatar, scene, notify, blockers, ignore): whether any volume of the avatar
// overlaps another avatar that stops its placement (meCheckHits), ignoring itself and the avatars of the ignore list.
// A carried pinata also sweeps each volume straight down while nothing was found yet. A volume of no size is tested as
// 0.1, and only when it is the first.
uint32_t pinatajuiceGetIsIntersectingOtherAvatars(avatar::avatarInst_s* avatar, app::appScene_s* scene, uint32_t notify, ds::dsList2_s* blockers, const ds::dsList2_s* ignore) {
  uint32_t found = 0;
  scene::sceneObjHitWorkspace_s* hit = scene::sceneObjHitLock(scene::appSceneGetObjHit(scene));
  bool tested = false;
  ClearIgnoreList(hit);
  Ignore(hit, avatar);
  if (ignore != nullptr) {
    const uint8_t* end = ignore->top;
    for (const uint8_t* entry = ignore->base; entry < end; entry += sizeof(Ptr<avatar::avatarInst_s>)) {
      Ignore(hit, *reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(entry));
    }
  }
  model::modelInst_s* model = avatar::avatarInstGetModel(avatar);
  anim::animPose_s* pose = model != nullptr ? gl::glModelGetPose(model) : nullptr;
  const uint32_t kinds = VolumeKinds(support::supportPinataTagClassify(avatar::avatarInstGetTag(avatar)));
  for (const avatar::avatarVolumeUnit_s* unit = avatar::avatarVolumeGetFirstVolumeUnitMatching(avatar, kinds, 0, UINT32_MAX, 1); unit != nullptr; unit = avatar::avatarVolumeFindNextUnit(avatar, unit, kinds, UINT32_MAX)) {
    ml::mlVec centre;
    float radius = avatar::avatarVolumeUnitSphereTransform(unit, avatar::avatarInstGetMtx(avatar), pose, &centre);
    if (!(radius < kTinyNegative) && !(radius > kTinyPositive)) {
      radius = kTinyRadius;
      if (tested) {
        continue;
      }
    }
    const int32_t count = scene::sceneObjHitTestStaticSphereVol(hit, &centre, radius, kHitMask);
    if (meCheckHits(avatar, hit, count, notify, blockers) != 0) {
      found = 1;
    } else if (found == 0 && avatar::avatarInstGetJuice(avatar)->pickup.pickedUpBy.id.id != 0) {
      const float offset = pinataobj::pinataobjGetPickedUpYOffset(avatar);
      if (offset > 0.0f) {
        ml::mlVec below = {centre.x, kDropHeight, centre.z};
        const int32_t swept = scene::sceneObjHitTestMovingSphereVol(hit, &centre, &below, radius, kHitMask);
        if (meCheckHits(avatar, hit, swept, notify, blockers) != 0) {
          found = 1;
        }
      }
    }
    tested = true;
  }
  scene::sceneObjHitUnlock(hit);
  return found;
}
DETIP_NATIVE(sub_8251FA20, pinatajuiceGetIsIntersectingOtherAvatars);

// meModifyActions(avatar, cursor, a, enable): the cursor's actions while it carries the avatar: a pinata house tag
// takes the house actions (157 to 159) unless the avatar's juice has a property of 0xE0, a treat tag the treat action
// (153) unless its juice has the 0x10 property, anything else action 17; each slot is changed only when it differs. A
// cursor carrying nothing leaves it to the linked tag actions.
void meModifyActions(avatar::avatarInst_s* avatar, cursor::cursorInst_s* cursor, [[maybe_unused]] uint32_t a, uint32_t enable) {
  avatar::avatarInst_s* picked = pinatajuiceGetPickedUp(avatar::avatarInstGetJuice(cursor::cursorInstGetMarkerAvatar(cursor)));
  if (picked == nullptr) {
    support::supportPinataTag_meModifyLinkedTagActions(avatar, cursor, enable);
    return;
  }
  if (enable == 0) {
    return;
  }
  uint32_t slots[kActionSlots][kActionWords];
  for (uint32_t slot = 0; slot < kActionSlots; ++slot) {
    support::supportPinataMsg_Send_ActionQuery(avatar, kActionGroupCursor, kActionSlotIds[slot], slots[slot]);
  }
  uint32_t actions[kActionSlots] = {kActionDefault, 0, 0};
  const int32_t tag = avatar::avatarInstGetTag(picked);
  const uint32_t props = avatar::avatarInstGetJuice(avatar)->props;
  if (tag == kTagPinataHouse) {
    if ((props & kPropertiesNoHouseActions) != 0) {
      actions[0] = 0;
    } else {
      for (uint32_t slot = 0; slot < kActionSlots; ++slot) {
        actions[slot] = kActionsHouse[slot];
      }
    }
  } else if (tag == kTagPinataTreat) {
    actions[0] = (props & kPropertyNoTreatAction) != 0 ? 0u : kActionTreat;
  }
  for (uint32_t slot = 0; slot < kActionSlots; ++slot) {
    if (actions[slot] == slots[slot][0]) {
      continue;
    }
    slots[slot][0] = actions[slot];
    support::supportPinataMsg_Send_ActionModify(avatar, kActionGroupCursor, kActionSlotIds[slot], slots[slot]);
  }
}
DETIP_NATIVE(sub_8251FFA8, meModifyActions);

}  // namespace detip::native::pinatajuice
