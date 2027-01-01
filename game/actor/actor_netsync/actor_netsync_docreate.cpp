// actor_netsync_docreate, native: the dynamic object (version 1) create message of an actor carries the body's state
// id; its execute sets it on the new body. Also the avatar classes' version 1 create parameter size, a constant getter
// the linker placed here.

#include <cstdint>

#include "core/native.h"
#include "game/actor/actor.h"
#include "game/actor/actor_netsync/actor_netsync_support.h"

namespace detip::native::actor {

// _actorNetSyncDOV1CreateGetDOCreateSize(): the bits of the dynamic object create message.
uint32_t _actorNetSyncDOV1CreateGetDOCreateSize([[maybe_unused]] const obj::objInst_s* inst) {
  return actorNetSyncGetWorkspace()->dov1CreatePack.sizeInBits;
}
DETIP_NATIVE(sub_821BD2C8, _actorNetSyncDOV1CreateGetDOCreateSize);

// _actorNetSyncDOV1CreatePackDOCreate(actor, buffer, bitOffset): the dynamic object create message: the body's state id.
void _actorNetSyncDOV1CreatePackDOCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* bitOffset) {
  PackBodyState(AsAvatar(inst), &actorNetSyncGetWorkspace()->dov1CreatePack, buffer, bitOffset);
}
DETIP_NATIVE(sub_821BD2D8, _actorNetSyncDOV1CreatePackDOCreate);

// _actorNetSyncDOV1CreateUnpackDOCreate(actor, params, buffer, bitOffset): the dynamic object create message's state id read into the params.
void _actorNetSyncDOV1CreateUnpackDOCreate([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* bitOffset) {
  UnpackBodyState(&actorNetSyncGetWorkspace()->dov1CreatePack, &reinterpret_cast<actorNetSyncDOV1CreateParams_s*>(params)->stateId, buffer, bitOffset);
}
DETIP_NATIVE(sub_821BD358, _actorNetSyncDOV1CreateUnpackDOCreate);

// _actorNetSyncDOV1CreateExecute(actor, params): the state id the dynamic object create message carried set on the
// actor's body.
void _actorNetSyncDOV1CreateExecute(avatar::avatarInst_s* actor, const actorNetSyncDOV1CreateParams_s* params) {
  ExecuteBodyState(actor, params->stateId);
}
DETIP_NATIVE(sub_821BD3C0, _actorNetSyncDOV1CreateExecute);

// _avatarNetSyncCreateGetParamsSize(): the dynamic object create parameters are 56 bytes, the size of the actor's
// (shared by the avatar classes on the guest).
uint32_t _avatarNetSyncCreateGetParamsSize() {
  return static_cast<uint32_t>(sizeof(actorNetSyncDOV1CreateParams_s));
}
DETIP_NATIVE(sub_821EA7C8, _avatarNetSyncCreateGetParamsSize);

}  // namespace detip::native::actor
