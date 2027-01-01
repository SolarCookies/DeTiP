// TiP/FxEmitter: an effect of the game's played where the component is. It's the component's object that carries it
// (mod_avatar.h), as every avatar of the game's carries its effects, so it follows whatever the component is on.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <format>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>

#include "game/avatar/avatar.h"
#include "game/avatar/avatar_emitter_support.h"
#include "game/modding/avatars/avatars.h"
#include "game/modding/avatars/component_values.h"
#include "game/modding/avatars/game_objects.h"
#include "game/modding/avatars/mod_avatar.h"
#include "game/modding/avatars/object_patches.h"

namespace detip::native::modding::avatars {

namespace {

using avatar::avatarInst_s;
using fabric::content::ComponentContext;

constexpr std::string_view kEmitterPrefix = "aid_fxemitter_";
constexpr float kShortestWait = 0.1f;

// The effect is where the object is, turned as it is, and stays on it.
constexpr uint32_t kFlagRotation = 0x4;
constexpr uint32_t kFollowing = avatar::kEmitterFlagFollowPosition | avatar::kEmitterFlagFollowRotation | kFlagRotation;
constexpr int32_t kNoLocator = -1;
constexpr int32_t kNoEffect = -1;
// The least share of its own rate an effect that comes in releases particles at.
constexpr float kLeastShare = 0.02f;

struct Effect {
  bool active = false;
  bool looping = false;
  float every = 1.0f;
  uint8_t aid[avatar::kAidSize] = {};
  ComesInWithLook ramp;
};

// A row of an object's matrix is one of its axes, as long as its scale.
float AxisLength(const ml::mlMtx44& basis, int axis) {
  return std::hypot(basis.m[axis][0], basis.m[axis][1], basis.m[axis][2]);
}

class EmitterWork : public PartWork {
 public:
  explicit EmitterWork(const Effect& effect) : effect_(effect) {}

  void Entered(avatarInst_s& object) override {
    in_scene_ = true;
    if (effect_.active) {
      Play(object);
    }
  }

  void Tick(avatarInst_s& object, float seconds) override {
    ComeIn(object);
    if (!effect_.active || !effect_.looping || Plays(object)) {
      return;
    }
    waited_ += seconds;
    if (waited_ >= effect_.every) {
      Play(object);
    }
  }

  void Left(avatarInst_s& object) override {
    in_scene_ = false;
    Stop(object);
  }

  // Another effect stops this one; one switched on starts at once.
  void Set(avatarInst_s& object, const Effect& effect) {
    const bool restarts = effect.active != effect_.active || std::memcmp(effect.aid, effect_.aid, sizeof(effect.aid)) != 0;
    effect_ = effect;
    if (!restarts || !in_scene_) {
      return;
    }
    Stop(object);
    if (effect_.active) {
      Play(object);
    }
  }

 private:
  // The object carries nothing else, and lets an effect go once it has played out.
  static bool Plays(const avatarInst_s& object) {
    return object._emitter.insertList.nextPtr != nullptr || object._emitter.activeList.nextPtr != nullptr;
  }

  void Play(avatarInst_s& object) {
    waited_ = 0.0f;
    const ml::mlMtx44& basis = object._mtx.basis;
    const float scale = (AxisLength(basis, 0) + AxisLength(basis, 1) + AxisLength(basis, 2)) / 3.0f;
    avatar::avatarEmitterInsertFromAidLocator(&object, effect_.aid, kNoLocator, kFollowing, nullptr, scale);
  }

  // While a pinata's look comes in, its effect releases fewer particles: the time between two is the effect's own over the
  // look's share. The effect's program sets that time, so what isn't as it was left here is the program's.
  void ComeIn(const avatarInst_s& object) {
    const float share = std::max(effect_.ramp.Share(), kLeastShare);
    if (share >= 1.0f && period_ == 0.0f) {
      return;
    }
    const auto* const unit = reinterpret_cast<const avatar::avatarEmitterUnit_s*>(object._emitter.activeList.nextPtr.get());
    if (unit == nullptr || unit->emitterRef == kNoEffect) {
      return;
    }
    fx::fxNextGenEmitter_s& effect = *avatar::emitter::FxEmitter(object.scene, static_cast<uint32_t>(unit->emitterRef));
    if (effect.spawnPeriod <= 0.0f) {
      return;  // it releases them all at once, or none any more
    }
    if (effect.spawnPeriod != left_at_) {
      period_ = effect.spawnPeriod;
    }
    effect.spawnPeriod = period_ / share;
    effect.timer = std::min(effect.timer, effect.spawnPeriod);
    left_at_ = effect.spawnPeriod;
    if (share >= 1.0f) {
      period_ = 0.0f;
    }
  }

  static void Stop(avatarInst_s& object) { avatar::avatarEmitterReleaseAll(&object); }

  Effect effect_;
  bool in_scene_ = false;
  float waited_ = 0.0f;
  float period_ = 0.0f;   // the effect's own time between particles, 0 while it isn't changed
  float left_at_ = 0.0f;  // and what it was last set to
};

Effect EffectOf(const ComponentContext& context) {
  const std::string name = ValueOf<std::string>(context.properties, "emitter");
  if (name.contains('/')) {
    throw std::runtime_error(std::format("{} is an effect of a mod's, which the game can't play yet: name one of the game's (TiP/Effects)", name));
  }
  Effect effect{.active = ValueOf<bool>(context.properties, "active") && !name.empty(), .looping = ValueOf<bool>(context.properties, "looping"), .every = std::max(FloatOf(context.properties, "every"), kShortestWait), .ramp = ComesInWithLook(context)};
  if (!name.empty()) {
    AidOf(name, kEmitterPrefix, effect.aid);
  }
  return effect;
}

}  // namespace

void AttachEmitter(ComponentContext& context) {
  MakePart(HostOf(context), {.id = context.id, .at = context.local, .work = std::make_unique<EmitterWork>(EffectOf(context))});
}

void ApplyEmitter(ComponentContext& context) {
  if (avatarInst_s* const object = Find(context.id)) {
    static_cast<EmitterWork*>(WorkOf(object))->Set(*object, EffectOf(context));
  }
}

}  // namespace detip::native::modding::avatars
