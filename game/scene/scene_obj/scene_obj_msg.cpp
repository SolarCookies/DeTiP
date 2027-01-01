// scene_obj_msg, native: messages to the scene's avatars: to all of them, to those with a tag, to those within a radius
// of a point, and to those standing in a pole.

#include <cmath>

#include "game/obj/obj.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_obj_pending.h"
#include "game/scene/scene_types.h"
#include "core/native.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::scene {

namespace {

constexpr float kPoleHeight = 10.0f;  // 0x8210A9F4

// The pinata tag whose avatars hear a message within the inner radius and are told whether they are beyond the outer.
constexpr int32_t kTagInRangeEdge = 499;

// The first node of the scene's avatar list from node on whose avatar is not being removed, null for none.
ds::dsLinkedListNode_s* Live(ds::dsLinkedListNode_s* node) {
  while (node != nullptr && avatar::avatarInstGetIsRemoved(avatar::avatarInstFromAvatarListNode(node)) != 0) {
    node = node->nextPtr;
  }
  return node;
}

void SendTo(avatar::avatarInst_s* avatar, obj::objMsg_s* msg) {
  obj::objInstSendMsg(avatar::avatarInstAsObj(avatar), msg);
}

// An upright cylinder's head, as the pole test writes it.
void SetCylinderType(prim::PrimCylinder_s* cylinder) {
  cylinder->head.type = prim::kPrimTypeCylinder;
  cylinder->head.size = static_cast<uint8_t>(sizeof(prim::PrimCylinder_s));
  cylinder->head.valid = 1;
}

}  // namespace

// sceneObjMsgSendToAllAvatars(scene, msg): msg sent to every avatar in the scene, those being removed too.
void sceneObjMsgSendToAllAvatars(app::appScene_s* scene, obj::objMsg_s* msg) {
  ds::dsLinkedListNode_s* node = scene->obj.avatarListSentinel.nextPtr;
  while (node != nullptr) {
    avatar::avatarInst_s* avatar = avatar::avatarInstFromAvatarListNode(node);
    node = node->nextPtr;
    SendTo(avatar, msg);
  }
}
DETIP_NATIVE(sub_82266778, sceneObjMsgSendToAllAvatars);

// sceneObjMsgSendToAllWithTag(scene, msg, tag): msg sent to each avatar of object tag tag that is not being removed.
void sceneObjMsgSendToAllWithTag(app::appScene_s* scene, obj::objMsg_s* msg, int32_t tag) {
  ds::dsLinkedListNode_s* node = Live(scene->obj.avatarListSentinel.nextPtr);
  while (node != nullptr) {
    avatar::avatarInst_s* avatar = avatar::avatarInstFromAvatarListNode(node);
    node = Live(node->nextPtr);
    if (static_cast<int32_t>(avatar::avatarInstAsObj(avatar)->tag) == tag) {
      SendTo(avatar, msg);
    }
  }
}
DETIP_NATIVE(sub_822667D8, sceneObjMsgSendToAllWithTag);

// sceneObjMsgSendToAllInRadius(scene, msg, position, innerRadius, outerRadius): msg sent to each avatar not being
// removed within outerRadius of position on the ground plane; the avatars of pinata tag 499 get it within innerRadius
// instead, with msg's outside word set while they are beyond outerRadius (name proposed; neighbour placed).
void sceneObjMsgSendToAllInRadius(app::appScene_s* scene, void* msg, const ml::mlVec* position, float innerRadius, float outerRadius) {
  sceneObjMsgInRadius_s* message = static_cast<sceneObjMsgInRadius_s*>(msg);
  const float inner = innerRadius * innerRadius;
  const float outer = outerRadius * outerRadius;
  ds::dsLinkedListNode_s* node = Live(scene->obj.avatarListSentinel.nextPtr);
  ml::mlVec pos;
  while (node != nullptr) {
    avatar::avatarInst_s* avatar = avatar::avatarInstFromAvatarListNode(node);
    node = Live(node->nextPtr);
    avatar::avatarPosGet(avatar, &pos);
    const float distance = DistanceSqXZ(pos, *position);
    if (avatar::avatarInstGetTag(avatar) == kTagInRangeEdge) {
      if (!(distance < inner)) {
        continue;
      }
      if (distance > outer) {
        message->outside = 1;
      }
      SendTo(avatar, &message->head);
      message->outside = 0;
    } else if (distance < outer) {
      SendTo(avatar, &message->head);
    }
  }
}
DETIP_NATIVE(sub_82266878, sceneObjMsgSendToAllInRadius);

// sceneObjMsgSendToAllIntersectingPole(scene, msg, basePosition, above, below, radius): msg sent to each avatar not
// being removed whose extent cylinder (scaled by its own scale) meets a pole of radius, 10 high, from basePosition. The
// retail build uses the fixed height: above and below are not read.
void sceneObjMsgSendToAllIntersectingPole(app::appScene_s* scene, obj::objMsg_s* msg, const ml::mlVec* basePosition, [[maybe_unused]] float above, [[maybe_unused]] float below, float radius) {
  prim::PrimCylinder_s pole{};
  prim::PrimCylinder_s body{};
  SetCylinderType(&pole);
  pole.base = *basePosition;
  pole.axis = {0.0f, kPoleHeight, 0.0f};
  pole.radius = radius;
  ds::dsLinkedListNode_s* node = Live(scene->obj.avatarListSentinel.nextPtr);
  if (node == nullptr) {
    return;
  }
  body.axis.x = 0.0f;
  SetCylinderType(&body);
  body.axis.z = 0.0f;
  while (node != nullptr) {
    avatar::avatarInst_s* avatar = avatar::avatarInstFromAvatarListNode(node);
    node = Live(node->nextPtr);
    const ml::mlVec* scale = avatar::avatarInstGetScale(avatar);
    const float extent = avatar::avatarInstGetExtentHeight(avatar) - avatar::avatarInstGetExtentBelow(avatar);
    const float width = avatar::avatarInstGetExtentRadius(avatar) * scale->z;
    const ml::mlVec* base = avatar::avatarInstGetExtentBase(avatar);
    body.base = *base;
    const float height = extent * scale->y;
    body.radius = std::fabs(width);
    body.axis.y = std::fabs(height);
    if (sceneObjDeflectCylindersApart(&pole, &body) == 0) {
      SendTo(avatar, msg);
    }
  }
}
DETIP_NATIVE(sub_82266998, sceneObjMsgSendToAllIntersectingPole);

}  // namespace detip::native::scene
