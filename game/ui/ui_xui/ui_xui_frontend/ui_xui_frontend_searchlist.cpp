// ui_xui_frontend_searchlist, native: FrontendSearchList (scene 111), the front end's live session search with its
// result list class FrontendSearchListItems, the search options scene (SearchOptions, scene 110), and, by the link's
// order, the journal's player photos page (JournalPlayerPhotos, scene 68): its list class, its init, press, navigation,
// destroy and tick (the photos read one at a time into the page's four slots, a photo saved through the photo view).

#include <algorithm>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/app/app_main_file_types.h"
#include "game/cursor/cursor.h"
#include "game/db/db.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_frontend_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_signpost/entity_avatar_pinata_signpost.h"
#include "game/fs/fs.h"
#include "game/fs/fs_game/fs_game_types.h"
#include "game/game_live/game_live_search_result.h"
#include "game/garden/garden.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/player/player.h"
#include "game/player/player_types.h"
#include "game/render/render_photo.h"
#include "game/scene/scene_access.h"
#include "game/scene/scene_pinata.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_shop.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_lists.h"
#include "game/ui/ui_xui/ui_xui_frontend/ui_xui_frontend_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_awards.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_contents.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_leaderboardmenu.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_pages_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_playerlog.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_playerstatus.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_partymap.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_partymap_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_pip_types.h"
#include "game/ui/ui_xui/ui_xui_system.h"

namespace detip::native::ui {

// ---------------------------------------------------------------------------------------------------------------------
// FrontendSearchList, FrontendSearchListItems and SearchOptions
// ---------------------------------------------------------------------------------------------------------------------

namespace {

constexpr uint32_t kSceneSearchList = 111;
constexpr uint32_t kSceneSearchOptions = 110;
constexpr const char16_t* kEntrySearch = u"frontend_search_list_entry";  // 0x8214C4D8
constexpr uint32_t kEntryGrow = 10;              // the result indices' list grows 10 at a time
constexpr uint64_t kNoGardenValue = 9999999;     // the search's top garden value (lis 152, ori 38527)
constexpr int32_t kSearchFinished = 2;           // the live search's state once its results are in

// The System Link search's game mode context.
constexpr uint32_t kContextGameMode = 0x800B;

// The QoS probe's types: probe the sessions found, or none.
constexpr uint32_t kQosProbe = 3;
constexpr uint32_t kQosNone = 0;

constexpr int32_t kControlModeDemo = 26;   // the front end control's mode in which search does nothing
constexpr uint32_t kNotifySearch = 15;     // what the front end is told when the search options choose

constexpr uint32_t kVisitorCategory = 9;   // the title shown for the just for fun game's visiting player

constexpr const char16_t* kSearchHeadings[] = {u"spaces_heading", u"value_heading", u"level_heading", u"tag_heading", u"control_header"};  // 0x8214C408 to 0x8214BED4
constexpr const char16_t* kOptionsHeadings[] = {u"heading", u"currenttitle_heading", u"gardenertitle_heading", u"gardenvalue_heading"};  // 0x8214C788 to 0x8214C7F0

uiXuiClassStatics_s g_searchListClass;       // FrontendSearchList's class and its XuiScene base (0x83D1F8E8, 0x83D1F8E4)
uiXuiClassStatics_s g_searchListItemsClass;  // FrontendSearchListItems's and its XuiList base (0x83D1F8F0, 0x83D1F8EC)

uiXuiScene_s* SceneOf(uiFrontendSearchList_s* self) {
  return &self->base.scene;
}

uiXuiScene_s* SceneOf(uiSearchOptions_s* self) {
  return &self->base.scene;
}

void Ability(uiFrontendSearchList_s* self, uint32_t ability, uint32_t on) {
  XuiClass_Scene_Pinata__ModifyAbility(&self->base, ability, on);
}

// The choice callback told, when there is one.
void Choose(uiFrontendSearchList_s* self, uint32_t kind, uint32_t item) {
  const uiFrontendChooseFunc choose = self->choose;
  if (choose != nullptr) {
    choose(self->chooseContext, kind, item);
  }
}

// The search options' callback told, when there is one.
void OptionsAnswer(uiSearchOptions_s* self, uint32_t kind, uint32_t category, uint32_t band) {
  const uiSearchOptionsFunc callback = self->callback;
  if (callback != nullptr) {
    callback(self->control, kind, category, band);
  }
}

// The scene's search list object.
uiFrontendSearchListItems_s* SearchListItems(uiFrontendSearchList_s* self) {
  return FrontendSearchListItems__GetObjectFromHandle(self->list);
}

// The live search's result index of an entry of the list.
uint32_t ResultIndex(const uiFrontendSearchListItems_s* list, uint32_t entry) {
  uint32_t index = 0;
  std::memcpy(&index, list->entries.base.get() + static_cast<int32_t>(list->entries.blockSize) * static_cast<int32_t>(entry), sizeof(index));
  return index;
}

// The node of the live search's results at `index` (null past the last).
live::liveSearchResultsUnit_s* ResultNode(int32_t index) {
  live::liveSearchResultsUnit_s* node = live::liveSearchResultsGetFirst();
  for (int32_t walk = 0; node != nullptr && walk != index; ++walk) {
    node = live::liveSearchResultsUnitGetNext(node);
  }
  return node;
}

// The list's result indices emptied (its count, top and size cleared, the block kept).
void ClearEntries(uiFrontendSearchListItems_s* list) {
  list->count = 0;
  list->entries.top = list->entries.base;
  list->entries.listSize = 0;
}

// The texture a scene renders to shown on or taken off the signpost that owns it.
void ShowSignpostTexture(uiXuiScene_s* scene) {
  entity::entityAvatarPinataSignpostShowTexture(reinterpret_cast<avatar::avatarInst_s*>(scene->owner.get()), scene->dbTexture.get());
}

void ReleaseSignpostTexture(uiXuiScene_s* scene) {
  entity::entityAvatarPinataSignpostReleaseTexture(reinterpret_cast<avatar::avatarInst_s*>(scene->owner.get()), scene->dbTexture.get());
}

live::liveQosInst_s* QosOf(uiFrontendSearchList_s* self) {
  return reinterpret_cast<live::liveQosInst_s*>(self->qos);
}

}  // namespace

// vtbl_FrontendSearchList (0x8214C570): XuiClass_Scene_Pinata's with the search list's init, destroy, tick, open show,
// closing and game message handler.
const uiXuiSceneFuncs_s* FrontendSearchListGetFuncs() {
  static const uiXuiSceneFuncs_s* const table = [] {
    uiXuiSceneFuncs_s* funcs = FrontendNewFuncs<uiXuiSceneFuncs_s>();
    funcs->onInit = +[](uiXuiScene_s* scene, void* init) { return FrontendSearchList__OnInit(SceneAs<uiFrontendSearchList_s>(scene), static_cast<const uiFrontendSearchListInit_s*>(init)); };
    funcs->onDestroy = +[](uiXuiScene_s* scene) { FrontendSearchList__OnDestroy(SceneAs<uiFrontendSearchList_s>(scene)); };
    funcs->onTick = +[](uiXuiScene_s* scene, float seconds) { FrontendSearchList__OnTick(SceneAs<uiFrontendSearchList_s>(scene), seconds); };
    funcs->onOpenStart = +[](uiXuiScene_s* scene) { FrontendSearchList__OnOpenShow(SceneAs<uiXuiScenePinata_s>(scene)); };
    funcs->onCloseStart = +[](uiXuiScene_s* scene, [[maybe_unused]] uint32_t back) { FrontendSearchList__OnClosing(SceneAs<uiFrontendSearchList_s>(scene)); };
    funcs->gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { FrontendSearchList__GameMessageHandler(SceneAs<uiFrontendSearchList_s>(scene), msg); };
    return funcs;
  }();
  return table;
}

// vtbl_FrontendSearchListItems (0x8214C510): the hyper list's with the journal lists' message map, its own deleting
// destructor, the item count the party map's file defines and its unit filler.
const uiXuiHyperListFuncs_s* FrontendSearchListItemsGetFuncs() {
  static const uiXuiHyperListFuncs_s* const table = [] {
    uiXuiHyperListFuncs_s* funcs = New<uiXuiHyperListFuncs_s>();
    *funcs = *XuiClassPinataHyperList_cGetFuncs();
    funcs->list.impl.dispatchMessageMap = Ingame_Journal_LeaderboardMenu_List__DispatchMessageMap;
    funcs->list.deletingDestructor = FrontendSearchListItems__scalar_deleting_dtor;
    funcs->list.getItemCount = +[](void* self) { return static_cast<int32_t>(FrontendSearchListItems__GetItemCount(static_cast<uiFrontendSearchListItems_s*>(self))); };
    funcs->initHyperListUnit = +[](void* self, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t index) { return FrontendSearchListItems___MeInitHyperListUnit(static_cast<uiFrontendSearchListItems_s*>(self), unit, item, index); };
    return funcs;
  }();
  return table;
}

// The search options' vtable (0x8214C818): XuiClass_Scene_Pinata's with its message map, init, navigation and game
// message handler. Its open slot is a jump to XuiClass_Scene::OnOpenShow (PhotosVisioncard::OnOpenShow, 0x8262B040),
// which the pinata scene's table already holds.
const uiXuiSceneFuncs_s* SearchOptionsGetFuncs() {
  static const uiXuiSceneFuncs_s* const table = [] {
    uiXuiSceneFuncs_s* funcs = FrontendNewFuncs<uiXuiSceneFuncs_s>();
    funcs->impl.dispatchMessageMap = SearchOptions__DispatchMessageMap;
    funcs->onInit = +[](uiXuiScene_s* scene, void* init) { return SearchOptions__OnInit(SceneAs<uiSearchOptions_s>(scene), static_cast<const uiSearchOptionsInit_s*>(init)); };
    funcs->onControlNavigate = +[](uiXuiScene_s* scene, uiXuiHandle target, uiXuiHandle source) { return SearchOptions__OnControlNavigate(SceneAs<uiSearchOptions_s>(scene), target, source); };
    funcs->gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { SearchOptions__GameMessageHandler(SceneAs<uiSearchOptions_s>(scene), msg); };
    return funcs;
  }();
  return table;
}

// FrontendSearchListItems::GetObjectFromHandle(hObj): the search list object of the handle.
uiFrontendSearchListItems_s* FrontendSearchListItems__GetObjectFromHandle(uiXuiHandle handle) {
  return static_cast<uiFrontendSearchListItems_s*>(ObjectOfClass(handle, g_searchListItemsClass, u"FrontendSearchListItems", u"XuiList"));
}
DETIP_NATIVE(sub_825C84E8, FrontendSearchListItems__GetObjectFromHandle);

// FrontendSearchListItems::CreateInstance(hObj, out): a new search list with its entry visual and an empty list of
// result indices. kXuiOk, or kXuiOutOfMemory.
int32_t FrontendSearchListItems__CreateInstance(uiXuiHandle object, void** out) {
  uiFrontendSearchListItems_s* list = AllocInstance<uiFrontendSearchListItems_s>(out);
  if (list == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClassList_c__XuiClassList_c(&list->hyper.list);
  list->hyper.selectionChanged = nullptr;
  list->hyper.entryName[0] = 0;
  list->hyper.tickWhileTransitioning = 0;
  list->hyper.list.vtable = &FrontendSearchListItemsGetFuncs()->list;
  libcmt::wcsncpy_s(list->hyper.entryName, kHyperListEntryNameChars, kEntrySearch, kHyperListEntryNameChars - 1);
  list->count = 0;
  ds::dsList2ConstructX(&list->entries, static_cast<int32_t>(sizeof(uint32_t)), static_cast<int32_t>(kEntryGrow), 0);
  list->hyper.list.handle = object;
  *out = list;
  return kXuiOk;
}
DETIP_NATIVE(sub_825C8560, FrontendSearchListItems__CreateInstance);

// FrontendSearchList::CreateInstance(hObj, out): a new search list scene (scene 111), its elements cleared and the
// garden value range open. kXuiOk, or kXuiOutOfMemory.
int32_t FrontendSearchList__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiFrontendSearchList_s>(object, out, kSceneSearchList, FrontendSearchListGetFuncs(), [](uiFrontendSearchList_s* scene) {
    scene->list = 0;
    scene->progress = 0;
    scene->cursorButton = 0;
    scene->searching = 0;
    scene->valueMin = 0;
    scene->valueMax = kNoGardenValue;
  });
}
DETIP_NATIVE(sub_825C8610, FrontendSearchList__CreateInstance);

// FrontendSearchList::OnDestroy(this): an open search ended; the signpost texture taken off unless the search was open,
// the QoS probe released and the cursor deleted.
void FrontendSearchList__OnDestroy(uiFrontendSearchList_s* self) {
  if (self->searchOpen != 0) {
    live::liveSearchInstEnd();
  }
  if (SceneOf(self)->rendersToTexture != 0 && self->searchOpen == 0) {
    ReleaseSignpostTexture(SceneOf(self));
  }
  if (self->qosOpen != 0) {
    live::liveQosInstRelease(QosOf(self));
    self->qosOpen = 0;
  }
  libcmt::operator_delete(self->cursor.get());
  self->cursor = nullptr;
}
DETIP_NATIVE(sub_825C8828, FrontendSearchList__OnDestroy);

// FrontendSearchList::OnOpenShow(this) (name proposed; the options list's and the player status's open slot too): the
// scene's open show, and the texture it renders to shown on its owner signpost.
void FrontendSearchList__OnOpenShow(uiXuiScenePinata_s* self) {
  XuiClass_Scene__OnOpenShow(&self->scene);
  if (self->scene.rendersToTexture != 0) {
    ShowSignpostTexture(&self->scene);
  }
}
DETIP_NATIVE(sub_825C88B8, FrontendSearchList__OnOpenShow);

// FrontendSearchList::OnClosing(this): the focus it was given handed back and, while the search is open, the texture it
// renders to taken off its owner signpost.
void FrontendSearchList__OnClosing(uiFrontendSearchList_s* self) {
  uiXuiScene_s* scene = SceneOf(self);
  if (scene->takesFocus != 0 && scene->focusGiven != 0) {
    XuiFocusManager___MeRemoveHandle(scene->system->focusManager, scene->id);
    scene->focusGiven = 0;
  }
  if (scene->rendersToTexture != 0 && self->searchOpen != 0) {
    ReleaseSignpostTexture(scene);
  }
}
DETIP_NATIVE(sub_825C8900, FrontendSearchList__OnClosing);

// FrontendSearchList::OnTick(this, seconds): a finished live search switches a searching list to its results (mode 2);
// the cursor ticks.
void FrontendSearchList__OnTick(uiFrontendSearchList_s* self, float seconds) {
  if (self->searching == kSearchListModeSearching && live::liveSearchInstGetState() == kSearchFinished) {
    FrontendSearchList___MeUiXuiFrontendLiveSearchSetMode(self, kSearchListModeResults);
  }
  JournalCursor_s* cursor = self->cursor;
  if (cursor != nullptr) {
    JournalCursor__Tick(cursor, seconds);
  }
}
DETIP_NATIVE(sub_825C8980, FrontendSearchList__OnTick);

// FrontendSearchListItems::scalar_deleting_dtor(this, flags): its result indices destroyed, then the XuiClassList_c
// part (its items freed), and the list freed when bit 0 of flags is set. Returns this.
void* FrontendSearchListItems__scalar_deleting_dtor(void* self, uint32_t flags) {
  auto* list = static_cast<uiFrontendSearchListItems_s*>(self);
  list->hyper.list.vtable = &FrontendSearchListItemsGetFuncs()->list;
  ds::dsList2Destruct(&list->entries);
  ds::dsList_s* items = list->hyper.list.items;
  list->count = 0;
  list->hyper.list.vtable = XuiClassList_cGetFuncs();
  FreeInstance(items);
  list->hyper.list.items = nullptr;
  if ((flags & 1u) != 0) {
    FreeInstance(list);
  }
  return list;
}
DETIP_NATIVE(sub_825C9500, FrontendSearchListItems__scalar_deleting_dtor);

// FrontendSearchListItems::_MeInitHyperListUnit(this, unit, item, index): one plain link, shown, then the item shows the
// search result of entry `index`. The support function's answer.
uint32_t FrontendSearchListItems___MeInitHyperListUnit(uiFrontendSearchListItems_s* self, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t index) {
  uiXuiHyperListLink_s& link = unit->links[0];
  link.kind = 0;
  link.data = 1;
  link.shown = 1;
  link.gameId.key = 0xFF;
  link.gameId.id = 0;
  link.gameId.unknown_03 = 0;
  link.gameId.save = 0;
  unit->linkCount = std::max(unit->linkCount, 1u);
  const uint32_t result = ResultIndex(self, index);
  return support::supportPinataXUILiveInitNewFrontendSearchListItem(static_cast<int32_t>(result), reinterpret_cast<support::supportPinataSearchListItem_s*>(item));
}
DETIP_NATIVE(sub_825C9570, FrontendSearchListItems___MeInitHyperListUnit);

// FrontendSearchListItems::PopulateSessionList(this): the list's entries rebuilt from the live search results: a result
// whose session is open (its session word 0) gets an entry (its index), a closed one is released from the results.
// The number of entries.
uint32_t FrontendSearchListItems__PopulateSessionList(uiFrontendSearchListItems_s* self) {
  ds::dsList2_s* list = &self->entries;
  ClearEntries(self);
  int32_t* results = live::liveSearchResultsGetCount();
  int32_t count = *results;
  for (int32_t index = 0; index < count; ++index) {
    live::liveSearchResultsUnit_s* node = ResultNode(index);
    if (live::liveSearchResultGetJoinKind(live::liveSearchResultsUnitGetResult(node)) == 0) {
      ++self->count;
      if (list->top.get() == list->max.get()) {
        ds::meRealloc(list, list->allocSize);
      }
      uint8_t* top = list->top.get();
      const uint16_t blockSize = list->blockSize;
      list->listSize = static_cast<uint16_t>(list->listSize + 1);
      list->top = top + blockSize;
      const uint32_t entry = static_cast<uint32_t>(index);
      std::memcpy(top, &entry, sizeof(entry));
    } else {
      live::liveSearchResultsUnitRelease(node);
      --*results;
      --index;
      --count;
    }
  }
  return static_cast<uint32_t>(self->count);
}
DETIP_NATIVE(sub_825C95C8, FrontendSearchListItems__PopulateSessionList);

// uiXuiFrontendSearchListRegisterClasses(): the search list scene and its list class registered.
void uiXuiFrontendSearchListRegisterClasses() {
  static constexpr uiXuiClassRegistration_s kClasses[] = {
      {u"FrontendSearchList", u"XuiScene", FrontendSearchList__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_searchListClass},                     // 0x8214C3E0
      {u"FrontendSearchListItems", u"XuiList", FrontendSearchListItems__CreateInstance, JournalVillageGossipList__DestroyInstance, &g_searchListItemsClass},  // 0x8214C3B0
  };
  RegisterClasses(kClasses);
}
DETIP_NATIVE(sub_825C96C0, uiXuiFrontendSearchListRegisterClasses);

// SearchOptions::CreateInstance(hObj, out): a new search options scene (scene 110), its elements cleared. kXuiOk, or
// kXuiOutOfMemory.
int32_t SearchOptions__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiSearchOptions_s>(object, out, kSceneSearchOptions, SearchOptionsGetFuncs(), [](uiSearchOptions_s* scene) {
    scene->currentTitle = 0;
    scene->titleChooser = 0;
    scene->valueChooser = 0;
    scene->titleArrows[0] = 0;
    scene->titleArrows[1] = 0;
    scene->valueArrows[0] = 0;
    scene->valueArrows[1] = 0;
    scene->optionLeft = 0;
    scene->optionRight = 0;
    scene->searchButton = 0;
  });
}
DETIP_NATIVE(sub_825C9908, SearchOptions__CreateInstance);

// SearchOptions::DispatchMessageMap(this, msg): a notify whose action is 2 is taken (kXuiOk); the rest goes to the
// scene's map.
int32_t SearchOptions__DispatchMessageMap(void* self, uiXuiMessage_s* msg) {
  constexpr uint32_t kNotifySwallowed = 2;
  if (msg->id == kXmNotify && static_cast<const uiXuiNotify_s*>(msg->data.get())->action == kNotifySwallowed) {
    return kXuiOk;
  }
  return XuiClass_Scene__DispatchMessageMap(self, msg);
}
DETIP_NATIVE(sub_825C99A8, SearchOptions__DispatchMessageMap);

// FrontendSearchList::OnInit(this, init): unless the scene's +0x7C slot answers (it never does), the choice callback
// and search parameters kept, the search marked open, the headings set, the list, progress text and cursor button
// found, the list's selection callback set, the cursor made (lit, the button hidden, snapping to the first selection)
// and the search started (mode 1). Returns 1.
uint32_t FrontendSearchList__OnInit(uiFrontendSearchList_s* self, const uiFrontendSearchListInit_s* init) {
  uiXuiScene_s* scene = SceneOf(self);
  if (scene->vtable->slot7C(scene) != 0) {
    return 1;
  }
  self->choose = init->choose;
  self->chooseContext = init->context;
  self->searchType = init->searchType;
  self->searchParams[0] = init->params[0];
  self->searchParams[1] = init->params[1];
  self->searchOpen = 1;
  self->qosOpen = 0;
  self->chosen = 0;
  for (const char16_t* heading : kSearchHeadings) {
    XuiClass_Scene_Pinata__SetElementLocTextById(&self->base, heading, nullptr);
  }
  uiXuiElementGetChildById(scene->handle, u"list_sessions", &self->list);          // 0x8214C478
  uiXuiElementGetChildById(scene->handle, u"text_progress", &self->progress);      // 0x8214C494
  uiXuiElementGetChildById(scene->handle, u"button_Cursor", &self->cursorButton);  // 0x8214BEA4
  SearchListItems(self)->hyper.selectionChanged = FrontendSearchList_meSelectionChangeCallback;
  JournalCursor_s* cursor = JournalNewCursor(self->cursorButton, nullptr);
  self->cursor = cursor;
  // Retail quirk: without a cursor stage 1 writes its fields at guest addresses 16 and 64.
  cursor->lit = 1;
  cursor->wantedOpacity = 1.0f;
  XuiElementSetShow(self->cursorButton, 0);
  self->cursorSnap = 1;
  FrontendSearchList___MeUiXuiFrontendLiveSearchSetMode(self, kSearchListModeSearching);
  return 1;
}
DETIP_NATIVE(sub_825C86A8, FrontendSearchList__OnInit);

// FrontendSearchList::GameMessageHandler(this, msg): a press cancels (unless it was the first) and closes; the scene
// shown again allows a new choice; a pad message with its word set, the pads changing for the signed in user or a sign
// in change closes it (closed). Until a session is chosen the actions search again, choose the selected session, go
// back, cancel or show the selected host's gamer card, each answered. Then the pinata scene's handler.
void FrontendSearchList__GameMessageHandler(uiFrontendSearchList_s* self, obj::objMsg_s* msg) {
  switch (msg->id) {
    case kFrontendMsgPress:
      if (reinterpret_cast<const uiFrontendMsgPress_s*>(msg)->first == 0) {
        Choose(self, kFrontendChooseCancel, kFrontendNoItem);
      }
      XuiClass_Scene__Close(SceneOf(self));
      break;
    case kFrontendMsgShown:
      self->chosen = 0;
      break;
    case kFrontendMsgPad:
      if (reinterpret_cast<const uiFrontendMsgWord_s*>(msg)->value != 0) {
        Choose(self, kFrontendChooseClosed, kFrontendNoItem);
        XuiClass_Scene__Close(SceneOf(self));
      }
      break;
    case kFrontendMsgUserPads:
      if (FrontendUserInMask(reinterpret_cast<const uiFrontendMsgWord_s*>(msg)->value)) {
        Choose(self, kFrontendChooseClosed, kFrontendNoItem);
        XuiClass_Scene__Close(SceneOf(self));
      }
      break;
    case kFrontendMsgSignInA:
    case kFrontendMsgSignInB:
      Choose(self, kFrontendChooseClosed, kFrontendNoItem);
      XuiClass_Scene__Close(SceneOf(self));
      break;
    case kFrontendMsgAction: {
      if (self->chosen != 0) {
        break;
      }
      const uint32_t action = FrontendActionOf(msg);
      if (action == kFrontendActionSearchAgain) {
        FrontendSearchList___MeUiXuiFrontendLiveSearchSetMode(self, kSearchListModeSearching);
      } else if (action == kFrontendActionSelect) {
        uiFrontendSearchListItems_s* list = SearchListItems(self);
        const uint32_t selection = static_cast<uint32_t>(XuiContainerGetCurSel(list->hyper.list.handle));
        // The list's item count is asked and not used, as in stage 1.
        list->hyper.list.vtable->getItemCount(list);
        const uiFrontendChooseFunc choose = self->choose;
        if (choose != nullptr) {
          choose(self->chooseContext, kFrontendChooseItem, ResultIndex(list, selection));
        }
        self->chosen = 1;
      } else if (action == kFrontendActionBack) {
        Choose(self, kFrontendChooseBack, kFrontendNoItem);
        FrontendBackOrClose(SceneOf(self));
      } else if (action == kFrontendActionExit) {
        Choose(self, kFrontendChooseCancel, kFrontendNoItem);
        XuiClass_Scene__Close(SceneOf(self));
      } else if (action == kFrontendActionGamerCard) {
        uiFrontendSearchListItems_s* list = SearchListItems(self);
        const int32_t selection = XuiContainerGetCurSel(list->hyper.list.handle);
        // Retail quirk: past the last result the node is null and stage 1 reads its result through guest address 8;
        // natively the accessors are handed null the same way.
        const live::liveSearchResultsUnit_s* node = ResultNode(selection);
        platform::online::ShowGamerCardUI(uiSystemInstGetUserIndex(), live::liveSearchResultGetXuid(live::liveSearchResultsUnitGetResult(node)));
      } else {
        break;
      }
      FrontendAnswerAction(msg);
      break;
    }
    default:
      break;
  }
  XuiClass_Scene_Pinata__GameMessageHandler(&self->base, msg);
}
DETIP_NATIVE(sub_825C89F0, FrontendSearchList__GameMessageHandler);

// FrontendSearchList::_MeUiXuiFrontendLiveSearchSetMode(this, mode): leaving mode 2 releases the QoS probe. Mode 1
// starts the search (a custom Live search, or System Link in its game mode), empties the list and shows "searching";
// mode 2 fills the list with the open sessions found (probing them, the gamer card offered for Live) or shows "no
// results", then allows searching again, going back, leaving and the probe.
void FrontendSearchList___MeUiXuiFrontendLiveSearchSetMode(uiFrontendSearchList_s* self, int32_t mode) {
  const int32_t old = self->searching;
  if (old == mode) {
    return;
  }
  if (old == kSearchListModeResults) {
    live::liveQosInstRelease(QosOf(self));
    self->qosOpen = 0;
    Ability(self, kFrontendActionQos, 0);
  }
  self->searching = mode;
  if (mode == kSearchListModeSearching) {
    const uint32_t params[kSearchListParams] = {self->searchParams[0], self->searchParams[1]};
    const uint32_t type = self->searchType;
    live::liveSearchInstEnd();
    if (type == kSearchListLive) {
      game::gameLiveMainBeginCustomSearch(params);
    } else if (type == kSearchListSystemLink) {
      // Any game mode, then the System Link search.
      game::gameLiveSearchSetContext(0, kContextGameMode, 0);
      live::liveSearchInstSystemLinkStart();
    }
    uiFrontendSearchListItems_s* list = SearchListItems(self);
    const int32_t count = static_cast<int32_t>(list->hyper.list.items->listSize);
    if (count > 0) {
      XuiListDeleteItems(list->hyper.list.handle, 0, count);
    }
    ClearEntries(list);
    Ability(self, kFrontendActionSelect, 0);
    Ability(self, kFrontendActionSearchAgain, 0);
    Ability(self, kFrontendActionBack, 0);
    Ability(self, kFrontendActionGamerCard, 0);
    Ability(self, kFrontendActionExit, 0);
    XuiClass_Scene_Pinata__SetElementLocTextControl(&self->base, &self->progress, "progress_searching");  // 0x8214C4B0
    XuiElementSetShow(self->progress, 1);
    XuiElementSetShow(self->cursorButton, 0);
    self->cursorSnap = 1;
    return;
  }
  if (mode != kSearchListModeResults) {
    return;
  }
  uiFrontendSearchListItems_s* list = SearchListItems(self);
  // Stage 1 passes PopulateSessionList a second argument of 0, which it does not read.
  const uint32_t sessions = FrontendSearchListItems__PopulateSessionList(list);
  if (sessions != 0) {
    list->hyper.list.inserting = 1;
    XuiListInsertItems(list->hyper.list.handle, 0, static_cast<int32_t>(sessions));
    list->hyper.list.inserting = 0;
    XuiContainerSetCurSel(list->hyper.list.handle, 0);
    uiXuiElementSetFocus(list->hyper.list.handle, SceneOf(self)->user);
    Ability(self, kFrontendActionSelect, 1);
    Ability(self, kFrontendActionGamerCard, self->searchType == kSearchListLive ? 1u : 0u);
    XuiElementSetShow(self->progress, 0);
    live::liveQosInstInit(QosOf(self), kQosProbe, 0, nullptr, nullptr, nullptr);
    self->qosOpen = 1;
  } else {
    Ability(self, kFrontendActionSelect, 0);
    Ability(self, kFrontendActionGamerCard, 0);
    live::liveQosInstInit(QosOf(self), kQosNone, 0, nullptr, nullptr, nullptr);
    self->qosOpen = 1;
    XuiClass_Scene_Pinata__SetElementLocTextControl(&self->base, &self->progress, "progress_noresults");  // 0x8214C4C4
  }
  Ability(self, kFrontendActionSearchAgain, 1);
  Ability(self, kFrontendActionBack, 1);
  Ability(self, kFrontendActionExit, 1);
  Ability(self, kFrontendActionQos, 1);
}
DETIP_NATIVE(sub_825C9218, FrontendSearchList___MeUiXuiFrontendLiveSearchSetMode);

// FrontendSearchList_meSelectionChangeCallback(list, item, unit, position, width, height, rotation): the search scene
// the list sits in sends its cursor to the new selection (lit when the unit's selected link is shown and leads
// somewhere, snapping the first time) and shows it.
void FrontendSearchList_meSelectionChangeCallback(uiXuiHandle list, [[maybe_unused]] uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation) {
  uiXuiHandle parent = 0;
  uiXuiElementGetParent(list, &parent);
  auto* scene = static_cast<uiFrontendSearchList_s*>(ObjectOfClass(parent, g_searchListClass, u"FrontendSearchList", u"XuiScene"));
  const uiXuiHyperListLink_s& link = unit->links[unit->selected];
  const uint32_t lit = link.shown != 0 && link.kind != 0 ? 1u : 0u;
  JournalCursor_s* cursor = scene->cursor;
  if (cursor == nullptr) {
    return;
  }
  JournalCursor__SetWanted(cursor, 0, 1, position, width, height, rotation, 1.0f, lit, scene->cursorSnap, 1);
  XuiElementSetShow(scene->cursorButton, 1);
  scene->cursorSnap = 0;
}
DETIP_NATIVE(sub_825C97F0, FrontendSearchList_meSelectionChangeCallback);

// SearchOptions::OnInit(this, init): the callback and control kept, the choosers, arrows, navigation and search button
// found, the headings and the button's text set (searching not allowed yet), the current player's title shown (the top
// title for the just for fun game's visiting player), and both choosers set to "any". Returns 1.
uint32_t SearchOptions__OnInit(uiSearchOptions_s* self, const uiSearchOptionsInit_s* init) {
  self->callback = init->callback;
  self->control = init->control;
  const uiXuiHandle handle = SceneOf(self)->handle;
  uiXuiElementGetChildById(handle, u"currenttitle_text", &self->currentTitle);       // 0x8214C628
  uiXuiElementGetChildById(handle, u"gardenertitle_option", &self->titleChooser);    // 0x8214C64C
  uiXuiElementGetChildById(handle, u"gardenvalue_option", &self->valueChooser);      // 0x8214C678
  uiXuiElementGetChildById(handle, u"gardenertitle_left", &self->titleArrows[0]);    // 0x8214C6A0
  uiXuiElementGetChildById(handle, u"gardenertitle_right", &self->titleArrows[1]);   // 0x8214C6C8
  uiXuiElementGetChildById(handle, u"gardenvalue_left", &self->valueArrows[0]);      // 0x8214C6F0
  uiXuiElementGetChildById(handle, u"gardenvalue_right", &self->valueArrows[1]);     // 0x8214C714
  uiXuiElementGetChildById(handle, u"option_left", &self->optionLeft);               // 0x8214C738
  uiXuiElementGetChildById(handle, u"option_right", &self->optionRight);             // 0x8214C750
  uiXuiElementGetChildById(handle, u"search_button", &self->searchButton);           // 0x8214C76C
  for (const char16_t* heading : kOptionsHeadings) {
    XuiClass_Scene_Pinata__SetElementLocTextById(&self->base, heading, nullptr);
  }
  char16_t* text = uiTextBuffer();
  XuiClass_Scene_Pinata__GetTextForElement(&self->base, text, kUiTextBufferSize, &self->searchButton, nullptr);
  uiSetText(self->searchButton, text);
  XuiClass_Scene_Pinata__ModifyAbility(&self->base, kFrontendActionSelect, 0);
  text[0] = 0;
  const player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  const bool visiting = player::playerInstGetJustForFunFlag() != 0 && player::playerInstGetTutorialPlayer() == player;
  player::playerTitleGetTextForCategory(visiting ? kVisitorCategory : player->category, text, kUiTextBufferSize);
  XuiTextElementSetText(&self->currentTitle, text);
  self->titleCategory = 0;
  XuiClass_Scene_Pinata__SetElementLocTextControl(&self->base, &self->titleChooser, nullptr);
  FrontendOptionsListItems___MeInitGardenValueListItem(self, 0);
  return 1;
}
DETIP_NATIVE(sub_825C99D0, SearchOptions__OnInit);

// SearchOptions::GameMessageHandler(this, msg): a press cancels (unless it was the first) and closes; a pad message with
// its word set, the pads changing for the signed in user or a sign in change closes (closed). Search (outside the
// front end's demo mode) answers the chosen title and value band and tells the front end, back goes back (or closes)
// and exit cancels and closes, each answered. Then the pinata scene's handler.
void SearchOptions__GameMessageHandler(uiSearchOptions_s* self, obj::objMsg_s* msg) {
  switch (msg->id) {
    case kFrontendMsgPress:
      if (reinterpret_cast<const uiFrontendMsgPress_s*>(msg)->first == 0) {
        OptionsAnswer(self, kFrontendChooseCancel, 0, 0);
      }
      XuiClass_Scene__Close(SceneOf(self));
      break;
    case kFrontendMsgPad:
      if (reinterpret_cast<const uiFrontendMsgWord_s*>(msg)->value != 0) {
        OptionsAnswer(self, kFrontendChooseClosed, 0, 0);
        XuiClass_Scene__Close(SceneOf(self));
      }
      break;
    case kFrontendMsgUserPads:
      if (FrontendUserInMask(reinterpret_cast<const uiFrontendMsgWord_s*>(msg)->value)) {
        OptionsAnswer(self, kFrontendChooseClosed, 0, 0);
        XuiClass_Scene__Close(SceneOf(self));
      }
      break;
    case kFrontendMsgSignInA:
    case kFrontendMsgSignInB:
      OptionsAnswer(self, kFrontendChooseClosed, 0, 0);
      XuiClass_Scene__Close(SceneOf(self));
      break;
    case kFrontendMsgAction: {
      if (!FrontendHasAction(msg)) {
        break;
      }
      const uint32_t action = FrontendActionOf(msg);
      if (action == kFrontendActionSelect) {
        uiFrontendControl_s* control = self->control;
        if (control->mode == kControlModeDemo) {
          break;
        }
        const uiSearchOptionsFunc callback = self->callback;
        if (callback != nullptr) {
          callback(control, kFrontendChooseItem, static_cast<uint32_t>(self->titleCategory), static_cast<uint32_t>(self->valueBand));
        }
        entity::scenecontrol::entitySceneControlPinataFrontendNotify(self->control, SceneOf(self)->id, kNotifySearch);
      } else if (action == kFrontendActionBack) {
        OptionsAnswer(self, kFrontendChooseBack, 0, 0);
        FrontendBackOrClose(SceneOf(self));
      } else if (action == kFrontendActionExit) {
        OptionsAnswer(self, kFrontendChooseCancel, 0, 0);
        XuiClass_Scene__Close(SceneOf(self));
      } else {
        break;
      }
      FrontendAnswerAction(msg);
      break;
    }
    default:
      break;
  }
  XuiClass_Scene_Pinata__GameMessageHandler(&self->base, msg);
}
DETIP_NATIVE(sub_825C9C00, SearchOptions__GameMessageHandler);

// ---------------------------------------------------------------------------------------------------------------------
// JournalPlayerPhotos and JournalPlayerPhotosList
// ---------------------------------------------------------------------------------------------------------------------

namespace {

constexpr const char16_t* kEntryPlayerPhoto = u"NEW_journal_player_photo_entry";  // 0x8215502C
constexpr uint32_t kSceneOptions = 95;    // the scene the first photos page opens
constexpr uint32_t kScenePhotoView = 97;  // the photo view a save opens
constexpr uint32_t kNoHandle = 0xFFFFFFFFu;
constexpr uint32_t kPhotosPerPage = 4;
constexpr uint32_t kSlotMask = kPhotoSlots - 1;
constexpr uint32_t kCounterChars = 32;
constexpr const char16_t* kFormatPhotoCounter = u"%i/%i";  // 0x82154FFC
constexpr uint32_t kReadWidth = 256;       // the slot texture a page's photo is read into
constexpr uint32_t kReadHeight = 144;
constexpr uint32_t kPhotoUsedWord = 12;    // a photo copy's header word set when the slot holds a photo
constexpr uint32_t kViewPhoto = 0;         // the photo view's photo corner elements, by word from its +476 (the guest's 119)
constexpr uint32_t kAbilityGardenView = 194;
constexpr uint32_t kToolCamera = 7;        // the cursor's camera tool and its level
constexpr uint32_t kToolCameraLevel = 58;
constexpr uint32_t kTransitionClose = 4;   // the shown pip's transition played on its destroy, and its direction
constexpr uint32_t kTransitionBack = 2;

// The photos page's states (_MeSetState).
constexpr int32_t kStateIdle = 0;
constexpr int32_t kStateEnumerate = 1;
constexpr int32_t kStateShowPage = 2;
constexpr int32_t kStateNoPhotos = 3;
constexpr int32_t kStateTooMany = 4;
constexpr int32_t kStateBrowse = 5;
constexpr int32_t kStateSave = 6;
constexpr int32_t kStateSaving = 7;
constexpr int32_t kStateFailedToLoad = 8;
constexpr int32_t kStateClosing = 9;

// A photo's read request's state (its sub unit's mode) once read or failed, and its content's (the unit's) on a failure.
constexpr int32_t kRequestRead = 38;
constexpr int32_t kRequestFailed = 41;
constexpr int32_t kContentFailed = 29;

// The pending close a save leaves: 1 closes the journal for the camera tool, 2 just closes it.
constexpr int32_t kPendingCamera = 1;
constexpr int32_t kPendingClose = 2;

bool g_photosListLookedUp = false;
uiXuiClassStatics_s g_photosListClass;  // JournalPlayerPhotosList's class and its XuiList base (0x83D214BC, 0x83D214B8)

// The file unit (content) and sub unit (read request) a photo holds.
app::appMainFileUnit_s* ContentOf(uiJournalPhoto_s* photo) {
  return static_cast<app::appMainFileUnit_s*>(photo->content.get());
}

app::appMainFileSubUnit_s* RequestOf(uiJournalPhoto_s* photo) {
  return reinterpret_cast<app::appMainFileSubUnit_s*>(photo->request.get());
}

// A photo's content and read request let go: the content's users lowered (closed at 0), the request flagged for close.
void ReleasePhotoEntry(uiJournalPhoto_s* photo) {
  app::appMainFileUnit_s* content = ContentOf(photo);
  if (content != nullptr) {
    --content->counter;
    if (content->counter == 0) {
      content->flagForClose = 1;
    }
    photo->content = nullptr;
  }
  app::appMainFileSubUnit_s* request = RequestOf(photo);
  if (request != nullptr) {
    request->flagForClose = 1;
    photo->request = nullptr;
  }
}

// The photo at `index` of the photos.
uiJournalPhoto_s* PhotoAt(uint32_t index) {
  ds::dsList2_s* photos = uiJournalPhotosGetList();
  return reinterpret_cast<uiJournalPhoto_s*>(photos->base.get() + static_cast<int32_t>(photos->blockSize) * static_cast<int32_t>(index));
}

uint32_t PhotoCount() {
  return uiJournalPhotosGetList()->listSize;
}

// Whether a slot's photo copy holds a photo.
bool SlotHasPhoto(uint32_t slot) {
  int32_t used = 0;
  std::memcpy(&used, uiJournalPhotosGetCopy(slot)->header + kPhotoUsedWord, sizeof(used));
  return used != 0;
}

// The page list with the focus.
uiXuiHandle FocusedPage(const JournalPlayerPhotos_s* self) {
  return self->lists[self->currentList];
}

// A journal navigation button enabled or disabled, and shown or hidden with it.
void JournalButton(uiXuiHandle button, uint32_t on) {
  uiXuiControlSetEnable(button, on);
  XuiElementSetShow(button, on);
}

// The page's navigation off: its back and forward buttons disabled, the journal's two page buttons disabled and hidden.
void DisableNavigation(JournalPlayerPhotos_s* self) {
  uiXuiControlSetEnable(self->backButton, 0);
  uiXuiControlSetEnable(self->forwardButton, 0);
  JournalButton(self->page->navigation->prevButton, 0);
  JournalButton(self->page->navigation->nextButton, 0);
}

// The scene element of a scene id in the scene system's handle lists (the inlined XuiHandleManager_c::GetObj), 0 when
// it has none.
uiXuiHandle SceneOfId(JournalPlayerPhotos_s* self, uint32_t id) {
  uiXuiHandleList_s* list = self->base.scene.system->handleManager->lists[id >> 16];
  if (list == nullptr) {
    return 0;
  }
  const uiXuiHandleNode_s* node = uiXuiSystemHandleList_c__meGetNode(list, id);
  return node != nullptr ? node->object : 0u;
}

// A scene of an id destroyed (its transitions stopped first), when it is still there.
void DestroySceneById(JournalPlayerPhotos_s* self, uint32_t id) {
  const uiXuiHandle object = uiXuiHandleManagerGetObj(self->base.scene.system->handleManager, id);
  if (object != 0) {
    uiXuiSceneInterruptTransitions(object);
    uiXuiDestroyObject(object);
  }
}

// The last photos page closed: the photos emptied, the options scene it opened played back, the photos' buffer freed,
// the shared words and the device reservations cleared, and no page open.
void ClosePhotoScenes(JournalPlayerPhotos_s* self) {
  // Stage 1 inlines dsList2Destruct here.
  ds::dsList2Destruct(uiJournalPhotosGetList());
  uint32_t* options = uiJournalPhotosGetOptionsScene();
  if (*options != kNoHandle) {
    const uiXuiHandle scene = SceneOfId(self, *options);
    if (scene != 0) {
      uiXuiSceneInterruptTransitions(scene);
      uiXuiScenePlayBackFromTransition(scene);
    }
    *options = kNoHandle;
  }
  Ptr<void>* buffer = uiJournalPhotosGetBuffer();
  if (*buffer != nullptr) {
    gl::glMemFree(buffer->get());
    *buffer = nullptr;
  }
  *uiJournalPhotosGetFirstShown() = 0;
  *uiJournalPhotosGetBufferWord() = 0;
  Ptr<uiJournalDeviceReservation_s>* devices = uiJournalPhotosGetDevices();
  for (uint32_t i = 0; i < kPhotoDeviceReservations; ++i) {
    uiJournalDeviceReservation_s* reservation = devices[i];
    if (reservation != nullptr) {
      reservation->inUse = 0;
      reservation->device = 0;
      devices[i] = nullptr;
    }
  }
  *uiJournalPhotosGetOpenPage() = nullptr;
}

// The page became active or inactive: the navigation follows, both lists are locked or not, and the cursor lights
// (fully opaque) only while browsing a shown photo whose texture arrived.
void UpdateActive(JournalPlayerPhotos_s* self) {
  const int32_t active = self->page->focused;
  if (self->focused == active) {
    return;
  }
  self->focused = active;
  uint32_t cursorOn = static_cast<uint32_t>(active);
  JournalPlayerPhotos___MeUpdateNavigation(self, static_cast<uint32_t>(active));
  for (uint32_t page = 0; page < kJournalPhotosLists; ++page) {
    JournalPlayerPhotosList_s* list = JournalPlayerPhotosList__GetObjectFromHandle(self->lists[page]);
    list->list.hyper.list.locked = self->focused == 0 ? 1u : 0u;
    if (page != self->currentList || cursorOn == 0) {
      continue;
    }
    uiXuiListItem_s* item = XuiClassList_c__GetSelectedItem(&list->list.hyper.list);
    if (item == nullptr || PhotoCount() == 0) {
      cursorOn = 0;
      continue;
    }
    const uiXuiHyperListUnit_s* unit = uiXuiListItemGetHyperUnit(item);
    const uiXuiHyperListLink_s& link = unit->links[unit->selected];
    cursorOn = link.shown != 0 && link.kind != 0 ? 1u : 0u;
    const uint32_t first = list->list.first;
    const uint32_t selection = static_cast<uint32_t>(XuiContainerGetCurSel(list->list.hyper.list.handle));
    if (PhotoAt(selection + first)->read == 0) {
      cursorOn = 0;
    }
  }
  const int32_t on = cursorOn != 0 && self->state == kStateBrowse ? 1 : 0;
  JournalLightCursor(self->cursor, on);
}

// The read texture handed back (the journal page's own callback; the read's second argument is not used).
void OnSaveTexture(render::renderBuffer_s* texture, [[maybe_unused]] render::renderBuffer_s* target) {
  JournalPlayerPhotos_meOnSaveTexture(texture);
}

// A photo whose read finished: its content and request let go after its photo is copied into the slot, and the slot's
// photo read into the slot's texture (256 by 144), the photo now the one whose texture is read.
void StartTextureRead(JournalPlayerPhotos_s* self, uiJournalPhoto_s* photo, uint32_t index) {
  const uint32_t slot = index & kSlotMask;
  photo->unknown_13C = 0;
  photo->unknown_140 = 1;
  JournalPlayerPhotos___MeCopyPhoto(photo, slot);
  ReleasePhotoEntry(photo);
  self->savePhoto = photo;
  self->saveResult = &self->slotTextures[slot];
  uiJournalPhotoCopy_s* copy = uiJournalPhotosGetCopy(slot);
  // The read is handed the copy's second block and its size, as stage 1 passes them (support types the two parameters
  // as the out buffer and the header).
  support::supportPinataPhoto_meRequestRead(reinterpret_cast<Ptr<render::renderBuffer_s>*>(copy->second), reinterpret_cast<const void*>(static_cast<uintptr_t>(copy->secondSize)), kReadWidth, kReadHeight, OnSaveTexture);
  self->savePhoto->reading = 1;
  self->savePhoto->read = 0;
}

// A photo whose texture arrived: its list item remade with the texture as its image and its counter ("n/count") as its
// text, the item's unit kept.
void ShowArrivedPhoto(JournalPlayerPhotos_s* self, char16_t* counter, uiJournalPhoto_s* photo, uint32_t index) {
  photo->reading = 0;
  self->saveResult = nullptr;
  self->savePhoto = nullptr;
  const uint32_t slot = index & kSlotMask;
  const render::renderBuffer_s* texture = self->slotTextures[slot];
  if (texture == nullptr) {
    return;
  }
  const uint32_t page = slot >= kJournalPhotosPerList ? 1u : 0u;
  JournalPlayerPhotosList_s* list = JournalPlayerPhotosList__GetObjectFromHandle(self->lists[page]);
  ds::dsList_s* items = list->list.hyper.list.items;
  auto* item = reinterpret_cast<uiXuiListItem_s*>(items->base.get() + static_cast<int32_t>(index & 1) * static_cast<int32_t>(items->blockSize));
  const uint32_t unit = item->unknown_28;
  uiXuiClassListItemKill(item);
  auto* image = static_cast<uiXuiListImage_s*>(gl::glMemAllocCleared(static_cast<uint32_t>(sizeof(uiXuiListImage_s))));
  image->kind = kXuiListImageTexture;
  image->source.texture = render::renderBufferGetTextureId(texture);
  item->slots[0].image = image;
  gl::glStringUnicodePrintf(counter, kCounterChars, kFormatPhotoCounter, index + 1, PhotoCount());
  uiXuiClassListItemSetText(item, 0, counter);
  item->unknown_28 = unit;
}

// State 2: the page's four photos opened and read one at a time. The first being read (or opened just now) is worked
// on: a finished read starts its texture read, a failed one fails the page (state 8), an arrived texture is shown. With
// none left the focused list takes the focus and browsing starts (state 5).
void ShowPage(JournalPlayerPhotos_s* self) {
  char16_t counter[kCounterChars] = {};
  const uint32_t count = PhotoCount();
  uint32_t index = static_cast<uint32_t>(self->page->top);
  const uint32_t end = std::min(index + kPhotosPerPage, count);
  uiJournalPhoto_s* photo = nullptr;
  uint32_t found = 0;
  while (index != end) {
    uiJournalPhoto_s* candidate = PhotoAt(index);
    if (candidate->unknown_13C != 0 || candidate->reading != 0) {
      found = index;
      photo = candidate;
    } else if (candidate->unknown_140 == 0) {
      support::supportPinataPermissions_meOpenContent(reinterpret_cast<support::supportPinataPhotoFile_s*>(candidate));
      found = index;
      photo = candidate;
    }
    ++index;
    if (photo != nullptr) {
      break;
    }
  }
  if (photo == nullptr) {
    uiXuiElementSetFocus(FocusedPage(self), self->base.scene.user);
    XuiContainerSetCurSel(FocusedPage(self), 0);
    JournalPlayerPhotos___MeSetState(self, kStateBrowse);
    return;
  }
  if (photo->unknown_13C != 0) {
    const int32_t status = RequestOf(photo)->mode;
    if (status == kRequestRead) {
      StartTextureRead(self, photo, found);
    } else {
      // Retail quirk: a photo without content reads its state at guest address 952; natively it has not failed.
      const app::appMainFileUnit_s* content = ContentOf(photo);
      if ((content != nullptr && content->mode == kContentFailed) || status == kRequestFailed) {
        photo->unknown_13C = 0;
        photo->unknown_140 = 0;
        ReleasePhotoEntry(photo);
        self->failedPhoto = found;
        JournalPlayerPhotos___MeSetState(self, kStateFailedToLoad);
        return;
      }
    }
  }
  if (photo->reading != 0 && photo->read != 0) {
    ShowArrivedPhoto(self, counter, photo, found);
  }
  DisableNavigation(self);
}

// The selected photo's slot: two a page, the focused page's selection within it.
uint32_t SelectedSlot(JournalPlayerPhotos_s* self) {
  JournalPlayerPhotosList_s* list = JournalPlayerPhotosList__GetObjectFromHandle(FocusedPage(self));
  const uint32_t selection = static_cast<uint32_t>(XuiContainerGetCurSel(list->list.hyper.list.handle));
  return self->currentList * kJournalPhotosPerList + selection;
}

// State 6: once the save's texture arrived, the photo view (97) opens over the slot's photo copy; the save texture shows
// on the visioncard and the slot's texture on the view's row, or, without a photo copy, the visioncard is emptied and
// the view's large image shows the save texture; saving starts (state 7). Without a save texture browsing goes on.
void TakeSave(JournalPlayerPhotos_s* self) {
  const uint32_t slot = SelectedSlot(self);
  DisableNavigation(self);
  uiJournalPhoto_s* save = self->savePhoto;
  if (save->reading == 0 || save->read == 0) {
    return;
  }
  if (self->saveTexture == nullptr) {
    save->reading = 0;
    self->savePhoto = nullptr;
    self->saveResult = nullptr;
    JournalPlayerPhotos___MeSetState(self, kStateBrowse);
    return;
  }
  uiJournalPhotoCopy_s* copy = uiJournalPhotosGetCopy(slot);
  // The viewer's result is the slot to mark pending, and its upload's end shows the selected photo again. The copy's
  // header is the thumbnail layout the viewer uploads, and the photo being saved is the same save record the upload
  // calls a photo file.
  uiPhotosViewPhotoInit_s data = {};
  data.file = reinterpret_cast<support::supportPinataPhotoFile_s*>(save);
  data.closedContext = self;
  data.uploadedContext = self;
  data.row = static_cast<int32_t>(slot);
  data.uploadAllowed = 1;
  data.dataSize = copy->firstSize;
  data.dataSizeB = copy->secondSize;
  data.closed = +[](void* owner, uint32_t result) { JournalPlayerPhotos___MeSetPending(static_cast<JournalPlayerPhotos_s*>(owner), result); };
  data.uploaded = +[](void* owner) { JournalPlayerPhotos___MeShowSelectedPhoto(static_cast<JournalPlayerPhotos_s*>(owner)); };
  data.data = copy->first;
  data.photo = reinterpret_cast<support::supportPinataPhotoThumbnailLayout_s*>(copy->header);
  data.dataB = copy->second;
  self->pending = static_cast<int32_t>(uiXuiSystemOpenScene(self->base.scene.system, kScenePhotoView, &data, uiSystemInstGetUserIndex(), self, 0, kNoHandle, 0, 0, 0, 0));
  auto* saveDb = reinterpret_cast<db::dbTexture_s*>(self->saveDbTexture);
  db::dbTextureCreateDbTextureFromExistingD3DTexture(render::renderBufferGetTextureId(self->saveTexture), saveDb);
  if (SlotHasPhoto(slot)) {
    uiXuiScene_s* card = uiGetPhotosVisionCard();
    uiXuiSystemImageElementSetTexture(PhotosVisioncardGetImage(card), saveDb);
    uiSceneRenderToTexture(card);
    auto* slotDb = reinterpret_cast<db::dbTexture_s*>(self->slotDbTexture);
    db::dbTextureCreateDbTextureFromExistingD3DTexture(render::renderBufferGetTextureId(self->slotTextures[slot]), slotDb);
    PhotosViewPhoto__SetPhotoTextures(uiGetPhotosVisionCard()->dbTexture.get(), slotDb);
  } else {
    uiXuiScene_s* card = uiGetPhotosVisionCard();
    char16_t* text = uiTextBuffer();
    text[0] = 0;
    uiXuiImageElementSetImagePath(PhotosVisioncardGetImage(card), text);
    uiSceneRenderToTexture(card);
    uiXuiScene_s* view = uiJournalPhotosGetViewPhoto();
    const uiXuiHandle image = PhotosViewPhotoGetImage(view, static_cast<uint32_t>(*PhotosViewPhotoGetShown(view)) + kViewPhoto);
    uiXuiSystemImageElementSetTexture(image, saveDb);
    XuiElementSetShow(image, saveDb != nullptr ? 1u : 0u);
  }
  self->savePhoto->reading = 0;
  self->savePhoto = nullptr;
  self->saveResult = nullptr;
  JournalPlayerPhotos___MeSetState(self, kStateSaving);
}

// State 7: once the photo view closed, the visioncard emptied and the save's textures released; a pending close of the
// journal (1, the garden cursor's camera tool opened after it; or 2) closes it (state 9), else browsing goes on.
void FinishSave(JournalPlayerPhotos_s* self) {
  const uint32_t slot = SelectedSlot(self);
  DisableNavigation(self);
  if (self->pending != -1) {
    return;
  }
  uiXuiScene_s* card = uiGetPhotosVisionCard();
  char16_t* text = uiTextBuffer();
  text[0] = 0;
  uiXuiImageElementSetImagePath(PhotosVisioncardGetImage(card), text);
  uiSceneRenderToTexture(card);
  db::dbTextureReleaseDbTexture(reinterpret_cast<db::dbTexture_s*>(self->saveDbTexture));
  render::textureRelease(self->saveTexture);
  self->saveTexture = nullptr;
  if (SlotHasPhoto(slot)) {
    db::dbTextureReleaseDbTexture(reinterpret_cast<db::dbTexture_s*>(self->slotDbTexture));
  }
  const int32_t pending = static_cast<int32_t>(self->pendingSlot);
  if (pending != kPendingCamera && pending != kPendingClose) {
    JournalPlayerPhotos___MeSetState(self, kStateBrowse);
    return;
  }
  XuiClass_Scene_Pinata__ModifyAbility(&self->base, kAbilityGardenView, 0);
  uiSystemPinataCloseJournal(self->base.scene.system->scene, 1, 0);
  if (pending == kPendingCamera) {
    app::appScene_s* scene = garden::gardenMainGetTopMostGardenScene();
    if (scene != nullptr) {
      // Stage 1 adds 2280 to the pinata workspace's address and tests the sum; natively a scene without a pinata
      // workspace has no cursor.
      scene::scenePinata_s* pinata = app::appSceneGetPinata(scene);
      cursor::cursorInst_s* cursor = pinata != nullptr ? scene::scenePinataGetUiGameCursor(pinata, 0) : nullptr;
      if (cursor != nullptr) {
        cursor::cursorInstOpenToolEx(cursor, kToolCamera, kToolCameraLevel, 1, nullptr, 0);
      }
    }
  }
  JournalPlayerPhotos___MeSetState(self, kStateClosing);
}

// State 8: once no pip is shown, a page that still has photos to show shows again (state 2); with every photo gone
// there are no photos (state 3), else the journal goes back with the page's first photo kept (state 9).
void FailedToLoad(JournalPlayerPhotos_s* self) {
  DisableNavigation(self);
  if (self->shown != -1) {
    return;
  }
  const uint32_t first = static_cast<uint32_t>(self->page->top);
  const uint32_t count = PhotoCount();
  if (first != count) {
    JournalPlayerPhotos___MeSetState(self, kStateShowPage);
    return;
  }
  if (count == 0) {
    JournalPlayerPhotos___MeSetState(self, kStateNoPhotos);
    return;
  }
  *uiJournalPhotosGetFirstShown() = first;
  support::supportPinataMsg_Send_JournalNavigateBack(0, 0);
  JournalPlayerPhotos___MeSetState(self, kStateClosing);
}

}  // namespace

// The player photo list's vtable (0x82155110): the hyper list's with the journal lists' message map, the contents list's
// deleting destructor, the award list's item count (all folded by the link) and the journal's unit filler.
const uiXuiHyperListFuncs_s* JournalPlayerPhotosListGetFuncs() {
  static const uiXuiHyperListFuncs_s* const table = [] {
    uiXuiHyperListFuncs_s* funcs = New<uiXuiHyperListFuncs_s>();
    *funcs = *XuiClassPinataHyperList_cGetFuncs();
    funcs->list.impl.dispatchMessageMap = Ingame_Journal_LeaderboardMenu_List__DispatchMessageMap;
    funcs->list.deletingDestructor = JournalContents__ListScalarDeletingDestructor;
    funcs->list.getItemCount = AwardList__GetItemCount;
    funcs->initHyperListUnit = +[](void* self, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t index) { return JournalPlayerPhotosList___MeInitHyperListUnit(static_cast<JournalPlayerPhotosList_s*>(self), unit, item, index); };
    return funcs;
  }();
  return table;
}

// JournalPlayerPhotosList::GetObjectFromHandle(hObj): the photo list object of the handle.
JournalPlayerPhotosList_s* JournalPlayerPhotosList__GetObjectFromHandle(uiXuiHandle handle) {
  return JournalObjectOfClass<JournalPlayerPhotosList_s>(handle, g_photosListLookedUp, u"JournalPlayerPhotosList", u"XuiList");  // 0x82154FA0
}
DETIP_NATIVE(sub_82612AF0, JournalPlayerPhotosList__GetObjectFromHandle);

// JournalPlayerPhotosList::CreateInstance(hObj, out): a new player photo list with its entry visual and nothing to show.
// kXuiOk, or kXuiOutOfMemory.
int32_t JournalPlayerPhotosList__CreateInstance(uiXuiHandle object, void** out) {
  JournalPlayerPhotosList_s* list = AllocInstance<JournalPlayerPhotosList_s>(out);
  if (list == nullptr) {
    return kXuiOutOfMemory;
  }
  uiXuiHyperList_s* hyper = &list->list.hyper;
  XuiClassList_c__XuiClassList_c(&hyper->list);
  hyper->selectionChanged = nullptr;
  hyper->entryName[0] = 0;
  hyper->tickWhileTransitioning = 0;
  hyper->list.vtable = &JournalPlayerPhotosListGetFuncs()->list;
  libcmt::wcsncpy_s(hyper->entryName, kHyperListEntryNameChars, kEntryPlayerPhoto, kHyperListEntryNameChars - 1);
  list->list.entries = nullptr;
  list->list.first = 0;
  list->list.count = 0;
  hyper->list.handle = object;
  *out = list;
  return kXuiOk;
}
DETIP_NATIVE(sub_82612B68, JournalPlayerPhotosList__CreateInstance);

// JournalVillageGossipList::DestroyInstance(instance): the DestroyInstance every list class registers with: the
// instance deleted through its deleting destructor (the list vtable's +0x24). kXuiOk.
int32_t JournalVillageGossipList__DestroyInstance(void* instance) {
  if (instance != nullptr) {
    static_cast<uiXuiList_s*>(instance)->vtable->deletingDestructor(instance, 1);
  }
  return kXuiOk;
}
DETIP_NATIVE(sub_82612C08, JournalVillageGossipList__DestroyInstance);

// JournalPlayerPhotos_meSelectionChangeCallback(list, item, unit, position, width, height, rotation): the photos page
// the list sits in moves its cursor (the unlocked images page's selection change, whose fields the photos page shares).
void JournalPlayerPhotos_meSelectionChangeCallback(uiXuiHandle list, uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation) {
  uiXuiHandle parent = 0;
  uiXuiElementGetParent(list, &parent);
  JournalPlayerPhotos_s* photos = JournalPlayerPhotos__GetObjectFromHandle(parent);
  JournalUnlockedImages___MeSelectionChanged(reinterpret_cast<JournalUnlockedImages_s*>(photos), item, unit, position, width, height, rotation);
}
DETIP_NATIVE(sub_82613F20, JournalPlayerPhotos_meSelectionChangeCallback);

static_assert(offsetof(JournalPlayerPhotos_s, cursor) == offsetof(JournalUnlockedImages_s, cursor) && offsetof(JournalPlayerPhotos_s, focused) == offsetof(JournalUnlockedImages_s, focused));

// JournalPlayerPhotos::OnInit(this, init): the journal page and the empty slot's image kept and the page the open one,
// the page lists, cursor button, back and forward buttons and the "no photos" text found (its text set, hidden), the
// photos pages counted; the cursor made (lit while the page has the focus); the first photos page opens the options
// scene and enumerates the photos (state 1), the others build their page lists (state 2); the buttons start disabled
// and the page view is counted. Returns 1.
uint32_t JournalPlayerPhotos__OnInit(JournalPlayerPhotos_s* self, void* init) {
  const auto* pageInit = static_cast<const JournalPageInit_s*>(init);
  self->page = pageInit->page;
  *uiJournalPhotosGetOpenPage() = self;
  std::memcpy(uiJournalPhotosGetEmptyImageForWrite(), pageInit->defaultImage, sizeof(pageInit->defaultImage));
  const uiXuiHandle handle = self->base.scene.handle;
  uiXuiElementGetChildById(handle, u"list_Entries1", &self->lists[0]);       // 0x821536C4
  uiXuiElementGetChildById(handle, u"list_Entries2", &self->lists[1]);       // 0x82153B00
  uiXuiElementGetChildById(handle, u"button_Cursor", &self->cursorButton);   // 0x8214BEA4
  uiXuiElementGetChildById(handle, u"backButton", &self->backButton);        // 0x82153520
  uiXuiElementGetChildById(handle, u"forwardButton", &self->forwardButton);  // 0x82153538
  uiXuiElementGetChildById(handle, u"noPhotosLabel", &self->noPhotosText);   // 0x82154FD0
  char16_t* text = uiTextBuffer();
  XuiClass_Scene_Pinata__GetTextForElement(&self->base, text, kUiTextBufferSize, &self->noPhotosText, "noPhotosLabel");  // 0x82154FEC
  uiSetText(self->noPhotosText, text);
  XuiElementSetShow(self->noPhotosText, 0);
  int32_t* open = uiJournalPhotosGetOpen();
  ++*open;
  JournalPage_s* page = self->page;
  self->focused = page->focused;
  self->currentList = page->second != 0 ? 1u : 0u;
  JournalCursor_s* cursor = JournalNewCursor(self->cursorButton, JournalPageCursorData(self->page));
  const int32_t focused = self->focused;
  self->cursor = cursor;
  // Retail quirk: without a cursor stage 1 writes its fields at guest addresses 16 and 64.
  JournalLightCursor(cursor, focused);
  int32_t state = kStateShowPage;
  if (*uiJournalPhotosGetOpen() == 1) {
    *uiJournalPhotosGetOptionsScene() = uiXuiSystemOpenScene(self->base.scene.system, kSceneOptions, nullptr, uiSystemInstGetUserIndex(), nullptr, 0, kNoHandle, 0, 0, 1, 0);
    state = kStateEnumerate;
  } else {
    JournalPlayerPhotos___MeInitPageLists(self);
  }
  JournalPlayerPhotos___MeSetState(self, state);
  uiXuiControlSetEnable(self->backButton, 0);
  uiXuiControlSetEnable(self->forwardButton, 0);
  JournalButton(self->page->navigation->prevButton, 0);
  JournalButton(self->page->navigation->nextButton, 0);
  JournalCountPageView();
  return 1;
}
DETIP_NATIVE(sub_82612C48, JournalPlayerPhotos__OnInit);

// JournalPlayerPhotos::OnPressing(this, hObj, key): on a page with the focus the shoulder keys are not taken (0); back on
// the left list turns the journal back and forward on the right list turns it on (0); otherwise back or forward moves
// the focus to the other list (its selection kept within its items) and the navigation follows, the selection change
// told (1). Any other control is not taken (0).
uint32_t JournalPlayerPhotos__OnPressing(JournalPlayerPhotos_s* self, uiXuiHandle control, uint32_t key) {
  if (self->focused == 0) {
    return 1;
  }
  if (key >= kFrontendKeyShoulderLeft && key <= kFrontendKeyShoulderRight) {
    return 0;
  }
  const uint32_t page = self->currentList;
  if (control == self->backButton) {
    if (page == 0) {
      JournalNavigation__PressPrevButton(self->page->navigation);
      return 0;
    }
  } else if (control == self->forwardButton) {
    if (page == 1) {
      JournalNavigation__PressNextButton(self->page->navigation);
      return 0;
    }
  } else {
    return 0;
  }
  self->currentList = 1 - page;
  uiXuiElementSetFocus(FocusedPage(self), self->base.scene.user);
  JournalPlayerPhotos___MeUpdateNavigation(self, 1);
  if (self->selection >= 0) {
    const int32_t last = CXuiList__GetItemCount(FocusedPage(self)) - 1;
    int32_t selection = self->selection;
    if (selection < 0) {
      selection = 0;
    } else if (selection > last) {
      selection = last;
    }
    XuiContainerSetCurSel(FocusedPage(self), selection);
  }
  uint32_t handled = 0;
  const auto* funcs = reinterpret_cast<const JournalPageFuncs_s*>(self->base.scene.vtable.get());
  funcs->onNotifySelChanged(&self->base.scene, FocusedPage(self), 0, &handled);
  return 1;
}
DETIP_NATIVE(sub_82613DC0, JournalPlayerPhotos__OnPressing);

// JournalPlayerPhotos::_MeUpdateNavigation(this, enable): the journal's back button (and this page's back) usable from a
// page after the first or on the right list, its forward button (and this page's forward) while two pages follow or,
// on the left list, while the right list has photos; all off when not enabled or the page has no focus.
void JournalPlayerPhotos___MeUpdateNavigation(JournalPlayerPhotos_s* self, uint32_t enable) {
  if (enable == 0 || self->focused == 0) {
    DisableNavigation(self);
    return;
  }
  const uint32_t count = PhotoCount();
  JournalPage_s* page = self->page;
  const uint32_t back = page->top > 0 ? 1u : 0u;
  JournalButton(page->navigation->prevButton, back);
  uiXuiControlSetEnable(self->backButton, back != 0 || self->currentList == 1 ? 1u : 0u);
  JournalPage_s* pageNow = self->page;
  const uint32_t forward = static_cast<int32_t>(count - static_cast<uint32_t>(pageNow->top) - kPhotosPerPage) > 0 ? 1u : 0u;
  JournalButton(pageNow->navigation->nextButton, forward);
  const int32_t following = self->currentList == 0 ? static_cast<int32_t>(count - static_cast<uint32_t>(self->page->top) - kJournalPhotosPerList) : 0;
  uiXuiControlSetEnable(self->forwardButton, forward != 0 || following > 0 ? 1u : 0u);
}
DETIP_NATIVE(sub_82613F90, JournalPlayerPhotos___MeUpdateNavigation);

// JournalPlayerPhotos::OnDestroy(this): the cursor deleted, the menu's can dos restored, a pending photo view destroyed;
// the photos shown on the page let go and both page lists emptied; the textures released; the last photos page to go
// clears what the photo scenes share; the enumeration closed and freed; a pip shown plays its closing transition.
void JournalPlayerPhotos__OnDestroy(JournalPlayerPhotos_s* self) {
  libcmt::operator_delete(self->cursor.get());
  self->cursor = nullptr;
  uiGameSetDefaultInMenuCanDos();
  if (static_cast<uint32_t>(self->pending) != kNoHandle) {
    DestroySceneById(self, static_cast<uint32_t>(self->pending));
    self->pending = -1;
  }

  const uint32_t count = PhotoCount();
  const uint32_t first = JournalPlayerPhotosList__GetObjectFromHandle(self->lists[0])->list.first;
  const uint32_t end = std::min(first + kPhotosPerPage, count);
  for (uint32_t index = first; index < end; ++index) {
    uiJournalPhoto_s* photo = PhotoAt(index);
    ReleasePhotoEntry(photo);
    photo->unknown_13C = 0;
    photo->unknown_140 = 0;
  }

  // Retail quirk: the object is not cleared before each lookup, so a handle with no object reuses the last one (stage
  // 1's frame slot); natively a first handle without one skips its list.
  void* object = nullptr;
  for (uint32_t page = 0; page < kJournalPhotosLists; ++page) {
    EnsureClass(g_photosListClass, u"JournalPlayerPhotosList", u"XuiList");
    uiXuiObjectFromHandle(self->lists[page], &object);
    auto* list = static_cast<JournalPlayerPhotosList_s*>(object);
    if (list == nullptr) {
      continue;
    }
    const int32_t items = static_cast<int32_t>(list->list.hyper.list.items->listSize);
    if (items > 0) {
      XuiListDeleteItems(list->list.hyper.list.handle, 0, items);
    }
  }

  if (self->saveTexture != nullptr) {
    render::textureRelease(self->saveTexture);
    self->saveTexture = nullptr;
  }
  for (Ptr<render::renderBuffer_s>& texture : self->slotTextures) {
    if (texture != nullptr) {
      render::textureRelease(texture);
      texture = nullptr;
    }
  }
  int32_t* open = uiJournalPhotosGetOpen();
  --*open;
  if (*open == 0) {
    ClosePhotoScenes(self);
  }

  if (self->enumeration != nullptr) {
    // Stage 1 inlines fsGameEnumInstRelease here (the handle closed, the buffer and the enumerator freed).
    fs::fsGameEnumInstRelease(self->enumeration);
    self->enumeration = nullptr;
  }

  if (self->shown != -1) {
    const uiXuiHandle scene = SceneOfId(self, static_cast<uint32_t>(self->shown));
    if (scene != 0) {
      uiXuiSceneInterruptTransitions(scene);
      const uiXuiHandle element = uiXuiDynamicCast(scene, uiXuiSceneClass());
      if (element != 0) {
        uiXuiPlayTransitionOnScene(scene, element, kTransitionClose, kTransitionBack);
      }
    }
    self->shown = -1;
  }
}
DETIP_NATIVE(sub_82612F10, JournalPlayerPhotos__OnDestroy);

// JournalPlayerPhotos::OnTick(this, seconds): the page's focus followed, then the photos' state machine: enumerating
// the photos, showing a page (opening and reading its photos), browsing, saving a photo and closing after it, and a
// photo that failed to load; then the cursor ticks and the abilities are brought up to date. (Stage 1 returns the
// abilities' answer, which no caller reads.)
void JournalPlayerPhotos__OnTick(JournalPlayerPhotos_s* self, float seconds) {
  UpdateActive(self);
  switch (self->state) {
    case kStateIdle:
    case kStateClosing:
      DisableNavigation(self);
      break;
    case kStateEnumerate:
      DisableNavigation(self);
      fs::fsGameEnumInstTick(self->enumeration);
      if (self->enumeration->pending == 0) {
        JournalPlayerPhotos___MeSetState(self, kStateShowPage);
      }
      break;
    case kStateShowPage:
      ShowPage(self);
      break;
    case kStateTooMany:
      if (self->shown == -1) {
        JournalPlayerPhotos___MeSetState(self, kStateShowPage);
      }
      break;
    case kStateBrowse:
      JournalPlayerPhotos___MeUpdateNavigation(self, 1);
      break;
    case kStateSave:
      TakeSave(self);
      break;
    case kStateSaving:
      FinishSave(self);
      break;
    case kStateFailedToLoad:
      FailedToLoad(self);
      break;
    default:
      break;
  }
  JournalCursor__Tick(self->cursor, seconds);
  JournalPlayerPhotos___MeUpdateAbilities(self);
}
DETIP_NATIVE(sub_82613320, JournalPlayerPhotos__OnTick);

}  // namespace detip::native::ui
