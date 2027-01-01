// avatar_emitter, native: the effects an avatar carries: units inserted at a locator, joint or volume, created as scene
// effects on the next tick, kept on the avatar and stopped when released.

#include <cmath>
#include <cstddef>
#include <cstring>

#include "core/native.h"
#include "game/audio/audio.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_emitter_support.h"
#include "game/avatar/avatar_pending.h"
#include "game/ds/ds_serialise.h"
#include "game/fx/fx.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_serialise.h"
#include "game/serialise/serialise.h"
#include "ml/ml_scalar.h"

namespace detip::native::avatar {

using emitter::CreateIfOneShot;
using emitter::FxEmitter;
using emitter::kStopped;
using emitter::StopFx;
using emitter::Unlink;

namespace {

// The scale a size scaled unit maps its avatar's size to: 5..35 onto 0.25..3.
constexpr float kSizeLow = 5.0f;    // 0x820E6E90
constexpr float kSizeHigh = 35.0f;  // 0x82161834
constexpr float kScaleLow = 0.25f;  // 0x8212F904
constexpr float kScaleHigh = 3.0f;  // 0x8212B3DC

// meGetEmitterPositionAndRotation's flag: the unit takes the rotation of where it plays.
constexpr uint32_t kFlagRotation = 0x4;

// avatarEmitterUnit_Serialise's names and the structure type ids it passes.
constexpr const char* kNameListNode = "listNode";        // 0x82115848
constexpr const char* kNameJointRef = "jointRef";        // 0x82115860
constexpr const char* kNameLocator = "locator";          // 0x8211586C
constexpr const char* kNameVolMask = "volMask";          // 0x82115874
constexpr const char* kNameUniqueId = "uniqueId";        // 0x8211587C
constexpr const char* kNameType = "type";                // 0x8210CDC4
constexpr const char* kNameFlags = "flags";              // 0x82114024
constexpr const char* kNameAid = "aid";                  // 0x82115888
constexpr const char* kNameRuntime = "runtime";          // 0x8210E9A8
constexpr const char* kNamePositionSet = "positionSet";  // 0x8211588C
constexpr const char* kNameRotationSet = "rotationSet";  // 0x82115898
constexpr const char* kNamePad = "PAD";                  // 0x8210DCE4
constexpr const char* kNamePosition = "position";        // 0x8210B60C
constexpr const char* kNameRotation = "rotation";        // 0x821158A4
constexpr const char* kNameScalar = "scalar";            // 0x8210E6E0
constexpr uint32_t kTypeIdListNode = 1003;               // dsLinkedListNode_s
constexpr uint32_t kTypeIdAssetId = 1002;                // assetId_s
constexpr uint32_t kTypeIdSubStructure = 19;             // the unnamed runtime block

// The runtime block of a unit (hasWp to scale), 32 bytes, as the stream clears it on a failed read.
constexpr uint32_t kRuntimeSize = static_cast<uint32_t>(offsetof(avatarEmitterUnit_s, scale) + sizeof(float) - offsetof(avatarEmitterUnit_s, hasWp));
static_assert(kRuntimeSize == 32);

// The op code runtime effects are started with (the guest's static at 0x83EA04C0) and what a volume unit gives it as
// user data (0x82C3AEE8).
dbOpCodeRunTime_s gFxRunTime;
avatarEmitterVolumeData_s gVolumeData;

// Whether an aid is set (its 8 bytes are not all 0).
bool AidSet(const uint8_t* aid) {
  uint64_t value;
  std::memcpy(&value, aid, sizeof(value));
  return value != 0;
}

// The unit appended after the last node of the list that starts at sentinel.
void Append(ds::dsLinkedListNode_s* sentinel, avatarEmitterUnit_s* unit) {
  ds::dsLinkedListNode_s* last = sentinel;
  while (last->nextPtr != nullptr) {
    last = last->nextPtr;
  }
  last->nextPtr = &unit->listNode;
  unit->listNode.prevPtr = last;
  unit->listNode.nextPtr = nullptr;
}

avatarEmitterUnit_s* UnitOf(ds::dsLinkedListNode_s* node) {
  return reinterpret_cast<avatarEmitterUnit_s*>(node);
}

// An assetId_s saved as a registered structure (the guest's serialiseStructure with assetId_Serialise): a failed begin
// or end clears it on a read and fails the stream.
void SerialiseAid(serialiseStream_s* stream, uint8_t* aid, const char* name) {
  if (serialise::serialiseStreamRW_BeginStructureX(stream, aid, name, kTypeIdAssetId, 1) != 0) {
    audio::assetId_Serialise(stream, aid);
    if (serialise::serialiseStreamRW_EndStructureX2(stream) != 0) {
      return;
    }
  }
  serialise::serialiseStreamRW_Failed(stream, aid, kAidSize);
}

}  // namespace

// avatarGetFxRunTime(): the op code runtime effects are started with (native only: the guest's static at 0x83EA04C0,
// which the particle code also fills).
dbOpCodeRunTime_s* avatarGetFxRunTime() {
  return &gFxRunTime;
}

// avatarEmitterTick(inst): the units inserted since the last tick created (those that fail are freed) and moved to the
// active list; every active unit's effect then stopped and the unit freed when the effect ran out, or else moved to
// where the unit follows.
void avatarEmitterTick(avatarInst_s* inst) {
  ds::dsLinkedListNode_s* sentinel = &inst->_emitter.activeList;
  app::appScene_s* scene = inst->scene;
  ds::dsLinkedListNode_s* node = inst->_emitter.insertList.nextPtr;
  while (node != nullptr) {
    avatarEmitterUnit_s* unit = UnitOf(node);
    Unlink(unit);
    if (meActuallyCreateEmitter(inst, unit) == 0) {
      gl::glMemFree(unit);
    } else {
      Append(sentinel, unit);
    }
    node = inst->_emitter.insertList.nextPtr;
  }
  node = inst->_emitter.activeList.nextPtr;
  if (node == nullptr) {
    return;
  }
  do {
    avatarEmitterUnit_s* unit = UnitOf(node);
    ds::dsLinkedListNode_s* next = unit->listNode.nextPtr;
    fx::fxNextGenEmitter_s* fx = FxEmitter(scene, static_cast<uint32_t>(unit->emitterRef));
    bool finished = false;
    if (fx->held == 0) {
      const int32_t killed = fx->killed;
      const int32_t max = fx->maxParticles;
      if (killed == max) {
        finished = true;
      } else if (fx->spawnPeriod == kStopped) {
        const int32_t live = static_cast<int16_t>(fx->liveCount);
        finished = live - killed == 0;
      }
    }
    if (finished) {
      StopFx(fx, kStopped);
      Unlink(unit);
      gl::glMemFree(unit);
    } else {
      mlVec pos;
      mlRot_s pyr;
      meGetEmitterPositionAndRotation(inst, unit, &pos, &pyr);
      if ((unit->flags & kEmitterFlagFollowPosition) != 0) {
        fx->basePos = pos;
      }
      if ((unit->flags & kEmitterFlagFollowRotation) != 0) {
        fx->rot = pyr;
      }
    }
    node = next;
  } while (node != nullptr);
}
DETIP_NATIVE(sub_821E1520, avatarEmitterTick);

// avatarEmitterInsertFromAidLocator(inst, aid, locator, flags, runTime, scale): an effect of aid at the avatar's
// locator. Returns the unit's id, or 0 when there is no aid or unit or it was a one shot created at once.
uint32_t avatarEmitterInsertFromAidLocator(avatarInst_s* inst, const uint8_t* aid, int32_t locator, uint32_t flags, const dbOpCodeRunTime_s* runTime, float scale) {
  if (!AidSet(aid)) {
    return 0;
  }
  avatarEmitterUnit_s* unit = meInsertUnitLocator(inst, &inst->_emitter, aid, locator, flags, runTime, scale);
  if (unit == nullptr) {
    return 0;
  }
  return CreateIfOneShot(inst, unit);
}
DETIP_NATIVE(sub_821E1728, avatarEmitterInsertFromAidLocator);

// avatarEmitterInsertFromAidVolumes(inst, aid, volume, flags, runTime): an effect of aid in one of the avatar's
// volumes, scaled by the run time's scale. Returns as avatarEmitterInsertFromAidLocator.
uint32_t avatarEmitterInsertFromAidVolumes(avatarInst_s* inst, const uint8_t* aid, uint32_t volume, uint32_t flags, const dbOpCodeRunTime_s* runTime) {
  if (!AidSet(aid)) {
    return 0;
  }
  avatarEmitterUnit_s* unit = avatarEmitter_meInsertUnitJoint(inst, &inst->_emitter, aid, kEmitterUnitVolume, flags, 1.0f);
  if (unit == nullptr) {
    return 0;
  }
  emitter::TakeRunTimeScale(unit, runTime);
  unit->volMask = volume;
  return CreateIfOneShot(inst, unit);
}
DETIP_NATIVE(sub_821E1930, avatarEmitterInsertFromAidVolumes);

// avatarEmitterReleaseFromRef(inst, id): the unit with id freed: a waiting one simply, an active one with its effect
// stopped first. 1 when found.
int32_t avatarEmitterReleaseFromRef(avatarInst_s* inst, uint32_t id) {
  const uint32_t wanted = id & 0xFFFFu;
  for (ds::dsLinkedListNode_s* node = inst->_emitter.insertList.nextPtr; node != nullptr; node = node->nextPtr) {
    avatarEmitterUnit_s* unit = UnitOf(node);
    if (unit->uniqueId == wanted) {
      Unlink(unit);
      gl::glMemFree(unit);
      return 1;
    }
  }
  for (ds::dsLinkedListNode_s* node = inst->_emitter.activeList.nextPtr; node != nullptr; node = node->nextPtr) {
    avatarEmitterUnit_s* unit = UnitOf(node);
    if (unit->uniqueId == wanted) {
      const int32_t handle = unit->emitterRef;
      if (handle != -1) {
        StopFx(FxEmitter(inst->scene, static_cast<uint32_t>(handle)), kStopped);
      }
      Unlink(unit);
      gl::glMemFree(unit);
      return 1;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_821E1A48, avatarEmitterReleaseFromRef);

// avatarEmitterReleaseAll(inst): every unit freed, the active ones' effects stopped.
void avatarEmitterReleaseAll(avatarInst_s* inst) {
  for (ds::dsLinkedListNode_s* node = inst->_emitter.insertList.nextPtr; node != nullptr; node = inst->_emitter.insertList.nextPtr) {
    avatarEmitterUnit_s* unit = UnitOf(node);
    Unlink(unit);
    gl::glMemFree(unit);
  }
  ds::dsLinkedListNode_s* node = inst->_emitter.activeList.nextPtr;
  while (node != nullptr) {
    avatarEmitterUnit_s* unit = UnitOf(node);
    const int32_t handle = unit->emitterRef;
    if (handle != -1) {
      StopFx(FxEmitter(inst->scene, static_cast<uint32_t>(handle)), kStopped);
    }
    Unlink(unit);
    gl::glMemFree(unit);
    node = inst->_emitter.activeList.nextPtr;
  }
}
DETIP_NATIVE(sub_821E1BB0, avatarEmitterReleaseAll);

// avatarEmitter_meInsertUnitJoint(inst, emitter, aid, type, flags, scale): a new unit of aid appended to the insert
// list with the next unique id; its scale is scale times 1, or times the avatar's size mapped onto 0.25..3 for a size
// scaled unit. Null while the avatar waits to be deleted. The unit is not cleared (glMemAlloc), as on the guest.
avatarEmitterUnit_s* avatarEmitter_meInsertUnitJoint(avatarInst_s* inst, avatarEmitter_s* emitter, const uint8_t* aid, uint32_t type, uint32_t flags, float scale) {
  if (inst->deleteListNode.prevPtr != nullptr) {
    return nullptr;
  }
  avatarEmitterUnit_s* unit = static_cast<avatarEmitterUnit_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(avatarEmitterUnit_s))));
  if (unit->aid != aid) {
    std::memcpy(unit->aid, aid, kAidSize);
  }
  unit->flags = flags;
  unit->type = type;
  unit->locator = nullptr;
  unit->jointRef = -1;
  unit->emitterRef = -1;
  unit->volMask = 0;
  unit->listNode.prevPtr = nullptr;
  unit->listNode.nextPtr = nullptr;
  Append(&emitter->insertList, unit);
  emitter->uniqueId = static_cast<uint16_t>(emitter->uniqueId + 1);
  unit->uniqueId = emitter->uniqueId;
  unit->hasWp = 0;
  unit->hasPyr = 0;
  if ((flags & kEmitterFlagScaleBySize) != 0) {
    const float model = inst->_model.scale.z;
    const float scaled = model * inst->_extent.animatedCylinder.radius;
    const float own = inst->scale.z;
    const float size = std::fabs(scaled * own);
    unit->scale = ml::mlMap(size, kSizeLow, kSizeHigh, kScaleLow, kScaleHigh);
  } else {
    unit->scale = 1.0f;
  }
  unit->scale *= scale;
  return unit;
}
DETIP_NATIVE(sub_821E1CC8, avatarEmitter_meInsertUnitJoint);

// meInsertUnitLocator(inst, emitter, aid, locator, flags, runTime, scale): a locator unit (type 0) given the run time's
// position, rotation and scale where it has them, and the locator's reference.
avatarEmitterUnit_s* meInsertUnitLocator(avatarInst_s* inst, avatarEmitter_s* emitter, const uint8_t* aid, int32_t locator, uint32_t flags, const dbOpCodeRunTime_s* runTime, float scale) {
  avatarEmitterUnit_s* unit = avatarEmitter_meInsertUnitJoint(inst, emitter, aid, kEmitterUnitJoint, flags, scale);
  if (unit == nullptr) {
    return nullptr;
  }
  if (runTime != nullptr) {
    // The original tests each flag again to pick its source (the run time's, else the origin or a zero rotation).
    if ((runTime->flags & kRunTimeHasWp) != 0) {
      unit->hasWp = 1;
      unit->wp = runTime->wp;
    }
    if ((runTime->flags & kRunTimeHasPYR) != 0) {
      unit->hasPyr = 1;
      unit->pyr = runTime->pyr;
    }
    if ((runTime->flags & kRunTimeHasScale) != 0) {
      unit->scale = runTime->scale;
    }
  }
  unit->jointRef = static_cast<int16_t>(locator);
  return unit;
}
DETIP_NATIVE(sub_821E1E58, meInsertUnitLocator);

// meGetEmitterPositionAndRotation(avatar, unit, pos, pyr): where an emitter unit plays: at its locator (type 1), its
// joint (type 0, when it has one the anim knows), else at the avatar; its rotation the same way when the unit wants
// one (flag 4), else zero.
void meGetEmitterPositionAndRotation(avatarInst_s* avatar, const avatarEmitterUnit_s* unit, mlVec* pos, mlRot_s* pyr) {
  const uint32_t type = unit->type;
  if (type == kEmitterUnitLocator) {
    avatarModelLocatorGetPosition(avatar, unit->locator, pos);
    if ((unit->flags & kFlagRotation) != 0) {
      avatarModelLocatorGetRotation(avatar, unit->locator, pyr);
      return;
    }
  } else if (type < kEmitterUnitLocator && unit->jointRef != -1 && avatarAnimJointGetPositionFromRef(avatar, static_cast<uint32_t>(static_cast<int32_t>(unit->jointRef)), pos, 0) != 0) {
    if ((unit->flags & kFlagRotation) != 0) {
      avatarAnimJointGetRotationFromRef(avatar, static_cast<uint32_t>(static_cast<uint16_t>(unit->jointRef)), pyr);  // the original passes a fourth argument (0) it does not take
      return;
    }
  } else {
    avatarPosGet(avatar, pos);
    if ((unit->flags & kFlagRotation) != 0) {
      avatarRotGetPYR(avatar, pyr);
      return;
    }
  }
  *pyr = {0.0f, 0.0f, 0.0f};
}
DETIP_NATIVE(sub_821E2118, meGetEmitterPositionAndRotation);

// meActuallyCreateEmitter(avatar, unit): the unit's effect started at its position and rotation (its own when set),
// with its scale, through the static op code runtime (a volume unit passes the avatar and its volume mask as user
// data); the effect's delete when done flag set for a one shot unit that does not follow its position and cleared
// otherwise. 1 when the effect started, except for such a one shot unit, which reports 0.
uint32_t meActuallyCreateEmitter(avatarInst_s* avatar, avatarEmitterUnit_s* unit) {
  dbOpCodeRunTime_s* runTime = &gFxRunTime;
  runTime->flags = 0;
  uint32_t started = 0;
  if (unit->type == kEmitterUnitVolume) {
    gVolumeData.unknown_00 = 0;
    runTime->userData = &gVolumeData;
    gVolumeData.avatar = avatar;
    gVolumeData.volMask = unit->volMask;
    runTime->flags = kRunTimeHasUserData;
  }
  mlVec pos;
  mlRot_s pyr;
  meGetEmitterPositionAndRotation(avatar, unit, &pos, &pyr);
  runTime->wp = unit->hasWp != 0 ? unit->wp : pos;
  runTime->pyr = unit->hasPyr != 0 ? unit->pyr : pyr;
  runTime->scale = unit->scale;
  runTime->flags |= kRunTimeHasWp | kRunTimeHasPYR | kRunTimeHasScale;
  app::appScene_s* scene = avatar->scene;
  const uint32_t handle = static_cast<uint32_t>(fx::fxNextGenSceneExecAsset(app::appSceneGetFxNextGen(scene), unit->aid, runTime));
  unit->emitterRef = static_cast<int32_t>(handle);
  const auto oneShotStill = [unit] { return (unit->flags & kEmitterFlagOneShot) != 0 && (unit->flags & kEmitterFlagFollowPosition) == 0; };
  if (handle != 0xFFFFFFFFu) {
    const bool finished = oneShotStill();
    fx::fxNextGenEmitter_s* fx = FxEmitter(scene, handle);
    const uint32_t fxFlags = fx->flags;
    fx->flags = finished ? (fxFlags | fx::kEmitterDeleteWhenDone) : (fxFlags & ~fx::kEmitterDeleteWhenDone);
    started = 1;
  }
  return oneShotStill() ? 0u : started;
}
DETIP_NATIVE(sub_821E1F70, meActuallyCreateEmitter);

// avatarEmitterUnit_Serialise(stream, unit): an emitter unit through a serialise stream: its list node, the effect
// handle (-1 once read, the effect is not saved), locator, volume, id, type, flags and asset id, then the runtime block
// (whether wp and pyr are set, two pad bytes, wp, pyr and the scale). Always 1.
int32_t avatarEmitterUnit_Serialise(serialiseStream_s* stream, avatarEmitterUnit_s* unit) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(avatarEmitterUnit_s)));
  RWStructure(stream, &unit->listNode, kNameListNode, kTypeIdListNode, 1, ds::dsLinkedListNode_Serialise);
  unit->emitterRef = stream->streamType == kStreamRead ? -1 : unit->emitterRef;
  RWShort(stream, &unit->jointRef, kNameJointRef);
  RWPointer(stream, &unit->locator, kNameLocator);
  RWInt(stream, &unit->volMask, kNameVolMask);
  RWShort(stream, &unit->uniqueId, kNameUniqueId);
  RWInt(stream, &unit->type, kNameType);
  RWInt(stream, &unit->flags, kNameFlags);
  SerialiseAid(stream, unit->aid, kNameAid);
  uint8_t* runtime = &unit->hasWp;
  if (serialiseStreamRW_BeginStructureX(stream, runtime, kNameRuntime, kTypeIdSubStructure, 0) == 0) {
    serialiseStreamRW_Failed(stream, runtime, kRuntimeSize);
    return 1;
  }
  serialiseStreamSetStructureSizeIfUnset(stream, kRuntimeSize);
  RWByte(stream, &unit->hasWp, kNamePositionSet);
  RWByte(stream, &unit->hasPyr, kNameRotationSet);
  serialiseStreamSetIsSerialisingLoop(stream, 1);
  for (uint8_t& pad : unit->unknown_32) {
    RWByte(stream, &pad, kNamePad);
  }
  serialiseStreamSetIsSerialisingLoop(stream, 0);
  RWStructure(stream, &unit->wp, kNamePosition, ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  RWStructure(stream, &unit->pyr, kNameRotation, ml::kTypeIdRot, 1, ml::mlRot_Serialise);
  RWFloat(stream, &unit->scale, kNameScalar);
  serialiseStreamRW_EndStructureX2(stream);  // retail keeps no result here
  return 1;
}
DETIP_NATIVE(sub_821E2210, avatarEmitterUnit_Serialise);

}  // namespace detip::native::avatar
