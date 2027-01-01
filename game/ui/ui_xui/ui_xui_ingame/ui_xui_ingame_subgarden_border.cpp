// ui_xui_ingame_subgarden_border, native: SubGardenBorder, the border scene of the sub gardens: on the way in it pushes
// the sub garden's script scene behind its loading loop, on the way out it pops the main garden's scene, and it waits
// for the garden's generator to settle before it finishes. The sub garden borders' three tables are made here.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/cursor/cursor.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ambienttune.h"
#include "game/garden/garden.h"
#include "game/generator2/generator2_types.h"
#include "game/scene/scene_pinata_saving.h"
#include "game/support/support_pinata_msg.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_border.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_border_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_subgarden_border.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kSceneSubGardenBorder = 117;
constexpr uint32_t kActivitySubGarden = 17;
constexpr int32_t kFinishCountdown = 100;

// The open sub garden border (0x83E9A1FC).
uiSubGardenBorder_s* g_openBorder = nullptr;

// The other cursor (+24) of the active scene, null along any null.
cursor::cursorInst_s* ActiveCursor() {
  return BorderSceneCursor(BorderActiveScene(), 1);
}

// The sub garden borders' slots shared by the three tables: the appear swept in pushes or pops, the loading finished
// swoops out (a jump to Border::_MePlayDisappearSwoopOut) and the loading is done once the generator settled.
void FillSubGardenSlots(uiBorderVtable_s& table) {
  table.scene.onDestroy = +[](uiXuiScene_s* scene) { SubGardenBorder__OnDestroy(SceneAs<uiSubGardenBorder_s>(scene)); };
  table.appearSweptIn = +[](uiBorder_s* border) { SubGardenBorder___MeAppearSweptIn(reinterpret_cast<uiSubGardenBorder_s*>(border)); };
  table.loadingFinished = Border___MePlayDisappearSwoopOut;
  table.loadingDone = +[](uiBorder_s* border) { return SubGardenBorder___MeCanFinish(reinterpret_cast<uiSubGardenBorder_s*>(border)); };
}

}  // namespace

uiSubGardenBorder_s*& SubGardenBorderOpen() {
  return g_openBorder;
}

const uiBorderVtable_s* SubGardenBorder_GetVtable() {
  return ClassTable<uiBorderVtable_s>([](uiBorderVtable_s& table) {
    table = *Border_GetVtable();
    FillSubGardenSlots(table);
    table.scene.onInit = +[](uiXuiScene_s* scene, void* init) { return SubGardenBorder__OnInit(SceneAs<uiSubGardenBorder_s>(scene), static_cast<const uiSubGardenBorderInit_s*>(init)); };
  });
}

const uiBorderVtable_s* SubGardenBorderArctic_GetVtable() {
  return ClassTable<uiBorderVtable_s>([](uiBorderVtable_s& table) {
    table = *Border_GetVtable();
    FillSubGardenSlots(table);
    table.scene.onInit = +[](uiXuiScene_s* scene, void* init) { return SubGardenBorderMain__OnInit(SceneAs<uiSubGardenBorder_s>(scene), static_cast<const uiSubGardenBorderInit_s*>(init)); };
  });
}

const uiBorderVtable_s* SubGardenBorderMain_GetVtable() {
  return ClassTable<uiBorderVtable_s>([](uiBorderVtable_s& table) {
    table = *Border_GetVtable();
    FillSubGardenSlots(table);
    table.scene.onInit = +[](uiXuiScene_s* scene, void* init) { return SubGardenBorderMain__OnInit(SceneAs<uiSubGardenBorder_s>(scene), static_cast<const uiSubGardenBorderInit_s*>(init)); };
    table.scene.onDestroy = +[](uiXuiScene_s* scene) { SubGardenBorderMain__OnDestroy(SceneAs<uiSubGardenBorder_s>(scene)); };
  });
}

// SubGardenBorder::CreateInstance(handle, out): a new 600 byte sub garden border (scene 117). kXuiOk, or
// kXuiOutOfMemory.
int32_t SubGardenBorder__CreateInstance(uiXuiHandle object, void** out) {
  return BorderCreateInstance<uiSubGardenBorder_s>(object, out, kSceneSubGardenBorder, SubGardenBorder_GetVtable());
}
DETIP_NATIVE(sub_8263FB20, SubGardenBorder__CreateInstance);

// SubGardenBorder::OnInit(this, init): the border set up, the script aid and the thread id taken from the init block,
// a countdown of 100 and no generator yet; the ambient tune leaves the garden. Going in (a thread id), the active
// scene's other cursor, when it is in a scene, opens its default tool and its marker recoils when that fails; going
// out, when the drawn scene has no other cursor, the active scene's other cursor is marked (its +0x504, removeMe). The
// border then counts as the open one and the player's sub garden activity is set. Returns 1.
uint32_t SubGardenBorder__OnInit(uiSubGardenBorder_s* self, const uiSubGardenBorderInit_s* init) {
  Border__OnInit(&self->border, const_cast<uiSubGardenBorderInit_s*>(init));
  if (static_cast<const void*>(self->scriptAid) != static_cast<const void*>(init->scriptAid)) {
    std::memcpy(self->scriptAid, init->scriptAid, sizeof(self->scriptAid));
  }
  self->generator = nullptr;
  self->finishCountdown = kFinishCountdown;
  self->threadId = init->threadId;
  entity::scenecontrol::entitySceneControlPinataAmbientTuneLeaveGarden();
  if (self->threadId != 0) {
    cursor::cursorInst_s* cursor = ActiveCursor();
    // The original names the cursor's +108 a tool being open; it is the cursor's scene.
    if (cursor != nullptr && cursor->base.scene != nullptr) {
      if (cursor::cursorInstOpenToolEx(cursor, 0, 1, 0, nullptr, 0) == 0) {
        cursor::cursorMarkerRecoil(cursor->marker, 1, 0);
      }
    }
  } else {
    const app::appSceneUnit_s* drawn = app::appSceneGetWorkspace()->reallyActiveScene;
    bool drawnHasCursor = false;
    if (drawn != nullptr) {
      drawnHasCursor = BorderSceneCursor(drawn->scene, 1) != nullptr;
    }
    if (!drawnHasCursor) {
      cursor::cursorInst_s* cursor = ActiveCursor();
      if (cursor != nullptr) {
        cursor->removeMe = 1;
      }
    }
  }
  g_openBorder = self;
  support::supportPinataMsg_Send_SetPlayerActivity(kActivitySubGarden, 1);
  return 1;
}
DETIP_NATIVE(sub_8263FB98, SubGardenBorder__OnInit);

// SubGardenBorder::OnDestroy(this): the sub garden activity ended, no sub garden border open any more, the border's.
void SubGardenBorder__OnDestroy(uiSubGardenBorder_s* self) {
  support::supportPinataMsg_Send_SetPlayerActivity(kActivitySubGarden, 0);
  g_openBorder = nullptr;
  Border__OnDestroy(&self->border);
}
DETIP_NATIVE(sub_8263FD80, SubGardenBorder__OnDestroy);

// SubGardenBorder::_MeAppearSweptIn(this): going in, the script scene pushed on the border's thread from the active
// scene (its parent the id of the first unit holding that scene, 0 for none) behind the loading loop; going out, the
// drawn scene popped, the swoop out played, the music player told the main garden is coming back when its tune is the
// main garden's, and a refocus asked for when the saving wants one.
void SubGardenBorder___MeAppearSweptIn(uiSubGardenBorder_s* self) {
  const int32_t threadId = self->threadId;
  if (threadId != 0) {
    app::appScene_s* scene = BorderActiveScene();
    const int32_t parentId = BorderSceneUnitId(scene, 0);
    char aid[128];
    asset::assetDbFindByHash(aid, self->scriptAid);
    app::appScenePush(scene, aid, threadId, 1, 0, 1, parentId);
    Border___MePlayLoadingLoop(&self->border);
    return;
  }
  const app::appSceneUnit_s* drawn = app::appSceneGetWorkspace()->reallyActiveScene;
  app::appScenePop(drawn != nullptr ? drawn->scene.get() : nullptr, 0);
  Border___MePlayDisappearSwoopOut(&self->border);
  entity::scenecontrol::entitySceneControlPinataAmbientTuneInst_s* tune = entity::scenecontrol::entitySceneControlPinataAmbientTuneGetMusicPlayer().base;
  if (tune != nullptr && tune->mode == entity::scenecontrol::kAmbientTuneModeMainGarden) {
    entity::scenecontrol::meReturningToMainGarden(tune);
  }
  scene::scenePinataSavingWorkspace_s* saving = scene::scenePinataSavingGetWorkspace();
  if (saving->autoSaveADone != 0) {
    saving->forceAutoSaveB = 1;
  }
}
DETIP_NATIVE(sub_8263FDC8, SubGardenBorder___MeAppearSweptIn);

// SubGardenBorder::_MeCanFinish(this): the topmost garden's generator found on the first call, with a countdown of its
// maximum starting animals plus 4. Not while the generator has animals waiting for their bundles or, while it still has
// starting animals to make, until the countdown runs out; then the generator's starting animals are cleared with the
// countdown and the border may finish.
uint32_t SubGardenBorder___MeCanFinish(uiSubGardenBorder_s* self) {
  if (self->generator == nullptr) {
    app::appScene_s* top = garden::gardenMainGetTopMostGardenScene();
    garden::gardenMain_s* garden = top != nullptr && top->game != nullptr ? top->game->garden.get() : nullptr;
    // Retail quirk: without a garden the original reads +19216 of guest address 0; natively there is no generator.
    generator2::generator2Generator_s* generator = garden != nullptr ? garden->gen.get() : nullptr;
    self->generator = generator;
    self->finishCountdown = generator != nullptr ? generator->maximumStartingAnimals + 4 : 4;
  }
  generator2::generator2Generator_s* generator = self->generator;
  if (generator == nullptr) {
    self->finishCountdown = 0;
    return 1;
  }
  if (generator->animalsWaitingForBundle > 0) {
    return 0;
  }
  if (generator->startingAnimalsCreate > 0 && self->finishCountdown > 0) {
    self->finishCountdown -= 1;
    return 0;
  }
  generator->startingAnimalsSlots = 0;
  generator->startingAnimalsCreate = 0;
  self->finishCountdown = 0;
  return 1;
}
DETIP_NATIVE(sub_8263FEF0, SubGardenBorder___MeCanFinish);

}  // namespace detip::native::ui
