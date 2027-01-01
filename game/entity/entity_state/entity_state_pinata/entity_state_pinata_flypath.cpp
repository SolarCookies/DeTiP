// entity_state_pinata_flypath, native: the fly path state (class 83), a path state for flyers that hover along their
// path and leave it by the type of node they reach.

#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_flypath.h"

#include <algorithm>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/actor/actor_support.h"
#include "game/avatar/avatar_types.h"
#include "game/db/db_types.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_path.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_path_pending.h"
#include "game/entity/entity_support.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/pinatajuice/pinatajuice_types.h"

namespace detip::native::entity {

namespace {

using avatar::avatarInst_s;

// supportPinataActorStateTransition_e (retail numbers).
constexpr uint32_t kTransitionFly = 32;
constexpr uint32_t kTransitionButton = 33;
constexpr uint32_t kTransitionLand = 66;
constexpr uint32_t kTransitionStand = 98;

constexpr uint32_t kButtonExit = 33288;       // the workspace button that leaves the path
constexpr uint32_t kJuiceFlagFloats = 0x2;    // pinatajuiceRuntime_s.hasFlagsTo: the pinata floats
constexpr uint32_t kMsgPathAvatar = 317;
constexpr int32_t kTagPathAvatarA = 173;      // the tags of the avatars a path avatar message concerns
constexpr int32_t kTagPathAvatarB = 174;

// The fly path state's class table (0x83EDD728) and whether it is filled (the byte at 0x83EDD7D8).
actor::ClassFuncTable<actor::actorStateFunc_s>& FlyPathFuncs() {
  static actor::ClassFuncTable<actor::actorStateFunc_s> table{New<actor::actorStateFunc_s>(), false};
  return table;
}

entityBodyPinataInst_s* BodyOf(entityStatePinataPathInst_s* state) {
  return EntityPinataBodyOf(state->state.body.get());
}

// meInstConstruct(state, params, fromStream): a new fly path state runs its anims at least half as fast as its
// fastest, marks the body hovering on a fly path, moves it by its whole velocity and clears its no fly timer. Always
// succeeds.
int32_t meInstConstruct(obj::objInst_s* inst, [[maybe_unused]] const obj::objParams_s* params, int32_t fromStream) {
  entityStatePinataPathInst_s* state = PathStateOf(inst);
  entityBodyPinataInst_s* body = BodyOf(state);
  if (fromStream != 0) {
    return 1;
  }
  const float fastest = state->animSpeedMax;
  const float slowest = state->animSpeedMin;
  state->animSpeedMax = std::max(fastest * 0.5f, slowest);
  BodyFlag(body, kPathFlagFlyPath) = 1;
  BodyFlag(body, kPathFlagHovering) = 1;
  support::supportPinataActorMoveSetAddVelocityToPosition(&body->pinataBody.actorBody, 1, 1, 1);
  body->noFlyTimer = 0.0f;
  return 1;
}

}  // namespace
DETIP_NATIVE(sub_82420008, meInstConstruct);

namespace {

// meInstDestruct(state): the body no longer hovering on a fly path, and the actor's desired light scalar back at 1,
// marked changed unless it is 1 already.
void meInstDestruct(obj::objInst_s* inst) {
  entityBodyPinataInst_s* body = BodyOf(PathStateOf(inst));
  avatarInst_s* actor = body->pinataBody.actorBody.actor;
  BodyFlag(body, kPathFlagFlyPath) = 0;
  BodyFlag(body, kPathFlagHovering) = 0;
  pinataactor::pinataactorInst_s* pinata = pinataactor::PinataActorOf(actor);
  const float scale = pinata->lightScalar;
  pinata->desiredLightScalar = 1.0f;
  if (scale == 1.0f) {
    return;
  }
  pinata->usingLightScalar = 1;
}

}  // namespace
DETIP_NATIVE(sub_82420090, meInstDestruct);

namespace {

// meShouldFlyAtEndOfPath, inlined: a floating pinata flies on when the floor test found no floor or the floor is more
// than twice its body's radius (scaled by the avatar's) below it.
uint32_t ExitAtEndOfPath(avatarInst_s* actor) {
  uint32_t exit = kTransitionStand;
  if ((static_cast<pinatajuice::pinatajuiceInst_s*>(actor->_teamData.get())->runtime.hasFlagsTo & kJuiceFlagFloats) != 0) {
    actor::actorBodyInst_s* actorBody = actor::ActorOf(actor)->body;
    const float height = actorBody->actor->scale.z * actorBody->radius;
    ml::mlVec position;
    avatar::avatarPosGet(actor, &position);
    const hit::HitResult_s& floor = actorBody->_hit.hitResults[0].result;
    if (floor.isValid == 0) {
      exit = kTransitionFly;
    } else {
      const float clearance = position.y - height * 2.0f;
      if (!(floor.point.y >= clearance)) {
        exit = kTransitionFly;
      }
    }
  }
  return exit;
}

// meInstPreAnim(state, pad): when the path state hides at a node (mode 12), the node's path type decides how the
// pinata leaves the path: falling off, landing (after a no fly period), flying on when it floats high enough above the
// floor, or the default fly transition; then the exit button leaves it, and the path state's step runs.
void meInstPreAnim(actor::actorStateInst_s* inst, pad::padInfo_s* pad) {
  entityStatePinataPathInst_s* state = PathStateOf(inst);
  entityBodyPinataInst_s* body = BodyOf(state);
  avatarInst_s* actor = body->pinataBody.actorBody.actor;
  entityBodyPinataPath_s* path = PathStackTop(body);
  if (path != nullptr && path->pathAvatar != nullptr && path->currentNodeIdx != -1 && state->mode == kPathModeHide) {
    const db::dbVertexPathNode_s* node = path->pathAvatar->_vertexPath.vertexPath->vertexNodeList + path->currentNodeIdx;
    const bool canFly = BodyFlag(body, kPathFlagCanFly) != 0;
    uint32_t exit = kTransitionFly;
    int32_t mode = kPathModePushState;
    bool setExit = true;
    switch (node->pathType) {
      case 4:
        if (canFly) {
          mode = kPathModeFallOffPath;
          setExit = false;
        }
        break;
      case 5:
        if (canFly) {
          entityBodyPinataNoFlyPeriodBegin(body);
          body = BodyOf(state);
          exit = kTransitionLand;
          mode = kPathModeDone;
        }
        break;
      case 8:
        if (canFly) {
          exit = ExitAtEndOfPath(actor);
          body = BodyOf(state);
        }
        break;
      case 10:
        exit = kTransitionLand;
        break;
      case 13:
        if (canFly) {
          entityBodyPinataNoFlyPeriodBegin(body);
          body = BodyOf(state);
        } else {
          mode = kPathModeFallOffPath;
          setExit = false;
        }
        break;
      default:
        break;
    }
    if (setExit) {
      state->exitStateTransition = exit;
    }
    entityStatePinataPath_meSetModeX(state, body, mode);
  }
  if (state->mode < kPathModePushState) {
    entityBodyPinataInst_s* stateBody = BodyOf(state);
    supportPinataActorStateWorkspace_s workspace;
    support::supportPinataActorStateGetWorkspace(&stateBody->pinataBody.actorBody, pad, &workspace);
    if (workspace.buttons == kButtonExit) {
      state->exitStateTransition = kTransitionButton;
      entityStatePinataPath_meSetModeX(state, stateBody, kPathModeButtonExit);
    }
  }
  entityStatePinataPathPreAnim(state, pad);
}

}  // namespace
DETIP_NATIVE(sub_824200C8, meInstPreAnim);

namespace {

// meInstMessage(state, msg): a path avatar message about the avatar the pinata's path runs on (when the avatar it
// concerns has tag 173 or 174) leaves by the exit button transition; the exit button transition's state transition
// message is answered with its button, any other goes to the path state's transition code. (The original returns what
// the last call left in r3, the state when there was none; natively 0.)
uint32_t meInstMessage(obj::objInst_s* inst, obj::objMsg_s* msg) {
  entityStatePinataPathInst_s* state = PathStateOf(inst);
  const uint32_t id = msg->id;
  if (id == kMsgPathAvatar) {
    entityBodyPinataInst_s* body = BodyOf(state);
    entityBodyPinataPath_s* path = PathStackTop(body);
    if (path != nullptr) {
      const auto* pathMsg = actor::AsMsg<entityMsgPathAvatar_s>(msg);
      const int32_t tag = pathMsg->avatar->_pinata.tag;
      if ((tag == kTagPathAvatarA || tag == kTagPathAvatarB) && pathMsg->pathAvatar == path->pathAvatar) {
        state->exitStateTransition = kTransitionButton;
        entityStatePinataPath_meSetModeX(state, body, kPathModeButtonExit);
      }
    }
  } else if (id == kMsgStateTransition && actor::AsMsg<entityMsgStateTransition_s>(msg)->transition == kTransitionButton) {
    actor::AsMsg<entityMsgStateTransition_s>(msg)->value = static_cast<int32_t>(kButtonExit);
    return 0;
  }
  if (msg->id == kMsgStateTransition) {
    entityStatePinataPath_meProcessTransitionMsg(state, actor::AsMsg<entityMsgStateTransition_s>(msg));
  }
  return 0;
}

}  // namespace
DETIP_NATIVE(sub_824202C8, meInstMessage);

// entityStatePinataFlyPathClassFuncGet(): the fly path state's function table, filled on the first call:
// entityStatePinataPathClassFuncInit's, with its own construction, message handler and step.
obj::objFunc_s* entityStatePinataFlyPathClassFuncGet() {
  actor::ClassFuncTable<actor::actorStateFunc_s>& table = FlyPathFuncs();
  return actor::ClassFuncGet(table, [&table] {
    actor::actorStateFunc_s* funcs = table.funcs;
    entityStatePinataPathClassFuncInit(funcs);
    funcs->obj.getSize = entityStatePinataPath_meGetSize;
    funcs->obj.constructor = meInstConstruct;
    funcs->obj.destructor = meInstDestruct;
    funcs->obj.message = meInstMessage;
    funcs->preAnim = meInstPreAnim;
  });
}
DETIP_NATIVE(sub_8241FF78, entityStatePinataFlyPathClassFuncGet);

}  // namespace detip::native::entity
