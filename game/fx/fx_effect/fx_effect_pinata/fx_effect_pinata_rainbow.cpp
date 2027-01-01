// fx_effect_pinata_rainbow, native: a rainbow arching over the garden: its arc built, placed by its yaw, shown between
// two hours of the scene's clock (its destructor too). Its draw and draw set up drive the GPU.

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>

#include "game/draw/draw_device_pending.h"
#include "game/fx/fx_effect/fx_effect_support.h"
#include "game/obj/obj.h"
#include "game/scene/scene_types.h"
#include "game/weather/weather.h"
#include "math/math_trig.h"
#include "ml/ml_mtx_b2.h"
#include "ml/ml_pitch_yaw.h"
#include "core/native.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::fx {

namespace {

constexpr float kOffsetScale = std::bit_cast<float>(0x3FA66666u);  // 1.3, 0x821300B0
constexpr float kMostAlpha = std::bit_cast<float>(0x3E99999Au);    // 0.3, 0x8210AA10
constexpr float kSecondsToDays = std::bit_cast<float>(0x37422E45u);  // 1 / 86400, 0x82161198
constexpr float kHoursPerDay = 24.0f;                              // 0x821611D8

// The rainbow's effect list and its arc: 40 steps across the arc, each an inner and an outer vertex (a position, a
// colour and texture coordinates, 24 bytes), the outer at 0.85 of the inner's radius.
constexpr uint32_t kEffectList = 11;
constexpr uint32_t kArcSteps = 40;
constexpr uint32_t kArcUsage = 8;
constexpr float kArcStep = std::bit_cast<float>(0x40266666u);       // 2.6
constexpr float kArcStepScale = std::bit_cast<float>(0x3CCCCCCDu);  // 0.025
constexpr float kArcHalf = std::bit_cast<float>(0x3FA66666u);       // 1.3, the arc runs from -1.3 to 1.3 radians
constexpr float kArcFade = std::bit_cast<float>(0x3F44EC4Fu);       // 0.76923078, 1 / 1.3
constexpr float kArcOuter = std::bit_cast<float>(0x3F59999Au);      // 0.85, 0x82BF7BF8
constexpr float kAlphaScale = 255.0f;
constexpr uint32_t kWhite = 0x00FFFFFFu;

// Where the rainbow stands from the garden's centre, its size and how fast its alpha moves (0x82161C30).
constexpr ml::mlVec kOffset = {0.0f, -50.0f, 1300.0f};
constexpr float kSize = 1000.0f;
constexpr float kAlphaSpeed = std::bit_cast<float>(0x3CC49BA6u);    // 0.024
constexpr float kDown = -1.0f;                                      // 0x820F5ABC

struct ArcVertex {
  float x;
  float y;
  float z;
  uint32_t colour;  // alpha in the high byte
  float u;
  float v;
};

static_assert(sizeof(ArcVertex) == 24);

}  // namespace

// effectPinataRainbow::effectPinataRainbow(this, scene, texture, owner, hours) (sub_824C4E40): the rainbow's texture
// opened and its arc built (white, fading out toward its ends), its offset and size set, shown from the hour of the
// scene's clock for `hours` more, turned to face away from the sun (straight down without one) and placed. Its alpha
// speed is always 0.024 (the caller's speed argument is not read). Returns this.
effectPinataRainbow* effectPinataRainbow__effectPinataRainbow(effectPinataRainbow* self, app::appScene_s* scene, const char* texture, obj::objInst_s* owner, float hours) {
  effectBase__effectBase(&self->base, scene, kEffectList);
  self->base.vtable = effectPinataRainbowGetFuncs();
  self->texture = static_cast<db::dbTexture_s*>(asset::assetManOpen(texture));
  self->owner = owner;
  gpu::D3DVertexBuffer* buffer = render::renderCreateVertexBuffer(kArcSteps * 2 * sizeof(ArcVertex), kArcUsage, 0);
  self->vertexBuffer = buffer;
  auto* out = static_cast<uint8_t*>(render::renderLockVertexBuffer(buffer));
  for (uint32_t step = 0; step < kArcSteps; ++step) {
    const float angle = static_cast<float>(step) * kArcStep * kArcStepScale - kArcHalf;
    const float sine = math::mathSin(angle);
    const float cosine = math::mathCos(angle);
    const float fade = (1.0f - std::fabs(angle * kArcFade)) * kAlphaScale;
    const uint32_t alpha = static_cast<uint8_t>(static_cast<int64_t>(fade));
    const uint32_t colour = (alpha << 24) | kWhite;
    const ArcVertex pair[2] = {{sine, cosine, 0.0f, colour, 0.0f, 0.0f}, {sine * kArcOuter, cosine * kArcOuter, 0.0f, colour, 0.0f, 1.0f}};
    std::memcpy(out, pair, sizeof(pair));
    out += sizeof(pair);
  }
  render::renderUnlockVertexBuffer(buffer);
  self->alpha = 0.0f;
  self->size = kSize;
  self->offset = kOffset;
  const float day = pinata::pinataClockStateGetSecondsOfDay(app::appSceneGetClockState(scene)) * kSecondsToDays;
  self->speed = kAlphaSpeed;
  self->startHour = day * kHoursPerDay;
  self->endHour = day * kHoursPerDay + hours;
  ml::mlVec toSun = {0.0f, kDown, 0.0f};
  const weather::weatherObject_s& weather = self->base.scene->weather;
  if (weather.componentListSize[weather::kSun] > 0) {
    weather::weatherCelestialGetDir(reinterpret_cast<const weather::sunInstance_s*>(weather.componentList[weather::kSun].get()), weather.dailyTimeFrac, &toSun);
  }
  ml::mlVecGetYaw(&toSun, &self->yaw);
  self->base.flags |= kEffectAnyDistance;
  self->base.radius = self->size;
  effectPinataRainbowShowAt(self, self->yaw);
  return self;
}
DETIP_NATIVE(sub_824C4E40, effectPinataRainbow__effectPinataRainbow);

// effectPinataRainbow's vtable (0x821376C0): an empty message slot. Its draw set up and draw drive the GPU.
const effectFuncs_s* effectPinataRainbowGetFuncs() {
  static const effectFuncs_s* const table = NewEffectFuncs({DeletingDestructorSlot<effectPinataRainbow__scalar_deleting_dtor>, TickSlot<effectPinataRainbow__tick>, nullptr, nullptr, effectNullMessage});
  return table;
}

// effectPinataRainbow::`scalar deleting destructor'(this, flags): the destructor, and the memory freed when bit 0 of
// flags asks. Returns this.
effectPinataRainbow* effectPinataRainbow__scalar_deleting_dtor(effectPinataRainbow* self, uint32_t flags) {
  return DeletingDestructor(effectPinataRainbow__dtor, self, flags);
}
DETIP_NATIVE(sub_824C50C8, effectPinataRainbow__scalar_deleting_dtor);

// effectPinataRainbow::~effectPinataRainbow(this): its texture closed and its vertex buffer released, then the base.
void effectPinataRainbow__dtor(effectPinataRainbow* self) {
  db::dbTexture_s* texture = self->texture;
  self->base.vtable = effectPinataRainbowGetFuncs();
  CloseAsset(texture);
  ReleaseResource(self->vertexBuffer.get());
  DestructEffectBase(&self->base);
}
DETIP_NATIVE(sub_824C5118, effectPinataRainbow__dtor);

// effectPinataRainbowShowAt(rainbow, yaw) (name proposed): the rainbow placed at 1.3 times its offset turned by yaw
// about the vertical.
void effectPinataRainbowShowAt(effectPinataRainbow* rainbow, float yaw) {
  ml::mlRot_s rotation;
  ml::mlMtx44 mtx;
  rotation.y = yaw;
  rainbow->yaw = yaw;
  rotation.p = 0.0f;
  rotation.r = 0.0f;
  rainbow->base.pos = rainbow->offset * kOffsetScale;
  ml::mlMtxRotationPYR(&mtx, &rotation);
  float out[3];
  for (uint32_t axis = 0; axis < 3; ++axis) {
    const float fromY = rainbow->base.pos.y * mtx.m[1][axis];
    const float fromX = fromY + rainbow->base.pos.x * mtx.m[0][axis];
    const float fromZ = fromX + rainbow->base.pos.z * mtx.m[2][axis];
    out[axis] = fromZ + mtx.m[3][axis];
  }
  rainbow->base.pos.x = out[0];
  rainbow->base.pos.y = out[1];
  rainbow->base.pos.z = out[2];
}
DETIP_NATIVE(sub_824C51B8, effectPinataRainbowShowAt);

// effectPinataRainbow::tick(this, dt): the rainbow fades in (up to 0.3) between its start and end hours of the scene's
// clock and out after; on a client the start follows the clock back, on the host a clock before the start restarts
// the window from now (the start then 0). Once faded out after its end its owner hears message 657 and it returns 1.
int32_t effectPinataRainbow__tick(effectPinataRainbow* self, float dt) {
  const pinata::pinataClockState_s* clock = app::appSceneGetClockState(self->base.scene);
  const float hour = pinata::pinataClockStateGetSecondsOfDay(clock) * kSecondsToDays * kHoursPerDay;
  const bool client = live::liveSessionInstIsClient(0) != 0;
  const float start = self->startHour;
  if (client) {
    self->startHour = std::min(start, hour);
  } else if (hour < start) {
    self->endHour = hour;
    self->startHour = 0.0f;
  }
  if (!(hour < self->startHour) && hour < self->endHour) {
    const float alpha = self->alpha + self->speed * dt;
    self->alpha = std::min(alpha, kMostAlpha);
    return 0;
  }
  if (hour < self->endHour) {
    return 0;
  }
  const float faded = self->alpha - self->speed * dt;
  self->alpha = std::max(0.0f, faded);
  if (self->alpha > 0.0f) {
    return 0;
  }
  obj::objInst_s* owner = self->owner;
  if (owner != nullptr) {
    effectMsgEffect_s msg;
    obj::objMsgInit(&msg.msg, kMsgRainbowGone);
    msg.effect = &self->base;
    owner->func->message(owner, &msg.msg);
  }
  return 1;
}
DETIP_NATIVE(sub_824C52E8, effectPinataRainbow__tick);

}  // namespace detip::native::fx
