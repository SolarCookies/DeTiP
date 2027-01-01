// ui_xui_ingame_journal_mvp, native: the journal's most valuable pinata page of a species (JournalMVP, scene 62): a
// list of the best ten of that species the player has had, with a cursor over the selected one, which opens the animal.

#include "core/native.h"

#include <algorithm>
#include "game/avatar/avatar_types.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/obj/obj.h"
#include "game/player/player.h"
#include "game/player/player_access.h"
#include "game/player/player_types.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_mvp.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_residents.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_alerts_support.h"

namespace detip::native::ui {

namespace {

constexpr int32_t kSceneMVP = 62;
constexpr int32_t kEntriesShown = 10;
constexpr uint32_t kNoLeaderboard = 197;   // supportPinataLeaderboards_e: none
constexpr uint32_t kNameChars = 36;
constexpr float kYoungAge = 0.5f;          // 0x820CC70C, in years
constexpr uint32_t kMsgOpenAvatar = 695;
constexpr uint32_t kMsgClosePage = 660;

constexpr const char16_t* kIdList = u"list_Entries";       // 0x82153554
constexpr const char16_t* kIdCursor = u"button_Cursor";    // 0x8214BEA4
constexpr const char16_t* kIdAnimal = u"text_Animal";      // 0x821549C8
constexpr const char16_t* kIdTitle = u"text_Title";        // 0x8214C138
constexpr const char16_t* kEntryVisual = u"NEW_journal_mvp_entry";  // 0x821549E0
constexpr uint32_t kEntryVisualChars = 32;
constexpr const char* kIconGravestone = "icon_gravestone";  // 0x82154A0C
constexpr const char* kIconPacifier = "icon_pacifier";      // 0x82154A1C
constexpr const char16_t* kFormatScore = u"%i";             // 0x8214B4CC
constexpr const char16_t* kFormatPlace = u"#%i";            // 0x82154A2C

// The message that opens an avatar's page (695).
struct AvatarMsg_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> avatar;
};

// The most valuable list every open page shows (0x83DC3640), and how many pages are open (0x83DC3644).
ds::dsList2_s* gMvpLeaderboard = nullptr;
uint32_t gMvpPagesOpen = 0;

// The class lookups the getter and the selection callback make once.
bool gListLookedUp = false;
bool gMvpLookedUp = false;

JournalMVPList_s* ListOf(const JournalMVP_s* self) {
  return JournalMVPList__GetObjectFromHandle(self->list);
}

}  // namespace

// JournalMVP's vtable (vtbl_JournalMVP 0x82154A38).
const JournalPageFuncs_s* JournalMVPGetFuncs() {
  static const JournalPageFuncs_s* const table = [] {
    JournalPageFuncs_s* funcs = NewSceneFuncs<JournalPageFuncs_s>();
    funcs->scene.impl.dispatchMessageMap = JournalResidents__DispatchMessageMap;
    funcs->scene.onInit = +[](uiXuiScene_s* scene, void* init) { return JournalMVP__OnInit(JournalSceneOf<JournalMVP_s>(scene), static_cast<const JournalPageInit_s*>(init)); };
    funcs->scene.onDestroy = +[](uiXuiScene_s* scene) { JournalMVP__OnDestroy(JournalSceneOf<JournalMVP_s>(scene)); };
    funcs->scene.onTick = +[](uiXuiScene_s* scene, float seconds) { JournalMVP__OnTick(JournalSceneOf<JournalMVP_s>(scene), seconds); };
    funcs->scene.onOpenStart = +[](uiXuiScene_s* scene) { JournalMVP__OnOpenShow(JournalSceneOf<JournalMVP_s>(scene)); };
    funcs->scene.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { JournalMVP__GameMessageHandler(JournalSceneOf<JournalMVP_s>(scene), msg); };
    funcs->onNotifySelChanged = +[](uiXuiScene_s* scene, uiXuiHandle source, uint32_t a, uint32_t* handled) { return JournalMVP__OnNotifySelChanged(JournalSceneOf<JournalMVP_s>(scene), source, a, handled); };
    return funcs;
  }();
  return table;
}

// JournalMVPList's vtable (vtbl_JournalMVPList 0x82154AD8): the hyper list's with the journal lists' message map, the
// shared deleting destructor and item count, and its own unit filler.
const uiXuiHyperListFuncs_s* JournalMVPListGetFuncs() {
  static const uiXuiHyperListFuncs_s* const table = [] {
    uiXuiHyperListFuncs_s* funcs = New<uiXuiHyperListFuncs_s>();
    *funcs = *XuiClassPinataHyperList_cGetFuncs();
    funcs->list.impl.dispatchMessageMap = Ingame_Journal_LeaderboardMenu_List__DispatchMessageMap;
    funcs->list.deletingDestructor = JournalContents__ListScalarDeletingDestructor;
    funcs->list.getItemCount = AwardList__GetItemCount;
    funcs->initHyperListUnit = +[](void* self, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t index) { return JournalMVPList___MeInitHyperListUnit(static_cast<JournalMVPList_s*>(self), unit, item, index); };
    return funcs;
  }();
  return table;
}

// JournalMVP::CreateInstance(hObj, out): a new most valuable page (scene 62), its handles, page and cursor cleared.
// S_OK, or E_OUTOFMEMORY.
int32_t JournalMVP__CreateInstance(uiXuiHandle object, void** out) {
  JournalMVP_s* page = NewSceneInstance<JournalMVP_s>(out);
  if (page == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClass_Scene_Pinata__XuiClass_Scene_Pinata(&page->base, kSceneMVP);
  page->base.scene.vtable = &JournalMVPGetFuncs()->scene;
  page->list = 0;
  page->cursorButton = 0;
  page->animalText = 0;
  page->page = nullptr;
  page->cursor = nullptr;
  return BindSceneInstance(&page->base, object, out);
}
DETIP_NATIVE(sub_8260FC40, JournalMVP__CreateInstance);

// JournalMVPList::GetObjectFromHandle(handle): the most valuable list of a handle.
JournalMVPList_s* JournalMVPList__GetObjectFromHandle(uiXuiHandle handle) {
  return JournalObjectOfClass<JournalMVPList_s>(handle, gListLookedUp, u"JournalMVPList", u"XuiList");
}
DETIP_NATIVE(sub_8260FCC8, JournalMVPList__GetObjectFromHandle);

// JournalMVPList::CreateInstance(hObj, out): a new most valuable list with its entry visual named, nothing to show and
// its two icons' aids. S_OK, or E_OUTOFMEMORY.
int32_t JournalMVPList__CreateInstance(uiXuiHandle object, void** out) {
  JournalMVPList_s* list = NewSceneInstance<JournalMVPList_s>(out);
  if (list == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClassList_c__XuiClassList_c(&list->list.hyper.list);
  list->list.hyper.selectionChanged = nullptr;
  list->list.hyper.entryName[0] = 0;
  list->list.hyper.tickWhileTransitioning = 0;
  list->list.hyper.list.vtable = &JournalMVPListGetFuncs()->list;
  libcmt::wcsncpy_s(list->list.hyper.entryName, kEntryVisualChars, kEntryVisual, kEntryVisualChars - 1);
  list->list.entries = nullptr;
  list->list.first = 0;
  list->list.count = 0;
  game::gameAssetRefGetAid(kIconGravestone, list->graveIcon);
  game::gameAssetRefGetAid(kIconPacifier, list->youngIcon);
  list->list.hyper.list.handle = object;
  *out = list;
  return kXuiOk;
}
DETIP_NATIVE(sub_8260FD40, JournalMVPList__CreateInstance);

// JournalMVP::OnInit(this, init): the page of the species in the journal page: its name shown, the cursor made (lit
// while the page has the focus), the player's most valuable list of the species' leaderboard taken by the first open
// page, the list filled with its first ten entries and focused at the page's selection, and the page view counted. The
// stats unit is let go and the cursor written without a test, as the original does. Returns 1.
uint32_t JournalMVP__OnInit(JournalMVP_s* self, const JournalPageInit_s* init) {
  self->page = init->page;
  const uiXuiHandle handle = self->base.scene.handle;
  uiXuiElementGetChildById(handle, kIdList, &self->list);
  uiXuiElementGetChildById(handle, kIdCursor, &self->cursorButton);
  uiXuiElementGetChildById(handle, kIdAnimal, &self->animalText);
  XuiClass_Scene_Pinata__SetElementLocTextById(&self->base, kIdTitle, nullptr);
  stats::statsManagerUnit_s* unit = stats::meLoadStats(self->page->tag);
  uiXuiTextElementSetText(self->animalText, pinataobj::pinataobjGetLocNameOfStats(unit != nullptr ? unit->common.get() : nullptr));
  --unit->refCount;
  self->focused = self->page->focused;
  JournalCursor_s* cursor = JournalNewCursor(self->cursorButton, JournalPageCursorData(self->page));
  self->cursor = cursor;
  JournalLightCursor(cursor, self->focused);
  const uint32_t pagesOpen = gMvpPagesOpen;
  if (pagesOpen == 0) {
    player::playerInst_s* player = uiGetUiPlayer();
    const uint32_t board = support::supportPinataLeaderboardsGetLeaderboardFromAnimal(self->page->tag);
    ds::dsList2_s* leaderboard = nullptr;
    if (board != kNoLeaderboard) {
      leaderboard = &player->profile->mvp->lists[board].entries;
    }
    gMvpLeaderboard = leaderboard;
  }
  gMvpPagesOpen = pagesOpen + 1;
  JournalMVPList_s* list = ListOf(self);
  list->list.first = 0;
  list->list.entries = gMvpLeaderboard;
  const uint32_t shown = list->list.hyper.list.items->listSize;
  if (static_cast<int32_t>(shown) > 0) {
    XuiListDeleteItems(list->list.hyper.list.handle, 0, static_cast<int32_t>(shown));
  }
  list->list.count = static_cast<int32_t>(static_cast<uint32_t>(list->list.entries->listSize) - list->list.first);
  list->list.count = std::min(list->list.count, kEntriesShown);
  if (list->list.count > 0) {
    list->list.hyper.list.inserting = 1;
    XuiListInsertItems(list->list.hyper.list.handle, 0, list->list.count);
    list->list.hyper.list.inserting = 0;
  }
  list->list.hyper.selectionChanged = JournalMVP_meSelectionChangeCallback;
  uiXuiElementSetFocus(list->list.hyper.list.handle, self->base.scene.user);
  XuiContainerSetCurSel(list->list.hyper.list.handle, self->page->selection);
  list->list.hyper.list.locked = self->focused == 0 ? 1u : 0u;
  JournalCountPageView();
  return 1;
}
DETIP_NATIVE(sub_8260FE00, JournalMVP__OnInit);

// JournalMVP::OnOpenShow(this): the scene shown, then the list focused for the scene's user.
void JournalMVP__OnOpenShow(JournalMVP_s* self) {
  XuiClass_Scene__OnOpenShow(&self->base.scene);
  uiXuiElementSetFocus(ListOf(self)->list.hyper.list.handle, self->base.scene.user);
}
DETIP_NATIVE(sub_826100A8, JournalMVP__OnOpenShow);

// JournalMVP::OnDestroy(this): the cursor deleted, the menus' default abilities back, and the shared list dropped when
// the last page goes.
void JournalMVP__OnDestroy(JournalMVP_s* self) {
  libcmt::operator_delete(self->cursor.get());
  self->cursor = nullptr;
  uiGameSetDefaultInMenuCanDos();
  --gMvpPagesOpen;
  if (gMvpPagesOpen == 0) {
    gMvpLeaderboard = nullptr;
  }
}
DETIP_NATIVE(sub_826100E8, JournalMVP__OnDestroy);

// JournalMVP::OnTick(this, seconds): when the page's focus changes the list's lock and the cursor follow (the cursor
// lit, and the accept ability on, only over a live entry); then the cursor ticks.
void JournalMVP__OnTick(JournalMVP_s* self, float seconds) {
  int32_t lit = self->page->focused;
  if (self->focused != lit) {
    self->focused = lit;
    JournalMVPList_s* list = ListOf(self);
    list->list.hyper.list.locked = self->focused == 0 ? 1u : 0u;
    if (lit != 0) {
      const uiXuiHyperListUnit_s* unit = JournalSelectedUnit(&list->list.hyper);
      if (unit != nullptr) {
        lit = JournalUnitIsLive(unit) ? 1 : 0;
      }
    }
    JournalLightCursor(self->cursor, lit);
    XuiClass_Scene_Pinata__ModifyAbility(&self->base, kJournalActionAccept, static_cast<uint32_t>(lit));
  }
  JournalCursor__Tick(self->cursor, seconds);
}
DETIP_NATIVE(sub_82610148, JournalMVP__OnTick);

// JournalMVP::SetCursorStuff(this, a, unit, position, width, height, rotation): the cursor sent to the selected entry.
void JournalMVP__SetCursorStuff(JournalMVP_s* self, [[maybe_unused]] uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation) {
  JournalListPageSetCursor(&self->base, self->cursor, self->focused, unit, position, width, height, rotation);
}
DETIP_NATIVE(sub_82610248, JournalMVP__SetCursorStuff);

// JournalMVP_meSelectionChangeCallback(list, a, unit, position, width, height, rotation): the page the list sits on
// moves its cursor.
void JournalMVP_meSelectionChangeCallback(uiXuiHandle list, uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation) {
  JournalListPageSelectionChanged<JournalMVP_s>(list, item, unit, position, width, height, rotation, gMvpLookedUp, u"JournalMVP", JournalMVP__SetCursorStuff);
}
DETIP_NATIVE(sub_82610338, JournalMVP_meSelectionChangeCallback);

// JournalMVP::OnNotifySelChanged(this, source, a, handled): a selection change of the list, once the scene is
// initialised, kept as the journal page's selection. Returns 0.
uint32_t JournalMVP__OnNotifySelChanged(JournalMVP_s* self, uiXuiHandle source, [[maybe_unused]] uint32_t a, [[maybe_unused]] uint32_t* handled) {
  if (self->base.scene.resultOk != 0 && source == self->list) {
    const int32_t selection = XuiContainerGetCurSel(self->list);
    if (selection != -1) {
      self->page->selection = selection;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_826103E8, JournalMVP__OnNotifySelChanged);

// JournalMVP::GameMessageHandler(this, msg): an action (295): 80 opens the selected entry's animal (message 695 to the
// journal with its owner), 81 and 117 navigate back, 82 closes the journal, each answered; message 660 with a word
// clears the answer, without one closes the page. The scene's handling follows.
void JournalMVP__GameMessageHandler(JournalMVP_s* self, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id == kJournalMsgAction) {
    switch (JournalActionOf(msg) - kJournalActionAccept) {
      case 0: {
        const uiXuiHyperListUnit_s* unit = JournalSelectedUnit(&ListOf(self)->list.hyper);
        if (unit != nullptr) {
          const auto* entry = static_cast<const player::playerMVPEntry_s*>(unit->data.pointer.get());
          AvatarMsg_s open;
          avatar::avatarInst_s* owner = game::gameIdFindOwner(&entry->gameId, 1, 1);
          obj::objMsgInit(&open.head, kMsgOpenAvatar);
          open.avatar = owner;
          support::_meSendMessageToJournal(&open.head);
        }
        JournalAnswerAction(msg, 1);
        break;
      }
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
  } else if (id == kMsgClosePage) {
    // 660 is read as the action messages are: its word at +4 and its answer at +12.
    if (reinterpret_cast<const support::supportPinataMsgAction_s*>(msg)->action != nullptr) {
      JournalAnswerAction(msg, 0);
    } else {
      XuiClass_Scene__Close(&self->base.scene);
    }
  }
  XuiClass_Scene_Pinata__GameMessageHandler(&self->base, msg);
}
DETIP_NATIVE(sub_82610460, JournalMVP__GameMessageHandler);

// JournalMVPList::_MeInitHyperListUnit(this, unit, item, index): the item of an entry: an entry whose animal is still
// there gets the animal's name, a live link to it and the pacifier when it is not under half a year old (the original's
// test, though the icon is the young one's); one whose animal is gone gets the entry's own name, a dead link and the
// gravestone. Then its score, its place and its species' image and label. Returns 1.
uint32_t JournalMVPList___MeInitHyperListUnit(JournalMVPList_s* self, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t index) {
  const ds::dsList2_s* entries = self->list.entries;
  auto* entry = reinterpret_cast<player::playerMVPEntry_s*>(entries->base.get() + (self->list.first + index) * entries->blockSize);
  if (entry->gameId.id != 0) {
    avatar::avatarInst_s* owner = game::gameIdFindOwner(&entry->gameId, 1, 1);
    const char16_t* text = pinatajuice::pinatajuiceStatusGetUserDefinedNameAndStatus(static_cast<const pinatajuice::pinatajuiceInst_s*>(owner->_teamData.get()));
    if (text == nullptr) {
      text = pinataobj::pinataobjGetLocName(owner->_pinata.tag);
    }
    char16_t name[kNameChars];
    libcmt::wcsncpy_s(name, kNameChars, text, kNameChars - 1);
    uiXuiClassListItemSetText(item, 0, name);
    uiXuiHyperListUnitSetLinkData(unit, 0, kHyperLinkAnimal, owner->_pinata.tag, 0, 1);
    const float age = support::supportPinataMsg_Send_GetAge(owner);
    if (!(age < kYoungAge)) {
      uiXuiClassListItemSetImage(item, 2, self->youngIcon);
    }
  } else {
    uiXuiClassListItemSetText(item, 0, entry->name);
    uiXuiHyperListUnitSetLinkData(unit, 0, kHyperLinkNone, 1, 0, 0);
    uiXuiClassListItemSetImage(item, 2, self->graveIcon);
  }
  char16_t* text = uiTextBuffer();
  gl::glStringUnicodePrintf(text, kUiTextBufferSize, kFormatScore, entry->data.intValue);
  uiXuiHtmlText_s* score = uiXuiHtmlTextCreate();
  item->slots[1].text = score;
  uiTextExpandIconTokens(score, text, 0, 0, 8, 0);
  gl::glStringUnicodePrintf(text, kUiTextBufferSize, kFormatPlace, index + 1);
  uiXuiHtmlText_s* place = uiXuiHtmlTextCreate();
  item->slots[2].text = place;
  uiTextExpandIconTokens(place, text, 0, 0, 8, 0);
  uint8_t image[16];
  uiGameGetImageFromTag(entry->tag, image);
  uiXuiClassListItemSetImage(item, 0, image);
  uiXuiClassListItemSetImageFromPinataLabel(item, 1, reinterpret_cast<const uint8_t*>(&entry->label));
  unit->data.pointer = entry;
  if (unit->links[0].shown != 0) {
    unit->selected = 0;
  }
  return 1;
}
DETIP_NATIVE(sub_82610690, JournalMVPList___MeInitHyperListUnit);

// uiXuiIngameJournalMVPRegisterClasses(): JournalMVP (a XuiScene) and JournalMVPList (a XuiList) registered.
void uiXuiIngameJournalMVPRegisterClasses() {
  RegisterSceneClass(u"JournalMVP", JournalMVP__CreateInstance);
  JournalRegisterListClass(u"JournalMVPList", JournalMVPList__CreateInstance);
}
DETIP_NATIVE(sub_82610898, uiXuiIngameJournalMVPRegisterClasses);

}  // namespace detip::native::ui
