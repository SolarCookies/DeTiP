// entity_move_pinata, native: the pinata's move controller: steering towards the wanted velocity, gravity and water, and
// the anim's move delta added to the body's position.

#include "game/entity/entity_move/entity_move_pinata.h"

#include <cmath>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/actor/actor_body/actor_body_support.h"  // actor_body_pending.h: entityMovePinataModes_s, entityMovePinataGetModes
#include "game/actor/actor_support.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_move/entity_move_pending.h"
#include "game/entity/entity_support.h"
#include "game/serialise/serialise.h"
#include "ml/ml_mtx_b2.h"
#include "ml/ml_vec_ops.h"
#include "ml/ml_yaw.h"

namespace detip::native::entity {

namespace {

// The message ids the controller answers (objMsg_e; the beta's names for them in brackets).
constexpr uint32_t kMsgSetInitialAction = 11;  // the anim event message: its event, of type 67, carries a gravity flag
constexpr uint32_t kMsgGetEnableGravity = 485;  // (CanCauseTrampleDamage) the gravity flag answered at +4
constexpr uint32_t kMsgSetMoveFlags = 486;      // (GetScared) the flags at +4 .. +16, the data scale at +20; negative keeps
constexpr uint16_t kActionTypeMove = 67;        // the event type that carries a gravity flag

// The anim event that carries a gravity flag: animEvent_Pinata_ToggleGravity, a record of the anim events asset
// (game/anim/anim_event_types.h).
using MoveEvent_s = anim::animEvent_Pinata_ToggleGravity_Structure_s;

// MeEdit of the file (82BD4754): the deceleration and maximum acceleration factors while the body is slowed down.
constexpr float kDecelerationFactor = 10.0f;
constexpr float kMaxAccelerationFactor = 4.0f;
constexpr float kDecelerationScale = 4.0f;  // 0x8216118C: the deceleration, against the acceleration
constexpr float kGravityScale = 10.0f;      // 0x8210A9F4
constexpr float kMaxHeight = 170.0f;        // 0x82161804

// The pinata body flags the controller reads (their byte from the flags at +1040).
constexpr uint32_t kFlagClampHeight = 18;   // +1058: the height is held to kMaxHeight ...
constexpr uint32_t kFlagIgnoreHeight = 52;  // +1092: ... unless this one is set
constexpr uint32_t kFlagSlowedDown = 112;   // +1152 (beta: MeEdit's factors apply); also: the horizontal velocity is redone along the yaw

// The pinata move's function table (0x83EB2660) and whether it is filled (the byte at 0x83EB270C).
actor::ClassFuncTable<actor::actorMoveFunc_s>& MoveFuncs() {
  static actor::ClassFuncTable<actor::actorMoveFunc_s> table{New<actor::actorMoveFunc_s>(), false};
  return table;
}

// The controller's functions in the obj slots' types.
int32_t Construct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream) {
  return entityMovePinata_meInstConstruct(reinterpret_cast<actor::actorMoveInst_s*>(inst), reinterpret_cast<const entityMovePinataParams_s*>(params), fromStream);
}

uint32_t Message(obj::objInst_s* inst, obj::objMsg_s* msg) {
  return entityMovePinata_meInstMessage(reinterpret_cast<actor::actorMoveInst_s*>(inst), msg);
}

// The first hit result of the body is valid (hitResultIsValid, inlined).
bool FirstHitValid(const actor::actorBodyInst_s* body) {
  return body->_hit.hitResults[0].result.isValid != 0;
}

uint8_t PinataFlag(actor::actorBodyInst_s* body, uint32_t flag) {
  return pinataactor::PinataBodyOf(body)->flags[flag];
}

}  // namespace

// entityMovePinata_meGetSize(sizeInfo): the sizes of a pinata move and of its parameters (136 and 200 bytes on the
// guest).
void entityMovePinata_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = sizeof(entityMovePinataInst_s);
  sizeInfo->parameters = sizeof(entityMovePinataParams_s);
}
DETIP_NATIVE(sub_823A0AF8, entityMovePinata_meGetSize);

// entityMovePinataClassFuncGet(): the pinata move's function table, filled on the first call: actorMoveClassFuncInit's,
// with its own slots. The original's first call returns what the base init leaves in r3 rather than the table; the
// native one returns the table every time.
obj::objFunc_s* entityMovePinataClassFuncGet() {
  actor::ClassFuncTable<actor::actorMoveFunc_s>& table = MoveFuncs();
  return actor::ClassFuncGet(table, [&table] {
    actor::actorMoveFunc_s* funcs = table.funcs;
    actor::actorMoveClassFuncInit(funcs);
    funcs->obj.getSize = entityMovePinata_meGetSize;
    funcs->obj.constructor = Construct;
    funcs->obj.destructor = obj::objNullDestructor;
    funcs->obj.message = Message;
    funcs->preAnim = entityMovePinata_meInstPreAnim;
    funcs->postAnim = entityMovePinata_meInstPostAnim;
  });
}
DETIP_NATIVE(sub_823A0B10, entityMovePinataClassFuncGet);

// entityMovePinata_meInstConstruct(move, params, fromStream): a new controller takes its gravity flag from the
// parameters, adds none of its velocity to the position, has no external vertical velocity and a data scale of 1.
// Always succeeds.
int32_t entityMovePinata_meInstConstruct(actor::actorMoveInst_s* move, const entityMovePinataParams_s* params, int32_t fromStream) {
  if (fromStream != 0) {
    return 1;
  }
  entityMovePinataInst_s* pinata = EntityMovePinataOf(move);
  pinata->addXVelocityToPosition = 0;
  pinata->addYVelocityToPosition = 0;
  pinata->enableGravity = params->enableGravity;
  pinata->externalYVelocity = 0.0f;
  pinata->addZVelocityToPosition = 0;
  pinata->moveDataScale = 1.0f;
  return 1;
}
DETIP_NATIVE(sub_823A0BA8, entityMovePinata_meInstConstruct);

// entityMovePinata_meInstMessage(move, msg): the initial action's gravity flag, the gravity flag asked for, or the flags
// and data scale set (a negative value keeps the old one). The original leaves the controller in r3 on every path and
// no caller reads it; the native answer is 0.
uint32_t entityMovePinata_meInstMessage(actor::actorMoveInst_s* move, obj::objMsg_s* msg) {
  entityMovePinataInst_s* pinata = EntityMovePinataOf(move);
  const uint32_t id = msg->id;
  if (id == kMsgSetInitialAction) {
    const auto* event = reinterpret_cast<const MoveEvent_s*>(actor::AsMsg<actor::actorAnimEventMsg_s>(msg)->event.get());
    if (event->unit.common.eventId == kActionTypeMove) {
      pinata->enableGravity = static_cast<uint32_t>(event->enableGravity);
    }
  } else if (id == kMsgGetEnableGravity) {
    actor::AsMsg<entityMsgMoveGravity_s>(msg)->enableGravity = pinata->enableGravity;
  } else if (id == kMsgSetMoveFlags) {
    const entityMsgMoveFlags_s* flags = actor::AsMsg<entityMsgMoveFlags_s>(msg);
    if (static_cast<int32_t>(flags->enableGravity) >= 0) {
      pinata->enableGravity = flags->enableGravity;
    }
    if (static_cast<int32_t>(flags->addXVelocityToPosition) >= 0) {
      pinata->addXVelocityToPosition = flags->addXVelocityToPosition;
    }
    if (static_cast<int32_t>(flags->addYVelocityToPosition) >= 0) {
      pinata->addYVelocityToPosition = flags->addYVelocityToPosition;
    }
    if (static_cast<int32_t>(flags->addZVelocityToPosition) >= 0) {
      pinata->addZVelocityToPosition = flags->addZVelocityToPosition;
    }
    const float scale = flags->moveDataScale;
    if (!(scale < 0.0f)) {
      pinata->moveDataScale = scale;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_823A0BF0, entityMovePinata_meInstMessage);

// entityMovePinata_meInstPreAnim(move, pad): the controller's clock advanced (_actorMoveInstPreAnim, inlined), then the
// body's motion updated.
void entityMovePinata_meInstPreAnim(actor::actorMoveInst_s* move, [[maybe_unused]] pad::padInfo_s* pad) {
  actor::actorBodyInst_s* body = move->body;
  move->time += body->actor->_timer.secs;
  entityMovePinata_meUpdateBodyMotion(EntityMovePinataOf(move), body);
}
DETIP_NATIVE(sub_823A0C90, entityMovePinata_meInstPreAnim);

// entityMovePinata_meUpdateBodyMotion(move, body): the body's velocity steered towards its wanted velocity
// (decelerating four times as hard as it accelerates, harder still while slowed down). With gravity (and a valid hit
// below), the vertical velocity becomes the external one, which water adjusts or gravity pulls on; without it the
// external velocity is zero.
void entityMovePinata_meUpdateBodyMotion(entityMovePinataInst_s* move, actor::actorBodyInst_s* body) {
  avatar::avatarInst_s* avatar = body->actor;
  const float acceleration = body->_move.acceleration.current.accelScale;
  const bool hitValid = FirstHitValid(body);
  uint32_t enableGravity = move->enableGravity;
  float deceleration = acceleration * kDecelerationScale;
  ml::mlVec wanted = body->_move.wantedVelocity;
  ml::mlVec velocity = avatar->velocity;
  float accelerationMax = body->_move.acceleration.current.accelMax;
  if (!hitValid) {
    enableGravity = 0;
  }
  if (PinataFlag(body, kFlagSlowedDown) != 0) {
    deceleration = kDecelerationFactor * acceleration;
    accelerationMax *= kMaxAccelerationFactor;
  }
  float* externalY = &move->externalYVelocity;
  if (enableGravity != 0) {
    avatar::avatarInst_s* actor = body->actor;
    const float step = actor->_timer.secs;
    support::supportMotionUpdateVelocity(&velocity, &wanted, acceleration, accelerationMax, deceleration, actor->scene);
    *externalY = velocity.y;
    if (support::supportPinataActorMoveAdjustForWater(body, externalY) == 0) {
      const float pull = body->_move.gravity * step;
      *externalY += pull * kGravityScale;
    }
  } else {
    support::supportMotionUpdateVelocity(&velocity, &wanted, acceleration, accelerationMax, deceleration, avatar->scene);
    *externalY = 0.0f;
    support::supportPinataActorMoveAdjustForWater(body, externalY);
  }
  avatar::avatarVelocitySet(body->actor, &velocity);
}
DETIP_NATIVE(sub_823A0F88, entityMovePinata_meUpdateBodyMotion);

// entityMovePinata_meInstPostAnim(move): moves the body by the anim's move delta, turned into the world by the body's
// rotation and scaled by the data scale, and by the velocity in the axes it is enabled for (taken into the body's frame
// and back, times the step), then by the external vertical velocity times the step. The avatar's vertical velocity is
// held at the body's lowest; on the ground with gravity (or when asked) the horizontal velocity is redone along the yaw
// at its length. A body may hold its height to 170.
void entityMovePinata_meInstPostAnim(actor::actorMoveInst_s* move) {
  entityMovePinataInst_s* pinata = EntityMovePinataOf(move);
  actor::actorBodyInst_s* body = move->body;
  const uint32_t enableGravity = pinata->enableGravity;
  ml::mlVec* position = &body->position.wanted;
  const ml::mlRot_s* bodyRotation = &body->_move.wantedDirection;
  avatar::avatarInst_s* avatar = body->actor;
  const float minY = body->_move.terminalVelocity;
  const uint8_t flatten = PinataFlag(body, kFlagSlowedDown);
  ml::mlVec place = *position;
  ml::mlVec speed = avatar->velocity;
  const float step = avatar->_timer.secs;
  ml::mlVec vector;
  vector.x = speed.x;
  vector.z = speed.z;
  if (speed.y < minY) {
    speed.y = minY;
    vector.y = speed.y;
    avatar::avatarVelocitySet(avatar, &vector);
  }
  if ((FirstHitValid(body) && enableGravity != 0) || flatten != 0) {
    const float lengthSquared = LengthSqXZ(speed);
    vector = {};
    const float yaw = bodyRotation->y;
    ml::mlVecMeAddYawDist(&vector, yaw, std::sqrt(lengthSquared));
    vector.y = speed.y;
    avatar::avatarVelocitySet(body->actor, &vector);
    speed.x = vector.x;
    speed.z = vector.z;
  }
  ml::mlMtx44 rotation;
  ml::mlMtx44 inverse;
  ml::mlMtxRotationPYR(&rotation, bodyRotation);
  d3dx::D3DXMatrixInverse(&inverse, nullptr, &rotation);
  const int32_t hasDelta = avatar::avatarAnimGetMoveDelta(avatar, &vector);
  if (hasDelta != 0) {
    place += TransformPoint(vector, rotation) * pinata->moveDataScale;
  }
  if (pinata->addXVelocityToPosition != 0 || pinata->addYVelocityToPosition != 0 || pinata->addZVelocityToPosition != 0) {
    // The velocity in the body's frame, kept in the axes it is enabled for, and back into the world.
    const ml::mlVec local = TransformPoint(speed, inverse) * step;
    const ml::mlVec enabled{pinata->addXVelocityToPosition != 0 ? local.x : 0.0f, pinata->addYVelocityToPosition != 0 ? local.y : 0.0f, pinata->addZVelocityToPosition != 0 ? local.z : 0.0f};
    place += TransformPoint(enabled, rotation);
  }
  float height = place.y + pinata->externalYVelocity * step;
  if (PinataFlag(body, kFlagClampHeight) != 0 && PinataFlag(body, kFlagIgnoreHeight) == 0 && height > kMaxHeight) {
    height = kMaxHeight;
  }
  *position = {place.x, height, place.z};
}
DETIP_NATIVE(sub_823A0CB0, entityMovePinata_meInstPostAnim);

// entityMovePinataInst_Serialise(stream, move): a pinata move instance (136 bytes on the guest): enableGravity,
// addXVelocityToPosition, addYVelocityToPosition, addZVelocityToPosition, externalYVelocity, moveDataScale.
int32_t entityMovePinataInst_Serialise(serialise::serialiseStream_s* stream, entityMovePinataInst_s* move) {
  using namespace serialise;
  actor::SetSize<entityMovePinataInst_s>(stream);
  RWBool(stream, &move->enableGravity, "enableGravity");
  RWBool(stream, &move->addXVelocityToPosition, "addXVelocityToPosition");
  RWBool(stream, &move->addYVelocityToPosition, "addYVelocityToPosition");
  RWBool(stream, &move->addZVelocityToPosition, "addZVelocityToPosition");
  RWFloat(stream, &move->externalYVelocity, "externalYVelocity");
  RWFloat(stream, &move->moveDataScale, "moveDataScale");
  return 1;
}
DETIP_NATIVE(sub_823A10D8, entityMovePinataInst_Serialise);

// The pinata move controller's instance serialiser by its class node type (10000 and the class id). Native only.
void entityMoveSerialiseInstall() {
  constexpr uint32_t kClassNodeTypeBase = 10000;
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(static_cast<uint16_t>(kClassNodeTypeBase + static_cast<uint32_t>(kDefIdEntityMovePinata)), serialise::SerialiseFuncOf<entityMovePinataInst_s, entityMovePinataInst_Serialise>);
}

// entityMovePinataGetModes(move): the pinata move controller's own fields from +0x70, as the actor body's state change
// reads them (game/actor/actor_body_pending.h). Native only: the original reads them inline.
entityMovePinataModes_s* entityMovePinataGetModes(actor::actorMoveInst_s* move) {
  static_assert(sizeof(entityMovePinataModes_s) == sizeof(entityMovePinataInst_s) - offsetof(entityMovePinataInst_s, enableGravity));
  return reinterpret_cast<entityMovePinataModes_s*>(&EntityMovePinataOf(move)->enableGravity);
}

}  // namespace detip::native::entity
