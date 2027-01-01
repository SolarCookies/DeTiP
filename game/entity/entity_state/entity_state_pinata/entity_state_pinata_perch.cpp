// entity_state_pinata_perch, native: the perch state: a flying pinata lands on a perch of a path avatar, sits there and
// leaves.
//
// The update net sync packs the state's mode with the perch state's update pack (0x83DBE1A8), reached through the net
// pending accessor until the net module is native.

#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_perch.h"

#include <algorithm>
#include <bit>
#include <cstdio>

#include "core/native_alloc.h"
#include "game/app/app_frame_rate.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_anim2stand_pending.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_perch_support.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/scene/scene_pinata_astar_types.h"
#include "ml/ml_rnd.h"
#include "ml/ml_rot.h"
#include "ml/ml_vec_b3.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

using namespace statehelp;

namespace {

using State = entityStatePinataPerchInst_s;

constexpr uint32_t kAnimNameSize = 32;

// The transitions the perch leaves by, and the workspace buttons that end it.
constexpr uint32_t kTransitionLeavePerch = 32;
constexpr uint32_t kTransitionPath = 63;
constexpr int32_t kTransitionNone = 66;
constexpr uint32_t kButtonsFly = 4096;
constexpr uint32_t kButtonsPath = 32774;

// The workspace buttons that interrupt the perch and the transitions they ask for.
struct PerchInterrupt {
  uint32_t buttons;
  uint32_t transition;
};

constexpr PerchInterrupt kInterrupts[] = {{4102, 93}, {4105, 5}, {16393, 86}, {16389, 23}};

// Messages the perch state answers: an avatar removed (+4 the avatar going, +12 the avatar sending it) and the
// settled query (answered at +4).
constexpr uint32_t kMsgAvatarRemoved = 317;
constexpr uint32_t kMsgIsSettled = 546;
constexpr int32_t kKindPathA = 173;  // the senders' _pinata.tag that move the path off the avatar
constexpr int32_t kKindPathB = 174;

struct entityMsgAvatarRemoved_s {
  obj::objMsg_s msg;
  Ptr<avatar::avatarInst_s> avatar;
  uint8_t unknown_08[4];
  Ptr<avatar::avatarInst_s> sender;
};

struct entityMsgIsSettled_s {
  obj::objMsg_s msg;
  uint32_t settled;
};

// meUpdateAnimation's tuning: the into step eases towards 0.8 by at most 0.04 a frame, the pinata lands within 0.7
// (0.49 squared) and a degree of its perch, and gets up from its settled anim at a 1 in 20 chance each time it ends.
constexpr float kIntoStepTarget = std::bit_cast<float>(0x3F4CCCCDu);         // 0.8, at 0x8204CCD0
constexpr float kIntoStepDown = std::bit_cast<float>(0xBD23D70Au);           // -0.04, at 0x82161C78
constexpr float kIntoStepUp = std::bit_cast<float>(0x3D23D70Au);             // 0.04, at 0x821613B4
constexpr float kIntoApproachRate = std::bit_cast<float>(0x3DCCCCCDu);       // 0.1, at 0x8215C720
constexpr float kLandedDistanceSquared = std::bit_cast<float>(0x3EFAE147u);  // 0.49, at 0x82161D04
constexpr float kLandedAngle = std::bit_cast<float>(0x3C8EFA35u);            // a degree in radians, at 0x821611E0
constexpr float kLeaveSettledChance = std::bit_cast<float>(0x3D4CCCCDu);     // 0.05, at 0x820CC434
constexpr float kIntoStepStart = std::bit_cast<float>(0x3D8F5C29u);          // 0.07, at 0x82161D08
constexpr float kIntoCountDown = 5.0f;                                       // 0x820E6E90

// The actor's sound channel the settled loop plays on (avatarInst_s +0x508).
constexpr uint32_t kLoopSfxChannel = 4;

constexpr int32_t kNoNode = -1;

// The body's path stack top (entityBodyPinataPathGetCurrent, inlined), null when it is empty.
entityBodyPinataPath_s* PathCurrent(entityBodyPinataInst_s* body) {
  ds::dsList2_s& list = body->pathList;
  if (list.top.get() == list.base.get()) {
    return nullptr;
  }
  return reinterpret_cast<entityBodyPinataPath_s*>(list.top.get() - list.blockSize);
}

// entityBodyPinataPathMovementClear, inlined: the body's path movement forgotten (the next and previous nodes, the
// nodes it avoids and the two avatars it watches).
void PathMovementClear(entityBodyPinataInst_s* body) {
  entityBodyPinataPathMovement_s& movement = body->_pathMovement;
  movement.nextNodeIdx = kNoNode;
  for (int32_t& node : movement.prevNodeIdx) {
    node = kNoNode;
  }
  for (int32_t& node : movement.avoidNodeIdx) {
    node = kNoNode;
  }
  movement.avoidAvatar = nullptr;
  movement.avatarInFront = nullptr;
}

// The settled loop's sound stopped (supportPinataActorStateSfxStopLoopingSound, inlined; the original tests the flag's
// address, never null).
void StopLoopingSound(State* state, avatar::avatarInst_s* actor) {
  scene::sceneSfxUnitRelease(scene::appSceneGetSfxWorkspace(actor->scene), &actor->_sfx.channelData[kLoopSfxChannel].sfxUnit);
  state->playingSfx = 0;
}

// The looping perch sound stopped as the state leaves its settled mode.
void StopSettledSound(State* state, int32_t mode) {
  if (mode == static_cast<int32_t>(kPerchModeSettled)) {
    StopLoopingSound(state, state->state.body->actor);
  }
}

// meSetMode to done, inlined: the state ends with the transition (unless it already has), its looping sound stopped.
void EndWithTransition(State* state, actor::actorBodyInst_s* body, uint32_t transition) {
  state->exitStateTransition = transition;
  const int32_t mode = state->mode;
  if (mode == static_cast<int32_t>(kPerchModeDone)) {
    return;
  }
  StopSettledSound(state, mode);
  state->mode = static_cast<int32_t>(kPerchModeDone);
  pinataactor::pinataactorBodyNetSyncSetWantedStateTransition(pinataactor::PinataBodyOf(body), state->exitStateTransition);
  state->state.wantedStateId = entityStatePinataPerch_meGetStateFromTransition(state, state->exitStateTransition);
}

// The index of the avatar's perch on node, -1 when it has no perches or none is on it.
int32_t FindPerch(avatar::avatarInst_s* avatar, int32_t node) {
  const ds::dsList_s* perches = avatar->_vertexPath.perchList;
  if (perches == nullptr) {
    return -1;
  }
  const auto* end = reinterpret_cast<const avatar::avatarVertexPathPerch_s*>(perches->top.get());
  int32_t index = 0;
  for (const auto* perch = reinterpret_cast<const avatar::avatarVertexPathPerch_s*>(perches->base.get()); perch < end; ++perch, ++index) {
    if (perch->node == node) {
      return index;
    }
  }
  return -1;
}

// The avatar's perch at index (dsListGetBlock without its bounds test, inlined), null without perches (the guest reads
// its fields from address 0 then).
avatar::avatarVertexPathPerch_s* PerchAt(avatar::avatarInst_s* avatar, int32_t index) {
  ds::dsList_s* perches = avatar->_vertexPath.perchList;
  if (perches == nullptr) {
    return nullptr;
  }
  return reinterpret_cast<avatar::avatarVertexPathPerch_s*>(perches->base.get() + perches->blockSize * static_cast<uint32_t>(index));
}

// entityBodyPinataPathPush, inlined: the path to the avatar's perch on the body's path stack (the top entry reused when
// it does not occupy its perch); the path movement forgotten, all of it unless the top was already on that avatar.
void PathPush(entityBodyPinataInst_s* body, avatar::avatarInst_s* avatar, int32_t node, int32_t perch) {
  entityBodyPinataPath_s* top = PathCurrent(body);
  // A new entry is cleared natively, where the guest leaves it as the heap did (startingNodeIdx is never set; see
  // entityBodyPinataPathPushHardcore).
  entityBodyPinataPath_s* entry = (top != nullptr && top->isOccupied == 0) ? top : static_cast<entityBodyPinataPath_s*>(ds::dsList2InsertAndClear(&body->pathList));
  entry->pathAvatar = avatar;
  entry->currentNodeIdx = node;
  entry->isOccupied = 0;
  entry->perchIdx = perch;
  // The top entry is read after the writes, which may have gone to it, as the original does.
  if (top != nullptr && top->pathAvatar.get() == avatar) {
    body->_pathMovement.nextNodeIdx = kNoNode;
  } else {
    PathMovementClear(body);
  }
}

// The state's function table (0x83EDD2D8) and whether it is filled (the byte at 0x83EDD388).
actor::ClassFuncTable<actor::actorStateFunc_s>& PerchFuncs() {
  static actor::ClassFuncTable<actor::actorStateFunc_s> table{New<actor::actorStateFunc_s>(), false};
  return table;
}

// The class slots in the obj and state table types.
int32_t Construct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream) {
  return entityStatePinataPerch_meInstConstruct(StateOf<State>(inst), reinterpret_cast<const entityStatePinataPerchParams_s*>(params), fromStream);
}

void Destruct(obj::objInst_s* inst) {
  entityStatePinataPerch_meInstDestruct(StateOf<State>(inst));
}

uint32_t Message(obj::objInst_s* inst, obj::objMsg_s* msg) {
  entityStatePinataPerch_meInstMessage(StateOf<State>(inst), msg);
  return 0;
}

void PreAnim(actor::actorStateInst_s* state, pad::padInfo_s* pad) {
  entityStatePinataPerch_meInstPreAnim(StateOf<State>(state), pad);
}

uint32_t UpdateParamsSize([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return sizeof(entityStatePinataPerchNetSyncUpdateParams_s);
}

obj::objInst_s* ExecuteUpdate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  meEntityStatePinataPerchNetSyncExecuteUpdate(StateOf<State>(inst), reinterpret_cast<const entityStatePinataPerchNetSyncUpdateParams_s*>(params));
  return inst;
}

// The state's looping sound started; support hands back the request as a signed handle, which the state keeps in its
// playing word.
uint32_t StartLoopingSound(avatar::avatarInst_s* actor, const char* name) {
  int32_t request = 0;
  support::supportPinataActorStateSfxStartLoopingSound(actor, name, &request);
  return static_cast<uint32_t>(request);
}

}  // namespace

// entityStatePinataPerch_meGetSize(sizeInfo): the sizes of the state and of its parameters (176 and 208 bytes on the
// guest). Native only, unmarked: the guest's table points at bifPartPerchPath_meGetSize (sub_822BB1B8), whose sizes are
// the same on the guest but not in the native layouts.
void entityStatePinataPerch_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = sizeof(State);
  sizeInfo->parameters = sizeof(entityStatePinataPerchParams_s);
}

// entityStatePinataPerchClassFuncGet(): the state's function table, filled on the first call:
// actorStateClassFuncInit's, with its own slots and its update net sync (pack, unpack, bit size, params size and
// execute).
obj::objFunc_s* entityStatePinataPerchClassFuncGet() {
  actor::ClassFuncTable<actor::actorStateFunc_s>& table = PerchFuncs();
  return actor::ClassFuncGet(table, [&table] {
    actor::actorStateFunc_s* funcs = table.funcs;
    actor::actorStateClassFuncInit(funcs);
    funcs->obj.getSize = entityStatePinataPerch_meGetSize;
    funcs->obj.constructor = Construct;
    funcs->obj.destructor = Destruct;
    funcs->preAnim = PreAnim;
    funcs->obj.message = Message;
    actor::SetNetSync(funcs->obj.netsync[obj::kSetUpdate], meEntityStatePinataPerchNetSyncPackUpdate, meEntityStatePinataPerchNetSyncUnpackUpdate, meEntityStatePinataPerchNetSyncGetUpdateSize, UpdateParamsSize, ExecuteUpdate);
  });
}
DETIP_NATIVE(sub_82429718, entityStatePinataPerchClassFuncGet);

// entityStatePinataPerch_meSetMode(state, body, mode): the perch state moves to a mode (not again, and never out of
// done), leaving the settled loop's sound behind: flying into the perch then hovering, sitting with a random perch anim
// and its looping sound, flying out (the wanted transition sent), interrupted, leaving (the path popped,
// entityBodyPinataPathPop inlined) and done (the wanted state set from the exit transition). A mode whose anim is
// missing moves on at once.
void entityStatePinataPerch_meSetMode(State* state, actor::actorBodyInst_s* body, uint32_t mode) {
  char name[kAnimNameSize];
  avatar::avatarInst_s* actor = state->state.body->actor;
  const int32_t previous = state->mode;
  if (previous == static_cast<int32_t>(mode) || previous == static_cast<int32_t>(kPerchModeDone)) {
    return;
  }
  if (previous == static_cast<int32_t>(kPerchModeSettled)) {
    StopLoopingSound(state, actor);
  }
  state->mode = static_cast<int32_t>(mode);
  // "<label><suffix>" set as the body's anim: true when it was.
  const auto setAnim = [&](const char* label, const char* suffix) {
    MakeAnimName(name, kAnimNameSize, label, suffix);
    return actor::actorBodyAnimSetAnimSafe(body, name) != 0;
  };
  switch (mode) {
    case kPerchModeInto:
      if (setAnim(state->animLabel, "into")) {
        return;
      }
      if (setAnim("hover", "")) {
        return;
      }
      entityStatePinataPerch_meSetMode(state, body, kPerchModeSettled);
      return;
    case kPerchModeSettled:
      if (state->numAnims > 0) {
        state->animIndex = support::supportPinataActorStateAnimRandomGetNew(state->numAnims, &state->animCounter, 0);
      }
      avatar::avatarAnimTableGetLabel(state->animLabel, state->animIndex, "", name);
      if (actor::actorBodyAnimSetAnimSafe(body, name) == 0) {
        state->exitStateTransition = kTransitionLeavePerch;
        entityStatePinataPerch_meSetMode(state, body, kPerchModeOutOf);
      }
      state->playingSfx = StartLoopingSound(actor, "perchloop");
      return;
    case kPerchModeIdle:
      return;
    case kPerchModeOutOf:
      pinataactor::pinataactorBodyNetSyncSetWantedStateTransition(pinataactor::PinataBodyOf(body), state->exitStateTransition);
      if (setAnim(state->animLabel, "outof")) {
        return;
      }
      entityStatePinataPerch_meSetMode(state, body, kPerchModeLeave);
      return;
    case kPerchModeInterrupted:
      entityStatePinataPerch_meSetMode(state, body, kPerchModeDone);
      return;
    case kPerchModeLeave: {
      // entityBodyPinataPathPop(body, 0), inlined: the owning box's top path is dropped (the last one clears the path
      // movement and the on path flag, and asks its garden trigger for the path details again), and the movement is
      // cleared too when the path below leads elsewhere.
      entityBodyPinataInst_s* pinataBody = EntityPinataBodyOf(body);
      if (PathCurrent(pinataBody) != nullptr) {
        avatar::avatarInst_s* pathActor = body->actor;
        if (IsLocal(pathActor)) {
          entityBodyPinataPath_s* popped = PathCurrent(pinataBody);
          const uint8_t* first = pinataBody->pathList.base;
          if (popped->isOccupied != 0) {
            entityBodyPinataPathSetOccupied(pathActor, pinataBody, 0);
          }
          if (reinterpret_cast<const uint8_t*>(popped) != first) {
            ds::dsList2RemoveBlockQuick(&pinataBody->pathList, popped);
          } else {
            PathMovementClear(pinataBody);
            if (BodyFlag(pinataBody, kFlagOnPath) != 0) {
              BodyFlag(pinataBody, kFlagOnPath) = 0;
              scene::scenePinataTriggerAvatar_s* trigger = pinataactor::PinataActorOf(pathActor)->triggerActivator;
              if (trigger != nullptr) {
                trigger->enabled = 1;
              }
            }
          }
          // The popped entry is read again after the removal, as the original does.
          const entityBodyPinataPath_s* next = PathCurrent(pinataBody);
          if (next != nullptr && popped->pathAvatar.get() != next->pathAvatar.get()) {
            PathMovementClear(pinataBody);
          }
        }
      }
      entityStatePinataPerch_meSetMode(state, body, kPerchModeDone);
      return;
    }
    case kPerchModeDone:
      pinataactor::pinataactorBodyNetSyncSetWantedStateTransition(pinataactor::PinataBodyOf(body), state->exitStateTransition);
      state->state.wantedStateId = entityStatePinataPerch_meGetStateFromTransition(state, state->exitStateTransition);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_824297E0, entityStatePinataPerch_meSetMode);

// entityStatePinataPerch_meInstDestruct(state): the body's perching flag cleared, and its hit resolver back on when the
// state turned it off.
void entityStatePinataPerch_meInstDestruct(State* state) {
  actor::actorBodyInst_s* body = state->state.body;
  BodyFlag(EntityPinataBodyOf(body), kFlagPerching) = 0;
  if (state->hitResolverDisabled != 0) {
    actor::actorBodyHitEnableHitResolver(body);
  }
}
DETIP_NATIVE(sub_8242A180, entityStatePinataPerch_meInstDestruct);

// entityStatePinataPerch_meInstPreAnim(state, pad): the state's clock (_actorStateInstPreAnim, inlined); then, until
// the state is done, it leaves a perch it can no longer use, or animates and updates its mode.
void entityStatePinataPerch_meInstPreAnim(State* state, pad::padInfo_s* pad) {
  actor::actorBodyInst_s* body = state->state.body;
  const float time = state->state.time;
  const int32_t mode = state->mode;
  avatar::avatarInst_s* actor = body->actor;
  state->state.time = TimeStep(actor) + time;
  if (mode == static_cast<int32_t>(kPerchModeDone)) {
    return;
  }
  if (entityStatePinataPerchCheckPerch(EntityPinataBodyOf(body)) == 0) {
    state->exitStateTransition = kTransitionLeavePerch;
    entityStatePinataPerch_meSetMode(state, body, kPerchModeLeave);
    return;
  }
  entityStatePinataPerch_meUpdateAnimation(state, actor, body);
  entityStatePinataPerch_meUpdateState(state, body, pad);
}
DETIP_NATIVE(sub_8242A1A8, entityStatePinataPerch_meInstPreAnim);

// entityStatePinataPerch_meInstMessage(state, msg): the transition message goes to the transition code; when the avatar
// the pinata perches on is removed by a path avatar, its path moves off it and it leaves; the settled query is
// answered.
void entityStatePinataPerch_meInstMessage(State* state, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id == kMsgAvatarRemoved) {
    const entityMsgAvatarRemoved_s* removed = reinterpret_cast<const entityMsgAvatarRemoved_s*>(msg);
    actor::actorBodyInst_s* body = state->state.body;
    const entityBodyPinataPath_s* current = PathCurrent(EntityPinataBodyOf(body));
    const int32_t kind = removed->sender->_pinata.tag;
    if (kind != kKindPathA && kind != kKindPathB) {
      return;
    }
    // A body without a path reads the word at guest address 0 here; natively no path has no avatar.
    avatar::avatarInst_s* avatar = removed->avatar;
    if (current == nullptr || avatar != current->pathAvatar.get()) {
      return;
    }
    entityBodyPinataPathExchangeAvatar(EntityPinataBodyOf(body), avatar, nullptr);
    state->exitStateTransition = kTransitionLeavePerch;
    entityStatePinataPerch_meSetMode(state, body, kPerchModeLeave);
  } else if (id == kMsgStateTransition) {
    entityStatePinataPerch_meProcessTransitionMsg(state, AsTransitionMsg(msg));
  } else if (id == kMsgIsSettled) {
    reinterpret_cast<entityMsgIsSettled_s*>(msg)->settled = state->mode == static_cast<int32_t>(kPerchModeSettled) ? 1u : 0u;
  }
}
DETIP_NATIVE(sub_8242A240, entityStatePinataPerch_meInstMessage);

// entityStatePinataPerchCheckPerch(body): whether the body may stay on its perch: always for a remote copy; on the
// owning box the path's perch must be enabled, big enough for the pinata's flying path size and free or its own, and
// the path avatar's target group (when it has one) must be enabled.
uint32_t entityStatePinataPerchCheckPerch(entityBodyPinataInst_s* body) {
  const entityBodyPinataPath_s* current = PathCurrent(body);
  avatar::avatarInst_s* actor = BodyActor(body);
  if (!IsLocal(actor)) {
    return 1;
  }
  if (current == nullptr) {
    return 0;
  }
  avatar::avatarInst_s* pathAvatar = current->pathAvatar;
  if (pathAvatar == nullptr) {
    return 0;
  }
  const int32_t perchIdx = current->perchIdx;
  if (perchIdx < 0) {
    return 0;
  }
  // avatarVertexPathGetPerch, inlined. Without a perch list the guest reads the perch at address 0; natively there is
  // no perch to stay on.
  const avatar::avatarVertexPathPerch_s* perch = PerchAt(pathAvatar, perchIdx);
  if (perch == nullptr || perch->isDisabled != 0) {
    return 0;
  }
  const stats::statsActorCommon_s* stats = ActorStats(actor);
  if (static_cast<int32_t>(perch->value) < stats->movement.db.fly.pathSize) {
    return 0;
  }
  const avatar::avatarInst_s* occupiedBy = perch->occupiedBy;
  if (occupiedBy != nullptr && occupiedBy != actor) {
    return 0;
  }
  const ds::dsHandleUnit_s* group = support::supportPinataMsg_Send_GetTargetGroup(pathAvatar);
  if (group == nullptr) {
    return 1;
  }
  const auto* unit = static_cast<const scene::scenePinataTargetGroupUnit_s*>(group->object.get());
  if (unit == nullptr) {
    return 0;
  }
  return unit->isEnabled != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_8242A320, entityStatePinataPerchCheckPerch);

// entityStatePinataPerch_meUpdateState(state, body, pad): once past flying in, the buttons of the pad's workspace end
// the perch: flying off (when the actor may fly) or onto a path leave through the out of anim (meSetMode to out of,
// inlined), the cheer, sleep, scared and dizzied transitions interrupt it (meSetMode to interrupted, inlined).
void entityStatePinataPerch_meUpdateState(State* state, actor::actorBodyInst_s* body, pad::padInfo_s* pad) {
  const int32_t mode = state->mode;
  if (mode <= 0) {
    return;
  }
  supportPinataActorStateWorkspace_s workspace;
  support::supportPinataActorStateGetWorkspace(body, pad, &workspace);
  const uint32_t buttons = workspace.buttons;
  avatar::avatarInst_s* actor = state->state.body->actor;
  const uint32_t moveFlags = JuiceOf(actor)->runtime.hasFlagsTo;
  const auto leave = [&](uint32_t transition) {
    state->exitStateTransition = transition;
    if (mode == static_cast<int32_t>(kPerchModeOutOf) || mode == static_cast<int32_t>(kPerchModeDone)) {
      return;
    }
    if (mode == static_cast<int32_t>(kPerchModeSettled)) {
      StopLoopingSound(state, actor);
    }
    state->mode = static_cast<int32_t>(kPerchModeOutOf);
    pinataactor::pinataactorBodyNetSyncSetWantedStateTransition(pinataactor::PinataBodyOf(body), state->exitStateTransition);
    char name[kAnimNameSize];
    MakeAnimName(name, kAnimNameSize, state->animLabel, "outof");
    if (actor::actorBodyAnimSetAnimSafe(body, name) == 0) {
      entityStatePinataPerch_meSetMode(state, body, kPerchModeLeave);
    }
  };
  if ((moveFlags & kJuiceFlagCanFly) != 0 && buttons == kButtonsFly) {
    leave(kTransitionLeavePerch);
    return;
  }
  if (buttons == kButtonsPath) {
    leave(kTransitionPath);
    return;
  }
  uint32_t transition = 0;
  bool found = false;
  for (const PerchInterrupt& interrupt : kInterrupts) {
    if (buttons == interrupt.buttons) {
      transition = interrupt.transition;
      found = true;
      break;
    }
  }
  if (!found) {
    return;
  }
  state->exitStateTransition = transition;
  if (mode == static_cast<int32_t>(kPerchModeInterrupted) || mode == static_cast<int32_t>(kPerchModeDone)) {
    return;
  }
  if (mode == static_cast<int32_t>(kPerchModeSettled)) {
    StopLoopingSound(state, actor);
  }
  state->mode = static_cast<int32_t>(kPerchModeInterrupted);
  entityStatePinataPerch_meSetMode(state, body, kPerchModeDone);
}
DETIP_NATIVE(sub_8242A440, entityStatePinataPerch_meUpdateState);

// entityStatePinataPerch_meUpdateAnimation(state, actor, body): flying into the perch, the pinata eases towards its
// perch position and rotation until it has landed (or the countdown ends) and settles; on the owning box a wanted
// transition then ends the state at once. Settled, each time its anim ends it may get up to groom (1 in 20), else it is
// held on the perch. Grooming goes back to settled once the anim cannot be set; out of the perch leaves at the anim's
// end.
void entityStatePinataPerch_meUpdateAnimation(State* state, avatar::avatarInst_s* actor, actor::actorBodyInst_s* body) {
  ml::mlVec position;
  ml::mlRot_s wantedRot;
  ml::mlVec wantedPos;
  ml::mlRot_s rotation;
  const int32_t hasPerch = support::supportPinataActorPathGetTargetPerchPosRot(body, &wantedPos, &wantedRot);
  switch (static_cast<uint32_t>(state->mode)) {
    case kPerchModeInto: {
      if (hasPerch != 0) {
        avatar::avatarPosGet(actor, &position);
        avatar::avatarRotGetPYR(actor, &rotation);
        actor::actorBodyInst_s* pinataBody = actor::ActorOf(actor)->body;
        pinataBody->_rotation.wantedRot = wantedRot;
        const float fraction = state->perchIntoStepFraction;
        const float gap = kIntoStepTarget - fraction;
        // Frame rate fix: the original grows the share by at most 0.04 a frame and moves by that share of the way left (at
        // least 0.1), so above 30 fps the pinata landed sooner. Both taken over the frame's console frames instead.
        const float seconds = frame_rate::FrameSeconds();
        const float frames = frame_rate::ConsoleFrames(seconds);
        const float down = kIntoStepDown * frames;
        const float step = std::min(std::max(down, gap), kIntoStepUp * frames);
        const float eased = step + fraction;
        state->perchIntoStepFraction = eased;
        ml::mlVecMeApproach(&position, &wantedPos, frame_rate::ShareOver(eased, seconds), kIntoApproachRate * frames);
        actor::actorPosSet(actor, &position);
        const float distanceSquared = DistanceSq(wantedPos, position);
        bool landed = distanceSquared < kLandedDistanceSquared && ml::mlRotIsNear(&rotation, &wantedRot, kLandedAngle);
        if (!landed && std::bit_cast<uint32_t>(state->countDownTimer) != 0) {
          const float left = state->countDownTimer - TimeStep(actor);
          state->countDownTimer = std::max(left, 0.0f);
          landed = state->countDownTimer == 0.0f;
        }
        if (landed) {
          entityStatePinataPerch_meSetMode(state, body, kPerchModeSettled);
        }
      }
      // A wanted transition on the owning box ends the state (meSetMode to done, inlined).
      if (!IsLocal(actor)) {
        return;
      }
      const int32_t transition = pinataactor::PinataActorOf(actor)->stateTransitionGoal;
      if (transition == kTransitionNone || transition == 0) {
        return;
      }
      const int32_t mode = state->mode;
      state->exitStateTransition = static_cast<uint32_t>(transition);
      if (mode == static_cast<int32_t>(kPerchModeDone)) {
        return;
      }
      StopSettledSound(state, mode);
      state->mode = static_cast<int32_t>(kPerchModeDone);
      pinataactor::pinataactorBodyNetSyncSetWantedStateTransition(pinataactor::PinataBodyOf(body), state->exitStateTransition);
      state->state.wantedStateId = entityStatePinataPerch_meGetStateFromTransition(state, state->exitStateTransition);
      return;
    }
    case kPerchModeSettled: {
      if (avatar::avatarAnimIsStreamAtEnd(actor, 0) != 0) {
        if (!ml::mlRndInstFloat(ml::mlRndGetGlobalPtr(), kLeaveSettledChance)) {
          return;
        }
        // meSetMode to idle, inlined.
        const int32_t mode = state->mode;
        if (mode == static_cast<int32_t>(kPerchModeIdle) || mode == static_cast<int32_t>(kPerchModeDone)) {
          return;
        }
        StopSettledSound(state, mode);
        state->mode = static_cast<int32_t>(kPerchModeIdle);
        return;
      }
      if (hasPerch == 0) {
        return;
      }
      avatar::avatarRotSetPYR(actor, &wantedRot);
      if (actor::ActorOf(actor)->body != nullptr) {
        actor::actorBodyRotationClearWantedRotation(actor::ActorOf(actor)->body);
      }
      actor::actorPosSet(actor, &wantedPos);
      return;
    }
    case kPerchModeIdle:
      if (actor::actorBodyAnimSetAnimSafe(body, "groom") == 0) {
        entityStatePinataPerch_meSetMode(state, body, kPerchModeSettled);
      }
      return;
    case kPerchModeOutOf:
      if (avatar::avatarAnimIsStreamAtEnd(actor, 0) != 0) {
        entityStatePinataPerch_meSetMode(state, body, kPerchModeLeave);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_8242A688, entityStatePinataPerch_meUpdateAnimation);

// entityStatePinataPerch_meInstConstruct(state, params, fromStream): a new perch state needs the body's path to end on
// a perch of its avatar (else it leaves at once, transition 32). The owning box pushes the path to that perch, and,
// when that path's perch is not set yet, the path to the perch on its node too. The anims are the "perch" ones (or
// "stand" ones without any). A pinata whose stats let it perch and whose perch is good occupies it and flies into it;
// otherwise it leaves for a path (avoiding the node when it may perch, transition 63). A remote copy turns its hit
// resolver off. Always 1.
int32_t entityStatePinataPerch_meInstConstruct(State* state, [[maybe_unused]] const entityStatePinataPerchParams_s* params, int32_t fromStream) {
  actor::actorBodyInst_s* body = state->state.body;
  entityBodyPinataInst_s* pinataBody = EntityPinataBodyOf(body);
  avatar::avatarInst_s* actor = body->actor;
  const stats::statsActorCommon_s* stats = ActorStats(actor);
  entityBodyPinataPath_s* current = PathCurrent(pinataBody);
  if (fromStream == 0) {
    if (current == nullptr || current->pathAvatar == nullptr) {
      EndWithTransition(state, body, kTransitionLeavePerch);
      return 1;
    }
    const int32_t perch = FindPerch(current->pathAvatar, current->currentNodeIdx);
    if (perch < 0) {
      EndWithTransition(state, body, kTransitionLeavePerch);
      return 1;
    }
    BodyFlag(pinataBody, kFlagPerching) = 1;
    BodyFlag(pinataBody, kFlagHovering) = 1;
    avatar::avatarInst_s* avatar = current->pathAvatar;
    const int32_t node = PerchAt(avatar, perch)->node;
    if (IsLocal(body->actor)) {
      pinataBody->_pathMovement.pathScale = 1.0f;
      PathPush(pinataBody, avatar, node, perch);
    }
    current = PathCurrent(pinataBody);
    if (current->perchIdx == kNoNode && current->currentNodeIdx != kNoNode) {
      avatar::avatarInst_s* pathAvatar = current->pathAvatar;
      const int32_t pathPerch = FindPerch(pathAvatar, current->currentNodeIdx);
      if (pathPerch < 0) {
        EndWithTransition(state, body, kTransitionLeavePerch);
        return 1;
      }
      const int32_t pathNode = PerchAt(pathAvatar, pathPerch)->node;
      if (IsLocal(body->actor)) {
        pinataBody->_pathMovement.pathScale = 1.0f;
        PathPush(pinataBody, pathAvatar, pathNode, pathPerch);
      }
      current = PathCurrent(pinataBody);
    }
    NetSyncConstructState(pinataBody);
    pinataBody->noFlyTimer = 0.0f;
  }
  state->animLabel = "perch";
  state->numAnims = avatar::avatarAnimTableGetAnimCount(body->actor, "perch");
  state->animCounter = 1;
  if (state->numAnims < 0) {
    state->animLabel = "stand";
    state->numAnims = avatar::avatarAnimTableGetAnimCount(body->actor, "stand");
    state->animCounter = 1;
  }
  if (fromStream == 0) {
    if (stats->movement.db.fly.canPerch != 0 && entityStatePinataPerchCheckPerch(pinataBody) != 0) {
      entityBodyPinataPathSetOccupied(actor, pinataBody, 1);
      state->perchIntoStepFraction = kIntoStepStart;
      entityStatePinataPerch_meSetMode(state, body, kPerchModeInto);
      support::supportPinataActorMoveSetAddVelocityToPosition(body, 0, 0, 0);
    } else {
      if (stats->movement.db.fly.canPerch != 0) {
        entityBodyPinataPathMovementAddAvoidNode(pinataBody, current->currentNodeIdx);
      }
      state->exitStateTransition = kTransitionPath;
      entityStatePinataPerch_meSetMode(state, body, kPerchModeLeave);
      return 1;
    }
  }
  state->countDownTimer = kIntoCountDown;
  if (IsLocal(actor)) {
    state->hitResolverDisabled = 0;
    return 1;
  }
  state->hitResolverDisabled = 1;
  DisableHitResolver(body);
  return 1;
}
DETIP_NATIVE(sub_82429B60, entityStatePinataPerch_meInstConstruct);

// entityStatePinataPerch_meProcessTransitionMsg(state, msg): the buttons that take the transition the message asks
// about; one the perch state cannot take comes back changed to 125 or 127. The path transitions ask the shared path
// code.
void entityStatePinataPerch_meProcessTransitionMsg(State* state, entityMsgStateTransition_s* msg) {
  switch (msg->transition) {
    case 5:
      msg->value = 4105;
      return;
    case 23:
      msg->value = 16389;
      return;
    case 32:
    case 33:
    case 75:
      msg->value = static_cast<int32_t>(kButtonsFly);
      return;
    case 63:
    case 64:
      support::supportPinataActorStatePathProcessGetButtonsMsg(&state->state, &msg->msg, kButtonsFly);
      return;
    case 66:
    case 67:
    case 98:
      msg->transition = kTransitionNotTaken;
      msg->value = 0;
      return;
    case 86:
      msg->value = 16393;
      return;
    case 93:
      msg->value = 4102;
      return;
    default:
      msg->transition = kTransitionHostOnly;
      msg->value = static_cast<int32_t>(kButtonsFly);
      return;
  }
}
DETIP_NATIVE(sub_8242A9E0, entityStatePinataPerch_meProcessTransitionMsg);

// entityStatePinataPerch_meGetStateFromTransition(state, transition): the body state a transition from the perch leads
// to; the path transitions ask the shared path code (and fly, 50, when it has none); any other leads nowhere (0) on the
// owning box and to the stand on a remote copy.
uint32_t entityStatePinataPerch_meGetStateFromTransition(State* state, uint32_t transition) {
  actor::actorBodyInst_s* body = state->state.body;
  switch (transition) {
    case 5:
      return 22;
    case 23:
      return 40;
    case 32:
    case 33:
    case 63:
    case 64: {
      const uint32_t id = support::supportPinataActorStatePathGetStateId(body, transition);
      return id != 0 ? id : 50u;
    }
    case 86:
      return 93;
    case 93:
      return 101;
    default:
      return IsLocal(body->actor) ? 0u : kStateIdStand;
  }
}
DETIP_NATIVE(sub_8242ABE0, entityStatePinataPerch_meGetStateFromTransition);

// meEntityStatePinataPerchNetSyncGetUpdateSize(state): the bits of the update: the state's mode as the update pack
// takes it.
uint32_t meEntityStatePinataPerchNetSyncGetUpdateSize([[maybe_unused]] const obj::objInst_s* inst) {
  return net::netPackInstGetBits(net::netPackGetEntityStatePerchUpdatePack());
}
DETIP_NATIVE(sub_8242AE20, meEntityStatePinataPerchNetSyncGetUpdateSize);

// meEntityStatePinataPerchNetSyncPackUpdate(state, buffer, bitOffset): the state's mode packed at the bit offset, which
// moves past it. The pack reads a copy of the mode, as the original does from its stack.
void meEntityStatePinataPerchNetSyncPackUpdate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* bitOffset) {
  const State* state = StateOf<State>(inst);
  live::netPackInst_s* pack = net::netPackGetEntityStatePerchUpdatePack();
  const int32_t mode = state->mode;
  net::netPackInstCompressTo(pack, buffer, &mode, 0, *bitOffset);
  *bitOffset += net::netPackInstGetBits(pack);
}
DETIP_NATIVE(sub_8242AE30, meEntityStatePinataPerchNetSyncPackUpdate);

// meEntityStatePinataPerchNetSyncUnpackUpdate(state, params, buffer, bitOffset): the update's mode read into its
// parameters; the bit offset moves past it.
void meEntityStatePinataPerchNetSyncUnpackUpdate([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* bitOffset) {
  auto* update = reinterpret_cast<entityStatePinataPerchNetSyncUpdateParams_s*>(params);
  live::netPackInst_s* pack = net::netPackGetEntityStatePerchUpdatePack();
  net::netPackInstCompressFrom(pack, buffer, &update->mode, 0, *bitOffset);
  *bitOffset += net::netPackInstGetBits(pack);
}
DETIP_NATIVE(sub_8242AE98, meEntityStatePinataPerchNetSyncUnpackUpdate);

// meEntityStatePinataPerchNetSyncExecuteUpdate(state, params): a remote state takes the update's mode
// (entityStatePinataPerch_meSetMode). Returns the state.
State* meEntityStatePinataPerchNetSyncExecuteUpdate(State* state, const entityStatePinataPerchNetSyncUpdateParams_s* params) {
  entityStatePinataPerch_meSetMode(state, state->state.body, params->mode);
  return state;
}
DETIP_NATIVE(sub_8242AF00, meEntityStatePinataPerchNetSyncExecuteUpdate);

// entityStatePinataPerchInst_Serialise(stream, state): a perch state instance (176 bytes on the guest): mode,
// exitStateTransition, playingSfx, animDuration, numAnims, animCounter, animIndex, countDownTimer,
// perchIntoStepFraction.
int32_t entityStatePinataPerchInst_Serialise(serialise::serialiseStream_s* stream, State* state) {
  using namespace serialise;
  actor::SetSize<State>(stream);
  RWInt(stream, &state->mode, "mode");
  RWIntLeaveSuccess(stream, &state->exitStateTransition, "exitStateTransition");
  RWBool(stream, &state->playingSfx, "playingSfx");
  RWFloat(stream, &state->animDuration, "animDuration");
  RWInt(stream, &state->numAnims, "numAnims");
  RWInt(stream, &state->animCounter, "animCounter");
  RWInt(stream, &state->animIndex, "animIndex");
  RWFloat(stream, &state->countDownTimer, "countDownTimer");
  RWFloat(stream, &state->perchIntoStepFraction, "perchIntoStepFraction");
  return 1;
}
DETIP_NATIVE(sub_8242AF40, entityStatePinataPerchInst_Serialise);

}  // namespace detip::native::entity
