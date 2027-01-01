// fx_effect_pinata_evolve, native: the glow of a pinata evolving: two rings of sparks spinning around the avatar, the
// glow fading in and out, and a screen blur when the evolution is close to the camera. Its draw and draw set up drive
// the GPU and are not native.

#include <algorithm>
#include <bit>
#include <cmath>

#include "game/asset/asset.h"
#include "game/cam/cam.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/fx/fx_effect/fx_effect_support.h"
#include "ml/ml_constants.h"
#include "ml/ml_scalar.h"
#include "ml/ml_vec_ops.h"
#include "core/native.h"

namespace detip::native::fx {

namespace {

constexpr uint32_t kEffectList = 17;

constexpr float kRadiusSpread = std::bit_cast<float>(0x3ECCCCCCu); // 0.39999998, 0x82161C4C
constexpr float kRise = std::bit_cast<float>(0x3F333333u);         // 0.7, 0x8204E438, how far the glow rises with the avatar's size
constexpr float kAlphaFall = std::bit_cast<float>(0x3E638E39u);    // 0.22222222, 0x821615F8
constexpr float kAlphaSlope = std::bit_cast<float>(0x3E3851ECu);   // 0.18, 0x821616FC
constexpr float kAlphaHigh = std::bit_cast<float>(0x3E4CCCCDu);    // 0.2, 0x820C92DC
constexpr float kAlphaLow = std::bit_cast<float>(0x3CA3D70Au);     // 0.02, 0x82161120
constexpr float kFadeInRate = std::bit_cast<float>(0x3E19999Au);   // 0.15, 0x82161138
constexpr float kFadeOutRate = std::bit_cast<float>(0x3ECCCCCDu);  // 0.4, 0x820C9F6C
constexpr float kTimeLeftStart = 0.25f;                            // 0x8212F904, what setTimeLeft gives
constexpr float kBlurRange = 130.0f;                               // 0x82161864
constexpr float kBlurNear = 50.0f;                                 // 0x820E74EC
constexpr float kBlurStrengthFar = std::bit_cast<float>(0x3FA66666u);  // 1.3, 0x821300B0
constexpr float kBlurFade = std::bit_cast<float>(0x3E4CCCCDu);     // 0.2, 0x820C92DC, the blur's fade in and hold

// The ground test's segment from 5 above a point to 5 below, and the surface masks it hits.
constexpr uint32_t kGroundMask = 0x1000C;

// Spark i of the hundred, the rising ones first.
effectPinataEvolveSpark_s* Spark(effectPinataEvolve* self, uint32_t i) {
  return i < kEvolveSparkCount ? &self->rising[i] : &self->falling[i - kEvolveSparkCount];
}

}  // namespace

// effectPinataEvolve's vtable (0x82137698). Its draw set up and draw drive the GPU.
const effectFuncs_s* effectPinataEvolveGetFuncs() {
  static const effectFuncs_s* const table = NewEffectFuncs({DeletingDestructorSlot<effectPinataEvolve__scalar_deleting_dtor>, TickSlot<effectPinataEvolve__tick>, nullptr, nullptr, SendMsgSlot<effectPinataEvolve__sendMsg>});
  return table;
}

// effectPinataEvolve::`scalar deleting destructor'(this, flags): the destructor, and the memory freed when bit 0 of
// flags asks. Returns this.
effectPinataEvolve* effectPinataEvolve__scalar_deleting_dtor(effectPinataEvolve* self, uint32_t flags) {
  return DeletingDestructor(effectPinataEvolve__dtor, self, flags);
}
DETIP_NATIVE(sub_824C3AC8, effectPinataEvolve__scalar_deleting_dtor);

// effectPinataEvolve::~effectPinataEvolve(this): its texture closed, then the base.
void effectPinataEvolve__dtor(effectPinataEvolve* self) {
  db::dbTexture_s* texture = self->texture;
  self->base.vtable = effectPinataEvolveGetFuncs();
  CloseAsset(texture);
  DestructEffectBase(&self->base);
}
DETIP_NATIVE(sub_824C3B18, effectPinataEvolve__dtor);

// effectPinataEvolve::sendMsg(this, msg): the avatar it follows forgotten when that avatar goes (any of the three
// removal messages). The reform effect's table holds the same function (name proposed; IDA has none).
void effectPinataEvolve__sendMsg(effectPinataEvolve* self, const obj::objMsg_s* msg) {
  ForgetRemovedAvatar(&self->avatar, msg);
}
DETIP_NATIVE(sub_824C4390, effectPinataEvolve__sendMsg);

// effectPinataEvolve::effectPinataEvolve(this, scene, avatar, texture, timed): the glow around an evolving avatar: its
// texture opened, a hundred sparks at random angles, tilts, radii (by the avatar's size) and spin speeds, its bounding
// sphere twice the avatar's size. Returns this.
effectPinataEvolve* effectPinataEvolve__effectPinataEvolve(effectPinataEvolve* self, app::appScene_s* scene, avatar::avatarInst_s* avatar, const char* texture, uint32_t timed) {
  effectBase__effectBase(&self->base, scene, kEffectList);
  self->base.vtable = effectPinataEvolveGetFuncs();
  self->texture = static_cast<db::dbTexture_s*>(asset::assetManOpen(texture));
  self->avatar = avatar;
  self->size = AvatarSize(avatar);
  for (uint32_t i = 0; i < 2 * kEvolveSparkCount; ++i) {
    effectPinataEvolveSpark_s* spark = Spark(self, i);
    spark->angle = RandomUnit() * ml::kTwoPi;
    const float tiltUnit = RandomUnit();
    const float squared = tiltUnit > 0.0f ? tiltUnit * tiltUnit : -(tiltUnit * tiltUnit);
    float tilt = squared * ml::kTwoPi - ml::kPi;
    if (tilt > ml::kPi) {
      tilt = ml::kPi;
    } else if (tilt < -ml::kPi) {
      tilt = -ml::kPi;
    }
    spark->tilt = tilt;
    const float radiusUnit = RandomUnit();
    spark->radius = (radiusUnit * kRadiusSpread + 0.5f) * self->size;
    const float speedUnit = RandomUnit();
    spark->speed = speedUnit * 4.0f + 3.0f;
  }
  self->fadeIn = 0.0f;
  self->timed = timed;
  self->base.radius = self->size * 2.0f;
  return self;
}
DETIP_NATIVE(sub_824C3898, effectPinataEvolve__effectPinataEvolve);

// effectPinataEvolve::tick(this, dt): the sparks spun on (rising ones forward, falling ones back; retail quirk: a
// rising angle past 2 pi gets 2 pi more instead of less), then with an avatar the glow follows it, rises with its size,
// sets its alpha and scale from the time left and fades in, the time running out when it is timed; without one the
// time runs out and then the glow fades. Returns 1 once it has faded out.
int32_t effectPinataEvolve__tick(effectPinataEvolve* self, float dt) {
  for (effectPinataEvolveSpark_s& spark : self->rising) {
    const float angle = spark.angle + spark.speed * dt;
    spark.angle = angle;
    if (angle > ml::kTwoPi) {
      spark.angle = angle + ml::kTwoPi;
    }
  }
  for (effectPinataEvolveSpark_s& spark : self->falling) {
    const float angle = spark.angle - spark.speed * dt;
    spark.angle = angle;
    if (angle < 0.0f) {
      spark.angle = angle + ml::kTwoPi;
    }
  }
  avatar::avatarInst_s* avatar = self->avatar;
  if (avatar != nullptr) {
    avatar::avatarPosGet(avatar, &self->base.pos);
    const float timeLeft = self->timeLeft;
    const float sinceHalf = timeLeft - 0.5f;
    self->base.pos.y += self->size * kRise;
    const float alpha = kAlphaHigh - sinceHalf * kAlphaFall * kAlphaSlope;
    float clampedAlpha = kAlphaHigh;
    if (alpha < kAlphaLow) {
      clampedAlpha = kAlphaLow;
    } else if (!(alpha > kAlphaHigh)) {
      clampedAlpha = alpha;
    }
    self->alpha = clampedAlpha;
    const float scale = 1.0f - sinceHalf * kAlphaFall * 0.5f;
    float clampedScale = 1.0f;
    if (scale < 0.5f) {
      clampedScale = 0.5f;
    } else if (!(scale > 1.0f)) {
      clampedScale = scale;
    }
    self->scale = clampedScale;
    const float fadeIn = self->fadeIn + dt * kFadeInRate;
    self->fadeIn = std::min(0.5f, fadeIn);
    if (self->timed != 0) {
      self->timeLeft = timeLeft - dt * 2.0f;
    }
    return 0;
  }
  const float timeLeft = self->timeLeft;
  if (timeLeft > 0.0f) {
    self->timeLeft = timeLeft - dt;
    return 0;
  }
  self->alpha -= dt * kFadeOutRate;
  return self->alpha > 0.0f ? 0 : 1;
}
DETIP_NATIVE(sub_824C3BA8, effectPinataEvolve__tick);

// effectPinataEvolve::setTimeLeft(this): the time left set to a quarter second; a visible glow also blurs the screen
// around it and lets go of its avatar. Returns whether it was visible.
int32_t effectPinataEvolve__setTimeLeft(effectPinataEvolve* self) {
  self->timeLeft = kTimeLeftStart;
  if (self->base.visible == 0) {
    return 0;
  }
  effectPinataEvolveBlurScreen(self->base.scene, &self->base.pos);
  self->avatar = nullptr;
  return 1;
}
DETIP_NATIVE(sub_824C43C8, effectPinataEvolve__setTimeLeft);

// effectPinataEvolveBlurScreen(scene, pos): a screen blur for an evolution within 130 units of the main camera,
// fading in over 0.2 seconds and held 0.2, stronger the closer it is (from 5 at 50 units to 1.3 at 130).
void effectPinataEvolveBlurScreen(app::appScene_s* scene, const ml::mlVec* pos) {
  const cam::camVirt_s* camera = cam::camMainGetWorkspace()->virtCam;
  const float distance = Distance(*pos, camera != nullptr ? camera->pos : ml::mlVec{});
  if (!(distance < kBlurRange)) {
    return;
  }
  void* memory = Allocate(sizeof(effectScreenBlur));
  if (memory == nullptr) {
    return;
  }
  const float strength = ml::mlMap(distance, kBlurNear, kBlurRange, 5.0f, kBlurStrengthFar);
  effectScreenBlur__effectScreenBlur(static_cast<effectScreenBlur*>(memory), scene, kBlurFade, kBlurFade, 0, 0, strength);
}
DETIP_NATIVE(sub_824C4438, effectPinataEvolveBlurScreen);

// The ground test the evolve effect makes under a point (name proposed): the diggable ground's moving point test on
// the vertical segment from 5 units above it to 5 below, with mask 0x1000C, its result in hit. Returns what the test
// returns. Natively a missing surface finds nothing; the original tests guest address 0.
int32_t effectPinataEvolveTestGround(const diggablesurface::diggablesurfaceInst_s* surface, const ml::mlVec* point, hit::HitResult_s* hit) {
  ml::mlVec above{point->x, point->y + 5.0f, point->z};
  ml::mlVec below{point->x, point->y - 5.0f, point->z};
  if (surface == nullptr) {
    return 0;
  }
  return diggablesurface::diggablesurfaceHitsTestMovingPoint(surface, &above, &below, kGroundMask, 0, hit);
}
DETIP_NATIVE(sub_824C3818, effectPinataEvolveTestGround);

}  // namespace detip::native::fx
