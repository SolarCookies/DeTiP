// actor_netsync_create, native: the create message of an actor carries the body's state id; its execute sets it on the
// new body.

#include "core/native.h"
#include "game/actor/actor.h"
#include "game/actor/actor_netsync/actor_netsync_support.h"

namespace detip::native::actor {

// _actorNetSyncCreateGetCreateSize(): the bits of the create message.
uint32_t _actorNetSyncCreateGetCreateSize([[maybe_unused]] const obj::objInst_s* inst) {
  return actorNetSyncGetWorkspace()->createPack.sizeInBits;
}
DETIP_NATIVE(sub_821BD1B8, _actorNetSyncCreateGetCreateSize);

// _actorNetSyncCreatePackCreate(actor, buffer, bitOffset): the create message: the body's state id.
void _actorNetSyncCreatePackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* bitOffset) {
  PackBodyState(AsAvatar(inst), &actorNetSyncGetWorkspace()->createPack, buffer, bitOffset);
}
DETIP_NATIVE(sub_821BD1C8, _actorNetSyncCreatePackCreate);

// _actorNetSyncCreateUnpackCreate(actor, params, buffer, bitOffset): the create message's state id read into the params.
void _actorNetSyncCreateUnpackCreate([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* bitOffset) {
  UnpackBodyState(&actorNetSyncGetWorkspace()->createPack, &reinterpret_cast<actorNetSyncCreateParams_s*>(params)->stateId, buffer, bitOffset);
}
DETIP_NATIVE(sub_821BD248, _actorNetSyncCreateUnpackCreate);

// _actorNetSyncCreateExecute(actor, params): the state id the create message carried set on the actor's body.
void _actorNetSyncCreateExecute(avatar::avatarInst_s* actor, const actorNetSyncCreateParams_s* params) {
  ExecuteBodyState(actor, params->stateId);
}
DETIP_NATIVE(sub_821BD2B0, _actorNetSyncCreateExecute);

}  // namespace detip::native::actor
