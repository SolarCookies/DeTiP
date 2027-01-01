// scene_effect, native: the scene's running effects, kept in lists by kind: ticking them (an effect that is done is
// deleted), drawing a stage of them, sending them messages, and the rain splash on the camera.

#include "game/scene/scene_control.h"

#include <bit>
#include <cstddef>
#include <iterator>

#include "game/asset/asset.h"
#include "game/asset/asset_aid.h"
#include "game/draw/draw_device_pending.h"
#include "game/fx/fx.h"
#include "game/render/render_device.h"
#include "game/render/render_device_draw.h"
#include "game/fx/fx_types.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/scene/scene_control_pending.h"
#include "game/scene/scene_types.h"
#include "core/native.h"
#include "core/profile.h"
#include "core/native_alloc.h"

namespace detip::native::scene {

namespace {

// The bit of a deleting destructor's flags that frees the effect.
constexpr uint32_t kDeleteFree = 1;

// The effect a node of its list belongs to.
fx::effectBase* EffectOf(fx::effectNode_s* node) {
  return reinterpret_cast<fx::effectBase*>(reinterpret_cast<uint8_t*>(node) - offsetof(fx::effectBase, node));
}

// The layers each stage draws (g_sceneEffectStageLayers, 0x82BF17E0: the first and the end of each; the table's third
// word is not read). Layers 0 and 1 never draw.
struct StageLayers {
  uint32_t first;
  uint32_t end;
};
constexpr StageLayers kStageLayers[] = {{2, 6}, {6, 20}, {20, 22}, {22, 24}, {24, 27}};

// The pass of the frame each stage draws into natively (docs/re/effects.md 4.1: stage 0 after the opaque emitters,
// before the depth after the opaque pass is kept; stages 1 and 2 around the emitters after the scene's copy; stage 3
// into the post surface after the depth of field and fog; stage 4 after the exposure and bloom).
constexpr render::PassId kStagePasses[] = {render::PassId::kSceneEffects0, render::PassId::kParticlesAfterCopy, render::PassId::kParticlesAfterCopy, render::PassId::kSceneEffects3, render::PassId::kSceneEffects4};
static_assert(std::size(kStagePasses) == std::size(kStageLayers));

// D3DBLEND_ONE and D3DBLENDOP_ADD.
constexpr uint32_t kBlendOne = 1;
constexpr uint32_t kBlendOpAdd = 0;

// The alpha blend a stage starts with and puts back after each layer that drew: the alpha blended apart from the
// colour, one and one, added. The original also writes the colour's factors back into the blend control registers
// from the device's shadow of them (one and zero while blending is off); natively the device keeps its colour factors
// as they are.
void ResetStageAlphaBlend(gpu::D3DDevice* device) {
  render::renderDeviceSetSeparateAlphaBlendEnable(device, 1);
  render::renderDeviceSetSrcBlendAlpha(device, kBlendOne);
  render::renderDeviceSetDestBlendAlpha(device, kBlendOne);
  render::renderDeviceSetBlendOpAlpha(device, kBlendOpAdd);
}

// The rain splash on the camera: a perturbation effect drawn after the depth of field and never culled, its amount,
// least size and the most it grows by, its least life and the share of its life before it fades, and its tints.
constexpr uint32_t kSplashFlags = 3;
constexpr float kSplashAmount = std::bit_cast<float>(0xBD23D70Au);     // 0x82161C78, -0.04
constexpr float kSplashSize = std::bit_cast<float>(0x3E99999Au);       // 0x8210AA10, 0.3
constexpr float kSplashSizeRange = std::bit_cast<float>(0x3ECCCCCCu);  // 0x82161C4C, 0.4
constexpr float kSplashLifetime = 3.0f;                                // 0x8212B3DC, plus up to 2
constexpr float kSplashFadeFraction = std::bit_cast<float>(0x3F4CCCCDu);  // 0x8204CCD0, 0.8
constexpr uint32_t kSplashTint = 0xFFFFFFFFu;                          // r, g, b, a bytes
constexpr uint32_t kSplashHighlightTint = 0x282828FFu;

// The calling thread's random seed stepped once, as the original inlines it: a float in [1, 2) from the new seed.
float NextRandomInOneToTwo() {
  uint32_t* const seed = ml::mlRndGetGlobalPtr();
  const uint32_t next = *seed * ml::rnd::kMultiplier + ml::rnd::kIncrement;
  *seed = next;
  return std::bit_cast<float>((next & ml::rnd::kMantissa) | ml::rnd::kOneExponent);
}

}  // namespace

// sceneEffectsTick(effectsWorkspace): unless the scene's time stands still or does not move, every effect ticks by the
// scene's time step; those that are done are deleted.
void sceneEffectsTick(sceneEffectsWorkspace_s* effectsWorkspace) {
  DETIP_ZONE("sceneEffectsTick");
  const app::appScene_s* const scene = effectsWorkspace->scene;
  if (scene->timer.pauseTimer > 0.0f) {
    return;
  }
  const float delta = scene->timer.scale * app::appGetDeltaTick();
  if (!(delta > 0.0f)) {
    return;
  }
  fx::effectNode_s* const lists = effectsWorkspace->lists;
  for (uint32_t i = 0; i < kSceneEffectLists; ++i) {
    fx::effectNode_s* node = lists[i].next;
    while (node != nullptr) {
      fx::effectBase* const effect = EffectOf(node);
      const int32_t done = effect->vtable->tick(effect, delta);
      node = node->next;
      if (done != 0) {
        effect->vtable->deletingDestructor(effect, kDeleteFree);
      }
    }
  }
}
DETIP_NATIVE(sub_8225EB80, sceneEffectsTick);

// sceneEffectsDrawStage(lists, stage): the effects of the stage's layers drawn, in list order: for each layer that has a
// visible effect, the first such effect's draw set up runs once, then each visible effect draws (the original hands
// the draw no device). The alpha blend is reset first and after every layer that drew. Natively the stage's draws on
// the main device go into the stage's pass of the frame, the pass open before put back after; an effect class whose
// draw (or set up) is not native yet draws nothing.
void sceneEffectsDrawStage(fx::effectNode_s* lists, uint32_t stage) {
  if (lists == nullptr || stage >= std::size(kStageLayers)) {
    return;
  }
  gpu::D3DDevice* const device = render::renderGetDevice();
  const render::PassId opened = device != nullptr ? device->draw.mainPass : render::PassId::kCount;
  render::renderDeviceSetMainPass(device, kStagePasses[stage]);
  ResetStageAlphaBlend(device);
  for (uint32_t layer = kStageLayers[stage].first; layer < kStageLayers[stage].end; ++layer) {
    bool drew = false;
    for (fx::effectNode_s* node = lists[layer].next; node != nullptr; node = node->next) {
      fx::effectBase* const effect = EffectOf(node);
      if (effect->visible == 0) {
        continue;
      }
      const fx::effectFuncs_s* const funcs = effect->vtable;
      if (!drew) {
        if (funcs->preDrawSetup != nullptr) {
          funcs->preDrawSetup(effect, device);
        }
        drew = true;
      }
      if (funcs->draw != nullptr) {
        funcs->draw(effect, nullptr);
      }
    }
    if (drew) {
      ResetStageAlphaBlend(device);
    }
  }
  render::renderDeviceSetMainPass(device, opened);
}
DETIP_NATIVE(sub_82217178, sceneEffectsDrawStage);

// The visibility of every effect worked out for the frame (the loop meOpaquePass runs first; sceneEffectPrepareVisibility).
void sceneEffectsPrepareVisibility(fx::effectNode_s* lists) {
  if (lists == nullptr) {
    return;
  }
  for (uint32_t i = 0; i < kSceneEffectLists; ++i) {
    for (fx::effectNode_s* node = lists[i].next; node != nullptr; node = node->next) {
      fx::sceneEffectPrepareVisibility(EffectOf(node));
    }
  }
}

// sceneEffectsBroadcastMessage(effectsWorkspace, msg): msg sent to every effect.
void sceneEffectsBroadcastMessage(sceneEffectsWorkspace_s* effectsWorkspace, obj::objMsg_s* msg) {
  fx::effectNode_s* const lists = effectsWorkspace->lists;
  for (uint32_t i = 0; i < kSceneEffectLists; ++i) {
    for (fx::effectNode_s* node = lists[i].next; node != nullptr; node = node->next) {
      fx::effectBase* const effect = EffectOf(node);
      effect->vtable->sendMsg(effect, msg);
    }
  }
}
DETIP_NATIVE(sub_8225EC48, sceneEffectsBroadcastMessage);

// sceneEffectCreateCameraSplash(scene, perturbationAid, highlightAid): a rain drop splashing on the camera when
// perturbationAid is a valid asset id: a perturbation effect (after the depth of field, never culled) with its texture
// and highlightAid's when valid, at a random point in x and y from -1 to 1, of size 0.3 to 0.7, living 3 to 5 seconds
// and fading over the last fifth.
void sceneEffectCreateCameraSplash(app::appScene_s* scene, const char* perturbationAid, const char* highlightAid) {
  if (!asset::IsAid(perturbationAid)) {
    return;
  }
  db::dbTexture_s* const texture = static_cast<db::dbTexture_s*>(asset::assetManOpen(perturbationAid));
  db::dbTexture_s* const highlight = asset::IsAid(highlightAid) ? static_cast<db::dbTexture_s*>(asset::assetManOpen(highlightAid)) : nullptr;
  ml::mlVec pos;
  pos.x = (NextRandomInOneToTwo() - 1.0f) * 2.0f - 1.0f;
  const float yRandom = NextRandomInOneToTwo();
  pos.z = 0.0f;
  pos.y = (yRandom - 1.0f) * 2.0f - 1.0f;
  const float sizeRandom = NextRandomInOneToTwo();
  const float lifeRandom = NextRandomInOneToTwo();
  void* const memory = Allocate(sizeof(fx::effectPerturbation));
  if (memory == nullptr) {
    return;
  }
  const float lifeUnit = lifeRandom - 1.0f;
  const float sizeUnit = sizeRandom - 1.0f;
  const float size = sizeUnit * kSplashSizeRange + kSplashSize;
  const float lifetime = lifeUnit * 2.0f + kSplashLifetime;
  fx::effectPerturbation__effectPerturbation(static_cast<fx::effectPerturbation*>(memory), scene, kSplashFlags, &pos, texture, highlight, kSplashAmount, size, 0.0f, lifetime, kSplashFadeFraction, nullptr, 0.0f, 1.0f, kSplashTint, kSplashHighlightTint, nullptr, 0.0f);
}
DETIP_NATIVE(sub_8225ECB8, sceneEffectCreateCameraSplash);

}  // namespace detip::native::scene

namespace detip::native::app {

// The scene's effect list heads (the effect workspace's lists).
fx::effectNode_s* appSceneGetEffectLists(appScene_s* scene) {
  return scene->effect.lists;
}

}  // namespace detip::native::app
