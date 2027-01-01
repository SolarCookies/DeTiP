// fx_effect_pinata_unicornheal, native: a unicorn's healing: a bolt from the unicorn to the pinata it heals (its tick
// and messages, and the bolt set up it shares with the sting).

#include <algorithm>
#include <bit>
#include <cmath>

#include "game/asset/asset.h"
#include "game/fx/fx_effect/fx_effect_support.h"
#include "core/native.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::fx {

namespace {

constexpr float kHeightRatio = std::bit_cast<float>(0x3FA66666u);  // 1.3, 0x821300B0: neither end higher than 1.3 times the other
constexpr float kStrayShare = std::bit_cast<float>(0x3F4CCCCDu);   // 0.8, 0x8204CCD0
constexpr float kRadiusShare = std::bit_cast<float>(0x3F19999Au);  // 0.6, 0x820CC430, of the length, the bounding sphere's radius

}  // namespace

// effectPinataUnicornHeal's vtable (0x821376FC): effectBase's deleting destructor, empty draws.
const effectFuncs_s* effectPinataUnicornHealGetFuncs() {
  static const effectFuncs_s* const table = NewEffectFuncs({DeletingDestructorSlot<effectBase__vector_deleting_dtor>, TickSlot<effectPinataUnicornHeal__tick>, effectNullDraw, effectNullDraw, SendMsgSlot<effectPinataUnicornHeal__sendMsg>});
  return table;
}

// effectPinataUnicornHeal::sendMsg(this, msg): the unicorn or the pinata it heals forgotten when it goes (any of the
// three removal messages); a kill ends the effect.
void effectPinataUnicornHeal__sendMsg(effectPinataUnicornHeal* self, const obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id == kMsgAvatarRemoved || id == kMsgAvatarRemovedB || id == kMsgAvatarRemovedC) {
    const avatar::avatarInst_s* avatar = reinterpret_cast<const effectMsgAvatar_s*>(msg)->avatar;
    if (avatar == self->unicorn) {
      self->unicorn = nullptr;
      return;
    }
    if (avatar == self->pinata) {
      self->pinata = nullptr;
    }
    return;
  }
  if (id == kMsgKill) {
    self->ended = 1;
  }
}
DETIP_NATIVE(sub_824C6FE0, effectPinataUnicornHeal__sendMsg);

// effectPinataSting::initBolt(this, from, to, aid, level, time): a bolt between two points. Level makes neither end
// higher than 1.3 times the other first. Its points stray by a tenth of its length, its width is a quarter of it, its
// texture opened from aid, and the effect sits halfway along drawn at any distance with a radius of 0.6 of the length.
// The original takes the points in r7 and r8; r4 to r6 hold what the caller has there and are not read.
void effectPinataSting__initBolt(effectPinataSting* self, ml::mlVec* from, ml::mlVec* to, const uint8_t* aid, uint32_t level, float time) {
  if ((level & 0xFF) != 0) {
    const float fromY = from->y;
    const float toMost = fromY * kHeightRatio;
    to->y = std::min(to->y, toMost);
    const float fromMost = to->y * kHeightRatio;
    from->y = std::min(fromY, fromMost);
  }
  const ml::mlVec delta = *from - *to;
  self->from = *from;
  self->to = *to;
  const float length = Length(delta);
  const float eighth = length * 0.125f;
  self->width = length * 0.25f;
  self->stray = eighth * kStrayShare;
  effectPinataSting__randomisePoints(self);
  self->timeLeft = time;
  db::dbTexture_s* texture = static_cast<db::dbTexture_s*>(asset::assetManOpen_821D1CD0(aid));
  const ml::mlVec centre = (*to + *from) * 0.5f;
  self->base.radius = length * kRadiusShare;
  self->texture = texture;
  self->base.flags |= kEffectAnyDistance;
  self->base.pos = centre;
}
DETIP_NATIVE(sub_824C6E00, effectPinataSting__initBolt);

// effectPinataUnicornHeal::tick(this, dt): the ended word, which ends the effect when nonzero.
int32_t effectPinataUnicornHeal__tick(effectPinataUnicornHeal* self, [[maybe_unused]] float dt) {
  return static_cast<int32_t>(self->ended);
}
DETIP_NATIVE(sub_824C6FD8, effectPinataUnicornHeal__tick);

}  // namespace detip::native::fx
