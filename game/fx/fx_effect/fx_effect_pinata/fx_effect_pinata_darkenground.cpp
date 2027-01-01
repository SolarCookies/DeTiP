// fx_effect_pinata_darkenground, native: a dark patch on the ground under a pinata (its constructor, destructor and
// tick). Its draw and draw set up drive the GPU and are not native.

#include <algorithm>
#include <bit>

#include "game/asset/asset.h"
#include "game/fx/fx_effect/fx_effect_support.h"
#include "game/hit/hit_types.h"
#include "core/native.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::fx {

namespace {

constexpr uint32_t kEffectList = 9;

constexpr float kFadeOutTime = 5.0f;                               // 0x820E6E90: the last seconds fade out
constexpr float kFadeOutRate = std::bit_cast<float>(0x3E4CCCCDu);  // 0.2, 0x820C92DC, of the time left
constexpr float kFadeInRate = std::bit_cast<float>(0x3F99999Au);   // 1.2, 0x821611E8, a second
constexpr float kStrongMost = std::bit_cast<float>(0x3F333333u);   // 0.7, 0x8204E438, the most the strong kind darkens

constexpr float kRadius = 10.0f;                                   // 0x8210A9F4
constexpr float kCorner = 7.5f;                                    // 0x8210A9FC, how far the corners tested lie from the centre
constexpr float kDrawDistance = 250.0f;                            // 0x82161734
constexpr float kLowestGround = -2.5f;                             // 0x82161A78
constexpr float kFlatEnough = std::bit_cast<float>(0x3F7D70A4u);   // 0.99, 0x82161708, the least normal y the patch lies on
constexpr float kLift = std::bit_cast<float>(0x3EB851ECu);         // 0.36, 0x82161C50, along the normal off the ground
constexpr float kStrongTime = 6.0f;                                // 0x821319B0, seconds (plus up to 2)
constexpr float kWeakTime = 9.0f;                                  // 0x82161580, seconds (plus up to 2)
constexpr float kNoTime = std::bit_cast<float>(0x3A83126Fu);       // 0.001, 0x8204A4A0, seconds when the ground does not suit

}  // namespace

// effectPinataDarkenGround's vtable (0x82137684): an empty message slot. Its draw set up and draw drive the GPU.
const effectFuncs_s* effectPinataDarkenGroundGetFuncs() {
  static const effectFuncs_s* const table = NewEffectFuncs({DeletingDestructorSlot<effectPinataDarkenGround__scalar_deleting_dtor>, TickSlot<effectPinataDarkenGround__tick>, nullptr, nullptr, effectNullMessage});
  return table;
}

// effectPinataDarkenGround::`scalar deleting destructor'(this, flags): the destructor, and the memory freed when bit 0
// of flags asks. Returns this.
effectPinataDarkenGround* effectPinataDarkenGround__scalar_deleting_dtor(effectPinataDarkenGround* self, uint32_t flags) {
  return DeletingDestructor(effectPinataDarkenGround__dtor, self, flags);
}
DETIP_NATIVE(sub_824C3100, effectPinataDarkenGround__scalar_deleting_dtor);

// effectPinataDarkenGround::~effectPinataDarkenGround(this): its texture closed, then the base.
void effectPinataDarkenGround__dtor(effectPinataDarkenGround* self) {
  db::dbTexture_s* texture = self->texture;
  self->base.vtable = effectPinataDarkenGroundGetFuncs();
  CloseAsset(texture);
  DestructEffectBase(&self->base);
}
DETIP_NATIVE(sub_824C3150, effectPinataDarkenGround__dtor);

// effectPinataDarkenGround::effectPinataDarkenGround(this, scene, pos, aid, strong): a dark patch laid on the garden's
// ground under pos. It sits on the ground hit there and, when the ground 7.5 units around it is hit on all four sides
// with the last corner no lower than -2.5, takes the mean of the centre's and that corner's normals; ground that flat
// (normal y at least 0.99) lifts it 0.36 off the ground and gives it 6 (strong) or 9 seconds plus up to 2. Anywhere
// else it sits at pos for a thousandth of a second (retail quirk: a missing corner hit keeps the centre and leaves the
// timer as it was). Its texture opened from aid. Returns this.
effectPinataDarkenGround* effectPinataDarkenGround__effectPinataDarkenGround(effectPinataDarkenGround* self, app::appScene_s* scene, const ml::mlVec* pos, const char* aid, uint32_t strong) {
  effectBase__effectBase(&self->base, scene, kEffectList);
  self->strong = strong;
  self->base.vtable = effectPinataDarkenGroundGetFuncs();
  self->base.radius = kRadius;
  self->base.drawDistance = kDrawDistance;
  scene::sceneObjHitWorkspace_s* hits = scene::sceneObjHitLock(app::appSceneGetObjHits(scene));
  const diggablesurface::diggablesurfaceInst_s* surface = GardenSurface(self->base.scene);
  hit::HitResult_s hit;
  bool unsuitable = true;
  if (effectPinataEvolveTestGround(surface, pos, &hit) != 0) {
    self->base.pos = hit.point;
    self->normal = hit.normal;
    const ml::mlVec east{pos->x + kCorner, pos->y, pos->z};
    const ml::mlVec west{pos->x - kCorner, pos->y, pos->z};
    const ml::mlVec north{pos->x, pos->y, pos->z + kCorner};
    const ml::mlVec south{pos->x, pos->y, pos->z - kCorner};
    uint32_t all = static_cast<uint32_t>(effectPinataEvolveTestGround(surface, &east, &hit));
    all &= static_cast<uint32_t>(effectPinataEvolveTestGround(surface, &west, &hit));
    all &= static_cast<uint32_t>(effectPinataEvolveTestGround(surface, &south, &hit));
    all &= static_cast<uint32_t>(effectPinataEvolveTestGround(surface, &north, &hit));
    unsuitable = false;
    if (all != 0) {
      unsuitable = hit.point.y < kLowestGround;
      if (!unsuitable) {
        self->normal = (self->normal + hit.normal) * 0.5f;
        if (self->normal.y < kFlatEnough) {
          unsuitable = true;
        } else {
          const float liftX = self->normal.x * kLift;
          self->base.pos = {liftX + self->base.pos.x, self->base.pos.y + self->normal.y * kLift, self->base.pos.z + self->normal.z * kLift};
          const bool isStrong = self->strong != 0;
          const uint32_t seed = NextRandomSeed();
          const float base = isStrong ? kStrongTime : kWeakTime;
          self->timer = RandomUnit(seed) * 2.0f + base;
        }
      }
    }
  }
  if (unsuitable) {
    self->base.pos = *pos;
    self->timer = kNoTime;
  }
  scene::sceneObjHitUnlock(hits);
  self->texture = static_cast<db::dbTexture_s*>(asset::assetManOpen(aid));
  self->amount = 0.0f;
  return self;
}
DETIP_NATIVE(sub_824C2D08, effectPinataDarkenGround__effectPinataDarkenGround);

// effectPinataDarkenGround::tick(this, dt): its timer counted down with the scene's clock (1 once it runs out); in its
// last five seconds the darkness falls to a fifth of the time left, before that it grows by 1.2 a scene second up to 1
// (0.7 for the strong kind). The frame's dt is not used.
int32_t effectPinataDarkenGround__tick(effectPinataDarkenGround* self, [[maybe_unused]] float dt) {
  scene::sceneTime_s* clock = app::appSceneGetTime(self->base.scene);
  if (scene::sceneTimerCountDown(clock, &self->timer) != 0) {
    return 1;
  }
  const float left = self->timer;
  if (left < kFadeOutTime) {
    const float fade = left * kFadeOutRate;
    self->amount = std::min(self->amount, fade);
    return 0;
  }
  const bool strong = self->strong != 0;
  float step = 0.0f;
  if (!(scene::sceneTimeGetPause(clock) > step)) {
    step = scene::sceneTimeGetScale(clock) * app::appGetDeltaTick();
  }
  const float grown = self->amount + step * kFadeInRate;
  const float most = strong ? kStrongMost : 1.0f;
  self->amount = std::min(grown, most);
  return 0;
}
DETIP_NATIVE(sub_824C31E0, effectPinataDarkenGround__tick);

}  // namespace detip::native::fx
