// fx_effect_pinata_sting, native: the flash of a sting: a bolt from the stinger to its target, thrown again every tick
// until its time is up, its inner points thrown at random. Its draw and draw set up drive the GPU and are not native.

#include <bit>

#include "game/fx/fx_effect/fx_effect_support.h"
#include "core/native.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::fx {

namespace {

constexpr uint32_t kStingList = 14;
constexpr uint32_t kLevelEnds = 1;

constexpr float kSourceRise = std::bit_cast<float>(0x3F333333u);  // 0.7, 0x8204E438, of the stinger's height
constexpr float kTargetRise = 0.5f;                               // 0x820CC70C, of the target's height
constexpr float kStingTime = std::bit_cast<float>(0x3E99999Au);   // 0.3, 0x8210AA10, seconds
constexpr float kSeventh = std::bit_cast<float>(0x3E124925u);     // 0.14285715, 0x821616F8

}  // namespace

// effectPinataSting's vtable (0x821376E8): an empty message slot. Its draw set up and draw drive the GPU.
const effectFuncs_s* effectPinataStingGetFuncs() {
  static const effectFuncs_s* const table = NewEffectFuncs({DeletingDestructorSlot<effectPinataSting__scalar_deleting_dtor>, TickSlot<effectPinataSting__tick>, nullptr, nullptr, effectNullMessage});
  return table;
}

// effectPinataSting::`scalar deleting destructor'(this, flags): the destructor, and the memory freed when bit 0 of flags
// asks. Returns this.
effectPinataSting* effectPinataSting__scalar_deleting_dtor(effectPinataSting* self, uint32_t flags) {
  return DeletingDestructor(effectPinataSting__dtor, self, flags);
}
DETIP_NATIVE(sub_824C6538, effectPinataSting__scalar_deleting_dtor);

// effectPinataSting::~effectPinataSting(this): its texture closed, then the base.
void effectPinataSting__dtor(effectPinataSting* self) {
  db::dbTexture_s* texture = self->texture;
  self->base.vtable = effectPinataStingGetFuncs();
  CloseAsset(texture);
  DestructEffectBase(&self->base);
}
DETIP_NATIVE(sub_824C6588, effectPinataSting__dtor);

// effectPinataSting::randomisePoints(this): the bolt's six inner points spread evenly from its start to its end, each
// then thrown a random amount up to its stray either way on every axis. Retail quirk: the y offset adds the point last
// ((span * random + low) + y), unlike x and z.
void effectPinataSting__randomisePoints(effectPinataSting* self) {
  for (uint32_t i = 1; i <= kStingInnerPoints; ++i) {
    const float along = IntToFloat(static_cast<int32_t>(i)) * kSeventh;
    const float back = 1.0f - along;
    ml::mlVec& point = self->points[i - 1];
    point = self->from * back + self->to * along;
    {
      const uint32_t seed = NextRandomSeed();
      const float stray = self->stray;
      const float low = -stray;
      point.x = point.x + (stray - low) * RandomUnit(seed) + low;
    }
    {
      const uint32_t seed = NextRandomSeed();
      const float stray = self->stray;
      const float low = -stray;
      point.y += low + (stray - low) * RandomUnit(seed);
    }
    {
      const uint32_t seed = NextRandomSeed();
      const float stray = self->stray;
      const float low = -stray;
      point.z = point.z + (stray - low) * RandomUnit(seed) + low;
    }
  }
}
DETIP_NATIVE(sub_824C6BD8, effectPinataSting__randomisePoints);

// effectPinataSting::effectPinataSting(this, scene, stinger, target, aid): a bolt from 0.7 up the stinger to halfway up
// the target, lasting 0.3 seconds (set up by initBolt, which the unicorn heal shares, with its ends levelled).
// Returns this.
effectPinataSting* effectPinataSting__effectPinataSting(effectPinataSting* self, app::appScene_s* scene, avatar::avatarInst_s* stinger, avatar::avatarInst_s* target, const uint8_t* aid) {
  effectBase__effectBase(&self->base, scene, kStingList);
  self->base.vtable = effectPinataStingGetFuncs();
  ml::mlVec from;
  ml::mlVec to;
  avatar::avatarPosGet(stinger, &from);
  avatar::avatarPosGet(target, &to);
  const float stingerHeight = AvatarHeight(stinger);
  const float targetHeight = AvatarHeight(target);
  from.y += stingerHeight * kSourceRise;
  to.y += targetHeight * kTargetRise;
  effectPinataSting__initBolt(self, &from, &to, aid, kLevelEnds, kStingTime);
  return self;
}
DETIP_NATIVE(sub_824C6458, effectPinataSting__effectPinataSting);

// effectPinataSting::tick(this, dt): the time left counted down; while some is left the bolt's points are thrown again
// and its flicker is a new random number in [0, 1). Returns 1 once the time is up.
int32_t effectPinataSting__tick(effectPinataSting* self, float dt) {
  self->timeLeft -= dt;
  if (!(self->timeLeft > 0.0f)) {
    return 1;
  }
  effectPinataSting__randomisePoints(self);
  self->flicker = RandomUnit(NextRandomSeed());
  return 0;
}
DETIP_NATIVE(sub_824C6618, effectPinataSting__tick);

}  // namespace detip::native::fx
