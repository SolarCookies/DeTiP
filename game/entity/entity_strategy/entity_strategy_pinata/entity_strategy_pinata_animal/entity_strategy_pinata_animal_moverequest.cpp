// entity_strategy_pinata_animal_moverequest, native: a request from another avatar for the animal to move somewhere
// (the strategy's _moveRequest): its end and its save.

#include <cstdint>

#include "core/native.h"
#include "game/actor/actor_support.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/ml/ml_serialise.h"
#include "game/obj/obj.h"
#include "game/serialise/serialise.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

// Message 644: the request failed; +4 the animal.
constexpr uint32_t kMsgMoveRequestFailed = 644;

struct entityStrategyMsgMoveRequestFailed_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> animal;
};

}  // namespace

// entityStrategyPinataAnimalMoveRequestCompleted(strategy, succeeded): a failed request is reported to its sender
// (message 644), then the request is cleared.
void entityStrategyPinataAnimalMoveRequestCompleted(entityStrategyPinataAnimalInst_s* strategy, int32_t succeeded) {
  avatar::avatarInst_s* actor = Actor(strategy);
  entityStrategyPinataAnimalMoveRequestInst_s& request = strategy->_moveRequest;
  if (succeeded == 0) {
    avatar::avatarInst_s* sender = request.sender;
    if (sender != nullptr) {
      entityStrategyMsgMoveRequestFailed_s msg;
      obj::objMsgInit(&msg.header, kMsgMoveRequestFailed);
      msg.animal = actor;
      actor::SendMsg(sender, &msg.header);
    }
  }
  request.isAccepted = 0;
  request.sender = nullptr;
  request.expireTimer = 0.0f;
  request.radius = 0.0f;
  request.wp = {};
}
DETIP_NATIVE(sub_824AE830, entityStrategyPinataAnimalMoveRequestCompleted);

// entityStrategyPinataAnimalMoveRequestInst_Serialise(stream, request): expireTimer, isAccepted, sender, wp, radius
// (28 bytes).
int32_t entityStrategyPinataAnimalMoveRequestInst_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalMoveRequestInst_s* request) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entityStrategyPinataAnimalMoveRequestInst_s));
  serialise::RWFloat(stream, &request->expireTimer, "expireTimer");
  serialise::RWBool(stream, &request->isAccepted, "isAccepted");
  serialise::RWPointer(stream, &request->sender, "sender");
  serialise::RWStructure(stream, &request->wp, "wp", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  serialise::RWFloat(stream, &request->radius, "radius");
  return 1;
}
DETIP_NATIVE(sub_824AE8B0, entityStrategyPinataAnimalMoveRequestInst_Serialise);

}  // namespace detip::native::entity
