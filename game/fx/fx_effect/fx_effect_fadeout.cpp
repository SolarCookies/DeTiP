// fx_effect_fadeout, native: an avatar fading out over a time, then (when asked) removed from the scene.

#include "game/fx/fx_effect/fx_effect_support.h"
#include "core/native.h"

namespace detip::native::fx {

// effectFadeOut's vtable (0x82119A24): effectBase's deleting destructor, empty draws.
const effectFuncs_s* effectFadeOutGetFuncs() {
  static const effectFuncs_s* const table = NewEffectFuncs({DeletingDestructorSlot<effectBase__vector_deleting_dtor>, TickSlot<effectFadeOut__tick>, effectNullDraw, effectNullDraw, SendMsgSlot<effectFadeOut__sendMsg>});
  return table;
}

// effectFadeOut::tick(this, dt): the avatar's alpha lowered to the time left over the duration (never raised); at the
// end it is 0 and the avatar removed when the effect was told to. Nonzero when the fade is over or has no avatar.
int32_t effectFadeOut__tick(effectFadeOut* self, float dt) {
  avatar::avatarInst_s* avatar = self->avatar;
  if (avatar == nullptr) {
    return 1;
  }
  self->timeLeft -= dt;
  model::modelInst_s* model = avatar::avatarInstGetFadeModel(avatar);
  const float alpha = self->timeLeft / self->duration;
  if (alpha > 0.0f) {
    if (model != nullptr && !(alpha >= *gl::glModelGetAlpha(model))) {
      *gl::glModelGetAlpha(model) = alpha;
    }
    return 0;
  }
  if (model != nullptr && *gl::glModelGetAlpha(model) > 0.0f) {
    *gl::glModelGetAlpha(model) = 0.0f;
  }
  if (self->removeAfter != 0) {
    scene::sceneAvatarRemoveInstX(self->avatar);
  }
  return 1;
}
DETIP_NATIVE(sub_822170A0, effectFadeOut__tick);

// effectFadeOut::sendMsg(this, msg): the avatar forgotten when it goes.
void effectFadeOut__sendMsg(effectFadeOut* self, const obj::objMsg_s* msg) {
  if (msg->id != kMsgAvatarRemoved) {
    return;
  }
  if (reinterpret_cast<const effectMsgAvatar_s*>(msg)->avatar != self->avatar) {
    return;
  }
  self->avatar = nullptr;
}
DETIP_NATIVE(sub_82217150, effectFadeOut__sendMsg);

}  // namespace detip::native::fx
