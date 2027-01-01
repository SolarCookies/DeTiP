// fx_nextgen_emitter_opcode, native: an emitter group's far first sort, an emitter's sprite draw settings and its asset
// release, the emitter opcode interpreter that builds an emitter from an fx emitter stream, an emitter's draw and the
// group's draw.

#include <bit>
#include <cstring>

#include "game/asset/asset.h"
#include "game/cam/cam.h"
#include "game/cam/cam_types.h"
#include "game/draw/draw.h"
#include "game/draw/draw_device_pending.h"
#include "game/fx/fx_draw.h"
#include "game/fx/fx_effect/fx_effect_support.h"
#include "game/fx/fx_nextgen/fx_nextgen_support.h"
#include "lib/crt/crt.h"
#include "lib/intersect/intersect.h"
#include "ml/ml_constants.h"
#include "ml/ml_rot.h"
#include "core/native.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::fx {

// fxNextGenCompareEmitterFarFirst(a, b): the qsort comparison of two sort entries, the farther first: 1 when a is
// nearer, else -1 (also for a NaN).
int32_t fxNextGenCompareEmitterFarFirst(const void* a, const void* b) {
  const fxNextGenSortEntry_s* first = static_cast<const fxNextGenSortEntry_s*>(a);
  const fxNextGenSortEntry_s* second = static_cast<const fxNextGenSortEntry_s*>(b);
  return first->distanceSquared < second->distanceSquared ? 1 : -1;
}
DETIP_NATIVE(sub_8221A848, fxNextGenCompareEmitterFarFirst);

// fxNextGenSortEmittersFarFirst(group, eye): the group's emitters listed with their squared distance from eye and
// sorted, the farthest first. Returns how many there are.
int32_t fxNextGenSortEmittersFarFirst(fxNextGenEmitterGroup_s* group, const ml::mlVec* eye) {
  int32_t count = 0;
  if (group->count <= 0) {
    return 0;
  }
  uint32_t entry = 0;
  for (int32_t i = 0; i < group->count; ++i) {
    if (group->slots[i] == nullptr) {
      continue;
    }
    ++count;
    fxNextGenSortEntry_s& sorted = group->sorted[entry];
    sorted.item = group->slots[i].get();
    const fxNextGenEmitter_s* emitter = group->slots[i];
    ++entry;
    const ml::mlVec& pos = emitter->basePos;
    const ml::mlVec delta = *eye - pos;
    sorted.distanceSquared = LengthSq(delta);
  }
  if (count > 1) {
    crt::qsort(group->sorted, static_cast<uint32_t>(count), sizeof(fxNextGenSortEntry_s), fxNextGenCompareEmitterFarFirst);
  }
  return count;
}
DETIP_NATIVE(sub_8221A868, fxNextGenSortEmittersFarFirst);

// fxNextGenEmitterReleaseAssets(emitter): the emitter's two textures closed (unless it does not own them) and its model
// killed.
void fxNextGenEmitterReleaseAssets(fxNextGenEmitter_s* emitter) {
  if (emitter->texture != nullptr && emitter->textureShared == 0) {
    assetManCloseData(emitter->texture);
    emitter->texture = nullptr;
  }
  if (emitter->texture2 != nullptr && emitter->texture2Shared == 0) {
    assetManCloseData(emitter->texture2);
    emitter->texture2 = nullptr;
  }
  if (emitter->model != nullptr) {
    gl::glModelKill(emitter->model);
    emitter->model = nullptr;
  }
}
DETIP_NATIVE(sub_8221A9D0, fxNextGenEmitterReleaseAssets);

// fxNextGenEmitterSetSpriteParams(emitter, texture, texture2, zMode, animMode, randomStart, billboard, velocityNormal,
// blend, sort, specularColour, mask, revSubtract, unlit, alphaToMask, fps, fpsVariance, specularPower, maskRadius,
// param3): an emitter's sprite draw set from its 8015 SetDraw25D record: the textures (the old ones released first) and
// the first's frame count, the sprite parameters, the Z mode and blend, the frame rate range, the frame animation
// flags, the render type (lit with a second texture that is no mask, billboard or oriented) and the draw flags.
// Returns the frame count less one. The original's r6, r7 and three of its stack words are not read. Natively a
// missing texture counts no frames; the original reads guest address 17.
uint32_t fxNextGenEmitterSetSpriteParams(fxNextGenEmitter_s* emitter, db::dbTexture_s* texture, db::dbTexture_s* texture2, uint32_t zMode, uint32_t animMode, uint32_t randomStart, uint32_t billboard, uint32_t velocityNormal, uint32_t blend, uint32_t sort, uint32_t specularColour, uint32_t mask, uint32_t revSubtract, uint32_t unlit, uint32_t alphaToMask, float fps, float fpsVariance, float specularPower, float maskRadius, float param3) {
  fxNextGenEmitterReleaseAssets(emitter);
  emitter->texture = texture;
  emitter->texture2 = texture2;
  const uint32_t frames = texture != nullptr ? db::dbTextureGetFrameCount(texture) : 0;
  emitter->frameCount = frames != 0 ? frames - 1 : 0u;
  emitter->specularPower = specularPower;
  emitter->maskRadius = maskRadius;
  emitter->spriteParam3 = param3;
  emitter->zMode = zMode;
  emitter->frameFlags = 0;
  emitter->specularColour = specularColour;
  emitter->blend = blend;
  emitter->frameRateMin = (1.0f - fpsVariance) * fps;
  emitter->frameRateMax = (fpsVariance + 1.0f) * fps;
  // Render type: 1 or 3 lit (a second texture that is no mask), 0 or 2 plain; the lower of each billboarded.
  if (texture2 != nullptr && mask == 0) {
    emitter->renderType = billboard == 0 ? 3u : 1u;
  } else {
    emitter->renderType = billboard == 0 ? 2u : 0u;
  }
  switch (static_cast<int32_t>(animMode)) {
    case 1:
      emitter->frameFlags = 4;
      break;
    case 2:
      emitter->frameFlags = 8;
      break;
    case 3:
      emitter->frameFlags = 16;
      break;
    default:
      break;
  }
  if (randomStart != 0) {
    emitter->frameFlags = static_cast<uint8_t>(emitter->frameFlags | kFrameRandomStart);
  }
  // Each draw flag set or cleared by its argument.
  const auto setFlag = [&](uint32_t flag, bool on) {
    const uint32_t flags = emitter->flags;
    emitter->flags = on ? (flags | flag) : (flags & ~flag);
  };
  setFlag(kEmitterVelocityNormal, velocityNormal != 0);
  setFlag(kEmitterUnlit, unlit != 0);
  setFlag(kEmitterSort, sort != 0);
  setFlag(kEmitterMask, mask != 0 && texture2 != nullptr);
  setFlag(kEmitterAlphaRevSubtract, revSubtract != 0);
  const uint32_t result = emitter->frameCount;
  setFlag(kEmitterAlphaToMask, alphaToMask != 0);
  return result;
}
DETIP_NATIVE(sub_8221AA60, fxNextGenEmitterSetSpriteParams);

namespace {

// A stream that ends on an opcode outside opCode_Emitter_MIN..opCode_Emitter_MAX ends well (1); one inside it the parser
// has no case for, badly.
constexpr int32_t kFirstEmitterOpcode = opCode_Emitter_MIN;
constexpr int32_t kLastEmitterOpcode = opCode_Emitter_MAX;

constexpr uint32_t kModelZMode = 1;
constexpr uint32_t kAssetTypeTexture = 1;
constexpr uint32_t kAllVolumes = 0xFFFFFFFFu;
constexpr uint32_t kNoBone = 255;
constexpr uint32_t kHitCueBytes = 128;

// The distortion bridge: a perturbation emitter effect on scene effect list 12, always drawn.
constexpr uint32_t kPerturbationList = 12;
constexpr uint32_t kPerturbationAlwaysDrawn = kEffectAlwaysInFrustum | kEffectAnyDistance | kEffectHidden;

constexpr float kFullTurn = 360.0f;                               // 0x82161460
constexpr float kNearAngle = std::bit_cast<float>(0x3A83126Fu);  // 0.001, 0x8204A4A0
constexpr float kPercent = std::bit_cast<float>(0x3C23D70Au);    // 0.01, 0x820E62A4
constexpr ml::mlRot_s kZeroRot{0.0f, 0.0f, 0.0f};                // zeroRot, 0x8211A2EC

// The record cursor moved past a record.
void Advance(const fxNextGenOpCode_s** cursor, const fxNextGenOpCode_s* record) {
  *cursor = fxNextGenOpCodeNext(record);
}

// The shell flag (a record's surfaceOnly): spawn on the shape's shell only. Only ever set here.
void SetShell(fxNextGenEmitter_s* emitter, int32_t surfaceOnly) {
  if (surfaceOnly != 0) {
    emitter->flags |= kEmitterShell;
  }
}

// An angle range in degrees as radians: the start, and the end a full turn on when it is below the start.
void SetAngleRange(const opCodeRange_s& range, float* start, float* end) {
  const float from = range.min;
  const float to = range.max;
  *start = from * ml::kDegreesToRadians;
  if (from > to) {
    *end = (to + kFullTurn) * ml::kDegreesToRadians;
  } else {
    *end = to * ml::kDegreesToRadians;
  }
}

// Three angles in degrees as radians.
void SetAngles(const ml::mlRot_s& pyr, ml::mlRot_s* angles) {
  *angles = {pyr.p * ml::kDegreesToRadians, pyr.y * ml::kDegreesToRadians, pyr.r * ml::kDegreesToRadians};
}

// The spin flag: clear while the orientation spin is near no rotation, else set.
void UpdateSpinFlag(fxNextGenEmitter_s* emitter) {
  const bool still = ml::mlRotIsNear(&emitter->orientRate, &kZeroRot, kNearAngle);
  const uint32_t flags = emitter->flags;
  emitter->flags = still ? flags & ~kEmitterSpins : flags | kEmitterSpins;
}

// The emitter's draw assets released and its particles freed, then the model of the aid made and drawn with zMode.
void MakeModel(fxNextGenEmitter_s* emitter, const uint8_t* aid, uint32_t zMode) {
  fxNextGenEmitterReleaseAssets(emitter);
  fxNextGenEmitterFreeAllParticles(emitter);
  emitter->model = gl::glModelMake(aid, 1);
  emitter->renderType = kRenderModel;
  emitter->zMode = zMode;
}

// The spawn shape's size.
void SetShapeSize(fxNextGenEmitter_s* emitter, float x, float y, float z) {
  emitter->shapeSize = {x, y, z};
}

// The shape's pitch (shapeAngles 0 and 3) and yaw (1 and 4) ranges.
float* PitchStart(fxNextGenEmitter_s* emitter) {
  return &emitter->shapeAngles[0];
}
float* YawStart(fxNextGenEmitter_s* emitter) {
  return &emitter->shapeAngles[1];
}
float* PitchEnd(fxNextGenEmitter_s* emitter) {
  return &emitter->shapeAngles[3];
}
float* YawEnd(fxNextGenEmitter_s* emitter) {
  return &emitter->shapeAngles[4];
}

// The dedicated spawn shape records 8001 to 8009: the shape, its sizes (the diameters halved), the shell flag and the
// yaw and pitch ranges.
void SetSpawnShape(fxNextGenEmitter_s* emitter, const fxNextGenOpCode_s* record, const fxNextGenOpCode_s** cursor) {
  Advance(cursor, record);
  switch (record->common.opCodeEnum) {
    case opCode_Emitter_SetPrimitivePoint:
      emitter->shapeSize.x = 0.0f;
      emitter->shapeSize.y = 0.0f;
      emitter->shape = kShapePoint;
      emitter->shapeSize.z = 0.0f;
      return;
    case opCode_Emitter_SetPrimitiveLine:
      emitter->shape = kShapeLine;
      SetShapeSize(emitter, record->emitterSetPrimitiveLine.length, 0.0f, 0.0f);
      return;
    case opCode_Emitter_SetPrimitiveCircle: {
      const opCode_Emitter_SetPrimitiveCircle_Structure_s& circle = record->emitterSetPrimitiveCircle;
      emitter->shape = kShapeXZEllipse;
      emitter->shapeSize = {circle.diameter * 0.5f, 0.0f, circle.diameter * 0.5f};
      SetShell(emitter, circle.surfaceOnly);
      SetAngleRange(circle.yawRange, YawStart(emitter), YawEnd(emitter));
      return;
    }
    case opCode_Emitter_SetPrimitiveEllipse: {
      const opCode_Emitter_SetPrimitiveEllipse_Structure_s& ellipse = record->emitterSetPrimitiveEllipse;
      emitter->shape = kShapeXZEllipse;
      SetShapeSize(emitter, ellipse.diameter.min * 0.5f, 0.0f, ellipse.diameter.max * 0.5f);
      SetShell(emitter, ellipse.surfaceOnly);
      SetAngleRange(ellipse.yawRange, YawStart(emitter), YawEnd(emitter));
      return;
    }
    case opCode_Emitter_SetPrimitiveFrame: {
      const opCode_Emitter_SetPrimitiveFrame_Structure_s& frame = record->emitterSetPrimitiveFrame;
      emitter->shape = kShapeXZFrame;
      SetShapeSize(emitter, frame.size.x, 0.0f, frame.size.z);
      SetShell(emitter, frame.surfaceOnly);
      return;
    }
    case opCode_Emitter_SetPrimitiveCuboid: {
      const opCode_Emitter_SetPrimitiveCuboid_Structure_s& cuboid = record->emitterSetPrimitiveCuboid;
      emitter->shape = kShapeCuboid;
      SetShapeSize(emitter, cuboid.size.x, cuboid.size.y, cuboid.size.z);
      SetShell(emitter, cuboid.surfaceOnly);
      return;
    }
    case opCode_Emitter_SetPrimitiveSphere: {
      const opCode_Emitter_SetPrimitiveSphere_Structure_s& sphere = record->emitterSetPrimitiveSphere;
      emitter->shape = kShapeEllipsoid;
      emitter->shapeSize = {sphere.diameter * 0.5f, sphere.diameter * 0.5f, sphere.diameter * 0.5f};
      SetShell(emitter, sphere.surfaceOnly);
      SetAngleRange(sphere.yawRange, YawStart(emitter), YawEnd(emitter));
      SetAngleRange(sphere.pitchRange, PitchStart(emitter), PitchEnd(emitter));
      return;
    }
    case opCode_Emitter_SetPrimitiveEllipsoid: {
      const opCode_Emitter_SetPrimitiveEllipsoid_Structure_s& ellipsoid = record->emitterSetPrimitiveEllipsoid;
      emitter->shape = kShapeEllipsoid;
      SetShapeSize(emitter, ellipsoid.size.x, ellipsoid.size.y, ellipsoid.size.z);
      SetShell(emitter, ellipsoid.surfaceOnly);
      SetAngleRange(ellipsoid.yawRange, YawStart(emitter), YawEnd(emitter));
      SetAngleRange(ellipsoid.pitchRange, PitchStart(emitter), PitchEnd(emitter));
      return;
    }
    default: {  // opCode_Emitter_SetPrimitiveTube
      const opCode_Emitter_SetPrimitiveTube_Structure_s& tube = record->emitterSetPrimitiveTube;
      emitter->shape = kShapeXTube;
      SetShapeSize(emitter, tube.size.x, tube.size.y, tube.size.z);
      SetShell(emitter, tube.surfaceOnly);
      SetAngleRange(tube.pitchRange, PitchStart(emitter), PitchEnd(emitter));
      return;
    }
  }
}

// 8015 SetDraw25D: nothing for a zero aid. A model aid frees the particles and makes the model; a texture aid opens the
// texture and a second one (or takes the ones passed in, marked shared), then either makes the emitter a distortion
// (screen aligned when billboarded) drawn by a new perturbation emitter effect, or sets its sprite draw. The colours
// are handed on as their four bytes in a word, in memory order.
void SetDraw25D(fxNextGenEmitter_s* emitter, const opCode_Emitter_SetDraw25D_Structure_s& draw, db::dbTexture_s* sharedTexture, db::dbTexture_s* sharedTexture2) {
  if (!AidIsSet(draw.aid)) {
    return;
  }
  if (AidType(draw.aid) != kAssetTypeTexture) {
    MakeModel(emitter, draw.aid, static_cast<uint32_t>(draw.zMode));
    return;
  }
  db::dbTexture_s* texture = sharedTexture;
  if (texture != nullptr) {
    emitter->textureShared = 1;
  } else {
    texture = static_cast<db::dbTexture_s*>(asset::assetManOpen_821D1CD0(draw.aid));
  }
  db::dbTexture_s* texture2 = nullptr;
  if (AidIsSet(draw.normalAid)) {
    texture2 = sharedTexture2;
    if (texture2 != nullptr) {
      emitter->texture2Shared = 1;
    } else {
      texture2 = static_cast<db::dbTexture_s*>(asset::assetManOpen_821D1CD0(draw.normalAid));
    }
  }
  if (draw.isPerturbation != 0) {
    const float strength = draw.perturbationAmount;
    const int32_t billboard = draw.flatToCamera;
    const uint32_t colour = ml::mlColourWord(draw.perturbationHlTint);
    app::appScene_s* scene = EmitterScene(emitter);
    fxNextGenEmitterReleaseAssets(emitter);
    const uint32_t flags = emitter->flags;
    emitter->distortionStrength = strength;
    emitter->texture = texture;
    emitter->texture2 = texture2;
    emitter->renderType = kRenderDistortion;
    emitter->distortionColour = colour;
    emitter->flags = billboard != 0 ? flags | kEmitterScreenAligned : flags & ~kEmitterScreenAligned;
    void* memory = Allocate(sizeof(effectPerturbationEmitter));
    if (memory == nullptr) {
      emitter->distortion = nullptr;
      return;
    }
    effectPerturbationEmitter* effect = EffectAs<effectPerturbationEmitter>(effectBase__effectBase(static_cast<effectBase*>(memory), scene, kPerturbationList));
    const uint32_t effectFlags = effect->base.flags;
    effect->emitter = emitter;
    effect->ended = 0;
    effect->base.vtable = effectPerturbationEmitterGetFuncs();
    effect->base.flags = effectFlags | kPerturbationAlwaysDrawn;
    emitter->distortion = effect;
    return;
  }
  const auto word = [](int32_t value) { return static_cast<uint32_t>(value); };
  fxNextGenEmitterSetSpriteParams(emitter, texture, texture2, word(draw.zMode), word(draw.mode), word(draw.random1stFrame), word(draw.flatToCamera), word(draw.normalFromVelocity), word(draw.blendMode), word(draw.depthSort), ml::mlColourWord(draw.specularColour), word(draw.spatialTexturing), word(draw.dontDesaturate), word(draw.unlit), word(draw.alphaToCoverage), draw.framesPerSec, draw.framesPerSecVariation * kPercent, draw.specularSharpness, draw.spatialDist1, draw.spatialDist2);
}

// 8024 SetVelocitySpray: the velocity mode (spray, spray turned by the facing, spray drawn twice; away from the centre
// when velFromCentre is set), the speed range and inherited share, the pitch, yaw and roll ranges, the whole spawn
// shape, the shell flag, the orientation (added to the facing when boundPhaseAdd is set) and its spin.
void SetVelocitySpray(fxNextGenEmitter_s* emitter, const opCode_Emitter_SetVelocitySpray_Structure_s& spray) {
  const uint32_t requested = static_cast<uint32_t>(spray.whichAxis);
  uint32_t mode = kVelocitySpray;
  if (requested == 1) {
    mode = kVelocitySprayTurned;
  } else if (requested == 2) {
    mode = kVelocitySprayFresh;
  }
  emitter->speedMin = spray.velocity.min;
  emitter->speedMax = spray.velocity.max;
  emitter->inherit = spray.inheritedVelocityScalar;
  if (spray.velFromCentre != 0) {
    mode = kVelocityFromCentre;
  }
  emitter->velocityMode = mode;
  emitter->sprayStart.p = spray.direction.pitch.min * ml::kDegreesToRadians;
  emitter->sprayEnd.p = spray.direction.pitch.max * ml::kDegreesToRadians;
  emitter->sprayStart.y = spray.direction.yaw.min * ml::kDegreesToRadians;
  emitter->sprayEnd.y = spray.direction.yaw.max * ml::kDegreesToRadians;
  emitter->sprayStart.r = spray.direction.roll.min * ml::kDegreesToRadians;
  emitter->sprayEnd.r = spray.direction.roll.max * ml::kDegreesToRadians;
  emitter->shape = static_cast<uint32_t>(spray.form);
  SetShapeSize(emitter, spray.size.x, spray.size.y, spray.size.z);
  // The shape's angles: pitch, yaw and the unread third of formMin, then of formMax.
  const float angles[6] = {spray.formMin.p, spray.formMin.y, spray.formMin.r, spray.formMax.p, spray.formMax.y, spray.formMax.r};
  for (uint32_t i = 0; i < 6; ++i) {
    emitter->shapeAngles[i] = angles[i];
  }
  const uint32_t flags = emitter->flags;
  emitter->flags = spray.surfaceOnly != 0 ? flags | kEmitterShell : flags & ~kEmitterShell;
  if (spray.boundPhaseAdd != 0) {
    emitter->orient = {emitter->rot.p + spray.boundPhase.p, emitter->rot.y + spray.boundPhase.y, emitter->rot.r + spray.boundPhase.r};
    emitter->orientRate = spray.boundRate;
    emitter->matrixDirty = 1;
  } else {
    emitter->orient = spray.boundPhase;
    emitter->orientRate = spray.boundRate;
    emitter->matrixDirty = 1;
    UpdateSpinFlag(emitter);
  }
  UpdateSpinFlag(emitter);
}

// 8018 SetReleaseRate: a burst, or one particle each 1 / rate seconds, the first after a random share of that.
void SetReleaseRate(fxNextGenEmitter_s* emitter, const opCode_Emitter_SetReleaseRate_Structure_s& release) {
  if (release.instant != 0) {
    emitter->spawnPeriod = kPeriodBurst;
    return;
  }
  emitter->spawnPeriod = 1.0f / release.rate;
  const float period = emitter->spawnPeriod;
  emitter->timer = RandomUnit() * period;
}

// What an emitter is attached to, from the runtime's user data: a volume (its mask), a locator (its id) or a bone
// (through the avatar's bone map, -1 for none); and the avatar. Other kinds set only the avatar.
void SetAttachment(fxNextGenEmitter_s* emitter, const avatar::dbOpCodeRunTime_s* runTime) {
  const fxNextGenAttachData_s* data = static_cast<const fxNextGenAttachData_s*>(db::dbScenegraphBitGetUserData(runTime));
  if (data == nullptr) {
    emitter->attachMode = kAttachVolume;
    emitter->attachVolumeMask = kAllVolumes;
    return;
  }
  emitter->avatar = data->avatar;
  const uint32_t kind = data->kind;
  if (kind == kAttachVolume) {
    emitter->attachMode = kAttachVolume;
    emitter->attachVolumeMask = data->volumeMask;
    return;
  }
  if (kind == kAttachLocator) {
    emitter->attachMode = kAttachLocator;
    emitter->attachLocatorId = data->locatorId;
    return;
  }
  if (kind >= 3) {
    return;
  }
  const int32_t index = data->boneIndex;
  int32_t bone = -1;
  if (index != -1) {
    const db::dbModel_s* model = avatar::avatarInstGetDbModel(data->avatar);
    if (model != nullptr) {
      const uint8_t* map = db::dbModelGetBoneMap(model);
      const uint32_t mapped = map != nullptr ? map[static_cast<int16_t>(index)] : kNoBone;
      if (mapped != kNoBone) {
        bone = static_cast<int32_t>(mapped);
      }
    }
  }
  emitter->attachBone = bone;
  emitter->attachMode = kAttachBone;
}

// 8017 Create, with no emitter yet: a slot taken (the second set of lists unless the stream's 8015 draws with Z mode 1)
// and its emitter set up from the record and the runtime: a burst, facing the camera, its aspect, its cue played, its
// scale and what it is attached to. Returns the emitter, null when none could be made.
fxNextGenEmitter_s* CreateEmitter(fxNextGenSceneWorkspace_s* workspace, const fxNextGenOpCode_s* record, const fxNextGenOpCode_s* program, const avatar::dbOpCodeRunTime_s* runTime) {
  const opCode_Emitter_Create_Structure_s& create = record->emitterCreate;
  const ml::mlRot_s* rotation = db::dbScenegraphBitGetRotation(runTime);
  const ml::mlVec* pivot = db::dbScenegraphBitGetPivot(runTime);
  const fxNextGenOpCode_s* draw = fxNextGenEmitterFindOpcode(record, opCode_Emitter_SetDraw25D);
  const uint32_t secondSet = draw != nullptr ? (static_cast<uint32_t>(draw->emitterSetDraw25D.zMode) != kModelZMode ? 1u : 0u) : 1u;
  const int32_t handle = fxNextGenAllocEmitterSlot(workspace, create.typeId, program, create.particleAid, create.maxParticles, pivot, rotation, secondSet);
  workspace->lastHandle = handle;
  if (handle == -1) {
    return nullptr;
  }
  fxNextGenEmitter_s* emitter = EmitterInSlot(workspace, handle);
  if (emitter == nullptr) {
    return nullptr;
  }
  emitter->spawnPeriod = kPeriodBurst;
  const uint32_t flags = emitter->flags;
  emitter->flags = create.faceCamera != 0 ? flags | kEmitterFaceCamera : flags & ~kEmitterFaceCamera;
  emitter->aspect = create.widthHeightRatio;
  const char* cue = create.sfxCue;
  if (cue[0] != 0) {
    fxNextGenSfxUnit_s* unit = &emitter->sfxUnit;
    scene::sceneSfx_s* sfx = app::appSceneGetSfx(EmitterScene(emitter));
    if (scene::sceneSfxUnitIsActiveOrPending(sfx, unit) != 0) {
      scene::sceneSfxUnitRelease(sfx, unit);
    }
    if (cue[0] != 0) {
      scene::sceneSfxUnitRequestPlay(sfx, unit, 0, nullptr, cue, 0, &emitter->basePos, 1.0f);
    }
  }
  if (db::dbScenegraphBitGetFlags(runTime, db::kBitHasScale) != 0) {
    emitter->sizeScale = db::dbScenegraphBitGetScale(runTime);
  }
  if (db::dbScenegraphBitGetFlags(runTime, db::kBitHasUserData) == 0) {
    emitter->avatar = nullptr;
    return emitter;
  }
  SetAttachment(emitter, runTime);
  return emitter;
}

// Whether an opcode is an emitter record the parser applies to an emitter (every one but 8017 Create).
bool IsEmitterRecord(int32_t op) {
  return op >= opCode_Emitter_SetPrimitivePoint && op <= opCode_Emitter_SetScaleVariation && op != opCode_Emitter_Create;
}

// The parse of an emitter stream from *cursor: each record applied to the emitter (made by the stream's 8017 when none
// is given) until an opcode the parser has no case for. Returns 1 for an opcode outside 8000..8028, else 0, and 0 when
// the emitter could not be made. Natively a record before the stream's 8017 with no emitter given is stepped over; the
// original writes its fields at guest address 0 plus their offsets.
int32_t ParseEmitterRecords(fxNextGenSceneWorkspace_s* workspace, fxNextGenEmitter_s* emitter, const fxNextGenOpCode_s** cursor, const fxNextGenOpCode_s* program, db::dbTexture_s* sharedTexture, db::dbTexture_s* sharedTexture2, const avatar::dbOpCodeRunTime_s* runTime) {
  for (;;) {
    const fxNextGenOpCode_s* record = *cursor;
    const int32_t op = record->common.opCodeEnum;
    if (emitter == nullptr && IsEmitterRecord(op)) {
      Advance(cursor, record);
      continue;
    }
    switch (op) {
      case opCode_Emitter_SetPrimitivePoint:
      case opCode_Emitter_SetPrimitiveLine:
      case opCode_Emitter_SetPrimitiveCircle:
      case opCode_Emitter_SetPrimitiveEllipse:
      case opCode_Emitter_SetPrimitiveFrame:
      case opCode_Emitter_SetPrimitiveCuboid:
      case opCode_Emitter_SetPrimitiveSphere:
      case opCode_Emitter_SetPrimitiveEllipsoid:
      case opCode_Emitter_SetPrimitiveTube:
        SetSpawnShape(emitter, record, cursor);
        break;
      case opCode_Emitter_SetPrimitivePYR: {
        const ml::mlRot_s& pyr = record->emitterSetPYR.pyr;
        emitter->orient.p = pyr.p * ml::kDegreesToRadians;
        Advance(cursor, record);
        emitter->orient.y = pyr.y * ml::kDegreesToRadians;
        emitter->matrixDirty = 1;
        emitter->orient.r = pyr.r * ml::kDegreesToRadians;
        break;
      }
      case opCode_Emitter_SetPrimitiveSpin:
        Advance(cursor, record);
        SetAngles(record->emitterSetPYR.pyr, &emitter->orientRate);
        UpdateSpinFlag(emitter);
        break;
      case opCode_Emitter_SetPrimitiveOffset: {
        const ml::mlVec& offset = record->emitterSetPrimitiveOffset.offset;
        Advance(cursor, record);
        emitter->offset = offset;
        break;
      }
      case opCode_Emitter_SetBasePYR:
        Advance(cursor, record);
        SetAngles(record->emitterSetPYR.pyr, &emitter->emitRot);
        break;
      case opCode_Emitter_SetBaseSpin:
        Advance(cursor, record);
        SetAngles(record->emitterSetPYR.pyr, &emitter->emitRotRate);
        break;
      case opCode_Emitter_SetDraw25D:
        Advance(cursor, record);
        SetDraw25D(emitter, record->emitterSetDraw25D, sharedTexture, sharedTexture2);
        break;
      case opCode_Emitter_SetDrawPrimitive: {
        db::dbTexture_s* texture = emitter->texture;
        Advance(cursor, record);
        if (texture != nullptr) {
          assetManCloseData(texture);
          emitter->texture = nullptr;
        }
        db::dbTexture_s* texture2 = emitter->texture2;
        if (texture2 != nullptr) {
          assetManCloseData(texture2);
          emitter->texture2 = nullptr;
        }
        emitter->renderType = static_cast<uint32_t>(record->emitterSetDrawPrimitive.type);
        break;
      }
      case opCode_Emitter_Create:
        Advance(cursor, record);
        if (emitter == nullptr) {
          emitter = CreateEmitter(workspace, record, program, runTime);
          if (emitter == nullptr) {
            return 0;
          }
        }
        break;
      case opCode_Emitter_SetReleaseRate:
        Advance(cursor, record);
        SetReleaseRate(emitter, record->emitterSetReleaseRate);
        break;
      case opCode_Emitter_SetLifeTime: {
        const opCode_Emitter_SetLifeTime_Structure_s& life = record->emitterSetLifeTime;
        Advance(cursor, record);
        emitter->life = life.forever != 0 ? kPeriodStopped : life.lifeTime;
        break;
      }
      case opCode_Emitter_SetParticle:
        Advance(cursor, record);
        fxNextGenEmitterSetParticle(emitter, nullptr, record->emitterSetParticle.particleAid);
        break;
      case opCode_Emitter_SetHitSfx:
        Advance(cursor, record);
        libcmt::strncpy_s(emitter->hitCueA, kHitCueBytes, record->emitterSetHitSfx.smallParticleCue, kHitCueBytes - 1);
        libcmt::strncpy_s(emitter->hitCueB, kHitCueBytes, record->emitterSetHitSfx.largeParticleCue, kHitCueBytes - 1);
        break;
      case opCode_Emitter_SetHitFx:
        // The aid copied (the original's inlined small copy).
        Advance(cursor, record);
        std::memcpy(emitter->hitFx, record->emitterSetHitFx.emitterAid, sizeof(emitter->hitFx));
        break;
      case opCode_Emitter_SetVelocityFromCentre: {
        const opCode_Emitter_SetVelocityFromCentre_Structure_s& centre = record->emitterSetVelocityFromCentre;
        const uint32_t mode = static_cast<uint32_t>(centre.whichCentre);
        Advance(cursor, record);
        if (mode == 0) {
          emitter->velocityMode = kVelocityFromBase;
        } else if (mode == 1) {
          emitter->velocityMode = kVelocityFromCentre;
        }
        emitter->speedMax = centre.velocity.max;
        emitter->speedMin = centre.velocity.min;
        emitter->inherit = centre.inheritedVelocityScalar;
        break;
      }
      case opCode_Emitter_SetVelocitySpray:
        Advance(cursor, record);
        SetVelocitySpray(emitter, record->emitterSetVelocitySpray);
        break;
      case opCode_Emitter_SetJitter: {
        const ml::mlVec& range = record->emitterSetJitter.range;
        Advance(cursor, record);
        const float x = range.x;
        if (x == 0.0f && range.y == 0.0f && range.z == 0.0f) {
          emitter->flags &= ~kEmitterBoxOffset;
          break;
        }
        emitter->boxHalf.x = x;
        emitter->boxHalf.y = range.y;
        emitter->boxHalf.z = range.z;
        emitter->flags |= kEmitterBoxOffset;
        break;
      }
      case opCode_Emitter_SetDrawModel:
        Advance(cursor, record);
        if (AidIsSet(record->emitterSetDrawModel.aid)) {
          MakeModel(emitter, record->emitterSetDrawModel.aid, kModelZMode);
        }
        break;
      case opCode_Emitter_SetScaleVariation:
        emitter->scaleBase = record->emitterSetScaleVariation.scaleGlobal;
        Advance(cursor, record);
        emitter->scaleVariance = record->emitterSetScaleVariation.scaleVariation;
        break;
      default:
        return op < kFirstEmitterOpcode || op > kLastEmitterOpcode ? 1 : 0;
    }
  }
}

}  // namespace

// fxNextGenEmitterOpcodeReExecEmitter(workspace, emitter, cursor, program, texture, texture2, runTime): an fx emitter
// stream (from *cursor, which it moves on) applied to an emitter: the given one, or the one its 8017 record creates in
// the scene's slots (its handle left in the workspace), placed and attached by the runtime. A particle program and
// textures passed in are used instead of opening the record's aids. Returns 1 when the stream ended on an opcode
// outside 8000..8028, else 0.
int32_t fxNextGenEmitterOpcodeReExecEmitter(fxNextGenSceneWorkspace_s* workspace, fxNextGenEmitter_s* emitter, const fxNextGenOpCode_s** cursor, const fxNextGenOpCode_s* program, db::dbTexture_s* texture, db::dbTexture_s* texture2, const avatar::dbOpCodeRunTime_s* runTime) {
  return ParseEmitterRecords(workspace, emitter, cursor, program, texture, texture2, runTime);
}
DETIP_NATIVE(sub_8221AC60, fxNextGenEmitterOpcodeReExecEmitter);

// fxNextGenEmitterDraw(emitter, view): nothing while the emitter's box is outside the main camera's frustum; else it
// counts as drawn (the tick throttles an emitter it is not, docs/re/effects.md 3.3), and unless it is a distortion
// emitter (drawn by its scene effect) its live particles are drawn by its render type: sprite batches, lit sprite
// batches, or each live particle a triangle or a model. Returns how many particles are alive. What the original set
// back on the device after the sprites (drawCommonEndSprites, the lit sprites' blend) the next draws' records carry
// natively.
uint32_t fxNextGenEmitterDraw(fxNextGenEmitter_s* emitter, uint32_t view) {
  constexpr uint32_t kRenderSprite = 0;
  constexpr uint32_t kRenderLitSprite = 1;
  constexpr uint32_t kRenderWideSprite = 2;
  constexpr uint32_t kRenderOrientedLitSprite = 3;
  cam::camMainWorkspace_s* camera = cam::camMainGetWorkspace();
  // The original keeps the culling plane in the viewed camera, which is always there while a scene draws.
  uint8_t planeWithoutCamera = 0;
  uint8_t* plane = camera->virtCam != nullptr ? &camera->virtCam->planeIdx : &planeWithoutCamera;
  if (intersect::intrStaticFrustumAABBInexact(&camera->clipFrustum, &emitter->boxMin, &emitter->boxMax, plane) == 0) {
    return 0;
  }
  emitter->offscreen = 0;
  if (emitter->renderType == kRenderDistortion) {
    return 0;
  }
  uint32_t live = 0;
  for (int32_t i = 0; i < emitter->maxParticles; ++i) {
    if (EmitterParticle(emitter, i)->state == kParticleAlive) {
      ++live;
    }
  }
  if (live == 0) {
    return 0;
  }
  fxNextGenEmitterBeginState(emitter);
  const uint32_t type = emitter->renderType;
  switch (type) {
    case kRenderSprite:
    case kRenderWideSprite:
      fxNextGenDrawSprites(emitter, type == kRenderWideSprite ? 1u : 0u);
      break;
    case kRenderLitSprite:
    case kRenderOrientedLitSprite:
      fxNextGenDrawLitSprites(emitter, type == kRenderOrientedLitSprite ? 1u : 0u);
      break;
    default:
      for (int32_t i = 0; i < emitter->maxParticles; ++i) {
        fxNextGenParticle_s* particle = EmitterParticle(emitter, i);
        if (particle->state != kParticleAlive) {
          continue;
        }
        if (emitter->renderType == kRenderTriangle) {
          fxNextGenDrawTriangleParticle(particle);
        } else if (emitter->renderType == kRenderModel) {
          fxNextGenDrawModelParticle(particle, view);
        }
      }
      break;
  }
  if (emitter->renderType == kRenderTriangle) {
    *fxNextGenTriangleTypeActive() = 0;
  }
  return live;
}
DETIP_NATIVE(sub_8221A620, fxNextGenEmitterDraw);

// fxEmitterGroupDraw(group, view): an emitter list drawn, the farthest emitter first, between a full reset of the
// draw state and Z mode 1. Returns the sum of what each emitter's draw returned.
uint32_t fxEmitterGroupDraw(fxNextGenEmitterGroup_s* group, uint32_t view) {
  ml::mlVec eye;
  uint32_t drawn = 0;
  drawcommon::drawCommonGetPrevCamPos(&eye);
  int32_t count = fxNextGenSortEmittersFarFirst(group, &eye);
  render::drawCommonResetStateNoBlock(render::renderGetDevice());
  const fxNextGenSortEntry_s* entry = group->sorted;
  for (; count > 0; --count, ++entry) {
    drawn += fxNextGenEmitterDraw(static_cast<fxNextGenEmitter_s*>(entry->item.get()), view);
  }
  render::drawCommonSetZMode(render::renderGetDevice(), render::kZModeTestWrite);
  return drawn;
}
DETIP_NATIVE(sub_8221A950, fxEmitterGroupDraw);

}  // namespace detip::native::fx
