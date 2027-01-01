// ui_xui_frontend_optionslist, native: FrontendOptionsList (scene 109), the front end's list of numbered options with a
// cursor over the selection, and its list class FrontendOptionsListItems; with the XDK's container top item helper and
// the search options' choosers and navigation, which the original links here.

#include <algorithm>
#include <cstdint>

#include "core/native.h"
#include "game/audio/audio.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/player/player.h"
#include "game/scene/scene_sfx.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_controls.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_lists.h"
#include "game/ui/ui_xui/ui_xui_frontend/ui_xui_frontend_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_awards.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_leaderboardmenu.h"
#include "game/ui/ui_xui/ui_xui_system.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kSceneId = 109;
constexpr const char16_t* kEntryVisual = u"frontend_options_list_entry";  // 0x8214BEF4
constexpr int32_t kDefaultItems = 4;      // the items of a list with numbers
constexpr uint32_t kIconSize = 8;         // uiTextExpandIconTokens's icon size

// The search options' choosers: the title categories (0 any, then 1 to 9) and the garden value bands (0 any, 1 to 4
// between two limits, 5 at least the top limit).
constexpr int32_t kTitleCategories = 10;
constexpr int32_t kValueBands = 6;
constexpr int32_t kTopValueBand = 5;
constexpr uint32_t kTopValueLimit = 3;   // the search values' word of the top limit
constexpr const char16_t* kFormatNumber = u"%d";     // 0x82119BF4
constexpr const char16_t* kFormatRange = u"%d - %d";  // 0x82137800
constexpr const char16_t* kFormatAtLeast = u"%d+";   // 0x82137810
constexpr const char* kChangeSound = "XACT_CUE_MENUTOOLS_SHORTDOWN";  // 0x820D32A8

// The checked item every options list shares (0x83A5A894).
uint32_t g_checkedItem = 0;

uiXuiClassStatics_s g_optionsListClass;  // FrontendOptionsList's class and its XuiScene base (0x83D1F8C8, 0x83D1F8C4)
uiXuiClassStatics_s g_listItemsClass;    // FrontendOptionsListItems's class and its XuiList base (0x83D1F8D0, 0x83D1F8CC)

uiXuiScene_s* SceneOf(uiFrontendOptionsList_s* self) {
  return &self->base.scene;
}

// The choice callback told, when there is one.
void Choose(uiFrontendOptionsList_s* self, uint32_t kind, uint32_t item) {
  const uiFrontendChooseFunc choose = self->choose;
  if (choose != nullptr) {
    choose(self->chooseContext, kind, item);
  }
}

}  // namespace

// vtbl_FrontendOptionsList (0x8214BF90): XuiClass_Scene_Pinata's with the list's init, destroy, tick and game message
// handler; its open and closing slots are the search list's open show and the player status's closing, which the link
// folded with this scene's identical ones.
const uiXuiSceneFuncs_s* FrontendOptionsListGetFuncs() {
  static const uiXuiSceneFuncs_s* const table = [] {
    uiXuiSceneFuncs_s* funcs = FrontendNewFuncs<uiXuiSceneFuncs_s>();
    funcs->onInit = +[](uiXuiScene_s* scene, void* init) { return FrontendOptionsList__OnInit(SceneAs<uiFrontendOptionsList_s>(scene), static_cast<const uiFrontendOptionsListInit_s*>(init)); };
    funcs->onDestroy = +[](uiXuiScene_s* scene) { FrontendOptionsList__OnDestroy(SceneAs<uiFrontendOptionsList_s>(scene)); };
    funcs->onTick = +[](uiXuiScene_s* scene, float seconds) { FrontendOptionsList__OnTick(SceneAs<uiFrontendOptionsList_s>(scene), seconds); };
    funcs->onOpenStart = +[](uiXuiScene_s* scene) { FrontendSearchList__OnOpenShow(SceneAs<uiXuiScenePinata_s>(scene)); };
    funcs->onCloseStart = +[](uiXuiScene_s* scene, [[maybe_unused]] uint32_t back) { FrontendPlayerStatus__OnClosing(SceneAs<uiXuiScenePinata_s>(scene)); };
    funcs->gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { FrontendOptionsList__GameMessageHandler(SceneAs<uiFrontendOptionsList_s>(scene), msg); };
    return funcs;
  }();
  return table;
}

// vtbl_FrontendOptionsListItems (0x8214BF30): the hyper list's with the journal lists' message map, the leaderboard
// menu list's deleting destructor (both folded by the link), the item count and the unit filler.
const uiXuiHyperListFuncs_s* FrontendOptionsListItemsGetFuncs() {
  static const uiXuiHyperListFuncs_s* const table = [] {
    uiXuiHyperListFuncs_s* funcs = New<uiXuiHyperListFuncs_s>();
    *funcs = *XuiClassPinataHyperList_cGetFuncs();
    funcs->list.impl.dispatchMessageMap = Ingame_Journal_LeaderboardMenu_List__DispatchMessageMap;
    funcs->list.deletingDestructor = Ingame_Journal_LeaderboardMenu_List__ScalarDeletingDestructor;
    funcs->list.getItemCount = FrontendOptionsListItems__GetItemCount;
    funcs->initHyperListUnit = +[](void* self, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t index) { return FrontendOptionsListItems___MeInitHyperListUnit(static_cast<uiFrontendOptionsListItems_s*>(self), unit, item, index); };
    return funcs;
  }();
  return table;
}

// FrontendOptionsListItems::CreateInstance(hObj, out): a new options list with its entry visual and nothing checked.
// kXuiOk, or kXuiOutOfMemory.
int32_t FrontendOptionsListItems__CreateInstance(uiXuiHandle object, void** out) {
  uiFrontendOptionsListItems_s* list = AllocInstance<uiFrontendOptionsListItems_s>(out);
  if (list == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClassList_c__XuiClassList_c(&list->hyper.list);
  list->hyper.selectionChanged = nullptr;
  list->hyper.entryName[0] = 0;
  list->hyper.tickWhileTransitioning = 0;
  list->hyper.list.vtable = &FrontendOptionsListItemsGetFuncs()->list;
  libcmt::wcsncpy_s(list->hyper.entryName, kHyperListEntryNameChars, kEntryVisual, kHyperListEntryNameChars - 1);
  list->itemCount = 0;
  list->checked = kFrontendNoItem;
  list->hyper.list.handle = object;
  *out = list;
  return kXuiOk;
}
DETIP_NATIVE(sub_825C6B50, FrontendOptionsListItems__CreateInstance);

// FrontendOptionsList::CreateInstance(hObj, out): a new options list scene (scene 109), no cursor button yet. kXuiOk,
// or kXuiOutOfMemory.
int32_t FrontendOptionsList__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiFrontendOptionsList_s>(object, out, kSceneId, FrontendOptionsListGetFuncs(), [](uiFrontendOptionsList_s* scene) { scene->cursorButton = 0; });
}
DETIP_NATIVE(sub_825C6BF0, FrontendOptionsList__CreateInstance);

// FrontendOptionsList::OnDestroy(this): its cursor deleted.
void FrontendOptionsList__OnDestroy(uiFrontendOptionsList_s* self) {
  libcmt::operator_delete(self->cursor.get());
  self->cursor = nullptr;
}
DETIP_NATIVE(sub_825C6E38, FrontendOptionsList__OnDestroy);

// FrontendOptionsList::OnTick(this, seconds): its cursor ticks.
void FrontendOptionsList__OnTick(uiFrontendOptionsList_s* self, float seconds) {
  JournalCursor__Tick(self->cursor, seconds);
}
DETIP_NATIVE(sub_825C6E70, FrontendOptionsList__OnTick);

// FrontendOptionsListItems::_MeInitHyperListUnit(this, unit, item, index): unless the list has no texts, the item shows
// its number as html text; it is checked when it is the checked item; the unit gets one plain link, shown. Whether a
// text was made.
uint32_t FrontendOptionsListItems___MeInitHyperListUnit(uiFrontendOptionsListItems_s* self, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t index) {
  uint32_t made = 0;
  if (self->textless == 0) {
    char16_t* text = uiTextBuffer();
    gl::glStringUnicodePrintf(text, kUiTextBufferSize, kFormatNumber, index);
    uiXuiHtmlText_s* html = uiXuiHtmlTextCreate();
    item->slots[0].text = html;
    uiTextExpandIconTokens(html, text, 0, 0, kIconSize, 0);
    made = 1;
  }
  item->check = self->checked == index ? 1u : 0u;
  uiXuiHyperListLink_s& link = unit->links[0];
  link.kind = 0;
  link.data = 1;
  link.shown = 1;
  link.gameId.key = 0xFF;
  link.gameId.id = 0;
  link.gameId.unknown_03 = 0;
  link.gameId.save = 0;
  unit->linkCount = std::max(unit->linkCount, 1u);
  return made;
}
DETIP_NATIVE(sub_825C7320, FrontendOptionsListItems___MeInitHyperListUnit);

// FrontendOptionsListItems::GetItemCount(this) (name proposed): the options list's item count. The journal's leaderboard
// menu list shares it (its count sits at the same place).
int32_t FrontendOptionsListItems__GetItemCount(void* self) {
  return static_cast<uiFrontendOptionsListItems_s*>(self)->itemCount;
}
DETIP_NATIVE(sub_825C7400, FrontendOptionsListItems__GetItemCount);

// FrontendOptionsListItems::SetCheckedItem(this, item): the checked item set (the shared one too); a list with items
// clears every item's texts and images and fills it again (its InitListItem), then its skin is redrawn.
void FrontendOptionsListItems__SetCheckedItem(uiFrontendOptionsListItems_s* self, uint32_t item) {
  const int32_t itemCount = self->itemCount;
  self->checked = item;
  g_checkedItem = item;
  if (itemCount <= 0) {
    return;
  }
  const int32_t count = static_cast<int32_t>(self->hyper.list.items->listSize);
  for (int32_t index = 0; index < count; ++index) {
    ds::dsList_s* items = self->hyper.list.items;
    auto* block = reinterpret_cast<uiXuiListItem_s*>(items->base.get() + static_cast<uint32_t>(items->blockSize) * static_cast<uint32_t>(index));
    block->check = 0;
    block->enable = 1;
    block->unknown_28 = 0;
    gl::glMemClear1(block->slots, 0, static_cast<uint32_t>(sizeof(block->slots)));
    self->hyper.list.vtable->initListItem(self, static_cast<uint32_t>(index), block);
  }
  CXuiModule__XuiElementSkinChanged(self->hyper.list.handle);
}
DETIP_NATIVE(sub_825C7408, FrontendOptionsListItems__SetCheckedItem);

// uiXuiFrontendOptionsListRegisterClasses(): the options list scene and its list class registered.
void uiXuiFrontendOptionsListRegisterClasses() {
  static constexpr uiXuiClassRegistration_s kClasses[] = {
      {u"FrontendOptionsList", u"XuiScene", FrontendOptionsList__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_optionsListClass},       // 0x8214BE60
      {u"FrontendOptionsListItems", u"XuiList", FrontendOptionsListItems__CreateInstance, JournalVillageGossipList__DestroyInstance, &g_listItemsClass},  // 0x8214BE2C
  };
  RegisterClasses(kClasses);
}
DETIP_NATIVE(sub_825C74B8, uiXuiFrontendOptionsListRegisterClasses);

// XuiContainerSetTopItem(hObj, iTop): the XDK helper: a set top item message sent to the container. The send's result.
int32_t XuiContainerSetTopItem(uiXuiHandle container, int32_t index) {
  uiXuiMessage_s msg;
  int32_t data = 0;
  XuiMessageSetTopItem(&msg, &data, index);
  return uiXuiSendMessage(container, &msg);
}
DETIP_NATIVE(sub_825C7770, XuiContainerSetTopItem);

// FrontendOptionsList::_MeSetTitleCategory(this, category) (name proposed; it works on a SearchOptions scene): the
// title category wraps to 0 to 9; 0 shows the chooser's own text, the others their title.
void FrontendOptionsList___MeSetTitleCategory(uiSearchOptions_s* self, int32_t category) {
  self->titleCategory = category;
  if (category < 0) {
    self->titleCategory = kTitleCategories - 1;
  } else if (category >= kTitleCategories) {
    self->titleCategory = 0;
  }
  if (self->titleCategory == 0) {
    XuiClass_Scene_Pinata__SetElementLocTextControl(&self->base, &self->titleChooser, nullptr);
    return;
  }
  char16_t* text = uiTextBuffer();
  text[0] = 0;
  player::playerTitleGetTextForCategory(static_cast<uint32_t>(self->titleCategory), text, kUiTextBufferSize);
  uiSetText(self->titleChooser, text);
}
DETIP_NATIVE(sub_825CA1F0, FrontendOptionsList___MeSetTitleCategory);

// FrontendOptionsListItems::_MeInitGardenValueListItem(this, band) (it works on a SearchOptions scene): the garden value
// band wraps to 0 to 5; 0 shows the chooser's own text, 5 "at least" the top limit, the others the band's range.
void FrontendOptionsListItems___MeInitGardenValueListItem(uiSearchOptions_s* self, int32_t band) {
  self->valueBand = band;
  if (band < 0) {
    self->valueBand = kTopValueBand;
  } else if (band >= kValueBands) {
    self->valueBand = 0;
  }
  if (self->valueBand == 0) {
    XuiClass_Scene_Pinata__SetElementLocTextControl(&self->base, &self->valueChooser, nullptr);
    return;
  }
  char16_t* text = uiTextBuffer();
  text[0] = 0;
  const int32_t current = self->valueBand;
  const uint32_t* limits = game::gameLiveSearchGetValues();
  if (current == kTopValueBand) {
    gl::glStringUnicodePrintf(text, kUiTextBufferSize, kFormatAtLeast, limits[kTopValueLimit]);
  } else {
    const uint32_t low = current == 1 ? 0u : limits[current - 2];
    const uint32_t high = limits[current - 1] - 1;
    gl::glStringUnicodePrintf(text, kUiTextBufferSize, kFormatRange, low, high);
  }
  uiSetText(self->valueChooser, text);
}
DETIP_NATIVE(sub_825CA290, FrontendOptionsListItems___MeInitGardenValueListItem);

// FrontendOptionsList::OnInit(this, init): the choice callback kept, the list and cursor button found, the cursor made
// (lit, the button hidden, snapping to the first selection), the scene's navigation slot run once, the header set when
// the items have texts; the list's checked item set, its items remade (4 with texts, none without) with the checked
// item selected and at the top, and its selection callback set. Returns 1.
uint32_t FrontendOptionsList__OnInit(uiFrontendOptionsList_s* self, const uiFrontendOptionsListInit_s* init) {
  uiXuiScene_s* scene = SceneOf(self);
  uiXuiHandle listHandle = 0;
  self->choose = init->choose;
  self->chooseContext = init->context;
  uiXuiElementGetChildById(scene->handle, u"list_options", &listHandle);           // 0x8214BE88
  uiXuiElementGetChildById(scene->handle, u"button_Cursor", &self->cursorButton);  // 0x8214BEA4
  JournalCursor_s* cursor = JournalNewCursor(self->cursorButton, nullptr);
  self->cursor = cursor;
  // Retail quirk: without a cursor stage 1 writes its fields at guest addresses 16 and 64.
  cursor->lit = 1;
  cursor->wantedOpacity = 1.0f;
  XuiElementSetShow(self->cursorButton, 0);
  self->cursorSnap = 1;
  scene->vtable->onControlNavigate(scene, 0, 0);
  if (init->textless == 0) {
    XuiClass_Scene_Pinata__SetElementLocTextById(&self->base, u"control_header", "header_privateslots");  // 0x8214BED4, 0x8214BEC0
  }
  auto* list = static_cast<uiFrontendOptionsListItems_s*>(ObjectOfClass(listHandle, g_listItemsClass, u"FrontendOptionsListItems", u"XuiList"));
  self->list = list;
  FrontendOptionsListItems__SetCheckedItem(list, init->checked);
  uiFrontendOptionsListItems_s* items = self->list;
  const uint32_t textless = init->textless;
  const int32_t existing = static_cast<int32_t>(items->hyper.list.items->listSize);
  if (existing > 0) {
    XuiListDeleteItems(items->hyper.list.handle, 0, existing);
  }
  items->textless = textless;
  items->itemCount = 0;
  if (textless == 0) {
    items->itemCount = kDefaultItems;
  }
  const int32_t count = items->itemCount;
  if (count > 0) {
    items->hyper.list.inserting = 1;
    XuiListInsertItems(items->hyper.list.handle, 0, count);
    items->hyper.list.inserting = 0;
  }
  self->list->hyper.selectionChanged = FrontendOptionsList_meSelectionChangeCallback;
  XuiContainerSetCurSel(self->list->hyper.list.handle, static_cast<int32_t>(init->checked));
  XuiContainerSetTopItem(self->list->hyper.list.handle, static_cast<int32_t>(init->checked));
  return 1;
}
DETIP_NATIVE(sub_825C6C68, FrontendOptionsList__OnInit);

// FrontendOptionsList::GameMessageHandler(this, msg): a press closes the list (cancelled unless it was the first
// press), a pad message with its word set or the pads changing for the signed in user closes it (closed); select
// chooses the current item (checking it) and goes back, back goes back and exit cancels and closes, each answered.
// Then the pinata scene's handler.
void FrontendOptionsList__GameMessageHandler(uiFrontendOptionsList_s* self, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id == kFrontendMsgPress) {
    if (reinterpret_cast<const uiFrontendMsgPress_s*>(msg)->first == 0) {
      Choose(self, kFrontendChooseCancel, kFrontendNoItem);
    }
    XuiClass_Scene__Close(SceneOf(self));
  } else if (id == kFrontendMsgPad) {
    if (reinterpret_cast<const uiFrontendMsgWord_s*>(msg)->value != 0) {
      Choose(self, kFrontendChooseClosed, kFrontendNoItem);
      XuiClass_Scene__Close(SceneOf(self));
    }
  } else if (id == kFrontendMsgUserPads) {
    if (FrontendUserInMask(reinterpret_cast<const uiFrontendMsgWord_s*>(msg)->value)) {
      Choose(self, kFrontendChooseClosed, kFrontendNoItem);
      XuiClass_Scene__Close(SceneOf(self));
    }
  } else if (id == kFrontendMsgAction && FrontendHasAction(msg)) {
    const uint32_t action = FrontendActionOf(msg);
    if (action == kFrontendActionSelect || action == kFrontendActionBack || action == kFrontendActionExit) {
      if (action == kFrontendActionSelect) {
        const uint32_t item = static_cast<uint32_t>(XuiContainerGetCurSel(self->list->hyper.list.handle));
        Choose(self, kFrontendChooseItem, item);
        FrontendOptionsListItems__SetCheckedItem(self->list, item);
        FrontendBackOrClose(SceneOf(self));
      } else if (action == kFrontendActionBack) {
        Choose(self, kFrontendChooseBack, kFrontendNoItem);
        FrontendBackOrClose(SceneOf(self));
      } else {
        Choose(self, kFrontendChooseCancel, kFrontendNoItem);
        XuiClass_Scene__Close(SceneOf(self));
      }
      FrontendAnswerAction(msg);
    }
  }
  XuiClass_Scene_Pinata__GameMessageHandler(&self->base, msg);
}
DETIP_NATIVE(sub_825C6E78, FrontendOptionsList__GameMessageHandler);

// FrontendOptionsList_meSelectionChangeCallback(list, item, unit, position, width, height, rotation): the options scene
// the list sits in sends its cursor to the new selection (lit when the unit's selected link is shown and leads
// somewhere, snapping the first time) and shows it.
void FrontendOptionsList_meSelectionChangeCallback(uiXuiHandle list, [[maybe_unused]] uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation) {
  uiXuiHandle parent = 0;
  uiXuiElementGetParent(list, &parent);
  auto* scene = static_cast<uiFrontendOptionsList_s*>(ObjectOfClass(parent, g_optionsListClass, u"FrontendOptionsList", u"XuiScene"));
  const uiXuiHyperListLink_s& link = unit->links[unit->selected];
  const uint32_t lit = link.shown != 0 && link.kind != 0 ? 1u : 0u;
  if (scene->cursor == nullptr) {
    return;
  }
  // The scene's scale is read and not used, as in stage 1.
  ml::mlVec scale;
  uiXuiElementGetScale(scene->base.scene.handle, &scale);
  JournalCursor__SetWanted(scene->cursor, 0, 1, position, width, height, rotation, 1.0f, lit, scene->cursorSnap, 1);
  XuiElementSetShow(scene->cursorButton, 1);
  scene->cursorSnap = 0;
}
DETIP_NATIVE(sub_825C75E8, FrontendOptionsList_meSelectionChangeCallback);

// SearchOptions::OnControlNavigate(this, target, source): up (option_left) or down (option_right) from a chooser steps
// its value instead, with the change sound, and keeps the focus; the arrows of the chooser getting the focus show and
// the other's hide, and selecting is allowed only on the search button. The control to go to.
uiXuiHandle SearchOptions__OnControlNavigate(uiSearchOptions_s* self, uiXuiHandle target, uiXuiHandle source) {
  const uiXuiHandle up = self->optionLeft;
  if (target == up || target == self->optionRight) {
    const int32_t step = target == up ? -1 : 1;
    if (source == self->titleChooser) {
      FrontendOptionsList___MeSetTitleCategory(self, self->titleCategory + step);
    } else if (source == self->valueChooser) {
      FrontendOptionsListItems___MeInitGardenValueListItem(self, self->valueBand + step);
    }
    target = source;
    app::appScene_s* scene = XuiSystem_c__meGetSceneWorkspace(self->base.scene.system);
    const uint32_t cue = audio::audioCueIdGetToken(kChangeSound);
    scene::sceneSfxOneShotHash(scene, &cue, nullptr, nullptr, 1.0f);
  }
  if (target == 0) {
    return target;
  }
  if (target != source) {
    const uint32_t title = self->titleChooser == target ? 1u : 0u;
    const uint32_t value = self->valueChooser == target ? 1u : 0u;
    XuiElementSetShow(self->titleArrows[0], title);
    XuiElementSetShow(self->titleArrows[1], title);
    XuiElementSetShow(self->valueArrows[0], value);
    XuiElementSetShow(self->valueArrows[1], value);
  }
  XuiClass_Scene_Pinata__ModifyAbility(&self->base, kFrontendActionSelect, self->searchButton == target ? 1u : 0u);
  return target;
}
DETIP_NATIVE(sub_825CA0A8, SearchOptions__OnControlNavigate);

}  // namespace detip::native::ui
