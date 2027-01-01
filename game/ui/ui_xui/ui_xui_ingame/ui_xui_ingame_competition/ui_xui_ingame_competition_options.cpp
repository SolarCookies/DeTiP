// ui_xui_ingame_competition_options, native: the competition options scene (live or system link, ranked or not, public
// or private) and the quick search scene, with the XUI message helpers, the button menu text, the camera reticule and
// the pip closing their link neighbours are.

#include <cstdint>

#include "core/native.h"
#include "game/actor/actor_support.h"
#include "game/game_live/game_live.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/scene/scene_control.h"
#include "game/support/support_pinata_garden.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_competition/ui_xui_ingame_competition.h"
#include "ml/ml_fpu.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kTextChars = 2048;
constexpr uint32_t kXmGetEnablestate = 2002;
constexpr uint32_t kNotifyFocus = 2;
constexpr uint32_t kLanguageNoPadLabels = 11;  // the language whose button help shows no pad button

constexpr uint32_t kSceneCameraReticule = 25;
constexpr uint32_t kSceneOptions = 91;
constexpr uint32_t kSceneSearchQuick = 103;
constexpr uint32_t kAbilityBack = 79;
constexpr uint32_t kAbilityAccept = 80;
constexpr uint32_t kAbilityThird = 81;
constexpr uint32_t kAbilityFourth = 82;
constexpr uint32_t kUiStateOptionsCount = 52;
constexpr uint32_t kUiStateShared = 244;
constexpr uint32_t kNetLinkUp = 2;

// The game messages the options handle.
constexpr uint32_t kMsgLiveGone = 130;
constexpr uint32_t kMsgSystemLinkGone = 129;
constexpr uint32_t kMsgUiAction = 295;
constexpr uint32_t kMsgCloseOptions = 660;

// The quick search's states.
constexpr uint32_t kStatusSearching = 1;
constexpr uint32_t kStatusDone = 2;
constexpr uint32_t kStatusJoining = 3;
constexpr uint32_t kStatusJoinFailed = 4;
constexpr int32_t kSearchDone = 2;

// The ranked quick search: its procedure (passed to the search as its context too), its network (Live), its contexts
// (the game type and mode, both 1) and its properties (the game's id, 0xB1FE, and the NAT, both 32 bit values).
constexpr uint32_t kQuickSearchProcedure = 4;
constexpr uint32_t kSearchNetworkLive = 1;
constexpr uint32_t kContextGameType = 0x800A;
constexpr uint32_t kContextGameMode = 0x800B;
constexpr uint32_t kPropertyGameId = 0x10000006;
constexpr uint32_t kPropertyNat = 0x10000011;
constexpr uint32_t kGameId = 0xB1FE;
constexpr uint8_t kDataInt32 = 1;

// A ui action message (295): the action (its kind first) and the handled word (+12).
struct uiObjMsgAction_s {
  obj::objMsg_s head;
  Ptr<const int32_t> action;  // +4
  Ptr<const void> trigger;    // +8 the action's trigger (supportPinataMsgAction_s): the handled word comes after it
  uint32_t handled;           // +12
};

// The close options message (660): nonzero for only a query, and the handled word (+12).
struct uiObjMsgCloseOptions_s {
  obj::objMsg_s head;
  int32_t query;              // +4
  uint32_t unknown_08;
  uint32_t handled;           // +12
};

// An XM_NOTIFY's data: its code (2 a focus change), the element gaining the focus and the one losing it.
struct uiXuiNotifyFocus_s {
  uint32_t code;
  uiXuiHandle gaining;           // +4
  uint32_t unknown_08;
  Ptr<const uiXuiHandle> losing;  // +12
};

// The visual's "Disabled" range played on a control, as the options show a choice that cannot be taken.
void PlayDisabled(uiXuiHandle control) {
  uiXuiControlPlayVisualRangeEx(control, u"Disabled", nullptr, u"Disabled_End", 1);
}

void PlayDisabledSelected(uiXuiHandle control) {
  uiXuiControlPlayVisualRangeEx(control, u"DisabledSelected", nullptr, u"DisabledSelected_End", 1);
}

uiXuiScenePinata_s* SceneOf(uiCompetitionOptions_s* self) {
  return &self->scene;
}

// A label's text from the scene's loc text, set on it.
void SetLabelText(uiCompetitionOptions_s* self, uiXuiHandle* label) {
  char16_t* text = uiTextBuffer();
  XuiClass_Scene_Pinata__GetTextForElement(SceneOf(self), text, kTextChars, label, nullptr);
  uiSetText(*label, text);
}

// The live or system link label shown as it can be chosen (or not), selected while it has the focus.
void ShowLink(uiCompetitionOptions_s* self, uiXuiHandle* label, uint32_t play) {
  CompetitionOptions___MeSetLiveEnabled(self, label, play, static_cast<uint32_t>(uiXuiElementHasFocus(*label)));
}

// A scene taken out of the focus stack as it closes.
void LeaveFocusStack(uiXuiScene_s* scene) {
  if (scene->takesFocus == 0 || scene->focusGiven == 0) {
    return;
  }
  XuiFocusManager___MeRemoveHandle(scene->system->focusManager, scene->id);
  scene->focusGiven = 0;
}

// The competition's scene control instance removed, when there is one.
void RemoveCompetitionControl() {
  Ptr<scene::sceneControlObjInst_s>* slot = &support::supportPinataCompetitionGetWorkspace()->manager;
  if (*slot == nullptr) {
    return;
  }
  scene::sceneControlRemoveInst(*slot);
  *slot = nullptr;
}

// The four abilities of the quick search: accept (80), back (79) and two more, each on or off.
void SetAbilities(uiCompetitionSearchQuick_s* self, uint32_t accept, uint32_t back, uint32_t third, uint32_t fourth) {
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityAccept, accept);
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityBack, back);
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityThird, third);
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityFourth, fourth);
}

// vtbl_CompetitionOptions: the pinata scene's table with the options' message map, init, destroy, open show, closing,
// object removed, navigation and message handler.
const uiXuiSceneFuncs_s* CompetitionOptionsVtable() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClass_Scene_PinataGetFuncs();
    table.impl.dispatchMessageMap = +[](void* scene, uiXuiMessage_s* msg) { return CompetitionOptions__DispatchMessageMap(static_cast<uiCompetitionOptions_s*>(scene), msg); };
    table.onInit = +[](uiXuiScene_s* scene, void* init) { return CompetitionOptions__OnInit(SceneAs<uiCompetitionOptions_s>(scene), static_cast<const uiCompetitionOptionsInit_s*>(init)); };
    table.onDestroy = +[](uiXuiScene_s* scene) { CompetitionOptions__OnDestroy(SceneAs<uiCompetitionOptions_s>(scene)); };
    table.onOpenStart = +[](uiXuiScene_s* scene) { CompetitionOptions__OnOpenShow(SceneAs<uiCompetitionOptions_s>(scene)); };
    table.onCloseStart = +[](uiXuiScene_s* scene, uint32_t) { CompetitionOptions__OnClosing(SceneAs<uiCompetitionOptions_s>(scene)); };
    table.onObjectRemoved = +[](uiXuiScene_s* scene) { CompetitionOptions__OnObjectRemoved(SceneAs<uiCompetitionOptions_s>(scene)); };
    table.onControlNavigate = +[](uiXuiScene_s* scene, uiXuiHandle from, uint32_t to) { return CompetitionOptions__OnControlNavigate(SceneAs<uiCompetitionOptions_s>(scene), from, to); };
    table.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { CompetitionOptions__GameMessageHandler(SceneAs<uiCompetitionOptions_s>(scene), msg); };
  });
}

// The CompetitionSearchQuick table (0x82151F50): the pinata scene's table with the search's init, tick, closing and
// message handler.
const uiXuiSceneFuncs_s* SearchQuickVtable() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClass_Scene_PinataGetFuncs();
    table.onInit = +[](uiXuiScene_s* scene, void* init) { return CompetitionSearchQuick__OnInit(SceneAs<uiCompetitionSearchQuick_s>(scene), static_cast<const uiCompetitionSearchQuickInit_s*>(init)); };
    table.onTick = +[](uiXuiScene_s* scene, float) { CompetitionSearchQuick__OnTick(SceneAs<uiCompetitionSearchQuick_s>(scene)); };
    table.onCloseStart = +[](uiXuiScene_s* scene, uint32_t) { CompetitionSearchQuick__OnClosing(SceneAs<uiCompetitionSearchQuick_s>(scene)); };
    table.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { CompetitionSearchQuick__GameMessageHandler(SceneAs<uiCompetitionSearchQuick_s>(scene), msg); };
  });
}

}  // namespace

// ButtonMenu::_MeGetButtonText(this) (name proposed): the text of the menu's current button (when it shows and is set)
// in its colour, with the pad button that presses it unless the language wants none; an empty text otherwise.
const char16_t* ButtonMenu__MeGetButtonText(uiButtonMenu_s* self) {
  void* button = uiButtonMenuGetCurrentButton(self);
  if (button == nullptr || uiButtonMenuGetShown(self) == 0 || uiButtonMenuButtonIsSet(button) == 0) {
    return u"";
  }
  constexpr const char16_t* kPadLabels[] = {u"A", u"B", u"X", u"Y", u"BACK"};
  char colour[16];
  const char16_t* label = nullptr;
  for (uint32_t pad = 0; pad < 5; ++pad) {
    if (uiButtonMenuGetPadButton(self, pad) == button) {
      ml::mlColourToHexString(uiButtonMenuGetPadColour(self, pad), colour);
      label = kPadLabels[pad];
      break;
    }
  }
  if (label == nullptr) {
    return u"";
  }
  char16_t text[64];
  ButtonMenu___MeUpdateButtonText(self, uiButtonMenuGetTextField(self), uiButtonMenuGetCurrentButton(self), text, 64);
  char16_t* buffer = uiTextBuffer();
  if (loc::locGetLanguage() == static_cast<int32_t>(kLanguageNoPadLabels)) {
    gl::glStringUnicodePrintf(buffer, kTextChars, u"<font color=\"#ff%hs\">%s</font>", colour, text);
  } else {
    gl::glStringUnicodePrintf(buffer, kTextChars, u"<font color=\"#ff%hs\">%s [%s]</font>", colour, text, label);
  }
  return buffer;
}
DETIP_NATIVE(sub_825E85A8, ButtonMenu__MeGetButtonText);

// XuiElementIsShown(element): the element's show state, asked with message 17.
uint32_t XuiElementIsShown_825E8740(uiXuiHandle element) {
  uint32_t shown = 0;
  uiXuiMessage_s msg;
  XuiMessageGetShowstate_825E8780(&msg, &shown);
  uiXuiSendMessage(element, &msg);
  return shown;
}
DETIP_NATIVE(sub_825E8740, XuiElementIsShown_825E8740);

// XuiMessageGetShowstate(msg, data): message 17 with a 4 byte answer.
void XuiMessageGetShowstate_825E8780(uiXuiMessage_s* msg, uint32_t* data) {
  uiXuiMessageInit(msg, kXmGetShowstate);
  uiXuiMessageExtra(msg, data, 4);
}
DETIP_NATIVE(sub_825E8780, XuiMessageGetShowstate_825E8780);

// XuiMessageGetEnablestate(msg, data): message 2002 with a 4 byte answer.
void XuiMessageGetEnablestate_825E87B8(uiXuiMessage_s* msg, uint32_t* data) {
  uiXuiMessageInit(msg, kXmGetEnablestate);
  uiXuiMessageExtra(msg, data, 4);
}
DETIP_NATIVE(sub_825E87B8, XuiMessageGetEnablestate_825E87B8);

// CameraReticule::CreateInstance(handle, out): a new camera reticule (scene 25; it shares the cookie cutter size bar's
// table). kXuiOk, or kXuiOutOfMemory.
int32_t CameraReticule__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiXuiScenePinata_s>(object, out, kSceneCameraReticule, CookieCutterSizebar_GetVtable());
}
DETIP_NATIVE(sub_825E87F0, CameraReticule__CreateInstance);

// CompetitionOptions::CreateInstance(handle, out): a new options scene (scene 91) without labels yet. kXuiOk, or
// kXuiOutOfMemory.
int32_t CompetitionOptions__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiCompetitionOptions_s>(object, out, kSceneOptions, CompetitionOptionsVtable(), [](uiCompetitionOptions_s* options) {
    options->okLabel = 0;
    options->liveLabel = 0;
    options->slLabel = 0;
    options->rankedLabel = 0;
    options->unrankedLabel = 0;
    options->publicLabel = 0;
    options->privateLabel = 0;
  });
}
DETIP_NATIVE(sub_825FC220, CompetitionOptions__CreateInstance);

// CompetitionOptions::DispatchMessageMap(this, msg): a focus notify (XM_NOTIFY 14, code 2) goes to _MeOnFocusChanged,
// the rest to the scene.
int32_t CompetitionOptions__DispatchMessageMap(uiCompetitionOptions_s* self, uiXuiMessage_s* msg) {
  if (msg->id == kXmNotify) {
    const auto* notify = static_cast<const uiXuiNotifyFocus_s*>(msg->data.get());
    if (notify->code == kNotifyFocus) {
      return static_cast<int32_t>(CompetitionOptions__MeOnFocusChanged(self, notify->gaining, notify->losing, &msg->handled));
    }
  }
  return XuiClass_Scene__DispatchMessageMap(SceneOf(self), msg);
}
DETIP_NATIVE(sub_825FC2B0, CompetitionOptions__DispatchMessageMap);

// CompetitionOptions::OnInit(this, initData): the finished callback and its context kept, the labels found and given
// their texts, accepting forbidden, and which links can be chosen worked out from the player's sign in, the network link
// and the session already running. The current ui state's open counts rise. Returns 1.
uint32_t CompetitionOptions__OnInit(uiCompetitionOptions_s* self, const uiCompetitionOptionsInit_s* initData) {
  self->finished = initData->finished;
  self->context = initData->context;
  struct Label {
    uiXuiHandle* field;
    const char16_t* id;
  };
  const Label labels[] = {
      {&self->okLabel, u"okLabel"},
      {&self->liveLabel, u"liveLabel"},
      {&self->slLabel, u"slLabel"},
      {&self->rankedLabel, u"rankedLabel"},
      {&self->unrankedLabel, u"unrankedLabel"},
      {&self->publicLabel, u"publicLabel"},
      {&self->privateLabel, u"privateLabel"},
  };
  for (const Label& label : labels) {
    uiXuiElementGetChildById(self->scene.scene.handle, label.id, label.field);
  }
  SetLabelText(self, &self->okLabel);
  SetLabelText(self, &self->liveLabel);
  SetLabelText(self, &self->slLabel);
  SetLabelText(self, &self->rankedLabel);
  SetLabelText(self, &self->unrankedLabel);
  XuiClass_Scene_Pinata__SetElementLocTextById(SceneOf(self), u"titleLabel", 0);
  XuiClass_Scene_Pinata__SetElementLocTextById(SceneOf(self), u"matchLabel", 0);
  SetLabelText(self, &self->publicLabel);
  SetLabelText(self, &self->privateLabel);
  self->createGame = initData->createGame;
  XuiClass_Scene_Pinata__ModifyAbility(SceneOf(self), kAbilityAccept, 0);
  self->accepted = 0;
  const uint32_t user = uiSystemInstGetLocalUser();
  int32_t noLive = 0;
  if (platform::online::GetSigninState(user) != 0) {
    noLive = platform::online::GetNetLinkState() == kNetLinkUp ? 1 : 0;
  }
  self->noLive = noLive;
  self->noSystemLink = static_cast<int32_t>(support::IsUserOnlineReady(user));
  if (live::liveSessionInstIsActive(0) != 0) {
    const live::liveSessionInst_s* session = live::liveSessionsGetByKey(0);
    if (live::liveSessionInstGetKind(session) == 1) {
      if (live::liveSessionInstGetWord1C8(session) != 0) {
        self->noLive = 0;
      }
    } else {
      self->noSystemLink = 0;
    }
  }
  const int32_t index = uiGameCanDoGetCurrentSet();
  if (index == 0 || index == 1) {
    *uiGameCanDoGetCount(index, kUiStateOptionsCount) += 1;
    *uiGameCanDoGetCount(index, kUiStateShared) += 1;
  }
  return 1;
}
DETIP_NATIVE(sub_825FC2E0, CompetitionOptions__OnInit);

// CompetitionOptions::OnOpenShow(this): joining, the public and private choices shown disabled; the scene's own open;
// then the focus goes to the link that can be chosen and the one that cannot is disabled.
void CompetitionOptions__OnOpenShow(uiCompetitionOptions_s* self) {
  if (self->createGame == 0) {
    PlayDisabled(self->privateLabel);
    PlayDisabled(self->publicLabel);
  }
  XuiClass_Scene__OnOpenShow(&self->scene.scene);
  uiXuiHandle* disabled = nullptr;
  if (self->noSystemLink == 0) {
    uiXuiElementSetFocus(self->slLabel, self->scene.scene.user);
    CompetitionOptions__MeSelect(self);
    self->noSystemLink = 0;
    disabled = &self->liveLabel;
  } else if (self->noLive == 0) {
    uiXuiElementSetFocus(self->liveLabel, self->scene.scene.user);
    CompetitionOptions__MeSelect(self);
    self->noLive = 0;
    disabled = &self->slLabel;
  } else {
    return;
  }
  entity::XuiControlSetEnable(*disabled, 0);
  ShowLink(self, disabled, 1);
}
DETIP_NATIVE(sub_825FC5C8, CompetitionOptions__OnOpenShow);

// CompetitionOptions::OnClosing(this): the finished callback told the choice (1 live, 2 system link, 3 neither; and
// whether private is off), then the scene leaves the focus stack.
void CompetitionOptions__OnClosing(uiCompetitionOptions_s* self) {
  if (self->finished != nullptr) {
    uiCompetitionOptionsFeedback_s feedback;
    if (XuiControlIsEnabled_8262EAD0(self->liveLabel) != 0) {
      feedback.link = 1;
    } else {
      feedback.link = (XuiControlIsEnabled_8262EAD0(self->slLabel) == 0 ? 1u : 0u) + 2u;
    }
    feedback.isPublic = XuiControlIsEnabled_8262EAD0(self->privateLabel) == 0 ? 1u : 0u;
    self->finished(self->context, static_cast<uint32_t>(self->accepted), &feedback);
  }
  LeaveFocusStack(&self->scene.scene);
}
DETIP_NATIVE(sub_825FC6D0, CompetitionOptions__OnClosing);

// CompetitionOptions::GameMessageHandler(this, msg): after the scene's handling, 130 (live gone) and 129 (system link
// gone) rearrange the links, 295 for accepting selects (or closes when the competition cannot be entered), 660 closes
// the scene unless it is only a query.
void CompetitionOptions__GameMessageHandler(uiCompetitionOptions_s* self, obj::objMsg_s* msg) {
  XuiClass_Scene_Pinata__GameMessageHandler(SceneOf(self), msg);
  const uint32_t id = msg->id;
  if (id == kMsgLiveGone) {
    self->noSystemLink = 0;
    entity::XuiControlSetEnable(self->liveLabel, 0);
    ShowLink(self, &self->liveLabel, 1);
    self->noLive = 1;
    entity::XuiControlSetEnable(self->slLabel, 1);
    ShowLink(self, &self->slLabel, 0);
    entity::XuiControlSetEnable(self->publicLabel, 1);
    entity::XuiControlSetEnable(self->unrankedLabel, 1);
    uiXuiElementSetFocus(self->rankedLabel, self->scene.scene.user);
  } else if (id == kMsgSystemLinkGone) {
    self->noSystemLink = 0;
    entity::XuiControlSetEnable(self->liveLabel, 0);
    ShowLink(self, &self->liveLabel, 0);
    uiXuiElementSetFocus(self->rankedLabel, self->scene.scene.user);
  } else if (id == kMsgUiAction) {
    auto* action = reinterpret_cast<uiObjMsgAction_s*>(msg);
    if (action->action == nullptr || *action->action != static_cast<int32_t>(kAbilityAccept)) {
      return;
    }
    if (support::meCanEnterCompetition(nullptr) == 0) {
      XuiClass_Scene__Close(&self->scene.scene);
      return;
    }
    if (CompetitionOptions__MeSelect(self) != 0) {
      XuiClass_Scene_Pinata__ModifyAbility(SceneOf(self), kAbilityAccept, 0);
      action->handled = 1;
    }
  } else if (id == kMsgCloseOptions) {
    auto* close = reinterpret_cast<uiObjMsgCloseOptions_s*>(msg);
    if (close->query != 0) {
      close->handled = 0;
      return;
    }
    RemoveCompetitionControl();
    XuiClass_Scene__Close(&self->scene.scene);
  }
}
DETIP_NATIVE(sub_825FC798, CompetitionOptions__GameMessageHandler);

// CompetitionOptions::_MeSelect(this) (name proposed): the focused label taken: ok accepts and closes; a link or a
// ranking or a privacy choice is enabled with its rival disabled (and the later choices shown as they now can be).
// Returns 1 when something was taken.
uint32_t CompetitionOptions__MeSelect(uiCompetitionOptions_s* self) {
  if (uiXuiElementHasFocus(self->okLabel) != 0) {
    self->accepted = 1;
    XuiClass_Scene__Close(&self->scene.scene);
    return 1;
  }
  const uiXuiHandle live = self->liveLabel;
  if (uiXuiElementHasFocus(live) != 0) {
    entity::XuiControlSetEnable(live, 1);
    entity::XuiControlSetEnable(self->slLabel, 0);
    entity::XuiControlSetEnable(self->rankedLabel, 0);
    if (self->createGame != 0) {
      entity::XuiControlSetEnable(self->privateLabel, 0);
    }
    return 1;
  }
  const uiXuiHandle systemLink = self->slLabel;
  if (uiXuiElementHasFocus(systemLink) != 0) {
    entity::XuiControlSetEnable(systemLink, 1);
    entity::XuiControlSetEnable(self->liveLabel, 0);
    entity::XuiControlSetEnable(self->unrankedLabel, 1);
    PlayDisabled(self->rankedLabel);
    PlayDisabled(self->privateLabel);
    if (self->createGame != 0) {
      entity::XuiControlSetEnable(self->publicLabel, 1);
    }
    return 1;
  }
  const uiXuiHandle ranked = self->rankedLabel;
  if (uiXuiElementHasFocus(ranked) != 0) {
    if (XuiControlIsEnabled_8262EAD0(live) == 0 || XuiControlIsEnabled_8262EAD0(self->publicLabel) == 0) {
      return 0;
    }
    entity::XuiControlSetEnable(self->rankedLabel, 1);
    entity::XuiControlSetEnable(self->unrankedLabel, 0);
    PlayDisabled(self->privateLabel);
    if (self->createGame != 0) {
      entity::XuiControlSetEnable(self->publicLabel, 1);
    }
    return 1;
  }
  if (uiXuiElementHasFocus(self->unrankedLabel) != 0) {
    entity::XuiControlSetEnable(ranked, 0);
    entity::XuiControlSetEnable(self->unrankedLabel, 1);
    if (self->createGame != 0) {
      entity::XuiControlSetEnable(self->privateLabel, 0);
    }
    return 1;
  }
  const uiXuiHandle publicLabel = self->publicLabel;
  if (uiXuiElementHasFocus(publicLabel) != 0) {
    if (self->createGame == 0) {
      return 0;
    }
    entity::XuiControlSetEnable(publicLabel, 1);
    entity::XuiControlSetEnable(self->privateLabel, 0);
    entity::XuiControlSetEnable(self->rankedLabel, 0);
    return 1;
  }
  if (uiXuiElementHasFocus(self->privateLabel) == 0 || self->createGame == 0 || XuiControlIsEnabled_8262EAD0(live) == 0) {
    return 0;
  }
  entity::XuiControlSetEnable(self->publicLabel, 0);
  entity::XuiControlSetEnable(self->privateLabel, 1);
  PlayDisabled(self->rankedLabel);
  return 1;
}
DETIP_NATIVE(sub_825FC960, CompetitionOptions__MeSelect);

// CompetitionOptions::OnObjectRemoved(this): the competition's scene control instance removed and the button menu told
// of the scene's state.
void CompetitionOptions__OnObjectRemoved(uiCompetitionOptions_s* self) {
  RemoveCompetitionControl();
  if (self->scene.actions == nullptr) {
    return;
  }
  XuiButtonMenuProxy_s* proxy = XuiClass_Scene_Pinata___MeGetButtonMenuProxy(SceneOf(self));
  if (proxy != nullptr) {
    XuiButtonMenuProxy__NotifyStateChange(proxy, self->scene.scene.id, 0, 1);
  }
}
DETIP_NATIVE(sub_825FCC50, CompetitionOptions__OnObjectRemoved);

// CompetitionOptions::OnControlNavigate(this, from, to): the navigation steered past the links and choices that cannot
// be taken; when it moves, accepting is allowed for ok or a disabled label and the button help's sound plays. Returns
// the control navigated to.
uiXuiHandle CompetitionOptions__OnControlNavigate(uiCompetitionOptions_s* self, uiXuiHandle from, uiXuiHandle to) {
  uiXuiHandle target = from;
  const uiXuiHandle systemLink = self->slLabel;
  if (from == systemLink) {
    if (self->noLive == 0) {
      target = self->liveLabel;
    }
  } else if (from == self->liveLabel) {
    if (self->noSystemLink == 0) {
      target = systemLink;
    }
  } else if (from == self->rankedLabel) {
    if (XuiControlIsEnabled_8262EAD0(systemLink) != 0) {
      target = self->unrankedLabel;
    }
  } else if (from == self->privateLabel) {
    if (XuiControlIsEnabled_8262EAD0(systemLink) != 0) {
      target = self->publicLabel;
    }
  }
  if (self->createGame == 0 && (target == self->publicLabel || target == self->privateLabel)) {
    target = self->slLabel;
    const uiXuiHandle live = self->liveLabel;
    if (to == target || to == live) {
      target = self->okLabel;
    } else if (self->noSystemLink != 0) {
      target = live;
    }
  }
  if (target == to) {
    return target;
  }
  if (uiXuiHandleIsValid(target) != 0) {
    uint32_t allow;
    if (target == self->okLabel) {
      allow = 1;
    } else {
      allow = XuiControlIsEnabled_825FD080(target) == 0 ? 1u : 0u;
    }
    XuiClass_Scene_Pinata__ModifyAbility(SceneOf(self), kAbilityAccept, allow);
    uiSystemPinataPlayShortDownSfx(uiXuiSystemGetSceneWorkspace(self->scene.scene.system, 0));
  }
  return target;
}
DETIP_NATIVE(sub_825FCCD0, CompetitionOptions__OnControlNavigate);

// CompetitionOptions::_MeOnFocusChanged(this, gaining, losing, handled) (name proposed): the private, ranked and public
// labels show "DisabledSelected" as they gain the focus and "Disabled" as they lose it while they cannot be taken; each
// marks the notify handled. Returns 0.
uint32_t CompetitionOptions__MeOnFocusChanged(uiCompetitionOptions_s* self, uiXuiHandle gaining, const uiXuiHandle* losing, uint32_t* handled) {
  const auto privateBlocked = [self] { return XuiControlIsEnabled_8262EAD0(self->slLabel) != 0 || XuiControlIsEnabled_8262EAD0(self->rankedLabel) != 0 || self->createGame == 0; };
  const auto rankedBlocked = [self] { return XuiControlIsEnabled_8262EAD0(self->slLabel) != 0 || XuiControlIsEnabled_8262EAD0(self->privateLabel) != 0; };
  if (gaining == self->privateLabel && privateBlocked()) {
    PlayDisabledSelected(self->privateLabel);
    *handled = 1;
  }
  if (*losing == self->privateLabel && privateBlocked()) {
    PlayDisabled(self->privateLabel);
    *handled = 1;
  }
  if (gaining == self->rankedLabel && rankedBlocked()) {
    PlayDisabledSelected(self->rankedLabel);
    *handled = 1;
  }
  if (*losing == self->rankedLabel && rankedBlocked()) {
    PlayDisabled(self->rankedLabel);
    *handled = 1;
  }
  const uiXuiHandle publicLabel = self->publicLabel;
  if (*losing == publicLabel && self->createGame == 0) {
    PlayDisabled(publicLabel);
    *handled = 1;
  }
  if (gaining == self->publicLabel && self->createGame == 0) {
    PlayDisabledSelected(self->publicLabel);
    *handled = 1;
  }
  return 0;
}
DETIP_NATIVE(sub_825FCE20, CompetitionOptions__MeOnFocusChanged);

// CompetitionOptions::_MeSetLiveEnabled(this, control, play, selected): a control that cannot be taken shows its
// "Disabled" (or, selected, "DisabledSelected") range when `play` says so, else it is simply disabled.
int32_t CompetitionOptions___MeSetLiveEnabled(uiCompetitionOptions_s*, const uiXuiHandle* control, uint32_t play, uint32_t selected) {
  const uiXuiHandle handle = *control;
  if (selected != 0) {
    if (play != 0) {
      return uiXuiControlPlayVisualRangeEx(handle, u"DisabledSelected", nullptr, u"DisabledSelected_End", 1);
    }
    return entity::XuiControlSetEnable(handle, 0);
  }
  if (play != 0) {
    return uiXuiControlPlayVisualRangeEx(handle, u"Disabled", nullptr, u"Disabled_End", 1);
  }
  return entity::XuiControlSetEnable(handle, 0);
}
DETIP_NATIVE(sub_825FD018, CompetitionOptions___MeSetLiveEnabled);

// XuiControlIsEnabled(control): the control's enable state, asked with message 2002 (the copy whose message init is a
// function of its own).
uint32_t XuiControlIsEnabled_825FD080(uiXuiHandle control) {
  uint32_t enabled = 0;
  uiXuiMessage_s msg;
  XuiMessageGetEnablestate_825FD0C0(&msg, &enabled);
  uiXuiSendMessage(control, &msg);
  return enabled;
}
DETIP_NATIVE(sub_825FD080, XuiControlIsEnabled_825FD080);

// XuiMessageGetEnablestate(msg, data): the copy with the message's init in a function of its own.
void XuiMessageGetEnablestate_825FD0C0(uiXuiMessage_s* msg, uint32_t* data) {
  XuiApi__XuiMessageInit2002(msg);
  uiXuiMessageExtra(msg, data, 4);
}
DETIP_NATIVE(sub_825FD0C0, XuiMessageGetEnablestate_825FD0C0);

// XuiMessageInit2002(msg) (name proposed): a cleared XUIMessage of its own size for message 2002.
void XuiApi__XuiMessageInit2002(uiXuiMessage_s* msg) {
  *msg = uiXuiMessage_s{};
  msg->size = sizeof(uiXuiMessage_s);
  msg->id = kXmGetEnablestate;
}
DETIP_NATIVE(sub_825FD0F8, XuiApi__XuiMessageInit2002);

// CompetitionSearchQuick::CreateInstance(handle, out): a new quick search scene (scene 103). kXuiOk, or
// kXuiOutOfMemory.
int32_t CompetitionSearchQuick__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiCompetitionSearchQuick_s>(object, out, kSceneSearchQuick, SearchQuickVtable(), [](uiCompetitionSearchQuick_s* search) { search->statusHeading = 0; });
}
DETIP_NATIVE(sub_825FD128, CompetitionSearchQuick__CreateInstance);

// CompetitionSearchQuick::OnInit(this, initData): the finished callback and its context kept, the heading found, the
// search started, not joined and no result. Returns 1.
uint32_t CompetitionSearchQuick__OnInit(uiCompetitionSearchQuick_s* self, const uiCompetitionSearchQuickInit_s* initData) {
  self->finished = initData->finished;
  self->context = initData->context;
  uiXuiElementGetChildById(self->scene.scene.handle, u"status_heading", &self->statusHeading);
  CompetitionSearchQuick___MeSetStatus(self, kStatusSearching);
  self->joined = 0;
  self->result = -1;
  return 1;
}
DETIP_NATIVE(sub_825FD1A0, CompetitionSearchQuick__OnInit);

// CompetitionSearchQuick::OnClosing(this): the finished callback told, then the scene leaves the focus stack.
void CompetitionSearchQuick__OnClosing(uiCompetitionSearchQuick_s* self) {
  self->finished(self->context, static_cast<uint32_t>(self->joined), self->result);
  LeaveFocusStack(&self->scene.scene);
}
DETIP_NATIVE(sub_825FD210, CompetitionSearchQuick__OnClosing);

// CompetitionSearchQuick::OnTick(this): a finished search moves the scene on to joining (some results) or done (none).
void CompetitionSearchQuick__OnTick(uiCompetitionSearchQuick_s* self) {
  if (self->status != static_cast<int32_t>(kStatusSearching) || live::liveSearchInstGetState() != kSearchDone) {
    return;
  }
  CompetitionSearchQuick___MeSetStatus(self, *live::liveSearchResultsGetCount() != 0 ? kStatusJoining : kStatusDone);
}
DETIP_NATIVE(sub_825FD280, CompetitionSearchQuick__OnTick);

// CompetitionSearchQuick::GameMessageHandler(this, msg): a ui action (295) back (79) searches again, accept (80) joins,
// handled either way; then the scene's handling.
void CompetitionSearchQuick__GameMessageHandler(uiCompetitionSearchQuick_s* self, obj::objMsg_s* msg) {
  if (msg->id == kMsgUiAction) {
    auto* action = reinterpret_cast<uiObjMsgAction_s*>(msg);
    if (action->action != nullptr) {
      const int32_t ability = *action->action;
      if (ability == static_cast<int32_t>(kAbilityBack) || ability == static_cast<int32_t>(kAbilityAccept)) {
        CompetitionSearchQuick___MeSetStatus(self, ability == static_cast<int32_t>(kAbilityBack) ? kStatusSearching : kStatusJoining);
        action->handled = 1;
      }
    }
  }
  XuiClass_Scene_Pinata__GameMessageHandler(&self->scene, msg);
}
DETIP_NATIVE(sub_825FD2C8, CompetitionSearchQuick__GameMessageHandler);

// CompetitionSearchQuick::_MeSetStatus(this, status): 1 starts a live search for a ranked competition (its contexts and
// properties set up), 2 shows success or failure, 3 joins a random result and closes when the competition can be
// entered (else it fails into 4), 4 shows the joining failure. The abilities follow.
void CompetitionSearchQuick___MeSetStatus(uiCompetitionSearchQuick_s* self, uint32_t status) {
  self->status = static_cast<int32_t>(status);
  switch (status) {
    case kStatusSearching: {
      live::liveSearchInstEnd();
      // The game's search workspace (0x83A58FD0) takes the ranked search's two contexts and two properties.
      game::gameLiveSearch_s* block = game::gameLiveSearchGetWorkspace();
      block->contexts[0].value = 1;
      block->contexts[0].contextId = kContextGameType;
      block->contexts[1].contextId = kContextGameMode;
      block->contexts[1].value = 1;
      block->properties[0].propertyId = kPropertyGameId;
      block->properties[0].value.nData = static_cast<int32_t>(kGameId);
      block->properties[0].value.type = kDataInt32;
      block->properties[1].propertyId = kPropertyNat;
      const int32_t natType = live::liveSessionGetNatType();
      block->properties[1].value.nData = static_cast<int32_t>(static_cast<uint32_t>(natType) < 3 ? 3u - static_cast<uint32_t>(natType) : 1u);
      block->properties[1].value.type = kDataInt32;
      live::liveSearchInst_s* search = live::liveSearchGetInst();
      live::liveSearchInstSetNetwork(search, kSearchNetworkLive);
      live::liveSearchInstSetContext(search, kQuickSearchProcedure);
      live::liveSearchInstLiveBegin(search, kQuickSearchProcedure, 2, block->properties, 2, block->contexts);
      XuiClass_Scene_Pinata__SetElementLocTextById(&self->scene, u"status_heading", 0);
      SetAbilities(self, 0, 0, 0, 0);
      return;
    }
    case kStatusDone:
      if (*live::liveSearchResultsGetCount() != 0) {
        XuiClass_Scene_Pinata__SetElementLocTextControl(&self->scene, &self->statusHeading, "status_heading_success");
        SetAbilities(self, 1, 0, 1, 1);
      } else {
        XuiClass_Scene_Pinata__SetElementLocTextControl(&self->scene, &self->statusHeading, "status_heading_failure");
        SetAbilities(self, 0, 1, 1, 1);
      }
      return;
    case kStatusJoining: {
      XuiClass_Scene_Pinata__SetElementLocTextControl(&self->scene, &self->statusHeading, "status_heading_joining");
      SetAbilities(self, 0, 0, 0, 0);
      if (support::meCanEnterCompetition(nullptr) == 0) {
        self->status = static_cast<int32_t>(kStatusJoinFailed);
        XuiClass_Scene_Pinata__SetElementLocTextControl(&self->scene, &self->statusHeading, "status_heading_joiningfailure");
        SetAbilities(self, 0, 1, 1, 1);
        return;
      }
      self->joined = 1;
      const int32_t count = *live::liveSearchResultsGetCount();
      const float pick = actor::RandomUnit() * static_cast<float>(count);
      self->result = ml::fpu::ConvertToInt32TowardZero(static_cast<double>(pick));
      XuiClass_Scene__Close(&self->scene.scene);
      return;
    }
    case kStatusJoinFailed:
      XuiClass_Scene_Pinata__SetElementLocTextControl(&self->scene, &self->statusHeading, "status_heading_joiningfailure");
      SetAbilities(self, 0, 1, 1, 1);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_825FD358, CompetitionSearchQuick___MeSetStatus);

// uiXuiIngamePipCloseForOwner(owner) (name proposed: Pip::CloseForOwner): every pip of the ui system's list whose
// owner is `owner` closes with the access denied sound. (Retail reads the owner of a handle with no pip object at
// address 1020; natively such a handle is passed over.)
void Pip__CloseForOwner(const void* owner) {
  uiXuiSystem_s* system = uiSystemInstGetXuiSystem();
  for (uint32_t index = 0;; ++index) {
    uiXuiHandleManager_s* manager = system->handleManager;
    const uint32_t handle = uiXuiHandleManagerGetPipId(manager, index);
    if (static_cast<int32_t>(handle) == -1) {
      return;
    }
    uiXuiPip_s* pip = Pip__GetObjectFromHandle(uiXuiHandleManagerGetObj(manager, handle));
    if (pip == nullptr || uiXuiPipGetOwner(pip) != owner) {
      continue;
    }
    XuiClass_Scene__Close(reinterpret_cast<uiXuiScene_s*>(pip));
    const uint32_t cue = audio::audioPrepare2d(audio::audioCueIdGetToken("XACT_SOUNDBANK_ALERTS_ACCESSDENIED"), 0);
    if (cue != 0) {
      audio::audioCueSetVolume(cue, 1.0f);
      audio::audioCuePlayPrepared(cue);
    }
  }
}
DETIP_NATIVE(sub_8262E9C8, Pip__CloseForOwner);

// XuiControlIsEnabled(control): the control's enable state, asked with message 2002.
uint32_t XuiControlIsEnabled_8262EAD0(uiXuiHandle control) {
  uint32_t enabled = 0;
  uiXuiMessage_s msg;
  XuiMessageGetEnablestate_825E87B8(&msg, &enabled);
  uiXuiSendMessage(control, &msg);
  return enabled;
}
DETIP_NATIVE(sub_8262EAD0, XuiControlIsEnabled_8262EAD0);

// CompetitionOptions::OnDestroy(this): the thunk to uiGameCanDoRelease34 (sub_825AF050).
void CompetitionOptions__OnDestroy(uiCompetitionOptions_s*) {
  uiGameCanDoRelease34();
}
DETIP_NATIVE(sub_825FC6C8, CompetitionOptions__OnDestroy);

// ShowJudgeQueue::OnDestroy(this): the thunk to ShowJudgeQueue::MeReleaseQueue (sub_825FDC80).
void ShowJudgeQueue__OnDestroy(void* self) {
  ShowJudgeQueue__MeReleaseQueue(self);
}
DETIP_NATIVE(sub_825FD8E8, ShowJudgeQueue__OnDestroy);

}  // namespace detip::native::ui
