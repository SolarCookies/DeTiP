// db_scenegraph, native: scenegraph assets: the optional parts of a scenegraph bit (the op code run time an effect or
// callout runs with), the size of a bit's box in the world, and the op code record sizes.

#include "game/db/db.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "core/native.h"
#include "game/avatar/avatar_types.h"
#include "game/db/db_support.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::db {

namespace {

constexpr mlVec kVecConstOrigin{0.0f, 0.0f, 0.0f};  // mlVecConstOrigin, 0x820EB760
constexpr mlRot_s kZeroRot{0.0f, 0.0f, 0.0f};       // zeroRot, 0x8211A2EC
constexpr float kMinimumRadius = 0.1f;                 // 0x8215C720, bits 0x3DCCCCCD

// The flags of a scenegraph bit: which optional parts it has.
constexpr uint32_t kBitHasPivot = 0x01;
constexpr uint32_t kBitHasRotation = 0x04;
constexpr uint32_t kBitHasUserData = 0x08;
constexpr uint32_t kBitHasScale = 0x40;

// The op code record table at 0x821096D0 (79 entries of an id, the op code's name and its record's size in bytes).
// The fx streams keep the guest's record layout in host order (docs/native_install.md 2.4), so the sizes hold.
struct OpCodeRecord {
  int32_t id;
  const char* name;
  uint32_t size;
};

constexpr OpCodeRecord kOpCodeRecords[] = {
    {2, "opCode_General_End", 8}, {3, "opCode_General_ExitIfNot1InX", 8}, {4, "opCode_General_SetNearFar", 16}, {5, "opCode_General_ExecAsset", 16},
    {2001, "opCode_RunTime_SetWp", 8}, {2002, "opCode_RunTime_SetPYR", 8}, {2003, "opCode_RunTime_SetImpactScale", 8},
    {4001, "opCode_Debug_Tester_SetColour", 8}, {4002, "opCode_Debug_Tester_SetFadeRate", 16}, {4003, "opCode_Debug_Tester_SetLifeTime", 8},
    {4004, "opCode_Debug_Tester_SetLineWidth", 8}, {4005, "opCode_Debug_Tester_RTSphere", 8}, {4006, "opCode_Debug_Tester_RTAxisAlignCube", 8},
    {4007, "opCode_Debug_Tester_RTCube", 8}, {4008, "opCode_Debug_Tester_RTCuboid", 16},
    {7001, "opCode_Particle_SetRGBA", 16}, {7002, "opCode_Particle_SetRGBARange", 16}, {7003, "opCode_Particle_SetGravity", 8},
    {7004, "opCode_Particle_SetGravityRange", 16}, {7005, "opCode_Particle_Initialise", 8}, {7006, "opCode_Particle_ScriptPause", 8},
    {7007, "opCode_Particle_Die", 8}, {7008, "opCode_Particle_Disable", 8}, {7009, "opCode_Particle_SetFadeAlpha", 16},
    {7010, "opCode_Particle_SetFadeRGB", 16}, {7011, "opCode_Particle_SetMaxLifeTime", 8}, {7012, "opCode_Particle_SetMaxLifeTimeRange", 16},
    {7013, "opCode_Particle_Set2DSpin", 8}, {7014, "opCode_Particle_Set2DSpinRange", 16}, {7015, "opCode_Particle_SetScale", 8},
    {7016, "opCode_Particle_SetScaleRange", 16}, {7017, "opCode_Particle_SetFadeScale", 16}, {7018, "opCode_Particle_SetPYRWithVelocity", 16},
    {7019, "opCode_Particle_SetHitParameters", 8}, {7020, "opCode_Particle_SetWibble", 56}, {7021, "opCode_Particle_End", 8},
    {7022, "opCode_Particle_SetDelay", 16}, {7023, "opCode_Particle_SetSpinRange", 32}, {7024, "opCode_Particle_SetHitVelocityScale", 16},
    {7025, "opCode_Particle_SetRandomHitSpin", 8}, {7026, "opCode_Particle_SetDrag", 8}, {7027, "opCode_Particle_SetRock", 56},
    {7028, "opCode_Particle_OnHit_DebugPrint", 72}, {7029, "opCode_Particle_OnHit_ExecAsset", 40}, {7030, "opCode_Particle_OnHit_InsertCheapSplat", 32},
    {7031, "opCode_Particle_OnHit_InsertWarp", 24}, {7032, "opCode_Particle_OnHit_Bounce", 40}, {7033, "opCode_Particle_OnHit_PlayCue", 152},
    {7034, "opCode_Particle_OnHit_Die", 16}, {7035, "opCode_Particle_OnHit_PlayFootStep", 24}, {7036, "opCode_Particle_OnHit_InsertEmitter", 40},
    {7037, "opCode_Particle_OnHit_InsertRumble", 40},
    {8001, "opCode_Emitter_SetPrimitivePoint", 8}, {8002, "opCode_Emitter_SetPrimitiveLine", 8}, {8003, "opCode_Emitter_SetPrimitiveCircle", 24},
    {8004, "opCode_Emitter_SetPrimitiveEllipse", 24}, {8005, "opCode_Emitter_SetPrimitiveFrame", 24}, {8006, "opCode_Emitter_SetPrimitiveCuboid", 24},
    {8007, "opCode_Emitter_SetPrimitiveSphere", 32}, {8008, "opCode_Emitter_SetPrimitiveEllipsoid", 40}, {8009, "opCode_Emitter_SetPrimitiveTube", 32},
    {8010, "opCode_Emitter_SetPrimitivePYR", 16}, {8011, "opCode_Emitter_SetPrimitiveSpin", 16}, {8012, "opCode_Emitter_SetPrimitiveOffset", 16},
    {8013, "opCode_Emitter_SetBasePYR", 16}, {8014, "opCode_Emitter_SetBaseSpin", 16}, {8015, "opCode_Emitter_SetDraw25D", 104},
    {8016, "opCode_Emitter_SetDrawPrimitive", 8}, {8017, "opCode_Emitter_Create", 152}, {8018, "opCode_Emitter_SetReleaseRate", 16},
    {8019, "opCode_Emitter_SetLifeTime", 16}, {8020, "opCode_Emitter_SetParticle", 16}, {8021, "opCode_Emitter_SetHitSfx", 264},
    {8022, "opCode_Emitter_SetHitFx", 16}, {8023, "opCode_Emitter_SetVelocityFromCentre", 24}, {8024, "opCode_Emitter_SetVelocitySpray", 120},
    {8025, "opCode_Emitter_SetJitter", 16}, {8026, "opCode_Emitter_SetDrawModel", 16}, {8027, "opCode_Emitter_SetScaleVariation", 16},
};

static_assert(sizeof(kOpCodeRecords) / sizeof(kOpCodeRecords[0]) == 79);

// The word before the table, which an unknown id reads (the last word of the tri hit function table, 0).
constexpr uint32_t kWordBeforeOpCodeRecords = 0;

// The box corners of bit `index` of the scenegraph: its bit unit's box.
const mlVec& BoxMin(const scenegraph::dbScenegraph_s* scenegraph, int32_t index) {
  return scenegraph->bitUnitList[index].boxMin;
}

const mlVec& BoxMax(const scenegraph::dbScenegraph_s* scenegraph, int32_t index) {
  return scenegraph->bitUnitList[index].boxMax;
}

}  // namespace

// dbScenegraphBitGetPivot(bit): the pivot of the bit, mlVecConstOrigin without one (proposed name).
const mlVec* dbScenegraphBitGetPivot(const avatar::dbOpCodeRunTime_s* bit) {
  if (bit != nullptr && (bit->flags & kBitHasPivot) != 0) {
    return &bit->wp;
  }
  return &kVecConstOrigin;
}
DETIP_NATIVE(sub_821FBBA0, dbScenegraphBitGetPivot);

// dbScenegraphBitGetRotation(bit): the rotation of the bit, zeroRot without one (proposed name).
const mlRot_s* dbScenegraphBitGetRotation(const avatar::dbOpCodeRunTime_s* bit) {
  if (bit != nullptr && (bit->flags & kBitHasRotation) != 0) {
    return &bit->pyr;
  }
  return &kZeroRot;
}
DETIP_NATIVE(sub_821FBBD0, dbScenegraphBitGetRotation);

// dbScenegraphBitGetScale(bit): the scale of the bit, 1 without one (proposed name).
float dbScenegraphBitGetScale(const avatar::dbOpCodeRunTime_s* bit) {
  if (bit != nullptr && (bit->flags & kBitHasScale) != 0) {
    return bit->scale;
  }
  return 1.0f;
}
DETIP_NATIVE(sub_821FBC00, dbScenegraphBitGetScale);

// dbScenegraphBitGetUserData(bit): the bit's user data when its flags have it, else null (proposed name).
const void* dbScenegraphBitGetUserData(const avatar::dbOpCodeRunTime_s* bit) {
  if (bit != nullptr && (bit->flags & kBitHasUserData) != 0) {
    return bit->userData;
  }
  return nullptr;
}
DETIP_NATIVE(sub_821FBC30, dbScenegraphBitGetUserData);

// dbScenegraphBitGetFlags(bit, mask): the flags of the bit in mask, 0 without a bit (proposed name).
uint32_t dbScenegraphBitGetFlags(const avatar::dbOpCodeRunTime_s* bit, uint32_t mask) {
  if (bit == nullptr) {
    return 0;
  }
  return bit->flags & mask;
}
DETIP_NATIVE(sub_821FBC58, dbScenegraphBitGetFlags);

// dbScenegraphGetColourDisplacementMappingTableName(id) (stage 1's proposed name): the third word of the entry for id
// of the table at 0x821096D0, which is the op code table: that word is the record size of op code id. An unknown id
// reads the word before the table, 0.
uint32_t dbScenegraphGetColourDisplacementMappingTableName(int32_t id) {
  for (const OpCodeRecord& record : kOpCodeRecords) {
    if (record.id == id) {
      return record.size;
    }
  }
  return kWordBeforeOpCodeRecords;
}
DETIP_NATIVE(sub_821FBC70, dbScenegraphGetColourDisplacementMappingTableName);

// dbScenegraphBitGetMinimumAxialWorldSpaceRadius(scenegraph, index, basisMtx): half the smallest extent of the box of
// the bit, moved by the matrix, along the world axes; at least 0.1.
float dbScenegraphBitGetMinimumAxialWorldSpaceRadius(const scenegraph::dbScenegraph_s* scenegraph, int32_t index, const mlMtx44* basisMtx) {
  const mlVec size = TransformPoint(BoxMax(scenegraph, index), *basisMtx) - TransformPoint(BoxMin(scenegraph, index), *basisMtx);
  const float smallest = std::min({std::fabs(size.x), std::fabs(size.y), std::fabs(size.z)});
  return std::max(kMinimumRadius, smallest * 0.5f);
}
DETIP_NATIVE(sub_821FBCC0, dbScenegraphBitGetMinimumAxialWorldSpaceRadius);

// dbScenegraphBitGetWorldSpaceRadius(scenegraph, index, basisMtx): half the diagonal of the box of the bit, moved by
// the matrix.
float dbScenegraphBitGetWorldSpaceRadius(const scenegraph::dbScenegraph_s* scenegraph, int32_t index, const mlMtx44* basisMtx) {
  return Distance(TransformPoint(BoxMin(scenegraph, index), *basisMtx), TransformPoint(BoxMax(scenegraph, index), *basisMtx)) * 0.5f;
}
DETIP_NATIVE(sub_821FBDE8, dbScenegraphBitGetWorldSpaceRadius);

}  // namespace detip::native::db
