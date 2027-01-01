// scene_obj_draw_opaque, native: the scene's main pass (meOpaquePass 0x82264E38, meOpaqueModelsPass 0x822651E8,
// converted from the IDB): the opaque models job's last recording run into the frame and its next spawned, and the
// particles drawn after the opaque and the transparent models. The passes around the models (docs/native_renderer.md
// 3.4) are the renderer's frame script and the modules' own records; what the original drew here besides the models,
// the weather, the particles and the scene effects' stages (the sky models) waits for them.

#include "core/native.h"
#include "game/fx/fx_draw.h"
#include "game/render/render_effects.h"
#include "game/rendermanager/rendermanager.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_main_pending.h"
#include "game/scenegraph/scenegraph.h"
#include "game/scene/scene_types.h"
#include "game/weather/weather.h"

namespace detip::native::scene {

namespace {

constexpr uint32_t kJobMainOpaque = 3;
constexpr uint32_t kJobMainTransparent = 4;
constexpr int32_t kDrawModeDefault = 0;

// The emitter lists drawn after the opaque models (the first three) and after the transparent ones (the next three).
constexpr uint32_t kFirstOpaqueEmitterList = 0;
constexpr uint32_t kFirstTransparentEmitterList = 3;
constexpr uint32_t kEmitterListsPerPass = 3;

// The scene effect stages these passes draw (sceneEffectsDrawStage): 0 after the opaque emitters, 1 after the rain and
// the snow, 2 after the emitters drawn after the transparent models.
constexpr uint32_t kEffectStageOpaque = 0;
constexpr uint32_t kEffectStageAfterCopy = 1;
constexpr uint32_t kEffectStageAfterEmitters = 2;

// The scene's emitter lists from `first`, three of them, drawn into the effects record of `pass` (fxEmitterGroupDraw on
// the main device, as the console drew them between the jobs' replays).
void DrawEmitterLists(app::appScene_s* scene, uint32_t first, render::PassId pass, uint32_t view) {
  render::renderEffectsBegin(pass);
  for (uint32_t list = first; list < first + kEmitterListsPerPass; ++list) {
    fx::fxEmitterGroupDraw(scene->fxNextGen.lists[list], view);
  }
  render::renderEffectsEnd();
}

}  // namespace

// meTransparentPass(scene) (0x82265480): the transparent models job's last recording run into the frame (the models'
// transparent half and the water, after the scene's copy) and its next spawned, then the rain and the snow, then the
// scene effects' stage 1, the emitter lists 3 to 5 and stage 2. Without the render thread the original drew each
// object itself; natively nothing is drawn then.
void meTransparentPass(app::appScene_s* scene) {
  constexpr uint32_t kView = 0;
  rendermanager::rendermanagerSystemCommonExecuteAndSpawn(scene, kJobMainTransparent, kView, 1, nullptr);
  weather::weatherDrawAfterSceneCopy(&scene->weather);
  sceneEffectsDrawStage(scene->effect.lists, kEffectStageAfterCopy);
  DrawEmitterLists(scene, kFirstTransparentEmitterList, render::PassId::kParticlesAfterCopy, kView);
  sceneEffectsDrawStage(scene->effect.lists, kEffectStageAfterEmitters);
}
DETIP_NATIVE(sub_82265480, meTransparentPass);

// meOpaquePass(scene, pass, sortList): the scene effects' visibility for the frame, the opaque models, seen by view 0
// (the sort list is the index of the view's camera list on the console, 0 always), the emitter lists 0 to 2 and the
// scene effects' stage 0, then the weather before the scene's copy and the transparent half (job 4). Left to the
// modules that draw them: the sky models. Without the render thread (stopped while a scene goes) the original drew
// each object itself; natively nothing is drawn then.
void meOpaquePass(app::appScene_s* scene, [[maybe_unused]] uint32_t pass, [[maybe_unused]] draw::draw25dSortedList_s* sortList) {
  constexpr uint32_t kView = 0;
  sceneEffectsPrepareVisibility(scene->effect.lists);
  scenegraph::scenegraphDrawSetDrawMode(kDrawModeDefault);
  rendermanager::rendermanagerSystemCommonExecuteAndSpawn(scene, kJobMainOpaque, kView, 1, nullptr);
  DrawEmitterLists(scene, kFirstOpaqueEmitterList, render::PassId::kSceneEffects0, kView);
  sceneEffectsDrawStage(scene->effect.lists, kEffectStageOpaque);
  weather::weatherDrawBeforeSceneCopy(&scene->weather);
  meTransparentPass(scene);
}
DETIP_NATIVE(sub_82264E38, meOpaquePass);

}  // namespace detip::native::scene
