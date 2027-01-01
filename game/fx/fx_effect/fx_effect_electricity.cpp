// fx_effect_electricity, native: sparks crackling over an avatar: a ring of up to 128 short lived bolts, each four
// jittering points around one of the avatar's volumes (its constructor, destructor, tick and messages). Its draw and
// draw set up drive the GPU and are not native.

#include <bit>
#include <cmath>

#include "game/asset/asset.h"
#include "game/db/db.h"
#include "game/fx/fx_effect/fx_effect_support.h"
#include "math/math_trig.h"
#include "ml/ml_constants.h"
#include "ml/ml_pitch_yaw.h"
#include "core/native.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::fx {

namespace {

constexpr uint32_t kEffectList = 13;
constexpr uint32_t kAllVolumes = 0xFFFFFFFFu;

constexpr float kSpawnStep = std::bit_cast<float>(0x3C23D70Au);     // 0.01, 0x820E62A4, seconds a bolt
constexpr float kBoltLifeTime = 0.5f;                               // 0x820CC70C, seconds
constexpr float kBendStep = std::bit_cast<float>(0x3E99999Au);      // 0.3, 0x8210AA10, radians between a bolt's points
constexpr float kJitterRate = std::bit_cast<float>(0x3ECCCCCDu);    // 0.4, 0x820C9F6C, radians a second
constexpr float kMiddleJitter = 3.0f;                               // 0x8212B3DC, times more for the middle points
constexpr float kEndReach = std::bit_cast<float>(0x3F4CCCCDu);      // 0.8, 0x8204CCD0, of the radius for the end points
constexpr float kAlphaSlope = 4.0f;                                 // 0x8216118C
constexpr float kAlphaScale = 255.0f;                               // 0x82161110

// A ring index one on, back to 0 past the last bolt.
void AdvanceRing(int32_t* index) {
  ++*index;
  if (*index == static_cast<int32_t>(kBoltCount)) {
    *index = 0;
  }
}

// A new bolt in the next free slot, at the avatar's next volume, its points bent away from a random pitch and yaw. The
// ring drops its oldest bolt when it is full.
void SpawnBolt(effectElectricity* self, float* radiusOut, ml::mlVec* centreOut) {
  effectElectricityBolt_s* bolt = &self->bolts[self->next];
  const avatar::avatarVolumeUnit_s* iterator = self->volumeIterator;
  bolt->life = kBoltLifeTime;
  bolt->iterator = iterator;
  fxNextGenAvatarGetVolume(self->avatar, radiusOut, centreOut, kAllVolumes, &self->volumeIterator);
  bolt->radius = *radiusOut;
  bolt->centre = *centreOut;
  const float pitch = RandomUnit() * ml::kPi - ml::kHalfPi;
  const float yaw = RandomUnit() * ml::kTwoPi;
  const float bend = RandomUnit() * ml::kTwoPi;
  bolt->pitches[0] = pitch;
  bolt->yaws[0] = yaw;
  const float pitchStep = math::mathSin(bend) * kBendStep;
  const float pitch1 = pitchStep + pitch;
  bolt->pitches[1] = pitch1;
  const float yawStep = math::mathCos(bend) * kBendStep;
  const float yaw1 = yawStep + yaw;
  bolt->yaws[1] = yaw1;
  const float pitch2 = pitchStep + pitch1;
  bolt->pitches[2] = pitch2;
  const float yaw2 = yawStep + yaw1;
  bolt->yaws[2] = yaw2;
  const float pitch3 = pitchStep + pitch2;
  bolt->pitches[3] = pitch3;
  const float yaw3 = yawStep + yaw2;
  bolt->yaws[3] = yaw3;
  AdvanceRing(&self->next);
  if (self->next == self->oldest) {
    AdvanceRing(&self->oldest);
  }
}

// A living bolt's points jittered by up to `jitter` (three times that for the middle two), placed around its centre
// at its radius (0.8 of it for the end points), its alpha from its life and a new flicker.
void JitterBolt(effectElectricityBolt_s* bolt, float jitter) {
  for (uint32_t k = 0; k < kBoltPoints; ++k) {
    float amount = jitter;
    if (k > 0 && k < 3) {
      amount = jitter * kMiddleJitter;
    }
    const float low = -amount;
    const float pitchSpan = amount - low;
    const float pitchUnit = RandomUnit();
    const float newPitch = bolt->pitches[k] + pitchSpan * pitchUnit + low;
    bolt->pitches[k] = newPitch;
    const float yawSpan = amount - low;
    const float yawUnit = RandomUnit();
    const float newYaw = bolt->yaws[k] + yawSpan * yawUnit + low;
    bolt->yaws[k] = newYaw;
    const float radius = bolt->radius;
    const float reach = (k == 0 || k == 3) ? radius * kEndReach : radius;
    ml::mlVec& point = bolt->points[k];
    point = {};
    ml::mlVecFromPitchYawRad(&point, bolt->pitches[k], newYaw, reach);
    point += bolt->centre;
  }
  const float fromPeak = std::fabs(bolt->life - 0.25f);
  const float alpha = (1.0f - fromPeak * kAlphaSlope) * kAlphaScale;
  bolt->alpha = LowByteTowardZero(alpha);
  bolt->flicker = RandomUnit();
}

}  // namespace

// effectElectricity's vtable (0x82119A10). Its draw set up and draw drive the GPU.
const effectFuncs_s* effectElectricityGetFuncs() {
  static const effectFuncs_s* const table = NewEffectFuncs({DeletingDestructorSlot<effectElectricity__vector_deleting_dtor>, TickSlot<effectElectricity__tick>, nullptr, nullptr, SendMsgSlot<effectElectricity__sendMsg>});
  return table;
}

// effectElectricity::`vector deleting destructor'(this, flags): the destructor, and the memory freed when bit 0 of
// flags asks. Returns this.
effectElectricity* effectElectricity__vector_deleting_dtor(effectElectricity* self, uint32_t flags) {
  return DeletingDestructor(effectElectricity__dtor, self, flags);
}
DETIP_NATIVE(sub_82216588, effectElectricity__vector_deleting_dtor);

// effectElectricity::~effectElectricity(this): its texture closed, then the base.
void effectElectricity__dtor(effectElectricity* self) {
  db::dbTexture_s* texture = self->texture;
  self->base.vtable = effectElectricityGetFuncs();
  CloseAsset(texture);
  DestructEffectBase(&self->base);
}
DETIP_NATIVE(sub_822165D8, effectElectricity__dtor);

// effectElectricity::sendMsg(this, msg): its volume iterator reset and its avatar forgotten when its avatar goes or it
// is killed; the bolts left then die out.
void effectElectricity__sendMsg(effectElectricity* self, const obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  const bool stop = id == kMsgAvatarRemoved ? reinterpret_cast<const effectMsgAvatar_s*>(msg)->avatar == self->avatar : id == kMsgKill;
  if (!stop) {
    return;
  }
  self->volumeIterator = nullptr;
  self->avatar = nullptr;
}
DETIP_NATIVE(sub_82216B18, effectElectricity__sendMsg);

// effectElectricity::effectElectricity(this, scene, avatar, aid, overrideAid): sparks over an avatar, with a quarter
// second of bolts banked to start with, its texture opened from overrideAid when given (else aid), drawn at any
// distance, its bounding sphere twice the avatar's first volume. Returns this.
effectElectricity* effectElectricity__effectElectricity(effectElectricity* self, app::appScene_s* scene, avatar::avatarInst_s* avatar, const char* aid, const uint8_t* overrideAid) {
  effectBase__effectBase(&self->base, scene, kEffectList);
  self->avatar = avatar;
  self->oldest = 0;
  self->base.vtable = effectElectricityGetFuncs();
  self->banked = 0.25f;
  self->next = 0;
  self->volumeIterator = nullptr;
  float radius;
  ml::mlVec centre;
  fxNextGenAvatarGetVolume(avatar, &radius, &centre, kAllVolumes, &self->volumeIterator);
  void* texture = overrideAid != nullptr ? asset::assetManOpen_821D1CD0(overrideAid) : asset::assetManOpen(aid);
  avatar::avatarInst_s* owner = self->avatar;
  self->texture = static_cast<db::dbTexture_s*>(texture);
  float size;
  const db::dbModel_s* model = avatar::avatarInstGetDbModel(owner);
  const db::dbExtent_s* extent = model != nullptr ? db::dbModelGetExtent(model) : nullptr;
  if (model != nullptr && extent != nullptr) {
    const float scale = avatar::avatarInstGetModelScaleZ(owner) * avatar::avatarInstGetScale(owner)->z;
    size = std::fabs(scale * extent->boundingSphereRadius);
  } else {
    size = 0.0f;
  }
  self->base.flags |= kEffectAnyDistance;
  self->base.radius = size * 2.0f;
  return self;
}
DETIP_NATIVE(sub_82216490, effectElectricity__effectElectricity);

// effectElectricity::tick(this, dt): with an avatar, a new bolt every hundredth of a second banked, then the effect
// follows the avatar. Every living bolt then loses dt of its life: a dead one drops the oldest from the ring (the
// effect ends, 1, once its avatar is gone and the ring is empty), a living one jitters by 0.4 radians a second.
int32_t effectElectricity__tick(effectElectricity* self, float dt) {
  if (self->avatar != nullptr) {
    self->banked += dt;
    float radius;
    ml::mlVec centre;
    while (self->banked > kSpawnStep) {
      SpawnBolt(self, &radius, &centre);
      self->banked -= kSpawnStep;
    }
    avatar::avatarPosGet(self->avatar, &self->base.pos);
  }
  int32_t index = self->oldest;
  const float jitter = dt * kJitterRate;
  if (index == self->next) {
    return 0;
  }
  do {
    effectElectricityBolt_s* bolt = &self->bolts[index];
    const float remaining = bolt->life - dt;
    bolt->life = remaining;
    if (remaining > 0.0f) {
      JitterBolt(bolt, jitter);
    } else {
      ++self->oldest;
      if (!(self->oldest < static_cast<int32_t>(kBoltCount))) {
        self->oldest = 0;
      }
      if (self->avatar == nullptr && self->oldest == self->next) {
        return 1;
      }
    }
    if (index == static_cast<int32_t>(kBoltCount) - 1) {
      index = -1;
    }
    ++index;
  } while (index != self->next);
  return 0;
}
DETIP_NATIVE(sub_82216668, effectElectricity__tick);

}  // namespace detip::native::fx
