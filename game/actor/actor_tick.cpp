// actor_tick, native: an actor's tick: its pad, strategy, mind and body ticked, its animation and skeleton updated, its
// body's state and rotation brought up to date, its path object moved, and its leaving the scene's bounds noticed.

#include <cstdint>

#include "core/native.h"
#include "game/actor/actor.h"
#include "game/actor/actor_body.h"
#include "game/actor/actor_body/actor_body_support.h"
#include "game/actor/actor_mind_types.h"
#include "game/actor/actor_pending.h"
#include "game/actor/actor_support.h"
#include "game/obj/obj.h"

namespace detip::native::actor {

namespace {

constexpr uint32_t kMsgOutOfBounds = 26;

// The body's first flag byte: the bits each tick clears (4 and 8 after the body's pre animation update, 2 after the net
// sync tick), and its second: bit 0x80 set while the body cannot move.
constexpr uint8_t kBodyFlagPreAnimA = 0x4;
constexpr uint8_t kBodyFlagPreAnimB = 0x8;
constexpr uint8_t kBodyFlagNetSync = 0x2;
constexpr uint8_t kBodyFlagCannotMove = 0x80;

// The actor's net sync dirty flags the tick sets: 0x400 once its body's actor came to rest, 0x4 while its pad has
// flags, 0x100000 while its pad has flag 0x4 or 0x100.
constexpr uint32_t kDirtyCameToRest = 0x400;
constexpr uint32_t kDirtyPadFlags = 0x4;
constexpr uint32_t kDirtyPadSpecial = 0x100000;
constexpr uint32_t kPadFlagsSpecial = 0x104;

// The bits of byte `index` of the actor's body's flags cleared.
void ClearBodyFlags(actorInst_s* self, uint32_t index, uint8_t bits) {
  uint8_t& flags = BodyFlags(self->body)[index];
  flags = static_cast<uint8_t>(flags & ~bits);
}

}  // namespace

// _actorTickInst(actor): one tick of an actor. Unless it is in a cut scene, its strategy and mind tick first; the body
// ticks (with the actor's pad, or the scene's null pad while its input is ignored or disabled), the animation and
// skeleton update, the net sync ticks, and outside a cut scene the body learns whether it can move. Then its matrix,
// emitters and model, a state it asked for, its synced avatars, its rotation, whether it moved since the last tick,
// its region, its path object, and message 26 when it is outside the scene's bounds; then its age and the object's net
// sync tick. (The original returns objNetSyncTick's leftover r3, which nothing reads; the tick slot returns nothing.)
void _actorTickInst(avatar::avatarInst_s* actor) {
  actorInst_s* self = ActorOf(actor);
  const bool frozen = static_cast<int32_t>(self->cutSceneActive) > 0;
  actorVPadTick(actor);
  if (!frozen) {
    actorStrategyInst_s* strategy = self->strategy;
    if (strategy != nullptr) {
      FuncsOf<actorStrategyFunc_s>(reinterpret_cast<obj::objInst_s*>(strategy))->tick(strategy);
    }
    actorMindInst_s* mind = self->mind;
    if (mind != nullptr) {
      FuncsOf<actorMindFunc_s>(AsObj(mind))->tick(mind, self->_vpad.pad);
    }
  }

  actorBodyInst_s* body = self->body;
  const bool still = body->_input.ignoreThisFrame == 0 && body->_input.disableCount == 0 && body->_input.disableTimer == 0.0f;
  pad::padInfo_s* pad = still ? self->_vpad.pad.get() : app::appSceneGetNullPad(avatar::avatarInstGetScene(actor));
  FuncsOf<actorBodyFunc_s>(AsObj(body))->preAnimUpdate(body, pad);
  ClearBodyFlags(self, 0, kBodyFlagPreAnimA);
  ClearBodyFlags(self, 0, kBodyFlagPreAnimB);
  avatar::avatarAnimUpdateAnimation(actor);
  avatar::avatarSkeletonTick(actor);
  body = self->body;
  FuncsOf<actorBodyFunc_s>(AsObj(body))->postAnimUpdate(body);
  avatar::avatarAnimBuildAnimation(actor);
  _actorNetSyncTick(actor);
  ClearBodyFlags(self, 0, kBodyFlagNetSync);

  ml::mlVec pos;
  if (!frozen) {
    // Whether the body can move, asked with the actor's deflect mask cleared.
    uint32_t* deflectMask = avatar::avatarInstGetDeflectMask(actor);
    const uint32_t surfaceMask = *deflectMask;
    *deflectMask = 0;
    avatar::avatarPosGet(actor, &pos);
    self->body->position.previous = pos;
    body = self->body;
    const actorBodyFunc_s* funcs = FuncsOf<actorBodyFunc_s>(AsObj(body));
    const actorBodyResolveHitsFunc resolve = body->_hit.hitResolverDisabled != 0 ? funcs->resolveHitsDisabled.get() : funcs->resolveHits.get();
    // The original passes the position avatarPosGet left in r4 as well; the resolvers read only the body.
    const uint32_t moves = resolve(body);
    uint8_t& flags = BodyFlags(self->body)[1];
    flags = moves != 0 ? static_cast<uint8_t>(flags & 0x7F) : static_cast<uint8_t>(flags | kBodyFlagCannotMove);
    *deflectMask = surfaceMask;
  }

  avatar::avatarMtxBuild(actor);
  avatar::avatarEmitterTick(actor);
  avatar::avatarModelTick(actor);
  body = self->body;
  FuncsOf<actorBodyFunc_s>(AsObj(body))->postAnimBuild(body);

  // A state asked for: by a net sync update (unless the body is in it already), else by the body's state object.
  body = self->body;
  uint32_t state = 0;
  bool setState = false;
  if (self->_netsync.updateFlags != 0) {
    state = self->_netsync.updateValue;
    self->_netsync.updateFlags = 0;
    setState = static_cast<int32_t>(state) != static_cast<int32_t>(body->_state.id);
  } else {
    const actorStateInst_s* pending = body->_state.controller;
    if (pending != nullptr) {
      state = pending->wantedStateId;
      setState = true;
    }
  }
  if (setState && state != 0) {
    actorBodyStateSetState(body, state);
  }
  actorBodyAnimSyncAvatarSyncCycle(self->body);

  // Where the body's actor is, kept as that actor's own body's wanted position.
  avatar::avatarInst_s* owner = self->body->actor;
  avatar::avatarPosGet(owner, &pos);
  actorBodyInst_s* ownerBody = ActorOf(owner)->body;
  if (ownerBody != nullptr) {
    ownerBody->position.wanted = pos;
  }
  body = self->body;
  avatar::avatarRotGetPYR(body->actor, &body->_move.wantedDirection);
  actorBodyRotationClearWantedRotation(self->body);
  self->body->_input.ignoreThisFrame = 0;
  body = self->body;
  body->_move.wantedVelocity = {0.0f, 0.0f, 0.0f};

  // Whether the body's actor moved since the last tick (beyond the net precision): the body notes a move, and its actor
  // gets dirty flag 0x400 once it comes to rest.
  body = self->body;
  avatar::avatarInst_s* bodyActor = body->actor;
  avatar::avatarPosGet(bodyActor, &pos);
  ml::mlVec* lastPos = &body->_move.haveMovedFrom;
  uint32_t& bodyActorDirty = AsObj(bodyActor)->_netsync.actualDirtyFlags;
  if (ml::mlNetVecIsNear(lastPos, &pos, avatar::avatarInstGetScene(bodyActor)) != 0) {
    if (body->_move.haveMoved != 0) {
      bodyActorDirty |= kDirtyCameToRest;
    }
    body->_move.haveMoved = 0;
  } else {
    body->_move.haveMoved = 1;
  }
  *lastPos = pos;

  uint32_t& dirty = AsObj(actor)->_netsync.actualDirtyFlags;
  const pad::padInfo_s* actorPad = self->_vpad.pad;
  if (pad::padInfoGetFlags(actorPad) != 0) {
    dirty |= kDirtyPadFlags;
  }
  if ((pad::padInfoGetFlags(actorPad) & kPadFlagsSpecial) != 0) {
    dirty |= kDirtyPadSpecial;
  }
  actorRegionTick(actor);

  // The path object follows the body's occupancy: its position, the radius the body returns, and its height (the y
  // scale by the body's height).
  ml::mlVec shapePos;
  body = self->body;
  const float radius = FuncsOf<actorBodyFunc_s>(AsObj(body))->getOccupancyRadius(body, &shapePos);
  scene::scenePathObject_s* pathObject = *avatar::avatarInstGetPathObject(actor);
  body = self->body;
  if (pathObject != nullptr) {
    const float height = avatar::avatarInstGetScale(body->actor)->y * body->height;
    avatar::avatarPathObjectTickEx(pathObject, &shapePos, radius, height);
  }

  // Message 26 when the actor stands outside the scene's bounds (no upper bound on y).
  avatar::avatarPosGet(actor, &pos);
  app::appScene_s* scene = avatar::avatarInstGetScene(actor);
  if (app::appSceneGetHasBounds(scene) != 0) {
    const ml::mlVec* min = app::appSceneGetBoundsMin(scene);
    const ml::mlVec* max = app::appSceneGetBoundsMax(scene);
    const bool inside = pos.x > min->x && pos.x < max->x && pos.y > min->y && pos.z > min->z && pos.z < max->z;
    if (!inside) {
      obj::objMsg_s msg;
      obj::objMsgInit(&msg, kMsgOutOfBounds);
      SendMsg(actor, &msg);
    }
  }

  uint32_t* ticks = avatar::avatarInstGetTicks(actor);
  const uint32_t tickCount = *ticks + 1;
  float* age = avatar::avatarInstGetAge(actor);
  *age += avatar::avatarInstGetTimerSecs(actor);
  app::appScene_s* actorScene = avatar::avatarInstGetScene(actor);
  *ticks = tickCount;
  obj::objNetSyncTick(AsObj(actor), actorScene);
}
DETIP_NATIVE(sub_821BF660, _actorTickInst);

}  // namespace detip::native::actor
