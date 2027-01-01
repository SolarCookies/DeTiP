// entity_scenecontrol_pinata_camerasystem, native: the pinata camera system scene controller: the camera in view eased
// along a spline from where it starts to where it is wanted.

#include <algorithm>
#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/cam/cam.h"
#include "game/cam/cam_types.h"
#include "game/entity/entity_mind/entity_mind_pincam/entity_mind_pincam_goal/entity_mind_pincam_goal_avatarcam.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_misc_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_camerasystem.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/ml/ml_serialise.h"
#include "game/serialise/serialise.h"
#include "ml/ml_fpu.h"
#include "ml/ml_spline.h"

namespace detip::native::entity::scenecontrol {

namespace {

using ml::fpu::NegMulSub;

// The ease of the move: t from the share of its time passed, accelerating to a quarter, steady to three quarters,
// then slowing to 1.
constexpr float kEaseCurve = std::bit_cast<float>(0x40AAAAABu);      // 0x820B3C00, 16 / 3
constexpr float kEaseSlope = std::bit_cast<float>(0x3FAAAAABu);      // 0x821612E8, 4 / 3
constexpr float kEaseSixth = std::bit_cast<float>(0x3E2AAAABu);      // 0x821611DC, 1 / 6
constexpr float kEaseTwoThirds = std::bit_cast<float>(0x3F2AAAABu);  // 0x82161714, 2 / 3
constexpr float kMoveSeconds = 1.5f;                                 // 0x820F5AA8

float EasedSpliceT(float share) {
  if (share < 0.25f) {
    return share * kEaseCurve * share * 0.5f;
  }
  if (share < 0.75f) {
    return (share - 0.25f) * kEaseSlope + kEaseSixth;
  }
  if (share < 1.0f) {
    const float past = share - 0.5f - 0.25f;
    const float left = 0.25f - past;
    return kEaseSixth - left * kEaseCurve * left * 0.5f + kEaseSixth + kEaseTwoThirds;
  }
  return 1.0f;
}

// meGetSize(sizeInfo): an instance and its parameters (264 and 208 bytes on the guest).
void meGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<entitySceneControlPinataCameraSystemInst_s, scene::sceneControlObjParams_s>(sizeInfo);
}
DETIP_NATIVE(sub_823AAEF8, meGetSize);

// entitySceneControlPinataCameraSystem_meInstConstruct(inst, params, isSerialising): a fresh camera system (not when
// loaded): its positions and rotations cleared, shot 1, the move done (spliceT 1) over 1.5 seconds. Always 1.
int32_t meInstConstruct(entitySceneControlPinataCameraSystemInst_s* inst, [[maybe_unused]] const scene::sceneControlObjParams_s* params, int32_t isSerialising) {
  if (isSerialising != 0) {
    return 1;
  }
  const ml::mlVec zeroVec{0.0f, 0.0f, 0.0f};
  const ml::mlRot_s zeroRot{0.0f, 0.0f, 0.0f};
  inst->startingPosition = zeroVec;
  inst->startingRotation = zeroRot;
  inst->midPoint = zeroVec;
  inst->midRotation = zeroRot;
  inst->requiredPosition = zeroVec;
  inst->requiredRotation = zeroRot;
  inst->cameraShot = 1;
  inst->radius = 0.0f;
  inst->spliceT = 1.0f;
  inst->spliceTimePeriod = kMoveSeconds;
  inst->timePeriod = 0.0f;
  return 1;
}
DETIP_NATIVE(sub_823AAFA8, meInstConstruct);

// entitySceneControlPinataCameraSystem_meInstTick(inst): while the move runs (spliceT under 1) the camera in view is
// placed along it: spliceT eased from the time passed, the time stepped on by the scene's step, the position on the
// spline and each angle blended from the starting to the required rotation.
void meInstTick(entitySceneControlPinataCameraSystemInst_s* inst) {
  if (!(inst->spliceT < 1.0f)) {
    return;
  }
  const float passed = inst->timePeriod;
  const float share = passed / inst->spliceTimePeriod;
  const float step = SceneStepWhileRunning(inst->base.scene);
  inst->spliceT = EasedSpliceT(share);
  const float eased = inst->spliceT;
  inst->timePeriod = passed + step;
  const float t = std::min(eased, 1.0f);
  inst->spliceT = t;
  ml::mlVec position;
  ml::mlVecQuadraticBezier(&position, t, &inst->startingPosition, &inst->midPoint, &inst->requiredPosition);
  cam::camVirt_s* const camera = cam::camManGetWorkspace()->viewedCamera[0];
  const float pitch = entity::entityMindPincam_meBlendAngle(inst->startingRotation.p, inst->requiredRotation.p, t);
  const float roll = entity::entityMindPincam_meBlendAngle(inst->startingRotation.r, inst->requiredRotation.r, t);
  const float yaw = entity::entityMindPincam_meBlendAngle(inst->startingRotation.y, inst->requiredRotation.y, t);
  camera->pos = position;
  camera->rot = {pitch, yaw, roll};
}
DETIP_NATIVE(sub_823AB058, meInstTick);

}  // namespace

// entitySceneControlPinataCameraSystemClassFuncGet(): the class table, filled on the first call: the scene
// controller's functions, then the class's own.
obj::objFunc_s* entitySceneControlPinataCameraSystemClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = meGetSize;
    funcs.__objFunc.constructor = ConstructSlot<meInstConstruct>;
    funcs.__objFunc.destructor = NullDestruct;
    funcs.__objFunc.message = SceneControlMessageSlot;
    funcs.tick = TickSlot<meInstTick>;
    funcs.draw = NullDraw;
  });
}
DETIP_NATIVE(sub_823AAF10, entitySceneControlPinataCameraSystemClassFuncGet);

// entitySceneControlPinataCameraSystemInst_Serialise(stream, inst): the inst (264 bytes on the guest): its two actors
// (in a serialising loop), the camera shot (its result dropped), the move's positions and rotations, radius, spliceT,
// spliceTimePeriod and timePeriod. Returns 1.
int32_t entitySceneControlPinataCameraSystemInst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataCameraSystemInst_s* inst) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataCameraSystemInst_s));
  stream->isSerialisingLoop = 1;
  for (Ptr<avatar::avatarInst_s>& actor : inst->actor) {
    RWPointer(stream, &actor, "actor");
  }
  stream->isSerialisingLoop = 0;
  RWIntLeaveSuccess(stream, &inst->cameraShot, "cameraShot");
  RWStructure(stream, &inst->startingPosition, "startingPosition", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  RWStructure(stream, &inst->startingRotation, "startingRotation", ml::kTypeIdRot, 1, ml::mlRot_Serialise);
  RWStructure(stream, &inst->midPoint, "midPoint", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  RWStructure(stream, &inst->midRotation, "midRotation", ml::kTypeIdRot, 1, ml::mlRot_Serialise);
  RWStructure(stream, &inst->requiredPosition, "requiredPosition", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  RWStructure(stream, &inst->requiredRotation, "requiredRotation", ml::kTypeIdRot, 1, ml::mlRot_Serialise);
  RWFloat(stream, &inst->radius, "radius");
  RWFloat(stream, &inst->spliceT, "spliceT");
  RWFloat(stream, &inst->spliceTimePeriod, "spliceTimePeriod");
  RWFloat(stream, &inst->timePeriod, "timePeriod");
  return 1;
}
DETIP_NATIVE(sub_823AB2B0, entitySceneControlPinataCameraSystemInst_Serialise);

void entitySceneControlPinataCameraSystemInstall() {
  obj::objDefSetClassFuncGet(kDefIdPinataCameraSystem, entitySceneControlPinataCameraSystemClassFuncGet);
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(ClassNodeType(kDefIdPinataCameraSystem), serialise::SerialiseFuncOf<entitySceneControlPinataCameraSystemInst_s, entitySceneControlPinataCameraSystemInst_Serialise>);
}

}  // namespace detip::native::entity::scenecontrol
