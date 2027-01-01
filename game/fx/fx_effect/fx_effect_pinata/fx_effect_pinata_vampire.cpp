// fx_effect_pinata_vampire, native: a vampire pinata's bite: eight tumbling models drawn from its victim to its mouth
// (its constructor, destructor, tick, messages and draw).

#include <bit>

#include "game/asset/asset.h"
#include "game/cam/cam.h"
#include "game/fx/fx_draw.h"
#include "game/fx/fx_effect/fx_effect_support.h"
#include "game/gl/gl_model.h"
#include "game/ml/ml_angle.h"
#include "game/ml/ml_mtx.h"
#include "game/ml/ml_mtx/ml_mtx_stack.h"
#include "ml/ml_matstack.h"
#include "core/native.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::fx {

namespace {

constexpr uint32_t kEffectList = 17;
constexpr uint32_t kMouthJoint = 5;

constexpr float kDropSpacing = -0.125f;                             // 0x82161358, how far behind each other the drops start
constexpr float kSpinRange = 10.0f;                                 // 0x8210A9F4, also the step back of a drop with no victim
constexpr float kSpinLow = 5.0f;                                    // 0x820E6E90
constexpr float kVictimRise = std::bit_cast<float>(0x3E99999Au);    // 0.3, 0x8210AA10, of the victim's size
constexpr float kSpeed = std::bit_cast<float>(0x3F19999Au);         // 0.6, 0x820CC430, of the way a second

constexpr ml::mlVec kNoCameraPos{0.0f, 0.0f, 0.0f};  // mlVecConstOrigin, 0x820EB760

}  // namespace

// effectPinataVampire's vtable (0x82137710): an empty draw set up, the drops' draw.
const effectFuncs_s* effectPinataVampireGetFuncs() {
  static const effectFuncs_s* const table = NewEffectFuncs({DeletingDestructorSlot<effectPinataVampire__scalar_deleting_dtor>, TickSlot<effectPinataVampire__tick>, effectNullDraw, DrawSlot<effectPinataVampire__draw>, SendMsgSlot<effectPinataVampire__sendMsg>});
  return table;
}

// effectPinataVampire::`scalar deleting destructor'(this, flags): the destructor, and the memory freed when bit 0 of
// flags asks. Returns this.
effectPinataVampire* effectPinataVampire__scalar_deleting_dtor(effectPinataVampire* self, uint32_t flags) {
  return DeletingDestructor(effectPinataVampire__dtor, self, flags);
}
DETIP_NATIVE(sub_824C74A0, effectPinataVampire__scalar_deleting_dtor);

// effectPinataVampire::~effectPinataVampire(this): its model killed, then the base.
void effectPinataVampire__dtor(effectPinataVampire* self) {
  self->base.vtable = effectPinataVampireGetFuncs();
  gl::glModelKill(self->model);
  DestructEffectBase(&self->base);
}
DETIP_NATIVE(sub_824C74F0, effectPinataVampire__dtor);

// effectPinataVampire::sendMsg(this, msg): either of its two avatars forgotten when it goes (any of the three removal
// messages).
void effectPinataVampire__sendMsg(effectPinataVampire* self, const obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id != kMsgAvatarRemoved && id != kMsgAvatarRemovedB && id != kMsgAvatarRemovedC) {
    return;
  }
  const avatar::avatarInst_s* avatar = reinterpret_cast<const effectMsgAvatar_s*>(msg)->avatar;
  if (avatar == self->vampire) {
    self->vampire = nullptr;
  }
  if (avatar == self->victim) {
    self->victim = nullptr;
  }
}
DETIP_NATIVE(sub_824C7888, effectPinataVampire__sendMsg);

// effectPinataVampire::effectPinataVampire(this, scene, vampire, victim, tag): the drops' model made from the stats
// asset of tag, the eight drops spaced an eighth apart behind the start with random spin speeds of -5 to 5 a second,
// and the model shown from the main camera. Returns this.
effectPinataVampire* effectPinataVampire__effectPinataVampire(effectPinataVampire* self, app::appScene_s* scene, avatar::avatarInst_s* vampire, avatar::avatarInst_s* victim, const char* tag) {
  effectBase__effectBase(&self->base, scene, kEffectList);
  self->vampire = vampire;
  self->victim = victim;
  self->base.vtable = effectPinataVampireGetFuncs();
  uint8_t aid[obj::kAidSize];
  asset::statsCommonGetStatsAidFromTag(tag, aid);
  self->model = gl::glModelMake(aid, 1);
  for (uint32_t i = 0; i < kVampireDropCount; ++i) {
    effectPinataVampireDrop_s& drop = self->drops[i];
    drop.along = IntToFloat(static_cast<int32_t>(i)) * kDropSpacing;
    drop.angles = {};
    drop.spin.p = RandomUnit() * kSpinRange - kSpinLow;
    drop.spin.y = RandomUnit() * kSpinRange - kSpinLow;
    drop.spin.r = RandomUnit() * kSpinRange - kSpinLow;
  }
  ml::mlMtx44 identity;
  ml::mlMtxIdentity(&identity);
  const cam::camVirt_s* camera = cam::camMainGetWorkspace()->virtCam;
  const ml::mlVec* view = camera != nullptr ? &camera->pos : &kNoCameraPos;
  gl::glModelSetAllVisible(self->model, &identity, 0, view);
  return self;
}
DETIP_NATIVE(sub_824C72C0, effectPinataVampire__effectPinataVampire);

// effectPinataVampire::tick(this, dt): ends (1) once the vampire has gone. The victim's middle (0.3 of its size above
// its position) and the vampire's mouth are followed, and each drop moves 0.6 of the way a second and tumbles; a drop
// past the mouth starts over from the victim, or falls ten back once the victim has gone. Returns 1 when the victim has
// gone and no drop is on its way, else 0.
int32_t effectPinataVampire__tick(effectPinataVampire* self, float dt) {
  if (self->vampire == nullptr) {
    return 1;
  }
  int32_t done = 0;
  avatar::avatarInst_s* victim = self->victim;
  if (victim != nullptr) {
    avatar::avatarPosGet(victim, &self->victimPos);
    const float size = AvatarSize(self->victim);
    self->victimPos.y += size * kVictimRise;
  } else {
    done = 1;
  }
  avatar::avatarAnimJointGetPositionFromRef(self->vampire, kMouthJoint, &self->mouthPos, 0);
  const float step = dt * kSpeed;
  for (effectPinataVampireDrop_s& drop : self->drops) {
    const float moved = step + drop.along;
    drop.along = moved;
    if (moved > 1.0f) {
      drop.along = self->victim != nullptr ? moved - 1.0f : moved - kSpinRange;
    } else if (moved > 0.0f) {
      done = 0;
    }
    const float angle0 = drop.angles.p + drop.spin.p * dt;
    const float angle1 = drop.angles.y + drop.spin.y * dt;
    const float angle2 = drop.angles.r + drop.spin.r * dt;
    drop.angles = {angle0, angle1, angle2};
    drop.angles.r = ml::angle::Mod2PI(angle2);
    drop.angles.y = ml::angle::Mod2PI(angle1);
    drop.angles.p = ml::angle::Mod2PI(angle0);
  }
  return done;
}
DETIP_NATIVE(sub_824C7570, effectPinataVampire__tick);

// effectPinataVampire::draw(this): each drop on its way (along 0 or more) drawn at half size where it is between the
// victim and the mouth, tumbled by its angles, through the thread's matrix stack reset to the identity.
void effectPinataVampire__draw(effectPinataVampire* self) {
  const ml::mlVec scale{0.5f, 0.5f, 0.5f};
  for (effectPinataVampireDrop_s& drop : self->drops) {
    const float along = drop.along;
    if (along < 0.0f) {
      continue;
    }
    const float back = 1.0f - along;
    ml::mlVec pos;
    pos = self->victimPos * back + self->mouthPos * along;
    ml::mlMtxStack_s* stack = ml::mlMtxStackGetThread();
    stack->top = &stack->mtx[0];
    ml::mlMtxIdentity(&stack->mtx[0]);
    ml::matStackPosRotScale(&pos, &drop.angles, 0, &scale);
    const ml::mlMtx44 matrix = *ml::mlMtxStackGetThread()->top;
    gl::glModelDrawWithInvBasisMtx(self->model, &matrix, nullptr, 1, nullptr);
  }
}
DETIP_NATIVE(sub_824C7758, effectPinataVampire__draw);

}  // namespace detip::native::fx
