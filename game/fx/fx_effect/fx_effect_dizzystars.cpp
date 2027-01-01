// fx_effect_dizzystars, native: stars circling a dazed avatar's head (its destructor, tick and messages). Its draw and
// draw set up drive the GPU and are not native.

#include <algorithm>
#include <bit>

#include "game/fx/fx_effect/fx_effect_support.h"
#include "core/native.h"
#include "ml/ml_constants.h"

namespace detip::native::fx {

namespace {

constexpr uint32_t kHeadJoint = 4;

constexpr float kFadeInRate = 2.0f;                               // 0x820E6F80, a second
constexpr float kHeadRise = std::bit_cast<float>(0x3ECCCCCDu);    // 0.4, 0x820C9F6C, of the circle's size above the head joint
constexpr float kHeadLift = std::bit_cast<float>(0x3E99999Au);    // 0.3, 0x8210AA10, more
constexpr float kBodyRise = std::bit_cast<float>(0x3F99999Au);    // 1.2, 0x821611E8, of the avatar's height above its position
constexpr float kSpinRate = 3.5f;                                 // 0x821614E4, radians a second

}  // namespace

// effectDizzyStars's vtable (0x821199FC). Its draw set up and draw drive the GPU.
const effectFuncs_s* effectDizzyStarsGetFuncs() {
  static const effectFuncs_s* const table = NewEffectFuncs({DeletingDestructorSlot<effectDizzyStars__vector_deleting_dtor>, TickSlot<effectDizzyStars__tick>, nullptr, nullptr, SendMsgSlot<effectDizzyStars__sendMsg>});
  return table;
}

// effectDizzyStars::`vector deleting destructor'(this, flags): the destructor, and the memory freed when bit 0 of flags
// asks. Returns this.
effectDizzyStars* effectDizzyStars__vector_deleting_dtor(effectDizzyStars* self, uint32_t flags) {
  return DeletingDestructor(effectDizzyStars__dtor, self, flags);
}
DETIP_NATIVE(sub_82215CB8, effectDizzyStars__vector_deleting_dtor);

// effectDizzyStars::~effectDizzyStars(this): its texture closed, then the base.
void effectDizzyStars__dtor(effectDizzyStars* self) {
  db::dbTexture_s* texture = self->texture;
  self->base.vtable = effectDizzyStarsGetFuncs();
  CloseAsset(texture);
  DestructEffectBase(&self->base);
}
DETIP_NATIVE(sub_82215D08, effectDizzyStars__dtor);

// effectDizzyStars::sendMsg(this, msg): when its avatar goes the avatar is forgotten and the stars end; a kill ends
// them too.
void effectDizzyStars__sendMsg(effectDizzyStars* self, const obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id == kMsgAvatarRemoved) {
    if (reinterpret_cast<const effectMsgAvatar_s*>(msg)->avatar != self->avatar) {
      return;
    }
    self->avatar = nullptr;
    self->ending = 1;
    return;
  }
  if (id == kMsgKill) {
    self->ending = 1;
  }
}
DETIP_NATIVE(sub_82216448, effectDizzyStars__sendMsg);

// effectDizzyStars::tick(this, dt): ending stars fade out by dt a second and end (1) once gone, others fade in at 2 a
// second up to 1. With an avatar they sit over its head joint, or over its position by 1.2 of its height when it has
// none, and they turn at 3.5 radians a second.
int32_t effectDizzyStars__tick(effectDizzyStars* self, float dt) {
  if (self->ending != 0) {
    self->alpha -= dt;
    if (!(self->alpha > 0.0f)) {
      return 1;
    }
  } else {
    const float grown = dt * kFadeInRate + self->alpha;
    self->alpha = std::min(1.0f, grown);
  }
  avatar::avatarInst_s* avatar = self->avatar;
  if (avatar != nullptr) {
    ml::mlVec& pos = self->base.pos;
    if (avatar::avatarAnimJointGetPositionFromRef(avatar, kHeadJoint, &pos, 0) != 0) {
      pos.y = pos.y + self->size * kHeadRise + kHeadLift;
    } else {
      avatar::avatarPosGet(self->avatar, &pos);
      const float height = AvatarHeight(self->avatar);
      pos.y += height * kBodyRise;
    }
  }
  const float turned = self->angle + dt * kSpinRate;
  self->angle = turned;
  if (turned > ml::kTwoPi) {
    self->angle = turned - ml::kTwoPi;
  }
  return 0;
}
DETIP_NATIVE(sub_82215D98, effectDizzyStars__tick);

}  // namespace detip::native::fx
