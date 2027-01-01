// ui_xui_ingame_alert, native: IngameAlert, the base of the alerts the alerts bar shows (awards, characters, fights,
// first sightings, mail, mating, new residents): its bundle, guide, pip and remote camera, its place on the bar, and
// the registration of the alert classes.

#include <cstddef>
#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/ds/ds_list2.h"
#include "game/game_event/game_event_send.h"
#include "game/scene/scene_sfx.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/ui/ui_game_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_alerts_pending.h"

namespace detip::native::ui {

namespace {

constexpr const char16_t* kNameGuide = u"guide";            // 0x8214D5E0
constexpr const char16_t* kNameSelector = u"selector";      // 0x8214D5CC
constexpr const char16_t* kTimelineAutoAppear = u"AutoAppear";       // 0x8214D608
constexpr const char16_t* kTimelineEndAutoAppear = u"EndAutoAppear"; // 0x8214D5EC
constexpr const char16_t* kTimelineFlash = u"Flash";                 // 0x8214AC00
constexpr const char16_t* kTimelineEndFlash = u"EndFlash";           // 0x8214D660
constexpr const char16_t* kTimelineNormal = u"Normal";               // 0x82127BB8
constexpr const char16_t* kTimelineEndNormal = u"EndNormal";         // 0x82127BA4
constexpr const char16_t* kTimelineFocus = u"Focus";                 // 0x8214D634
constexpr const char16_t* kTimelineEndFocus = u"EndFocus";           // 0x8214D620
constexpr const char* kAidAlertParams = "alertParams";              // 0x8214D6B8
constexpr const char* kAppearCue = "XACT_CUE_ALERTS_ALERT_APPEAR";  // 0x8214D640

constexpr float kFullOpacity = 1.0f;   // 0x8215C734
constexpr float kDropLimit = 300.0f;   // 0x821614D4, the height an alert drops to before it is gone
constexpr float kExpiredTime = 0.0f;   // 0x8215C724, the time left below which an alert leaves the bar
constexpr float kAppearVolume = 0.8f;  // 0x8204CCD0

constexpr uint32_t kReasonCancelled = 3;
constexpr uint32_t kCommandDismiss = 92;
constexpr uint32_t kNoScene = 0xFFFFFFFFu;
constexpr uint32_t kQuietNaN = 0x7FC00000u;
constexpr uint32_t kScenePip = 114;
constexpr uint32_t kAlertKeyBase = 22528;  // VK_PAD_A

// The objMsg ids the alert takes.
constexpr uint32_t kMsgAlertRemove = 667;
constexpr uint32_t kMsgAction = 295;
constexpr uint32_t kMsgTick = 160;
constexpr uint32_t kActionNone = 220;
constexpr uint32_t kActionAlertsBar = 82;

// 667: the alert of an id leaves the bar.
struct IngameAlertRemoveMsg_s {
  obj::objMsg_s head;
  uint32_t alert;
};

// The alerts bar the alert sits on.
IngameAlertsBar_s* AlertsBarOf(IngameAlert_s* self) {
  return IngameAlertsBar__GetObjectFromHandle(uiXuiHandleManagerGetObj(self->base.scene.system->handleManager, self->init.alertsBar));
}

// The alerts bar laid out again around its selected alert, as a busy alert asks after it moves.
void RelayoutAlertsBar(IngameAlert_s* self) {
  IngameAlertsBar_s* bar = AlertsBarOf(self);
  IngameAlert_s* selected = IngameAlertsBar___MeGetAlert(bar, bar->selected->id);
  IngameAlertsBar__NotifySelectedAlertMoved(bar, selected);
}

// The alert's opacity: full while focused, else the parameters' unfocused opacity.
void SetFocusOpacity(IngameAlert_s* self) {
  const float opacity = self->focused != 0 ? kFullOpacity : uiGetAlertParams()->hiddenOpacity;
  uiXuiElementSetOpacity(self->base.scene.handle, opacity);
}

}  // namespace

// uiGetAlertParams() (native only): the alert parameters, g_ingameAlertParams on the guest, filled from the
// "alertParams" asset by uiXuiIngameAlertRegisterClasses.
uiAlertParams_s* uiGetAlertParams() {
  static uiAlertParams_s params = {};
  return &params;
}

// IngameAlert's vtable (0x8214D6C8): the scene's slots it overrides and its own, the shared do nothing functions in the
// rest (the base slots it leaves null are XuiClass_Scene_Pinata's own).
const IngameAlertFuncs_s* IngameAlertGetFuncs() {
  static const IngameAlertFuncs_s* const table = [] {
    IngameAlertFuncs_s* funcs = NewSceneFuncs<IngameAlertFuncs_s>();
    funcs->scene.onInit = +[](uiXuiScene_s* scene, void* init) { return IngameAlert__OnInit(AlertOf(scene), static_cast<IngameAlertInit_s*>(init)); };
    funcs->scene.onDestroy = +[](uiXuiScene_s* scene) { IngameAlert__OnDestroy(AlertOf(scene)); };
    funcs->scene.onTick = +[](uiXuiScene_s* scene, float seconds) { IngameAlert__OnTick(AlertOf(scene), seconds); };
    funcs->scene.onOpenStart = +[](uiXuiScene_s* scene) { IngameAlert__OnOpenShow(AlertOf(scene)); };
    funcs->scene.onOpened = +[](uiXuiScene_s* scene) { IngameAlert__OnTransToFinished(AlertOf(scene)); };
    funcs->scene.onNotifyKeyUp = +[](uiXuiScene_s* scene, uiXuiHandle object, uint32_t key, [[maybe_unused]] uint32_t user) { return IngameAlert__OnPressing(AlertOf(scene), object, key); };
    funcs->scene.onSetFocus = +[](uiXuiScene_s* scene, [[maybe_unused]] uint32_t value) { return IngameAlert__OnSetFocus(AlertOf(scene)); };
    funcs->scene.onKillFocus = +[](uiXuiScene_s* scene, [[maybe_unused]] uint32_t value) { return IngameAlert__OnKillFocus(AlertOf(scene)); };
    funcs->scene.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { IngameAlert__GameMessageHandler(AlertOf(scene), msg); };
    funcs->scene.onNamedFrameStart = +[](uiXuiScene_s* scene, const char16_t* name) { return IngameAlert__OnTimelineEnd(AlertOf(scene), name); };
    funcs->bundleLoaded = AlertSlotNothing;
    funcs->canUnloadBundle = AlertSlotZero;
    funcs->handleCommand = AlertSlotZeroWord;
    funcs->automaticAction = AlertSlotNothing;
    funcs->alertViewed = AlertSlotOneWord;
    funcs->customOnTick = AlertSlotNothingTick;
    funcs->customEnableCommands = AlertSlotOneEnable;
    funcs->createSaveableAlert = AlertSlotNoSave;
    funcs->getSubjectLineText = AlertSlotNoSubject;
    funcs->takeNewName = AlertSlotNoName;
    funcs->canBeRemoved = IngameAlert__CanBeRemoved;
    funcs->isDue = AlertSlotZero;
    funcs->barSwitchKind = AlertSlotZero;
    return funcs;
  }();
  return table;
}

// IngameAlert::CreateInstance(hObj, out): a new alert; only its vtable and handle are set (+8 cleared). S_OK, or
// E_OUTOFMEMORY.
int32_t IngameAlert__CreateInstance(uiXuiHandle object, void** out) {
  IngameAlert_s* alert = NewSceneInstance<IngameAlert_s>(out);
  if (alert == nullptr) {
    return kXuiOutOfMemory;
  }
  alert->base.scene.handle = 0;
  alert->base.scene.vtable = SceneFuncsOf(IngameAlertGetFuncs());
  return BindSceneInstance(&alert->base, object, out);
}
DETIP_NATIVE(sub_825D2C08, IngameAlert__CreateInstance);

// IngameAlert::IngameAlert(this, scene): a pinata scene with an empty bundle load unit. Returns this.
IngameAlert_s* IngameAlert__IngameAlert(IngameAlert_s* self, uint32_t scene) {
  XuiClass_Scene_Pinata__XuiClass_Scene_Pinata(&self->base, scene);
  self->bundleLoading = 0;
  self->base.scene.vtable = SceneFuncsOf(IngameAlertGetFuncs());
  asset::assetDbPackageManagerInitLoadUnit(&self->bundle);
  std::memset(self->bundleId, 0, sizeof(self->bundleId));
  self->bundlePending = 0;
  self->initialised = 0;
  self->pipLines = 0;
  return self;
}
DETIP_NATIVE(sub_825D2C78, IngameAlert__IngameAlert);

// IngameAlert::OnDestroy(this): its bundles freed, and an alert with its guide shown leaves the guide's list.
void IngameAlert__OnDestroy(IngameAlert_s* self) {
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&self->bundle);
  const uint32_t guideShown = self->guideShown;
  self->bundleLoading = 0;
  if (guideShown == 0) {
    return;
  }
  ds::dsList2_s* guide = uiSystemPinataGetGuideAlerts();
  uint32_t* top = reinterpret_cast<uint32_t*>(guide->top.get());
  for (uint32_t* entry = reinterpret_cast<uint32_t*>(guide->base.get()); entry < top; ++entry) {
    if (*entry == self->base.scene.id) {
      ds::dsList2RemoveBlock(guide, entry);
      uiSystemPinataRefreshGuideText();
      break;
    }
  }
  self->guideShown = 0;
}
DETIP_NATIVE(sub_825D2E68, IngameAlert__OnDestroy);

// IngameAlert::ShowGuide(this, show, flag): the alert's guide child shown or hidden (and with the flag the guide told);
// before the alert is shown the request waits.
void IngameAlert__ShowGuide(IngameAlert_s* self, uint32_t show, uint32_t flag) {
  uiXuiHandle guide = 0;
  uiXuiHandle visual = 0;
  if (uiXuiControlGetVisual(self->base.scene.handle, &visual) < 0 || self->shown == 0) {
    self->guideShow = show;
    self->guideFlag = flag;
    return;
  }
  if (uiXuiElementGetChildById(visual, kNameGuide, &guide) < 0) {
    return;
  }
  uiXuiElementSetShow(guide, show);
  if (flag == 0) {
    return;
  }
  uiSystemPinataTrackGuideAlert(self->base.scene.id, show, 0);
  self->guideShown = show;
}
DETIP_NATIVE(sub_825D2F00, IngameAlert__ShowGuide);

// IngameAlert::OnPressing(this, hObj, key): whether the alert lets a held key through: not the face keys (A, B, X, Y)
// nor the codes 16 and 21 after VK_PAD_A; every other key yes.
uint32_t IngameAlert__OnPressing([[maybe_unused]] IngameAlert_s* self, [[maybe_unused]] uiXuiHandle object, uint32_t key) {
  const uint32_t code = key - kAlertKeyBase;
  if (code > 21) {
    return 1;
  }
  return (code <= 3 || code == 16 || code == 21) ? 0u : 1u;
}
DETIP_NATIVE(sub_825D3248, IngameAlert__OnPressing);

// IngameAlert::CloseAction(this, closeOpen): the alert no longer kept open when asked, its remote camera played back
// out, then the cursor let go. The original returns what the release leaves in r3, which no caller reads.
void IngameAlert__CloseAction(IngameAlert_s* self, uint32_t closeOpen) {
  if (closeOpen != 0) {
    self->init.keepOpen = 0;
  }
  const uiXuiHandle camera = uiXuiHandleManagerGetObj(self->base.scene.system->handleManager, self->remoteCamera);
  if (camera != 0) {
    uiXuiSceneInterruptTransitions(camera);
    uiXuiScenePlayBackFromTransition(camera);
  }
  IngameAlert___MeSetCursorHijacked(self, 0);
}
DETIP_NATIVE(sub_825D3650, IngameAlert__CloseAction);

// IngameAlert::_MeRemoveFromAlertsBar(this): an alert leaving (sub states 5 to 7) is no longer kept open (0); one in
// sub state 8 stays; any other leaves the alerts bar (1).
uint32_t IngameAlert___MeRemoveFromAlertsBar(IngameAlert_s* self) {
  const int32_t state = self->subState;
  if (state >= 5 && state <= 7) {
    self->init.keepOpen = 0;
    return 0;
  }
  if (state != 8) {
    IngameAlertsBar_s* bar = AlertsBarOf(self);
    IngameAlertsBar__RemoveAlert(bar, self->base.scene.id);
  }
  return 1;
}
DETIP_NATIVE(sub_825D36C8, IngameAlert___MeRemoveFromAlertsBar);

// IngameAlert::OnSetFocus(this): a waiting alert (sub state 1) moves on to 2. Returns 0.
uint32_t IngameAlert__OnSetFocus(IngameAlert_s* self) {
  if (self->subState == 1) {
    IngameAlert___MeSetSubState(self, 2);
  }
  return 0;
}
DETIP_NATIVE(sub_825D3A38, IngameAlert__OnSetFocus);

// IngameAlert::OnKillFocus(this): the alert fully opaque while focused (+484), else at the parameters' unfocused
// opacity. Returns 0.
uint32_t IngameAlert__OnKillFocus(IngameAlert_s* self) {
  const float opacity = self->focused != 0 ? 1.0f : uiGetAlertParams()->hiddenOpacity;
  uiXuiElementSetOpacity(self->base.scene.handle, opacity);
  return 0;
}
DETIP_NATIVE(sub_825D3A70, IngameAlert__OnKillFocus);

// IngameAlert::OnOpenShow(this): the alert shown, and a waiting guide request carried out.
void IngameAlert__OnOpenShow(IngameAlert_s* self) {
  self->shown = 1;
  IngameAlert__ShowGuide(self, self->guideShow, self->guideFlag);
}
DETIP_NATIVE(sub_825D3AC0, IngameAlert__OnOpenShow);

// IngameAlert::CanBeRemoved(this): not while busy, nor while a saveable alert has not been viewed.
uint32_t IngameAlert__CanBeRemoved(IngameAlert_s* self) {
  if (self->busy != 0) {
    return 0;
  }
  if (self->init.automatic != 0 && self->viewed == 0) {
    return 0;
  }
  return 1;
}
DETIP_NATIVE(sub_825D4400, IngameAlert__CanBeRemoved);

// mePipFinished(id, reason): the pip of the alert `id` is done: the alert forgets it and counts as viewed (cancelled
// for reason 3).
void mePipFinished(uint32_t id, uint32_t reason) {
  const uiXuiHandle handle = uiXuiHandleManagerGetObj(uiSystemInstGetXuiSystem()->handleManager, id);
  if (uiXuiHandleIsValid(handle) == 0) {
    return;
  }
  IngameAlert_s* alert = IngameAlert__GetObjectFromHandle(handle);
  alert->pip = kNoScene;
  IngameAlert___MeAlertViewedInitial(alert, reason == kReasonCancelled ? 1u : 0u);
}
DETIP_NATIVE(sub_825D4610, mePipFinished);

// The alert's pip init is read by the pip as its own init block: the two must keep one layout in both pointer modes.
static_assert(sizeof(uiPipInit_s) == sizeof(uiGamePipInit_s));
static_assert(offsetof(uiPipInit_s, pipAid) == offsetof(uiGamePipInit_s, pipAid) && offsetof(uiPipInit_s, cancelOpen) == offsetof(uiGamePipInit_s, cancelOpen));
static_assert(offsetof(uiPipInit_s, owner) == offsetof(uiGamePipInit_s, owner) && offsetof(uiPipInit_s, cutscene) == offsetof(uiGamePipInit_s, cutscene));

namespace {

// The pip's first finished callback is called with its context, its result and its value; the guest hands
// mePipFinished the alert's id as that context. Native only: the id carried in the context pointer and taken back.
void* IdAsContext(uint32_t id) {
  return reinterpret_cast<void*>(static_cast<uintptr_t>(id));
}

void PipFinished(void* context, uint32_t result, [[maybe_unused]] uint32_t value) {
  mePipFinished(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(context)), result);
}

}  // namespace

// meRemoteCameraFinished(alert, reason): the alert's remote camera is done: forgotten, the alert viewed (cancelled for
// reason 3) and the cursor let go.
void meRemoteCameraFinished(IngameAlert_s* alert, uint32_t reason) {
  alert->remoteCamera = kNoScene;
  IngameAlert___MeAlertViewedInitial(alert, reason == kReasonCancelled ? 1u : 0u);
  IngameAlert___MeSetCursorHijacked(alert, 0);
}
DETIP_NATIVE(sub_825D4680, meRemoteCameraFinished);

// IngameAlert::OnInit(this, init): the alert set up from its init block (36 bytes, kept at +1032): hidden and waiting
// (sub state 3) when it is automatic, else sliding in (1); its lifetime, the commands off, the selector's position
// read, and its id handed back when asked for. Returns 1.
uint32_t IngameAlert__OnInit(IngameAlert_s* self, IngameAlertInit_s* init) {
  if (AlertFuncs(self)->isDue(self) != 0) {
    init->automatic = 0;
  }
  self->init = *init;
  self->timeLeft = uiGetAlertParams()->lifetime;
  if (init->automatic != 0) {
    uiXuiElementSetShow(self->base.scene.handle, 0);
    self->subState = 3;
  } else {
    self->subState = 1;
  }
  self->asleep = 1;
  self->focused = 1;
  self->busy = 0;
  self->pip = kNoScene;
  self->remoteCamera = kNoScene;
  self->place = 0;
  self->viewed = 0;
  self->leftBar = 0;
  std::memcpy(&self->targetX, &kQuietNaN, sizeof(float));  // no target yet
  self->returnPip = 0;
  if (init->idOut != nullptr) {
    *init->idOut = self->base.scene.id;
  }
  IngameAlert__EnableCommands(self, 0);
  const uint32_t dismiss = (init->dismissable != 0 && init->automatic == 0) ? 1u : 0u;
  XuiClass_Scene_Pinata__ModifyAbility(&self->base, kCommandDismiss, dismiss);
  uiXuiHandle selector = 0;
  uiXuiHandle visual = 0;
  uiXuiControlAttachVisual(self->base.scene.handle);
  uiXuiControlGetVisual(self->base.scene.handle, &visual);
  uiXuiElementGetChildById(visual, kNameSelector, &selector);
  uiXuiElementGetPosition(selector, &self->selectorPosition);
  uiXuiElementGetBounds(selector, &self->selectorWidth, &self->selectorHeight);
  self->shown = 0;
  self->guideShow = 0;
  self->guideFlag = 0;
  self->guideShown = 0;
  self->initialised = 1;
  return 1;
}
DETIP_NATIVE(sub_825D2CE0, IngameAlert__OnInit);

// IngameAlert::OnTick(this, dt): a finished bundle load handed on; then a dropping alert drops (and closes once
// down), and an awake one slides in (sub states 1 and 2, 2 moving on to 4 once in place), counts down while timed (sub
// state 4, leaving the bar when it runs out) and drops once done (8). A busy alert in an opening scene keeps the bar
// laid out.
void IngameAlert__OnTick(IngameAlert_s* self, float dt) {
  if (self->bundleLoading != 0) {
    if (asset::assetDbPackageManagerIsUnitLoaded(&self->bundle) == 0) {
      return;
    }
    self->bundleLoading = 0;
    AlertFuncs(self)->bundleLoaded(self);
  }
  const auto drop = [self, dt] {
    if (IngameAlert___MeDropDown(self, dt) != 0) {
      self->base.scene.vtable->closeImmediately(&self->base.scene, 0);
    }
  };
  if (self->asleep != 0) {
    if (self->subState == 8) {
      drop();
    }
    return;
  }
  if (self->base.scene.state == 1 && self->busy != 0) {
    RelayoutAlertsBar(self);
  }
  switch (self->subState) {
    case 1:
      IngameAlert___MeMoveLeft(self, dt);
      break;
    case 2:
      if (IngameAlert___MeMoveLeft(self, dt) != 0) {
        IngameAlert___MeSetSubState(self, 4);
      }
      break;
    case 4:
      if (self->init.timed != 0) {
        const float left = self->timeLeft - dt;
        self->timeLeft = left;
        if (self->busy == 0 && left < kExpiredTime) {
          IngameAlert___MeRemoveFromAlertsBar(self);
        }
      }
      AlertFuncs(self)->customOnTick(self, dt);
      break;
    case 8:
      drop();
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_825D2FA0, IngameAlert__OnTick);

// IngameAlert::_MeAutoAppear(this): the alert shown at its target position and its AutoAppear timeline played; it is
// no longer automatic. A busy alert has the bar laid out. Returns the timeline's result.
int32_t IngameAlert___MeAutoAppear(IngameAlert_s* self) {
  ml::mlVec position;
  uiXuiElementSetShow(self->base.scene.handle, 1);
  uiXuiSceneInterruptTransitions(self->base.scene.handle);
  uiXuiElementGetPosition(self->base.scene.handle, &position);
  position.x = self->targetX;
  uiXuiElementSetPosition(self->base.scene.handle, &position);
  if (self->busy != 0) {
    RelayoutAlertsBar(self);
  }
  const int32_t result = PlayAlertTimeline(self, kTimelineAutoAppear, kTimelineEndAutoAppear);
  self->init.automatic = 0;
  return result;
}
DETIP_NATIVE(sub_825D3178, IngameAlert___MeAutoAppear);

// IngameAlert::_MeShowRemoteCamera(this, scene, data): the alert's remote camera opened (sub state 6) with the
// callback meRemoteCameraFinished, while an alert is open on the bar (+620); without that the alert just counts as
// viewed (sub state 4). The top garden's second cursor is held for it (hijacked on its first hold).
void IngameAlert___MeShowRemoteCamera(IngameAlert_s* self, uint32_t scene, void* data) {
  uiRemoteCameraInit_s* init = static_cast<uiRemoteCameraInit_s*>(data);
  init->alert = self;
  init->finished = meRemoteCameraFinished;
  init->canLeave = (init->canLeave != 0 && self->init.automatic == 0) ? 1u : 0u;
  init->closes = 1;
  IngameAlert___MeSetSubState(self, 6);
  if (AlertsBarOf(self)->viewing == 0) {
    self->init.automatic = 0;
    IngameAlert___MeSetSubState(self, 4);
    return;
  }
  self->remoteCamera = uiXuiSystemOpenScene(self->base.scene.system, scene, data, uiSystemInstGetUserIndex(), self->base.scene.owner, 0, kNoScene, 0, 0, 0, 0);
  PlayAlertTimeline(self, kTimelineFocus, kTimelineEndFocus);
  cursor::cursorInst_s* player = GardenCursor(garden::gardenMainGetTopMostGardenScene(), 1);
  if (player == nullptr) {
    return;
  }
  uint32_t* holds = &player->busyCount;
  if (*holds == 0) {
    cursor::cursorInstHijack(player, 1, 0, 1, 0);
    return;
  }
  *holds += 1;
}
DETIP_NATIVE(sub_825D34F8, IngameAlert___MeShowRemoteCamera);

// IngameAlert::_MeMoveLeft(this, dt): the alert slid left towards its target x at the parameters' speed. Returns 1
// once it is there (clamped to it), 0 while it still moves. A busy alert has the bar laid out after each step.
uint32_t IngameAlert___MeMoveLeft(IngameAlert_s* self, float dt) {
  ml::mlVec position;
  uiXuiElementGetPosition(self->base.scene.handle, &position);
  float x = position.x;
  const float target = self->targetX;
  if (target < x) {
    x -= uiGetAlertParams()->speed * dt;
    position.x = x;
  } else if (target == x) {
    return 1;
  }
  const bool moving = target < x;
  if (!moving) {
    position.x = target;
  }
  uiXuiElementSetPosition(self->base.scene.handle, &position);
  if (self->busy != 0) {
    RelayoutAlertsBar(self);
  }
  return moving ? 0u : 1u;
}
DETIP_NATIVE(sub_825D3750, IngameAlert___MeMoveLeft);

// IngameAlert::_MeDropDown(this, dt): the alert dropped at the parameters' speed. Returns 1 once it reaches the drop
// limit (the last step not applied), 0 while it drops.
uint32_t IngameAlert___MeDropDown(IngameAlert_s* self, float dt) {
  ml::mlVec position;
  uiXuiElementGetPosition(self->base.scene.handle, &position);
  const float y = position.y + uiGetAlertParams()->speed * dt;
  position.y = y;
  if (!(y < kDropLimit)) {
    return 1;
  }
  uiXuiElementSetPosition(self->base.scene.handle, &position);
  return 0;
}
DETIP_NATIVE(sub_825D3868, IngameAlert___MeDropDown);

// IngameAlert::GameMessageHandler(this, msg): its removal (667 with its id) taken, an action (295) handled (none counts
// as 220, 82 leaves the bar when the player is on it and nothing is open, 92 removes it, others go to the class's
// command handler, the answer at +12), and a tick (160) passed to its remote camera while it shows (sub state 6).
void IngameAlert__GameMessageHandler(IngameAlert_s* self, obj::objMsg_s* msg) {
  switch (msg->id) {
    case kMsgAlertRemove:
      if (reinterpret_cast<IngameAlertRemoveMsg_s*>(msg)->alert == self->base.scene.id) {
        IngameAlert___MeRemoveFromAlertsBar(self);
      }
      return;
    case kMsgAction: {
      support::supportPinataMsgAction_s* action = reinterpret_cast<support::supportPinataMsgAction_s*>(msg);
      const uint32_t button = action->action != nullptr ? action->action->action : kActionNone;
      if (button == kActionAlertsBar) {
        IngameAlertsBar_s* bar = AlertsBarOf(self);
        if (bar->onBar != 0 && bar->viewing == 0) {
          IngameAlertsBar___MeSwitchFromAlertsBar(bar);
        }
        action->answer = 1;
      } else if (button == kCommandDismiss) {
        IngameAlert___MeRemoveFromAlertsBar(self);
        action->answer = 1;
      } else {
        action->answer = AlertFuncs(self)->handleCommand(self, button);
      }
      return;
    }
    case kMsgTick:
      if (self->subState == 6) {
        uiXuiScene_s* camera = uiXuiSystemGetInstance(self->base.scene.system->handleManager, self->remoteCamera);
        camera->vtable->gameMessageHandler(camera, msg);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_825D38E0, IngameAlert__GameMessageHandler);

// IngameAlert::_MeLoadBundle(this, id): the bundle id (8 bytes) kept; while alerts are blocked an alert that can wait
// marks it for later (+1000). Otherwise its loading starts, and an alert whose bundle is already in is told; else it
// waits for it (+516).
void IngameAlert___MeLoadBundle(IngameAlert_s* self, const uint8_t* id) {
  if (self->bundleId != id) {
    std::memcpy(self->bundleId, id, sizeof(self->bundleId));
  }
  if (uiGameIsAlertBlocked() != 0 && AlertFuncs(self)->canUnloadBundle(self) != 0) {
    self->bundlePending = 1;
    return;
  }
  asset::assetDbPackageManagerLoadBundlesX(id, &self->bundle, 0, 0);
  if (asset::assetDbPackageManagerIsUnitLoaded(&self->bundle) != 0) {
    AlertFuncs(self)->bundleLoaded(self);
    self->bundleLoading = 0;
    return;
  }
  self->bundleLoading = 1;
}
DETIP_NATIVE(sub_825D3AD8, IngameAlert___MeLoadBundle);

// IngameAlert::_MeConfirmReturnToMainGarden(this, callback): the return to the main garden asked through a pip (383)
// with the text of the character line table's row 85 (copied as the original copies the row; its aid at +16), the
// callback and the alert kept for the answer.
void IngameAlert___MeConfirmReturnToMainGarden(IngameAlert_s* self, IngameAlertReturnFunc callback) {
  constexpr uint32_t kReturnLine = 85;
  const game::gameEventCharacterLine_s line = *game::gameEventCharacterTableGetLine(kReturnLine);
  self->init.returnCallback = callback;
  self->init.returnAlert = self;
  self->returnPip = 1;
  IngameAlert___MeShowPip(self, 383, 0, 1, line.aid, nullptr, 1, 1, 0, 0, kNoScene, 22, nullptr);
}
DETIP_NATIVE(sub_825D3BD0, IngameAlert___MeConfirmReturnToMainGarden);

// IngameAlert::OnTransToFinished(this): an alert that slid in (sub state 1) flashes and plays the appear cue (in the
// xui system's scene); any other gets its focus opacity.
void IngameAlert__OnTransToFinished(IngameAlert_s* self) {
  if (self->subState != 1) {
    SetFocusOpacity(self);
    return;
  }
  PlayAlertTimeline(self, kTimelineFlash, kTimelineEndFlash);
  char cue[128] = {};
  std::memcpy(cue, kAppearCue, std::strlen(kAppearCue) + 1);
  app::appScene_s* sound = uiXuiSystemGetSceneWorkspace(self->base.scene.system, 0);
  const uint32_t token = audio::audioCueIdGetToken(cue);
  scene::sceneSfxOneShotHash(sound, &token, nullptr, nullptr, kAppearVolume);
}
DETIP_NATIVE(sub_825D3CA0, IngameAlert__OnTransToFinished);

// IngameAlert::_MeAlertViewedInitial(this, cancelled): the alert viewed (cancelled noted) and in sub state 4; a return
// pip is let go; otherwise the class's viewed handler decides, and when it agrees the alert drops (sub state 7) when
// automatic or is finished at once.
void IngameAlert___MeAlertViewedInitial(IngameAlert_s* self, uint32_t cancelled) {
  self->init.dismissable = 1;
  if (cancelled != 0) {
    self->init.viewedCancelled = 1;
  }
  IngameAlert___MeSetSubState(self, 4);
  if (self->returnPip != 0) {
    self->returnPip = 0;
    return;
  }
  if (AlertFuncs(self)->alertViewed(self, cancelled) == 0) {
    return;
  }
  if (self->init.automatic != 0) {
    IngameAlert___MeSetSubState(self, 7);
  } else {
    IngameAlert___MeAlertViewedFinal(self);
  }
}
DETIP_NATIVE(sub_825D40E0, IngameAlert___MeAlertViewedInitial);

// IngameAlert::_MeAlertViewedFinal(this): a cancelled view leaves the bar (when the player is on it and nothing is
// open, and the ui has a player); an alert no longer kept open leaves the bar, and the first time the alert's id is
// reported viewed.
void IngameAlert___MeAlertViewedFinal(IngameAlert_s* self) {
  if (self->init.viewedCancelled != 0) {
    if (uiGetUiPlayer() != nullptr) {
      IngameAlertsBar_s* bar = AlertsBarOf(self);
      if (bar->onBar != 0 && bar->viewing == 0) {
        IngameAlertsBar___MeSwitchFromAlertsBar(bar);
      }
    }
    self->init.viewedCancelled = 0;
  }
  if (self->init.keepOpen == 0) {
    IngameAlert___MeRemoveFromAlertsBar(self);
  }
  if (self->viewed == 0) {
    support::supportPinataMsg_Send_AlertViewed(self->base.scene.id);
    self->viewed = 1;
  }
}
DETIP_NATIVE(sub_825D4190, IngameAlert___MeAlertViewedFinal);

// IngameAlert::EnableCommands(this, enable): the alert's commands 88 to 91 and 93 set, the dismiss command (92) too
// until it is viewed (and only once seen), then the class's own. Returns what that answers.
uint32_t IngameAlert__EnableCommands(IngameAlert_s* self, uint32_t enable) {
  static constexpr uint32_t kCommands[5] = {88, 89, 90, 91, 93};
  for (const uint32_t command : kCommands) {
    XuiClass_Scene_Pinata__ModifyAbility(&self->base, command, enable);
  }
  if (self->viewed == 0) {
    const uint32_t dismiss = (self->init.dismissable != 0 && enable != 0) ? 1u : 0u;
    XuiClass_Scene_Pinata__ModifyAbility(&self->base, kCommandDismiss, dismiss);
  }
  return AlertFuncs(self)->customEnableCommands(self, enable);
}
DETIP_NATIVE(sub_825D4268, IngameAlert__EnableCommands);

// IngameAlert::OnTimelineEnd(this, name): the end of the Focus timeline: a sliding alert (sub state 1) moves on to 2
// (returns 1); a dropping one (7) is viewed (sub state 4, back to Normal unless busy) and finished. Returns 0 otherwise.
uint32_t IngameAlert__OnTimelineEnd(IngameAlert_s* self, const char16_t* name) {
  const int32_t state = self->subState;
  if (state == 1) {
    if (libcmt::wcsicoll(name, kTimelineFocus) != 0) {
      return 0;
    }
    if (self->subState == 1) {
      IngameAlert___MeSetSubState(self, 2);
    }
    return 1;
  }
  if (state == 7 && libcmt::wcsicoll(name, kTimelineFocus) == 0) {
    IngameAlert___MeSetSubState(self, 4);
    if (self->busy == 0) {
      PlayAlertTimeline(self, kTimelineNormal, kTimelineEndNormal);
    }
    IngameAlert___MeAlertViewedFinal(self);
  }
  return 0;
}
DETIP_NATIVE(sub_825D4320, IngameAlert__OnTimelineEnd);

// IngameAlert::_MeShowPip(this, character, cancelOpen, keepOpen, pipAid, args, c, d, e, f, user, g, cue): the alert's
// pip (scene 114) opened with mePipFinished as its callback and the alert's id, its return callback, its arguments,
// whether it cancels and keeps the alert open (each also while the alert is automatic), its slot (8 less the alert's
// place, or 9 while automatic) and the speech cue's name, while an alert is open on the bar (+620); without that the
// alert just counts as viewed (sub state 4). A pip for another user opens over the garden's second cursor (else its
// first, for the ui's user). The original returns what its last call leaves in r3, which only the character alert
// passes on and nothing reads.
void IngameAlert___MeShowPip(IngameAlert_s* self, uint32_t character, uint32_t cancelOpen, uint32_t keepOpen, const uint8_t* pipAid, uiLocTextArgList_s* args, uint32_t c, uint32_t d, uint32_t e, uint32_t f, uint32_t user, uint32_t g, const char* cue) {
  uiPipInit_s pip = {};
  pip.keepOpen = (keepOpen != 0 && self->init.automatic == 0) ? 1u : 0u;
  pip.cancelOpen = (cancelOpen != 0 || self->init.automatic != 0) ? 1u : 0u;
  pip.id = IdAsContext(self->base.scene.id);
  pip.returnCallback = reinterpret_cast<uiPipFinishedFunc3>(reinterpret_cast<void (*)()>(self->init.returnCallback.get()));
  pip.pipAid = pipAid;
  pip.returnAlert = self->init.returnAlert.get();
  pip.finished = PipFinished;
  pip.lines = self->pipLines;
  pip.args = args;
  const uint32_t slot = 8 - self->place;
  pip.slot = slot;
  pip.character = character;
  pip.unknown_A8 = 0;
  pip.unknown_AC = 0;
  pip.c = c;
  pip.e = e;
  pip.f = f;
  pip.unknown_C4 = 0;
  pip.d = d;
  pip.g = g;
  pip.cutscene = 0;
  if (cue != nullptr) {
    libcmt::strncpy_s(pip.cue, sizeof(pip.cue), cue, sizeof(pip.cue) - 1);
  } else {
    pip.cue[0] = 0;
  }
  IngameAlert___MeSetSubState(self, 5);
  IngameAlertsBar_s* bar = AlertsBarOf(self);
  if (bar->viewing == 0) {
    self->init.automatic = 0;
    IngameAlert___MeSetSubState(self, 4);
    return;
  }
  uint32_t pipUser = uiSystemInstGetUserIndex();
  int32_t wanted = static_cast<int32_t>(user);
  void* owner = nullptr;
  if (wanted == -1 || pipUser == user) {
    owner = self->base.scene.owner.get();
  } else {
    app::appScene_s* garden = self->base.scene.system->scene;
    owner = GardenCursor(garden, 1);
    if (owner == nullptr) {
      owner = GardenCursor(garden, 0);
      wanted = -1;
    }
  }
  const uint32_t pipSlot = self->init.automatic != 0 ? 9u : slot;
  if (wanted != -1) {
    pipUser = static_cast<uint32_t>(wanted);
  }
  self->pip = uiXuiSystemOpenScene(self->base.scene.system, kScenePip, &pip, pipUser, owner, 0, kNoScene, pipSlot, 0, 0, 0);
  PlayAlertTimeline(self, kTimelineFocus, kTimelineEndFocus);
}
DETIP_NATIVE(sub_825D32D8, IngameAlert___MeShowPip);

// IngameAlert::_MeSetCursorHijacked(this, hijack): the top garden's second cursor held for the alert (hijacked on the
// first hold, counted at +3660) or let go; the last release gives the cursor back (stage 1 ui_xui_support_cursorhold.h
// GiveBack). The original returns what the last call leaves in r3, which no caller reads.
void IngameAlert___MeSetCursorHijacked([[maybe_unused]] IngameAlert_s* self, uint32_t hijack) {
  cursor::cursorInst_s* cursor = GardenCursor(garden::gardenMainGetTopMostGardenScene(), 1);
  if (cursor == nullptr) {
    return;
  }
  uint32_t* holds = &cursor->busyCount;
  if (hijack != 0) {
    if (*holds == 0) {
      cursor::cursorInstHijack(cursor, 1, 0, 1, 0);
      return;
    }
    *holds += 1;
    return;
  }
  if (*holds == 0) {
    return;
  }
  if (*holds != 1) {
    *holds -= 1;
    return;
  }
  cursor::cursorInstUnhijackInlined(cursor);
  *holds -= 1;
}
DETIP_NATIVE(sub_825D3D90, IngameAlert___MeSetCursorHijacked);

// IngameAlert::_MeSetSubState(this, state): the sub state changed. Leaving 1 plays Normal and sets the focus opacity
// (unless busy), leaving 4 turns the commands off, leaving 5 to 7 turns dismiss on (7 also auto appears); entering 4
// turns the commands on, entering 5 to 7 turns dismiss off (5 and 6 also mark the alert as off the bar). When the
// count of alerts holding the bar changes, the bar is told while the ui has a player.
void IngameAlert___MeSetSubState(IngameAlert_s* self, int32_t state) {
  int32_t holds = 0;
  switch (self->subState) {
    case 1:
      if (self->busy == 0) {
        PlayAlertTimeline(self, kTimelineNormal, kTimelineEndNormal);
        SetFocusOpacity(self);
      }
      break;
    case 4:
      IngameAlert__EnableCommands(self, 0);
      break;
    case 5:
    case 6:
      XuiClass_Scene_Pinata__ModifyAbility(&self->base, kCommandDismiss, 1);
      holds = -1;
      break;
    case 7:
      XuiClass_Scene_Pinata__ModifyAbility(&self->base, kCommandDismiss, 1);
      holds = -1;
      IngameAlert___MeAutoAppear(self);
      break;
    default:
      break;
  }
  self->subState = state;
  switch (state) {
    case 4:
      IngameAlert__EnableCommands(self, 1);
      break;
    case 5:
    case 6:
      self->leftBar = 1;
      [[fallthrough]];
    case 7:
      XuiClass_Scene_Pinata__ModifyAbility(&self->base, kCommandDismiss, 0);
      holds += 1;
      break;
    default:
      break;
  }
  if (holds == 0) {
    return;
  }
  const uint32_t holding = holds > 0 ? 1u : 0u;
  IngameAlertsBar_s* bar = AlertsBarOf(self);
  if (uiGetUiPlayer() != nullptr) {
    IngameAlertsBar__NotifyAlertViewing(bar, holding);
  }
}
DETIP_NATIVE(sub_825D4438, IngameAlert___MeSetSubState);

// uiXuiIngameAlertRegisterClasses(): the alert classes registered with the UI (each with the shared object procedure
// and DestroyInstance), then the alert parameters (12 bytes) copied from their asset.
void uiXuiIngameAlertRegisterClasses() {
  static constexpr struct {
    const char16_t* name;
    uiXuiCreateInstanceFunc create;
  } kClasses[] = {
      {u"IngameAlert", IngameAlert__CreateInstance},
      {u"IngameAlertAward", IngameAlertAward__CreateInstance},
      {u"IngameAlertCharacter", IngameAlertCharacter__CreateInstance},
      {u"IngameAlertFight", IngameAlertFight__CreateInstance},
      {u"IngameAlertFirstSighting", IngameAlertFirstSighting__CreateInstance},
      {u"IngameAlertMail", IngameAlertMail__CreateInstance},
      {u"IngameAlertMate", IngameAlertMate__CreateInstance},
      {u"IngameAlertNewResident", IngameAlertNewResident__CreateInstance},
  };
  for (const auto& entry : kClasses) {
    RegisterSceneClass(entry.name, entry.create);
  }
  uint8_t id[8];
  game::gameAssetRefGetAid(kAidAlertParams, id);
  const auto* unit = static_cast<const uiAlertParams_s*>(asset::assetManOpen_821D1CD0(id));
  *uiGetAlertParams() = *unit;
  asset::assetManCloseUnitX(asset::meFindUnitByData(unit));
}
DETIP_NATIVE(sub_825D46D0, uiXuiIngameAlertRegisterClasses);

}  // namespace detip::native::ui
