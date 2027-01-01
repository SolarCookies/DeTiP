// entity_state_pinata_walkpath, native: the walk path state (class 98): a pinata walks along a path avatar (a fence
// top, a branch), with the gates and hiding spots of its nodes and the walks of its own kind of pinata.

#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_walkpath.h"

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/actor/actor_body.h"
#include "game/actor/actor_support.h"
#include "game/avatar/avatar_types.h"
#include "game/db/db_types.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_path.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_path_pending.h"
#include "game/entity/entity_support.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/support/support_pinata_msg.h"

namespace detip::native::entity {

namespace {

using avatar::avatarInst_s;

constexpr int32_t kTagClosesPath = 15;        // the tag whose pinata closes the path avatar it walked
constexpr int32_t kTagCrouchOnPath = 119;     // crouches on path avatars of tag 541
constexpr int32_t kTagCrouchPathAvatar = 541;
constexpr int32_t kTagJumpOffKind12 = 77;
constexpr int32_t kTagStopsOnKind2 = 97;
constexpr int32_t kTagTiptoes1 = 92;          // tiptoes on paths, and crouches on kind 3 branches
constexpr int32_t kTagTiptoes2 = 44;
constexpr int32_t kTagTiptoes3 = 114;
constexpr int32_t kTagHidesToState47 = 388;

constexpr uint32_t kNodeTypeGate = 4;         // dbVertexPathNode_s.type of a gate node
constexpr uint16_t kGateShut = 1;             // dbVertexPathNode_s.eventId on a gate node
constexpr uint16_t kGateOpen = 2;
constexpr uint16_t kGateJump = 3;

constexpr uint32_t kMsgJumpTo = 551;          // tells the actor the node's position to jump to
constexpr uint32_t kTransitionStand = 98;
constexpr uint32_t kStateHidden = 47;

constexpr const char* kNameWalkCrouch = "walkcrouch";
constexpr const char* kNameTiptoe = "tiptoe";

// The walk path state's class table (0x83EDDAC0) and whether it is filled (the byte at 0x83EDDB70).
actor::ClassFuncTable<actor::actorStateFunc_s>& WalkPathFuncs() {
  static actor::ClassFuncTable<actor::actorStateFunc_s> table{New<actor::actorStateFunc_s>(), false};
  return table;
}

entityBodyPinataInst_s* BodyOf(entityStatePinataPathInst_s* state) {
  return EntityPinataBodyOf(state->state.body.get());
}

// The type of the path the current path's node is on: the record's paths indexed by the node's pathId.
// Retail quirk: the original reads it whatever the node index is (an index of -1 reads before the nodes); natively a
// path without a node has the type 0.
uint32_t CurrentLinkKind(const entityBodyPinataPath_s* current) {
  if (current->currentNodeIdx == -1) {
    return 0;
  }
  const db::dbVertexPath_s* path = current->pathAvatar->_vertexPath.vertexPath;
  const db::dbVertexPathNode_s* node = path->vertexNodeList + current->currentNodeIdx;
  return path->vertexPathList[node->pathId].pathType;
}

void SetModeX(entityStatePinataPathInst_s* state, entityBodyPinataInst_s* body, int32_t mode) {
  entityStatePinataPath_meSetModeX(state, body, mode);
}

// Whether the path avatar is open, so the pinata may pass (message 266).
uint32_t CanPass(avatarInst_s* avatar) {
  return static_cast<uint32_t>(support::supportPinataMsg_Send_GetIsOpen(avatar, nullptr));
}

// meInstDestruct(state): a pinata of tag 15 closes the path avatar it walked (supportPinataMsg_Send_Close); the actor's
// desired light scalar goes back to 1 (pinataactorSetDesiredLightScalar, inlined: changed when it was not).
void meInstDestruct(obj::objInst_s* inst) {
  entityStatePinataPathInst_s* state = PathStateOf(inst);
  entityBodyPinataInst_s* body = BodyOf(state);
  avatarInst_s* actor = body->pinataBody.actorBody.actor;
  if (actor->_pinata.tag == kTagClosesPath) {
    entityBodyPinataPath_s* current = PathStackTop(body);
    if (current != nullptr && current->pathAvatar != nullptr) {
      support::supportPinataMsg_Send_Close(current->pathAvatar);
    }
  }
  pinataactor::pinataactorInst_s* pinata = pinataactor::PinataActorOf(actor);
  const float light = pinata->lightScalar;
  pinata->desiredLightScalar = 1.0f;
  if (!(light == 1.0f)) {
    pinata->usingLightScalar = 1;
  }
}

}  // namespace
DETIP_NATIVE(sub_82436B20, meInstDestruct);

namespace {

// entityStatePinataWalkPath_meInstConstruct(state, params, fromStream): a new walk path state picks the anims of its
// pinata's kind: a tag 119 pinata crouches on avatars of tag 541, a tag 77 one jumps off at branches of type 12, a tag
// 97 one may not go on at branches of type 2, tags 92, 44 and 114 tiptoe (tag 92 crouching on branches of type 3).
// Returns 1. (The original reads the path avatar through address 0 without a current path; natively that is none.)
int32_t entityStatePinataWalkPath_meInstConstruct(obj::objInst_s* inst, [[maybe_unused]] const obj::objParams_s* params, int32_t fromStream) {
  entityStatePinataPathInst_s* state = PathStateOf(inst);
  entityBodyPinataInst_s* body = BodyOf(state);
  actor::actorBodyInst_s* actorBody = &body->pinataBody.actorBody;
  entityBodyPinataPath_s* current = PathStackTop(body);
  avatarInst_s* actor = actorBody->actor;
  if (fromStream != 0) {
    return 1;
  }
  avatarInst_s* pathAvatar = current != nullptr ? current->pathAvatar.get() : nullptr;
  const int32_t tag = actor->_pinata.tag;
  if (tag == kTagCrouchOnPath) {
    if (pathAvatar != nullptr && pathAvatar->_pinata.tag == kTagCrouchPathAvatar) {
      state->walkAnim = actor::actorBodyAnimGetAnimTableEntry(actorBody, kNameWalkCrouch);
    }
    return 1;
  }
  if (tag == kTagJumpOffKind12) {
    if (pathAvatar != nullptr && CurrentLinkKind(current) == 12) {
      SetModeX(state, body, kPathModeJump);
    }
    return 1;
  }
  if (tag == kTagStopsOnKind2) {
    if (pathAvatar != nullptr && CurrentLinkKind(current) == 2) {
      state->enableTurning = 0;
    }
    return 1;
  }
  if (tag == kTagTiptoes1 || tag == kTagTiptoes2 || tag == kTagTiptoes3) {
    if (pathAvatar != nullptr && CurrentLinkKind(current) != 3) {
      if (current->currentNodeIdx != -1) {
        state->walkAnim = actor::actorBodyAnimGetAnimTableEntry(actorBody, kNameTiptoe);
      }
      return 1;
    }
  }
  if (tag == kTagTiptoes1 && pathAvatar != nullptr && CurrentLinkKind(current) == 3 && current->currentNodeIdx != -1) {
    state->walkAnim = actor::actorBodyAnimGetAnimTableEntry(actorBody, kNameWalkCrouch);
    state->runAnim = actor::actorBodyAnimGetAnimTableEntry(actorBody, kNameWalkCrouch);
  }
  return 1;
}

}  // namespace
DETIP_NATIVE(sub_824368C8, entityStatePinataWalkPath_meInstConstruct);

namespace {

// entityStatePinataWalkPath_meInstPreAnim(state, pad): the walk path's gates and hiding spots before the path state's
// own step. Waiting at a gate (the stop mode, 7), it goes on once the path avatar lets it pass (the follow mode).
// Hiding (mode 12), the pinata pushes its next state (the stand, or 47 for a tag 388 pinata of this box at a node of
// path type 3) or falls off the path where the body says so. On a gate node: a shut gate of path type 2 is asked to open, the pinata
// waiting with the stand anim until it may pass; an open gate of path type 2 or 12, or a jump gate of path type 3, has
// the pinata jump; an open gate of path type 3 sends the actor the node's position (message 551) to jump to.
void entityStatePinataWalkPath_meInstPreAnim(actor::actorStateInst_s* inst, pad::padInfo_s* pad) {
  entityStatePinataPathInst_s* state = PathStateOf(inst);
  entityBodyPinataInst_s* body = BodyOf(state);
  actor::actorBodyInst_s* actorBody = &body->pinataBody.actorBody;
  avatarInst_s* actor = actorBody->actor;
  entityBodyPinataPath_s* current = PathStackTop(body);
  avatarInst_s* avatar = current != nullptr ? current->pathAvatar.get() : nullptr;
  if (avatar != nullptr && current->currentNodeIdx != -1) {
    const db::dbVertexPathNode_s* node = avatar->_vertexPath.vertexPath->vertexNodeList + current->currentNodeIdx;
    const int32_t mode = state->mode;
    const int32_t link = static_cast<int32_t>(node->pathType);
    if (mode == kPathModeStop) {
      if (CanPass(avatar) != 0) {
        SetModeX(state, body, kPathModeFollow);
      }
    } else if (mode == kPathModeHide) {
      const bool fallsOff = BodyFlag(body, kPathFlagCanFly) != 0;
      switch (link) {
        case 2:
        case 12:
          if (fallsOff) {
            SetModeX(state, body, kPathModeFallOffPath);
          } else {
            state->exitStateTransition = kTransitionStand;
            SetModeX(state, body, kPathModePushState);
          }
          break;
        case 3:
          state->exitStateTransition = pinataactor::IsLocal(actor) && actor->_pinata.tag == kTagHidesToState47 ? kStateHidden : kTransitionStand;
          SetModeX(state, body, kPathModePushState);
          break;
        case 6:
        case 7:
          if (fallsOff) {
            break;
          }
          [[fallthrough]];
        default:
          state->exitStateTransition = kTransitionStand;
          SetModeX(state, body, kPathModePushState);
          break;
      }
    }
    if (node->type == kNodeTypeGate) {
      const uint16_t gate = node->eventId;
      if (link == 2 && gate == kGateShut) {
        support::supportPinataMsg_Send_Open(current->pathAvatar, 1);
        if (CanPass(current->pathAvatar) == 0 && state->mode != kPathModeStop) {
          actor::actorBodyAnimSetAnimFromTableEntry(actorBody, state->standAnim);
          SetModeX(state, body, kPathModeStop);
        }
      } else if (link == 3) {
        if (gate == kGateOpen) {
          const avatar::avatarVertexPathNode_s* position = avatar::avatarVertexPathGetNodePosPtr(current->pathAvatar, current->currentNodeIdx);
          entityMsgJumpTo_s msg{};
          obj::objMsgInit(&msg.msg, kMsgJumpTo);
          msg.position = position->position;
          actor::SendMsg(actor, &msg.msg);
        } else if (gate == kGateJump) {
          SetModeX(state, body, kPathModeJump);
        }
      } else if ((link == 2 || link == 12) && gate == kGateOpen) {
        SetModeX(state, body, kPathModeJump);
      }
    }
  }
  entityStatePinataPathPreAnim(state, pad);
}

}  // namespace
DETIP_NATIVE(sub_82436BA8, entityStatePinataWalkPath_meInstPreAnim);

// entityStatePinataWalkPathClassFuncGet(): the walk path state's function table, filled on the first call:
// entityStatePinataPathClassFuncInit's, with its own construction and step.
obj::objFunc_s* entityStatePinataWalkPathClassFuncGet() {
  actor::ClassFuncTable<actor::actorStateFunc_s>& table = WalkPathFuncs();
  return actor::ClassFuncGet(table, [&table] {
    actor::actorStateFunc_s* funcs = table.funcs;
    entityStatePinataPathClassFuncInit(funcs);
    funcs->obj.getSize = entityStatePinataPath_meGetSize;
    funcs->obj.constructor = entityStatePinataWalkPath_meInstConstruct;
    funcs->obj.destructor = meInstDestruct;
    funcs->preAnim = entityStatePinataWalkPath_meInstPreAnim;
  });
}
DETIP_NATIVE(sub_82436848, entityStatePinataWalkPathClassFuncGet);

}  // namespace detip::native::entity
