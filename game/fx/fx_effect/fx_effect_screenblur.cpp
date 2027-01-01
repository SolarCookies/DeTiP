// fx_effect_screenblur, native: the whole screen blurred, fading in over a time and held: its construction, timing and
// draw (a record of the renderer's, render/post/post_work.h ScreenBlurWork, drawn in the scene effects' stage 3).

#include <memory>

#include "game/app/app_ticker.h"
#include "game/fx/fx_effect/fx_effect_support.h"
#include "game/render/render_device.h"
#include "game/render/render_device_draw.h"
#include "game/scene/scene_control_types.h"
#include "game/scene/scene_types.h"
#include "game/ui/ui_game.h"
#include "ml/ml_scalar.h"
#include "render/post/post_work.h"
#include "core/native.h"
#include "core/native_alloc.h"

namespace detip::native::fx {

namespace {

constexpr uint32_t kScreenBlurList = 23;

}  // namespace

// effectScreenBlur's vtable (0x82119A60): effectBase's deleting destructor, an empty draw set up and messages.
const effectFuncs_s* effectScreenBlurGetFuncs() {
  static const effectFuncs_s* const table = NewEffectFuncs({DeletingDestructorSlot<effectBase__vector_deleting_dtor>, TickSlot<effectScreenBlur__tick>, effectNullDraw, DrawSlot<effectScreenBlur__draw>, effectNullMessage});
  return table;
}

// effectScreenBlur::effectScreenBlur(this, scene, fadeInTime, holdTime, manualTime, holdForever, strength): an effect
// in list 23, faded in at once for no fade in time, always drawn wherever the camera is. Returns this.
effectScreenBlur* effectScreenBlur__effectScreenBlur(effectScreenBlur* self, app::appScene_s* scene, float fadeInTime, float holdTime, uint32_t manualTime, uint32_t holdForever, float strength) {
  effectScreenBlur* blur = EffectAs<effectScreenBlur>(effectBase__effectBase(&self->base, scene, kScreenBlurList));
  blur->fadeInTime = fadeInTime;
  blur->holdTime = holdTime;
  blur->strength = strength;
  blur->manualTime = manualTime;
  blur->holdForever = holdForever;
  blur->base.vtable = effectScreenBlurGetFuncs();
  blur->time = 0.0f;
  blur->faded = fadeInTime == 0.0f ? 1 : 0;
  blur->base.flags = blur->base.flags | kEffectAlwaysInFrustum | kEffectAnyDistance;
  return blur;
}
DETIP_NATIVE(sub_822187F8, effectScreenBlur__effectScreenBlur);

// effectScreenBlur::tick(this, dt): without manual time, tickInternal; else nonzero once faded in and past its hold
// time.
int32_t effectScreenBlur__tick(effectScreenBlur* self, float dt) {
  if (self->manualTime == 0) {
    return effectScreenBlur__tickInternal(self, dt);
  }
  if (self->faded == 0) {
    return 0;
  }
  return self->time >= self->holdTime ? 1 : 0;
}
DETIP_NATIVE(sub_82218908, effectScreenBlur__tick);

// effectScreenBlur::tickInternal(this, dt): the time moved on: fading in until the fade in time (then faded, from 0
// again), then held (for ever when asked) until the hold time. Nonzero when it is over.
int32_t effectScreenBlur__tickInternal(effectScreenBlur* self, float dt) {
  const float time = self->time;
  if (self->faded != 0) {
    if (!(time < self->holdTime)) {
      return 1;
    }
    if (self->holdForever == 0) {
      self->time = time + dt;
    }
    return 0;
  }
  if (time < self->fadeInTime) {
    self->time = time + dt;
    return 0;
  }
  self->faded = 1;
  self->time = 0.0f;
  return 0;
}
DETIP_NATIVE(sub_82218940, effectScreenBlur__tickInternal);

// effectScreenBlur::draw(this): a blur with manual time moves its clock here, by the in game ui's scene's time scale
// times the frame's tick; then the blur drawn over the post surface (ScreenBlurWork) by its amount: while it fades in
// its time over the fade in time, from 0 to 1, once faded in from 1 down to 0 over the hold time. The blur's share is
// its strength times the amount, the scene's one less the amount.
void effectScreenBlur__draw(effectScreenBlur* self) {
  if (self->manualTime != 0) {
    const auto* const alls = static_cast<const scene::sceneControlObjInst_s*>(ui::uiGameGetIngameAllsObj());
    if (alls != nullptr) {
      effectScreenBlur__tickInternal(self, alls->scene->timer.scale * app::appGetDeltaTick());
    }
  }
  // With the screen effects option off the blur's clock above still moves; only its draw is left out (render_device.h).
  if (!render::renderDeviceScreenEffects()) {
    return;
  }
  const bool faded = self->faded != 0;
  const float amount = ml::mlMap(self->time, 0.0f, faded ? self->holdTime : self->fadeInTime, faded ? 1.0f : 0.0f, faded ? 0.0f : 1.0f);
  auto work = std::make_shared<render::post::ScreenBlurWork>();
  work->blur_share = self->strength * amount;
  work->scene_share = 1.0f - amount;
  render::renderDeviceAddWork(render::renderGetDevice(), std::move(work));
}
DETIP_NATIVE(sub_82218DF0, effectScreenBlur__draw);

// The blur made on a block of operator new, as its makers inline it; null when the block is not had.
effectScreenBlur* effectScreenBlurNew(app::appScene_s* scene, uint32_t manualTime, uint32_t holdForever, float fadeInTime, float holdTime, float strength) {
  void* const memory = Allocate(sizeof(effectScreenBlur));
  if (memory == nullptr) {
    return nullptr;
  }
  return effectScreenBlur__effectScreenBlur(static_cast<effectScreenBlur*>(memory), scene, fadeInTime, holdTime, manualTime, holdForever, strength);
}

// The blur let go, as its makers inline it: no longer held for ever, so it ends once held for its hold time.
void effectScreenBlurRelease(effectScreenBlur* blur) {
  blur->holdForever = 0;
}

}  // namespace detip::native::fx
