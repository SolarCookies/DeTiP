// actor_body_move, native: the velocity a body wants, and the save of its move state.

#include "game/actor/actor_body/actor_body_support.h"
#include "ml/ml_vec_b3.h"
#include "core/native.h"

namespace detip::native::actor {

namespace {

// The actor's dirty flag of a new wanted velocity (objNetSyncInst_s.actualDirtyFlags).
constexpr uint32_t kDirtyWantedVelocity = 0x40000;

constexpr float kVelocityTolerance = 0.01f;  // 0x820E62A4

// The structure type ids of the move's parts.
constexpr uint32_t kNodeMoveDeltaUnit = 4011;
constexpr uint32_t kNodeAccelerationItem = 4009;

}  // namespace

// actorBodyMoveSetWantedVelocity(body, velocity): the body's wanted velocity; the actor marked changed when it is not
// nearly the one it had (within 0.01).
void actorBodyMoveSetWantedVelocity(actorBodyInst_s* body, const ml::mlVec* velocity) {
  ml::mlVec* wanted = &body->_move.wantedVelocity;
  if (!ml::mlVecIsNearlyEqual(velocity, wanted, kVelocityTolerance)) {
    obj::objInst_s* actor = AsObj(body->actor.get());
    actor->_netsync.actualDirtyFlags |= kDirtyWantedVelocity;
  }
  *wanted = *velocity;
}
DETIP_NATIVE(sub_821A3848, actorBodyMoveSetWantedVelocity);

// actorBodyMoveDeltaUnit_Serialise(stream, unit): one unit of a body's move delta (16 bytes): sample,
// characteristics.
int32_t actorBodyMoveDeltaUnit_Serialise(serialise::serialiseStream_s* stream, actorBodyMoveDeltaUnit_s* unit) {
  SetSize<actorBodyMoveDeltaUnit_s>(stream);
  SerialiseMember(stream, &unit->sample, "sample", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  serialise::RWInt(stream, &unit->characteristics, "characteristics");
  return 1;
}
DETIP_NATIVE(sub_821A38B8, actorBodyMoveDeltaUnit_Serialise);

// actorBodyMoveDelta_Serialise(stream, delta): a body's move delta (328 bytes): index, looped, unit.
int32_t actorBodyMoveDelta_Serialise(serialise::serialiseStream_s* stream, actorBodyMoveDelta_s* delta) {
  using namespace serialise;
  SetSize<actorBodyMoveDelta_s>(stream);
  RWInt(stream, &delta->index, "index");
  RWBool(stream, &delta->looped, "looped");
  stream->isSerialisingLoop = 1;
  for (uint32_t i = 0; i < kBodyMoveDeltaUnits; ++i) {
    SerialiseMember(stream, &delta->unit[i], "unit", kNodeMoveDeltaUnit, 1, actorBodyMoveDeltaUnit_Serialise);
  }
  stream->isSerialisingLoop = 0;
  return 1;
}
DETIP_NATIVE(sub_821A39D0, actorBodyMoveDelta_Serialise);

// actorBodyMoveAccelerationItem_Serialise(stream, item): one acceleration of a body's move (8 bytes): accelScale,
// accelMax.
int32_t actorBodyMoveAccelerationItem_Serialise(serialise::serialiseStream_s* stream, actorBodyMoveAccelerationItem_s* item) {
  SetSize<actorBodyMoveAccelerationItem_s>(stream);
  serialise::RWFloat(stream, &item->accelScale, "accelScale");
  serialise::RWFloat(stream, &item->accelMax, "accelMax");
  return 1;
}
DETIP_NATIVE(sub_821A3B40, actorBodyMoveAccelerationItem_Serialise);

// actorBodyMove_Serialise(stream, move): a body's move state (100 bytes on the guest): controller, wantedVelocity,
// gravity, terminalVelocity, normalMaxSpeed, maxSpeed, maxSpeedScalar, acceleration, wantedDirection, deltaLast,
// previousDeltaLastWasZero, haveMoved, haveMovedFrom.
int32_t actorBodyMove_Serialise(serialise::serialiseStream_s* stream, actorBodyMove_s* move) {
  using namespace serialise;
  SetSize<actorBodyMove_s>(stream);
  obj::objInst_s* controller = move->controller != nullptr ? AsObj(move->controller.get()) : nullptr;
  serialiseStreamRW_ObjectX(stream, &controller, "controller", nullptr);
  move->controller = reinterpret_cast<actorMoveInst_s*>(controller);
  SerialiseMember(stream, &move->wantedVelocity, "wantedVelocity", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  RWFloat(stream, &move->gravity, "gravity");
  RWFloat(stream, &move->terminalVelocity, "terminalVelocity");
  RWFloat(stream, &move->normalMaxSpeed, "normalMaxSpeed");
  RWFloat(stream, &move->maxSpeed, "maxSpeed");
  RWFloat(stream, &move->maxSpeedScalar, "maxSpeedScalar");
  actorBodyMoveAcceleration_s* acceleration = &move->acceleration;
  SerialiseSubStructure(stream, acceleration, static_cast<uint32_t>(sizeof(actorBodyMoveAcceleration_s)), "acceleration", [&] {
    SetSize<actorBodyMoveAcceleration_s>(stream);
    SerialiseMember(stream, &acceleration->stacked, "stacked", kNodeAccelerationItem, 1, actorBodyMoveAccelerationItem_Serialise);
    SerialiseMember(stream, &acceleration->current, "current", kNodeAccelerationItem, 1, actorBodyMoveAccelerationItem_Serialise);
    RWInt(stream, &acceleration->stackSize, "stackSize");
  });
  SerialiseMember(stream, &move->wantedDirection, "wantedDirection", ml::kTypeIdRot, 1, ml::mlRot_Serialise);
  SerialiseMember(stream, &move->deltaLast, "deltaLast", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  RWBool(stream, &move->previousDeltaLastWasZero, "previousDeltaLastWasZero");
  RWBool(stream, &move->haveMoved, "haveMoved");
  SerialiseMember(stream, &move->haveMovedFrom, "haveMovedFrom", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821A3C30, actorBodyMove_Serialise);

}  // namespace detip::native::actor
