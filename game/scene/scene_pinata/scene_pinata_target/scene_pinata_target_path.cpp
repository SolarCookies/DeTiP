// scene_pinata_target_path, native: path and perch targets: a node of an avatar's vertex path or one of its perches
// in the target page list, registered in a group and placed by the group update; and a pinata body sent along a
// target's path.

#include "game/scene/scene_pinata_target.h"

#include "game/avatar/avatar_message_support.h"
#include "game/db/db_types.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_pagelist.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj_types.h"
#include "game/actor/actor_body_types.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/pinataactor/pinataactor_types.h"
#include "game/scene/scene_pinata_astar_types.h"
#include "game/entity/entity_body_types.h"
#include "game/scene/scene_pinata_target_pending.h"
#include "core/native.h"

namespace detip::native::scene {

namespace {

// A path target's direction (scenePinataTarget_s.positionType) for a one way path of a loop kind.
constexpr int32_t kLoopKindForward = 1;
constexpr int32_t kLoopKindForwardB = 3;
constexpr int32_t kDirectionForward = 2;
constexpr int32_t kDirectionForwardB = 4;

// A perch target's type by its perch's kind.
constexpr uint32_t kPerchKindPerch = 0;
constexpr uint32_t kPerchKindHang = 1;
constexpr int32_t kTypePerch = 2;
constexpr int32_t kTypeHang = 0x2000;

// The body flag the path stack clears as it empties (flag 52, the byte at +1092).
constexpr uint32_t kBodyFlagOnPath = 52;

constexpr int32_t kNone = -1;

// The body's cached route forgotten (entityBodyPinataPathResetCache, inlined).
void ResetRoute(actor::actorBodyInst_s* body) {
  entity::entityBodyPinataPathMovement_s* const movement = actor::actorBodyGetPinataPathMovement(body);
  movement->nextNodeIdx = kNone;
  for (int32_t& node : movement->prevNodeIdx) {
    node = kNone;
  }
  for (int32_t& node : movement->avoidNodeIdx) {
    node = kNone;
  }
  movement->avoidAvatar = nullptr;
  movement->avatarInFront = nullptr;
}

// The last entry of the body's path stack, null when it is empty.
entity::entityBodyPinataPath_s* LastEntry(ds::dsList2_s* stack) {
  uint8_t* const top = stack->top;
  return top == stack->base.get() ? nullptr : reinterpret_cast<entity::entityBodyPinataPath_s*>(top - stack->blockSize);
}

// The body's path stack popped down to its first entry (entityBodyPinataPathPopAll, inlined), while the actor is this
// box's: each entry that occupies its path frees it; popping the first one instead forgets the route and clears the
// body's flag 52, enabling the actor's trigger avatar. A change of avatar between entries forgets the route too. The
// stack always holds its first entry.
void PopAll(actor::actorBodyInst_s* body) {
  ds::dsList2_s* const stack = actor::actorBodyGetVertexPathVisits(body);
  entity::entityBodyPinataPath_s* last = nullptr;
  entity::entityBodyPinataPath_s* first = nullptr;
  do {
    avatar::avatarInst_s* const actor = body->actor;
    if (!avatar::IsLocal(actor)) {
      return;
    }
    last = LastEntry(stack);
    first = reinterpret_cast<entity::entityBodyPinataPath_s*>(stack->base.get());
    if (last->isOccupied != 0) {
      entity::entityBodyPinataPathSetOccupied(actor, reinterpret_cast<entity::entityBodyPinataInst_s*>(body), 0);
    }
    if (last != first) {
      ds::dsList2RemoveBlockQuick(stack, last);
    } else {
      ResetRoute(body);
      uint8_t* const flag = &reinterpret_cast<pinataactor::pinataactorBodyInst_s*>(body)->flags[kBodyFlagOnPath];
      if (*flag != 0) {
        *flag = 0;
        scenePinataTriggerAvatar_s* const activator = pinataactor::PinataActorOf(actor)->triggerActivator;
        if (activator != nullptr) {
          activator->enabled = 1;
        }
      }
    }
    entity::entityBodyPinataPath_s* const next = LastEntry(stack);
    if (next != nullptr && last->pathAvatar != next->pathAvatar) {
      ResetRoute(body);
    }
    last = next;
  } while (last != first);
}

// A new entry on the body's path stack for the avatar's node and perch (the last entry reused when it does not occupy
// its path), the path scale back to 1. The route stays when the avatar is the last entry's, but its next node is
// forgotten.
void Push(actor::actorBodyInst_s* body, avatar::avatarInst_s* avatar, int32_t node, int32_t perch) {
  if (!avatar::IsLocal(body->actor)) {
    return;
  }
  entity::entityBodyPinataPathMovement_s* const movement = actor::actorBodyGetPinataPathMovement(body);
  movement->pathScale = 1.0f;
  ds::dsList2_s* const stack = actor::actorBodyGetVertexPathVisits(body);
  entity::entityBodyPinataPath_s* const previous = LastEntry(stack);
  entity::entityBodyPinataPath_s* entry = previous;
  if (previous == nullptr || previous->isOccupied != 0) {
    entry = static_cast<entity::entityBodyPinataPath_s*>(ds::dsList2Insert(stack));
  }
  entry->pathAvatar = avatar;
  entry->currentNodeIdx = node;
  entry->isOccupied = 0;
  entry->perchIdx = perch;
  if (previous != nullptr && previous->pathAvatar == avatar) {
    movement->nextNodeIdx = kNone;
    return;
  }
  ResetRoute(body);
}

// A new cleared target of the group.
scenePinataTargetUnion_s* NewTarget(scenePinataTargetWorkspace_s* targets, scenePinataTargetGroupUnit_s* group) {
  scenePinataTargetUnion_s* const target = static_cast<scenePinataTargetUnion_s*>(ds::dsPageListInsert(&targets->targetList));
  gl::glMemClear1(target, 0, sizeof(scenePinataTargetUnion_s));
  target->target.group = group;
  return target;
}

// The group a group handle holds, null for an empty handle.
scenePinataTargetGroupUnit_s* HandleGroup(const scenePinataTargetHandle_s* groupHandle) {
  const ds::dsHandleUnit_s* const held = *groupHandle;
  return held != nullptr ? static_cast<scenePinataTargetGroupUnit_s*>(held->object.get()) : nullptr;
}

// The perch of the avatar's perch list, null when the avatar has no perch list. Retail quirk: the original then reads
// the perch at guest address 0, which holds 0; the callers read a null perch's fields as 0.
const avatar::avatarVertexPathPerch_s* AvatarPerch(const avatar::avatarInst_s* avatar, int32_t index) {
  const ds::dsList_s* const perches = avatar::avatarInstGetPerchList(avatar);
  if (perches == nullptr) {
    return nullptr;
  }
  return reinterpret_cast<const avatar::avatarVertexPathPerch_s*>(perches->base + static_cast<int32_t>(perches->blockSize) * index);
}

// The target registered in its group and placed by the group update on the avatar's matrix and pose; *handleOut the
// target's handle.
void RegisterAndPlace(scenePinataTargetHandle_s* handleOut, scenePinataTargetWorkspace_s* targets, scenePinataTargetGroupUnit_s* group, scenePinataTargetUnion_s* target, avatar::avatarInst_s* avatar) {
  scenePinataTargetHandle_s* const slot = scenePinataTargetGroupRegisterTarget(targets, group, target);
  model::modelInst_s* const model = avatar::avatarInstGetModel(avatar);
  const anim::animPose_s* const pose = model != nullptr ? gl::glModelGetPose(model) : nullptr;
  scenePinataTargetGroupUpdate(targets, slot, avatar::avatarInstGetMtx(avatar), pose, nullptr, nullptr, 0);
  *handleOut = *slot;
}

}  // namespace

// scenePinataTargetPathPush(body, handle): the body's path stack emptied down to its first entry, then the target the
// handle holds pushed: a path target as its avatar's vertex path node, a perch target as its perch's node with the
// perch.
void scenePinataTargetPathPush(actor::actorBodyInst_s* body, const scenePinataTargetHandle_s* handle) {
  const ds::dsHandleUnit_s* const held = *handle;
  if (held == nullptr) {
    return;
  }
  const scenePinataTargetUnion_s* const target = static_cast<const scenePinataTargetUnion_s*>(held->object.get());
  if (target == nullptr) {
    return;
  }
  PopAll(body);
  const int32_t kind = target->target.typeInternal;
  if (kind == kScenePinataTargetPathNode) {
    Push(body, target->target.owner, target->nodeIndex, kNone);
  } else if (kind == kScenePinataTargetPerch) {
    avatar::avatarInst_s* const avatar = target->target.owner;
    const int32_t index = target->perch.perchIndex;
    const avatar::avatarVertexPathPerch_s* const perch = AvatarPerch(avatar, index);
    Push(body, avatar, perch != nullptr ? avatar::avatarVertexPathPerchGetNode(perch) : 0, index);
  }
}
DETIP_NATIVE(sub_825483D8, scenePinataTargetPathPush);

// scenePinataTargetCreatePath(handleOut, targets, groupHandle, index): a target on the group avatar's vertex path node
// `index`: its type from the node's path type, its size from the node's, and for a one way path its direction (2 for
// a loop kind 1, 4 for kind 3). Returns handleOut.
scenePinataTargetHandle_s* scenePinataTargetCreatePath(scenePinataTargetHandle_s* handleOut, scenePinataTargetWorkspace_s* targets, const scenePinataTargetHandle_s* groupHandle, int32_t index) {
  scenePinataTargetGroupUnit_s* const group = HandleGroup(groupHandle);
  scenePinataTargetUnion_s* const target = NewTarget(targets, group);
  avatar::avatarInst_s* const avatar = group->owner;
  target->target.owner = avatar;
  const db::dbVertexPathNode_s* const node = &avatar::avatarInstGetVertexPathData(avatar)->vertexNodeList[index];
  target->nodeIndex = index;
  target->target.type = static_cast<int32_t>(support::supportPinataTargetGetTypeFromVertexPathType(node->pathType));
  target->target.size = static_cast<int32_t>(node->size);
  target->target.typeInternal = kScenePinataTargetPathNode;
  const int32_t loop = static_cast<int32_t>(node->type);
  target->target.positionType = 0;
  if (node->tierTransitionNodePtr == nullptr) {
    if (loop == kLoopKindForward) {
      target->target.positionType = kDirectionForward;
    } else if (loop == kLoopKindForwardB) {
      target->target.positionType = kDirectionForwardB;
    }
  }
  RegisterAndPlace(handleOut, targets, group, target, avatar);
  return handleOut;
}
DETIP_NATIVE(sub_825481A0, scenePinataTargetCreatePath);

// scenePinataTargetCreatePerch(handleOut, targets, groupHandle, index): a target on the group avatar's perch `index`:
// its size from the perch's value, its locator, and its type 2 for a perch of kind 0 and 0x2000 for kind 1. Returns
// handleOut.
scenePinataTargetHandle_s* scenePinataTargetCreatePerch(scenePinataTargetHandle_s* handleOut, scenePinataTargetWorkspace_s* targets, const scenePinataTargetHandle_s* groupHandle, int32_t index) {
  scenePinataTargetGroupUnit_s* const group = HandleGroup(groupHandle);
  scenePinataTargetUnion_s* const target = NewTarget(targets, group);
  avatar::avatarInst_s* const avatar = group->owner;
  target->target.owner = avatar;
  const avatar::avatarVertexPathPerch_s* const perch = AvatarPerch(avatar, index);
  target->perch.perchIndex = index;
  target->target.size = perch != nullptr ? static_cast<int32_t>(avatar::avatarVertexPathPerchGetValue(perch)) : 0;
  target->target.typeInternal = kScenePinataTargetPerch;
  target->perch.locator = perch != nullptr ? avatar::avatarVertexPathPerchGetLocator(perch) : nullptr;
  const uint32_t kind = perch != nullptr ? avatar::avatarVertexPathPerchGetKind(perch) : kPerchKindPerch;
  if (kind < kPerchKindHang) {
    target->target.type = kTypePerch;
  } else if (kind == kPerchKindHang) {
    target->target.type = kTypeHang;
  }
  RegisterAndPlace(handleOut, targets, group, target, avatar);
  return handleOut;
}
DETIP_NATIVE(sub_825482C0, scenePinataTargetCreatePerch);

}  // namespace detip::native::scene
