// fx_effect_perturbation, native: the screen distortion of heat and water: a sprite that grows, drifts and fades (its
// constructor, tick, destructor, messages and pass set up, which hands the device to effectPerturbation::generalSetup).
// Its draw is in fx_effect_perturbation_draw.cpp.

#include <algorithm>

#include "game/fx/fx_effect/fx_effect_predraw.h"
#include "game/fx/fx_effect/fx_effect_support.h"
#include "core/native.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::fx {

namespace {

void PreDrawSetupSlot(effectBase* effect, gpu::D3DDevice* device) {
  effectPerturbation__preDrawSetup(EffectAs<effectPerturbation>(effect), device);
}

constexpr uint32_t kEmitterList = 25;
constexpr uint32_t kSpriteList = 12;
constexpr uint32_t kAlwaysDrawn = kEffectAlwaysInFrustum | kEffectAnyDistance | kEffectHidden;

constexpr float kRadiusScale = 0.75f;     // 0x8212BF74, of the size
constexpr float kDrawDistance = 1200.0f;  // 0x82161108, sizes

// A colour passed as r, g, b, a bytes, turned to a, r, g, b as the original does byte by byte.
uint32_t AlphaFirst(uint32_t rgba) {
  return (rgba >> 8) | (rgba << 24);
}

}  // namespace

// effectPerturbation's vtable (0x82119A38).
const effectFuncs_s* effectPerturbationGetFuncs() {
  static const effectFuncs_s* const table = NewEffectFuncs({DeletingDestructorSlot<effectPerturbation__scalar_deleting_dtor>, TickSlot<effectPerturbation__tick>, PreDrawSetupSlot, DrawSlot<effectPerturbation__draw>, SendMsgSlot<effectPerturbation__sendMsg>});
  return table;
}

// effectPerturbation::`scalar deleting destructor'(this, flags): the destructor, and the memory freed when bit 0 of
// flags asks. Returns this.
effectPerturbation* effectPerturbation__scalar_deleting_dtor(effectPerturbation* self, uint32_t flags) {
  return DeletingDestructor(effectPerturbation__dtor, self, flags);
}
DETIP_NATIVE(sub_822174B8, effectPerturbation__scalar_deleting_dtor);

// effectPerturbation::~effectPerturbation(this): its two textures closed, then the base.
void effectPerturbation__dtor(effectPerturbation* self) {
  db::dbTexture_s* texture = self->perturbationTexture;
  self->base.vtable = effectPerturbationGetFuncs();
  CloseAsset(texture);
  CloseAsset(self->colourTexture);
  DestructEffectBase(&self->base);
}
DETIP_NATIVE(sub_82217508, effectPerturbation__dtor);

// effectPerturbation::sendMsg(this, msg): the actor it follows forgotten when that actor goes.
void effectPerturbation__sendMsg(effectPerturbation* self, const obj::objMsg_s* msg) {
  if (msg->id != kMsgAvatarRemoved) {
    return;
  }
  if (reinterpret_cast<const effectMsgAvatar_s*>(msg)->avatar != self->actor) {
    return;
  }
  self->actor = nullptr;
}
DETIP_NATIVE(sub_82217750, effectPerturbation__sendMsg);

// effectPerturbation::effectPerturbation(this, scene, flags, pos, pertTexture, colourTexture, amount, size, sizeChange,
// lifetime, fadeFraction, velocity, gravity, aspect, tint, highlightTint, actor, initialTicks): a distortion sprite at
// pos, moving with velocity (none for null) under gravity or following the actor, fading over the last fadeFraction of
// its lifetime. With flag 2 it keeps the bounds it has and is always drawn. A positive initialTicks runs the tick once
// with it. Returns this.
effectPerturbation* effectPerturbation__effectPerturbation(effectPerturbation* self, app::appScene_s* scene, uint32_t flags, const ml::mlVec* pos, db::dbTexture_s* perturbationTexture, db::dbTexture_s* colourTexture, float amount, float size, float sizeChange, float lifetime, float fadeFraction, const ml::mlVec* velocity, float gravity, float aspect, uint32_t tint, uint32_t highlightTint, avatar::avatarInst_s* actor, float initialTicks) {
  const uint32_t list = (flags & kPerturbationEmitter) != 0 ? kEmitterList : kSpriteList;
  effectBase__effectBase(&self->base, scene, list);
  self->base.vtable = effectPerturbationGetFuncs();
  self->base.pos = *pos;
  self->amount = amount;
  self->size = size;
  self->startSize = size;
  self->perturbationFlags = flags;
  self->sizeChange = sizeChange;
  self->actor = actor;
  self->lifetime = lifetime;
  self->tint = AlphaFirst(tint);
  self->fadeStart = lifetime * fadeFraction;
  self->highlightTint = AlphaFirst(highlightTint);
  self->age = 0.0f;
  self->alpha = static_cast<int32_t>(tint & 0xFF);
  self->gravity = gravity;
  self->aspect = aspect;
  if (velocity != nullptr) {
    self->velocity = *velocity;
  } else {
    self->velocity = {};
  }
  const uint32_t storedFlags = self->perturbationFlags;
  self->perturbationTexture = perturbationTexture;
  self->colourTexture = colourTexture;
  if ((storedFlags & kPerturbationScreenSpace) != 0) {
    self->base.flags |= kAlwaysDrawn;
  }
  if (!(initialTicks <= 0.0f)) {
    effectPerturbation__tick(self, initialTicks);
  }
  return self;
}
DETIP_NATIVE(sub_82217358, effectPerturbation__effectPerturbation);

// effectPerturbation::tick(this, dt): the sprite aged; it is over (1) once its lifetime is gone or its size has
// shrunk to nothing. It follows its actor across the ground (x and z), or else moves with its velocity under gravity.
// Without fixed bounds its radius is 0.75 and its draw distance 1200 of its size. Its tint's alpha falls from the
// starting alpha to none between the fade start and the end of its life. Returns 0 while it lasts.
int32_t effectPerturbation__tick(effectPerturbation* self, float dt) {
  self->age += dt;
  if (!(self->age < self->lifetime)) {
    return 1;
  }
  const float change = self->startSize * self->sizeChange;
  self->size += change * dt;
  if (self->size <= 0.0f) {
    return 1;
  }
  avatar::avatarInst_s* actor = self->actor;
  if (actor != nullptr) {
    ml::mlVec actorPos;
    avatar::avatarPosGet(actor, &actorPos);
    self->base.pos.x = actorPos.x;
    self->base.pos.z = actorPos.z;
  } else {
    self->velocity.y += self->gravity * dt;
    self->base.pos += self->velocity * dt;
  }
  if ((self->perturbationFlags & kPerturbationScreenSpace) == 0) {
    self->base.radius = self->size * kRadiusScale;
    self->base.drawDistance = self->size * kDrawDistance;
  }
  const float fadeStart = self->fadeStart;
  const float sinceFade = self->age - fadeStart;
  const float fadeLength = self->lifetime - fadeStart;
  const float startAlpha = static_cast<float>(self->alpha);
  const float faded = std::max(0.0f, sinceFade) / fadeLength;
  const uint32_t alpha = LowByteTowardZero((1.0f - faded) * startAlpha);
  self->tint = (alpha << 24) | (self->tint & 0x00FFFFFFu);
  return 0;
}
DETIP_NATIVE(sub_822175A8, effectPerturbation__tick);

// effectPerturbation::preDrawSetup(this, device): the perturbation pass set up (effectPerturbation::generalSetup), as
// an emitter's when the effect is in list 25.
void effectPerturbation__preDrawSetup(effectPerturbation* self, gpu::D3DDevice* device) {
  const uint32_t isEmitter = self->base.list == kEffectListPerturbationEmitter ? 1u : 0u;
  effectPerturbation__generalSetup(isEmitter, device);
}
DETIP_NATIVE(sub_82217A88, effectPerturbation__preDrawSetup);

}  // namespace detip::native::fx
