// support_pinata_avatar_explode, native: an avatar that explodes into spinning bits and reforms: its modes, the
// particle effect it spawns, and the serialisers of its reform data.

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/fx/fx.h"
#include "game/ml/ml_serialise.h"
#include "game/scene/scene_misc.h"
#include "game/scenegraph/scenegraph.h"
#include "game/serialise/serialise.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_avatar_pending.h"
#include "game/support/support_pinata_avatar_support.h"
#include "math/math_trig.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"
#include "ml/ml_pitch_yaw.h"
#include "ml/ml_rot.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::support {

using namespace pinata_avatar;

namespace {

constexpr float kFloorRise = 20.0f;                                    // 0x8215C718
constexpr float kReformRise = 40.0f;                                   // 0x820E6E9C
constexpr float kAlphaRate = std::bit_cast<float>(0x3F333333u);        // 0x8204E438: 0.7 a second
constexpr float kAlphaFloor = std::bit_cast<float>(0x3ECCCCCDu);       // 0x820C9F6C: 0.4
constexpr float kSpeedScaleRate = std::bit_cast<float>(0x3E19999Au);   // 0x82161138: 0.15, also the spin all bits settle under
constexpr float kStepScale = std::bit_cast<float>(0x41366667u);        // 0x82161D14: 11.4
constexpr float kRiseRate = std::bit_cast<float>(0x40E00000u);         // 0x82161188: 7
constexpr float kYawRate = std::bit_cast<float>(0x3FC00000u);          // 0x820F5AA8: 1.5
constexpr float kSpinDamping = std::bit_cast<float>(0x3F75C28Fu);      // 0x82161D10: 0.96
constexpr float kFarAway = std::bit_cast<float>(0x461C4000u);          // 0x82161140: 10000
constexpr float kPullRate = std::bit_cast<float>(0x42180000u);         // 0x82161790: 38
constexpr float kSpinRadius = std::bit_cast<float>(0x41400000u);       // 0x821613F4: 12, also the distance a bit is pulled from
constexpr float kDistanceRate = std::bit_cast<float>(0x41A00000u);     // 0x8215C718: 20
constexpr float kTumbleRate = std::bit_cast<float>(0x40000000u);       // 0x820E6F80: 2
constexpr float kTumbleScale = std::bit_cast<float>(0x3CCCCCCDu);      // 0x82161C3C: 0.025
constexpr float kBobHeight = std::bit_cast<float>(0x41000000u);        // 0x82152408: 8
constexpr float kBobRate = std::bit_cast<float>(0x40400000u);          // 0x8212B3DC: 3
constexpr double kTwoPiDouble = std::bit_cast<double>(0x401921FB60000000ull);  // 0x821612B0: 2pi as a double
constexpr float kSpeedRate = std::bit_cast<float>(0x3F666666u);        // 0x82048198: 0.9

// The effect the vanish plays ("reconstructpiecesreformed", 0x8213D794, a game asset reference) and the runtime flags
// and emitter flag of a spawned effect.
constexpr const char* kVanishEffectRef = "reconstructpiecesreformed";
constexpr uint32_t kRunTimeWp = 1;
constexpr uint32_t kRunTimeWpAndScale = 65;
constexpr uint32_t kEmitterSpawned = 8;

// The node types of the reform's structures in a save.
constexpr uint32_t kNodeExplode = 9058;
constexpr uint32_t kNodeSpinBit = static_cast<uint32_t>(-19461);

// One turn's fraction of `turns` back to an angle, in double as the original (fctid, fcfid, frsp, fsub, fmul).
float WrapTurn(float turns) {
  const double whole = static_cast<double>(static_cast<float>(ml::ConvertToInt64(turns)));
  return static_cast<float>((static_cast<double>(turns) - whole) * kTwoPiDouble);
}

// The joint matrices of the model's pose the bits update against (the model's pose in the active scene's buffer),
// null for a pose without them.
ml::mlMtx44* PoseMatrices(model::modelInst_s* model) {
  anim::animPose_s* pose = gl::glModelGetPose(model);
  return pose->noMtxBuffer == 0 ? reinterpret_cast<ml::mlMtx44*>(pose + 1) : nullptr;
}

// The avatar's draw alpha lowered to alpha.
void LowerJuiceAlpha(avatar::avatarInst_s* avatar, float alpha) {
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(avatar);
  if (juice != nullptr && alpha < juice->colour.alpha) {
    juice->colour.alpha = alpha;
  }
}

// The vanish (meSetMode 3, inlined): the avatar's vanish effect spawned at its position, once.
void Vanish(supportPinataAvatarExplodeReform_s* reform) {
  if (reform->reformMode == kReformModeVanish) {
    return;
  }
  avatar::avatarInst_s* avatar = reform->explode.ownerAvatar.get();
  reform->reformMode = kReformModeVanish;
  ml::mlVec pos;
  char aid[128];
  avatar::avatarPosGet(avatar, &pos);
  game::gameAssetRefGetAidString(kVanishEffectRef, aid);
  meSpawnParticleEffect(reform, aid, &pos);
}

// The state of the fall's bits: the farthest a settled bit was from its rest (10000 once any bit is still pulled in)
// and the largest spin left on any settled bit.
struct FallProgress {
  float farthest;
  float largestSpin;
};

// The matrices of the avatar from before the fall's rebuild.
struct SavedBasis {
  ml::mlMtx44 basis;
  ml::mlMtx44 invBasis;
};

// The fall, one bit: its rest position under the rebuilt basis; a bit out of range more than 12 away is pulled in by
// the speed scale, one in range moves toward its rest by at most maxStep and its spin slows.
void FallBit(supportPinataAvatarExplodeReform_s* reform, avatar::avatarInst_s* avatar, scenegraph::scenegraphInst_s* scenegraph, int32_t index, float dt, float maxStep, const SavedBasis& saved, ml::mlMtx44* poseMatrices, FallProgress& progress) {
  const ml::mlVec rest = TransformPoint(scenegraph->sg->bitUnitList[index].position, avatar->_mtx.basis);
  ml::mlVec current;
  scenegraph::scenegraphInstGetBitPositionWorldSpace(scenegraph, index, &saved.basis, &current);
  supportPinataAvatarExplodeSpinBitData_s& spin = reform->spinBitData[index];
  const ml::mlVec delta = rest - current;
  const uint32_t inRange = spin.inReformRange;
  const float distance = Length(delta);
  if (inRange == 0 && distance > kSpinRadius) {
    const float pull = reform->reformSpeedScale / distance;
    const float scale = pull * dt * kPullRate;
    current += delta * scale;
    // Retail quirk: this passes the rebuilt inverse basis, where the settled bits below take the one from before.
    scenegraph::scenegraphInstSetBitPositionWorldSpace(scenegraph, index, &avatar->_mtx.invBasis, &current);
    progress.farthest = kFarAway;
  } else {
    const float gap = progress.farthest - distance;
    spin.inReformRange = 1;
    progress.farthest = gap >= 0.0f ? progress.farthest : distance;
    const ml::mlVec* target = &rest;
    if (!(distance < maxStep)) {
      const float scale = maxStep / distance;
      current += delta * scale;
      target = &current;
    }
    scenegraph::scenegraphInstSetBitPositionWorldSpace(scenegraph, index, &saved.invBasis, target);
    ml::mlRot_s& rot = scenegraph->bitParams[index].pyr;
    const float x = rot.p * kSpinDamping;
    const float y = rot.y * kSpinDamping;
    const float z = rot.r * kSpinDamping;
    rot = {x, y, z};
    const float largestX = std::max(progress.largestSpin, std::fabs(x));
    const float largestY = std::max(largestX, std::fabs(y));
    progress.largestSpin = std::max(largestY, std::fabs(z));
  }
  scenegraph::scenegraphInstUpdateBit(scenegraph, index, poseMatrices);
}

// The fall (mode 2): until the safety timeout runs out, the alpha rises to 1, the avatar sinks to the reform height
// while it turns, and each bit is pulled back to its rest; once all are home and barely spinning, the avatar vanishes.
int32_t ReformFall(supportPinataAvatarExplodeReform_s* reform, avatar::avatarInst_s* avatar, float dt, ml::mlMtx44* poseMatrices) {
  FallProgress progress{0.0f, 0.0f};
  if (HasBits(reform->safetyTimeout)) {
    if (CountDown(&reform->safetyTimeout, dt)) {
      Vanish(reform);
      return 0;
    }
  }
  const float raised = reform->alpha + dt * kAlphaRate;
  const float alpha = std::min(1.0f, raised);
  reform->alpha = alpha;
  LowerJuiceAlpha(avatar, alpha);
  const float speedScale = reform->reformSpeedScale;
  const float scaled = speedScale * dt;
  reform->reformSpeedScale = speedScale + dt * kSpeedScaleRate;
  scenegraph::scenegraphInst_s* scenegraph = gl::glModelGetScenegraphInst(avatar->_model.draw.get());
  const float maxStep = scaled * kStepScale;

  ml::mlVec pos;
  avatar::avatarPosGet(avatar, &pos);
  const float lowered = pos.y - dt * kRiseRate;
  pos.y = lowered;
  const float floor = reform->targetHeight;
  if (lowered < floor) {
    pos.y = floor;
  }
  avatar::avatarPosSet(avatar, &pos);
  ml::mlRot_s rot;
  avatar::avatarRotGetPYR(avatar, &rot);
  rot.y += dt * kYawRate;
  ml::mlRotWrap(&rot);
  avatar::avatarRotSetPYR(avatar, &rot);
  const SavedBasis saved = {avatar->_mtx.basis, avatar->_mtx.invBasis};
  avatar::avatarMtxBuild(avatar);

  for (int32_t index = 0; index < reform->numBits; ++index) {
    FallBit(reform, avatar, scenegraph, index, dt, maxStep, saved, poseMatrices, progress);
  }
  if (progress.farthest > maxStep || !(progress.largestSpin < kSpeedScaleRate)) {
    return 0;
  }
  Vanish(reform);
  return 0;
}

// The spin, one bit: after its delay it speeds up and tumbles with the avatar's rise; once at the reform height it
// bobs (8 up and down) about the height it reached, else it circles the centre at its yaw, moving out to 12 and up at
// its speed. Its place is set and the bit updated.
void SpinBit(supportPinataAvatarExplodeReform_s* reform, avatar::avatarInst_s* avatar, scenegraph::scenegraphInst_s* scenegraph, int32_t index, float dt, float risenY, ml::mlMtx44* poseMatrices) {
  supportPinataAvatarExplodeSpinBitData_s& spin = reform->spinBitData[index];
  const float delay = spin.delayTimer;
  if (!(delay > 0.0f)) {
    const float speed = spin.riseSpeed;
    const float tumble = risenY * kTumbleScale;
    const float faster = speed + dt * kSpeedRate;
    const float tumbleStep = tumble * dt;
    spin.riseSpeed = std::min(1.0f, faster);
    ml::mlRot_s& bitRot = scenegraph->bitParams[index].pyr;
    const float x = tumbleStep * kTumbleRate + bitRot.p;
    const float z = tumbleStep * kTumbleRate + bitRot.r;
    ml::mlRot_s rot{x, bitRot.y, z};
    ml::mlRotWrap(&rot);
    bitRot = rot;
  } else if (HasBits(spin.delayTimer)) {
    CountDown(&spin.delayTimer, avatar->_timer.secs);
  }

  ml::mlVec place;
  if (spin.reachedHeight != 0) {
    const float bob = WrapTurn((spin.floatSin + dt * kBobRate) * ml::kInverseTwoPi);
    spin.floatSin = bob;
    scenegraph::scenegraphInstGetBitPositionWorldSpace(scenegraph, index, &avatar->_mtx.basis, &place);
    const float sine = math::mathSin(bob);
    place.y = sine * kBobHeight + spin.moveHeight;
  } else {
    if (!(spin.delayTimer > 0.0f)) {
      const float step = dt * spin.riseSpeed;
      const float turned = spin.yaw + step * kBobRate;
      const float move = step * kDistanceRate;
      spin.yaw = WrapTurn(turned * ml::kInverseTwoPi);
      const float distance = spin.distance;
      const float toRadius = kSpinRadius - distance;
      const float gap = std::fabs(toRadius) - move;
      const float stepSize = gap >= 0.0f ? move : 0.0f;
      const float signedStep = toRadius >= 0.0f ? stepSize : -stepSize;
      const float moved = signedStep + distance;
      spin.distance = gap >= 0.0f ? moved : kSpinRadius;
      spin.height += dt * spin.riseSpeed * kRiseRate;
      if (!(spin.height < reform->targetHeight)) {
        spin.floatSin = 0.0f;
        spin.reachedHeight = 1;
        ml::mlVec reached;
        scenegraph::scenegraphInstGetBitPositionWorldSpace(scenegraph, index, &avatar->_mtx.basis, &reached);
        spin.moveHeight = reached.y;
      }
    }
    const float yaw = spin.yaw;
    const float sine = math::mathSin(yaw);
    const float cosine = math::mathCos(yaw);
    const float distance = spin.distance;
    place = {reform->spinCentre.x + distance * sine, spin.height, reform->spinCentre.z + distance * cosine};
  }
  scenegraph::scenegraphInstSetBitPositionWorldSpace(scenegraph, index, &avatar->_mtx.invBasis, &place);
  scenegraph::scenegraphInstUpdateBit(scenegraph, index, poseMatrices);
}

// The spin (mode 1): the alpha falls to 0.4, the avatar rises 40 once (its matrices and cylinder rebuilt), each bit
// spins, and once every bit arrived the fall starts (meSetMode 2, inlined).
int32_t ReformSpin(supportPinataAvatarExplodeReform_s* reform, avatar::avatarInst_s* avatar, float dt, ml::mlMtx44* poseMatrices) {
  scenegraph::scenegraphInst_s* scenegraph = gl::glModelGetScenegraphInst(avatar->_model.draw.get());
  ml::mlVec pos;
  avatar::avatarPosGet(avatar, &pos);
  const float faded = reform->alpha - dt * kAlphaRate;
  const float alpha = std::max(faded, kAlphaFloor);
  reform->alpha = alpha;
  LowerJuiceAlpha(avatar, alpha);
  const uint32_t startMove = reform->startMove;
  const float risen = reform->accumulatedRiseHeight + dt * kRiseRate;
  const float rise = std::min(kReformRise, risen);
  reform->accumulatedRiseHeight = rise;
  float risenY = 0.0f;
  if (startMove == 0 && !(rise < kReformRise)) {
    reform->startMove = 1;
    risenY = pos.y + kReformRise;
    pos.y = risenY;
    avatar::avatarPosSet(avatar, &pos);
    avatar::avatarMtxBuild(avatar);
    avatar::avatarExtentUpdateAnimatedCylinderFromVolumeMask(avatar, 0xFFFFFFFFu);
    avatar::avatarMtxBuild(avatar);
  } else {
    risenY = pos.y;
  }

  for (int32_t index = 0; index < reform->numBits; ++index) {
    SpinBit(reform, avatar, scenegraph, index, dt, risenY, poseMatrices);
  }

  if (reform->arrived == 0 || reform->reformMode == kReformModeFall) {
    return 0;
  }
  reform->reformMode = kReformModeFall;
  avatar::avatarInst_s* owner = reform->explode.ownerAvatar.get();
  avatar::avatarPosGet(owner, &pos);
  scene::sceneExtentGetSafeFloorPositionFromXZ(&owner->scene->extent, &pos);
  reform->safetyTimeout = kDistanceRate;
  reform->targetHeight = pos.y;
  return 0;
}

}  // namespace

// supportPinataAvatarExplode_meSetMode(reform, mode): the reform mode changed: the bits start spinning around the
// avatar (each given its angle, yaw, distance and height from the bit's position in the model, the centre raised 40),
// the reform falls to the safe floor below (20 above it), or the avatar vanishes in its effect.
void supportPinataAvatarExplode_meSetMode(supportPinataAvatarExplodeReform_s* reform, int32_t mode) {
  if (reform->reformMode == mode) {
    return;
  }
  avatar::avatarInst_s* avatar = reform->explode.ownerAvatar.get();
  reform->reformMode = mode;
  ml::mlVec pos;
  if (mode == kReformModeVanish) {
    char aid[128];
    avatar::avatarPosGet(avatar, &pos);
    game::gameAssetRefGetAidString(kVanishEffectRef, aid);
    meSpawnParticleEffect(reform, aid, &pos);
    return;
  }
  if (mode == kReformModeFall) {
    avatar::avatarPosGet(avatar, &pos);
    scene::sceneExtentGetSafeFloorPositionFromXZ(&avatar->scene->extent, &pos);
    reform->safetyTimeout = kFloorRise;
    reform->targetHeight = pos.y;
    return;
  }
  if (mode != kReformModeSpin) {
    return;
  }
  ml::mlVec& centre = reform->spinCentre;
  scenegraph::scenegraphInst_s* scenegraph = gl::glModelGetScenegraphInst(avatar->_model.draw.get());
  avatar::avatarPosGet(avatar, &centre);
  for (int32_t i = 0; i < reform->numBits; ++i) {
    supportPinataAvatarExplodeSpinBitData_s& bit = reform->spinBitData[i];
    ml::mlVec bitPos;
    scenegraph::scenegraphInstGetBitPositionWorldSpace(scenegraph, i, &avatar->_mtx.basis, &bitPos);
    const ml::mlVec offsetFromCentre = bitPos - centre;
    ml::mlVecGetYaw(&offsetFromCentre, &bit.yaw);
    bit.distance = LengthXZ(offsetFromCentre);
    bit.height = bitPos.y;
    const float yaw = bit.yaw;
    const float wrapped = yaw + ml::kTwoPi;
    const float halfWrapped = wrapped * 0.5f;
    bit.delayTimer = yaw >= 0.0f ? yaw * 0.5f : halfWrapped;
    bit.riseSpeed = 0.0f;
    bit.reachedHeight = 0;
    bit.inReformRange = 0;
  }
  reform->targetHeight = centre.y + kReformRise;
  reform->reformSpeedScale = 1.0f;
}
DETIP_NATIVE(sub_82562948, supportPinataAvatarExplode_meSetMode);

// meSpawnParticleEffect(reform, name, pos): the effect of an "aid_" name that exists in the database spawned at pos in
// the avatar's effects, scaled by the avatar's model scale and scale (at least 1), its emitter marked spawned (8). 1
// when spawned (or the effects had no emitter for it), 0 when the name is no effect.
uint32_t meSpawnParticleEffect(supportPinataAvatarExplodeReform_s* reform, const char* name, const ml::mlVec* pos) {
  if (!(name[0] == 'a' && name[1] == 'i' && name[2] == 'd' && name[3] == '_')) {
    return 0;
  }
  uint8_t aid[asset::kAidSize];
  asset::statsCommonGetStatsAidFromTag(name, aid);
  if (asset::assetDbExists(aid) == 0) {
    return 0;
  }
  avatar::avatarInst_s* avatar = reform->explode.ownerAvatar.get();
  avatar::dbOpCodeRunTime_s* params = avatar::avatarGetFxRunTime();
  fx::fxNextGenSceneWorkspace_s* effects = app::appSceneGetFxNextGen(avatar->scene.get());
  params->flags = kRunTimeWp;
  params->wp = *pos;
  const float scale = avatar->_model.scale.z * avatar->scale.z;
  params->flags = kRunTimeWpAndScale;
  params->scale = std::max(1.0f, scale);
  uint8_t effect[asset::kAidSize];
  asset::statsCommonGetStatsAidFromTag(name, effect);
  const int32_t handle = fx::fxNextGenSceneExecAsset(effects, effect, params);
  if (handle != -1) {
    fx::fxNextGenEmitter_s* emitter = effects->lists[(static_cast<uint32_t>(handle) >> 8) & 0xFFu]->slots[static_cast<uint32_t>(handle) & 0xFFu].get();
    emitter->flags |= kEmitterSpawned;
  }
  return 1;
}
DETIP_NATIVE(sub_82562B68, meSpawnParticleEffect);

// supportPinataAvatarExplodeSpinBitData_Serialise(stream, bit): a spin bit's floats and its two flags.
int32_t supportPinataAvatarExplodeSpinBitData_Serialise(serialise::serialiseStream_s* stream, supportPinataAvatarExplodeSpinBitData_s* bit) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(supportPinataAvatarExplodeSpinBitData_s));
  serialise::RWFloat(stream, &bit->delayTimer, "delayTimer");
  serialise::RWFloat(stream, &bit->yaw, "yaw");
  serialise::RWFloat(stream, &bit->distance, "distance");
  serialise::RWFloat(stream, &bit->height, "height");
  serialise::RWBool(stream, &bit->reachedHeight, "reachedHeight");
  serialise::RWFloat(stream, &bit->floatSin, "floatSin");
  serialise::RWFloat(stream, &bit->moveHeight, "moveHeight");
  serialise::RWFloat(stream, &bit->riseSpeed, "riseSpeed");
  serialise::RWBool(stream, &bit->inReformRange, "inReformRange");
  return 1;
}
DETIP_NATIVE(sub_82562C78, supportPinataAvatarExplodeSpinBitData_Serialise);

// supportPinataAvatarExplodeReform_Serialise(stream, reform): the explosion, the spin bits (serialised as a loop when
// there is an array), the mode (its result not kept), the centre and the reform's floats and flags.
int32_t supportPinataAvatarExplodeReform_Serialise(serialise::serialiseStream_s* stream, supportPinataAvatarExplodeReform_s* reform) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(supportPinataAvatarExplodeReform_s));
  serialise::RWStructure(stream, &reform->explode, "explode", kNodeExplode, 1, &supportAvatarExplode_Serialise);
  serialise::RWInt(stream, &reform->numBits, "numBits");
  if (reform->spinBitData != nullptr) {
    serialise::serialiseStreamSetIsSerialisingLoop(stream, 1);
    for (int32_t i = 0; i < reform->numBits; ++i) {
      serialise::RWStructure(stream, &reform->spinBitData[i], "spinBitData", kNodeSpinBit, 1, &supportPinataAvatarExplodeSpinBitData_Serialise);
    }
    serialise::serialiseStreamSetIsSerialisingLoop(stream, 0);
  }
  serialise::RWIntLeaveSuccess(stream, &reform->reformMode, "reformMode");
  serialise::RWStructure(stream, &reform->spinCentre, "spinCentre", ml::kTypeIdVec, 1, &ml::mlVec_Serialise);
  serialise::RWFloat(stream, &reform->targetHeight, "targetHeight");
  serialise::RWFloat(stream, &reform->alpha, "alpha");
  serialise::RWBool(stream, &reform->allPiecesMoving, "allPiecesMoving");
  serialise::RWFloat(stream, &reform->accumulatedRiseHeight, "accumulatedRiseHeight");
  serialise::RWBool(stream, &reform->startMove, "startMove");
  serialise::RWBool(stream, &reform->arrived, "arrived");
  serialise::RWFloat(stream, &reform->reformSpeedScale, "reformSpeedScale");
  serialise::RWFloat(stream, &reform->safetyTimeout, "safetyTimeout");
  return 1;
}
DETIP_NATIVE(sub_82562F80, supportPinataAvatarExplodeReform_Serialise);

// supportPinataAvatarExplodeReformTick(reform): a tick of the reform: while exploding (mode 0) the explosion ticks and
// the spin starts when it is done; then the spin, the fall and the vanish. 1 once vanished, else 0.
int32_t supportPinataAvatarExplodeReformTick(supportPinataAvatarExplodeReform_s* reform) {
  avatar::avatarInst_s* avatar = reform->explode.ownerAvatar.get();
  ml::mlMtx44* poseMatrices = PoseMatrices(avatar->_model.draw.get());
  const int32_t mode = reform->reformMode;
  if (mode == kReformModeExplode) {
    if (supportAvatarExplodeTick(&reform->explode, 0) != 0) {
      supportPinataAvatarExplode_meSetMode(reform, kReformModeSpin);
    }
    return 0;
  }
  const float dt = avatar->_timer.secs;
  switch (mode) {
    case kReformModeSpin:
      return ReformSpin(reform, avatar, dt, poseMatrices);
    case kReformModeFall:
      return ReformFall(reform, avatar, dt, poseMatrices);
    case kReformModeVanish:
      return 1;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_82562010, supportPinataAvatarExplodeReformTick);

}  // namespace detip::native::support
