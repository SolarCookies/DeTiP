#include "game/modding/ui/stage/stage_effect.h"

#include <algorithm>
#include <cstddef>
#include <cstring>

#include "game/app/app_scene_types.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar_types.h"
#include "game/fx/fx.h"
#include "game/fx/fx_draw.h"
#include "game/fx/fx_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/render/render_effects.h"
#include "game/scene/scene_types.h"

namespace detip::native::modding::ui {

namespace {

// As a scene is made with (scene_main_construct.cpp): how many emitters each of its lists holds, and its effects' lists.
constexpr uint32_t kSlots[fx::kEmitterLists] = {10, 5, 5, 50, 20, 15};
constexpr uint32_t kListsBefore = 3;  // the lists drawn before the see through part of a scene
constexpr float kRest = 0.6f;         // between two times
constexpr float kLongestStep = 0.1f;
constexpr float kMeasured = 1.5f;     // how much of an effect is played through to find the room it takes
constexpr float kMeasureStep = 1.0f / 30.0f;

template <typename T>
T* MakeCleared(uint32_t count = 1) {
  return static_cast<T*>(gl::glMemAllocCleared(static_cast<uint32_t>(sizeof(T)) * count));
}

}  // namespace

std::unique_ptr<EffectOnStage> EffectOnStage::Open(const std::string& name, std::string* why) {
  std::unique_ptr<EffectOnStage> made(new EffectOnStage());
  asset::statsCommonGetStatsAidFromTag(name.c_str(), made->aid_);
  if (asset::assetDbExists(made->aid_) == 0) {
    *why = name + " is not installed";
    return nullptr;
  }
  if (!made->Start()) {
    *why = name + " makes nothing by itself";
    return nullptr;
  }
  made->Measure();
  made->Restart();
  return made;
}

EffectOnStage::EffectOnStage() : scene_(MakeCleared<app::appScene_s>()) {
  scene_->timer.scene = scene_;
  scene_->timer.scale = 1.0f;
  scene_->effect.scene = scene_;
  scene_->effect.lists = MakeCleared<fx::effectNode_s>(scene::kSceneEffectLists);
  scene_->objhit.scene = scene_;
  scene_->partition._common.scene = scene_;
  scene_->sfx.isPaused = 1;
  scene_->sfx.lock.lockedThread = -1;
  scene_->sfxOneShot.isPaused = 1;
  scene_->sfxOneShot.lock.lockedThread = -1;
  scene_->fxNextGen.scene = scene_;
  scene_->fxNextGen.lastHandle = -1;
  for (uint32_t i = 0; i < fx::kEmitterLists; ++i) {
    fx::fxNextGenEmitterGroup_s* const group = MakeCleared<fx::fxNextGenEmitterGroup_s>();
    group->slots = MakeCleared<Ptr<fx::fxNextGenEmitter_s>>(kSlots[i]);
    group->sorted = MakeCleared<fx::fxNextGenSortEntry_s>(kSlots[i]);
    group->count = static_cast<int32_t>(kSlots[i]);
    scene_->fxNextGen.lists[i] = group;
  }
}

EffectOnStage::~EffectOnStage() {
  Clear();
  for (Ptr<fx::fxNextGenEmitterGroup_s>& group : scene_->fxNextGen.lists) {
    gl::glMemFree(group->slots.get());
    gl::glMemFree(group->sorted.get());
    gl::glMemFree(group.get());
  }
  gl::glMemFree(scene_->effect.lists.get());
  gl::glMemFree(scene_);
}

// As a scene lets go of them (scene_main_destruct.cpp): an emitter held by its children goes after them, and children
// may be in another list than what holds them.
void EffectOnStage::Clear() {
  bool freed;
  do {
    freed = false;
    for (Ptr<fx::fxNextGenEmitterGroup_s>& group : scene_->fxNextGen.lists) {
      for (int32_t i = 0; i < group->count; ++i) {
        fx::fxNextGenEmitter_s* const emitter = group->slots[i];
        if (emitter != nullptr && emitter->held == 0) {
          fx::fxNextGenEmitterFree(emitter);
          group->slots[i] = nullptr;
          freed = true;
        }
      }
    }
  } while (freed);
  for (uint32_t i = 0; i < scene::kSceneEffectLists; ++i) {
    fx::effectNode_s& head = scene_->effect.lists[i];
    while (head.next != nullptr) {
      auto* const effect = reinterpret_cast<fx::effectBase*>(reinterpret_cast<uint8_t*>(head.next.get()) - offsetof(fx::effectBase, node));
      effect->vtable->deletingDestructor(effect, 1);
    }
  }
}

bool EffectOnStage::Start() {
  avatar::dbOpCodeRunTime_s where{};
  where.flags = avatar::kRunTimeHasWp | avatar::kRunTimeHasPYR;
  where.pyr = turned_;
  scene_->fxNextGen.lastHandle = -1;
  fx::fxNextGenSceneExecAsset(&scene_->fxNextGen, aid_, &where);
  over_ = 0.0f;
  return scene_->fxNextGen.lastHandle != -1;
}

void EffectOnStage::Restart() {
  Clear();
  Start();
}

void EffectOnStage::Turn(const ml::mlRot_s& turned) {
  if (std::memcmp(&turned, &turned_, sizeof(turned)) != 0) {
    turned_ = turned;
    Restart();
  }
}

// Played through unseen, each particle a ball of its size.
void EffectOnStage::Measure() {
  bool any = false;
  for (float at = 0.0f; at < kMeasured; at += kMeasureStep) {
    Step(kMeasureStep);
    for (const Ptr<fx::fxNextGenEmitterGroup_s>& group : scene_->fxNextGen.lists) {
      for (int32_t i = 0; i < group->count; ++i) {
        fx::fxNextGenEmitter_s* const emitter = group->slots[i];
        for (int32_t particle = 0; emitter != nullptr && particle < emitter->maxParticles; ++particle) {
          const fx::fxNextGenParticle_s& one = *fx::EmitterParticle(emitter, particle);
          if (one.state != fx::kParticleAlive) {
            continue;
          }
          const fabric::ui::Vec3 place{one.dynamics.pos.x, one.dynamics.pos.y, one.dynamics.pos.z};
          const float size = emitter->sizeScale * one.dynamics.size;
          const fabric::ui::Vec3 low{place.x - size, place.y - size, place.z - size};
          const fabric::ui::Vec3 high{place.x + size, place.y + size, place.z + size};
          about_.low = any ? fabric::ui::Vec3{std::min(about_.low.x, low.x), std::min(about_.low.y, low.y), std::min(about_.low.z, low.z)} : low;
          about_.high = any ? fabric::ui::Vec3{std::max(about_.high.x, high.x), std::max(about_.high.y, high.y), std::max(about_.high.z, high.z)} : high;
          any = true;
        }
      }
    }
  }
}

void EffectOnStage::Tick(float seconds) {
  seconds = std::min(seconds, kLongestStep);
  over_ = Step(seconds) ? 0.0f : over_ + seconds;
  if (over_ > kRest) {
    Restart();
  }
}

// Every emitter moved on. Whether there is something to see or yet to come.
bool EffectOnStage::Step(float seconds) {
  scene_->timer.elapsedSecs += seconds;
  particles_ = 0;
  bool there = false;
  for (Ptr<fx::fxNextGenEmitterGroup_s>& group : scene_->fxNextGen.lists) {
    for (int32_t i = 0; i < group->count; ++i) {
      fx::fxNextGenEmitter_s* const emitter = group->slots[i];
      if (emitter == nullptr) {
        continue;
      }
      if (fx::fxNextGenEmitterTickSecs(scene_, emitter, seconds) == 0) {
        fx::fxNextGenEmitterFree(emitter);
        group->slots[i] = nullptr;
        continue;
      }
      particles_ += emitter->liveCount;
      there |= emitter->liveCount > 0 || emitter->spawnPeriod >= 0.0f;
    }
  }
  return there;
}

void EffectOnStage::Draw(const StageView& view, bool after) {
  render::renderEffectsBeginOffscreen(view.Pass());
  for (uint32_t i = after ? kListsBefore : 0; i < (after ? fx::kEmitterLists : kListsBefore); ++i) {
    fx::fxEmitterGroupDraw(scene_->fxNextGen.lists[i], 0);
  }
  render::renderEffectsEnd();
}

}  // namespace detip::native::modding::ui
