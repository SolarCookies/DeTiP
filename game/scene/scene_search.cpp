// scene_search, native: finding avatars in the scene: the closest one that scares an avatar, the one made from a
// marker, the one with an object id.

#include <bit>

#include "game/avatar/avatar_message_support.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_misc_pending.h"
#include "game/scene/scene_types.h"
#include "core/native.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::scene {

namespace {

constexpr float kFarthest = std::bit_cast<float>(0x7F7FFFFFu);  // 0x82161304, FLT_MAX

// The first node from node on of the scene's avatar list whose avatar is not waiting to be deleted, null for none.
ds::dsLinkedListNode_s* LiveNode(ds::dsLinkedListNode_s* node) {
  while (node != nullptr && avatar::avatarInstGetDeleteListNode(avatar::avatarInstFromListNode(node))->prevPtr != nullptr) {
    node = node->nextPtr;
  }
  return node;
}

}  // namespace

// sceneSearchFindClosestScaryAvatar(scene, avatar, radius): the closest other actor of the scene within radius of
// avatar (anywhere for a radius of 0 or less) that scares it, null for none (name proposed; neighbour placed).
avatar::avatarInst_s* sceneSearchFindClosestScaryAvatar(app::appScene_s* scene, avatar::avatarInst_s* avatar, float radius) {
  ml::mlVec pos;
  avatar::avatarInst_s* closest = nullptr;
  avatar::avatarPosGet(avatar, &pos);
  float best = radius > 0.0f ? radius * radius : kFarthest;
  ds::dsLinkedListNode_s* node = scene->obj.actorListSentinel.nextPtr;
  if (node == nullptr) {
    return closest;
  }
  const ml::mlVec place = pos;
  do {
    avatar::avatarInst_s* const other = avatar::avatarInstFromSceneListNode(node);
    if (other != avatar) {
      avatar::avatarPosGet(other, &pos);
      const float distance = DistanceSq(place, pos);
      if (distance < best && entity::meCustomSearchShouldBeScared(avatar, other) != 0) {
        closest = other;
        best = distance;
      }
    }
    node = node->nextPtr;
  } while (node != nullptr);
  return closest;
}
DETIP_NATIVE(sub_8226C680, sceneSearchFindClosestScaryAvatar);

// sceneSearchFindAvatarFromMarkerId(scene, markerId): the first avatar not waiting to be deleted that was made from the
// marker (its low 16 bits), null for none or for marker 0.
avatar::avatarInst_s* sceneSearchFindAvatarFromMarkerId(app::appScene_s* scene, uint32_t markerId) {
  const uint32_t id = markerId & 0xFFFF;
  if (id == 0) {
    return nullptr;
  }
  for (ds::dsLinkedListNode_s* node = LiveNode(scene->obj.avatarListSentinel.nextPtr); node != nullptr; node = LiveNode(node->nextPtr)) {
    avatar::avatarInst_s* const avatar = avatar::avatarInstFromListNode(node);
    if (avatar::avatarInstGetMarkerUniqueId(avatar) == id) {
      return avatar;
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_8226C778, sceneSearchFindAvatarFromMarkerId);

// sceneSearchFindAvatarFromCompleteId(scene, completeId): the avatar of the scene's insert list with the id (its number,
// box, the byte after it and save), null for none (name proposed). The original reaches the list and each avatar through
// a table of the list's accessors (0x820EA0CC).
avatar::avatarInst_s* sceneSearchFindAvatarFromCompleteId(app::appScene_s* scene, const obj::gameIdComplete_s* completeId) {
  for (ds::dsLinkedListNode_s* node = sceneObj_meGetOffset48(&scene->obj)->nextPtr; node != nullptr; node = node->nextPtr) {
    avatar::avatarInst_s* const avatar = avatar::avatarInstFromListNode(node);
    const obj::gameIdComplete_s& id = avatar::AsObj(avatar)->_id.complete;
    if (completeId->key == id.key && completeId->id == id.id && completeId->unknown_03 == id.unknown_03 && completeId->save == id.save) {
      return avatar;
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_8226C7F8, sceneSearchFindAvatarFromCompleteId);

}  // namespace detip::native::scene
