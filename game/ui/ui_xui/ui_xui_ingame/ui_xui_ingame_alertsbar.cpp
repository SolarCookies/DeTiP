// ui_xui_ingame_alertsbar, native: IngameAlertsBar (scene 127), the bar of alerts (mail, mates, characters, fights)
// along the edge of the garden. Each alert is an IngameAlert scene; the bar keeps a node per alert (its id and its
// place) in two lists: the alerts on show and the alerts waiting for room. At most eight show at once. Switching to the
// bar hijacks the cursor and moves a JournalCursor over the selected alert.

#include <bit>
#include <cstring>
#include <utility>

#include "core/native.h"
#include "game/app/app_access.h"
#include "game/app/app_scene.h"
#include "game/asset/asset.h"
#include "game/cheats/cheats_ui.h"
#include "game/ds/ds_linkedlist.h"
#include "game/ds/ds_list2.h"
#include "game/game_event/game_event_send.h"
#include "game/game_event/game_event_types.h"
#include "game/game_live/game_live.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_credits.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/scene/scene_sfx.h"
#include "game/scene/scene_types.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_actor.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_controls.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_alerts_pending.h"
#include "game/ui/ui_xui/ui_xui_pending.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kSceneAlertsBar = 127;
constexpr uint32_t kSceneSubjectLine = 128;
constexpr uint32_t kMaxShown = 8;
constexpr uint32_t kNoId = 0xFFFFFFFFu;
constexpr uint32_t kTagClassHelper = 2;  // the tag class of the helpers ("Helper" in the class names at 0x82BA3C20)

constexpr float kHiddenY = 300.0f;  // 0x821614D4, the bar's position while disabled

// Whether the bar ignores viewing changes: while this box has been booted from game session 0 (its +44, the word at
// 0x83A5A7D4 the original reads inline).
bool AlertsBarBlocked() {
  return game::gameLiveSessionGetSessions()[0].booted != 0;
}
constexpr float kMoveSpeed = 500.0f;  // 0x82161768, how fast the bar slides, per second
constexpr float kHoldDelay = 0.3f;  // 0x8210AA10, the delay before a held direction repeats

constexpr const char16_t* kVisualNormal = u"Normal";        // 0x82127BB8
constexpr const char16_t* kVisualEndNormal = u"EndNormal";  // 0x82127BA4
constexpr const char* kSelectCue = "XACT_CUE_ALERTS_ALERT_SELECT";  // 0x8214D94C

constexpr uint32_t kKeyFaceFirst = 22528;  // VK_PAD_A
constexpr uint32_t kKeyFaceLast = 22531;   // VK_PAD_Y
constexpr uint32_t kKeyLeftAlerts = 22549;
constexpr uint32_t kCursorModeClosed = 8;
constexpr uint32_t kActivityAlertsBar = 3;

constexpr uint32_t kMsgGameEvent = 482;
constexpr uint32_t kCommandDismiss = 92;

// The node of a list link (every node starts with its link).
IngameAlertsBarNode_s* NodeOf(ds::dsLinkedListNode_s* link) {
  return reinterpret_cast<IngameAlertsBarNode_s*>(link);
}

// The element of a scene id through the xui system's handle lists, as the bar inlines XuiHandleManager_c::GetObj: 0 for
// id -1.
uiXuiHandle ObjectOfId(IngameAlertsBar_s* self, uint32_t id) {
  if (id == kNoId) {
    return 0;
  }
  return uiXuiHandleManagerGetObj(self->base.scene.system->handleManager, id);
}

// The IngameAlert of a node, null when its handle is not valid. (The original works on the alert at guest address 0
// then; natively the callers skip it.)
IngameAlert_s* AlertOfNode(IngameAlertsBar_s* self, IngameAlertsBarNode_s* node) {
  const uiXuiHandle object = ObjectOfId(self, node->id);
  if (uiXuiHandleIsValid(object) == 0) {
    return nullptr;
  }
  return IngameAlert__GetObjectFromHandle(object);
}

// A node taken out of its list.
void Unlink(IngameAlertsBarNode_s* node) {
  ds::dsLinkedListNode_s* previous = node->link.prevPtr;
  if (previous != nullptr) {
    previous->nextPtr = node->link.nextPtr;
  }
  ds::dsLinkedListNode_s* next = node->link.nextPtr;
  if (next != nullptr) {
    next->prevPtr = node->link.prevPtr;
  }
}

// A node put on the list on show: the walk follows the links' first word from the head while it is set (the head's is
// always clear, so the node goes first).
void AppendShown(IngameAlertsBar_s* self, IngameAlertsBarNode_s* node) {
  ds::dsLinkedListNode_s* last = &self->shown;
  if (self->shown.prevPtr != nullptr) {
    do {
      last = last->prevPtr;
    } while (last->prevPtr != nullptr);
  }
  ds::dsLinkedListNode_s* next = last->nextPtr;
  last->nextPtr = &node->link;
  node->link.prevPtr = last;
  node->link.nextPtr = next;
  if (next != nullptr) {
    next->prevPtr = &node->link;
  }
}

// The node `count - 1` steps along the list on show (the last of `count`), or null when the list is shorter.
IngameAlertsBarNode_s* ShownAt(IngameAlertsBar_s* self, uint32_t count) {
  IngameAlertsBarNode_s* node = NodeOf(self->shown.nextPtr);
  for (uint32_t i = 0; node != nullptr && i != count - 1; ++i) {
    node = NodeOf(node->link.nextPtr);
  }
  return node;
}

// The alert's focus moved: a focused alert loses its focus handle and plays its "Normal" to "EndNormal" range, one
// that was not focused gets the focus; then it is marked `focused`.
void SetAlertFocus(IngameAlert_s* alert, uint32_t focused) {
  const int32_t was = alert->busy;
  alert->busy = static_cast<int32_t>(focused);
  uiXuiFocusManager_s* manager = alert->base.scene.system->focusManager;
  const uint32_t id = alert->base.scene.id;
  if (was != 0) {
    XuiFocusManager___MeRemoveHandle(manager, id);
    uiXuiControlPlayVisualRange(alert->base.scene.handle, kVisualNormal, nullptr, kVisualEndNormal);
    return;
  }
  XuiFocusManager__GiveFocusTo(manager, id);
}

// An alert removed from the bar: the selection moved off it, its view reported once, its sub state set to 8 (gone),
// and its node freed.
void RemoveShownAlert(IngameAlertsBar_s* self, IngameAlertsBarNode_s* node, IngameAlert_s* alert) {
  if (node == self->selected) {
    IngameAlertsBar___MeRearrangeAlerts(self, node->link.nextPtr != nullptr ? 1u : 0u);
  }
  if (alert->viewed == 0) {
    support::supportPinataMsg_Send_AlertViewed(alert->base.scene.id);
    alert->viewed = 1;
  }
  IngameAlert___MeSetSubState(alert, 8);
  Unlink(node);
  node->link.prevPtr = nullptr;
  node->link.nextPtr = nullptr;
  gl::glMemFree(node);
  const uint32_t count = self->count;
  self->layoutDirty = 1;
  self->count = count - 1;
}

// Whether any of the ui state's counters at +120, +56, +124, +20 and +172 is above 0: the scenes that put alerts to
// sleep are open.
bool SleepScenesOpen() {
  for (const uint32_t offset : {120u, 56u, 124u, 20u, 172u}) {
    if (uiStateGetWord(offset) > 0) {
      return true;
    }
  }
  return false;
}

// The walk over a list that _MeWakeUpAlerts and _MeCheckAlertsForBundleLoading share: woken, an alert loads its
// pending bundle; put to sleep while a sleeping scene is open, an alert that can let its bundle go frees its bundles
// and marks it pending. `markAsleep` also records the state. Retail quirk: a node whose handle is not valid works on
// the alert at guest address 0; natively it is skipped.
void WakeOrSleep(IngameAlertsBar_s* self, ds::dsLinkedListNode_s* list, uint32_t wake, bool markAsleep) {
  for (IngameAlertsBarNode_s* node = NodeOf(list->nextPtr); node != nullptr; node = NodeOf(node->link.nextPtr)) {
    IngameAlert_s* alert = AlertOfNode(self, node);
    if (alert == nullptr) {
      continue;
    }
    if (wake != 0) {
      const int32_t pending = alert->bundlePending;
      if (markAsleep) {
        alert->asleep = 0;
      }
      if (pending != 0) {
        IngameAlert___MeLoadBundle(alert, alert->bundleId);
        alert->bundlePending = 0;
      }
      continue;
    }
    if (markAsleep) {
      alert->asleep = 1;
    }
    if (SleepScenesOpen() && AlertFuncs(alert)->canUnloadBundle(alert) != 0) {
      asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&alert->bundle);
      alert->bundleLoading = 0;
      alert->bundlePending = 1;
    }
  }
}

// The cursor hijacked for the bar, or its hijack count raised when it already is.
void HijackCursor(cursor::cursorInst_s* cursor) {
  uint32_t* hijacks = &cursor->busyCount;
  if (*hijacks == 0) {
    cursor::cursorInstHijack(cursor, 1, 1, 0, 0);
    return;
  }
  *hijacks += 1;
}

// One hold of a cursor let go: given back on its last hold, then the count lowered (stage 1
// ui_xui_support_cursorhold.h Release). Retail quirk: a null cursor is read and written at guest address 3660; natively
// it is skipped.
void ReleaseCursor(cursor::cursorInst_s* cursor) {
  if (cursor == nullptr) {
    return;
  }
  uint32_t* holds = &cursor->busyCount;
  if (*holds == 1) {
    cursor::cursorInstUnhijackInlined(cursor);
  }
  *holds -= 1;
}

// An alert's init words from an animal event's alert words. The out pointer (+24) is the event's alert word 5, a
// pointer a native word can not carry: the sender keeps it beside the event while it is sent
// (gameEventGetSendingAnswer). The return callback (+28) and the return alert (+32) start null natively.
void InitFromEvent(IngameAlertsBar_s* self, IngameAlertInit_s* init, const support::supportPinataGameEvent_s* event) {
  init->alertsBar = self->base.scene.id;
  init->automatic = static_cast<int32_t>(event->alert[0]);
  init->keepOpen = static_cast<int32_t>(event->alert[1]);
  init->timed = static_cast<int32_t>(event->alert[2]);
  init->dismissable = static_cast<int32_t>(event->alert[3]);
  init->viewedCancelled = static_cast<int32_t>(event->alert[4]);
  init->idOut = game::gameEventGetSendingAnswer(event);
  init->returnCallback = nullptr;
  init->returnAlert = nullptr;
}

// An alert's params: the bar's id first, then `words` of the event's words from its +4 (its alert words, then its own
// fields).
IngameAlertParams_s* EventParams(IngameAlertsBar_s* self, IngameAlertParams_s* params, const support::supportPinataGameEvent_s* event, uint32_t words) {
  InitFromEvent(self, &params->init, event);
  for (uint32_t i = 0; i + 9 <= words; ++i) {
    params->fields[i] = event->fields[i];
  }
  return params;
}

}  // namespace

// IngameAlertsBar's vtable (0x8214D970). Its hold start and end (+64, +68) are not installed: ui_xui_types.h types those
// slots without the handle the button passes.
const uiXuiSceneFuncs_s* IngameAlertsBarGetFuncs() {
  static const uiXuiSceneFuncs_s* const table = [] {
    uiXuiSceneFuncs_s* funcs = NewSceneFuncs<uiXuiSceneFuncs_s>();
    funcs->onInit = +[](uiXuiScene_s* scene, [[maybe_unused]] void* init) { return IngameAlertsBar__OnInit(AlertOf<IngameAlertsBar_s>(scene)); };
    funcs->onDestroy = +[](uiXuiScene_s* scene) { IngameAlertsBar__OnDestroy(AlertOf<IngameAlertsBar_s>(scene)); };
    funcs->onTick = +[](uiXuiScene_s* scene, float seconds) { IngameAlertsBar__OnTick(AlertOf<IngameAlertsBar_s>(scene), seconds); };
    funcs->onOpenStart = XuiClass_Scene__OnOpenShow;
    funcs->onCloseStart = XuiClass_Scene__OnClosing;
    funcs->onOpened = +[]([[maybe_unused]] uiXuiScene_s* scene) {};
    funcs->onNotifyKeyUp = +[](uiXuiScene_s* scene, uiXuiHandle object, uint32_t key, uint32_t user) { return IngameAlertsBar__OnPressing(AlertOf<IngameAlertsBar_s>(scene), object, key, user); };
    funcs->onSetFocus = +[]([[maybe_unused]] uiXuiScene_s* scene, [[maybe_unused]] uint32_t value) { return 0u; };
    funcs->onKillFocus = +[]([[maybe_unused]] uiXuiScene_s* scene, [[maybe_unused]] uint32_t value) { return 0u; };
    funcs->onKeyRepeat = +[](uiXuiScene_s* scene, uint32_t enable) { return IngameAlertsBar__OnSetEnabled(AlertOf<IngameAlertsBar_s>(scene), enable); };
    funcs->gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { IngameAlertsBar__GameMessageHandler(AlertOf<IngameAlertsBar_s>(scene), msg); };
    funcs->onNamedFrameStart = +[]([[maybe_unused]] uiXuiScene_s* scene, [[maybe_unused]] const char16_t* name) { return 0u; };
    return funcs;
  }();
  return table;
}

// IngameAlertsBar::CreateInstance(hObj, out): a new alerts bar (scene 127), its buttons and cursor hint cleared. S_OK,
// or E_OUTOFMEMORY.
int32_t IngameAlertsBar__CreateInstance(uiXuiHandle object, void** out) {
  IngameAlertsBar_s* bar = NewSceneInstance<IngameAlertsBar_s>(out);
  if (bar == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClass_Scene_Pinata__XuiClass_Scene_Pinata(&bar->base, kSceneAlertsBar);
  bar->base.scene.vtable = IngameAlertsBarGetFuncs();
  bar->switchButton = 0;
  bar->backButton = 0;
  bar->closeButton = 0;
  bar->nextButton = 0;
  bar->previousButton = 0;
  bar->nextButtonDpad = 0;
  bar->previousButtonDpad = 0;
  bar->cursorHint = 0;
  return BindSceneInstance(&bar->base, object, out);
}
DETIP_NATIVE(sub_825D4B80, IngameAlertsBar__CreateInstance);

// IngameAlertsBar::OnDestroy(this): off the bar, every alert on show and waiting destroyed with its node, and the
// cursor freed.
void IngameAlertsBar__OnDestroy(IngameAlertsBar_s* self) {
  const int32_t onBar = self->onBar;
  self->viewing = 0;
  if (onBar != 0) {
    IngameAlertsBar___MeSwitchFromAlertsBar(self);
  }
  for (IngameAlertsBarNode_s* node = NodeOf(self->shown.nextPtr); node != nullptr; node = NodeOf(self->shown.nextPtr)) {
    Unlink(node);
    node->link.prevPtr = nullptr;
    node->link.nextPtr = nullptr;
    const uiXuiHandle object = ObjectOfId(self, node->id);
    if (object != 0) {
      uiXuiSceneInterruptTransitions(object);
      uiXuiDestroyObject(object);
    }
    gl::glMemFree(node);
    self->count -= 1;
  }
  for (IngameAlertsBarNode_s* node = NodeOf(self->waiting.nextPtr); node != nullptr; node = NodeOf(self->waiting.nextPtr)) {
    Unlink(node);
    node->link.nextPtr = nullptr;
    node->link.prevPtr = nullptr;
    const uiXuiHandle object = ObjectOfId(self, node->id);
    if (object != 0) {
      uiXuiSceneInterruptTransitions(object);
      uiXuiDestroyObject(object);
    }
    gl::glMemFree(node);
  }
  Delete(self->cursor.get());
  self->cursor = nullptr;
}
DETIP_NATIVE(sub_825D4F20, IngameAlertsBar__OnDestroy);

// IngameAlertsBar::OnSetEnabled(this, enable): the alerts woken or put to sleep, the bar sliding in (to 0) or out (to
// 300, leaving the bar first), and the subject line shown only while on the bar and enabled. Returns 0.
uint32_t IngameAlertsBar__OnSetEnabled(IngameAlertsBar_s* self, uint32_t enable) {
  self->base.scene.desc.busy = enable;
  IngameAlertsBar___MeWakeUpAlerts(self, &self->shown, enable);
  IngameAlertsBar___MeCheckAlertsForBundleLoading(self, &self->waiting, enable);
  self->moving = 1;
  float target;
  if (enable != 0) {
    target = 0.0f;
  } else {
    if (self->onBar != 0 && self->viewing == 0) {
      IngameAlertsBar___MeSwitchFromAlertsBar(self);
    }
    target = kHiddenY;
  }
  self->targetY = target;
  const uint32_t show = (self->onBar != 0 && enable != 0) ? 1u : 0u;
  IngameAlertSubjectLine_s* line = self->subjectLine;
  line->manual = static_cast<int32_t>(show);
  if (show == 0) {
    IngameAlertSubjectLine__ClearQueue(line);
    line->timer = uiGetSubjectLineDelays()[1];
  }
  self->layoutDirty = 1;
  return 0;
}
DETIP_NATIVE(sub_825D50A8, IngameAlertsBar__OnSetEnabled);

// IngameAlertsBar::_MeWakeUpAlerts(this, list, wake): the alerts of a list woken or put to sleep.
void IngameAlertsBar___MeWakeUpAlerts(IngameAlertsBar_s* self, ds::dsLinkedListNode_s* list, uint32_t wake) {
  WakeOrSleep(self, list, wake, true);
}
DETIP_NATIVE(sub_825D5178, IngameAlertsBar___MeWakeUpAlerts);

// IngameAlertsBar::_MeCheckAlertsForBundleLoading(this, list, wake): the same walk without the sleep marks.
void IngameAlertsBar___MeCheckAlertsForBundleLoading(IngameAlertsBar_s* self, ds::dsLinkedListNode_s* list, uint32_t wake) {
  WakeOrSleep(self, list, wake, false);
}
DETIP_NATIVE(sub_825D5338, IngameAlertsBar___MeCheckAlertsForBundleLoading);

// IngameAlertsBar::OnTick(this, dt): the bar enabled as the ui state allows; while idle on the garden a waiting alert
// gets shown once there is room, automatic alerts are tested and a held direction repeats every 0.3 seconds; then the
// layout, the slide and the cursor tick.
void IngameAlertsBar__OnTick(IngameAlertsBar_s* self, float dt) {
  const uiXuiHandle handle = self->base.scene.handle;
  const uint32_t allowed = uiGameCanShowAlerts();
  if (static_cast<uint32_t>(uiXuiControlIsEnabled(handle)) != allowed) {
    uiXuiControlSetEnable(handle, allowed);
  }
  if (uiXuiControlIsEnabled(handle) != 0 && self->moving == 0 && IngameAlertsBar___MeAreAnyDisplayedAlertsLoadingBundles(self) == 0) {
    IngameAlertsBarNode_s* node = NodeOf(self->waiting.nextPtr);
    if (node != nullptr) {
      IngameAlert_s* waiting = IngameAlert__GetObjectFromHandle(uiXuiHandleManagerGetObj(self->base.scene.system->handleManager, node->id));
      if (waiting->bundleLoading == 0 && IngameAlertsBar___MeMakeRoomForAlert(self) != 0) {
        Unlink(node);
        node->link.prevPtr = nullptr;
        node->link.nextPtr = nullptr;
        AppendShown(self, node);
        IngameAlertsBar___MeOpenAlert(self, IngameAlertsBar___MeGetAlert(self, node->id));
      }
    }
    if (self->viewing == 0) {
      IngameAlertsBar___MeTestAutomaticAlerts(self);
    }
    if (self->viewing == 0) {
      const uint32_t next = self->holdNext;
      if (next != self->holdPrevious) {
        const float left = self->holdTime - dt;
        self->holdTime = left;
        if (!(left > 0.0f)) {
          if (self->selected != nullptr) {
            // The direction is the hold of the next buttons.
            IngameAlertsBar___MeRearrangeAlerts(self, next);
          }
          self->holdTime = kHoldDelay;
        }
      }
    }
  }
  if (self->layoutDirty != 0) {
    IngameAlertsBar___MeLayoutAlerts(self);
  }
  if (self->moving != 0) {
    IngameAlertsBar___MeMove(self, dt);
  }
  if (self->onBar != 0) {
    JournalCursor__Tick(self->cursor, dt);
  }
}
DETIP_NATIVE(sub_825D54F0, IngameAlertsBar__OnTick);

// IngameAlertsBar::_MeMove(this, dt): the bar slid toward its target height at 500 per second, stopping on it.
void IngameAlertsBar___MeMove(IngameAlertsBar_s* self, float dt) {
  ml::mlVec position;
  uiXuiElementGetPosition(self->base.scene.handle, &position);
  const float target = self->targetY;
  const float y = position.y;
  if (!(y < target) && !(y == target)) {
    const float moved = y - dt * kMoveSpeed;
    position.y = moved;
    if (!(moved > target)) {
      self->moving = 0;
      position.y = target;
    }
  } else {
    if (!(y < target)) {
      self->moving = 0;
      return;
    }
    const float moved = y + dt * kMoveSpeed;
    position.y = moved;
    if (!(moved < target)) {
      self->moving = 0;
      position.y = target;
    }
  }
  uiXuiElementSetPosition(self->base.scene.handle, &position);
}
DETIP_NATIVE(sub_825D56F8, IngameAlertsBar___MeMove);

// IngameAlertsBar::AddSubjectLineWarning(this): off the bar, a "placeBeforeAlert" subject with the scene's static text
// put first on the subject line, which ticks at once when it is showing.
void IngameAlertsBar__AddSubjectLineWarning(IngameAlertsBar_s* self) {
  if (self->onBar != 0) {
    return;
  }
  char key[160] = {};
  XuiClass_Scene_Pinata__GetStaticTextLoctextId(&self->base, key);
  IngameAlertSubjectLine_s* line = self->subjectLine;
  IngameAlertSubject_s* subject = static_cast<IngameAlertSubject_s*>(ds::dsList2InsertAt(&line->queue, 0));
  line->timer = uiGetSubjectLineDelays()[1];
  libcmt::strncpy_s(subject->key, kSubjectKeySize, key, kSubjectKeySize - 1);
  subject->args = nullptr;
  subject->award = nullptr;
  libcmt::strncpy_s(subject->label, kSubjectNameSize, "text", kSubjectNameSize - 1);
  libcmt::strncpy_s(subject->tag, kSubjectNameSize, "placeBeforeAlert", kSubjectNameSize - 1);
  if (line->base.scene.state == 5 && line->subState == 1) {
    line->base.scene.vtable->onTick(&line->base.scene, app::appGetDeltaTick());
  }
}
DETIP_NATIVE(sub_825D5BD8, IngameAlertsBar__AddSubjectLineWarning);

// IngameAlertsBar::OnPressing(this, object, key, user): the press passed on to OnPress while the bar is enabled, still
// and loaded; on the bar, the face keys and 22549 are left to the alerts, and nothing passes while an alert is open;
// off the bar only the switch button passes. Returns whether it was handled.
uint32_t IngameAlertsBar__OnPressing(IngameAlertsBar_s* self, uiXuiHandle object, uint32_t key, [[maybe_unused]] uint32_t user) {
  if (uiXuiControlIsEnabled(self->base.scene.handle) == 0 || self->moving != 0 || IngameAlertsBar___MeAreAnyDisplayedAlertsLoadingBundles(self) != 0) {
    return 0;
  }
  if (self->onBar == 0) {
    if (object != self->switchButton) {
      return 0;
    }
  } else {
    if (key >= kKeyFaceFirst && (key <= kKeyFaceLast || key == kKeyLeftAlerts)) {
      return 0;
    }
    if (self->viewing != 0) {
      return 0;
    }
  }
  return IngameAlertsBar__OnPress(self, object);
}
DETIP_NATIVE(sub_825D5CC8, IngameAlertsBar__OnPressing);

// IngameAlertsBar hold start (vtable +64, name proposed)(this, button): a held next or previous button starts
// repeating after 0.3 seconds. Returns whether it was one.
uint32_t IngameAlertsBar__OnHoldStart(IngameAlertsBar_s* self, uiXuiHandle object) {
  if (object == self->nextButton || object == self->nextButtonDpad) {
    self->holdNext = 1;
    self->holdTime = kHoldDelay;
    return 1;
  }
  if (object == self->previousButton || object == self->previousButtonDpad) {
    self->holdPrevious = 1;
    self->holdTime = kHoldDelay;
    return 1;
  }
  return 0;
}
DETIP_NATIVE(sub_825D5D78, IngameAlertsBar__OnHoldStart);

// IngameAlertsBar hold end (vtable +68, name proposed)(this, button): the repeat of a released button stopped.
uint32_t IngameAlertsBar__OnHoldEnd(IngameAlertsBar_s* self, uiXuiHandle object) {
  if (object == self->nextButton || object == self->nextButtonDpad) {
    self->holdNext = 0;
    return 1;
  }
  if (object == self->previousButton || object == self->previousButtonDpad) {
    self->holdPrevious = 0;
    return 1;
  }
  return 0;
}
DETIP_NATIVE(sub_825D5DE8, IngameAlertsBar__OnHoldEnd);

// IngameAlertsBar::OnPress(this, object): the switch button goes to the bar, back and close leave it (close also sets
// the garden cursor's mode to 8), and on the bar the next and previous buttons move the selection. Returns whether it
// was handled.
uint32_t IngameAlertsBar__OnPress(IngameAlertsBar_s* self, uiXuiHandle object) {
  uint32_t handled = 0;
  if (object == self->switchButton) {
    if (self->count != 0 && self->onBar == 0) {
      IngameAlertsBar___MeSwitchToAlertsBar(self, 1);
      handled = 1;
    }
  } else if ((object == self->backButton || object == self->closeButton) && self->onBar != 0) {
    IngameAlertsBar___MeSwitchFromAlertsBar(self);
    handled = 1;
    if (object == self->closeButton) {
      cursor::cursorInst_s* cursor = GardenCursor(self->base.scene.system->scene, 0);
      if (cursor != nullptr) {
        cursor::cursorInstSetControlMode(cursor, kCursorModeClosed);
      }
    }
  }
  if (self->onBar != 0 && self->viewing == 0) {
    if (object == self->nextButton || object == self->nextButtonDpad) {
      IngameAlertsBar___MeRearrangeAlerts(self, 1);
      handled = 1;
    } else if (object == self->previousButton || object == self->previousButtonDpad) {
      IngameAlertsBar___MeRearrangeAlerts(self, 0);
      handled = 1;
    }
  }
  return handled;
}
DETIP_NATIVE(sub_825D5E40, IngameAlertsBar__OnPress);

// IngameAlertsBar::_MeTestAutomaticAlerts(this): from the last alert on show back to the first, an automatic alert
// (sub state 3) that is due appears; one that wants the bar (its switch kind) proposes the switch to it, the bar opening
// on it when the proposal goes through. Stops once both kinds have been tried.
void IngameAlertsBar___MeTestAutomaticAlerts(IngameAlertsBar_s* self) {
  const uint32_t count = self->count;
  if (count == 0 || self->viewing != 0) {
    return;
  }
  ds::dsLinkedListNode_s* head = &self->shown;
  IngameAlertsBarNode_s* node = ShownAt(self, count);
  if (&node->link == head) {
    return;
  }
  bool triedKind = false;
  bool triedOther = false;
  do {
    if (node == nullptr) {
      // The original spins here for ever; it never sees a null node (the walk ends at the head).
      return;
    }
    IngameAlert_s* alert = IngameAlertsBar___MeGetAlert(self, node->id);
    if (alert != nullptr && alert->subState == 3) {
      if (AlertFuncs(alert)->isDue(alert) != 0) {
        if ((std::bit_cast<uint32_t>(alert->targetX) & 0x7F800000u) != 0x7F800000u) {
          IngameAlert___MeAutoAppear(alert);
          XuiClass_Scene_Pinata__ModifyAbility(&alert->base, kCommandDismiss, 1);
          IngameAlert___MeSetSubState(alert, 4);
        }
        self->layoutDirty = 1;
      } else {
        const uint32_t kind = AlertFuncs(alert)->barSwitchKind(alert);
        bool tried;
        if (kind != 0) {
          tried = triedKind;
          triedKind = true;
        } else {
          tried = triedOther;
          triedOther = true;
        }
        if (!tried) {
          if (self->onBar != 0) {
            cursor::cursorMain_s* cursors = cursor::cursorMainGetWorkspace(app::appSceneGetDrawnScene());
            cursor::cursorInstStopTalkingToTarget(cursor::cursorMainGetDefaultCursor(cursors));
          }
          if (support::supportPinataMsg_Send_ProposeAlertsBarSwitch(app::appSceneGetDrawnScene(), 1, kind) != 0 || (self->onBar != 0 && support::supportPinataMsg_Send_ProposeAlertsBarSwitch(app::appSceneGetDrawnScene(), 0, kind) != 0)) {
            IngameAlertsBar__SwitchToAutomaticAlert(self, node->id);
            return;
          }
        }
        if (triedOther && triedKind) {
          return;
        }
      }
    }
    node = NodeOf(node->link.prevPtr);
  } while (&node->link != head);
}
DETIP_NATIVE(sub_825D5A08, IngameAlertsBar___MeTestAutomaticAlerts);

// IngameAlertsBar::_MeSwitchToAlertsBar(this, propose): onto the bar (after a proposal to the session when asked): the
// garden cursor (and a sub garden's main one) hijacked, a pinata waiting to talk to it stopped, the first alert selected
// and focused, the buttons switched, the alerts lit and the player's activity 3 set.
void IngameAlertsBar___MeSwitchToAlertsBar(IngameAlertsBar_s* self, uint32_t propose) {
  if (propose != 0) {
    if (support::supportPinataMsg_Send_ProposeAlertsBarSwitch(app::appSceneGetReallyActiveScene(), 0, 0) == 0) {
      return;
    }
  }
  app::appScene_s* scene = app::appSceneGetReallyActiveScene();
  cursor::cursorInst_s* cursor = GardenCursor(scene, 0);
  if (cursor == nullptr) {
    return;
  }
  self->cursorHintPending = 1;
  avatar::avatarInst_s* talker = cursor::cursorInstGetTalker(cursor);
  if (talker != nullptr && talker->_pinata.tagClass == kTagClassHelper && support::supportPinataActorTalkToPlayerIsWaitingToTalk(talker) != 0) {
    support::supportPinataMsg_Send_TalkToPlayerStop(talker, reinterpret_cast<obj::objInst_s*>(cursor));
  }
  HijackCursor(cursor);
  if (support::supportSceneIsThisASubGardenScene(scene) != 0) {
    // Retail quirk: without a garden scene in state 1 the hijack count is read and raised at guest address 3660;
    // natively that is skipped.
    cursor::cursorInst_s* main = GardenCursor(app::appSceneGetSceneInState(1), 0);
    if (main != nullptr) {
      HijackCursor(main);
    }
  }
  IngameAlertsBarNode_s* first = NodeOf(self->shown.nextPtr);
  self->selected = first;
  IngameAlert_s* alert = IngameAlertsBar___MeGetAlert(self, first->id);
  SetAlertFocus(alert, 1);
  IngameAlertsBar__NotifySelectedAlertMoved(self, alert);
  self->subjectLine->manual = 1;
  if (propose != 0) {
    IngameAlertsBar___MeAddSubjectLineText(self, alert, nullptr);
  }
  uiXuiControlSetEnable(self->backButton, 1);
  uiXuiControlSetEnable(self->closeButton, 1);
  uiXuiControlSetEnable(self->switchButton, 0);
  IngameAlertsBar___MeSetAlertsOpacity(self, 1);
  support::supportPinataMsg_Send_SetPlayerActivity(kActivityAlertsBar, 1);
  uiGameCanDoTakeForScene0(scene);
  if (support::supportSceneIsThisASubGardenScene(scene) != 0) {
    uiGameCanDoTakeForScene0(app::appSceneGetSceneInState(1));
  }
  IngameAlertsBar___MePlayAlertSelectedSfx(self);
  self->onBar = 1;
}
DETIP_NATIVE(sub_825D5F88, IngameAlertsBar___MeSwitchToAlertsBar);

// IngameAlertsBar::NotifySelectedAlertMoved(this, alert): the bar's cursor sent to the alert (its selector's position
// plus the element's), the cursor hint shown the first time.
void IngameAlertsBar__NotifySelectedAlertMoved(IngameAlertsBar_s* self, IngameAlert_s* alert) {
  ml::mlVec element;
  uiXuiElementGetPosition(alert->base.scene.handle, &element);
  const uint32_t hintPending = static_cast<uint32_t>(self->cursorHintPending);
  ml::mlVec2 target{alert->selectorPosition.x + element.x, alert->selectorPosition.y + element.y};
  JournalCursor__SetWanted(self->cursor, 0, 1, &target, alert->selectorWidth, alert->selectorHeight, 0.0f, 1.0f, 1, hintPending, 0);
  if (self->cursorHintPending != 0) {
    uiXuiElementSetShow(self->cursorHint, 1);
    self->cursorHintPending = 0;
  }
}
DETIP_NATIVE(sub_825D69A0, IngameAlertsBar__NotifySelectedAlertMoved);

// IngameAlertsBar::_MeSetAlertsOpacity(this, on): every alert on show marked lit or not and, unless it is sliding in
// or its scene is opening, lit (1.0) or dimmed.
void IngameAlertsBar___MeSetAlertsOpacity(IngameAlertsBar_s* self, uint32_t on) {
  for (IngameAlertsBarNode_s* node = NodeOf(self->shown.nextPtr); node != nullptr; node = NodeOf(node->link.nextPtr)) {
    IngameAlert_s* alert = AlertOfNode(self, node);
    if (alert == nullptr) {
      continue;
    }
    const int32_t subState = alert->subState;
    alert->focused = static_cast<int32_t>(on);
    if (subState == 1 || alert->base.scene.state == 1) {
      continue;
    }
    const float opacity = on != 0 ? 1.0f : uiGetAlertParams()->hiddenOpacity;
    uiXuiElementSetOpacity(alert->base.scene.handle, opacity);
  }
}
DETIP_NATIVE(sub_825D6A48, IngameAlertsBar___MeSetAlertsOpacity);

// IngameAlertsBar::_MeRearrangeAlerts(this, forward): the selection moved to the next alert (wrapping to the first) or
// the previous one (wrapping to the last), the focus and the cursor moved with it. Returns whether it moved.
uint32_t IngameAlertsBar___MeRearrangeAlerts(IngameAlertsBar_s* self, uint32_t forward) {
  const uint32_t count = self->count;
  if (count <= 1) {
    return 0;
  }
  IngameAlertsBarNode_s* selected = self->selected;
  ds::dsLinkedListNode_s* head = &self->shown;
  IngameAlertsBarNode_s* next;
  if (forward != 0) {
    next = NodeOf(selected->link.nextPtr);
    if (next == nullptr) {
      next = NodeOf(self->shown.nextPtr);
    }
  } else {
    next = NodeOf(selected->link.prevPtr);
    if (&next->link == head) {
      next = ShownAt(self, count);
    }
  }
  if (next == nullptr || &next->link == head) {
    return 0;
  }
  SetAlertFocus(IngameAlertsBar___MeGetAlert(self, selected->id), 0);
  self->selected = next;
  IngameAlert_s* alert = IngameAlertsBar___MeGetAlert(self, next->id);
  SetAlertFocus(alert, 1);
  IngameAlertsBar__NotifySelectedAlertMoved(self, alert);
  IngameAlertsBar___MePlayAlertSelectedSfx(self);
  IngameAlertsBar___MeAddSubjectLineText(self, alert, nullptr);
  self->layoutDirty = 1;
  return 1;
}
DETIP_NATIVE(sub_825D6B88, IngameAlertsBar___MeRearrangeAlerts);

// IngameAlertsBar::_MeGetAlert(this, id): the IngameAlert of a scene id, null when its handle is not valid.
IngameAlert_s* IngameAlertsBar___MeGetAlert(IngameAlertsBar_s* self, uint32_t id) {
  const uiXuiHandle object = uiXuiHandleManagerGetObj(self->base.scene.system->handleManager, id);
  if (uiXuiHandleIsValid(object) == 0) {
    return nullptr;
  }
  return IngameAlert__GetObjectFromHandle(object);
}
DETIP_NATIVE(sub_825D6D20, IngameAlertsBar___MeGetAlert);

// IngameAlertsBar::AddAlert(this, sceneId, params): an alert scene created as a child of the bar (or, without a garden,
// the params' out id set to -1). It goes on show when the garden is the first player's, nothing waits, it is loaded
// and there is room on an enabled bar (a lone sliding alert before it gets sub state 2); otherwise it waits. Its saved
// alert goes to the ui player's alerts log.
void IngameAlertsBar__AddAlert(IngameAlertsBar_s* self, uint32_t sceneId, IngameAlertInit_s* params) {
  uiXuiSystem_s* system = self->base.scene.system;
  app::appScene_s* garden = system->scene;
  if (garden == nullptr) {
    if (params->idOut != nullptr) {
      *params->idOut = kNoId;
    }
    return;
  }
  uint32_t created = 0;
  uiXuiSceneCreateInit_s create = {};
  const bool otherPlayer = garden->mode != 1;
  create.data = params;
  create.rendersToTexture = 0;
  create.owner = self->base.scene.owner;
  create.parent = self->base.scene.childScene;
  create.user = static_cast<uint8_t>(uiSystemInstGetUserIndex());
  const int32_t id = static_cast<int32_t>(uiXuiSystemCreateScene(system, sceneId, &created, &create, 0, 0));
  if (id == -1) {
    return;
  }
  uiXuiElementAddChild(self->base.scene.handle, created);
  IngameAlertsBarNode_s* node = static_cast<IngameAlertsBarNode_s*>(gl::glMemAlloc(sizeof(IngameAlertsBarNode_s)));
  node->id = static_cast<uint32_t>(id);
  node->index = self->count;
  bool show = false;
  if (!otherPlayer && self->waiting.nextPtr == nullptr) {
    IngameAlert_s* alert = IngameAlert__GetObjectFromHandle(uiXuiHandleManagerGetObj(system->handleManager, static_cast<uint32_t>(id)));
    show = alert->bundleLoading == 0 && IngameAlertsBar___MeMakeRoomForAlert(self) != 0 && uiXuiControlIsEnabled(self->base.scene.handle) != 0 && uiGameCanShowAlerts() != 0;
  }
  if (show) {
    const uint32_t count = self->count;
    if (count != 0) {
      IngameAlert_s* last = IngameAlertsBar___MeGetAlert(self, ShownAt(self, count)->id);
      if (last->subState == 1) {
        IngameAlert___MeSetSubState(last, 2);
      }
    }
    AppendShown(self, node);
  } else {
    ds::dsLinkedListNode_s* last = &self->waiting;
    if (self->waiting.nextPtr != nullptr) {
      do {
        last = last->nextPtr;
      } while (last->nextPtr != nullptr);
    }
    last->nextPtr = &node->link;
    node->link.prevPtr = last;
    node->link.nextPtr = nullptr;
  }
  IngameAlert_s* alert = IngameAlertsBar___MeGetAlert(self, node->id);
  uiGameAlertSaved_s* saved = AlertFuncs(alert)->createSaveableAlert(alert);
  if (saved != nullptr) {
    playerAlertsAddAlert(playerInstGetAlerts(uiGetUiPlayer()), saved);
    gl::glMemFree(saved);
  }
  const bool ignored = cheats::cheatsAlertIgnoring(alert, static_cast<int32_t>(sceneId));  // native only: the cheat Ignore Alerts (game/cheats)
  if (show) {
    IngameAlertsBar___MeOpenAlert(self, alert);
  }
  if (ignored) {
    cheats::cheatsAlertIgnored(alert);
  }
}
DETIP_NATIVE(sub_825D6D88, IngameAlertsBar__AddAlert);

// IngameAlertsBar::_MeMakeRoomForAlert(this): with eight alerts on show, the newest that can go is removed, from the
// eighth back. Returns whether there is room.
uint32_t IngameAlertsBar___MeMakeRoomForAlert(IngameAlertsBar_s* self) {
  if (self->count != kMaxShown) {
    return 1;
  }
  ds::dsLinkedListNode_s* head = &self->shown;
  IngameAlertsBarNode_s* node = ShownAt(self, kMaxShown);
  if (&node->link == head) {
    return 0;
  }
  do {
    // Retail quirk: a node whose handle is not valid asks the alert at guest address 0; natively it is passed by.
    IngameAlert_s* alert = AlertOfNode(self, node);
    if (alert != nullptr && AlertFuncs(alert)->canBeRemoved(alert) != 0) {
      RemoveShownAlert(self, node, alert);
      return 1;
    }
    node = NodeOf(node->link.prevPtr);
  } while (&node->link != head);
  return 0;
}
DETIP_NATIVE(sub_825D7030, IngameAlertsBar___MeMakeRoomForAlert);

// IngameAlertsBar::_MeAreAnyDisplayedAlertsLoadingBundles(this): whether an alert on show is still loading. (The
// original reads its frame's last object when a lookup fails; natively an alert that is not found is not loading.)
uint32_t IngameAlertsBar___MeAreAnyDisplayedAlertsLoadingBundles(IngameAlertsBar_s* self) {
  for (IngameAlertsBarNode_s* node = NodeOf(self->shown.nextPtr); node != nullptr; node = NodeOf(node->link.nextPtr)) {
    IngameAlert_s* alert = IngameAlert__GetObjectFromHandle(ObjectOfId(self, node->id));
    if (alert != nullptr && alert->bundleLoading != 0) {
      return 1;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_825D7230, IngameAlertsBar___MeAreAnyDisplayedAlertsLoadingBundles);

// IngameAlertsBar::_MeOpenAlert(this, alert): the alert shown in the bar, lit or dimmed unless it is sliding in, its
// subject line text added (for an alert with an award to show, or any while off the bar unless it is automatic), its
// pending bundle loaded, and counted.
void IngameAlertsBar___MeOpenAlert(IngameAlertsBar_s* self, IngameAlert_s* alert) {
  uiXuiSceneNavigateFirst(self->base.scene.system->root, alert->base.scene.handle, uiSystemInstGetUserIndex() & 0xFFu);
  const int32_t subState = alert->subState;
  const bool onBar = self->onBar != 0;
  alert->focused = onBar ? 1 : 0;
  if (subState != 1 && alert->base.scene.state != 1) {
    const float opacity = onBar ? 1.0f : uiGetAlertParams()->hiddenOpacity;
    uiXuiElementSetOpacity(alert->base.scene.handle, opacity);
  }
  const award::awardId_s* extra = AlertFuncs(alert)->takeNewName(alert);
  if (extra != nullptr || (alert->init.automatic == 0 && self->onBar == 0)) {
    IngameAlertsBar___MeAddSubjectLineText(self, alert, extra);
  }
  const int32_t pending = alert->bundlePending;
  alert->asleep = 0;
  if (pending != 0) {
    IngameAlert___MeLoadBundle(alert, alert->bundleId);
    alert->bundlePending = 0;
  }
  const uint32_t count = self->count;
  self->layoutDirty = 1;
  self->count = count + 1;
}
DETIP_NATIVE(sub_825D7318, IngameAlertsBar___MeOpenAlert);

// IngameAlertsBar::_MeAddSubjectLineText(this, alert, extra): the alert's subject text and arguments added to the bar's
// subject line, or with an award to show to the award subject line. (The original builds the argument list inline,
// as uiLocTextArgListInit does.)
void IngameAlertsBar___MeAddSubjectLineText(IngameAlertsBar_s* self, IngameAlert_s* alert, const award::awardId_s* extra) {
  if (cheats::cheatsAlertSubjectHeld(alert)) {  // native only: an alert Ignore Alerts ends runs no subject line (game/cheats)
    return;
  }
  const char* label = nullptr;
  const char* tag = nullptr;
  char key[176] = {};
  uiLocTextArgList_s* args = uiLocTextArgListInit();
  if (AlertFuncs(alert)->getSubjectLineText(alert, key, args, &label, &tag) != 0) {
    if (extra != nullptr) {
      IngameAlertSubjectLine__AddSubject(self->subjectLineOnBar, key, args, label, tag, extra, 0);
    } else {
      IngameAlertSubjectLine__AddSubject(self->subjectLine, key, args, label, tag, nullptr, 0);
    }
  }
  uiLocTextArgListRelease(args);
}
DETIP_NATIVE(sub_825D7438, IngameAlertsBar___MeAddSubjectLineText);

// IngameAlertsBar::RemoveAlert(this, id): an alert on show removed for good (leaving the bar when it is the last); a
// waiting one destroyed with its node. Retail quirk: an id in neither list unlinks and frees the node at guest address
// 0; natively nothing happens.
void IngameAlertsBar__RemoveAlert(IngameAlertsBar_s* self, uint32_t id) {
  for (IngameAlertsBarNode_s* node = NodeOf(self->shown.nextPtr); node != nullptr; node = NodeOf(node->link.nextPtr)) {
    if (node->id == id) {
      if (self->onBar != 0 && self->count == 1) {
        IngameAlertsBar___MeSwitchFromAlertsBar(self);
      }
      IngameAlertsBar___MeRemoveAlert(self, node, 1);
      return;
    }
  }
  IngameAlertsBarNode_s* node = nullptr;
  for (IngameAlertsBarNode_s* waiting = NodeOf(self->waiting.nextPtr); waiting != nullptr; waiting = NodeOf(waiting->link.nextPtr)) {
    if (waiting->id == id) {
      node = waiting;
      break;
    }
  }
  if (node == nullptr) {
    return;
  }
  Unlink(node);
  node->link.prevPtr = nullptr;
  node->link.nextPtr = nullptr;
  const uiXuiHandle object = uiXuiHandleManagerGetObj(self->base.scene.system->handleManager, node->id);
  if (object != 0) {
    uiXuiSceneInterruptTransitions(object);
    uiXuiDestroyObject(object);
  }
  gl::glMemFree(node);
}
DETIP_NATIVE(sub_825D7500, IngameAlertsBar__RemoveAlert);

// IngameAlertsBar::_MeRemoveAlert(this, node, a, force): the alert of a node removed when forced or when it agrees to
// go. Returns whether it was removed. (Its unused third argument is dropped.)
uint32_t IngameAlertsBar___MeRemoveAlert(IngameAlertsBar_s* self, IngameAlertsBarNode_s* node, uint32_t force) {
  IngameAlert_s* alert = IngameAlertsBar___MeGetAlert(self, node->id);
  if (force == 0 && AlertFuncs(alert)->canBeRemoved(alert) == 0) {
    return 0;
  }
  RemoveShownAlert(self, node, alert);
  return 1;
}
DETIP_NATIVE(sub_825D7628, IngameAlertsBar___MeRemoveAlert);

// IngameAlertsBar::SwitchToAutomaticAlert(this, id): the bar opened on an automatic alert: onto the bar when not on it
// (the alert marked as cancelled so the bar is left after it), the previous selection's pip played back or its remote
// camera closed and its focus moved, then the alert selected and focused, and its automatic action started.
void IngameAlertsBar__SwitchToAutomaticAlert(IngameAlertsBar_s* self, uint32_t id) {
  if (cheats::cheatsAlertSwitchEnded(self, id)) {  // native only: No Pip Popups ends an alert that only tells (game/cheats)
    return;
  }
  IngameAlertsBarNode_s* node = NodeOf(self->shown.nextPtr);
  while (node != nullptr && node->id != id) {
    node = NodeOf(node->link.nextPtr);
  }
  if (node == nullptr) {
    return;
  }
  IngameAlert_s* alert = IngameAlertsBar___MeGetAlert(self, id);
  if (self->onBar == 0) {
    IngameAlertsBar___MeSwitchToAlertsBar(self, 0);
    alert->init.viewedCancelled = 1;
  }
  IngameAlertsBarNode_s* selected = self->selected;
  if (node != selected) {
    if (selected != nullptr) {
      IngameAlert_s* previous = IngameAlertsBar___MeGetAlert(self, selected->id);
      const int32_t subState = previous->subState;
      if (subState == 5) {
        if (previous->init.keepOpen == 0) {
          previous->init.keepOpen = 0;
        }
        const uiXuiHandle scene = uiXuiHandleManagerGetObj(previous->base.scene.system->handleManager, previous->pip);
        if (scene != 0) {
          uiXuiSceneInterruptTransitions(scene);
          uiXuiScenePlayBackFromTransition(scene);
        }
      } else if (subState == 6) {
        IngameAlert__CloseAction(previous, previous->init.keepOpen == 0 ? 1u : 0u);
      }
      SetAlertFocus(previous, 0);
    }
    self->selected = node;
    SetAlertFocus(alert, 1);
    IngameAlertsBar__NotifySelectedAlertMoved(self, alert);
  }
  AlertFuncs(alert)->automaticAction(alert);
}
DETIP_NATIVE(sub_825D7728, IngameAlertsBar__SwitchToAutomaticAlert);

// IngameAlertsBar::_MeAddAlertMate(this, mate): a mate alert (scene 133) made from the mate event: the bar's id, the
// event's alert words, its +56 (the house) and +36 to +44, and its 6 byte uid from +48. Natively the uid's bytes are
// the event's fields 3 and 4 in turn: the event's layout keeps them in two fields.
void IngameAlertsBar___MeAddAlertMate(IngameAlertsBar_s* self, const support::supportPinataGameEvent_s* mate) {
  IngameAlertMateParams_s params = {};
  InitFromEvent(self, &params.init, mate);
  params.house = mate->fields[5];
  params.parentA = mate->fields[0];
  params.parentB = mate->fields[1];
  params.animal = mate->fields[2];
  std::memcpy(params.uid, &mate->fields[3].word, 4);
  std::memcpy(params.uid + 4, &mate->fields[4].word, 2);
  IngameAlertsBar__AddAlert(self, 133, &params.init);
}
DETIP_NATIVE(sub_825D7CB0, IngameAlertsBar___MeAddAlertMate);

// IngameAlertsBar::_MeAddAlertMail(this, mail): a mail alert (scene 132) made from the mail event: the bar's id, the
// event's words +4 to +52 and its two 16 byte ids (+56 and +72), the time it was sent (a SYSTEMTIME) and its own id.
// The event is the mail event's layout (gameEventMail_s), which keeps the ids after its five fields: read as the
// generic event's fields 5 to 9, a 64 bit build took every other word of them (the sent time's year and month, then
// its hour and minute as the day, so a crate came "at 2026:12 12/32/2026"). The second id runs 12 bytes past a 76 byte
// event on the guest; natively the generic event is large enough to hold the mail event whole.
void IngameAlertsBar___MeAddAlertMail(IngameAlertsBar_s* self, const support::supportPinataGameEvent_s* mail) {
  static_assert(DETIP_NATIVE_POINTER_BITS == 32 || sizeof(game::gameEventMail_s) <= sizeof(support::supportPinataGameEvent_s));
  IngameAlertMailParams_s params = {};
  InitFromEvent(self, &params.init, mail);
  params.sender = mail->fields[0];
  params.text = mail->fields[1];
  params.kind = mail->fields[2];
  params.crate = mail->fields[3];
  params.flags = mail->fields[4];
  const auto* const event = reinterpret_cast<const game::gameEventMail_s*>(mail);
  std::memcpy(params.mailId, event->sentTime, sizeof(params.mailId));
  std::memcpy(params.sentId, event->name, sizeof(params.sentId));
  IngameAlertsBar__AddAlert(self, 132, &params.init);
}
DETIP_NATIVE(sub_825D7DA0, IngameAlertsBar___MeAddAlertMail);

// IngameAlertsBar::_MePlayAlertSelectedSfx(this): the alert select cue played once in the xui system's scene at full
// volume.
void IngameAlertsBar___MePlayAlertSelectedSfx(IngameAlertsBar_s* self) {
  char name[128] = {};
  std::memcpy(name, kSelectCue, std::strlen(kSelectCue) + 1);
  app::appScene_s* scene = uiXuiSystemGetSceneWorkspace(self->base.scene.system, 0);
  const uint32_t token = audio::audioCueIdGetToken(name);
  scene::sceneSfxOneShotHash(scene, &token, nullptr, nullptr, 1.0f);
}
DETIP_NATIVE(sub_825D7EA8, IngameAlertsBar___MePlayAlertSelectedSfx);

// IngameAlertsBar::NotifyAlertViewing(this, viewing): an alert opened (the drawn garden's cursor stops talking) or
// closed (the selected alert's subject text back); the bar's buttons and cursor hint follow.
void IngameAlertsBar__NotifyAlertViewing(IngameAlertsBar_s* self, uint32_t viewing) {
  if (AlertsBarBlocked() || static_cast<int32_t>(viewing) == self->viewing) {
    return;
  }
  if (viewing != 0) {
    cursor::cursorInst_s* cursor = GardenCursor(app::appSceneGetReallyActiveScene(), 0);
    if (cursor != nullptr) {
      cursor::cursorInstStopTalkingToTarget(cursor);
    }
  } else {
    IngameAlert_s* alert = IngameAlertsBar___MeGetAlert(self, self->selected->id);
    IngameAlertsBar___MeAddSubjectLineText(self, alert, nullptr);
  }
  const uint32_t enable = viewing == 0 ? 1u : 0u;
  uiXuiControlSetEnable(self->nextButtonDpad, enable);
  uiXuiControlSetEnable(self->previousButtonDpad, enable);
  uiXuiControlSetEnable(self->nextButton, enable);
  uiXuiControlSetEnable(self->previousButton, enable);
  self->cursorHintPending = 1;
  uiXuiElementSetShow(self->cursorHint, enable);
  self->viewing = static_cast<int32_t>(viewing);
}
DETIP_NATIVE(sub_825D7F30, IngameAlertsBar__NotifyAlertViewing);

// IngameAlertsBar::AreAnyAutomaticAlerts(this, list): whether an alert of the list is automatic. Retail quirk: a node
// whose handle is not valid reads the alert at guest address 0; natively it is passed by.
uint32_t IngameAlertsBar__AreAnyAutomaticAlerts(IngameAlertsBar_s* self, ds::dsLinkedListNode_s* list) {
  for (IngameAlertsBarNode_s* node = NodeOf(list->nextPtr); node != nullptr; node = NodeOf(node->link.nextPtr)) {
    IngameAlert_s* alert = AlertOfNode(self, node);
    if (alert != nullptr && alert->init.automatic != 0) {
      return 1;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_825D8030, IngameAlertsBar__AreAnyAutomaticAlerts);

// uiXuiIngameAlertsBarAreAnyAutomaticAlerts(): whether the first alerts bar (the first id of scene 127's handle list)
// has an automatic alert waiting or on show.
uint32_t uiXuiIngameAlertsBarAreAnyAutomaticAlerts() {
  uiXuiSystem_s* system = uiSystemInstGetXuiSystem();
  if (system == nullptr) {
    return 0;
  }
  uiXuiHandleManager_s* handles = system->handleManager;
  const uiXuiHandleList_s* list = handles->lists[kSceneAlertsBar];
  if (list == nullptr) {
    return 0;
  }
  const ds::dsList_s* nodes = list->list;
  const int32_t id = (nodes != nullptr && nodes->listSize > 0) ? static_cast<int32_t>(reinterpret_cast<const uiXuiHandleNode_s*>(nodes->base.get())->handle) : -1;
  if (id == -1) {
    return 0;
  }
  IngameAlertsBar_s* bar = IngameAlertsBar__GetObjectFromHandle(uiXuiHandleManagerGetObj(handles, static_cast<uint32_t>(id)));
  if (IngameAlertsBar__AreAnyAutomaticAlerts(bar, &bar->waiting) != 0) {
    return 1;
  }
  return IngameAlertsBar__AreAnyAutomaticAlerts(bar, &bar->shown) != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_825D8138, uiXuiIngameAlertsBarAreAnyAutomaticAlerts);

// IngameAlertsBar::GameMessageHandler(this, msg): an animal event (482) becomes its alert: 1 a new species (scene 131),
// 2 a character (134), 3 a fight with its loser (135, flagged), 4 an evolution with its result (130), 5 a first
// sighting (129), 6 a mail, 8 a mate with its partner, 11 a fight between two (135). Nothing else is handled.
void IngameAlertsBar__GameMessageHandler(IngameAlertsBar_s* self, obj::objMsg_s* msg) {
  if (msg->id != kMsgGameEvent) {
    return;
  }
  const support::supportPinataGameEvent_s* event = reinterpret_cast<support::supportPinataMsgGameEvent_s*>(msg)->event;
  IngameAlertParams_s params = {};
  switch (event->type) {
    case 1:
      IngameAlertsBar__AddAlert(self, 131, &EventParams(self, &params, event, 10)->init);
      break;
    case 2:
      IngameAlertsBar__AddAlert(self, 134, &EventParams(self, &params, event, 18)->init);
      break;
    case 3:
      if (event->fields[1].word != 0) {
        EventParams(self, &params, event, 9);
        params.fields[1].word = 1;
        params.fields[2] = event->fields[2];
        IngameAlertsBar__AddAlert(self, 135, &params.init);
      }
      break;
    case 4:
      if (event->fields[2].word != 0) {
        IngameAlertsBar__AddAlert(self, 130, &EventParams(self, &params, event, 10)->init);
      }
      break;
    case 5:
      IngameAlertsBar__AddAlert(self, 129, &EventParams(self, &params, event, 9)->init);
      break;
    case 6:
      IngameAlertsBar___MeAddAlertMail(self, event);
      break;
    case 8:
      if (event->fields[6].word != 0) {
        IngameAlertsBar___MeAddAlertMate(self, event);
      }
      break;
    case 11:
      if (event->fields[1].word != 0 && event->fields[2].word != 0) {
        EventParams(self, &params, event, 9);
        params.fields[1].word = 0;
        params.fields[2].word = 1;
        IngameAlertsBar__AddAlert(self, 135, &params.init);
      }
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_825D78E8, IngameAlertsBar__GameMessageHandler);

// IngameAlertsBar::OnInit(this): the bar's state cleared, its buttons found (the switch from buttons disabled, the
// four move buttons marked as repeating), the cursor hint hidden and a JournalCursor made over it, the eight slots'
// positions read from the placeholders A2 to A9, the lists emptied and the two subject lines nested (scene 128).
// Returns 1.
uint32_t IngameAlertsBar__OnInit(IngameAlertsBar_s* self) {
  const uiXuiHandle handle = self->base.scene.handle;
  self->targetY = 0.0f;
  self->count = 0;
  self->holdTime = 0.0f;
  self->layoutDirty = 0;
  self->selected = nullptr;
  self->onBar = 0;
  self->viewing = 0;
  self->moving = 0;
  self->holdNext = 0;
  self->holdPrevious = 0;
  uiXuiElementGetChildById(handle, u"button_switchFromAlertsBar", &self->backButton);
  uiXuiControlSetEnable(self->backButton, 0);
  uiXuiElementGetChildById(handle, u"button_switchFromAlertsBarStick", &self->closeButton);
  uiXuiControlSetEnable(self->closeButton, 0);
  uiXuiElementGetChildById(handle, u"button_switchToAlertsBar", &self->switchButton);
  uiXuiElementGetChildById(handle, u"button_moveleft_lstick", &self->nextButton);
  uiXuiElementGetChildById(handle, u"button_moveright_lstick", &self->previousButton);
  uiXuiElementGetChildById(handle, u"button_moveleft_dpad", &self->nextButtonDpad);
  uiXuiElementGetChildById(handle, u"button_moveright_dpad", &self->previousButtonDpad);
  // The four move buttons' held keys repeat (their objects' holdable, +528). Retail quirk: the original takes each
  // object without checking it; natively a handle with no object is passed over.
  for (const uiXuiHandle button : {self->nextButton, self->previousButton, self->nextButtonDpad, self->previousButtonDpad}) {
    XuiClass_Button_c___MeEnsureXuiClass_Button_c();
    void* object = nullptr;
    uiXuiObjectFromHandle(button, &object);
    if (object != nullptr) {
      uiXuiButtonSetRepeats(static_cast<uiXuiButton_s*>(object), 1);
    }
  }
  uiXuiElementGetChildById(handle, u"button_Cursor", &self->cursorHint);
  uiXuiElementSetShow(self->cursorHint, 0);
  JournalCursor_s* memory = New<JournalCursor_s>();
  JournalCursor_s* cursor = memory != nullptr ? JournalCursor__JournalCursor(memory, self->cursorHint, nullptr) : nullptr;
  self->cursor = cursor;
  // Retail quirk: without the cursor, guest addresses 16 and 64 are written; New stops the program instead.
  cursor->lit = 1;
  cursor->wantedOpacity = 1.0f;
  self->cursorHintPending = 1;
  for (uint32_t index = 0; static_cast<int32_t>(index) < static_cast<int32_t>(kAlertsBarSlots); ++index) {
    char16_t name[20];
    uiXuiHandle placeholder = 0;
    gl::glStringUnicodePrintf(name, 20, u"placeholder_A%d", index + 2);
    uiXuiElementGetChildById(handle, name, &placeholder);
    if (placeholder != 0 && uiXuiDynamicCast(placeholder, uiXuiElementClass()) != 0) {
      uiXuiElementGetPosition(placeholder, &self->slots[index]);
    }
  }
  self->shown.prevPtr = nullptr;
  self->shown.nextPtr = nullptr;
  self->waiting.prevPtr = nullptr;
  self->waiting.nextPtr = nullptr;
  for (const auto& [holder, field] : {std::pair{u"scene_subjectline", &self->subjectLine}, std::pair{u"scene_awardSubjectline", &self->subjectLineOnBar}}) {
    uint32_t nested = 0;
    XuiClass_Scene___MeNestScene(&self->base.scene, holder, kSceneSubjectLine, 1, &nested, uiSystemInstGetUserIndex(), self->base.scene.owner, nullptr);
    const uiXuiHandle object = uiXuiHandleManagerGetObj(self->base.scene.system->handleManager, nested);
    *field = reinterpret_cast<IngameAlertSubjectLine_s*>(entity::scenecontrol::CreditsBorder__MeEnsureCreditsBorder(object));
  }
  return 1;
}
DETIP_NATIVE(sub_825D4C18, IngameAlertsBar__OnInit);

// IngameAlertsBar::_MeLayoutAlerts (name proposed)(this): the layout pass once the bar is dirty. On the bar the
// selected alert is moved back along the list until it sits at its index. Then each alert on show takes the slot of its
// place in the list when that slot is left of where its element is (a target x, its place, an alert resting at sub
// state 4 starts sliding with 2), unless it is focused and settled. Retail quirk: the element's x stays from the alert
// before when its element is not found, starting from a word of the frame the original never sets (natively 0); an
// alert whose handle is not valid is read at guest address 0 (natively passed by).
void IngameAlertsBar___MeLayoutAlerts(IngameAlertsBar_s* self) {
  const uint32_t count = self->count;
  self->layoutDirty = 0;
  if (count == 0) {
    return;
  }
  if (self->onBar != 0) {
    IngameAlertsBarNode_s* selected = self->selected;
    ds::dsLinkedListNode_s* before = selected->link.prevPtr;
    const uint32_t index = selected->index;
    uint32_t depth = 0;
    for (ds::dsLinkedListNode_s* node = before; node != nullptr; node = node->prevPtr) {
      ++depth;
    }
    if (depth - 1 > index) {
      for (uint32_t moves = depth - 1 - index; moves != 0; --moves) {
        ds::meSortAvatars(&selected->link, before);
        selected = self->selected;
        before = selected->link.prevPtr;
      }
    }
  }
  float elementX = 0.0f;
  uint32_t place = 0;
  for (IngameAlertsBarNode_s* node = NodeOf(self->shown.nextPtr); node != nullptr; node = NodeOf(node->link.nextPtr), ++place) {
    IngameAlert_s* alert = AlertOfNode(self, node);
    if (alert == nullptr) {
      continue;
    }
    bool update = alert->busy == 0;
    if (!update) {
      const int32_t subState = alert->subState;
      update = subState > 0 && subState <= 3;
    }
    if (!update) {
      update = (std::bit_cast<uint32_t>(alert->targetX) & 0x7F800000u) == 0x7F800000u;
    }
    if (!update) {
      continue;
    }
    const uiXuiHandle handle = alert->base.scene.handle;
    const float slotX = self->slots[place].x;
    if (handle != 0 && uiXuiDynamicCast(handle, uiXuiElementClass()) != 0) {
      ml::mlVec position;
      uiXuiElementGetPosition(handle, &position);
      elementX = position.x;
    }
    if (!(slotX < elementX)) {
      continue;
    }
    const int32_t subState = alert->subState;
    alert->targetX = slotX;
    alert->place = place;
    if (subState == 4) {
      IngameAlert___MeSetSubState(alert, 2);
    }
    node->index = place;
  }
}
DETIP_NATIVE(sub_825D57C8, IngameAlertsBar___MeLayoutAlerts);

// IngameAlertsBar::_MeSwitchFromAlertsBar(this): off the bar: the cursor hint hidden, the drawn garden's cursor (and
// for a sub garden the main garden's) let go unless the bar is blocked, the alerts dimmed and the selected one's focus
// toggled off, the subject line emptied back to its delay, the buttons switched, the layout marked dirty, the can do
// holds released and the player's activity 3 cleared. (The original returns what SetPlayerActivity leaves in r3.)
void IngameAlertsBar___MeSwitchFromAlertsBar(IngameAlertsBar_s* self) {
  uiXuiElementSetShow(self->cursorHint, 0);
  app::appScene_s* scene = app::appSceneGetReallyActiveScene();
  if (scene != nullptr) {
    cursor::cursorInst_s* cursor = GardenCursor(scene, 0);
    if (cursor != nullptr && !AlertsBarBlocked()) {
      ReleaseCursor(cursor);
      if (support::supportSceneIsThisASubGardenScene(scene) != 0) {
        ReleaseCursor(GardenCursor(app::appSceneGetSceneInState(1), 0));
      }
    }
  }
  IngameAlertsBar___MeSetAlertsOpacity(self, 0);
  if (self->count != 0) {
    IngameAlert_s* alert = IngameAlertsBar___MeGetAlert(self, self->selected->id);
    if (alert != nullptr) {
      SetAlertFocus(alert, 0);
    }
  }
  IngameAlertSubjectLine_s* line = self->subjectLine;
  if (uiXuiHandleIsValid(line->base.scene.handle) != 0) {
    line->manual = 0;
    IngameAlertSubjectLine__ClearQueue(line);
    line->timer = uiGetSubjectLineDelays()[1];
  }
  uiXuiControlSetEnable(self->switchButton, 1);
  uiXuiControlSetEnable(self->backButton, 0);
  uiXuiControlSetEnable(self->closeButton, 0);
  self->layoutDirty = 1;
  self->onBar = 0;
  self->selected = nullptr;
  uiGameCanDoReleaseForScene0(scene);
  if (support::supportSceneIsThisASubGardenScene(scene) != 0) {
    uiGameCanDoReleaseForScene0(app::appSceneGetSceneInState(1));
  }
  support::supportPinataMsg_Send_SetPlayerActivity(kActivityAlertsBar, 0);
}
DETIP_NATIVE(sub_825D6228, IngameAlertsBar___MeSwitchFromAlertsBar);

}  // namespace detip::native::ui
