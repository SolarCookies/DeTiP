// support_avatar_explode, native: an avatar broken into its scene graph bits (a smashed pinata or prop): the bits'
// matrices handed to the scene graph, the release, the serialised state and the explode's tick (bursting, settled and
// fading out), the creation of the bits (each thrown off with a random velocity) and each bit's tick.
//
// The bits are the model's scenegraph instance's bit parameters: each one's velocity, its position in model space, its
// parent joint (originalJoint), its spin (pyr) and whether it has landed (isAtRest).

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/audio/audio.h"
#include "game/avatar/avatar.h"
#include "game/db/db.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/fx/fx.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/hit/hit_types.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/scene/scene_access.h"
#include "game/scene/scene_obj.h"
#include "game/scenegraph/scenegraph.h"
#include "game/scenegraph/scenegraph_types.h"
#include "game/serialise/serialise.h"
#include "game/support/support_avatar/support_avatar.h"
#include "game/support/support_avatar/support_avatar_pending.h"
#include "game/support/support_avatar/support_avatar_support.h"
#include "ml/ml_fpu.h"
#include "ml/ml_mtx.h"
#include "ml/ml_vec_b3.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::support {

using namespace avatar_support;

namespace {

namespace fpu = ml::fpu;

constexpr float kNone = 0.0f;                                     // 0x8215C724
constexpr float kFull = 1.0f;                                     // 0x8215C734
constexpr float kAlphaScale = std::bit_cast<float>(0x437F0000u);  // 0x82161110: 255

// The flag bits of the model's byte at +219 the explode sets (the top two mark it exploded; the low six are kept).
constexpr uint8_t kExplodedFlagsKept = 0x3F;
constexpr uint8_t kExplodedFlag = 0x40;

// The joint matrices of a pose (its header first), null when the pose has none to update against (its noMtxBuffer).
ml::mlMtx44* PoseMatrices(anim::animPose_s* pose) {
  return pose->noMtxBuffer == 0 ? reinterpret_cast<ml::mlMtx44*>(pose + 1) : nullptr;
}

// meUpdateBits(explode): every bit of the owner's scene graph given its matrix from the pose of the render buffer being
// filled, unless that pose has no matrices.
void meUpdateBits(supportAvatarExplode_s* explode) {
  model::modelInst_s* model = explode->ownerAvatar->_model.draw;
  scenegraph::scenegraphInst_s* scenegraph = gl::glModelGetScenegraphInst(model);
  ml::mlMtx44* matrices = PoseMatrices(gl::glModelGetPose(model));
  if (matrices == nullptr) {
    return;
  }
  for (int32_t bit = 0; bit < explode->numBits; ++bit) {
    scenegraph::scenegraphInstUpdateBit(scenegraph, bit, matrices);
  }
}
DETIP_NATIVE(sub_82288E78, meUpdateBits);

}  // namespace

// supportAvatarExplodeRelease(explode): the owner's model no longer marked exploded and the bits' state freed.
void supportAvatarExplodeRelease(supportAvatarExplode_s* explode) {
  avatar::avatarInst_s* owner = explode->ownerAvatar;
  if (owner == nullptr) {
    return;
  }
  model::modelInst_s* model = owner->_model.draw;
  if (model != nullptr) {
    uint8_t* flags = gl::glModelGetExplodeFlags(model);
    *flags = static_cast<uint8_t>(*flags & kExplodedFlagsKept);
  }
  if (explode->bitInfo != nullptr) {
    gl::glMemFree(explode->bitInfo.get());
    explode->bitInfo = nullptr;
  }
}
DETIP_NATIVE(sub_82288670, supportAvatarExplodeRelease);

// supportAvatarExplode_BitInfo_Serialise(stream, bit): whether the bit is in water and its radius. Returns 1.
int32_t supportAvatarExplode_BitInfo_Serialise(serialise::serialiseStream_s* stream, supportAvatarExplode_BitInfo_s* bit) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(supportAvatarExplode_BitInfo_s));
  serialise::RWBool(stream, &bit->inWater, "inWater");
  serialise::RWFloat(stream, &bit->radius, "radius");
  return 1;
}
DETIP_NATIVE(sub_82288F28, supportAvatarExplode_BitInfo_Serialise);

namespace {

// The node types of the explode's structures in a save: an assetId_s and a bit's info.
constexpr uint32_t kNodeAssetId = 1002;
constexpr uint32_t kNodeBitInfo = 9059;

// An assetId_s saved as a registered structure (the guest's serialiseStructure with assetId_Serialise): a failed begin
// or end clears it on a read and fails the stream.
void SerialiseAid(serialise::serialiseStream_s* stream, uint8_t* aid, const char* name) {
  if (serialise::serialiseStreamRW_BeginStructureX(stream, aid, name, kNodeAssetId, 1) != 0) {
    audio::assetId_Serialise(stream, aid);
    if (serialise::serialiseStreamRW_EndStructureX2(stream) != 0) {
      return;
    }
  }
  serialise::serialiseStreamRW_Failed(stream, aid, avatar::kAidSize);
}

}  // namespace

// supportAvatarExplode_Serialise(stream, explode): the owner, the splash asset, the bits (allocated when read, saved as
// a loop) and the timings; the mode's result is not kept as the stream's. Returns 1.
int32_t supportAvatarExplode_Serialise(serialise::serialiseStream_s* stream, supportAvatarExplode_s* explode) {
  const bool reading = stream->streamType == serialise::kStreamRead;
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(supportAvatarExplode_s));
  serialise::RWPointer(stream, &explode->ownerAvatar, "ownerAvatar");
  SerialiseAid(stream, explode->splashAid, "splashAid");
  serialise::RWInt(stream, &explode->numBits, "numBits");
  if (reading && explode->numBits != 0) {
    const uint32_t bytes = static_cast<uint32_t>(explode->numBits) * static_cast<uint32_t>(sizeof(supportAvatarExplode_BitInfo_s));
    explode->bitInfo = static_cast<supportAvatarExplode_BitInfo_s*>(gl::glMemAllocCleared(bytes));
  }
  if (explode->bitInfo != nullptr) {
    serialise::serialiseStreamSetIsSerialisingLoop(stream, 1);
    for (int32_t index = 0; index < explode->numBits; ++index) {
      serialise::RWStructure(stream, &explode->bitInfo[index], "bitInfo", kNodeBitInfo, 1, &supportAvatarExplode_BitInfo_Serialise);
    }
    serialise::serialiseStreamSetIsSerialisingLoop(stream, 0);
  }
  serialise::RWIntLeaveSuccess(stream, &explode->mode, "mode");
  serialise::RWFloat(stream, &explode->initialGrayscaleRemappingValue, "initialGrayscaleRemappingValue");
  serialise::RWFloat(stream, &explode->particleEffectScale, "particleEffectScale");
  serialise::RWFloat(stream, &explode->lifetime, "lifetime");
  serialise::RWFloat(stream, &explode->fadetime, "fadetime");
  serialise::RWFloat(stream, &explode->fullfadetime, "fullfadetime");
  serialise::RWBool(stream, &explode->pauseLifetime, "pauseLifetime");
  serialise::RWInt(stream, &explode->splashesCreated, "splashesCreated");
  return 1;
}
DETIP_NATIVE(sub_82289018, supportAvatarExplode_Serialise);

namespace {

// What meTickBits reads besides the explode's own fields.
constexpr float kFramesPerSecond = std::bit_cast<float>(0x42F00000u);  // 0x821613FC: 120, the tick time in frames
constexpr float kWaterLevel = std::bit_cast<float>(0xC0400000u);       // 0x821611BC: -3
constexpr float kGravity = std::bit_cast<float>(0x3B449BA6u);          // 0x82161D0C: 0.003 a frame
constexpr float kFloorLevel = std::bit_cast<float>(0xC1A00000u);       // 0x82161780: -20
constexpr float kBounce = std::bit_cast<float>(0x40000000u);           // 0x820E6F80: 2
constexpr float kBounceKeep = std::bit_cast<float>(0x3F000000u);       // 0x820CC70C: 0.5
constexpr float kWaterDrag = std::bit_cast<float>(0x3E4CCCCDu);        // 0x820C92DC: 0.2
constexpr float kSpinScale = std::bit_cast<float>(0x3ECCCCCDu);        // 0x820C9F6C: 0.4
constexpr ml::mlVec kZeroVector = {0.0f, 0.0f, 0.0f};                  // 0x820EB760

// The hit test a bit flies through: surface mask 12, ignoring the 0x10000 surfaces.
constexpr uint32_t kHitTestMask = 12;
constexpr uint32_t kHitTestIgnore = 0x10000;

// The splash: at most two an explode, started with a position and a scale.
constexpr int32_t kMaxSplashes = 2;
constexpr uint32_t kSplashRunTimeFlags = avatar::kRunTimeHasWp | avatar::kRunTimeHasScale;

bool HasAid(const uint8_t* aid) {
  static constexpr uint8_t kEmpty[avatar::kAidSize] = {};
  return std::memcmp(aid, kEmpty, sizeof(kEmpty)) != 0;
}

// The sum of the normals of the first hit result of every object the hit test touched.
ml::mlVec SumOfHitNormals(const scene::sceneObjHitWorkspace_s* lock) {
  ml::mlVec normal = {kNone, kNone, kNone};
  const int32_t count = lock->numContacts;
  for (int32_t index = 0; index < count; ++index) {
    const auto* result = reinterpret_cast<const hit::HitResult_s*>(lock->contacts[index].hitResultList->base.get());
    normal += result->normal;
  }
  return normal;
}

// meTickBits(owner, scenegraph, bit, bitInfo, splashAid, splashes, effectScale, radius): one bit of an explode flown for
// a tick: moved by its velocity, bounced off what it hits (half its speed kept; at rest it has landed), slowed when it
// falls into the water (with a splash, at most two an explode), pulled down by gravity, spun, and stopped at the floor.
// Returns 1 for a bit that has landed or whose pose has no matrices, else 0. (The original also takes two words it
// never reads.)
uint32_t meTickBits(avatar::avatarInst_s* owner, scenegraph::scenegraphInst_s* scenegraph, int32_t bit, supportAvatarExplode_BitInfo_s* bitInfo, const uint8_t* splashAid, int32_t* splashes, float effectScale, float radius) {
  const float frames = owner->_timer.secs * kFramesPerSecond;
  uint32_t landed = 0;
  ml::mlMtx44* bitMatrices = PoseMatrices(gl::glModelGetPose(owner->_model.draw));
  if (bitMatrices == nullptr) {
    return 1;
  }
  scenegraph::scenegraphInstBitParams_s* params = &scenegraph->bitParams[bit];
  if (params->isAtRest != 0) {
    scenegraph::scenegraphInstUpdateBit(scenegraph, bit, bitMatrices);
    return 1;
  }
  ml::mlVec from;
  scenegraph::scenegraphInstGetBitPositionWorldSpace(scenegraph, bit, &owner->_mtx.basis, &from);
  params = &scenegraph->bitParams[bit];
  ml::mlVec to = from + params->velocity * frames;
  const float spinX = params->pyr.p;
  const float spinY = params->pyr.y;
  const float spinZ = params->pyr.r;
  scene::sceneObjHitWorkspace_s* lock = scene::sceneObjHitLock(&owner->scene->objhit);
  ml::mlVec speed = params->velocity;
  const int32_t hit = scene::sceneObjHitTestMovingSphere(lock, &from, &to, radius, kHitTestMask, kHitTestIgnore);
  if (hit != 0) {
    // The velocity reflected off the sum of the surfaces' normals, half of it kept.
    const ml::mlVec normal = SumOfHitNormals(lock);
    const float along = (-speed.z * normal.z - speed.y * normal.y - speed.x * normal.x) * kBounce;
    ml::mlVec bounce;
    speed = (normal * along + speed) * kBounceKeep;
    bounce = speed;
    if (ml::mlVecIsNearlyEqual(&bounce, &kZeroVector, 0.1f)) {
      landed = 1;
      speed.x = kNone;
      speed.y = kNone;
      speed.z = kNone;
    }
  } else if (bitInfo->inWater == 0) {
    // Into the water this tick: slowed, and a splash for a big enough bit.
    if (from.y > kWaterLevel && !(to.y > kWaterLevel)) {
      bitInfo->inWater = 1;
      speed *= kWaterDrag;
      if (*splashes < kMaxSplashes && HasAid(splashAid)) {
        fx::fxNextGenSceneWorkspace_s* effects = app::appSceneGetFxNextGen(owner->scene.get());
        const float size = (effectScale * radius) * 0.1f;
        if (!(size < 0.1f)) {
          avatar::dbOpCodeRunTime_s* runTime = avatar::avatarGetFxRunTime();
          runTime->flags = kSplashRunTimeFlags;
          runTime->wp = {to.x, kWaterLevel, to.z};
          runTime->scale = size;
          const int32_t handle = fx::fxNextGenSceneExecAsset(effects, splashAid, runTime);
          if (handle != -1) {
            FlagEmitterDeleteWhenDone(effects, handle);
          }
          ++*splashes;
        }
      }
    }
  }
  float gravity = frames * kGravity;
  if (bitInfo->inWater != 0) {
    gravity *= kWaterDrag;
  }
  if (to.y < kFloorLevel) {
    to.y = kFloorLevel;
    landed = 1;
  }
  params = &scenegraph->bitParams[bit];
  const float spunX = spinX + speed.x * frames * kSpinScale;
  const float spunZ = spinZ + speed.z * frames * kSpinScale;
  params->pyr = {spunX, spinY, spunZ};
  const float fallen = speed.y - gravity;
  params->velocity = {speed.x, fallen, speed.z};
  scenegraph::scenegraphInstSetBitPositionWorldSpace(scenegraph, bit, &owner->_mtx.invBasis, &to);
  scenegraph::scenegraphInstUpdateBit(scenegraph, bit, bitMatrices);
  scene::sceneObjHitUnlock(lock);
  scenegraph->bitParams[bit].isAtRest = static_cast<int32_t>(landed);
  return landed;
}
DETIP_NATIVE(sub_82288990, meTickBits);

// A timer counted down by the tick's time, never below zero (fsel: a NaN stays as it is).
float CountDownToZero(float timer, float tickTime) {
  const float left = timer - tickTime;
  return std::max(left, kNone);
}

// The bits of a float as the original tests them: a timer whose word is 0 is not stepped (a -0.0 is).
bool HasBits(float value) {
  return std::bit_cast<uint32_t>(value) != 0;
}

// The bits flown for a tick: the pose's matrices given to the model's scene graph, and every bit ticked; once all of
// them have landed the explode settles. Returns 0. (The original asks for the pose before testing the model; a missing
// model reads guest low memory there and is not followed natively.)
uint32_t TickBurst(supportAvatarExplode_s* explode) {
  avatar::avatarInst_s* owner = explode->ownerAvatar;
  model::modelInst_s* model = owner->_model.draw;
  if (model == nullptr) {
    return 0;
  }
  scenegraph::scenegraphInst_s* scenegraph = gl::glModelGetScenegraphInst(model);
  anim::animPose_s* pose = gl::glModelGetPose(model);
  if (pose != nullptr) {
    scenegraph->posePtr = PoseMatrices(pose);
  }
  if (scenegraph == nullptr) {
    return 0;
  }
  uint32_t landed = 1;
  const int32_t count = explode->numBits;
  if (count > 0) {
    for (int32_t index = 0; index < count; ++index) {
      supportAvatarExplode_BitInfo_s* bit = &explode->bitInfo[index];
      landed &= meTickBits(explode->ownerAvatar, scenegraph, index, bit, explode->splashAid, &explode->splashesCreated, explode->particleEffectScale, bit->radius);
    }
    if (landed == 0) {
      return 0;
    }
  }
  // The original asks for the owner's position here and does nothing with it.
  ml::mlVec unused;
  avatar::avatarPosGet(explode->ownerAvatar, &unused);
  if (explode->mode != kExplodeSettled) {
    explode->mode = kExplodeSettled;
    explode->pauseLifetime = 0;
  }
  return 0;
}

// The fade of a tick: the lifetime counted down (unless paused), then the fade time (the owner removed once it runs
// out), and the owner's alpha set from what is left of the full fade. Returns 0.
uint32_t TickFade(supportAvatarExplode_s* explode) {
  meUpdateBits(explode);
  if (explode->lifetime > kNone || explode->pauseLifetime != 0) {
    // The lifetime's bits, not its value, say whether it is still running (a negative zero counts).
    if (explode->pauseLifetime == 0 && HasBits(explode->lifetime)) {
      explode->lifetime = CountDownToZero(explode->lifetime, explode->ownerAvatar->_timer.secs);
    }
  } else if (HasBits(explode->fadetime)) {
    const float fade = CountDownToZero(explode->fadetime, explode->ownerAvatar->_timer.secs);
    explode->fadetime = fade;
    if (fade == kNone) {
      scene::sceneAvatarRemoveInstX(explode->ownerAvatar);
    }
  }
  if (explode->lifetime > kNone) {
    return 0;
  }
  float share = kFull;
  const float full = explode->fullfadetime;
  if (full != kNone) {
    const float left = (explode->fadetime - full) / -full;
    if (!(left > kFull)) {
      if (left < kNone || !(left > kNone)) {
        return 0;
      }
      share = left;
    }
  }
  const int32_t opacity = fpu::ConvertToInt32TowardZero(static_cast<double>(share * kAlphaScale));
  int32_t alpha = 255 - opacity;
  if (alpha < 0) {
    alpha = 0;
  } else if (alpha > 255) {
    alpha = 255;
  }
  explode->ownerAvatar->_draw.colour.a = static_cast<uint8_t>(alpha);
  return 0;
}

}  // namespace

// supportAvatarExplodeTick(explode, settle): the explode's tick by mode: bursting flies the bits, settled updates them
// (and with settle starts the fade), fading counts the times down and fades the owner out. Returns 1 without an owner
// or while settled without settle, else 0.
uint32_t supportAvatarExplodeTick(supportAvatarExplode_s* explode, uint32_t a) {
  if (explode->ownerAvatar == nullptr) {
    return 1;
  }
  const uint32_t mode = static_cast<uint32_t>(explode->mode);
  if (mode == kExplodeBursting) {
    return TickBurst(explode);
  }
  if (mode == kExplodeSettled) {
    meUpdateBits(explode);
    if (a == 0) {
      return 1;
    }
    if (explode->mode != kExplodeFading) {
      explode->mode = kExplodeFading;
    }
    return 0;
  }
  if (mode >= 3) {
    return 0;
  }
  return TickFade(explode);
}
DETIP_NATIVE(sub_822886D8, supportAvatarExplodeTick);

namespace {

constexpr float kInitHalf = std::bit_cast<float>(0x3F000000u);  // 0x820CC70C
constexpr float kSpreadXZ = std::bit_cast<float>(0x3E4CCCCDu);  // 0x820C92DC: 0.2
constexpr float kSpreadY = std::bit_cast<float>(0x3ECCCCCDu);   // 0x820C9F6C: 0.4
constexpr ml::mlVec kAxisZ = {0.0f, 0.0f, 1.0f};               // 0x820EB790, the direction of a zero throw

// The diggable surface object's class (objDefId_e).
constexpr uint32_t kDiggableSurfaceControl = 23;

// The diggable surface of a garden: its scene's diggable surface control, when that is one (class 23); null otherwise.
diggablesurface::diggablesurfaceInst_s* GardenSurface(const garden::gardenMain_s* garden) {
  const avatar::avatarInst_s* control = scene::sceneMainGetDiggableSurfaceAvatar(garden::gardenMainGetScene(garden));
  if (control == nullptr || control->objectInstance.defId != kDiggableSurfaceControl) {
    return nullptr;
  }
  return avatar::avatarInstGetDiggableSurface(control);
}

// The calling thread's random seed stepped once: the float in [1, 2) its low 23 bits make.
float NextRandomOneToTwo() {
  return ml::mlRndInstStepOneToTwo(ml::mlRndGetGlobalPtr());
}

}  // namespace

// supportAvatarExplodeInit(explode, scene, owner, pauseLifetime, fadetime, lifetime, effectScale, minSpeed, maxSpeed):
// the owner's model broken into its bits: in a scene with a garden, each bit's radius kept, its position moved into the
// world (lifted onto the garden's surface) and thrown off in a random direction (upwards, more so for a lifted bit) at a
// random speed between the two; then the timings and the water splash asset. (The original also takes three words it
// never reads.)
void supportAvatarExplodeInit(supportAvatarExplode_s* explode, app::appScene_s* scene, avatar::avatarInst_s* owner, uint32_t pauseLifetime, float fadetime, float lifetime, float effectScale, float minSpeed, float maxSpeed) {
  model::modelInst_s* model = owner->_model.draw;
  if (model != nullptr) {
    scenegraph::scenegraphInst_s* scenegraph = gl::glModelGetScenegraphInst(model);
    uint8_t* flags = gl::glModelGetExplodeFlags(model);
    *flags = static_cast<uint8_t>((*flags & kExplodedFlagsKept) | kExplodedFlag);
    const int32_t numBits = scenegraph->bitParamsSize;
    explode->numBits = numBits;
    explode->bitInfo = static_cast<supportAvatarExplode_BitInfo_s*>(gl::glMemAllocCleared(static_cast<uint32_t>(numBits) * static_cast<uint32_t>(sizeof(supportAvatarExplode_BitInfo_s))));
    scenegraph->isExploding = 1;
    scenegraph->useLodDistanceOverride = 1;
    scenegraph->lodDistanceOverride = kFull;
    ml::mlMtx44* matrices = nullptr;
    anim::animPose_s* pose = gl::glModelGetPose(model);
    if (pose != nullptr) {
      matrices = PoseMatrices(pose);
      scenegraph->posePtr = matrices;
    }
    const garden::gardenMain_s* garden = app::appSceneGetGarden(scene);
    if (garden != nullptr) {
      diggablesurface::diggablesurfaceInst_s* surface = GardenSurface(garden);
      if (explode->numBits > 0) {
        const float speedRange = maxSpeed - minSpeed;
        for (int32_t index = 0; index < explode->numBits; ++index) {
          float groundHeight = kNone;
          const float radius = db::dbScenegraphBitGetMinimumAxialWorldSpaceRadius(scenegraph->sg, index, &owner->_mtx.basis);
          explode->bitInfo[index].radius = radius;
          scenegraph::scenegraphInstBitParams_s* params = &scenegraph->bitParams[index];
          ml::mlVec position = params->positionMS;
          const int32_t parent = params->originalJoint;
          if (parent >= 0) {
            ml::mlMtxMultVec(&matrices[parent], &position, &position);
          }
          if (surface != nullptr) {
            groundHeight = diggablesurface::diggablesurfaceInstGetSurfaceHeightFromWorldPosition(surface, &position);
          }
          // A bit below the surface (by its radius, plus half a unit) is lifted onto it and thrown up harder.
          const float y = position.y;
          float lift = kNone;
          const float below = ((explode->bitInfo[index].radius - y) + groundHeight) + kInitHalf;
          if (below > kNone) {
            position.y = y + below;
            lift = kInitHalf;
          }
          params = &scenegraph->bitParams[index];
          params->positionMS = position;
          ml::mlVec throwDirection;
          const float randomZ = NextRandomOneToTwo();
          const float randomY = NextRandomOneToTwo();
          const float y0 = lift + (randomY - kFull) * kSpreadY;
          const float randomX = NextRandomOneToTwo();
          throwDirection.x = (randomX - kFull) * kSpreadXZ - 0.1f;
          throwDirection.y = y0 + 0.1f;
          throwDirection.z = (randomZ - kFull) * kSpreadXZ - 0.1f;
          ml::mlVecNormalizeOr(&throwDirection, &throwDirection, &kAxisZ);
          const float randomSpeed = NextRandomOneToTwo();
          params = &scenegraph->bitParams[index];
          const float speed = minSpeed + (randomSpeed - kFull) * speedRange;
          params->velocity = throwDirection * speed;
        }
      }
    }
    explode->initialGrayscaleRemappingValue = scenegraph->grayscaleRemappingValue;
  }
  explode->fadetime = fadetime;
  explode->ownerAvatar = owner;
  explode->fullfadetime = fadetime;
  explode->pauseLifetime = pauseLifetime;
  explode->lifetime = lifetime;
  explode->splashesCreated = 0;
  explode->particleEffectScale = effectScale;
  game::gameAssetRefGetAid("watersplash", explode->splashAid);
  if (explode->mode != kExplodeBursting) {
    explode->mode = kExplodeBursting;
  }
}
DETIP_NATIVE(sub_822882A0, supportAvatarExplodeInit);

}  // namespace detip::native::support
