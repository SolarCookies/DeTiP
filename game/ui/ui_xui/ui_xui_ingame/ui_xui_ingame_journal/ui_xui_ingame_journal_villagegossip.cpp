// ui_xui_ingame_journal_villagegossip, native: the journal's village gossip page (a list of the conversations heard,
// their text and a cursor) and its conversations' serialiser, with the unlocked images page's handlers that link
// before it.

#include <algorithm>
#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/audio/audio.h"
#include "game/cursor/cursor.h"
#include "game/ds/ds_list2.h"
#include "game/garden/garden.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/player/player.h"
#include "game/player/player_types.h"
#include "game/serialise/serialise.h"
#include "game/support/support_core_types.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_msg.h"
#include "game/tags/tags_save.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_core_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_entry.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_alerts_support.h"

namespace detip::native::ui {

namespace {

constexpr int32_t kSceneGossip = 53;
constexpr uint32_t kMaxConversations = 99;
constexpr uint32_t kConversationAidSize = sizeof(player::playerConversationsItem_s::loctextId);
constexpr uint32_t kInitialConversations = 10;
constexpr float kCursorOffset = 30.0f;   // 0x820E74F4, how far above and left of a photo the cursor sits
constexpr float kPhotoCursorSize = 60.0f;  // 0x821611C0
constexpr uint32_t kCounterSize = 32;
constexpr uint32_t kKeyFirstIgnored = 22560;
constexpr uint32_t kKeyLastIgnored = 22561;
constexpr uint32_t kOpenPage = 22;
constexpr int32_t kLinkTag = 1;
constexpr int32_t kLinkPhoto = 15;
constexpr uint32_t kNoScene = 0xFFFFFFFFu;

// The images page's states and the actions it takes.
constexpr int32_t kImagesOpen = 4;
constexpr int32_t kImagesShowing = 5;
constexpr int32_t kImagesClosed = 6;
constexpr uint32_t kActionOpen = 80;
constexpr uint32_t kActionBack = 81;
constexpr uint32_t kActionClose = 82;
constexpr uint32_t kActionForward = 117;
constexpr uint32_t kActionShow = 195;
constexpr uint32_t kActionTake = 199;
constexpr uint32_t kMsgActionStarted = 294;
constexpr uint32_t kMsgPrevPage = 687;
constexpr uint32_t kMsgNextPage = 688;

// The serialiser's node type of an aid text.
constexpr uint32_t kNodeAidText = 1001;

JournalUnlockedImagesList_s* ImagesList(JournalUnlockedImages_s* self, uint32_t index) {
  return JournalUnlockedImagesList__GetObjectFromHandle(self->lists[index]);
}

// An unlocked image of a list of them.
JournalUnlockedImage_s* ImageAt(const ds::dsList2_s* images, uint32_t index) {
  return reinterpret_cast<JournalUnlockedImage_s*>(images->base.get() + images->blockSize * index);
}

// A list's control enabled or disabled.
void EnableList(JournalUnlockedImages_s* self, uint32_t index, uint32_t enable) {
  uiXuiControlSetEnable(ImagesList(self, index)->hyper.list.handle, enable);
}

// The inlined _MeSetState(this, 6): leaving state 5 enables the current list again.
void SetClosed(JournalUnlockedImages_s* self) {
  const int32_t current = self->state;
  if (current == kImagesClosed) {
    return;
  }
  if (current == kImagesShowing) {
    EnableList(self, self->currentList, 1);
  }
  self->state = kImagesClosed;
}

// A conversation of the gossip list.
player::playerConversationsItem_s* ConversationAt(const ds::dsList2_s* list, uint32_t index) {
  return reinterpret_cast<player::playerConversationsItem_s*>(list->base.get() + list->blockSize * index);
}

// The gossip list's vtable (vtbl_JournalVillageGossipList, 0x82155848).
const uiXuiHyperListFuncs_s* JournalVillageGossipListGetFuncs() {
  static const uiXuiHyperListFuncs_s* const table = [] {
    uiXuiHyperListFuncs_s* funcs = NewHyperListFuncs();
    funcs->list.deletingDestructor = +[](void* self, uint32_t flags) -> void* { return JournalVillageGossipList__scalar_deleting_dtor(static_cast<JournalVillageGossipList_s*>(self), flags); };
    funcs->list.getItemCount = +[](void* self) { return static_cast<int32_t>(FrontendSearchListItems__GetItemCount(static_cast<uiFrontendSearchListItems_s*>(self))); };
    funcs->initHyperListUnit = +[](void* self, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t index) { return JournalVillageGossipList___MeInitHyperListUnit(static_cast<JournalVillageGossipList_s*>(self), unit, item, index); };
    return funcs;
  }();
  return table;
}

// The gossip page's vtable (vtbl_JournalVillageGossip, 0x821557A8).
const uiXuiSceneFuncs_s* JournalVillageGossipGetFuncs() {
  static const uiXuiSceneFuncs_s* const table = [] {
    uiXuiSceneFuncs_s* funcs = NewSceneFuncs<uiXuiSceneFuncs_s>();
    SetJournalPageSlots(funcs);
    funcs->impl.dispatchMessageMap = JournalVillageGossip__DispatchMessageMap;
    funcs->onInit = +[](uiXuiScene_s* scene, void* init) { return JournalVillageGossip__OnInit(reinterpret_cast<JournalVillageGossip_s*>(scene), static_cast<const JournalPageInit_s*>(init)); };
    funcs->onDestroy = +[](uiXuiScene_s* scene) { JournalVillageGossip__OnDestroy(reinterpret_cast<JournalVillageGossip_s*>(scene)); };
    funcs->onTick = +[](uiXuiScene_s* scene, float seconds) { JournalVillageGossip__OnTick(reinterpret_cast<JournalVillageGossip_s*>(scene), seconds); };
    funcs->onOpenStart = +[](uiXuiScene_s* scene) { JournalVillageGossip__OnOpenShow(reinterpret_cast<JournalVillageGossip_s*>(scene)); };
    funcs->gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { JournalVillageGossip__GameMessageHandler(reinterpret_cast<JournalVillageGossip_s*>(scene), msg); };
    return funcs;
  }();
  return table;
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// JournalUnlockedImages.

// JournalUnlockedImages::OnPressing(this, control, key): the page's back and forward buttons page the journal back or
// on, unless the other list is there to move to, in which case the focus moves to it (the selection kept within its
// items) and its selection change is reported (the vtable's +156). Returns 1 without the focus or after a move, else
// 0.
uint32_t JournalUnlockedImages__OnPressing(JournalUnlockedImages_s* self, uiXuiHandle control, uint32_t key) {
  if (self->focused == 0) {
    return 1;
  }
  if (key >= kKeyFirstIgnored && key <= kKeyLastIgnored) {
    return 0;
  }
  uint32_t current = 0;
  if (control == self->prevButton) {
    current = self->currentList;
    if (current == 0) {
      JournalNavigation__PressPrevButton(self->page->navigation);
      return 0;
    }
  } else if (control == self->nextButton) {
    current = self->currentList;
    if (current == 1) {
      JournalNavigation__PressNextButton(self->page->navigation);
      return 0;
    }
  } else {
    return 0;
  }
  const uint32_t other = 1 - current;
  self->currentList = other;
  uiXuiElementSetFocus(self->lists[other], self->base.scene.user);
  JournalUnlockedImages__MeUpdateBackForwardButtons(self, 1);
  if (self->selection >= 0) {
    const int32_t last = uiXuiListGetItemCount(self->lists[self->currentList]) - 1;
    int32_t selection = self->selection;
    if (selection < 0) {
      selection = 0;
    } else if (selection > last) {
      selection = last;
    }
    XuiContainerSetCurSel(self->lists[self->currentList], selection);
  }
  uint32_t handled = 0;
  const uiXuiHandle list = self->lists[self->currentList];
  const JournalPageFuncs_s* funcs = reinterpret_cast<const JournalPageFuncs_s*>(self->base.scene.vtable.get());
  funcs->onNotifySelChanged(&self->base.scene, list, 0, &handled);
  return 1;
}
DETIP_NATIVE(sub_82619278, JournalUnlockedImages__OnPressing);

// JournalUnlockedImages::_MeSelectionChanged(this, item, unit, position, width, height, rotation): the cursor sent to the
// selected unit, 30 above and left of its position (its y moved by the height), 60 square, lit when the unit is live
// and the page has the focus.
void JournalUnlockedImages___MeSelectionChanged(JournalUnlockedImages_s* self, [[maybe_unused]] uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, [[maybe_unused]] float width, float height, float rotation) {
  const bool live = JournalUnitIsLive(unit);
  JournalCursor_s* cursor = self->cursor;
  if (cursor == nullptr) {
    return;
  }
  const float top = position->y + height;
  const ml::mlVec2 wanted = {position->x - kCursorOffset, top - kCursorOffset};
  const uint32_t data = static_cast<uint32_t>(JournalSelectedLink(unit)->data);
  const uint32_t on = live && self->focused != 0 ? 1 : 0;
  JournalCursor__SetWanted(cursor, 0, data, &wanted, kPhotoCursorSize, kPhotoCursorSize, rotation, kJournalCursorScale, on, 0, 1);
}
DETIP_NATIVE(sub_826193D8, JournalUnlockedImages___MeSelectionChanged);

// JournalUnlockedImages::_MeListSelectionChanged(element, item, unit, position, width, height, rotation) (name proposed):
// the lists' selection callback, passing the change on to the page the list sits in.
void JournalUnlockedImages__MeListSelectionChanged(uiXuiHandle element, uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation) {
  uiXuiHandle parent = 0;
  uiXuiElementGetParent(element, &parent);
  JournalUnlockedImages___MeSelectionChanged(JournalObjectOf<JournalUnlockedImages_s>(parent), item, unit, position, width, height, rotation);
}
DETIP_NATIVE(sub_826194C8, JournalUnlockedImages__MeListSelectionChanged);

// JournalUnlockedImages::_MeUpdateBackForwardButtons(this, enable) (name proposed): with the page focused and enable
// set, the journal's previous page button shows while there is a page before (and the page's back button is enabled
// then, or while the second list has the focus), its next page button while there are more than four images after (and
// the forward button then, or while the first list has the focus and room); otherwise all four are off.
void JournalUnlockedImages__MeUpdateBackForwardButtons(JournalUnlockedImages_s* self, uint32_t enable) {
  if (enable == 0 || self->focused == 0) {
    uiXuiControlSetEnable(self->prevButton, 0);
    uiXuiControlSetEnable(self->nextButton, 0);
    const JournalNavigation_s* back = self->page->navigation;
    uiXuiControlSetEnable(back->prevButton, 0);
    uiXuiElementSetShow(back->prevButton, 0);
    const JournalNavigation_s* forward = self->page->navigation;
    uiXuiControlSetEnable(forward->nextButton, 0);
    uiXuiElementSetShow(forward->nextButton, 0);
    return;
  }
  const JournalPage_s* page = self->page;
  const uint32_t total = uiJournalGetImages()->listSize;
  const uint32_t before = page->top > 0 ? 1 : 0;
  const JournalNavigation_s* back = page->navigation;
  uiXuiControlSetEnable(back->prevButton, before);
  uiXuiElementSetShow(back->prevButton, before);
  uiXuiControlSetEnable(self->prevButton, before != 0 || self->currentList == 1 ? 1 : 0);
  const uint32_t after = static_cast<int32_t>(total - static_cast<uint32_t>(self->page->top) - kJournalImagesPerPage) > 0 ? 1 : 0;
  const JournalNavigation_s* forward = self->page->navigation;
  uiXuiControlSetEnable(forward->nextButton, after);
  uiXuiElementSetShow(forward->nextButton, after);
  int32_t room = 0;
  if (self->currentList == 0) {
    room = static_cast<int32_t>(total - static_cast<uint32_t>(self->page->top) - 2);
  }
  uiXuiControlSetEnable(self->nextButton, after != 0 || room > 0 ? 1 : 0);
}
DETIP_NATIVE(sub_82619578, JournalUnlockedImages__MeUpdateBackForwardButtons);

// JournalUnlockedImages::_MeFillLists(this) (name proposed): each of the two lists shows two images of the page (the
// page's first image from the page record, two per list), with the selection callback and its selection from the page
// record, and is locked while the page has no focus.
void JournalUnlockedImages__MeFillLists(JournalUnlockedImages_s* self) {
  for (uint32_t index = 0; index < kJournalImagesLists; ++index) {
    const uint32_t first = static_cast<uint32_t>(self->page->top) + (index << 1);
    JournalUnlockedImagesList_s* list = ImagesList(self, index);
    const ds::dsList_s* items = list->hyper.list.items;
    list->images = uiJournalGetImages();
    list->first = first;
    const int32_t count = static_cast<int32_t>(items->listSize);
    if (count > 0) {
      XuiListDeleteItems(list->hyper.list.handle, 0, count);
    }
    list->shown = static_cast<int32_t>(list->images->listSize - list->first);
    list->shown = std::min(list->shown, 2);
    if (list->shown > 0) {
      list->hyper.list.inserting = 1;
      XuiListInsertItems(list->hyper.list.handle, 0, list->shown);
      list->hyper.list.inserting = 0;
    }
    list->hyper.selectionChanged = JournalUnlockedImages__MeListSelectionChanged;
    const JournalPage_s* page = self->page;
    const int32_t selection = index == 0 ? page->selection : page->secondSelection;
    XuiContainerSetCurSel(list->hyper.list.handle, selection);
    list->hyper.list.locked = self->focused == 0 ? 1 : 0;
  }
}
DETIP_NATIVE(sub_82619BD0, JournalUnlockedImages__MeFillLists);

// JournalUnlockedImages::_MeSetState(this, state) (name proposed): leaving state 5 enables the focused list again;
// entering state 4 disables it and opens the selected image and its thumbnail.
void JournalUnlockedImages__MeSetState(JournalUnlockedImages_s* self, int32_t state) {
  const int32_t current = self->state;
  if (current == state) {
    return;
  }
  if (current == kImagesShowing) {
    EnableList(self, self->currentList, 1);
  }
  self->state = state;
  if (state != kImagesOpen) {
    return;
  }
  JournalUnlockedImagesList_s* list = ImagesList(self, self->currentList);
  uiXuiControlSetEnable(list->hyper.list.handle, 0);
  const uint32_t selection = static_cast<uint32_t>(XuiContainerGetCurSel(list->hyper.list.handle));
  const uint32_t position = (self->currentList << 1) + selection;
  const JournalUnlockedImage_s* photo = ImageAt(uiJournalGetImages(), static_cast<uint32_t>(self->page->top) + position);
  uint8_t image[8] = {};
  uint8_t thumb[8] = {};
  support::supportPinataSaveGameGetEntryPair((*uiJournalGetImageBook())->images, photo->index, image, thumb);
  self->image = asset::assetManOpen_821D1CD0(image);
  self->thumbs[position] = asset::assetManOpen_821D1CD0(thumb);
}
DETIP_NATIVE(sub_82619CD8, JournalUnlockedImages__MeSetState);

// JournalUnlockedImages::SetPendingImage(this, image) (name proposed): the image scene's pick, the scene closed.
void JournalUnlockedImages__SetPendingImage(JournalUnlockedImages_s* self, int32_t image) {
  self->pendingImage = image;
  self->imageScene = kNoScene;
}
DETIP_NATIVE(sub_82619DE8, JournalUnlockedImages__SetPendingImage);

// JournalUnlockedImagesList::_MeInitHyperListUnit(this, unit, item, index): the item's image (the default one until it
// is marked seen), its "n/total" counter as html text, and the unit a photo link of the image.
uint32_t JournalUnlockedImagesList___MeInitHyperListUnit(JournalUnlockedImagesList_s* self, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t index) {
  char16_t text[kCounterSize] = {};
  ds::dsList2_s* photos = self->images;
  JournalUnlockedImage_s* photo = ImageAt(photos, index + self->first);
  uiXuiClassListItemSetImage(item, 0, uiJournalGetDefaultImage());
  const uint32_t number = index + self->first + 1;
  gl::glStringUnicodePrintf(text, kCounterSize, u"%i/%i", number, self->images->listSize);  // 0x82154FFC
  uiXuiHtmlText_s* html = uiXuiHtmlTextCreate();
  item->slots[0].text = html;
  uiTextExpandIconTokens(html, text, 0, 0, 8, 0);
  JournalSetUnitLink(unit, kLinkPhoto, 1, 1);
  unit->data.pointer = photo;
  if (unit->links[0].shown != 0) {
    unit->selected = 0;
  }
  return 1;
}
DETIP_NATIVE(sub_82619DF8, JournalUnlockedImagesList___MeInitHyperListUnit);

// uiXuiIngameJournalUnlockedImagesRegisterClasses(): JournalUnlockedImages (a XuiScene) and its list (a XuiList).
void uiXuiIngameJournalUnlockedImagesRegisterClasses() {
  RegisterSceneClass(u"JournalUnlockedImages", JournalUnlockedImages__CreateInstance);
  RegisterJournalListClass(u"JournalUnlockedImagesList", JournalUnlockedImagesList__CreateInstance);
}
DETIP_NATIVE(sub_82619F20, uiXuiIngameJournalUnlockedImagesRegisterClasses);

// JournalUnlockedImages::GameMessageHandler(this, msg): back (81) navigates the journal back and close (82) closes it,
// both ending the page (state 6); show (195) opens the selected image (state 4); take (199) closes the journal and opens
// the main garden cursor's camera tool. A started back, close or take disables both lists. The journal's previous page
// (687) or next page (688) keeps the page's first image. Then the scene's own handling.
void JournalUnlockedImages__GameMessageHandler(JournalUnlockedImages_s* self, obj::objMsg_s* msg) {
  if (msg->id == kJournalMsgAction) {
    switch (JournalActionOf(msg)) {
      case kActionBack:
        support::supportPinataMsg_Send_JournalNavigateBack(1, 1);
        SetClosed(self);
        JournalActionHandled(msg);
        break;
      case kActionClose:
        JournalCloseFromPage(&self->base);
        SetClosed(self);
        JournalActionHandled(msg);
        break;
      case kActionShow:
        JournalUnlockedImages__MeSetState(self, kImagesOpen);
        JournalActionHandled(msg);
        break;
      case kActionTake: {
        JournalCloseFromPage(&self->base);
        JournalActionHandled(msg);
        cursor::cursorInst_s* cursor = GardenCursor(garden::gardenMainGetTopMostGardenScene(), 0);
        if (cursor != nullptr) {
          cursor::cursorInstOpenToolEx(cursor, 7, 58, 1, nullptr, 0);
        }
        SetClosed(self);
        break;
      }
      default:
        break;
    }
  } else if (msg->id == kMsgActionStarted) {
    const support::supportPinataActionExec_s* action = reinterpret_cast<const support::supportPinataMsgAction_s*>(msg)->action;
    if (action != nullptr) {
      const uint32_t id = action->action;
      if (id >= kActionBack && (id <= kActionClose || id == kActionTake)) {
        EnableList(self, 0, 0);
        EnableList(self, 1, 0);
        self->leaving = 1;
      }
    }
    JournalActionHandled(msg);
  } else if (msg->id == kMsgPrevPage) {
    *uiJournalGetLastSeenFirstImage() = self->page->top;
    support::supportPinataMsg_Send_JournalNavigateBack(0, 0);
  } else if (msg->id == kMsgNextPage) {
    const JournalPage_s* page = self->page;
    const int32_t first = page->top;
    *uiJournalGetLastSeenFirstImage() = first;
    support::supportPinataMsg_Send_JournalOpenPage17(page->section, static_cast<uint32_t>(first) + kJournalImagesPerPage);
  }
  XuiClass_Scene_Pinata__GameMessageHandler(&self->base, msg);
}
DETIP_NATIVE(sub_826196E8, JournalUnlockedImages__GameMessageHandler);

// ---------------------------------------------------------------------------------------------------------------------
// JournalVillageGossip.

// JournalVillageGossip::CreateInstance(handle, out): a new gossip page (scene 53). S_OK, or E_OUTOFMEMORY.
int32_t JournalVillageGossip__CreateInstance(uiXuiHandle object, void** out) {
  JournalVillageGossip_s* gossip = NewSceneInstance<JournalVillageGossip_s>(out);
  if (gossip == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClass_Scene_Pinata__XuiClass_Scene_Pinata(&gossip->base, kSceneGossip);
  gossip->base.scene.vtable = JournalVillageGossipGetFuncs();
  gossip->text = 0;
  gossip->list = 0;
  gossip->cursorButton = 0;
  gossip->cursor = nullptr;
  gossip->page = nullptr;
  return BindSceneInstance(&gossip->base, object, out);
}
DETIP_NATIVE(sub_8261A050, JournalVillageGossip__CreateInstance);

// JournalVillageGossip::DispatchMessageMap(this, msg): a selection change notify goes to OnNotifySelChanged, the rest
// to XuiClass_Scene.
int32_t JournalVillageGossip__DispatchMessageMap(void* instance, uiXuiMessage_s* msg) {
  JournalVillageGossip_s* self = static_cast<JournalVillageGossip_s*>(instance);
  if (msg->id == kXmNotify) {
    const uiXuiNotify_s* notify = static_cast<const uiXuiNotify_s*>(msg->data.get());
    if (notify->action == kXuiNotifySelChanged) {
      return static_cast<int32_t>(JournalVillageGossip__OnNotifySelChanged(self, notify->source, 0, &msg->handled));
    }
  }
  return XuiClass_Scene__DispatchMessageMap(self, msg);
}
DETIP_NATIVE(sub_8261A0D8, JournalVillageGossip__DispatchMessageMap);

// JournalVillageGossip::OnInit(this, init): the page, the log flag and the page's focus taken from the init data, the
// elements found (the gossip text emptied, the entry id given the log's or the gossip's loc text), the cursor made, the
// list filled with the conversations of the journal's player, the selection shown, the open ability taken away and the
// page view counted. Returns 1.
uint32_t JournalVillageGossip__OnInit(JournalVillageGossip_s* self, const JournalPageInit_s* init) {
  uiXuiHandle entryId = 0;
  JournalPage_s* page = init->page;
  self->page = page;
  self->log = init->log;
  self->active = page->focused;
  const uiXuiHandle handle = self->base.scene.handle;
  uiXuiElementGetChildById(handle, u"button_Cursor", &self->cursorButton);  // 0x8214BEA4
  uiXuiElementGetChildById(handle, u"list_Gossip", &self->list);  // 0x82155728
  uiXuiElementGetChildById(handle, u"text_Gossip", &self->text);  // 0x82155740
  uiSetText(self->text, u"");
  uiXuiElementGetChildById(handle, u"text_EntryID", &entryId);  // 0x82153FF4
  XuiClass_Scene_Pinata__SetElementLocText(&self->base, &entryId, self->log != 0 ? "EntryID_log" : "EntryID_gossip");  // 0x82155758, 0x82155764
  JournalCursor_s* memory = New<JournalCursor_s>();
  JournalCursor_s* cursor = nullptr;
  if (memory != nullptr) {
    cursor = JournalCursor__JournalCursor(memory, self->cursorButton, JournalPageCursorData(self->page));
  }
  const int32_t active = self->active;
  self->cursor = cursor;
  cursor->lit = static_cast<uint32_t>(active);
  cursor->wantedOpacity = active != 0 ? kJournalCursorLit : kJournalCursorDimmed;
  const player::playerConversations_s* conversations = player::playerInstGetCurrentPlayer()->profile->conversations;
  JournalVillageGossipList_s* list = JournalVillageGossipList__GetObjectFromHandle(self->list);
  JournalVillageGossipList__UpdateConversations(list, conversations, init->log);
  uint32_t handled = 0;
  list->hyper.selectionChanged = JournalVillageGossip_meSelectionChangeCallback;
  list->hyper.list.locked = self->active == 0 ? 1 : 0;
  JournalVillageGossip__OnNotifySelChanged(self, self->list, 0, &handled);
  XuiClass_Scene_Pinata__ModifyAbility(&self->base, kActionOpen, 0);
  JournalCountPageView();
  return 1;
}
DETIP_NATIVE(sub_8261A230, JournalVillageGossip__OnInit);

// JournalVillageGossip::OnOpenShow(this): the scene opens and the list takes the focus. The original returns what
// setting the focus answered, which no caller reads.
void JournalVillageGossip__OnOpenShow(JournalVillageGossip_s* self) {
  XuiClass_Scene__OnOpenShow(&self->base.scene);
  JournalVillageGossipList_s* list = JournalVillageGossipList__GetObjectFromHandle(self->list);
  uiXuiElementSetFocus(list->hyper.list.handle, self->base.scene.user);
}
DETIP_NATIVE(sub_8261A438, JournalVillageGossip__OnOpenShow);

// JournalVillageGossip::OnDestroy(this): the cursor deleted, the menu abilities back to their defaults.
void JournalVillageGossip__OnDestroy(JournalVillageGossip_s* self) {
  Delete(self->cursor.get());
  self->cursor = nullptr;
  uiGameSetDefaultInMenuCanDos();
}
DETIP_NATIVE(sub_8261A478, JournalVillageGossip__OnDestroy);

// JournalVillageGossip::OnTick(this, seconds): when the page's focus changes the list follows it and the cursor lights
// only for a live selection of a focused page; then the cursor ticks.
void JournalVillageGossip__OnTick(JournalVillageGossip_s* self, float seconds) {
  const int32_t active = self->page->focused;
  if (self->active != active) {
    self->active = active;
    JournalVillageGossipList_s* list = JournalVillageGossipList__GetObjectFromHandle(self->list);
    list->hyper.list.locked = self->active == 0 ? 1 : 0;
    const uiXuiListItem_s* item = XuiClassList_c__GetSelectedItem(&list->hyper.list);
    uint32_t on = 0;
    if (item != nullptr && JournalUnitIsLive(uiXuiListItemGetHyperUnit(item)) && self->active != 0) {
      on = 1;
    }
    JournalCursor_s* cursor = self->cursor;
    cursor->lit = on;
    cursor->wantedOpacity = on != 0 ? kJournalCursorLit : kJournalCursorDimmed;
  }
  JournalCursor__Tick(self->cursor, seconds);
}
DETIP_NATIVE(sub_8261A4B8, JournalVillageGossip__OnTick);

// JournalVillageGossip::OnNotifySelChanged(this, source, a, handled): a new selection of the list shows its line (the
// pip text for the log, the speech text for the gossip). Returns 0.
uint32_t JournalVillageGossip__OnNotifySelChanged(JournalVillageGossip_s* self, uiXuiHandle source, [[maybe_unused]] uint32_t a, [[maybe_unused]] uint32_t* handled) {
  if (source != self->list) {
    return 0;
  }
  const int32_t selection = XuiContainerGetCurSel(source);
  if (selection == -1) {
    return 0;
  }
  JournalVillageGossipList_s* list = JournalVillageGossipList__GetObjectFromHandle(self->list);
  const uiXuiListItem_s* item = JournalListItemAt(&list->hyper.list, static_cast<uint32_t>(selection));
  const char* aid = static_cast<const char*>(uiXuiListItemGetHyperUnit(item)->data.pointer.get());
  const char16_t* text = uiLocTextGetText(aid, self->log != 0 ? "pip" : "speech", "0");  // 0x8213031C, 0x82131A94, 0x82119BDC
  uiSetText(self->text, text);
  return 0;
}
DETIP_NATIVE(sub_8261A5A0, JournalVillageGossip__OnNotifySelChanged);

// JournalVillageGossip::GameMessageHandler(this, msg): the journal's actions answered (80 opens the selected talker's
// page when the link is a tag, 81 back, 117 forward, 82 closes the journal), then the pinata scene's handling.
void JournalVillageGossip__GameMessageHandler(JournalVillageGossip_s* self, obj::objMsg_s* msg) {
  if (msg->id == kJournalMsgAction) {
    switch (JournalActionOf(msg)) {
      case kActionOpen: {
        const uiXuiListItem_s* item = XuiClassList_c__GetSelectedItem(&JournalVillageGossipList__GetObjectFromHandle(self->list)->hyper.list);
        if (item != nullptr) {
          uiXuiHyperListUnit_s* unit = uiXuiListItemGetHyperUnit(item);
          if (JournalSelectedLink(unit)->kind == kLinkTag) {
            support::supportPinataMsg_Send_JournalOpenForTag(JournalSelectedLink(unit)->data, kOpenPage);
          }
        }
        JournalActionHandled(msg);
        break;
      }
      case kActionBack:
        support::supportPinataMsg_Send_JournalNavigateBack(0, 0);
        JournalActionHandled(msg);
        break;
      case kActionForward:
        support::supportPinataMsg_Send_JournalNavigateBack(1, 0);
        JournalActionHandled(msg);
        break;
      case kActionClose:
        JournalCloseFromPage(&self->base);
        JournalActionHandled(msg);
        break;
      default:
        break;
    }
  }
  XuiClass_Scene_Pinata__GameMessageHandler(&self->base, msg);
}
DETIP_NATIVE(sub_8261A650, JournalVillageGossip__GameMessageHandler);

// JournalVillageGossip_meSelectionChangeCallback(element, item, unit, position, width, height, rotation): the cursor of
// the page the list sits in wanted over the selected unit at 1.15 its size, lit when the unit is live and the page has
// the focus.
void JournalVillageGossip_meSelectionChangeCallback(uiXuiHandle element, [[maybe_unused]] uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation) {
  uiXuiHandle parent = 0;
  uiXuiElementGetParent(element, &parent);
  JournalVillageGossip_s* page = JournalObjectOf<JournalVillageGossip_s>(parent);
  const bool live = JournalUnitIsLive(unit);
  JournalCursor_s* cursor = page->cursor;
  if (cursor != nullptr) {
    const uint32_t data = static_cast<uint32_t>(JournalSelectedLink(unit)->data);
    const uint32_t on = live && page->active != 0 ? 1 : 0;
    JournalCursor__SetWanted(cursor, 0, data, position, width, height, rotation, kJournalCursorScale, on, 0, 1);
  }
}
DETIP_NATIVE(sub_8261A830, JournalVillageGossip_meSelectionChangeCallback);

// uiXuiIngameJournalVillageGossipRegisterClasses(): JournalVillageGossip (a XuiScene) and its list (a XuiList).
void uiXuiIngameJournalVillageGossipRegisterClasses() {
  RegisterSceneClass(u"JournalVillageGossip", JournalVillageGossip__CreateInstance);
  RegisterJournalListClass(u"JournalVillageGossipList", JournalVillageGossipList__CreateInstance);
}
DETIP_NATIVE(sub_8261ACA8, uiXuiIngameJournalVillageGossipRegisterClasses);

// ---------------------------------------------------------------------------------------------------------------------
// JournalVillageGossipList.

// JournalVillageGossipList::GetObjectFromHandle(handle): the list object of a handle.
JournalVillageGossipList_s* JournalVillageGossipList__GetObjectFromHandle(uiXuiHandle handle) {
  return JournalObjectOf<JournalVillageGossipList_s>(handle);
}
DETIP_NATIVE(sub_8261A108, JournalVillageGossipList__GetObjectFromHandle);

// JournalVillageGossipList::CreateInstance(handle, out): a new gossip list with its new entry visual's name and an
// empty conversation list growing by ten. S_OK, or E_OUTOFMEMORY.
int32_t JournalVillageGossipList__CreateInstance(uiXuiHandle object, void** out) {
  JournalVillageGossipList_s* list = NewSceneInstance<JournalVillageGossipList_s>(out);
  if (list == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClassList_c__XuiClassList_c(&list->hyper.list);
  list->hyper.selectionChanged = nullptr;
  list->hyper.entryName[0] = 0;
  list->hyper.tickWhileTransitioning = 0;
  list->hyper.list.vtable = &JournalVillageGossipListGetFuncs()->list;
  libcmt::wcsncpy_s(list->hyper.entryName, kHyperListEntryNameChars, u"NEW_journal_gossip_entry", 31);  // 0x82155774
  list->count = 0;
  list->log = 0;
  ds::dsList2ConstructX(&list->conversations, sizeof(player::playerConversationsItem_s), static_cast<int32_t>(kInitialConversations), 0);
  return BindJournalInstance(&list->hyper.list.handle, list, object, out);
}
DETIP_NATIVE(sub_8261A180, JournalVillageGossipList__CreateInstance);

// JournalVillageGossipList::scalar_deleting_dtor(this, flags): the conversations freed, back to an XuiClassList_c with
// its item block freed, freed when the flags ask. Returns this.
JournalVillageGossipList_s* JournalVillageGossipList__scalar_deleting_dtor(JournalVillageGossipList_s* self, uint32_t flags) {
  self->hyper.list.vtable = &JournalVillageGossipListGetFuncs()->list;
  ds::dsList2Destruct(&self->conversations);
  ds::dsList_s* blocks = self->hyper.list.items;
  self->count = 0;
  self->hyper.list.vtable = XuiClassList_cGetFuncs();
  gl::glMemFree(blocks);
  self->hyper.list.items = nullptr;
  if ((flags & 1) != 0) {
    gl::glMemFree(self);
  }
  return self;
}
DETIP_NATIVE(sub_8261A960, JournalVillageGossipList__scalar_deleting_dtor);

// JournalVillageGossipList::UpdateConversations(this, conversations, log): the list refilled with up to 99 of the
// player's conversations (the pip lines for the log, else the speech bubble lines), newest first, each with its aid and
// talker tag (1 when missing), then inserted as items.
void JournalVillageGossipList__UpdateConversations(JournalVillageGossipList_s* self, const player::playerConversations_s* conversations, int32_t log) {
  const ds::dsList2_s* source = log != 0 ? &conversations->pipItems : &conversations->speechbubbleItems;
  self->log = log;
  int32_t count = source->listSize;
  self->count = count;
  if (count < 0) {
    count = 0;
  } else if (count > static_cast<int32_t>(kMaxConversations)) {
    count = static_cast<int32_t>(kMaxConversations);
  }
  self->count = count;
  for (int32_t index = count - 1; index >= 0; --index) {
    player::playerConversationsItem_s* entry = static_cast<player::playerConversationsItem_s*>(ds::dsList2Insert(&self->conversations));
    entry->loctextId[0] = 0;
    const ds::dsList2_s* from = log != 0 ? &conversations->pipItems : &conversations->speechbubbleItems;
    const uint32_t at = static_cast<uint32_t>(index);
    if (from->listSize > at) {
      libcmt::strncpy_s(entry->loctextId, kConversationAidSize, ConversationAt(from, at)->loctextId, kConversationAidSize - 1);
    }
    int32_t talker = 1;
    if (from->listSize > at) {
      talker = ConversationAt(from, at)->talkerTag;
    }
    entry->talkerTag = talker;
  }
  if (self->count > 0) {
    self->hyper.list.inserting = 1;
    XuiListInsertItems(self->hyper.list.handle, 0, self->count);
    self->hyper.list.inserting = 0;
  }
}
DETIP_NATIVE(sub_8261A9D0, JournalVillageGossipList__UpdateConversations);

// JournalVillageGossipList::_MeInitHyperListUnit(this, unit, item, index): the conversation's text as html (the log's
// summary, or its pip line when the summary is empty; the gossip's speech line), the talker's image, and the unit a tag
// link of the talker. Returns 1.
uint32_t JournalVillageGossipList___MeInitHyperListUnit(JournalVillageGossipList_s* self, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t index) {
  uint8_t image[16] = {};
  player::playerConversationsItem_s* conversation = ConversationAt(&self->conversations, index);
  const char16_t* text = nullptr;
  if (self->log != 0) {
    text = uiXuiIngameAlertTrapTriggeredFormArgList(conversation->loctextId, "pip", "summary", nullptr);  // 0x8213031C, 0x82130314
    if (text == nullptr || text[0] == 0) {
      text = uiXuiIngameAlertTrapTriggeredFormArgList(conversation->loctextId, "pip", "0", nullptr);  // 0x82119BDC
    }
  } else {
    text = uiLocTextGetText(conversation->loctextId, "speech", "0");  // 0x82131A94
  }
  uiXuiHtmlText_s* html = uiXuiHtmlTextCreate();
  item->slots[0].text = html;
  uiTextExpandIconTokens(html, text, 0, 0, 8, 0);
  uiGameGetImageFromTag(conversation->talkerTag, image);
  uiXuiClassListItemSetImage(item, 0, image);
  unit->data.pointer = conversation;
  JournalSetUnitLink(unit, kLinkTag, conversation->talkerTag, 1);
  return 1;
}
DETIP_NATIVE(sub_8261AB68, JournalVillageGossipList___MeInitHyperListUnit);

// playerConversationsItem_Serialise(stream, item): the item: its loc text aid (a member structure of node 1001), then
// its talker tag. Returns 1.
int32_t PlayerConversationsItem_Serialise(serialise::serialiseStream_s* stream, player::playerConversationsItem_s* item) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(player::playerConversationsItem_s));
  const auto aid = [&] {
    if (serialiseStreamRW_BeginStructureX(stream, item->loctextId, "loctextId", kNodeAidText, 1) == 0) {
      return false;
    }
    audio::assetIdText_Serialise(stream, item->loctextId);
    return serialiseStreamRW_EndStructureX2(stream) != 0;
  };
  if (!aid()) {
    serialiseStreamRW_Failed(stream, item->loctextId, kConversationAidSize);
  }
  RWTagLeaveSuccess(stream, &item->talkerTag, "talkerTag");
  return 1;
}
DETIP_NATIVE(sub_8261ADD8, PlayerConversationsItem_Serialise);

}  // namespace detip::native::ui
