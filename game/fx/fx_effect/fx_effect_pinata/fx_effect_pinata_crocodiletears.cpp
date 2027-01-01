// fx_effect_pinata_crocodiletears, native: a pinata's crocodile tears: drops thrown from its eyes in arcs toward a spot
// on the ground, each drop a perturbation effect of its own (its destructor, tick and messages).

#include <algorithm>
#include <bit>
#include <cmath>

#include "game/fx/fx_effect/fx_effect_support.h"
#include "math/math_trig.h"
#include "core/native.h"
#include "ml/ml_constants.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::fx {

namespace {

constexpr uint32_t kEyeJointA = 7;
constexpr uint32_t kEyeJointB = 6;
constexpr uint32_t kDropFlags = 8;

constexpr float kDropRate = 80.0f;                                // 0x821616C8, drops a second
constexpr float kScatter = 7.0f;                                  // 0x82161188, how far from the spot a drop lands at most
constexpr float kRiseLow = 4.0f;                                  // 0x8216118C, also the drop's lifetime and width to height ratio
constexpr float kGravity = 200.0f;                                // 0x8212D02C
constexpr float kSpeedScale = 100.0f;                             // 0x8215C72C
constexpr float kDropAmount = std::bit_cast<float>(0x3D75C28Fu);  // 0.06, 0x82161880, the perturbation amount
constexpr float kDropSize = std::bit_cast<float>(0x3ECCCCCDu);    // 0.4, 0x820C9F6C
constexpr float kDropGravity = -100.0f;                           // 0x8215C71C
constexpr uint32_t kDropTint = 0xF5F5FFFFu;                       // r, g, b, a bytes
constexpr uint32_t kDropHighlightTint = 0x505050FFu;

}  // namespace

// effectPinataCrocodileTears's vtable (0x82137670): empty draws.
const effectFuncs_s* effectPinataCrocodileTearsGetFuncs() {
  static const effectFuncs_s* const table = NewEffectFuncs({DeletingDestructorSlot<effectPinataCrocodileTears__scalar_deleting_dtor>, TickSlot<effectPinataCrocodileTears__tick>, effectNullDraw, effectNullDraw, SendMsgSlot<effectPinataCrocodileTears__sendMsg>});
  return table;
}

// effectPinataCrocodileTears::`scalar deleting destructor'(this, flags): the destructor, and the memory freed when bit 0
// of flags asks. Returns this.
effectPinataCrocodileTears* effectPinataCrocodileTears__scalar_deleting_dtor(effectPinataCrocodileTears* self, uint32_t flags) {
  return DeletingDestructor(effectPinataCrocodileTears__dtor, self, flags);
}
DETIP_NATIVE(sub_824C23A0, effectPinataCrocodileTears__scalar_deleting_dtor);

// effectPinataCrocodileTears::~effectPinataCrocodileTears(this): its two textures closed, then the base.
void effectPinataCrocodileTears__dtor(effectPinataCrocodileTears* self) {
  db::dbTexture_s* texture = self->texture;
  self->base.vtable = effectPinataCrocodileTearsGetFuncs();
  CloseAsset(texture);
  CloseAsset(self->texture2);
  DestructEffectBase(&self->base);
}
DETIP_NATIVE(sub_824C23F0, effectPinataCrocodileTears__dtor);

// effectPinataCrocodileTears::sendMsg(this, msg): the crying avatar forgotten when it goes (any of the three removal
// messages); a kill ends the tears.
void effectPinataCrocodileTears__sendMsg(effectPinataCrocodileTears* self, const obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id == kMsgAvatarRemoved || id == kMsgAvatarRemovedB || id == kMsgAvatarRemovedC) {
    if (reinterpret_cast<const effectMsgAvatar_s*>(msg)->avatar == self->avatar) {
      self->avatar = nullptr;
    }
    return;
  }
  if (id == kMsgKill) {
    self->ended = 1;
  }
}
DETIP_NATIVE(sub_824C2A40, effectPinataCrocodileTears__sendMsg);

// effectPinataCrocodileTears::tick(this, dt): ends (1) once its avatar has gone; otherwise 80 drops a second are banked
// and each whole one thrown. A coin toss picks the eye (joint 7 or 6) the frame's drops leave from; the start points
// step from where the eyes were when the tears began toward twice their way to where they are now (retail quirk: the
// eyes' start positions are never moved on). Each drop aims at a random point up to 7 units around the target in x and
// y, rises at a random speed and falls under gravity there, and each is aged a little more at its start than the one
// before. Returns the ended flag.
int32_t effectPinataCrocodileTears__tick(effectPinataCrocodileTears* self, float dt) {
  avatar::avatarInst_s* avatar = self->avatar;
  if (avatar == nullptr) {
    return 1;
  }
  self->banked += dt * kDropRate;
  ml::mlVec eyeA;
  ml::mlVec eyeB;
  avatar::avatarAnimJointGetPositionFromRef(avatar, kEyeJointA, &eyeA, 0);
  avatar::avatarAnimJointGetPositionFromRef(self->avatar, kEyeJointB, &eyeB, 0);
  if (self->first != 0) {
    self->eyeA = eyeA;
    self->first = 0;
    self->eyeB = eyeB;
  }
  int32_t count = fpu::ConvertToInt32TowardZero(static_cast<double>(self->banked));
  if (count <= 0) {
    return static_cast<int32_t>(self->ended);
  }
  float delay = 0.0f;
  const float drops = IntToFloat(count);
  self->banked -= drops;
  const float share = 1.0f / drops;
  const float delayStep = share * dt;
  const float step = share * 2.0f;
  const bool fromA = static_cast<int32_t>(NextRandomSeed()) > 0;
  const ml::mlVec stepA = (eyeA - self->eyeA) * step;
  const ml::mlVec stepB = (eyeB - self->eyeB) * step;
  ml::mlVec fromEyeA = self->eyeA;
  ml::mlVec fromEyeB = self->eyeB;
  do {
    fromEyeA += stepA;
    fromEyeB += stepB;
    --count;
    const float angle = RandomUnit() * ml::kTwoPi;
    const float sine = math::mathSin(angle);
    const float cosine = math::mathCos(angle);
    const float distance = RandomUnit() * kScatter;
    const float aimX = self->target.x + sine * distance;
    const float aimY = self->target.y + cosine * distance;
    const ml::mlVec& from = fromA ? fromEyeA : fromEyeB;
    const float rise = std::sqrt((RandomUnit() * 2.0f + kRiseLow) * kGravity);
    const float fall = std::sqrt(std::max(0.0f, (from.y - aimY) * kGravity + rise * rise));
    const float seconds = fall + rise;
    ml::mlVec velocity{(aimX - from.x) * kSpeedScale / seconds, rise, (self->target.z - from.z) * kSpeedScale / seconds};
    KeepAsset(self->texture);
    db::dbTexture_s* texture2 = self->texture2;
    if (texture2 != nullptr) {
      KeepAsset(texture2);
    }
    void* memory = Allocate(sizeof(effectPerturbation));
    if (memory != nullptr) {
      effectPerturbation__effectPerturbation(static_cast<effectPerturbation*>(memory), self->base.scene, kDropFlags, &from, self->texture, self->texture2, kDropAmount, kDropSize, 0.0f, kRiseLow, 0.0f, &velocity, kDropGravity, kRiseLow, kDropTint, kDropHighlightTint, nullptr, delay);
    }
    delay += delayStep;
  } while (count > 0);
  return static_cast<int32_t>(self->ended);
}
DETIP_NATIVE(sub_824C2490, effectPinataCrocodileTears__tick);

}  // namespace detip::native::fx
