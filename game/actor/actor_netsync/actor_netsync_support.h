#pragma once

// actor net sync, native: what the actor's net sync files share: the step every create message's execute has (the
// state id it carried set on the new body).
//
// The create parameters are in actor_types.h, the update message's in actor_body_types.h (the pinata actor's update
// parameters start with them). The packs are the actor's net sync workspace (0x83D26EE8 on the guest):
// actorNetSyncInitDataTables sets up the create, version 1 and 2 create and update packs, netMainInit the body state's.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/net/net_pack.h"
#include "game/net/net_types.h"
#include "game/obj/obj_types.h"
#include "game/actor/actor_body_types.h"
#include "game/actor/actor_support.h"
#include "game/actor/actor_types.h"

namespace detip::native::actor {

// The body state an update sends in place of the walk state.
inline constexpr uint32_t kStateWalk = 66;
inline constexpr uint32_t kDefaultStateId = 106;

// The actor's net sync packs: the create message's (the body's state id), the version 1 and 2 create messages' (the
// same), the update's (whether the state's own update follows, whether the velocity is left out) and the body state
// update's (the controls' characteristics).
struct actorNetSyncWorkspace_s {
  net::netPackInst_s createPack;
  net::netPackInst_s dov1CreatePack;
  net::netPackInst_s dov2CreatePack;
  net::netPackInst_s updatePack;
  net::netPackInst_s statePack;
};

actorNetSyncWorkspace_s* actorNetSyncGetWorkspace();

// The body state pack (netMainInit sets it up over the net module's entry).
net::netPackInst_s* actorStateNetSyncGetPack();

// actor_netsync.cpp, actor_netsync_create.cpp, actor_netsync_docreate.cpp, actor_netsync_dov2create.cpp,
// actor_netsync_update.cpp and actor_state/actor_state_netsync.cpp: the packers, unpackers and sizes.
void actorNetSyncInitDataTables();
uint32_t _actorNetSyncCreateGetCreateSize(const obj::objInst_s* inst);
void _actorNetSyncCreatePackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* bitOffset);
void _actorNetSyncCreateUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* bitOffset);
uint32_t _actorNetSyncDOV1CreateGetDOCreateSize(const obj::objInst_s* inst);
void _actorNetSyncDOV1CreatePackDOCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* bitOffset);
void _actorNetSyncDOV1CreateUnpackDOCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* bitOffset);
uint32_t _actorNetSyncDOV2CreateGetDOCreateSize(const obj::objInst_s* inst);
void _actorNetSyncDOV2CreatePackDOCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* bitOffset);
void _actorNetSyncDOV2CreateUnpackDOCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* bitOffset);
uint32_t _actorNetSyncUpdateGetUpdateSize(const obj::objInst_s* inst);
void _actorNetSyncUpdatePackUpdate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* bitOffset);
void _actorNetSyncUpdateUnpackUpdate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* bitOffset);
void actorStateNetSyncPackUpdate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* bitOffset);
void actorStateNetSyncUnpackUpdate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* bitOffset);
uint32_t actorStateNetSyncGetUpdateSize(const obj::objInst_s* inst);
void meActorStateNetSyncPullOutTheControlsFromTheBuff(actorStateNetSyncUpdateControlsParams_s* controls, uint32_t characteristics, const uint8_t* buffer, uint32_t* bitOffset);

// The body's state id (106 without a body or a state) packed at *bitOffset, which moves past the pack.
inline void PackBodyState(avatar::avatarInst_s* actor, const net::netPackInst_s* pack, uint8_t* buffer, uint32_t* bitOffset) {
  const actorBodyInst_s* body = ActorOf(actor)->body;
  uint32_t value = 0;
  uint32_t state = 0;
  if (body != nullptr) {
    state = body->_state.id;
    value = state;
  }
  if (body == nullptr || state == 0) {
    value = kDefaultStateId;
  }
  net::netPackInstCompressTo(pack, buffer, &value, 0u, *bitOffset);
  *bitOffset += pack->sizeInBits;
}

// The state id unpacked from buffer into the parameters' field at *bitOffset, which moves past the pack.
inline void UnpackBodyState(const net::netPackInst_s* pack, uint32_t* field, const uint8_t* buffer, uint32_t* bitOffset) {
  net::netPackInstCompressFrom(pack, buffer, field, 0u, *bitOffset);
  *bitOffset += pack->sizeInBits;
}

// The state id a create message carried set as the actor's body's initial state (nothing without an actor).
inline void ExecuteBodyState(avatar::avatarInst_s* actor, uint32_t stateId) {
  if (actor == nullptr) {
    return;
  }
  ActorOf(actor)->body->_state.initialStateId = stateId;
}

}  // namespace detip::native::actor
