// ui_xui_ingame_competition_border, native: CompetitionBorder (scene 108), the border of a pinata competition (the
// show): a loading border with six random tips that turn over on the loading border's tip time, and a sub state of the
// way into and out of the competition lobby (entering, waiting, the show starting, back to the garden, the lobby left).

#include <cstdint>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/obj/obj.h"
#include "game/scene/scene_pinata_saving.h"
#include "game/scene/scene_types.h"
#include "game/support/support_pinata_garden.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_competition/ui_xui_ingame_competition.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kSceneId = 108;

// The sub states.
constexpr uint32_t kSubEnterLobby = 1;
constexpr uint32_t kSubWaiting = 2;
constexpr uint32_t kSubStart = 3;
constexpr uint32_t kSubReturnToGarden = 4;
constexpr uint32_t kSubLeft = 5;
constexpr uint32_t kSubLobbyMessage = 6;

constexpr uint32_t kAbilityLeave = 82;
constexpr uint32_t kAbilityShow = 168;
constexpr uint32_t kButtonMenus[] = {136, 126, 125};

constexpr int32_t kSceneStateLobby = 6;
constexpr int32_t kSceneStateCompetition = 5;
constexpr uint32_t kThreadGarden = 5;
constexpr uint32_t kSessionCompetition = 101;

constexpr uint32_t kMsgLobby = 706;
constexpr uint32_t kMsgIgnored = 128;
constexpr uint32_t kMsgButton = 295;
constexpr int32_t kButtonBack = 81;
constexpr int32_t kButtonLeave = 82;

// A button message (295): the button pressed (its kind first) and the handled word (+12).
struct uiObjMsgButton_s {
  obj::objMsg_s head;
  Ptr<const int32_t> button;  // +4
  Ptr<const void> trigger;    // +8 the action's trigger (supportPinataMsgAction_s): the handled word comes after it
  uint32_t handled;           // +12
};

uiXuiScenePinata_s* SceneOf(uiCompetitionBorder_s* self) {
  return &self->border.scene;
}

void ModifyAbility(uiCompetitionBorder_s* self, uint32_t ability, uint32_t enable) {
  XuiClass_Scene_Pinata__ModifyAbility(SceneOf(self), ability, enable);
}

void ShowButtonMenus(uint32_t show) {
  for (const uint32_t menu : kButtonMenus) {
    uiGameShowButtonMenu(menu, show);
  }
}

// The lobby scene popped (when there is one) and the garden's thread switched to.
void LeaveLobbyScene() {
  app::appScene_s* lobby = app::appSceneGetSceneInState(kSceneStateLobby);
  if (lobby == nullptr) {
    return;
  }
  app::appScenePop(lobby, 0);
  app::appSceneSwitchToThread(kThreadGarden);
}

// The border swoops out and the scene closes once it is done.
void SwoopOutAndClose(uiCompetitionBorder_s* self) {
  Border___MePlayDisappearSwoopOut(&self->border);
  self->showing = 0;
  self->closeWhenDone = 1;
}

// vtbl_CompetitionBorder: the border's table with the competition border's own handlers.
const uiBorderVtable_s* CompetitionBorderVtable() {
  return ClassTable<uiBorderVtable_s>([](uiBorderVtable_s& table) {
    table = *Border_GetVtable();
    table.scene.impl.dispatchMessageMap = CompetitionBorder__DispatchMessageMap;
    table.scene.onInit = +[](uiXuiScene_s* scene, void* init) { return CompetitionBorder__OnInit(SceneAs<uiCompetitionBorder_s>(scene), init); };
    table.scene.onDestroy = +[](uiXuiScene_s* scene) { CompetitionBorder__OnDestroy(SceneAs<uiCompetitionBorder_s>(scene)); };
    table.scene.onTick = +[](uiXuiScene_s* scene, float) { j_Border__OnTick(SceneAs<uiCompetitionBorder_s>(scene)); };
    table.scene.onRender = +[](uiXuiScene_s* scene) { CompetitionBorder__OnDraw(SceneAs<uiCompetitionBorder_s>(scene)); };
    table.scene.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { CompetitionBorder__GameMessageHandler(SceneAs<uiCompetitionBorder_s>(scene), msg); };
    table.appearSweptIn = +[](uiBorder_s* border) { CompetitionBorder___MeAppearSweptIn(reinterpret_cast<uiCompetitionBorder_s*>(border)); };
    table.loadingFinished = +[](uiBorder_s* border) { CompetitionBorder___MeLoadingFinished(reinterpret_cast<uiCompetitionBorder_s*>(border)); };
    table.appearSweptOut = +[](uiBorder_s* border) { CompetitionBorder___MeAppearSweptOut(reinterpret_cast<uiCompetitionBorder_s*>(border)); };
    table.disappearSweptIn = +[](uiBorder_s* border) { CompetitionBorder___MeDisappearSweptIn(reinterpret_cast<uiCompetitionBorder_s*>(border)); };
    table.finished = +[](uiBorder_s* border) { CompetitionBorder___MeFinished(reinterpret_cast<uiCompetitionBorder_s*>(border)); };
  });
}

}  // namespace

// CompetitionBorder::CreateInstance(handle, out): a new competition border (scene 108), no tip yet. kXuiOk, or
// kXuiOutOfMemory.
int32_t CompetitionBorder__CreateInstance(uiXuiHandle object, void** out) {
  uiCompetitionBorder_s* border = AllocInstance<uiCompetitionBorder_s>(out);
  if (border == nullptr) {
    return kXuiOutOfMemory;
  }
  Border__Construct(&border->border, kSceneId);
  border->tip = -1;
  border->border.scene.scene.vtable = &CompetitionBorderVtable()->scene;
  border->border.scene.scene.handle = object;
  *out = border;
  return kXuiOk;
}
DETIP_NATIVE(sub_825E8BE8, CompetitionBorder__CreateInstance);

// CompetitionBorder::OnInit(this, initData): the border set up with leaving and the show forbidden, six random tips
// drawn, the second showing, a loading screen counted and a random background shown. Returns 1.
uint32_t CompetitionBorder__OnInit(uiCompetitionBorder_s* self, void* initData) {
  Border__OnInit(&self->border, initData);
  ModifyAbility(self, kAbilityLeave, 0);
  ModifyAbility(self, kAbilityShow, 0);
  self->subState = 0;
  self->showing = 1;
  self->closeWhenDone = 0;
  for (char16_t* tip : self->tips) {
    LoadingBorder_MeGetRandomTipText(tip, kCompetitionBorderTipChars);
  }
  self->tip = 1;
  uint32_t* screens = LoadingBorderGetScreenCount();
  self->tipTime = 0.0f;
  ++*screens;
  char aid[128];
  LoadingBorder_MeGetRandomBackground(aid);
  const void* background = asset::assetManOpen(aid);
  self->background = background;
  uiXuiSystemControlSetTexture_Obj(self->border.scene.scene.handle, background);
  return 1;
}
DETIP_NATIVE(sub_825E8D10, CompetitionBorder__OnInit);

// CompetitionBorder::OnDestroy(this): the border's, the background closed, and the three button menus shown again.
void CompetitionBorder__OnDestroy(uiCompetitionBorder_s* self) {
  Border__OnDestroy(&self->border);
  const void* background = self->background;
  if (background != nullptr) {
    asset::assetManCloseUnitX(asset::meFindUnitByData(background));
    self->background = nullptr;
  }
  ShowButtonMenus(1);
}
DETIP_NATIVE(sub_825E8DC8, CompetitionBorder__OnDestroy);

// CompetitionBorder::ReturnToGarden(this): leaving and the show forbidden, the sub state set to the lobby left, and the
// border swooping in.
void CompetitionBorder__ReturnToGarden(uiCompetitionBorder_s* self) {
  ModifyAbility(self, kAbilityLeave, 0);
  ModifyAbility(self, kAbilityShow, 0);
  CompetitionBorder___MeSetSubState(self, kSubLeft);
  Border___MePlayAppearSwoopIn(&self->border);
  self->showing = 1;
}
DETIP_NATIVE(sub_825E8E40, CompetitionBorder__ReturnToGarden);

// The table's OnTick (j_Border__OnTick): Border's.
void j_Border__OnTick(uiCompetitionBorder_s* self) {
  Border__OnTick(&self->border);
}
DETIP_NATIVE(sub_825E8EA0, j_Border__OnTick);

// CompetitionBorder::OnDraw(this): the tip's time runs on by the frame's seconds; past the tip time the next of the six
// shows.
void CompetitionBorder__OnDraw(uiCompetitionBorder_s* self) {
  // The xui system's frame seconds (its +112, unnamed in ui_xui_types.h).
  const float time = self->border.scene.scene.system->frameSeconds + self->tipTime;
  self->tipTime = time;
  if (LoadingBorderGetTipSeconds() > time) {
    return;
  }
  const uint32_t next = static_cast<uint32_t>(self->tip) + 1;
  self->tipTime = 0.0f;
  self->tip = static_cast<int32_t>(next % kCompetitionBorderTips);
}
DETIP_NATIVE(sub_825E8EA8, CompetitionBorder__OnDraw);

// CompetitionBorder::_MeSetSubState(this, state): 1 enters the lobby and loops, 2 waits (the border in, the button
// menus hidden), 3 starts the show and loops, 4 returns to the garden, 6 tells the lobby scene's controllers (and the
// ui system) message 706 and swoops in.
void CompetitionBorder___MeSetSubState(uiCompetitionBorder_s* self, uint32_t state) {
  self->subState = static_cast<int32_t>(state);
  switch (state) {
    case kSubEnterLobby:
      support::supportPinataCompetitionEnterLobby();
      Border___MePlayLoadingLoop(&self->border);
      break;
    case kSubWaiting:
      ModifyAbility(self, kAbilityShow, 0);
      ModifyAbility(self, kAbilityLeave, 0);
      Border___MePlayAppearSwoopIn(&self->border);
      self->showing = 1;
      ShowButtonMenus(0);
      break;
    case kSubStart:
      support::supportPinataCompetitionStart();
      Border___MePlayLoadingLoop(&self->border);
      break;
    case kSubReturnToGarden:
      CompetitionBorder__ReturnToGarden(self);
      break;
    case kSubLeft:
      break;
    case kSubLobbyMessage: {
      obj::objMsg_s msg;
      obj::objMsgInit(&msg, kMsgLobby);
      app::appScene_s* lobby = app::appSceneGetSceneInState(kSceneStateLobby);
      if (lobby != nullptr) {
        for (ds::dsLinkedListNode_s* node = lobby->control.sentinel.nextPtr; node != nullptr;) {
          auto* child = reinterpret_cast<scene::sceneControlObjInst_s*>(reinterpret_cast<uint8_t*>(node) - offsetof(scene::sceneControlObjInst_s, listNode));
          node = node->nextPtr;
          child->objInstance.func->message(&child->objInstance, &msg);
        }
        uiSystemMessageHandler(&msg);
      }
      Border___MePlayAppearSwoopIn(&self->border);
      self->showing = 1;
      break;
    }
    default:
      break;
  }
}
DETIP_NATIVE(sub_825E8F08, CompetitionBorder___MeSetSubState);

// The border's sub state (+572), which the show's credits read inline.
int32_t CompetitionBorderGetSubState(const uiCompetitionBorder_s* self) {
  return self->subState;
}

// Whether the border shows (+12880), which the lobby reads inline before leaving over a lost link.
int32_t CompetitionBorderGetShowing(const uiCompetitionBorder_s* self) {
  return self->showing;
}

// CompetitionBorder::_MeAppearSweptIn(this): once the border is in: before the show and while waiting it swoops out
// again; at the start the lobby is left (or, before the competition is under way, the lobby scene popped and the
// state back to entering); returning to the garden pops the lobby scene and leaves the competition; on the lobby
// message the lobby scene goes and leaving is allowed; otherwise the competition is left. Each leave swoops out and
// closes the scene.
void CompetitionBorder___MeAppearSweptIn(uiCompetitionBorder_s* self) {
  const uint32_t state = static_cast<uint32_t>(self->subState);
  if (state == 0 || state == kSubWaiting) {
    Border___MePlayAppearSwoopOut(&self->border);
    return;
  }
  if (state == kSubStart) {
    const uint32_t stage = support::supportPinataCompetitionGetStage();
    if (stage < 1) {
      LeaveLobbyScene();
      CompetitionBorder___MeSetSubState(self, kSubEnterLobby);
      return;
    }
    if (stage != 1) {
      return;
    }
    support::supportPinataCompetitionExitLobby(self->border.scene.scene.system->scene, 0);
    SwoopOutAndClose(self);
    return;
  }
  if (state == kSubReturnToGarden) {
    LeaveLobbyScene();
    app::appScene_s* competition = app::appSceneGetSceneInState(kSceneStateCompetition);
    if (competition != nullptr) {
      support::supportPinataCompetitionExitLobby(competition, 0);
    }
    SwoopOutAndClose(self);
    return;
  }
  if (state == kSubLobbyMessage) {
    Border___MePlayDisappearSwoopOut(&self->border);
    self->showing = 0;
    LeaveLobbyScene();
    ModifyAbility(self, kAbilityLeave, 1);
    return;
  }
  // Retail quirk: without a competition scene the lobby is left for no scene.
  support::supportPinataCompetitionExitLobby(app::appSceneGetSceneInState(kSceneStateCompetition), 0);
  SwoopOutAndClose(self);
  scene::scenePinataSavingForceSecondAutoSave();
}
DETIP_NATIVE(sub_825E9098, CompetitionBorder___MeAppearSweptIn);

// CompetitionBorder::_MeAppearSweptOut(this): out before the show, the lobby is entered; out while waiting, the show
// starts.
void CompetitionBorder___MeAppearSweptOut(uiCompetitionBorder_s* self) {
  const int32_t state = self->subState;
  if (state == 0) {
    CompetitionBorder___MeSetSubState(self, kSubEnterLobby);
  } else if (state == static_cast<int32_t>(kSubWaiting)) {
    CompetitionBorder___MeSetSubState(self, kSubStart);
  }
}
DETIP_NATIVE(sub_825E9340, CompetitionBorder___MeAppearSweptOut);

// CompetitionBorder::_MeLoadingFinished(this): entering the lobby, leaving is allowed (and the show, but on a client);
// the border swoops in.
void CompetitionBorder___MeLoadingFinished(uiCompetitionBorder_s* self) {
  if (self->subState == static_cast<int32_t>(kSubEnterLobby)) {
    ModifyAbility(self, kAbilityLeave, 1);
    if (live::liveSessionInstIsClient(kSessionCompetition) == 0) {
      ModifyAbility(self, kAbilityShow, 1);
    }
  }
  Border___MePlayDisappearSwoopIn(&self->border);
  self->showing = 1;
}
DETIP_NATIVE(sub_825E9368, CompetitionBorder___MeLoadingFinished);

// CompetitionBorder::_MeDisappearSweptIn(this): the border swoops out.
void CompetitionBorder___MeDisappearSweptIn(uiCompetitionBorder_s* self) {
  Border___MePlayDisappearSwoopOut(&self->border);
  self->showing = 0;
}
DETIP_NATIVE(sub_825E93D8, CompetitionBorder___MeDisappearSweptIn);

// CompetitionBorder::GameMessageHandler(this, msg): the buttons (295): back (81) leaves for the lobby message state,
// leave (82) for the lobby left; the show (168) marks the session's show asked for, waits when the competition has
// not started yet, and forbids asking again. Each marks the message handled.
void CompetitionBorder__GameMessageHandler(uiCompetitionBorder_s* self, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id == kMsgIgnored || id != kMsgButton) {
    return;
  }
  auto* button = reinterpret_cast<uiObjMsgButton_s*>(msg);
  if (button->button == nullptr) {
    return;
  }
  const int32_t kind = *button->button;
  if (kind == kButtonBack || kind == kButtonLeave) {
    CompetitionBorder___MeSetSubState(self, kind == kButtonBack ? kSubLobbyMessage : kSubLeft);
    button->handled = 1;
    return;
  }
  if (kind != static_cast<int32_t>(kAbilityShow)) {
    return;
  }
  live::liveSessionInstSetStartRequested(live::liveSessionsGetCurrentGroup(), 1);
  if (support::supportPinataCompetitionGetStage() <= 1) {
    CompetitionBorder___MeSetSubState(self, kSubWaiting);
  }
  button->handled = 1;
  ModifyAbility(self, kAbilityShow, 0);
}
DETIP_NATIVE(sub_825E9410, CompetitionBorder__GameMessageHandler);

// CompetitionBorder::_MeFinished(this): the button menus shown again when entering the lobby or after the show, and the
// scene closed when it was waiting to.
void CompetitionBorder___MeFinished(uiCompetitionBorder_s* self) {
  const int32_t state = self->subState;
  if (state == static_cast<int32_t>(kSubEnterLobby) || (state > static_cast<int32_t>(kSubStart) && state <= static_cast<int32_t>(kSubLobbyMessage))) {
    ShowButtonMenus(1);
  }
  if (self->closeWhenDone != 0) {
    XuiClass_Scene__Close(&self->border.scene.scene);
  }
}
DETIP_NATIVE(sub_825E94D8, CompetitionBorder___MeFinished);

}  // namespace detip::native::ui
