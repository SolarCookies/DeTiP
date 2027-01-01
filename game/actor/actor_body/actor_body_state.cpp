// actor_body_state, native: a body's state: the state taken from the body's state table (its anim, its move
// controller, its state object), the move controller made from parameters, and the save of the state and its table.
//
// The state table is the statetable loader's record (actorBodyStateTableEntry_s, actor_body_types.h): its entries,
// filled by name from the installed table, ended by an entry of no stateId.

#include <cstring>

#include "game/actor/actor_body/actor_body_support.h"
#include "game/asset/asset.h"
#include "game/audio/audio.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "core/native.h"

namespace detip::native::actor {

namespace {

// The actor's dirty flag of a new state (objNetSyncInst_s.actualDirtyFlags).
constexpr uint32_t kDirtyState = 0x200;

// The move parameters the pinata move controller handles itself, with gravity on (0x8210CCE0) and off (0x8210CD10).
constexpr char kMoveParamsGravityOn[] = "aid_objparams_pinata_actormove_animal_gravityon";
constexpr char kMoveParamsGravityOff[] = "aid_objparams_pinata_actormove_animal_gravityoff";

// The structure type ids of a state table entry's members.
constexpr uint32_t kNodeBodyFlagIdDb = 9001;
constexpr uint32_t kNodeAssetIdText = 1001;

// An object made from a copy of the parameters an aid_ asset id names, given the body at its parameters' bodyField;
// the copy freed. Returns the object.
template <typename Params>
obj::objInst_s* NewFromAid(const char* aid, actorBodyInst_s* body) {
  uint8_t local[kBodyAidSize];
  asset::statsCommonGetStatsAidFromTag(aid, local);
  obj::objParams_s* params = obj::objParamsAssetOpenDuplicate(local);
  reinterpret_cast<Params*>(params)->body = body;
  obj::objInst_s* inst = obj::objFactoryNewInstX(params);
  gl::glMemFree(params);
  return inst;
}

}  // namespace

// actorBodyStateSetState(body, id): the state of id from the body's table (0 without a table or the entry).
uint32_t actorBodyStateSetState(actorBodyInst_s* body, uint32_t id) {
  if (body->_state.table.entries == nullptr) {
    return 0;
  }
  actorBodyStateTableEntry_s* entry = actorBodyStateTableFindEntry(&body->_state.table, id);
  if (entry == nullptr) {
    return 0;
  }
  return meSetStateFromPtr(body, entry, id);
}
DETIP_NATIVE(sub_821A5198, actorBodyStateSetState);

// meSetStateFromPtr(body, entry, id): the old state object deleted; the entry's anim played, its move controller made,
// its state object made from its parameters (when they name an aid_ asset); the actor marked changed. Always 1.
uint32_t meSetStateFromPtr(actorBodyInst_s* body, actorBodyStateTableEntry_s* entry, uint32_t id) {
  actorBodyState_s* state = &body->_state;
  actorStateInst_s* controller = state->controller;
  if (controller != nullptr) {
    obj::objFactoryDeleteInst(AsObj(controller));
    state->controller = nullptr;
  }
  state->current = nullptr;
  state->id = 0;
  if (entry->animLabel[0] != 0) {
    actorBodyAnimSetAnim(body, entry->animLabel);
  }
  state->current = entry;
  state->id = id;
  meCreateMoveControllerObject(body, entry->moveParamsName);
  if (IsAid(entry->stateParamsName)) {
    body->_state.controller = reinterpret_cast<actorStateInst_s*>(NewFromAid<actorStateParams_s>(entry->stateParamsName, body));
  }
  obj::objInst_s* actor = AsObj(body->actor.get());
  actor->_netsync.actualDirtyFlags |= kDirtyState;
  return 1;
}
DETIP_NATIVE(sub_821A5208, meSetStateFromPtr);

// meCreateMoveControllerObject(body, aid): the move controller for the parameters: a pinata move controller resets
// itself in place for the two parameter sets it handles (gravity on or off, mode 1 or 0) and keeps any other; any other
// controller is deleted (the field keeps its old value unless a new one is made, as in the original) and, for an aid_
// asset, a new one made.
void meCreateMoveControllerObject(actorBodyInst_s* body, const char* aid) {
  // The two names copied with their terminator into cleared 128 byte asset ids, as the original builds them.
  char defaultName[kAidTextSize] = {};
  std::memcpy(defaultName, kMoveParamsGravityOn, sizeof(kMoveParamsGravityOn));
  char defaultName2[kAidTextSize] = {};
  std::memcpy(defaultName2, kMoveParamsGravityOff, sizeof(kMoveParamsGravityOff));
  actorMoveInst_s* controller = body->_move.controller;
  if (controller != nullptr) {
    if (static_cast<int32_t>(AsObj(controller)->defId) == kDefIdEntityMovePinata) {
      uint32_t mode;
      if (asset::assetIdIsEqual(aid, defaultName) != 0) {
        mode = 1;
      } else if (asset::assetIdIsEqual(aid, defaultName2) != 0) {
        mode = 0;
      } else {
        return;
      }
      entity::entityMovePinataModes_s* modes = entity::entityMovePinataGetModes(controller);
      modes->unknown_74 = 0;
      modes->unknown_78 = 0;
      modes->unknown_7C = 0;
      modes->mode = mode;
      modes->unknown_80 = 0.0f;
      modes->unknown_84 = 1.0f;
      return;
    }
    obj::objFactoryDeleteInst(AsObj(controller));
  }
  if (!IsAid(aid)) {
    return;
  }
  body->_move.controller = reinterpret_cast<actorMoveInst_s*>(NewFromAid<actorMoveParams_s>(aid, body));
}
DETIP_NATIVE(sub_821A52D8, meCreateMoveControllerObject);

// actorBodyState_Serialise(stream, state): a body's state (32 bytes on the guest): its id (a read finds its table entry
// again), its initial and default ids, and whether it keeps its attack info. Only the last keeps its result as the
// stream's success.
int32_t actorBodyState_Serialise(serialise::serialiseStream_s* stream, actorBodyState_s* state) {
  using namespace serialise;
  SetSize<actorBodyState_s>(stream);
  RWIntLeaveSuccess(stream, &state->id, "id");
  if (stream->streamType == kStreamRead) {
    state->current = actorBodyStateTableFindEntry(&state->table, state->id);
  }
  RWIntLeaveSuccess(stream, &state->initialStateId, "initialStateId");
  RWIntLeaveSuccess(stream, &state->defaultStateId, "defaultStateId");
  RWBool(stream, &state->retainAttackInfo, "retainAttackInfo");
  return 1;
}
DETIP_NATIVE(sub_821A5440, actorBodyState_Serialise);

// actorBodyStateTable_Serialise(stream, table): a body's state table (8 bytes on the guest): numEntries, and its
// entries as an asset pointer.
int32_t actorBodyStateTable_Serialise(serialise::serialiseStream_s* stream, actorBodyStateTable_s* table) {
  using namespace serialise;
  SetSize<actorBodyStateTable_s>(stream);
  RWInt(stream, &table->numEntries, "numEntries");
  RWAssetPointer(stream, &table->entries, "entries");
  return 1;
}
DETIP_NATIVE(sub_821A55B8, actorBodyStateTable_Serialise);

// actorBodyStateTableEntry_Serialise(stream, entry): one entry of a state table (384 bytes): stateId, stateParamsName,
// moveParamsName, animLabel.
int32_t actorBodyStateTableEntry_Serialise(serialise::serialiseStream_s* stream, actorBodyStateTableEntry_s* entry) {
  SetSize<actorBodyStateTableEntry_s>(stream);
  SerialiseMember(stream, &entry->stateId, "stateId", kNodeBodyFlagIdDb, 1, [&] { actorBodyFlagIdDb_Serialise(stream, entry->stateId); });
  SerialiseMember(stream, &entry->stateParamsName, "stateParamsName", kNodeAssetIdText, 1, [&] { audio::assetIdText_Serialise(stream, entry->stateParamsName); });
  SerialiseMember(stream, &entry->moveParamsName, "moveParamsName", kNodeAssetIdText, 1, [&] { audio::assetIdText_Serialise(stream, entry->moveParamsName); });
  serialise::RWString(stream, entry->animLabel, kStateIdNameSize, "animLabel");
  return 1;
}
DETIP_NATIVE(sub_821A5678, actorBodyStateTableEntry_Serialise);

}  // namespace detip::native::actor
