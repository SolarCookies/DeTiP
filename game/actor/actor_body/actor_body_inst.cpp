// actor_body_inst, native: a body instance: its construction from its parameters, its destruction, its occupancy, the
// hit resolution of a body without hits, and its save.

#include <cstring>

#include "game/actor/actor_body/actor_body_support.h"
#include "game/asset/asset.h"
#include "game/ds/ds_serialise.h"
#include "core/native.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::actor {

namespace {

// The flag byte 3 bit set for a body not read from a stream.
constexpr uint8_t kFlagBitNewBody = 0x10;

// The species of the player's pinata, whose variant a body read from a stream sets.
constexpr int32_t kSpeciesPlayerPinata = 29;

constexpr float kAccelScale = 7.5f;            // 0x8210A9FC
constexpr float kAccelMax = 999999.875f;       // 0x8210AA00
constexpr float kGravity = -400.0f;            // 0x821614EC
constexpr float kTerminalVelocity = -1000.0f;  // 0x8210AA08
constexpr float kMaxSpeed = 100.0f;            // 0x8215C72C

// The structure type ids of the body's members.
constexpr uint32_t kNodeAnimEvent = 4001;
constexpr uint32_t kNodeFlag = 4002;
constexpr uint32_t kNodeFloor = 4004;
constexpr uint32_t kNodeHit = 4005;
constexpr uint32_t kNodeInput = 4006;
constexpr uint32_t kNodeLookAt = 4007;
constexpr uint32_t kNodeMove = 4008;
constexpr uint32_t kNodeRotation = 4012;
constexpr uint32_t kNodeState = 4014;
constexpr uint32_t kNodeSurface = 4015;
constexpr uint32_t kNodeTimer = 4016;

// The state table released: its state object deleted, its current entry and id cleared, its asset closed.
void ReleaseStateTable(actorBodyState_s* state) {
  actorStateInst_s* controller = state->controller;
  if (controller != nullptr) {
    obj::objFactoryDeleteInst(AsObj(controller));
    state->controller = nullptr;
  }
  state->current = nullptr;
  state->id = 0;
  const actorBodyStateTableEntry_s* data = state->table.entries;
  if (data != nullptr) {
    asset::assetManCloseUnitX(asset::meFindUnitByData(data));
    state->table.entries = nullptr;
    state->table.numEntries = 0;
    state->current = nullptr;
  }
}

}  // namespace

// _actorBodyInstConstruct(body, params, fromStream): a body from its parameters: its actor, size and masks, camera,
// flags (70 bits), move settings, positions, breath emitter, state table (when the parameters name one), and for a new
// body its first state, hit and water settings; its rotation blend, rotation and surface. A body read from a stream
// sets the player pinata's variant and the pinata's anim table. Always succeeds.
int32_t _actorBodyInstConstruct(actorBodyInst_s* body, const actorBodyParams_s* params, int32_t fromStream) {
  body->actor = params->actor;
  body->sizeVariation = params->sizeVariation;
  body->height = params->height;
  body->radius = params->radius;
  float width = params->width;
  if (width == 0.0f) {
    width = params->radius;
  }
  body->width = width;
  body->boundingVolumeMask = params->boundingVolumeMask;
  body->_camera.mode = 1;
  body->_camera.modeOverride = 0;
  body->targetVolumeMask = 2;
  body->_camera.lockToggle = 1;
  body->_flag.bitArray.numberOfBits = kBodyFlagBits;
  body->_flag.bitArray.numberOfBytes = kBodyFlagBytes;
  uint8_t* bits = body->_flag.bits;
  body->_flag.bitArray.base = bits;
  if (fromStream == 0) {
    bits[3] = static_cast<uint8_t>(bits[3] | kFlagBitNewBody);
  }
  body->_move.acceleration.stackSize = 0;
  body->_move.previousDeltaLastWasZero = 0;
  body->_move.acceleration.current.accelScale = kAccelScale;
  body->_move.acceleration.current.accelMax = kAccelMax;
  body->_move.gravity = kGravity;
  body->_move.terminalVelocity = kTerminalVelocity;
  body->_move.maxSpeedScalar = 1.0f;
  body->_move.maxSpeed = kMaxSpeed;
  body->_move.normalMaxSpeed = kMaxSpeed;
  avatar::avatarPosGet(body->actor, &body->_move.haveMovedFrom);
  body->_move.haveMoved = 0;
  body->_input.mainStickTranslationMode = 0;
  body->_input.subStickTranslationMode = 0;
  avatar::avatarPosGet(body->actor, &body->position.wanted);
  uint8_t* aid = body->_animEvent.breathEmitterAid;
  const uint8_t* paramsAid = params->breathEmitterAid;
  if (aid != paramsAid) {
    std::memcpy(aid, paramsAid, kBodyAidSize);
  }
  actorBodyState_s* state = &body->_state;
  if (IsAid(params->stateTableAid)) {
    ReleaseStateTable(state);
    void* data = asset::assetManOpen(params->stateTableAid);
    state->table.entries = static_cast<actorBodyStateTableEntry_s*>(data);
    if (data != nullptr) {
      state->table.numEntries = actorBodyStateTableCountEntries(state->table.entries);
    }
  }
  if (fromStream == 0) {
    const uint32_t id = actorBodyStateIdGetIdFromName(params->stateName);
    state->defaultStateId = id;
    state->initialStateId = id;
    body->_hit.mode = 0;
    body->_hit.deflection.mode = 1;
    body->_hit.deflection.defaultDeflectPriority = params->deflectPriority;
    body->_hit.water.enableWaterTests = params->waterTests;
    body->_hit.water.testDist = params->testDist;
    body->_hit.water.hitDist = params->hitDist;
    *avatar::avatarInstGetDeflectPriority(body->actor) = params->deflectPriority;
    *avatar::avatarInstGetDeflectRemoteAvatarSoIgnoreHits(body->actor) = 0;
  }
  avatar::avatarPosGet(body->actor, &body->_floor.lastFloorPosition);
  actorBodyRotationSetBlendDefaults(body);
  body->_rotation.blend.active = 1;
  ml::mlRot_s pyr;
  avatar::avatarRotGetPYR(body->actor, &pyr);
  body->_rotation.wantedRot = pyr;
  body->_surface.type = 0;
  body->_surface.override.type = 0;
  body->_surface.affectedByMask = params->surfaceAffectedBy;
  const char* tagName = params->surfaceTag;
  if (tagName[0] == 0) {
    body->_surface.tag = AsObj(body->actor.get())->tag;
  } else {
    body->_surface.tag = obj::objTagGetFromName(tagName);
  }
  if (fromStream != 0) {
    avatar::avatarInst_s* actor = body->actor;
    if (avatar::avatarInstGetTag(actor) == kSpeciesPlayerPinata) {
      const model::modelInst_s* model = avatar::avatarInstGetModel(actor);
      uint8_t variant = 0;
      if (model != nullptr) {
        variant = static_cast<uint8_t>((model::modelInstGetVariantByte(model) >> 4) & 3);
      }
      *player::playerGetPlayerPinataVariant() = variant;
    }
    pinataactor::pinataactorInstSetAnimTable(actor);
  }
  return 1;
}
DETIP_NATIVE(sub_821A22D0, _actorBodyInstConstruct);

// _actorBodyInstDestruct(body): the move controller deleted and the state table released.
void _actorBodyInstDestruct(actorBodyInst_s* body) {
  actorMoveInst_s* controller = body->_move.controller;
  if (controller != nullptr) {
    obj::objFactoryDeleteInst(AsObj(controller));
    body->_move.controller = nullptr;
  }
  ReleaseStateTable(&body->_state);
}
DETIP_NATIVE(sub_821A25D0, _actorBodyInstDestruct);

// _actorBodyInstGetOccupancyRadius(body, position): the actor's position, and the radius it occupies (its size by the
// body's radius), 0 when it occupies nothing (has no model).
float _actorBodyInstGetOccupancyRadius(actorBodyInst_s* body, ml::mlVec* position) {
  avatar::avatarPosGet(body->actor, position);
  avatar::avatarInst_s* avatar = body->actor;
  if (avatar::avatarInstGetDbModel(avatar) != nullptr) {
    return avatar::avatarInstGetScale(avatar)->z * body->radius;
  }
  return 0.0f;
}
DETIP_NATIVE(sub_821A2640, _actorBodyInstGetOccupancyRadius);

// _actorBodyInstResolveHitsNull(body): no hits: the hit flags cleared, the last move delta (from the actor's position
// to the wanted one) kept, with whether the one before was zero, and the actor put at the wanted position. Always 1.
uint32_t _actorBodyInstResolveHitsNull(actorBodyInst_s* body) {
  uint8_t* flags = BodyFlags(body);
  avatar::avatarInst_s* avatar = body->actor;
  ml::mlVec wanted = body->position.wanted;
  flags[5] = static_cast<uint8_t>(flags[5] & ~2);
  uint8_t* flags2 = BodyFlags(body);
  flags2[2] = static_cast<uint8_t>(flags2[2] & ~0x20);
  uint8_t* flags1 = BodyFlags(body);
  flags1[1] = static_cast<uint8_t>(flags1[1] & ~0x20);
  ml::mlVec position;
  avatar::avatarPosGet(avatar, &position);
  const ml::mlVec delta = wanted - position;
  const ml::mlVec& last = body->_move.deltaLast;
  const bool wasZero = last.x == 0.0f && last.y == 0.0f && last.z == 0.0f;
  body->_move.previousDeltaLastWasZero = wasZero ? 1 : 0;
  body->_move.deltaLast = delta;
  actorPosSet(avatar, &wanted);
  return 1;
}
DETIP_NATIVE(sub_821A26A0, _actorBodyInstResolveHitsNull);

// actorBodyInst_Serialise(stream, body): a body instance (1040 bytes on the guest): _anim, position, _animEvent,
// _flag, _floor, _hit, _input, _lookAt, _move, _rotation, _state, _surface, _timer, height, radius, width,
// sizeVariation, boundingVolumeMask, targetVolumeMask (the two masks do not keep their result as the stream's success).
int32_t actorBodyInst_Serialise(serialise::serialiseStream_s* stream, actorBodyInst_s* body) {
  using namespace serialise;
  SetSize<actorBodyInst_s>(stream);
  actorBodyAnim_s* anim = &body->_anim;
  SerialiseSubStructure(stream, anim, static_cast<uint32_t>(sizeof(actorBodyAnim_s)), "_anim", [&] {
    SetSize<actorBodyAnim_s>(stream);
    RWBool(stream, &anim->keepCycle, "keepCycle");
    RWPointer(stream, &anim->syncAvatar, "syncAvatar");
    RWPointer(stream, &anim->syncAvatar2, "syncAvatar2");
    RWBool(stream, &anim->animPostfixSet, "animPostfixSet");
    RWString(stream, anim->animPostfix, sizeof(anim->animPostfix), "animPostfix");
  });
  actorBodyPosition_s* position = &body->position;
  SerialiseSubStructure(stream, position, static_cast<uint32_t>(sizeof(actorBodyPosition_s)), "position", [&] {
    SetSize<actorBodyPosition_s>(stream);
    SerialiseMember(stream, &position->wanted, "wanted", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
    SerialiseMember(stream, &position->previous, "previous", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  });
  SerialiseMember(stream, &body->_animEvent, "_animEvent", kNodeAnimEvent, 1, actorBodyAnimEvent_Serialise);
  SerialiseMember(stream, &body->_flag, "_flag", kNodeFlag, 1, actorBodyFlag_Serialise);
  SerialiseMember(stream, &body->_floor, "_floor", kNodeFloor, 1, actorBodyFloor_Serialise);
  SerialiseMember(stream, &body->_hit, "_hit", kNodeHit, 1, actorBodyHit_Serialise);
  SerialiseMember(stream, &body->_input, "_input", kNodeInput, 1, actorBodyInput_Serialise);
  SerialiseMember(stream, &body->_lookAt, "_lookAt", kNodeLookAt, 1, actorBodyLookAt_Serialise);
  SerialiseMember(stream, &body->_move, "_move", kNodeMove, 1, actorBodyMove_Serialise);
  SerialiseMember(stream, &body->_rotation, "_rotation", kNodeRotation, 1, actorBodyRotation_Serialise);
  SerialiseMember(stream, &body->_state, "_state", kNodeState, 1, actorBodyState_Serialise);
  SerialiseMember(stream, &body->_surface, "_surface", kNodeSurface, 1, actorBodySurface_Serialise);
  SerialiseMember(stream, &body->_timer, "_timer", kNodeTimer, 1, actorBodyTimer_Serialise);
  RWFloat(stream, &body->height, "height");
  RWFloat(stream, &body->radius, "radius");
  RWFloat(stream, &body->width, "width");
  RWFloat(stream, &body->sizeVariation, "sizeVariation");
  RWIntLeaveSuccess(stream, &body->boundingVolumeMask, "boundingVolumeMask");
  RWIntLeaveSuccess(stream, &body->targetVolumeMask, "targetVolumeMask");
  return 1;
}
DETIP_NATIVE(sub_821A27A0, actorBodyInst_Serialise);

}  // namespace detip::native::actor
