// actor_netsync_update, native: the update message of an actor (its position and velocity, its body state, and its
// state's own update): its size, packing and unpacking, the size of its parameters and its execution on a remote actor.

#include <cstdint>

#include "core/native.h"
#include "game/actor/actor.h"
#include "game/actor/actor_body.h"
#include "game/actor/actor_netsync/actor_netsync_support.h"
#include "game/actor/actor_pending.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_performtrick_types.h"
#include "game/ml/ml_net/ml_net.h"
#include "game/net/net_pack.h"
#include "game/obj/obj.h"
#include "game/obj/obj_netsync/obj_netsync_support.h"
#include "ml/ml_net.h"

namespace detip::native::actor {

namespace {

constexpr uint32_t kStatePerformTrick = 147;  // its own position is sent while it plays the trick's cutscene
constexpr float kVecPrecision = 0.1f;         // 0x8215C720
constexpr ml::mlVec kOrigin = {0.0f, 0.0f, 0.0f};  // mlVecConstOrigin

// The state's net sync flag that keeps the actor still (no velocity is sent), from its parameters' +0xBC.
constexpr uint32_t kKeepsStill = 1;

// The state id an update sends: the body's, or 106 for the walk state.
uint32_t SentStateId(const actorBodyInst_s* body) {
  const uint32_t id = body->_state.id;
  return id == kStateWalk ? kDefaultStateId : id;
}

// The position an update sends: a state playing the trick's cutscene's own, else the actor's.
ml::mlVec SentPosition(avatar::avatarInst_s* actor, const actorBodyInst_s* body, const actorStateInst_s* state) {
  ml::mlVec position;
  if (body->_state.id == kStatePerformTrick) {
    position = reinterpret_cast<const entity::entityStatePinataPerformTrickInst_s*>(state)->posBeforeCutscene;
  } else {
    avatar::avatarPosGet(actor, &position);
  }
  return position;
}

// Whether the state may sync its own update (objNetSyncCanSync of its net sync's canUpdate). The original reads a
// missing state's word at guest address 0x44; natively a missing state may not sync.
bool StateCanSync(const actorStateInst_s* state) {
  if (state == nullptr) {
    return false;
  }
  return static_cast<int32_t>(obj::objNetSyncCanSync(state->__objectInstance._netsync.canUpdate)) >= 0;
}

// Whether the velocity is sent: the actor has a state that does not keep it still.
bool SendsVelocity(const actorStateInst_s* state) {
  return state != nullptr && (state->netSyncUnknown_78 & kKeepsStill) == 0;
}

}  // namespace

// _actorNetSyncUpdateGetUpdateSize(actor): the update's bits: the state id's and the update pack's, the position (a
// state playing the trick's cutscene's own), the velocity (unless the state keeps it), and the state's own update with
// its size when the actor has a state that may sync.
uint32_t _actorNetSyncUpdateGetUpdateSize(const obj::objInst_s* inst) {
  avatar::avatarInst_s* actor = AsAvatar(const_cast<obj::objInst_s*>(inst));
  const actorBodyInst_s* body = ActorOf(actor)->body;
  const uint32_t stateId = body->_state.id;
  actorStateInst_s* state = body->_state.controller;
  const app::appScene_s* scene = avatar::avatarInstGetScene(actor);
  net::netPackCommonWorkspace_s* packs = net::netPackCommonGetWorkspace();
  uint32_t bits = packs->stateId.firstEntry[0].sizeInBits + actorNetSyncGetWorkspace()->updatePack.sizeInBits;
  const ml::mlVec position = SentPosition(actor, body, state);
  bits += ml::mlNetVecCompressedBits(&position, &kOrigin, kVecPrecision, kVecPrecision, kVecPrecision, scene);
  if (SendsVelocity(state)) {
    bits += ml::mlNetVecCompressedBits(avatar::avatarInstGetVelocity(body->actor), &kOrigin, kVecPrecision, kVecPrecision, kVecPrecision, scene);
  }
  const uint32_t sentId = stateId == kStateWalk ? kDefaultStateId : stateId;
  if (sentId == 0) {
    return bits;
  }
  if (!StateCanSync(state)) {
    return bits;
  }
  uint32_t size = 0;
  obj::objNetSyncGetUpdateSize(obj::kSetUpdate, AsObj(state), state->__objectInstance.defId, &size);
  return packs->objWithSizeNoId.sizeInBits + size + bits;
}
DETIP_NATIVE(sub_821BD8D8, _actorNetSyncUpdateGetUpdateSize);

// _actorNetSyncUpdatePackUpdate(actor, buffer, bitOffset): the update message: whether the state's own update follows
// and whether the velocity is left out, the state id, the position (a state playing the trick's cutscene's own), the
// velocity, and the state's own update.
void _actorNetSyncUpdatePackUpdate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* bitOffset) {
  avatar::avatarInst_s* actor = AsAvatar(inst);
  const actorBodyInst_s* body = ActorOf(actor)->body;
  const app::appScene_s* scene = avatar::avatarInstGetScene(actor);
  actorStateInst_s* state = body->_state.controller;
  const net::netPackInst_s* updatePack = &actorNetSyncGetWorkspace()->updatePack;
  const net::netPackInst_s* stateIdPack = &net::netPackCommonGetWorkspace()->stateId;
  uint32_t canSync = 0;
  if (SentStateId(body) != 0 && StateCanSync(state)) {
    canSync = 1;
  }
  net::netPackInstCompressTo(updatePack, buffer, &canSync, 0u, *bitOffset);
  uint32_t value = state == nullptr ? 1u : (state->netSyncUnknown_78 & kKeepsStill);
  net::netPackInstCompressTo(updatePack, buffer, &value, 1u, *bitOffset);
  *bitOffset += updatePack->sizeInBits;
  value = SentStateId(body);
  net::netPackInstCompressTo(stateIdPack, buffer, &value, 0u, *bitOffset);
  *bitOffset += stateIdPack->firstEntry[0].sizeInBits;
  const ml::mlVec position = SentPosition(actor, body, state);
  *bitOffset += ml::mlNetVecCompressTo(&position, &kOrigin, kVecPrecision, kVecPrecision, kVecPrecision, buffer, *bitOffset, scene);
  if (SendsVelocity(state)) {
    *bitOffset += ml::mlNetVecCompressTo(avatar::avatarInstGetVelocity(body->actor), &kOrigin, kVecPrecision, kVecPrecision, kVecPrecision, buffer, *bitOffset, scene);
  }
  if (canSync != 0) {
    obj::objNetSyncPackUpdate(AsObj(state), buffer, bitOffset, 1);
  }
}
DETIP_NATIVE(sub_821BDA28, _actorNetSyncUpdatePackUpdate);

// _actorNetSyncUpdateUnpackUpdate(actor, params, buffer, bitOffset): the update message read into the parameters; the
// state's own update is read when the actor is in the state it names, its pad controls when its state takes them, and
// otherwise skipped by its size. (The original reads the still flag into a local it leaves uninitialised; it is cleared
// here.)
void _actorNetSyncUpdateUnpackUpdate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* generic, const uint8_t* buffer, uint32_t* bitOffset) {
  avatar::avatarInst_s* actor = AsAvatar(inst);
  actorNetSyncUpdateParams_s* params = reinterpret_cast<actorNetSyncUpdateParams_s*>(generic);
  const actorBodyInst_s* body = ActorOf(actor)->body;
  const app::appScene_s* scene = avatar::avatarInstGetScene(actor);
  actorStateInst_s* state = body->_state.controller;
  const net::netPackInst_s* updatePack = &actorNetSyncGetWorkspace()->updatePack;
  net::netPackCommonWorkspace_s* packs = net::netPackCommonGetWorkspace();
  const net::netPackInst_s* stateIdPack = &packs->stateId;
  const net::netPackInst_s* sizePack = &packs->objWithSizeNoId;
  uint32_t still = 0;
  uint32_t value = 0;
  net::netPackInstCompressFrom(updatePack, buffer, &params->hasState, 0u, *bitOffset);
  net::netPackInstCompressFrom(updatePack, buffer, &still, 1u, *bitOffset);
  *bitOffset += updatePack->sizeInBits;
  net::netPackInstCompressFrom(stateIdPack, buffer, &params->stateId, 0u, *bitOffset);
  *bitOffset += stateIdPack->firstEntry[0].sizeInBits;
  *bitOffset += ml::mlNetVecCompressFrom(&params->position, &kOrigin, buffer, *bitOffset, scene);
  if (still != 0) {
    params->velocity = {0.0f, 0.0f, 0.0f};
  } else {
    *bitOffset += ml::mlNetVecCompressFrom(&params->velocity, &kOrigin, buffer, *bitOffset, scene);
  }
  if (params->hasState == 0) {
    params->stateParams = nullptr;
    params->stateUpdate = 0;
    return;
  }
  const uint32_t sameState = state != nullptr && params->stateId == body->_state.id ? 1u : 0u;
  params->stateUpdate = sameState;
  uint32_t controls = 0;
  if (state != nullptr) {
    const uint32_t kind = state->netSyncCharacteristics;
    if ((kind & 0x1F) != 0) {
      controls = (kind & 0x20) == 0 || SentStateId(body) == params->stateId ? 1u : 0u;
    }
  }
  params->hasControls = controls;
  if (sameState != 0) {
    // The state's parameters follow the actor's own update parameters (their size from the actor class's update set).
    const obj::objFunc_s* actorFuncs = obj::objDefGetFuncPtr(static_cast<int32_t>(inst->defId));
    uint8_t* stateParamsBytes = reinterpret_cast<uint8_t*>(params) + actorFuncs->netsync[obj::kSetUpdate].netSyncGetGenericParamsSize(generic);
    obj::objNetSyncCreateParams_s* stateParams = reinterpret_cast<obj::objNetSyncCreateParams_s*>(stateParamsBytes);
    params->stateParams = reinterpret_cast<actorStateNetSyncUpdateParams_s*>(stateParamsBytes);
    const uint32_t offset = *bitOffset;
    if (stateParams != nullptr) {
      stateParams->gameId.id = 0;
      stateParams->gameId.unknown_03 = 0;
      stateParams->gameId.key = 0xFF;
      stateParams->gameId.save = 0;
    }
    net::netPackInstCompressFrom(sizePack, buffer, &value, 0u, offset);
    *bitOffset += sizePack->sizeInBits;
    obj::objNetSyncCallGenericUnpack(obj::kSetUpdate, AsObj(state), state->__objectInstance.defId, stateParams, buffer, bitOffset);
    const obj::objFunc_s* funcs = obj::objDefGetFuncPtr(static_cast<int32_t>(state->__objectInstance.defId));
    if (funcs != nullptr && funcs->netsync[obj::kSetUpdate].netSyncGetGenericParamsSize != nullptr) {
      funcs->netsync[obj::kSetUpdate].netSyncGetGenericParamsSize(stateParams);
    }
    return;
  }
  params->stateParams = nullptr;
  if (controls == 0) {
    net::netPackInstCompressFrom(sizePack, buffer, &value, 0u, *bitOffset);
    *bitOffset += value;
    return;
  }
  // The controls are read from just past the size, which is then skipped whole.
  const uint32_t offset = *bitOffset;
  const uint32_t kind = state->netSyncCharacteristics;
  net::netPackInstCompressFrom(sizePack, buffer, &value, 0u, offset);
  still = offset + sizePack->sizeInBits;
  meActorStateNetSyncPullOutTheControlsFromTheBuff(&params->controls, kind, buffer, &still);
  *bitOffset += value;
}
DETIP_NATIVE(sub_821BDC38, _actorNetSyncUpdateUnpackUpdate);

// _actorNetSyncUpdateGetUpdateParamsSize(): the update parameters' size (88 bytes on the guest).
uint32_t _actorNetSyncUpdateGetUpdateParamsSize() {
  return static_cast<uint32_t>(sizeof(actorNetSyncUpdateParams_s));
}
DETIP_NATIVE(sub_821BDA20, _actorNetSyncUpdateGetUpdateParamsSize);

// _actorNetSyncUpdateExecute(actor, params): the dead reckoning moved on to the update's position and velocity; the
// state's own update executed, or the pad controls fed to the virtual pad, or the virtual pad's manual values cleared.
void _actorNetSyncUpdateExecute(avatar::avatarInst_s* actor, const actorNetSyncUpdateParams_s* params) {
  actorInst_s* self = ActorOf(actor);
  actorStateInst_s* state = self->body->_state.controller;
  ml::mlVec position;
  avatar::avatarPosGet(actor, &position);
  net::netDeadReckoningUpdate(&self->_netsync.deadReckoning, &params->position, &position, &params->velocity);
  self->_netsync.updateFlags = 0;
  self->_netsync.updateValue = params->stateId;
  if (state != nullptr && params->hasState != 0) {
    if (params->stateUpdate != 0) {
      const obj::objFunc_s* funcs = AsObj(state)->func;
      funcs->netsync[obj::kSetUpdate].netSyncGenericExecute(AsObj(state), reinterpret_cast<obj::objNetSyncCreateParams_s*>(params->stateParams.get()));
      self->_netsync.syncState = 1;
      return;
    }
    if (params->hasControls != 0) {
      // The original passes a position on its frame as the third argument, which the function does not read.
      actorStateNetSyncExecuteUpdateControls(actor, &params->controls, self->body);
      self->_netsync.syncState = 1;
      return;
    }
  }
  actorNetSync_s* netsync = &self->_netsync;
  netsync->manual = 1;
  netsync->manualSticks[1] = 0.0f;
  netsync->manualSticks[0] = 0.0f;
  netsync->manualSticks[3] = 0.0f;
  netsync->manualSticks[2] = 0.0f;
  netsync->manualButtons = 0;
  netsync->manualTriggers[1] = 0.0f;
  netsync->syncState = 1;
  netsync->manualTriggers[0] = 0.0f;
}
DETIP_NATIVE(sub_821BDF88, _actorNetSyncUpdateExecute);

}  // namespace detip::native::actor
