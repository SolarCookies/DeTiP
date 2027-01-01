// ui_xui_ingame_shop_border, native: ShopBorder, the shop's border scene: it opens the shop's service scene behind its
// loading loop, steps through its substates as the border comes and goes, and counts itself in the current can do
// set's open views.

#include <cstdint>

#include "core/native.h"
#include "game/garden/garden.h"
#include "game/scene/scene_access.h"
#include "game/scene/scene_pinata_saving.h"
#include "game/ui/ui_game/ui_game_shop.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_border.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_border_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_shop/ui_xui_ingame_shop_border.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_shop/ui_xui_ingame_shop_border_pending.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kSceneShopBorder = 85;
constexpr int32_t kShopSceneIdBase = 36;  // a shop's service scene is the unit of id shop + 36
constexpr int32_t kSceneIdNone = 29;      // what the garden's thread is when the topmost garden scene has no unit
constexpr uint32_t kSceneModeLeaving = 9;

// The can do counters the shop border keeps (offsets in a 248 byte set) and the total.
constexpr uint32_t kViewsServices = 24;
constexpr uint32_t kViewsClosing = 28;
constexpr uint32_t kViewsShops = 184;
constexpr uint32_t kViewsTotal = 244;

// The shortcut the shop was entered by (0x83DBDC90).
int32_t g_shortcut = 0;

// A count of the current set and the total, one up.
void CountView(uint32_t counter) {
  const int32_t set = uiGameCanDoGetCurrentSet();
  if (set == 0 || set == 1) {
    *uiGameCanDoGetCount(set, counter) += 1;
    *uiGameCanDoGetCount(set, kViewsTotal) += 1;
  }
}

// A count of the current set and the total, one down where above 0.
void UncountView(uint32_t counter) {
  const int32_t set = uiGameCanDoGetCurrentSet();
  if (set != 0 && set != 1) {
    return;
  }
  int32_t* count = uiGameCanDoGetCount(set, counter);
  if (*count > 0) {
    *count -= 1;
  }
  int32_t* total = uiGameCanDoGetCount(set, kViewsTotal);
  if (*total > 0) {
    *total -= 1;
  }
}

uiXuiFocusManager_s* FocusManager(const uiShopBorder_s* self) {
  return self->border.scene.scene.system->focusManager;
}

// ShopBorder's table (0x821581E0): Border's with the shop border's handlers.
const uiBorderVtable_s* ShopBorderVtable() {
  return ClassTable<uiBorderVtable_s>([](uiBorderVtable_s& table) {
    table = *Border_GetVtable();
    table.scene.onInit = +[](uiXuiScene_s* scene, void* init) { return ShopBorder__OnInit(SceneAs<uiShopBorder_s>(scene), static_cast<const uiShopBorderInit_s*>(init)); };
    table.scene.onDestroy = +[](uiXuiScene_s* scene) { ShopBorder__OnDestroy(SceneAs<uiShopBorder_s>(scene)); };
    table.appearSweptIn = +[](uiBorder_s* border) { ShopBorder___MeAppearSweptIn(reinterpret_cast<uiShopBorder_s*>(border)); };
    table.loadingFinished = +[](uiBorder_s* border) { ShopBorder___MeLoadingFinished(reinterpret_cast<uiShopBorder_s*>(border)); };
    table.finished = +[](uiBorder_s* border) { ShopBorder___MeFinished(reinterpret_cast<uiShopBorder_s*>(border)); };
  });
}

}  // namespace

int32_t* uiShopBorderGetShortcut() {
  return &g_shortcut;
}

// ShopBorder::CreateInstance(handle, out): a new 592 byte shop border (scene 85). kXuiOk, or kXuiOutOfMemory.
int32_t ShopBorder__CreateInstance(uiXuiHandle object, void** out) {
  return BorderCreateInstance<uiShopBorder_s>(object, out, kSceneShopBorder, ShopBorderVtable());
}
DETIP_NATIVE(sub_82631A38, ShopBorder__CreateInstance);

// ShopBorder::OnInit(this, init): the shop, its service kind and the cursor flag taken, the border's words +548 and +552
// set, the border set up; a service shop shows its border at once and waits (substate 4) without the focus. The border
// counts among the current set's shops. Returns 1.
uint32_t ShopBorder__OnInit(uiShopBorder_s* self, const uiShopBorderInit_s* init) {
  self->shop = init->shop;
  self->service = init->service;
  self->loading = 0;
  self->substate = 0;
  self->otherCursor = init->otherCursor;
  self->border.unknown_548 = 1;
  self->border.unknown_552 = 1;
  Border__OnInit(&self->border, const_cast<uiShopBorderInit_s*>(init));
  const uint32_t service = self->service;
  if (service == 1 || service == 2) {
    Border___MePlayBorderAppear(&self->border);
    self->border.scene.scene.takesFocus = 0;
    self->substate = 4;
  }
  CountView(kViewsShops);
  return 1;
}
DETIP_NATIVE(sub_82631AB0, ShopBorder__OnInit);

// ShopBorder::OnDestroy(this): the border's, the marker of the cursor that opened the shop refocused, and the border
// uncounted unless its scene is leaving (mode 9).
void ShopBorder__OnDestroy(uiShopBorder_s* self) {
  Border__OnDestroy(&self->border);
  app::appScene_s* scene = self->border.scene.scene.system->scene;
  // Retail quirk: without a scene the original reads +18944 and +132 of guest address 0; natively nothing happens.
  if (scene == nullptr) {
    return;
  }
  cursor::cursorInst_s* cursor = BorderSceneCursor(scene, self->otherCursor != 0 ? 1 : 0);
  if (cursor != nullptr) {
    cursor::cursorMarkerRefocus(cursor->marker);
  }
  if (app::appSceneGetType(scene) != kSceneModeLeaving) {
    UncountView(kViewsShops);
  }
}
DETIP_NATIVE(sub_82631B88, ShopBorder__OnDestroy);

// ShopBorder::_MeSetSubstate(this, substate): leaving substate 2 or 4 gives the scene the focus back, leaving 3 uncounts
// the service view; then the new substate: 1 opens the shop's service scene behind the loading loop, 2 drops the focus,
// tells the button menu and swoops out, 3 counts the service view and swoops in, 4 drops the focus and swoops out
// unless it is a service shop, 5 and 6 swoop in, 7 pops the service scene (asking for a refocus) and swoops out, 8 pops
// it, counts the border as closing and plays the border's disappearance, 9 swoops the dance's appearance.
void ShopBorder___MeSetSubstate(uiShopBorder_s* self, uint32_t substate) {
  uiXuiScene_s* scene = &self->border.scene.scene;
  const uint32_t old = self->substate;
  if (old == 2 || old == 4) {
    scene->takesFocus = 1;
    XuiFocusManager__GiveFocusTo(FocusManager(self), scene->id);
    scene->focusGiven = 1;
  } else if (old == 3) {
    UncountView(kViewsServices);
  }
  self->substate = substate;
  switch (substate) {
    case 1: {
      char aid[128];
      int32_t sceneId = 0;
      const uint32_t service = self->service;
      app::appScene_s* parent = scene->system->scene;
      uiGameShopOpenService(self->shop, aid, &sceneId);
      g_shortcut = static_cast<int32_t>(service);
      app::appScenePush(parent, aid, sceneId, 1, 0, 1, 0);
      Border___MePlayLoadingLoop(&self->border);
      break;
    }
    case 2:
      XuiFocusManager___MeRemoveHandle(FocusManager(self), scene->id);
      scene->focusGiven = 0;
      XuiButtonMenuProxy__NotifyStateChange(uiGameGetButtonMenuProxy(), scene->id, 0, 1);
      Border___MePlayDisappearSwoopOut(&self->border);
      break;
    case 3:
      CountView(kViewsServices);
      Border___MePlayAppearSwoopIn(&self->border);
      break;
    case 4: {
      XuiFocusManager___MeRemoveHandle(FocusManager(self), scene->id);
      const uint32_t service = self->service;
      scene->focusGiven = 0;
      if (service == 0) {
        Border___MePlayDisappearSwoopOut(&self->border);
      }
      break;
    }
    case 5:
    case 6:
      Border___MePlayAppearSwoopIn(&self->border);
      break;
    case 7: {
      app::appScene_s* service = appSceneGetSceneById(static_cast<int32_t>(self->shop) + kShopSceneIdBase);
      if (service != nullptr) {
        app::appScenePop(service, 0);
      }
      scene::scenePinataSavingWorkspace_s* saving = scene::scenePinataSavingGetWorkspace();
      if (saving->autoSaveADone != 0) {
        saving->forceAutoSaveB = 1;
      }
      Border___MePlayDisappearSwoopOut(&self->border);
      break;
    }
    case 8: {
      app::appScene_s* service = appSceneGetSceneById(static_cast<int32_t>(self->shop) + kShopSceneIdBase);
      if (service != nullptr) {
        app::appScenePop(service, 1);
      }
      CountView(kViewsClosing);
      Border___MePlayBorderDisappear(&self->border);
      break;
    }
    case 9:
      Border___MePlayAppearSwoopOut(&self->border);
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_82631C60, ShopBorder___MeSetSubstate);

// ShopBorder::_MeAppearSweptIn(this): the border has swept in: from substate 0 the service opens (1); from 3 the
// topmost garden scene's thread (29 when it has no unit) runs again and the border waits (4); from 5 the service scene's
// thread runs (2); from 6 the border closes (7).
void ShopBorder___MeAppearSweptIn(uiShopBorder_s* self) {
  switch (self->substate) {
    case 0:
      ShopBorder___MeSetSubstate(self, 1);
      break;
    case 3: {
      app::appScene_s* top = garden::gardenMainGetTopMostGardenScene();
      const int32_t thread = top != nullptr ? BorderSceneUnitId(top, kSceneIdNone) : kSceneIdNone;
      app::appSceneSwitchToThread(thread);
      ShopBorder___MeSetSubstate(self, 4);
      break;
    }
    case 5:
      app::appSceneSwitchToThread(static_cast<int32_t>(self->shop) + kShopSceneIdBase);
      ShopBorder___MeSetSubstate(self, 2);
      break;
    case 6:
      ShopBorder___MeSetSubstate(self, 7);
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_82631F88, ShopBorder___MeAppearSweptIn);

// ShopBorder::_MeLoadingFinished(this): once nothing loads, a service shop swoops the dance's appearance and waits (4),
// a plain one shows its service (2).
void ShopBorder___MeLoadingFinished(uiShopBorder_s* self) {
  if (self->loading != 0) {
    return;
  }
  if (self->service != 0) {
    Border___MePlayAppearSwoopOut(&self->border);
    ShopBorder___MeSetSubstate(self, 4);
  } else {
    ShopBorder___MeSetSubstate(self, 2);
  }
}
DETIP_NATIVE(sub_82632070, ShopBorder___MeLoadingFinished);

// ShopBorder::_MeFinished(this): in substate 7 the border closes; in 8 it is uncounted as closing first.
void ShopBorder___MeFinished(uiShopBorder_s* self) {
  const uint32_t substate = self->substate;
  if (substate == 7) {
    XuiClass_Scene__Close(&self->border.scene.scene);
    return;
  }
  if (substate != 8) {
    return;
  }
  UncountView(kViewsClosing);
  XuiClass_Scene__Close(&self->border.scene.scene);
}
DETIP_NATIVE(sub_826320C8, ShopBorder___MeFinished);

}  // namespace detip::native::ui
