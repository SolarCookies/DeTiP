// fx_effect_starflare, native: a sparkling flare at a point (its constructor, destructor and tick). Its draw and draw
// set up drive the GPU and are not native.

#include "game/asset/asset.h"
#include "game/fx/fx_effect/fx_effect_support.h"
#include "core/native.h"

namespace detip::native::fx {

namespace {

constexpr uint32_t kStarFlareList = 21;

}  // namespace

// effectStarFlare's vtable (0x82119A74): an empty message slot. Its draw set up and draw drive the GPU.
const effectFuncs_s* effectStarFlareGetFuncs() {
  static const effectFuncs_s* const table = NewEffectFuncs({DeletingDestructorSlot<effectStarFlare__scalar_deleting_dtor>, TickSlot<effectStarFlare__tick>, nullptr, nullptr, effectNullMessage});
  return table;
}

// effectStarFlare::`scalar deleting destructor'(this, flags): the destructor, and the memory freed when bit 0 of flags
// asks. Returns this.
effectStarFlare* effectStarFlare__scalar_deleting_dtor(effectStarFlare* self, uint32_t flags) {
  return DeletingDestructor(effectStarFlare__dtor, self, flags);
}
DETIP_NATIVE(sub_82218FC0, effectStarFlare__scalar_deleting_dtor);

// effectStarFlare::~effectStarFlare(this): its texture closed, then the base.
void effectStarFlare__dtor(effectStarFlare* self) {
  db::dbTexture_s* texture = self->texture;
  self->base.vtable = effectStarFlareGetFuncs();
  CloseAsset(texture);
  DestructEffectBase(&self->base);
}
DETIP_NATIVE(sub_82219010, effectStarFlare__dtor);

// effectStarFlare::tick(this, dt): its timer counted down with the scene's clock; nonzero when it has run out.
int32_t effectStarFlare__tick(effectStarFlare* self, [[maybe_unused]] float dt) {
  return scene::sceneTimerCountDown(app::appSceneGetTime(self->base.scene), &self->timer) != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_822190A0, effectStarFlare__tick);

// effectStarFlare::effectStarFlare(this, scene, pos, unused, aid, size, timer): a flare of `size` at pos (passed by
// value), its texture opened. Retail quirk: the timer the tick counts down is set to the size, and the timer passed
// is kept beside it unread. Returns this.
effectStarFlare* effectStarFlare__effectStarFlare(effectStarFlare* self, app::appScene_s* scene, ml::mlVec pos, const uint8_t* aid, float size, float timer) {
  effectBase__effectBase(&self->base, scene, kStarFlareList);
  self->base.vtable = effectStarFlareGetFuncs();
  db::dbTexture_s* texture = static_cast<db::dbTexture_s*>(asset::assetManOpen_821D1CD0(aid));
  self->size = size;
  self->timer = size;
  self->texture = texture;
  self->time = timer;
  self->base.pos = pos;
  return self;
}
DETIP_NATIVE(sub_82218F20, effectStarFlare__effectStarFlare);

}  // namespace detip::native::fx
