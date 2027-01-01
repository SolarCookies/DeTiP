// ui_xui_ingame_journal_playerlog, native: the journal's player log pages (JournalPlayerLog, scene 54): the player's
// saved alerts, newest first, over two lists of seven, with back and forward buttons between the pages and a cursor
// over the selected alert, which opens what it is about. The player photos page's CreateInstance and getter link here
// too.

#include <cmath>
#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/award/award.h"
#include "game/award/award_types.h"
#include "game/garden/garden.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/loc/loc.h"
#include "game/obj/obj.h"
#include "game/player/player.h"
#include "game/player/player_access.h"
#include "game/player/player_types.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/tags/tags.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_playerlog.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_alerts_support.h"

namespace detip::native::ui {

namespace {

constexpr int32_t kScenePlayerLog = 54;
constexpr int32_t kScenePlayerPhotos = 68;
constexpr uint32_t kAlertsPerList = 7;
constexpr uint32_t kAlertsPerPage = 14;
constexpr uint32_t kAlertKinds = 5;

// The actions a live alert gives: open it (80), its cutscene (89) and its message (90).
constexpr uint32_t kActionCutscene = 89;
constexpr uint32_t kActionMessage = 90;

// The kinds of a saved alert's link the player log opens: a tag's page (1), the saved view (2), a message to the
// journal (8) and a first sighting (10).
constexpr int32_t kLinkMessage = 8;
constexpr uint32_t kMsgJournalTag = 694;
constexpr uint32_t kMsgFirstSighting = 693;

constexpr const char16_t* kIdList1 = u"list_Alerts1";     // 0x82154C54
constexpr const char16_t* kIdList2 = u"list_Alerts2";     // 0x82154C70
constexpr const char16_t* kIdCursor = u"button_Cursor";   // 0x8214BEA4
constexpr const char16_t* kIdBack = u"backButton";        // 0x82153520
constexpr const char16_t* kIdForward = u"forwardButton";  // 0x82153538

constexpr const char16_t* kFormatOne = u"1";                  // 0x821523B4
constexpr const char16_t* kFormatUnsigned = u"%u";            // 0x82134290
constexpr const char16_t* kFormatText = u"%s";                // 0x8212D438
constexpr const char16_t* kFormatDayTime = u"%s\n%02u:%02u";  // 0x82154C8C
constexpr const char* kTagText = "text";                      // 0x8210B468
constexpr const char* kNameDay = "day";                       // 0x82119BD0
constexpr const char* kNameFightVersus = "fightVersus";       // 0x82154CD0
constexpr uint32_t kDayChars = 16;
constexpr uint32_t kLocTextIdSize = 256;
constexpr uint32_t kTagNameSize = 256;
constexpr uint32_t kNameSize = 128;

// The award alert's target: the parts of an award's name and the classes of their tags.
constexpr const char* kFormatShortName = "%s_%s";  // 0x8212AEC0

// The islands whose pinatas' first sighting cutscenes need their scene (33 for "zz1", 34 for "zz2").
constexpr int32_t kSceneIslandOne = 33;
constexpr int32_t kSceneIslandTwo = 34;

// A message to the journal with a tag (694: and a word; 693).
struct JournalTagMsg_s {
  obj::objMsg_s head;
  int32_t tag;
  uint32_t word;
};

// The class lookups the getters and the selection callback make once.
bool gListLookedUp = false;
bool gPlayerLogLookedUp = false;
bool gPhotosLookedUp = false;

JournalPlayerLogList_s* ListOf(const JournalPlayerLog_s* self, uint32_t index) {
  return JournalPlayerLogList__GetObjectFromHandle(self->lists[index]);
}

// How many alerts the player has, and the saved alert of an entry (playerAlertEntry_s blocks).
uint32_t AlertCount(const player::playerAlerts_s* alerts) {
  return alerts->items->listSize;
}

const uiGameAlertSaved_s* AlertAt(const player::playerAlerts_s* alerts, uint32_t index) {
  const ds::dsList_s* items = alerts->items;
  return reinterpret_cast<const player::playerAlertEntry_s*>(items->base.get() + items->blockSize * index)->savedAlert;
}

// A list with items enabled or disabled.
void EnableListWithItems(JournalPlayerLog_s* self, uint32_t index, uint32_t enable) {
  if (CXuiList__GetItemCount(self->lists[index]) > 0) {
    uiXuiControlSetEnable(ListOf(self, index)->hyper.list.handle, enable);
  }
}

// The image of an asset (its aid looked up by name into `aid`) set on a column of a list item.
void SetColumnAssetImage(uiXuiListItem_s* item, uint32_t column, const char* name, uint8_t* aid) {
  game::gameAssetRefGetAid(name, aid);
  uiXuiClassListItemSetImage(item, column, aid);
}

// A column of a list item showing a pinata's image (looked up into `image`) and linking to its journal page.
void SetColumnTagLink(uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, uint32_t column, int32_t tag, uint8_t* image) {
  uiGameGetImageFromTag(tag, image);
  uiXuiClassListItemSetImage(item, column, image);
  uiXuiHyperListUnitSetLinkData(unit, column, kHyperLinkTag, tag, 0, 1);
}

// The visual of an alert's unit by its kind (a fight's by its outcome), null for none.
const char16_t* AlertVisual(const uiJournalSavedAlert_s* alert) {
  switch (alert->kind) {
    case 1:
    case 2:
    case 4:
      return u"NEW_journal_playeraward_link";  // 0x82154DFC
    case 3:
      switch (alert->pinata.fightOutcome) {
        case 0:
          return u"NEW_journal_playeraward_fight0";  // 0x82154D3C
        case 1:
          return u"NEW_journal_playeraward_fight1";  // 0x82154D7C
        case 2:
          return u"NEW_journal_playeraward_fight2";  // 0x82154DBC
        default:
          return nullptr;
      }
    case 5:
      return u"NEW_journal_playeraward_entry";  // 0x82154E38
    default:
      return nullptr;
  }
}

// The open loc text asset of the scene a list sits on.
const void* ListSceneLocText(const JournalPlayerLogList_s* self) {
  uiXuiHandle parent = 0;
  uiXuiElementGetParent(self->hyper.list.handle, &parent);
  auto* scene = static_cast<uiXuiScenePinata_s*>(entity::scenecontrol::XuiClass_Scene_Pinata__GetObjectFromHandle(parent));
  char id[kLocTextIdSize];
  XuiClass_Scene_Pinata__GetStaticTextLoctextId(scene, id);
  return XuiClass_Scene_Pinata__GetStaticTextLoctext(scene->scene.desc.package, reinterpret_cast<const uint8_t*>(id));
}

// The player log's slot of the selection change called on its current list when the scene is initialised.
void NotifyCurrentList(JournalPlayerLog_s* self) {
  if (self->base.scene.resultOk != 0) {
    JournalPlayerLog__OnNotifySelChanged(self, self->lists[self->currentList]);
  }
}

}  // namespace

// JournalPlayerLog's vtable (vtbl_JournalPlayerLog 0x82154E78): its open slot is JournalUnlockedImages::OnOpenShow.
const uiXuiSceneFuncs_s* JournalPlayerLogGetFuncs() {
  static const uiXuiSceneFuncs_s* const table = [] {
    uiXuiSceneFuncs_s* funcs = NewSceneFuncs<uiXuiSceneFuncs_s>();
    funcs->impl.dispatchMessageMap = JournalPlayerLog__DispatchMessageMap;
    funcs->onInit = +[](uiXuiScene_s* scene, void* init) { return JournalPlayerLog__OnInit(JournalSceneOf<JournalPlayerLog_s>(scene), static_cast<const JournalPageInit_s*>(init)); };
    funcs->onDestroy = +[](uiXuiScene_s* scene) { JournalPlayerLog__OnDestroy(JournalSceneOf<JournalPlayerLog_s>(scene)); };
    funcs->onTick = +[](uiXuiScene_s* scene, float seconds) { JournalPlayerLog__OnTick(JournalSceneOf<JournalPlayerLog_s>(scene), seconds); };
    funcs->onOpenStart = +[](uiXuiScene_s* scene) { JournalUnlockedImages__OnOpenShow(JournalSceneOf<JournalUnlockedImages_s>(scene)); };
    funcs->onNotifyKeyUp = +[](uiXuiScene_s* scene, uiXuiHandle object, uint32_t key, [[maybe_unused]] uint32_t user) { return JournalPlayerLog__OnPressing(JournalSceneOf<JournalPlayerLog_s>(scene), object, key); };
    funcs->onSetFocus = +[](uiXuiScene_s* scene, [[maybe_unused]] uint32_t value) { return JournalPlayerLog__OnSetFocus(JournalSceneOf<JournalPlayerLog_s>(scene)); };
    funcs->onControlNavigate = +[](uiXuiScene_s* scene, uiXuiHandle target, [[maybe_unused]] uiXuiHandle control) { return JournalPlayerLog__OnControlNavigate(JournalSceneOf<JournalPlayerLog_s>(scene), target); };
    funcs->gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { JournalPlayerLog__GameMessageHandler(JournalSceneOf<JournalPlayerLog_s>(scene), msg); };
    return funcs;
  }();
  return table;
}

// JournalPlayerLogList's vtable (vtbl_JournalPlayerLogList 0x82154F18): the hyper list's with the journal lists'
// message map, its own deleting destructor, the shared item count and its own unit filler.
const uiXuiHyperListFuncs_s* JournalPlayerLogListGetFuncs() {
  static const uiXuiHyperListFuncs_s* const table = [] {
    uiXuiHyperListFuncs_s* funcs = New<uiXuiHyperListFuncs_s>();
    *funcs = *XuiClassPinataHyperList_cGetFuncs();
    funcs->list.impl.dispatchMessageMap = Ingame_Journal_LeaderboardMenu_List__DispatchMessageMap;
    funcs->list.deletingDestructor = +[](void* self, uint32_t flags) -> void* { return JournalPlayerLogList__vector_deleting_dtor(static_cast<JournalPlayerLogList_s*>(self), flags); };
    funcs->list.getItemCount = AwardList__GetItemCount;
    funcs->initHyperListUnit = +[](void* self, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t index) { return JournalPlayerLogList___MeInitHyperListUnit(static_cast<JournalPlayerLogList_s*>(self), unit, item, index); };
    return funcs;
  }();
  return table;
}

// JournalPlayerPhotos's vtable (0x82155070): its init, destroy, tick and press are the frontend search list file's, its
// open slot JournalUnlockedImages::OnOpenShow, its message map and navigate slot the residents page's.
const JournalPageFuncs_s* JournalPlayerPhotosGetFuncs() {
  static const JournalPageFuncs_s* const table = [] {
    JournalPageFuncs_s* funcs = NewSceneFuncs<JournalPageFuncs_s>();
    funcs->scene.impl.dispatchMessageMap = JournalResidents__DispatchMessageMap;
    funcs->scene.onInit = +[](uiXuiScene_s* scene, void* init) { return JournalPlayerPhotos__OnInit(JournalSceneOf<JournalPlayerPhotos_s>(scene), init); };
    funcs->scene.onDestroy = +[](uiXuiScene_s* scene) { JournalPlayerPhotos__OnDestroy(JournalSceneOf<JournalPlayerPhotos_s>(scene)); };
    funcs->scene.onTick = +[](uiXuiScene_s* scene, float seconds) { JournalPlayerPhotos__OnTick(JournalSceneOf<JournalPlayerPhotos_s>(scene), seconds); };
    funcs->scene.onOpenStart = +[](uiXuiScene_s* scene) { JournalUnlockedImages__OnOpenShow(JournalSceneOf<JournalUnlockedImages_s>(scene)); };
    funcs->scene.onNotifyKeyUp = +[](uiXuiScene_s* scene, uiXuiHandle object, uint32_t key, [[maybe_unused]] uint32_t user) { return JournalPlayerPhotos__OnPressing(JournalSceneOf<JournalPlayerPhotos_s>(scene), object, key); };
    funcs->scene.onControlNavigate = JournalResidents__OnControlNavigate;
    funcs->scene.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { JournalPlayerPhotos__GameMessageHandler(JournalSceneOf<JournalPlayerPhotos_s>(scene), msg); };
    funcs->onNotifySelChanged = JournalPlayerPhotos__OnNotifySelChanged;
    return funcs;
  }();
  return table;
}

// JournalPlayerLog::CreateInstance(hObj, out): a new player log page (scene 54), its handles, page, cursor and alerts
// cleared. S_OK, or E_OUTOFMEMORY.
int32_t JournalPlayerLog__CreateInstance(uiXuiHandle object, void** out) {
  JournalPlayerLog_s* page = NewSceneInstance<JournalPlayerLog_s>(out);
  if (page == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClass_Scene_Pinata__XuiClass_Scene_Pinata(&page->base, kScenePlayerLog);
  page->base.scene.vtable = JournalPlayerLogGetFuncs();
  page->lists[0] = 0;
  page->lists[1] = 0;
  page->cursorButton = 0;
  page->backButton = 0;
  page->forwardButton = 0;
  page->page = nullptr;
  page->cursor = nullptr;
  page->alerts = nullptr;
  page->busy = 0;
  return BindSceneInstance(&page->base, object, out);
}
DETIP_NATIVE(sub_82610D20, JournalPlayerLog__CreateInstance);

// JournalPlayerLog::DispatchMessageMap(this, msg): a notify (14) of a selection change goes to OnNotifySelChanged once
// the scene is initialised (0 before); every other message to XuiClass_Scene's.
int32_t JournalPlayerLog__DispatchMessageMap(void* self, uiXuiMessage_s* msg) {
  if (msg->id == kXmNotify) {
    const auto* notify = static_cast<const uiXuiNotify_s*>(msg->data.get());
    if (notify->action == kXuiNotifySelChanged) {
      auto* page = static_cast<JournalPlayerLog_s*>(self);
      if (page->base.scene.resultOk == 0) {
        return 0;
      }
      return static_cast<int32_t>(JournalPlayerLog__OnNotifySelChanged(page, notify->source));
    }
  }
  return XuiClass_Scene__DispatchMessageMap(self, msg);
}
DETIP_NATIVE(sub_82610DB8, JournalPlayerLog__DispatchMessageMap);

// JournalPlayerLogList::GetObjectFromHandle(handle): the player log list of a handle.
JournalPlayerLogList_s* JournalPlayerLogList__GetObjectFromHandle(uiXuiHandle handle) {
  return JournalObjectOfClass<JournalPlayerLogList_s>(handle, gListLookedUp, u"JournalPlayerLogList", u"XuiList");
}
DETIP_NATIVE(sub_82610E30, JournalPlayerLogList__GetObjectFromHandle);

// JournalPlayerLogList::CreateInstance(hObj, out): a new player log list with no alerts. S_OK, or E_OUTOFMEMORY.
int32_t JournalPlayerLogList__CreateInstance(uiXuiHandle object, void** out) {
  JournalPlayerLogList_s* list = NewSceneInstance<JournalPlayerLogList_s>(out);
  if (list == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClassList_c__XuiClassList_c(&list->hyper.list);
  list->hyper.selectionChanged = nullptr;
  list->hyper.entryName[0] = 0;
  list->hyper.tickWhileTransitioning = 0;
  list->hyper.list.vtable = &JournalPlayerLogListGetFuncs()->list;
  list->count = 0;
  list->alerts = nullptr;
  list->first = 0xFFFFFFFFu;
  list->hyper.list.handle = object;
  *out = list;
  return kXuiOk;
}
DETIP_NATIVE(sub_82610EA8, JournalPlayerLogList__CreateInstance);

// JournalPlayerLog::OnInit(this, init): the page's lists, cursor control and buttons found, the cursor made (lit while
// the page has the focus), the journal player's alerts shown seven to a list (a list past the last alert hidden), the
// selection reported, every button off until the focus comes and the page view counted. The original stores through
// the cursor without testing it. Returns 1.
uint32_t JournalPlayerLog__OnInit(JournalPlayerLog_s* self, const JournalPageInit_s* init) {
  self->page = init->page;
  const uiXuiHandle handle = self->base.scene.handle;
  uiXuiElementGetChildById(handle, kIdList1, &self->lists[0]);
  uiXuiElementGetChildById(handle, kIdList2, &self->lists[1]);
  uiXuiElementGetChildById(handle, kIdCursor, &self->cursorButton);
  uiXuiElementGetChildById(handle, kIdBack, &self->backButton);
  uiXuiElementGetChildById(handle, kIdForward, &self->forwardButton);
  self->focused = self->page->focused;
  self->currentList = self->page->second != 0 ? 1u : 0u;
  JournalCursor_s* cursor = JournalNewCursor(self->cursorButton, JournalPageCursorData(self->page));
  self->cursor = cursor;
  JournalLightCursor(cursor, self->focused);
  player::playerAlerts_s* alerts = player::playerInstGetAlerts(uiGetUiPlayer());
  self->alerts = alerts;
  const uint32_t total = AlertCount(alerts);
  for (uint32_t index = 0, offset = 0; static_cast<int32_t>(offset) < static_cast<int32_t>(kAlertsPerPage); offset += kAlertsPerList, ++index) {
    JournalPlayerLogList_s* list = ListOf(self, index);
    const JournalPage_s* page = self->page;
    const uint32_t first = static_cast<uint32_t>(page->top) + offset;
    if (first < total) {
      JournalPlayerLogList__SetAlerts(list, self->alerts, first, page->selection, page->secondSelection, self->currentList == index ? 1u : 0u);
      list->hyper.selectionChanged = JournalPlayerLog_meSelectionChangeCallback;
      list->hyper.list.locked = self->focused == 0 ? 1u : 0u;
    } else {
      uiXuiElementSetShow(list->hyper.list.handle, 0);
    }
  }
  NotifyCurrentList(self);
  uiXuiControlSetEnable(self->backButton, 0);
  uiXuiControlSetEnable(self->forwardButton, 0);
  JournalShowPageButtons(self->page, 0, 0);
  JournalCountPageView();
  return 1;
}
DETIP_NATIVE(sub_82610F38, JournalPlayerLog__OnInit);

// JournalPlayerLog::OnDestroy(this): the cursor deleted and the menus' default abilities back.
void JournalPlayerLog__OnDestroy(JournalPlayerLog_s* self) {
  libcmt::operator_delete(self->cursor.get());
  self->cursor = nullptr;
  uiGameSetDefaultInMenuCanDos();
}
DETIP_NATIVE(sub_826111D8, JournalPlayerLog__OnDestroy);

// JournalPlayerLog::OnTick(this, seconds): when the page's focus changes the buttons, the lists' locks and the cursor
// follow (the cursor lit, and the accept, cutscene and message abilities on, only over a live alert of the current
// list); then the cursor ticks.
void JournalPlayerLog__OnTick(JournalPlayerLog_s* self, float seconds) {
  int32_t lit = self->page->focused;
  if (self->focused != lit) {
    self->focused = lit;
    JournalPlayerLog___MeUpdateBackForwardButtons(self, static_cast<uint32_t>(lit));
    for (uint32_t index = 0; index < kJournalPlayerLogLists; ++index) {
      JournalPlayerLogList_s* list = ListOf(self, index);
      list->hyper.list.locked = self->focused == 0 ? 1u : 0u;
      if (index == self->currentList && lit != 0) {
        const uiXuiHyperListUnit_s* unit = JournalSelectedUnit(&list->hyper);
        if (unit != nullptr) {
          lit = JournalUnitIsLive(unit) ? 1 : 0;
        }
      }
    }
    JournalLightCursor(self->cursor, lit);
    for (const uint32_t ability : {kJournalActionAccept, kActionCutscene, kActionMessage}) {
      XuiClass_Scene_Pinata__ModifyAbility(&self->base, ability, static_cast<uint32_t>(lit));
    }
  }
  JournalCursor__Tick(self->cursor, seconds);
}
DETIP_NATIVE(sub_82611218, JournalPlayerLog__OnTick);

// JournalPlayerLog::OnPressing(this, control, key): with the focus and the page on top of the focus stack, the shoulder
// keys are left to the journal; back on the first list (forward on the second) turns the journal's page, else back or
// forward moves the focus to the other list at the same row (clamped into it) and reports the selection. Returns 1 when
// the focus moved or the page is not the one pressed, 0 otherwise.
uint32_t JournalPlayerLog__OnPressing(JournalPlayerLog_s* self, uiXuiHandle control, uint32_t key) {
  const uint32_t top = JournalFocusStackTop(&self->base.scene);
  if (self->focused == 0 || self->base.scene.id != top) {
    return 1;
  }
  if (key >= kJournalKeyShoulderFirst && key <= kJournalKeyShoulderLast) {
    return 0;
  }
  if (control == self->backButton) {
    if (self->currentList == 0) {
      JournalNavigation__PressPrevButton(self->page->navigation);
      return 0;
    }
  } else if (control == self->forwardButton) {
    if (self->currentList == 1) {
      JournalNavigation__PressNextButton(self->page->navigation);
      return 0;
    }
  } else {
    return 0;
  }
  int32_t selection = XuiContainerGetCurSel(self->lists[self->currentList]);
  const uint32_t other = 1u - self->currentList;
  self->currentList = other;
  const int32_t last = CXuiList__GetItemCount(self->lists[other]) - 1;
  if (selection < 0) {
    selection = 0;
  } else if (selection > last) {
    selection = last;
  }
  uiXuiElementSetFocus(self->lists[self->currentList], self->base.scene.user);
  XuiContainerSetCurSel(self->lists[self->currentList], selection);
  JournalPlayerLog___MeUpdateBackForwardButtons(self, 1);
  NotifyCurrentList(self);
  return 1;
}
DETIP_NATIVE(sub_82611348, JournalPlayerLog__OnPressing);

// JournalPlayerLog::SetCursorStuff(this, a, unit, position, width, height, rotation): the cursor sent to the selected
// alert's link (lit while it is live and the page has the focus), the tab entry's action by the link's kind (90 for a
// message, 89 for a first sighting, 80 otherwise), the accept, cutscene and message abilities by the same test, and the
// selected link kept in the journal page.
void JournalPlayerLog__SetCursorStuff(JournalPlayerLog_s* self, [[maybe_unused]] uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation) {
  const uiXuiHyperListLink_s& link = unit->links[unit->selected];
  const int32_t kind = link.kind;
  const bool live = link.shown != 0 && link.kind != 0;
  const uint32_t lit = live && self->focused != 0 ? 1u : 0u;
  if (self->cursor != nullptr) {
    JournalCursor__SetWanted(self->cursor, 0, static_cast<uint32_t>(link.data), position, width, height, rotation, kJournalCursorScale, lit, 0, 1);
  }
  const int32_t action = kind == kLinkMessage ? static_cast<int32_t>(kActionMessage) : (kind == kHyperLinkFirstSighting ? static_cast<int32_t>(kActionCutscene) : static_cast<int32_t>(kJournalActionAccept));
  garden::meSetTabEntryValue(reinterpret_cast<garden::gardenTabScene_s*>(self), 0, action);
  for (const uint32_t ability : {kJournalActionAccept, kActionCutscene, kActionMessage}) {
    XuiClass_Scene_Pinata__ModifyAbility(&self->base, ability, lit);
  }
  self->page->secondSelection = unit->selected;
}
DETIP_NATIVE(sub_826114E8, JournalPlayerLog__SetCursorStuff);

// JournalPlayerLog_meSelectionChangeCallback(list, a, unit, position, width, height, rotation): the player log the list
// sits on moves its cursor.
void JournalPlayerLog_meSelectionChangeCallback(uiXuiHandle list, uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation) {
  JournalListPageSelectionChanged<JournalPlayerLog_s>(list, item, unit, position, width, height, rotation, gPlayerLogLookedUp, u"JournalPlayerLog", JournalPlayerLog__SetCursorStuff);
}
DETIP_NATIVE(sub_82611660, JournalPlayerLog_meSelectionChangeCallback);

// JournalPlayerLog::_MeUpdateBackForwardButtons(this, show): the two list buttons over the player's alerts.
void JournalPlayerLog___MeUpdateBackForwardButtons(JournalPlayerLog_s* self, uint32_t show) {
  const JournalTwoListButtons_s buttons = {self->backButton, self->forwardButton, self->page, self->focused, self->currentList};
  JournalTwoListUpdateBackForwardButtons(buttons, show, [self] { return AlertCount(self->alerts); });
}
DETIP_NATIVE(sub_82611710, JournalPlayerLog___MeUpdateBackForwardButtons);

// JournalPlayerLog::OnNotifySelChanged(this, source): a selection change of the current list kept in the journal page
// (the selected link cleared, which list is current) and, when the page before it is of the same kind, in that one too.
// Returns 0.
uint32_t JournalPlayerLog__OnNotifySelChanged(JournalPlayerLog_s* self, uiXuiHandle source) {
  const uiXuiHandle current = self->lists[self->currentList];
  if (source != current) {
    return 0;
  }
  const int32_t selection = XuiContainerGetCurSel(current);
  if (selection == -1) {
    return 0;
  }
  self->page->selection = selection;
  self->page->secondSelection = 0;
  self->page->second = self->currentList != 0 ? 1 : 0;
  JournalPage_s* page = self->page;
  JournalPage_s* parent = JournalPageGetPrevious(page);
  if (parent == nullptr) {
    return 0;
  }
  if (static_cast<int32_t>(parent->unknown_00) != static_cast<int32_t>(page->unknown_00)) {
    return 0;
  }
  JournalPageGetPrevious(self->page)->selection = selection;
  return 0;
}
DETIP_NATIVE(sub_82611880, JournalPlayerLog__OnNotifySelChanged);

// JournalPlayerLog::OnSetFocus(this): once an action is over the lists with alerts are enabled again. Returns 0.
uint32_t JournalPlayerLog__OnSetFocus(JournalPlayerLog_s* self) {
  if (self->busy != 0) {
    EnableListWithItems(self, 0, 1);
    EnableListWithItems(self, 1, 1);
    self->busy = 0;
  }
  return 0;
}
DETIP_NATIVE(sub_82611958, JournalPlayerLog__OnSetFocus);

// JournalPlayerLog::OnControlNavigate(this, target): no navigation while an action runs. Returns the target, 0 then.
uiXuiHandle JournalPlayerLog__OnControlNavigate(JournalPlayerLog_s* self, uiXuiHandle target) {
  return self->busy != 0 ? 0u : target;
}
DETIP_NATIVE(sub_826119E0, JournalPlayerLog__OnControlNavigate);

// JournalPlayerLog::_MeItemSelected(this): what the selected alert's link is about opened, by its kind: 1 its pinata's
// journal page, 2 the alert's saved view, 8 a 694 message to the journal, 10 its first sighting cutscene (a 693
// message) or, without one, the page's focus slot (vtable +88).
void JournalPlayerLog___MeItemSelected(JournalPlayerLog_s* self) {
  uiXuiHyperListUnit_s* unit = JournalSelectedUnit(&ListOf(self, self->currentList)->hyper);
  if (unit == nullptr) {
    return;
  }
  const uiXuiHyperListLink_s& link = unit->links[unit->selected];
  const ui::uiGameAlertSaved_s* alert = AlertAt(self->alerts, unit->data.word);
  const int32_t tag = link.data;
  switch (link.kind - 1) {
    case 0:
      support::supportPinataMsg_Send_JournalOpenForTag(tag, kJournalOpenTagPage);
      break;
    case 1:
      uiGameAlertSavedView(alert, self->base.scene.owner.get());
      break;
    case 7: {
      JournalTagMsg_s msg;
      obj::objMsgInit(&msg.head, kMsgJournalTag);
      msg.tag = tag;
      msg.word = 0;
      support::_meSendMessageToJournal(&msg.head);
      break;
    }
    case 9: {
      uint8_t cutscene[8];
      if (uiGameGetFirstSightingCutscene(tag, cutscene) != 0) {
        JournalTagMsg_s msg;
        obj::objMsgInit(&msg.head, kMsgFirstSighting);
        msg.tag = tag;
        support::_meSendMessageToJournal(&msg.head);
      } else {
        self->base.scene.vtable->onSetFocus(&self->base.scene, 0);
      }
      break;
    }
    default:
      break;
  }
}
DETIP_NATIVE(sub_826119F8, JournalPlayerLog___MeItemSelected);

// JournalPlayerLog::GameMessageHandler(this, msg): 687 reports the selection and turns the journal's page back, 688
// turns it on; an action started (294) of those the page answers disables the lists with alerts while it runs; an
// action (295): 80, 89 and 90 open the selected alert, 81 and 117 navigate back, 82 closes the journal. The ones
// handled are answered; the scene's handling follows.
void JournalPlayerLog__GameMessageHandler(JournalPlayerLog_s* self, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id == kJournalMsgPrevPage) {
    NotifyCurrentList(self);
    support::supportPinataMsg_Send_JournalNavigateBack(0, 0);
  } else if (id == kJournalMsgNextPage) {
    support::supportPinataMsg_Send_JournalOpenPlayerLog(static_cast<uint32_t>(self->page->top) + kAlertsPerPage);
  } else if (id == kJournalMsgActionStarted) {
    switch (JournalActionOf(msg) - kJournalActionAccept) {
      case 0:
      case 1:
      case 2:
      case 9:
      case 10:
      case 37:
        EnableListWithItems(self, 0, 0);
        EnableListWithItems(self, 1, 0);
        self->busy = 1;
        break;
      default:
        break;
    }
    JournalAnswerAction(msg, 1);
  } else if (id == kJournalMsgAction) {
    switch (JournalActionOf(msg) - kJournalActionAccept) {
      case 0:
      case 9:
      case 10:
        JournalPlayerLog___MeItemSelected(self);
        JournalAnswerAction(msg, 1);
        break;
      case 1:
        support::supportPinataMsg_Send_JournalNavigateBack(1, 1);
        JournalAnswerAction(msg, 1);
        break;
      case 37:
        support::supportPinataMsg_Send_JournalNavigateBack(1, 0);
        JournalAnswerAction(msg, 1);
        break;
      case 2:
        XuiClass_Scene_Pinata__ModifyAbility(&self->base, kJournalAbilityClose, 0);
        uiSystemPinataCloseJournal(self->base.scene.system->scene, 1, 0);
        JournalAnswerAction(msg, 1);
        break;
      default:
        break;
    }
  }
  XuiClass_Scene_Pinata__GameMessageHandler(&self->base, msg);
}
DETIP_NATIVE(sub_82611B78, JournalPlayerLog__GameMessageHandler);

// JournalPlayerLogList's deleting destructor (this, flags): no alerts, back to an XuiClassList_c with its items freed,
// and the list freed when bit 0 of the flags asks for it. Returns the list.
JournalPlayerLogList_s* JournalPlayerLogList__vector_deleting_dtor(JournalPlayerLogList_s* self, uint32_t flags) {
  self->count = 0;
  self->hyper.list.vtable = XuiClassList_cGetFuncs();
  self->alerts = nullptr;
  self->first = 0xFFFFFFFFu;
  gl::glMemFree(self->hyper.list.items.get());
  self->hyper.list.items = nullptr;
  if ((flags & 1u) != 0) {
    gl::glMemFree(self);
  }
  return self;
}
DETIP_NATIVE(sub_82611EE0, JournalPlayerLogList__vector_deleting_dtor);

// JournalPlayerLogList::SetAlerts(this, alerts, first, selection, link, current): the list shows up to seven alerts
// from `first`, its selection clamped into them; on the current list the selected item's unit starts on `link` when
// that link is shown.
void JournalPlayerLogList__SetAlerts(JournalPlayerLogList_s* self, player::playerAlerts_s* alerts, uint32_t first, int32_t selection, int32_t link, uint32_t current) {
  self->alerts = alerts;
  self->first = first;
  int32_t count = static_cast<int32_t>(AlertCount(alerts) - first);
  self->count = count;
  if (count < 0) {
    count = 0;
  } else if (count > static_cast<int32_t>(kAlertsPerList)) {
    count = static_cast<int32_t>(kAlertsPerList);
  }
  self->count = count;
  if (count <= 0) {
    return;
  }
  const int32_t last = count - 1;
  int32_t index = selection;
  if (selection < 0) {
    index = 0;
  } else if (selection > last) {
    index = last;
  }
  self->hyper.list.inserting = 1;
  XuiListInsertItems(self->hyper.list.handle, 0, self->count);
  self->hyper.list.inserting = 0;
  XuiContainerSetCurSel(self->hyper.list.handle, index);
  if (current == 0 || link <= 0) {
    return;
  }
  const ds::dsList_s* items = self->hyper.list.items;
  const auto* item = reinterpret_cast<const uiXuiListItem_s*>(items->base.get() + items->blockSize * static_cast<uint32_t>(index));
  uiXuiHyperListUnit_s* unit = uiXuiListItemGetHyperUnit(item);
  if (unit->links[link].shown != 0) {
    unit->selected = link;
  }
}
DETIP_NATIVE(sub_82611F48, JournalPlayerLogList__SetAlerts);

// JournalPlayerLogList::_MeGetAwardAlertTargetTag(alert): the pinata tag an award alert is about: "Animal_", "BifTree_"
// or "BifPlant_" and the tail of the award's asset name (by what the name holds), 1 for anything else. An award that is
// not there (native only: its mod is not) is about none.
int32_t JournalPlayerLogList___MeGetAwardAlertTargetTag(const uiJournalSavedAlert_s* alert) {
  char name[kNameSize];
  if (asset::assetDbFindByHash(name, alert->pinata.awardAid) == 0) {
    return 1;
  }
  const char* tagClass = nullptr;
  if (std::strstr(name, "animal") != nullptr) {  // 0x82131290
    tagClass = "Animal";                         // 0x8213F844
  } else if (std::strstr(name, "biftree") != nullptr) {  // 0x8213CDCC
    tagClass = "BifTree";                                // 0x8213F828
  } else if (std::strstr(name, "plant") != nullptr) {    // 0x8212E370
    tagClass = "BifPlant";                               // 0x8213F830
  } else {
    return 1;
  }
  const char* tail = asset::assetIdGetTailString(name);
  char* shortName = uiNameBuffer();
  libcmt::sprintf_s(shortName, kUiTextBufferSize, kFormatShortName, tagClass, tail);
  return support::supportPinataTagGetFromShortName(shortName);
}
DETIP_NATIVE(sub_82612350, JournalPlayerLogList___MeGetAwardAlertTargetTag);

// uiXuiIngameJournalPlayerLogRegisterClasses(): the player log (a XuiScene) and its list (a XuiList) registered.
void uiXuiIngameJournalPlayerLogRegisterClasses() {
  RegisterSceneClass(u"JournalPlayerLog", JournalPlayerLog__CreateInstance);
  JournalRegisterListClass(u"JournalPlayerLogList", JournalPlayerLogList__CreateInstance);
}
DETIP_NATIVE(sub_82612860, uiXuiIngameJournalPlayerLogRegisterClasses);

// JournalPlayerPhotos::GetObjectFromHandle(handle): the player photos page of a handle.
JournalPlayerPhotos_s* JournalPlayerPhotos__GetObjectFromHandle(uiXuiHandle handle) {
  return JournalObjectOfClass<JournalPlayerPhotos_s>(handle, gPhotosLookedUp, u"JournalPlayerPhotos", u"XuiScene");
}
DETIP_NATIVE(sub_82612990, JournalPlayerPhotos__GetObjectFromHandle);

// JournalPlayerPhotos::CreateInstance(hObj, out): a new player photos page (scene 68), all clear (no photo copying and
// no pip shown), and the flag that a read's texture is no longer wanted cleared. S_OK, or E_OUTOFMEMORY.
int32_t JournalPlayerPhotos__CreateInstance(uiXuiHandle object, void** out) {
  JournalPlayerPhotos_s* page = NewSceneInstance<JournalPlayerPhotos_s>(out);
  if (page == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClass_Scene_Pinata__XuiClass_Scene_Pinata(&page->base, kScenePlayerPhotos);
  page->base.scene.vtable = &JournalPlayerPhotosGetFuncs()->scene;
  page->lists[0] = 0;
  page->lists[1] = 0;
  page->cursorButton = 0;
  page->backButton = 0;
  page->forwardButton = 0;
  page->page = nullptr;
  page->focused = 0;
  page->cursor = nullptr;
  page->currentList = 0;
  page->selection = 0;
  page->leaving = 0;
  page->state = 0;
  page->enumeration = nullptr;
  page->savePhoto = nullptr;
  page->saveResult = nullptr;
  page->pending = -1;
  page->noPhotosText = 0;
  page->shown = -1;
  page->failedPhoto = 0;
  page->saveTexture = nullptr;
  for (Ptr<render::renderBuffer_s>& texture : page->slotTextures) {
    texture = nullptr;
  }
  page->base.scene.handle = object;
  *uiJournalPhotosGetSaveDone() = 0;
  *out = page;
  return kXuiOk;
}
DETIP_NATIVE(sub_82612A08, JournalPlayerPhotos__CreateInstance);

// JournalPlayerLogList::_MeInitHyperListUnit(this, unit, item, row): the alert of a row (the newest first) shown in the
// item: its number, its day and time of day, the images and links of its kind and the unit's visual; the unit keeps the
// alert's index and starts on its first link when that one is live. Returns 1.
uint32_t JournalPlayerLogList___MeInitHyperListUnit(JournalPlayerLogList_s* self, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t row) {
  const uint32_t index = AlertCount(self->alerts) - self->first - row - 1;
  const uiJournalSavedAlert_s* alert = SavedAlertOf(AlertAt(self->alerts, index));
  char16_t* text = uiTextBuffer();
  text[0] = 0;
  const uint32_t number = alert->number;
  gl::glStringUnicodePrintf(text, kUiTextBufferSize, static_cast<int32_t>(number) == -1 ? kFormatOne : kFormatUnsigned, number);
  uiXuiHtmlText_s* numberHtml = uiXuiHtmlTextCreate();
  item->slots[0].text = numberHtml;
  uiTextExpandIconTokens(numberHtml, text, 0, 0, 8, 0);
  const void* locText = ListSceneLocText(self);
  // The day as the loc text's argument (the original inlines uiLocTextArgListInit).
  uiLocTextArgList_s* args = uiLocTextArgListInit();
  char16_t day[kDayChars];
  gl::glStringUnicodePrintf(day, kDayChars, kFormatUnsigned, alert->day);
  uiLocTextArgListAddTextArg(args, day, static_cast<uint32_t>(libcmt::lstrlenW(day)));
  const char16_t* dayText = uiLocTextPinataGetParsedTextFromOpenAsset(locText, kTagText, kNameDay, args);
  uiLocTextArgListRelease(args);
  if (std::isfinite(alert->time)) {
    // The format's two numbers take the day and the hours, so the minutes passed after them never show (as the
    // original).
    const uint32_t seconds = static_cast<uint32_t>(static_cast<int64_t>(alert->time));
    const uint32_t inHour = seconds % 3600;
    gl::glStringUnicodePrintf(text, kUiTextBufferSize, kFormatDayTime, dayText, alert->day, (seconds - inHour) / 3600, inHour / 60);
  } else {
    gl::glStringUnicodePrintf(text, kUiTextBufferSize, kFormatText, dayText, alert->day);
  }
  uiXuiHtmlText_s* timeHtml = uiXuiHtmlTextCreate();
  item->slots[1].text = timeHtml;
  uiTextExpandIconTokens(timeHtml, text, 0, 0, 8, 0);
  const uint32_t kind = alert->kind - 1u;
  if (kind < kAlertKinds) {
    JournalPlayerLogList___MeInitAlertItem(self, alert, unit, item, kind);
  }
  uiXuiHyperListUnitSetVisual(unit, AlertVisual(alert));
  unit->data.word = index;
  if (unit->links[0].shown != 0) {
    unit->selected = 0;
  }
  return 1;
}
DETIP_NATIVE(sub_82612040, JournalPlayerLogList___MeInitHyperListUnit);

// JournalPlayerLogList::_MeInitAlertItem(this, alert, unit, item, kind) (kind is the alert's kind less one): the
// images, texts and links of an alert's item. An award shows its rosette linking to the award's saved view and the
// pinata it is about; Langston's request his head and a tick or cross for whether it was met; a fight the versus text,
// the fight icon and both pinatas; a first sighting its icon linking to the cutscene (live unless the pinata is from an
// island whose scene, 33 for "zz1" and 34 for "zz2", is not there) and the pinata; a mail its received or sent icon and
// its text.
void JournalPlayerLogList___MeInitAlertItem(JournalPlayerLogList_s* self, const uiJournalSavedAlert_s* alert, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t kind) {
  uint8_t aid[8];
  uint8_t image[16];
  switch (kind) {
    case 0: {
      char name[kNameSize];
      award::awardId_s award;
      if (asset::assetDbFindByHash(name, alert->pinata.awardAid) == 0) {
        break;  // native only: the award of a mod that is not there leaves its line empty
      }
      award::awardIdSetFromReqAid(&award, name);
      uiXuiClassListItemSetImage(item, 0, reinterpret_cast<const uint8_t*>(award::awardCategoryGetRosetteTexture(award.catId.string)));
      uiXuiHyperListUnitSetLinkData(unit, 0, kHyperLinkSavedView, 1, 0, 1);
      const int32_t tag = JournalPlayerLogList___MeGetAwardAlertTargetTag(alert);
      if (tag != 1) {
        SetColumnTagLink(item, unit, 1, tag, image);
      }
      break;
    }
    case 1: {
      // The original looks the list's scene up and leaves it unused.
      uiXuiHandle parent = 0;
      uiXuiElementGetParent(self->hyper.list.handle, &parent);
      entity::scenecontrol::XuiClass_Scene_Pinata__GetObjectFromHandle(parent);
      SetColumnAssetImage(item, 0, "langstonHead", aid);  // 0x8214A1CC
      SetColumnAssetImage(item, 1, alert->pinata.request.met != 0 ? "playerLogTickIcon" : "playerLogCrossIcon", aid);  // 0x82154CA8, 0x82154CBC
      uiXuiHyperListUnitSetLinkData(unit, 1, kHyperLinkSavedView, 1, 0, 1);
      break;
    }
    case 2: {
      const void* locText = ListSceneLocText(self);
      char tagName[kTagNameSize];
      loc::meMangleTagName(kTagText, kNameFightVersus, tagName, static_cast<int32_t>(kTagNameSize));
      char16_t* text = uiTextBuffer();
      loc::meGetStringFromTagInOpenAsset(static_cast<const loc::locText_s*>(locText), tagName, text, kUiTextBufferSize, 0);
      uiXuiClassListItemSetText(item, 2, text);
      SetColumnAssetImage(item, 0, "playerLogFightIcon", aid);  // 0x82154CDC
      uiXuiHyperListUnitSetLinkData(unit, 0, kHyperLinkNone, 1, 0, 1);
      SetColumnTagLink(item, unit, 1, alert->pinata.tag, image);
      SetColumnTagLink(item, unit, 2, alert->pinata.secondTag, image);
      break;
    }
    case 3: {
      uint32_t live = 1;
      if (tags::RegionOf(alert->pinata.tag) == tags::Region::kPinarctic) {
        live = app::appSceneGetSceneInState(kSceneIslandOne) != nullptr ? 1u : 0u;
      } else if (tags::RegionOf(alert->pinata.tag) == tags::Region::kDessertDesert) {
        live = app::appSceneGetSceneInState(kSceneIslandTwo) != nullptr ? 1u : 0u;
      }
      SetColumnAssetImage(item, 0, "playerLogFirstSightingIcon", aid);  // 0x82154CF0
      uiXuiHyperListUnitSetLinkData(unit, 0, kHyperLinkFirstSighting, alert->pinata.tag, 0, live);
      SetColumnTagLink(item, unit, 1, alert->pinata.tag, image);
      break;
    }
    case 4:
      SetColumnAssetImage(item, 0, alert->mailReceived != 0 ? "playerLogMailRecvdIcon" : "playerLogMailSentIcon", aid);  // 0x82154D0C, 0x82154D24
      uiXuiHyperListUnitSetLinkData(unit, 0, kHyperLinkSavedView, 1, 0, 1);
      uiXuiClassListItemSetText(item, 2, alert->mailText);
      break;
    default:
      break;  // the original's jump table has these five kinds only; its caller checks the range
  }
}
DETIP_NATIVE(sub_82612430, JournalPlayerLogList___MeInitAlertItem);

}  // namespace detip::native::ui
