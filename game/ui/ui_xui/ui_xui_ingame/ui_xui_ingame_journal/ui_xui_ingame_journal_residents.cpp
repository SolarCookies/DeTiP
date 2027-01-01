// ui_xui_ingame_journal_residents, native: the journal's residents pages (JournalResidents, scene 63): the garden's
// residents sorted by name over two lists of seven, with back and forward buttons between the pages and a cursor over
// the selected one, which opens the resident (through a pip in a sub garden).

#include <algorithm>
#include <cstring>

#include "core/native.h"
#include "game/actor/actor_support.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_types.h"
#include "game/ds/ds_list2.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_pinata_foodsource_types.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_playerstatus.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_residents.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_alerts_support.h"
#include "lib/crt/crt.h"

namespace detip::native::ui {

namespace {

constexpr int32_t kSceneResidents = 63;
constexpr uint32_t kResidentsPerList = 7;
constexpr uint32_t kNameChars = 36;

constexpr const char16_t* kIdList1 = u"list_Entries1";    // 0x821536C4
constexpr const char16_t* kIdList2 = u"list_Entries2";    // 0x82153B00
constexpr const char16_t* kIdCursor = u"button_Cursor";   // 0x8214BEA4
constexpr const char16_t* kIdBack = u"backButton";        // 0x82153520
constexpr const char16_t* kIdForward = u"forwardButton";  // 0x82153538
constexpr const char16_t* kEntryVisual = u"NEW_journal_reqs_entry";  // 0x8214B564
constexpr uint32_t kEntryVisualChars = 32;

// The languages (8, 9 and 11) whose residents list rows are given the value 17 (0x821611AC).
constexpr float kEastAsianRowValue = 17.0f;

// The game messages the page takes besides the journal's: a tick (160) and an avatar removed (316), each with the
// avatar; the pip of a sub garden's resident (character 383, line 85).
constexpr uint32_t kMsgTick = 160;
constexpr uint32_t kMsgAvatarRemoved = 316;
constexpr uint32_t kMsgOpenAvatar = 695;
constexpr uint32_t kMsgNavigateBack = 689;
constexpr uint32_t kPipCharacter = 383;
constexpr uint32_t kPipLine = 85;

// The body flags that tell a resident is drawn (+1139 and +1140 of its body).
constexpr uint32_t kFlagDrawnA = 99;
constexpr uint32_t kFlagDrawnB = 100;

// The status flags a resident has (0x820DA0A4).
constexpr scene::scenePinataSearchFlags_s kResidentFlags = {0x800, 0, 0};

// A message with an avatar (160, 316, 695).
struct AvatarMsg_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> avatar;
};

// The residents of the garden (0x83E9A18C, a dsList2_s of avatars), built by the first open residents page, and how
// many residents pages are open (0x83E9A1A0).
ds::dsList2_s gResidents = {};
uint32_t gResidentsPagesOpen = 0;

// The class lookups the getter and the selection callback make once.
bool gListLookedUp = false;
bool gResidentsLookedUp = false;

JournalResidentsList_s* ListOf(const JournalResidents_s* self, uint32_t index) {
  return JournalResidentsList__GetObjectFromHandle(self->lists[index]);
}

// The resident at `index` of a list of residents.
avatar::avatarInst_s* ResidentAt(const ds::dsList2_s* residents, uint32_t index) {
  return *reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(residents->base.get() + index * residents->blockSize);
}

}  // namespace

// JournalResidents's vtable (vtbl_JournalResidents 0x821552C0): its selection change slot is
// JournalPlayerPhotos::OnNotifySelChanged (the residents page keeps its focused list and its selection where the photos
// page does).
const JournalPageFuncs_s* JournalResidentsGetFuncs() {
  static const JournalPageFuncs_s* const table = [] {
    JournalPageFuncs_s* funcs = NewSceneFuncs<JournalPageFuncs_s>();
    funcs->scene.impl.dispatchMessageMap = JournalResidents__DispatchMessageMap;
    funcs->scene.onInit = +[](uiXuiScene_s* scene, void* init) { return JournalResidents__OnInit(JournalSceneOf<JournalResidents_s>(scene), static_cast<const JournalPageInit_s*>(init)); };
    funcs->scene.onDestroy = +[](uiXuiScene_s* scene) { JournalResidents__OnDestroy(JournalSceneOf<JournalResidents_s>(scene)); };
    funcs->scene.onTick = +[](uiXuiScene_s* scene, float seconds) { JournalResidents__OnTick(JournalSceneOf<JournalResidents_s>(scene), seconds); };
    funcs->scene.onOpenStart = +[](uiXuiScene_s* scene) { JournalResidents__OnOpenShow(JournalSceneOf<JournalResidents_s>(scene)); };
    funcs->scene.onNotifyKeyUp = +[](uiXuiScene_s* scene, uiXuiHandle object, uint32_t key, [[maybe_unused]] uint32_t user) { return JournalResidents__OnPressing(JournalSceneOf<JournalResidents_s>(scene), object, key); };
    funcs->scene.onControlNavigate = JournalResidents__OnControlNavigate;
    funcs->scene.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { JournalResidents__GameMessageHandler(JournalSceneOf<JournalResidents_s>(scene), msg); };
    funcs->onNotifySelChanged = JournalPlayerPhotos__OnNotifySelChanged;
    return funcs;
  }();
  return table;
}

// JournalResidentsList's vtable (vtbl_JournalResidentsList 0x82155360): the hyper list's with the journal lists'
// message map, the shared deleting destructor and item count, and its own unit filler.
const uiXuiHyperListFuncs_s* JournalResidentsListGetFuncs() {
  static const uiXuiHyperListFuncs_s* const table = [] {
    uiXuiHyperListFuncs_s* funcs = New<uiXuiHyperListFuncs_s>();
    *funcs = *XuiClassPinataHyperList_cGetFuncs();
    funcs->list.impl.dispatchMessageMap = Ingame_Journal_LeaderboardMenu_List__DispatchMessageMap;
    funcs->list.deletingDestructor = JournalContents__ListScalarDeletingDestructor;
    funcs->list.getItemCount = AwardList__GetItemCount;
    funcs->initHyperListUnit = +[](void* self, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t index) { return JournalResidentsList___MeInitHyperListUnit(static_cast<JournalResidentsList_s*>(self), unit, item, index); };
    return funcs;
  }();
  return table;
}

// JournalResidents::OnControlNavigate(this, target, control): no navigation while a resident's pip runs (or, on the
// award and photos pages whose slot it is too, once an action left the page). Returns the target, 0 then.
uiXuiHandle JournalResidents__OnControlNavigate(uiXuiScene_s* self, uiXuiHandle target, [[maybe_unused]] uiXuiHandle control) {
  return JournalSceneOf<JournalResidents_s>(self)->picking != 0 ? 0u : target;
}
DETIP_NATIVE(sub_826051F0, JournalResidents__OnControlNavigate);

// JournalResidents::CreateInstance(hObj, out): a new residents page (scene 63), its handles, page and cursor cleared.
// S_OK, or E_OUTOFMEMORY.
int32_t JournalResidents__CreateInstance(uiXuiHandle object, void** out) {
  JournalResidents_s* page = NewSceneInstance<JournalResidents_s>(out);
  if (page == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClass_Scene_Pinata__XuiClass_Scene_Pinata(&page->base, kSceneResidents);
  page->base.scene.vtable = &JournalResidentsGetFuncs()->scene;
  page->lists[0] = 0;
  page->lists[1] = 0;
  page->cursorButton = 0;
  page->backButton = 0;
  page->forwardButton = 0;
  page->page = nullptr;
  page->cursor = nullptr;
  page->picking = 0;
  return BindSceneInstance(&page->base, object, out);
}
DETIP_NATIVE(sub_82615A68, JournalResidents__CreateInstance);

// The message map the journal's list pages share (folded): a notify (14) of a selection change goes to the page's
// selection change slot (vtable +156: the source and the handled flag; the change's block is handed on as the slot's
// word, which no page reads, so it goes as 0); every other message to XuiClass_Scene's.
int32_t JournalResidents__DispatchMessageMap(void* self, uiXuiMessage_s* msg) {
  if (msg->id == kXmNotify) {
    const auto* notify = static_cast<const uiXuiNotify_s*>(msg->data.get());
    if (notify->action == kXuiNotifySelChanged) {
      auto* scene = static_cast<uiXuiScene_s*>(self);
      const auto* funcs = reinterpret_cast<const JournalPageFuncs_s*>(scene->vtable.get());
      return static_cast<int32_t>(funcs->onNotifySelChanged(scene, notify->source, 0, &msg->handled));
    }
  }
  return XuiClass_Scene__DispatchMessageMap(self, msg);
}
DETIP_NATIVE(sub_82615B00, JournalResidents__DispatchMessageMap);

// JournalResidentsList::GetObjectFromHandle(handle): the residents list of a handle.
JournalResidentsList_s* JournalResidentsList__GetObjectFromHandle(uiXuiHandle handle) {
  return JournalObjectOfClass<JournalResidentsList_s>(handle, gListLookedUp, u"JournalResidentsList", u"XuiList");
}
DETIP_NATIVE(sub_82615B40, JournalResidentsList__GetObjectFromHandle);

// JournalResidentsList::CreateInstance(hObj, out): a new residents list with its entry visual named and nothing to
// show; for languages 8, 9 and 11 its value is 17. S_OK, or E_OUTOFMEMORY.
int32_t JournalResidentsList__CreateInstance(uiXuiHandle object, void** out) {
  JournalResidentsList_s* list = NewSceneInstance<JournalResidentsList_s>(out);
  if (list == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClassList_c__XuiClassList_c(&list->hyper.list);
  list->hyper.selectionChanged = nullptr;
  list->hyper.entryName[0] = 0;
  list->hyper.tickWhileTransitioning = 0;
  list->hyper.list.vtable = &JournalResidentsListGetFuncs()->list;
  libcmt::wcsncpy_s(list->hyper.entryName, kEntryVisualChars, kEntryVisual, kEntryVisualChars - 1);
  list->entries = nullptr;
  list->first = 0;
  list->count = 0;
  const int32_t language = loc::locGetLanguage();
  if ((language >= 8 && language <= 9) || language == 11) {
    list->hyper.list.selectionValue = kEastAsianRowValue;
  }
  list->hyper.list.handle = object;
  *out = list;
  return kXuiOk;
}
DETIP_NATIVE(sub_82615BB8, JournalResidentsList__CreateInstance);

// JournalResidents::OnInit(this, init): the page's lists, cursor control and buttons found, the focus and the current
// list taken from the journal page, the residents built by the first page (later pages count themselves in), the cursor
// made (lit while the page has the focus) and the page view counted. The original stores through the cursor without
// testing it. Returns 1.
uint32_t JournalResidents__OnInit(JournalResidents_s* self, const JournalPageInit_s* init) {
  self->page = init->page;
  const uiXuiHandle handle = self->base.scene.handle;
  uiXuiElementGetChildById(handle, kIdList1, &self->lists[0]);
  uiXuiElementGetChildById(handle, kIdList2, &self->lists[1]);
  uiXuiElementGetChildById(handle, kIdCursor, &self->cursorButton);
  uiXuiElementGetChildById(handle, kIdBack, &self->backButton);
  uiXuiElementGetChildById(handle, kIdForward, &self->forwardButton);
  const JournalPage_s* page = self->page;
  self->focused = page->focused;
  self->currentList = page->second != 0 ? 1u : 0u;
  const uint32_t pagesOpen = gResidentsPagesOpen;
  if (pagesOpen == 0) {
    JournalResidents___MeInitAndSortResidentsList();
  } else {
    gResidentsPagesOpen = pagesOpen + 1;
  }
  JournalCursor_s* cursor = JournalNewCursor(self->cursorButton, JournalPageCursorData(self->page));
  self->cursor = cursor;
  JournalLightCursor(cursor, self->focused);
  JournalCountPageView();
  return 1;
}
DETIP_NATIVE(sub_82615C88, JournalResidents__OnInit);

// JournalResidents::OnOpenShow(this): the scene shown, then the page's lists filled.
void JournalResidents__OnOpenShow(JournalResidents_s* self) {
  XuiClass_Scene__OnOpenShow(&self->base.scene);
  JournalResidents___MeInitPageLists(self);
}
DETIP_NATIVE(sub_82615E08, JournalResidents__OnOpenShow);

// JournalResidents::OnDestroy(this): the cursor deleted, the menus' default abilities back, and the residents let go
// with the last residents page.
void JournalResidents__OnDestroy(JournalResidents_s* self) {
  libcmt::operator_delete(self->cursor.get());
  self->cursor = nullptr;
  uiGameSetDefaultInMenuCanDos();
  --gResidentsPagesOpen;
  if (gResidentsPagesOpen == 0) {
    ds::dsList2Destruct(&gResidents);
  }
}
DETIP_NATIVE(sub_82615E40, JournalResidents__OnDestroy);

// JournalResidents::_MeInitPageLists(this): each list shows its seven residents of the page (the first list from the
// page's first resident, the second seven on) and its selection; the current list takes the focus and the buttons
// follow.
void JournalResidents___MeInitPageLists(JournalResidents_s* self) {
  for (uint32_t index = 0; index < kJournalResidentsLists; ++index) {
    const uint32_t first = static_cast<uint32_t>(self->page->top) + index * kResidentsPerList;
    JournalResidentsList_s* list = ListOf(self, index);
    list->entries = &gResidents;
    list->first = first;
    const uint32_t shown = list->hyper.list.items->listSize;
    if (static_cast<int32_t>(shown) > 0) {
      XuiListDeleteItems(list->hyper.list.handle, 0, static_cast<int32_t>(shown));
    }
    list->count = static_cast<int32_t>(static_cast<uint32_t>(list->entries->listSize) - list->first);
    if (list->count > static_cast<int32_t>(kResidentsPerList)) {
      list->count = static_cast<int32_t>(kResidentsPerList);
    }
    if (list->count > 0) {
      list->hyper.list.inserting = 1;
      XuiListInsertItems(list->hyper.list.handle, 0, list->count);
      list->hyper.list.inserting = 0;
    }
    list->hyper.selectionChanged = JournalResidents_meSelectionChangeCallback;
    XuiContainerSetCurSel(list->hyper.list.handle, index == 0 ? self->page->selection : self->page->secondSelection);
    list->hyper.list.locked = self->focused == 0 ? 1u : 0u;
  }
  uiXuiElementSetFocus(self->lists[self->currentList], self->base.scene.user);
  JournalResidents___MeUpdateBackForwardButtons(self, 1);
}
DETIP_NATIVE(sub_82615EA0, JournalResidents___MeInitPageLists);

// JournalResidents::OnTick(this, seconds): when the page's focus changes the buttons, the lists' locks and the cursor
// follow (the cursor lit, and the accept ability on, only over a live resident of the current list); then the cursor
// ticks.
void JournalResidents__OnTick(JournalResidents_s* self, float seconds) {
  int32_t lit = self->page->focused;
  if (self->focused != lit) {
    self->focused = lit;
    JournalResidents___MeUpdateBackForwardButtons(self, static_cast<uint32_t>(lit));
    for (uint32_t index = 0; index < kJournalResidentsLists; ++index) {
      JournalResidentsList_s* list = ListOf(self, index);
      list->hyper.list.locked = self->focused == 0 ? 1u : 0u;
      if (index == self->currentList && lit != 0) {
        const uiXuiHyperListUnit_s* unit = JournalSelectedUnit(&list->hyper);
        if (unit != nullptr) {
          lit = JournalUnitIsLive(unit) ? 1 : 0;
        }
      }
    }
    JournalLightCursor(self->cursor, lit);
    XuiClass_Scene_Pinata__ModifyAbility(&self->base, kJournalActionAccept, static_cast<uint32_t>(lit));
  }
  JournalCursor__Tick(self->cursor, seconds);
}
DETIP_NATIVE(sub_82615FD0, JournalResidents__OnTick);

// JournalResidents::OnPressing(this, control, key): with the focus and not picking, the shoulder keys are left to the
// journal; back on the first list (forward on the second) turns the journal's page, else back or forward moves the
// focus to the other list (with the wanted selection clamped into it) and the page is told its selection (vtable +156).
// Returns 1 when the focus moved or the page is busy, 0 otherwise.
uint32_t JournalResidents__OnPressing(JournalResidents_s* self, uiXuiHandle control, uint32_t key) {
  if (self->focused == 0 || self->picking != 0) {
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
  const uint32_t other = 1u - self->currentList;
  self->currentList = other;
  uiXuiElementSetFocus(self->lists[other], self->base.scene.user);
  JournalResidents___MeUpdateBackForwardButtons(self, 1);
  if (self->wantedSelection >= 0) {
    const int32_t last = CXuiList__GetItemCount(self->lists[self->currentList]) - 1;
    int32_t selection = self->wantedSelection;
    if (selection < 0) {
      selection = 0;
    } else if (selection > last) {
      selection = last;
    }
    XuiContainerSetCurSel(self->lists[self->currentList], selection);
  }
  uint32_t handled = 0;
  const auto* funcs = reinterpret_cast<const JournalPageFuncs_s*>(self->base.scene.vtable.get());
  funcs->onNotifySelChanged(&self->base.scene, self->lists[self->currentList], 0, &handled);
  return 1;
}
DETIP_NATIVE(sub_826160E0, JournalResidents__OnPressing);

// JournalResidents::SetCursorStuff(this, a, unit, position, width, height, rotation): the page's cursor to the selected
// resident.
void JournalResidents__SetCursorStuff(JournalResidents_s* self, [[maybe_unused]] uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation) {
  JournalListPageSetCursor(&self->base, self->cursor, self->focused, unit, position, width, height, rotation);
}
DETIP_NATIVE(sub_82616260, JournalResidents__SetCursorStuff);

// JournalResidents_meSelectionChangeCallback(list, a, unit, position, width, height, rotation): the residents page the
// list sits on moves its cursor.
void JournalResidents_meSelectionChangeCallback(uiXuiHandle list, uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation) {
  JournalListPageSelectionChanged<JournalResidents_s>(list, item, unit, position, width, height, rotation, gResidentsLookedUp, u"JournalResidents", JournalResidents__SetCursorStuff);
}
DETIP_NATIVE(sub_82616350, JournalResidents_meSelectionChangeCallback);

// JournalResidents::_MePipFinished(this, a, cancelled) (name proposed): the callback of a resident's pip: not cancelled
// the resident is opened; cancelled the lists with items are enabled again and the picking ends.
void JournalResidents___MePipFinished(JournalResidents_s* self, [[maybe_unused]] uint32_t a, uint32_t cancelled) {
  if (cancelled == 0) {
    JournalResidents___MeItemSelected(self);
    return;
  }
  for (uint32_t index = 0; index < kJournalResidentsLists; ++index) {
    JournalResidentsList_s* list = ListOf(self, index);
    if (list->hyper.list.vtable->getItemCount(list) > 0) {
      uiXuiControlSetEnable(list->hyper.list.handle, 1);
    }
  }
  self->picking = 0;
}
DETIP_NATIVE(sub_82616400, JournalResidents___MePipFinished);

// JournalResidents::_MeUpdateBackForwardButtons(this, show): the two list buttons over the garden's residents.
void JournalResidents___MeUpdateBackForwardButtons(JournalResidents_s* self, uint32_t show) {
  const JournalTwoListButtons_s buttons = {self->backButton, self->forwardButton, self->page, self->focused, self->currentList};
  JournalTwoListUpdateBackForwardButtons(buttons, show, [] { return static_cast<uint32_t>(gResidents.listSize); });
}
DETIP_NATIVE(sub_826164A8, JournalResidents___MeUpdateBackForwardButtons);

// JournalResidents::_MeItemSelected(this): the selected resident of the current list opened (message 695 to the journal
// with the avatar).
void JournalResidents___MeItemSelected(JournalResidents_s* self) {
  const uiXuiHyperListUnit_s* unit = JournalSelectedUnit(&ListOf(self, self->currentList)->hyper);
  if (unit == nullptr) {
    return;
  }
  AvatarMsg_s msg;
  obj::objMsgInit(&msg.head, kMsgOpenAvatar);
  msg.avatar = static_cast<avatar::avatarInst_s*>(unit->data.pointer.get());
  support::_meSendMessageToJournal(&msg.head);
}
DETIP_NATIVE(sub_82616618, JournalResidents___MeItemSelected);

// JournalResidents::GameMessageHandler(this, msg): 687 and 688 turn the journal's page back and on; a tick (160) and an
// avatar removed (316) drop the avatar from the residents; an action started (294) of 80 to 82 or 117 disables the
// lists while it runs; an action (295): 80 opens the selected resident (through a pip in a sub garden), 81 and 117
// navigate back, 82 closes the journal. The ones handled are answered; the scene's handling follows.
void JournalResidents__GameMessageHandler(JournalResidents_s* self, obj::objMsg_s* msg) {
  const int32_t id = static_cast<int32_t>(msg->id);
  if (id > static_cast<int32_t>(kMsgAvatarRemoved)) {
    if (id == static_cast<int32_t>(kJournalMsgPrevPage)) {
      support::supportPinataMsg_Send_JournalNavigateBack(0, 0);
    } else if (id == static_cast<int32_t>(kJournalMsgNextPage)) {
      support::supportPinataMsg_Send_JournalOpenResidentsList(static_cast<uint32_t>(self->page->top) + 14u);
    }
  } else if (id == static_cast<int32_t>(kMsgAvatarRemoved) || id == static_cast<int32_t>(kMsgTick)) {
    JournalResidents___MeHandleAvatarRemoved(self, reinterpret_cast<AvatarMsg_s*>(msg)->avatar);
  } else if (id == static_cast<int32_t>(kJournalMsgActionStarted)) {
    const auto* started = reinterpret_cast<const support::supportPinataMsgAction_s*>(msg);
    if (started->action != nullptr) {
      const int32_t action = static_cast<int32_t>(started->action->action);
      if ((action >= 80 && action <= 82) || action == 117) {
        uiXuiControlSetEnable(ListOf(self, 0)->hyper.list.handle, 0);
        uiXuiControlSetEnable(ListOf(self, 1)->hyper.list.handle, 0);
        self->picking = 1;
      }
    }
    JournalAnswerAction(msg, 1);
  } else if (id == static_cast<int32_t>(kJournalMsgAction)) {
    switch (JournalActionOf(msg) - kJournalActionAccept) {
      case 0:
        if (support::supportSceneIsThisASubGardenScene(garden::gardenMainGetTopMostGardenScene()) != 0) {
          const auto finished = +[](void* page, uint32_t a, uint32_t cancelled) { JournalResidents___MePipFinished(static_cast<JournalResidents_s*>(page), a, cancelled); };
          game::gameEventSendCharacterFromTablePipCallback(kPipCharacter, kPipLine, 0, self->base.scene.owner.get(), 0, finished, self, 0xFFFFFFFFu);
        } else {
          JournalResidents___MeItemSelected(self);
        }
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
DETIP_NATIVE(sub_82616680, JournalResidents__GameMessageHandler);

// JournalResidents::_MeCompareResidentsListEntries(a, b): two residents by their names (their juice's user defined
// names) in collation order, equal when either has none.
int32_t JournalResidents___MeCompareResidentsListEntries(const void* a, const void* b) {
  const auto nameOf = [](const void* slot) {
    const avatar::avatarInst_s* resident = *static_cast<const Ptr<avatar::avatarInst_s>*>(slot);
    return static_cast<const pinatajuice::pinatajuiceInst_s*>(resident->_teamData.get())->userDefinedName.get();
  };
  const char16_t* nameA = nameOf(a);
  const char16_t* nameB = nameOf(b);
  if (nameA == nullptr || nameB == nullptr) {
    return 0;
  }
  const int32_t order = libcmt::wcscoll(nameA, nameB);
  if (order > 0) {
    return 1;
  }
  return order < 0 ? -1 : 0;
}
DETIP_NATIVE(sub_82616980, JournalResidents___MeCompareResidentsListEntries);

// JournalResidents::_MeHandleAvatarRemoved(this, avatar): a resident gone is taken out of the residents; when none is
// left the journal is told to go back (message 689), else the page's lists are filled again.
void JournalResidents___MeHandleAvatarRemoved(JournalResidents_s* self, avatar::avatarInst_s* avatar) {
  uint8_t* first = gResidents.base.get();
  uint8_t* top = gResidents.top.get();
  uint8_t* slot = first;
  if (slot >= top) {
    return;
  }
  while (reinterpret_cast<Ptr<avatar::avatarInst_s>*>(slot)->get() != avatar) {
    slot += sizeof(Ptr<avatar::avatarInst_s>);
    if (slot >= top) {
      return;
    }
  }
  uint32_t blockSize = gResidents.blockSize;
  uint8_t* const last = top - blockSize;
  if (slot < last) {
    std::memmove(slot, slot + blockSize, static_cast<size_t>(last - slot));
    blockSize = gResidents.blockSize;
    top = gResidents.top.get();
    first = gResidents.base.get();
  }
  gResidents.listSize = static_cast<uint16_t>(gResidents.listSize - 1);
  top -= blockSize;
  gResidents.top = top;
  if (top == first) {
    support::supportPinataMsgJournalNavigateBack_s msg;
    obj::objMsgInit(&msg.head, kMsgNavigateBack);
    msg.a = 1;
    msg.b = 1;
    msg.answer = 0;
    support::_meSendMessageToJournal(&msg.head);
    return;
  }
  JournalResidents___MeInitPageLists(self);
}
DETIP_NATIVE(sub_82616AF0, JournalResidents___MeHandleAvatarRemoved);

// JournalResidentsList::_MeInitHyperListUnit(this, unit, item, index): the item of a resident: its name (its user
// defined name and status, else its kind's name) as html text, a link to the animal that is live while its body is
// drawn and it is in the draw list and not hidden, and its kind's image. Returns 1.
uint32_t JournalResidentsList___MeInitHyperListUnit(JournalResidentsList_s* self, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t index) {
  avatar::avatarInst_s* resident = ResidentAt(self->entries, self->first + index);
  const char16_t* text = pinatajuice::pinatajuiceStatusGetUserDefinedNameAndStatus(static_cast<const pinatajuice::pinatajuiceInst_s*>(resident->_teamData.get()));
  if (text == nullptr) {
    text = pinataobj::pinataobjGetLocName(resident->_pinata.tag);
  }
  char16_t name[kNameChars];
  libcmt::wcsncpy_s(name, kNameChars, text, kNameChars - 1);
  uiXuiHtmlText_s* html = uiXuiHtmlTextCreate();
  item->slots[0].text = html;
  uiTextExpandIconTokens(html, name, 0, 0, 8, 0);
  const uint8_t* flags = reinterpret_cast<const pinataactor::pinataactorBodyInst_s*>(actor::ActorOf(resident)->body.get())->flags;
  int32_t shown = 0;
  if ((flags[kFlagDrawnA] != 0 || flags[kFlagDrawnB] != 0) && avatar::avatarDrawIsInDrawListAndNotHidden(resident) != 0) {
    shown = 1;
  }
  uiXuiHyperListLink_s& link = unit->links[0];
  link.kind = kHyperLinkAnimal;
  link.shown = shown;
  link.data = resident->_pinata.tag;
  link.gameId.id = 0;
  link.gameId.key = 0xFF;
  link.gameId.unknown_03 = 0;
  link.gameId.save = 0;
  unit->linkCount = std::max(unit->linkCount, 1u);
  uint8_t image[16];
  uiGameGetImageFromTag(resident->_pinata.tag, image);
  uiXuiClassListItemSetImage(item, 0, image);
  unit->data.pointer = resident;
  if (unit->links[0].shown != 0) {
    unit->selected = 0;
  }
  return 1;
}
DETIP_NATIVE(sub_82616BE0, JournalResidentsList___MeInitHyperListUnit);

// uiXuiIngameJournalResidentsRegisterClasses(): the residents page (a XuiScene) and its list (a XuiList) registered.
void uiXuiIngameJournalResidentsRegisterClasses() {
  RegisterSceneClass(u"JournalResidents", JournalResidents__CreateInstance);
  JournalRegisterListClass(u"JournalResidentsList", JournalResidentsList__CreateInstance);
}
DETIP_NATIVE(sub_82616D38, uiXuiIngameJournalResidentsRegisterClasses);

// JournalResidents::_MeInitAndSortResidentsList(): every resident pinata of the scene in state 1 (any class, size 0 and
// residency 1, by the residents' status flags) gathered into the residents, sorted by name, and the residents pages
// counted open. (The original's caller leaves the journal page's second list flag in r3, which the function does not
// read; the search's fifth unused word is a register leftover, passed as 0.)
void JournalResidents___MeInitAndSortResidentsList() {
  const ml::mlVec origin = {};  // 0x820EB760
  scene::_scenePinataSearchFindAllInClassWithPinataStatusFlags(app::appSceneGetSceneInState(1), nullptr, &origin, 1, 0, 0, 0, &kResidentFlags, 0.0f, 0, 1, 1, &gResidents);
  if (gResidents.top.get() > gResidents.base.get()) {
    crt::qsort(gResidents.base.get(), gResidents.listSize, gResidents.blockSize, JournalResidents___MeCompareResidentsListEntries);
  }
  ++gResidentsPagesOpen;
}
DETIP_NATIVE(sub_826169F0, JournalResidents___MeInitAndSortResidentsList);

}  // namespace detip::native::ui
