// ui_xui_ingame_credits, native: Credits (scene 123), the chocolate coin counter: the number shown counts towards the
// player's coins in the local or the couch player's panel, the scene opening when they change and hiding a few seconds
// after the count is done, unless the ui game holds it open.

#include <cstdint>

#include "core/native.h"
#include "game/ds/ds_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mateminigame.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/player/player.h"
#include "game/player/player_types.h"
#include "game/ui/ui_game.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_border.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_credits.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_credits_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal.h"
#include "game/ui/ui_xui/ui_xui_system.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kSceneCredits = 123;

constexpr float kCloseSeconds = 3.0f;  // 0x8212B3DC
constexpr float kMargin = 75.0f;       // 0x82BF8010
constexpr uint32_t kNotShown = 0xFFFFFFFFu;
constexpr uint32_t kManyCredits = 999999999;  // what the just for fun player sees as its coins

// The scene state the counter tests: below 2 it is shown or opening, 5 closed.
constexpr uint32_t kStateClosing = 2;
constexpr int32_t kStateClosed = 5;

// The can do counters that hide the counter (the current set's +152 and +52).
constexpr uint32_t kCanDoHideA = 152;
constexpr uint32_t kCanDoHideB = 52;

// The scenes whose handle lists, when they hold a scene, keep a held open counter running its timer (31 and 13), and
// the scene stack state that does the same (18).
constexpr uint32_t kBusySceneA = 31;
constexpr uint32_t kBusySceneB = 13;
constexpr int32_t kBusyAppScene = 18;

// The panel flags set before the closed scene shows again: 1, or 2 for the couch player.
constexpr uint32_t kPanelLocal = 1;
constexpr uint32_t kPanelCouch = 2;

// vtbl_Credits (0x82152A50): the pinata scene's table with the counter's OnInit, OnTick and OnOpenShow.
const uiXuiSceneFuncs_s* CreditsTable() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClass_Scene_PinataGetFuncs();
    table.onInit = +[](uiXuiScene_s* scene, void*) { return Credits__OnInit(SceneAs<uiCredits_s>(scene)); };
    table.onTick = +[](uiXuiScene_s* scene, float seconds) { Credits__OnTick(SceneAs<uiCredits_s>(scene), seconds); };
    table.onOpenStart = +[](uiXuiScene_s* scene) { Credits__OnOpenShow(SceneAs<uiCredits_s>(scene)); };
  });
}

// The coins of the player the counter shows (the inlined current player: the tutorial player when the tutorial or the
// just for fun flag is set and there is one, else the local player; the just for fun player shows 999999999). False
// when there is no player.
bool PlayerCredits(uint32_t& credits) {
  const int32_t tutorial = player::playerInstGetTutorialFlag();
  player::playerInst_s* couch = player::playerInstGetTutorialPlayer();
  const int32_t justForFun = player::playerInstGetJustForFunFlag();
  player::playerInst_s* current = player::playerInstGetLocalPlayer();
  if ((tutorial != 0 || justForFun != 0) && couch != nullptr) {
    current = couch;
  }
  if (current == nullptr) {
    return false;
  }
  credits = (justForFun != 0 && current == couch) ? kManyCredits : current->credits;
  return true;
}

// One step of the count from `credits` towards `wanted`: a tenth of the gap and at least 1, never past it. Equal counts
// do nothing.
void StepTowards(uiCredits_s* self, uint32_t wanted, uint32_t credits) {
  uint32_t next = 0;
  if (wanted > credits) {
    uint32_t step = (wanted - credits) / 10u;
    if (static_cast<int32_t>(step) <= 1) {
      step = 1;
    }
    next = credits + step;
    if (!(static_cast<int32_t>(next) < static_cast<int32_t>(wanted))) {
      next = wanted;
    }
  } else if (wanted < credits) {
    uint32_t step = (credits - wanted) / 10u;
    if (static_cast<int32_t>(step) <= 1) {
      step = 1;
    }
    next = credits - step;
    if (static_cast<int32_t>(next) < static_cast<int32_t>(wanted)) {
      next = wanted;
    }
  } else {
    return;
  }
  self->credits = next;
  Credits___MeSetCreditsDisplay(self, next);
}

// Whether a scene's handle list holds a scene: a list with nodes whose first node's handle is not -1.
bool ListBusy(const uiXuiHandleList_s* holder) {
  if (holder == nullptr) {
    return false;
  }
  const ds::dsList_s* list = holder->list;
  if (list == nullptr || list->listSize == 0) {
    return false;
  }
  const auto* first = reinterpret_cast<const uiXuiHandleNode_s*>(list->base.get());
  return static_cast<int32_t>(first->handle) != -1;
}

// The closed scene's panel flags set (the runtime scene object's two words) and the scene shown again.
void ShowAgain(uiCredits_s* self, uint32_t flag) {
  uiXuiSceneSetUnknown48(self->scene.scene.handle, flag);
  uiXuiSceneSetUnknown4C(self->scene.scene.handle, flag);
  self->scene.scene.vtable->show(&self->scene.scene);
}

}  // namespace

// Credits::CreateInstance(handle, out): a new counter (scene 123) with no number shown yet (-1) and 3 seconds on its
// timer; the ui game's credits counts are cleared. kXuiOk, or kXuiOutOfMemory.
int32_t Credits__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiCredits_s>(object, out, kSceneCredits, CreditsTable(), [](uiCredits_s* credits) {
    credits->localText = 0;
    credits->couchText = 0;
    credits->localPanel = 0;
    credits->couchPanel = 0;
    credits->closeTimer = kCloseSeconds;
    credits->credits = kNotShown;
    credits->shown = 0;
    credits->saving = 0;
    *uiGameGetCreditsShowCount() = 0;
    *uiGameGetCreditsSavingCount() = 0;
  });
}
DETIP_NATIVE(sub_825FFD28, Credits__CreateInstance);

// Credits::OnInit(this): the two panels and their texts found, the player's coins shown (0 without a player) and
// counted towards, and the scene kept from the focus. Returns 1.
uint32_t Credits__OnInit(uiCredits_s* self) {
  const uiXuiHandle handle = self->scene.scene.handle;
  uiXuiElementGetChildById(handle, u"local", &self->localPanel);                 // 0x82152A24
  uiXuiElementGetChildById(handle, u"couch", &self->couchPanel);                 // 0x8214AC90
  uiXuiElementGetChildById(self->localPanel, u"text_Credits", &self->localText);  // 0x82152A30
  uiXuiElementGetChildById(self->couchPanel, u"text_Credits", &self->couchText);  // 0x82152A30
  uint32_t credits = 0;
  if (!PlayerCredits(credits)) {
    credits = 0;
  }
  self->credits = credits;
  self->wanted = self->credits;
  Credits___MeSetCreditsDisplay(self, self->credits);
  self->scene.scene.takesFocus = 0;
  return 1;
}
DETIP_NATIVE(sub_825FFDE0, Credits__OnInit);

// Credits::_MeSetCreditsDisplay(this, credits): the number printed into the shared text buffer and set on both panels'
// texts.
void Credits___MeSetCreditsDisplay(uiCredits_s* self, uint32_t credits) {
  char16_t* text = uiTextBuffer();
  text[0] = 0;
  gl::glStringUnicodePrintf(text, kUiTextBufferSize, u"%u", credits);  // 0x82134290
  XuiTextElementSetText(&self->localText, text);
  XuiTextElementSetText(&self->couchText, text);
}
DETIP_NATIVE(sub_825FFEF8, Credits___MeSetCreditsDisplay);

// Credits::OnTick(this, seconds): shown unless the current can do set hides it. When the player's coins change, an open
// or opening scene counts towards them anew (3 seconds on the timer) and a closed one shows again. Held open by the ui
// game while no other scene is busy, the timer stays at 0 and the count goes on (a closed scene shows again). Else,
// while the scene is shown, the count steps on; once it is done and no saving notice keeps it, the timer runs down and
// the scene hides at 0 (not above 0, a NaN too).
void Credits__OnTick(uiCredits_s* self, float seconds) {
  const int32_t set = uiGameCanDoGetCurrentSet();
  const bool hidden = *uiGameCanDoGetCount(set, kCanDoHideA) != 0 || *uiGameCanDoGetCount(set, kCanDoHideB) != 0;
  const uint32_t show = hidden ? 0u : 1u;
  if (static_cast<int32_t>(entity::scenecontrol::mateminigame::XuiElementIsShown(self->scene.scene.handle)) != static_cast<int32_t>(show)) {
    XuiElementSetShow(self->scene.scene.handle, show);
  }
  uint32_t wanted = 0;
  if (!PlayerCredits(wanted)) {
    return;
  }
  const uint32_t counted = self->wanted;
  if (wanted != counted) {
    const uint32_t state = static_cast<uint32_t>(self->scene.scene.state);
    if (state < kStateClosing) {
      const uint32_t credits = self->credits;
      self->wanted = wanted;
      self->closeTimer = kCloseSeconds;
      StepTowards(self, wanted, credits);
      return;
    }
    if (state != static_cast<uint32_t>(kStateClosed)) {
      return;
    }
    ShowAgain(self, kPanelLocal);
    return;
  }
  bool runTimer = true;
  if (self->shown != 0 && appSceneGetSceneById(kBusyAppScene) == nullptr) {
    const uiXuiHandleManager_s* handles = self->scene.scene.system->handleManager;
    if (!ListBusy(handles->lists[kBusySceneA]) && !ListBusy(handles->lists[kBusySceneB])) {
      runTimer = false;
    }
  }
  if (!runTimer) {
    const int32_t state = self->scene.scene.state;
    self->closeTimer = 0.0f;
    if (state != kStateClosed) {
      StepTowards(self, counted, self->credits);
      return;
    }
    ShowAgain(self, self->scene.localPlayer != 0 ? kPanelCouch : kPanelLocal);
    return;
  }
  if (self->scene.scene.state != 0) {
    return;
  }
  const uint32_t credits = self->credits;
  if (counted != credits) {
    StepTowards(self, counted, credits);
    return;
  }
  if (self->saving != 0) {
    return;
  }
  self->closeTimer -= seconds;
  if (self->closeTimer > 0.0f) {
    return;
  }
  self->scene.scene.vtable->hide(&self->scene.scene);
}
DETIP_NATIVE(sub_825FFF68, Credits__OnTick);

// Credits::OnOpenShow(this): for a couch user the scene moves to the safe area's right edge (its width and a margin
// in) and shows the couch panel, else the local panel at the origin; then the scene's own open.
void Credits__OnOpenShow(uiCredits_s* self) {
  ml::mlVec position = {0.0f, 0.0f, 0.0f};
  if (self->scene.localPlayer != 0) {
    float width = 0.0f;
    float height = 0.0f;
    XuiElementGetBounds(self->scene.scene.handle, &width, &height);
    const float edge = uiSafeAreaGetRight() - width;
    position.x = edge - kMargin;
    XuiElementSetShow(self->localPanel, 0);
    XuiElementSetShow(self->couchPanel, 1);
  } else {
    XuiElementSetShow(self->localPanel, 1);
    XuiElementSetShow(self->couchPanel, 0);
  }
  uiXuiElementSetPosition(self->scene.scene.handle, &position);
  XuiClass_Scene__OnOpenShow(&self->scene.scene);
}
DETIP_NATIVE(sub_82600368, Credits__OnOpenShow);

}  // namespace detip::native::ui
