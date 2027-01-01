// actor_netsync_dov2create, native: the dynamic object (version 2) create message of an actor carries the body's state
// id; its execute sets it on the new body.

#include "core/native.h"
#include "game/actor/actor.h"
#include "game/actor/actor_netsync/actor_netsync_support.h"

namespace detip::native::actor {

// _actorNetSyncDOV2CreateGetDOCreateSize(): the bits of the version 2 dynamic object create message.
uint32_t _actorNetSyncDOV2CreateGetDOCreateSize([[maybe_unused]] const obj::objInst_s* inst) {
  return actorNetSyncGetWorkspace()->dov2CreatePack.sizeInBits;
}
DETIP_NATIVE(sub_821BD3D8, _actorNetSyncDOV2CreateGetDOCreateSize);

// _actorNetSyncDOV2CreatePackDOCreate(actor, buffer, bitOffset): the version 2 dynamic object create message: the body's state id.
void _actorNetSyncDOV2CreatePackDOCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* bitOffset) {
  PackBodyState(AsAvatar(inst), &actorNetSyncGetWorkspace()->dov2CreatePack, buffer, bitOffset);
}
DETIP_NATIVE(sub_821BD3E8, _actorNetSyncDOV2CreatePackDOCreate);

// _actorNetSyncDOV2CreateUnpackDOCreate(actor, params, buffer, bitOffset): the version 2 dynamic object create message's state id read into the params.
void _actorNetSyncDOV2CreateUnpackDOCreate([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* bitOffset) {
  UnpackBodyState(&actorNetSyncGetWorkspace()->dov2CreatePack, &reinterpret_cast<actorNetSyncDOV2CreateParams_s*>(params)->stateId, buffer, bitOffset);
}
DETIP_NATIVE(sub_821BD468, _actorNetSyncDOV2CreateUnpackDOCreate);

// _actorNetSyncDOV2CreateExecute(actor, params): the state id the version 2 dynamic object create message carried set
// on the actor's body.
void _actorNetSyncDOV2CreateExecute(avatar::avatarInst_s* actor, const actorNetSyncDOV2CreateParams_s* params) {
  ExecuteBodyState(actor, params->stateId);
}
DETIP_NATIVE(sub_821BD4D0, _actorNetSyncDOV2CreateExecute);

}  // namespace detip::native::actor
