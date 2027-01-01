// ui_xui_ingame_history_animal, native: an animal's history scene, a list of event kinds and the details of the one
// picked; the history cursor and the harvest menu's effects, portraits and pages, which share its source file.

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar_types.h"
#include "game/ds/ds_list.h"
#include "game/ds/ds_list2.h"
#include "game/garden/garden.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/requirements/requirements.h"
#include "game/requirements/requirements_types.h"
#include "game/scene/scene_access.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_experiencebar.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_history/ui_xui_ingame_history_animal.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_history/ui_xui_ingame_history_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_alerts_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_alerts_support.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::ui {

namespace {

constexpr const char16_t* kEmptyText = u"";  // 0x82119F44

constexpr int32_t kSceneHistoryAnimal = 46;
constexpr uint32_t kEventKinds = 24;

// The names the history list shows for the event kinds (0x82BA1368, one wide string each; "AttentedParty" is retail's
// spelling).
constexpr const char16_t* kEventKindNames[kEventKinds] = {
    u"Hit", u"Poke", u"Watered", u"Healed", u"Injured", u"Traded", u"HadFight", u"WonFight", u"LostFight", u"EatenFood", u"SurfaceContact", u"Competed",
    u"CompetedLost", u"CompetedWon", u"CompetedWonRace", u"CompetedWonShow", u"Trained", u"Poisoned", u"GaveBirth", u"AttentedParty", u"WasTamedFromPest", u"HelperTask1", u"HelperTask2", u"Romanced",
};
constexpr uint32_t kMsgAvatarGone = 160;
constexpr uint32_t kMsgProposeAlertsBarSwitch = 660;

constexpr const char16_t* kNameEditDetails = u"HistoryAnimal_Edit_Details";  // 0x821531E4
constexpr const char16_t* kNameXuiEdit = u"XuiEdit";                         // 0x8215321C

// The kinds the details also list the tags of, and the text buffers' size.
constexpr uint32_t kTaggedKindFirst = 6;
constexpr uint32_t kTaggedKindLast = 10;
constexpr uint32_t kDetailsSize = 2048;

constexpr float kMoveSpeed = 3.0f;  // 0x8212B3DC, cells a second, and the portraits' slide

// The history cursor's grid: five cells to a row, one row.
constexpr int32_t kCursorColumns = 5;
constexpr int32_t kCursorRows = 1;

// The harvest menu's effects: the synced global effects' tag classes (g_gardenGlobalEffects_syncedTypes, 0x820E6514)
// and their icon's asset name.
constexpr int32_t kSyncedTypes[kHarvestMenuEffects] = {17, 16, 25, 28, 36};
constexpr const char* kUnknownClass = "Unknown";                                    // 0x8213F5FC
constexpr const char* kIconFormat = "aid_texture_pinata_ui_icon_class_%s";          // 0x8212B4F0
constexpr const char* kCursorTexture = "aid_texture_pinata_ui_alerts_cursor";       // 0x8212CFDC

// One class of a registration that is not a scene: as RegisterSceneClass, with the class's own DestroyInstance.
void RegisterElementClass(const char16_t* name, const char16_t* baseName, uiXuiCreateInstanceFunc create, uiXuiDestroyInstanceFunc destroy) {
  uiXuiClassInfo_s info = {};
  info.name = name;
  info.baseName = baseName;
  info.objectProc = CXuiElementImplBase___ObjectProc;
  info.createInstance = create;
  info.destroyInstance = destroy;
  uiXuiClass_s* handle = nullptr;
  uiXuiRegisterClass(&info, &handle);
  uiXuiFindClass(name);
  uiXuiFindClass(baseName);
}

// The garden of the top most garden scene, null without one.
garden::gardenMain_s* TopGarden() {
  app::appScene_s* scene = garden::gardenMainGetTopMostGardenScene();
  return scene != nullptr ? app::appSceneGetGarden(scene) : nullptr;
}

// The cell of the menu's grid at a column and row: a portrait row.
HarvestMenuPortraitRow_s* CellAt(const HistoryCursor_s* self, int32_t column, int32_t row) {
  return &self->menu->portraits.rows[row * kCursorColumns + column];
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// HistoryAnimal
// ---------------------------------------------------------------------------------------------------------------------

// HistoryAnimal's vtable (vtbl_HistoryAnimal 0x821532B8): XuiClass_Scene_Pinata's with its message map, init and game
// message handler.
const uiXuiSceneFuncs_s* HistoryAnimalGetFuncs() {
  static const uiXuiSceneFuncs_s* const table = [] {
    uiXuiSceneFuncs_s* funcs = NewSceneFuncs<uiXuiSceneFuncs_s>();
    funcs->impl.dispatchMessageMap = HistoryAnimal__DispatchMessageMap;
    funcs->onInit = +[](uiXuiScene_s* scene, void* init) { return HistoryAnimal__OnInit(reinterpret_cast<HistoryAnimal_s*>(scene), static_cast<avatar::avatarInst_s*>(init)); };
    funcs->gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { HistoryAnimal__GameMessageHandler(reinterpret_cast<HistoryAnimal_s*>(scene), msg); };
    return funcs;
  }();
  return table;
}

// HistoryAnimal::CreateInstance(hObj, out): a new history scene (scene 46), its list, details and animal cleared. S_OK,
// or E_OUTOFMEMORY.
int32_t HistoryAnimal__CreateInstance(uiXuiHandle object, void** out) {
  HistoryAnimal_s* history = NewSceneInstance<HistoryAnimal_s>(out);
  if (history == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClass_Scene_Pinata__XuiClass_Scene_Pinata(&history->base, kSceneHistoryAnimal);
  history->base.scene.vtable = HistoryAnimalGetFuncs();
  history->listEvents = 0;
  history->editDetails = 0;
  history->avatar = nullptr;
  return BindSceneInstance(&history->base, object, out);
}
DETIP_NATIVE(sub_826039A8, HistoryAnimal__CreateInstance);

// HistoryAnimal::DispatchMessageMap(this, msg): a selection change notify (XM_NOTIFY) goes to OnNotifySelChanged, the
// rest to the scene's message map.
int32_t HistoryAnimal__DispatchMessageMap(void* self, uiXuiMessage_s* msg) {
  if (msg->id == kXmNotify) {
    const uiXuiNotify_s* notify = static_cast<const uiXuiNotify_s*>(msg->data.get());
    if (notify->action == kXuiNotifySelChanged) {
      return static_cast<int32_t>(HistoryAnimal__OnNotifySelChanged(static_cast<HistoryAnimal_s*>(self), notify->source, static_cast<const uiXuiNotifySelChanged_s*>(notify->extra.get()), &msg->handled));
    }
  }
  return XuiClass_Scene__DispatchMessageMap(self, msg);
}
DETIP_NATIVE(sub_82603A28, HistoryAnimal__DispatchMessageMap);

// HistoryAnimal::OnInit(this, avatar): the animal kept, the details and the list found, the scene's control navigation
// (vtable +100) run with nothing to go to and the first selection shown. Returns 1.
uint32_t HistoryAnimal__OnInit(HistoryAnimal_s* self, avatar::avatarInst_s* avatar) {
  uiXuiScene_s* scene = &self->base.scene;
  self->avatar = avatar;
  uiXuiElementGetChildById(scene->handle, u"edit_Details", &self->editDetails);  // 0x8215322C
  uiXuiElementGetChildById(scene->handle, u"list_Events", &self->listEvents);    // 0x82153248
  scene->vtable->onControlNavigate(scene, 0, 0);
  uint32_t handled = 0;
  HistoryAnimal__OnNotifySelChanged(self, self->listEvents, nullptr, &handled);
  return 1;
}
DETIP_NATIVE(sub_82603B78, HistoryAnimal__OnInit);

// HistoryAnimal::OnNotifySelChanged(this, list, change, handled): the event kind picked in the list shown in the details.
// Returns 0.
uint32_t HistoryAnimal__OnNotifySelChanged(HistoryAnimal_s* self, uiXuiHandle list, [[maybe_unused]] const uiXuiNotifySelChanged_s* change, [[maybe_unused]] uint32_t* handled) {
  const uiXuiHandle events = self->listEvents;
  if (list != events || self->avatar == nullptr) {
    return 0;
  }
  const int32_t selected = XuiContainerGetCurSel(events);
  if (selected == -1) {
    return 0;
  }
  const uiXuiHandle edit = self->editDetails;
  uiXuiFindClass(kNameEditDetails);
  uiXuiFindClass(kNameXuiEdit);
  void* object = nullptr;
  uiXuiObjectFromHandle(edit, &object);
  HistoryAnimal_Edit_Details__ParseTextFromAvatar(static_cast<HistoryAnimal_Edit_Details_s*>(object), self->avatar, static_cast<uint32_t>(selected));
  return 0;
}
DETIP_NATIVE(sub_82603C00, HistoryAnimal__OnNotifySelChanged);

// HistoryAnimal::GameMessageHandler(this, msg): the animal gone (160 with it) is forgotten and the scene closes; 660
// closes it too, unless it is only a query or the scene is in a transition. Then the scene's handling.
void HistoryAnimal__GameMessageHandler(HistoryAnimal_s* self, obj::objMsg_s* msg) {
  if (msg->id == kMsgAvatarGone) {
    if (self->avatar == reinterpret_cast<support::supportPinataMsgAvatar_s*>(msg)->avatar) {
      self->avatar = nullptr;
      XuiClass_Scene__Close(&self->base.scene);
    }
  } else if (msg->id == kMsgProposeAlertsBarSwitch) {
    support::supportPinataMsgProposeAlertsBarSwitch_s* propose = reinterpret_cast<support::supportPinataMsgProposeAlertsBarSwitch_s*>(msg);
    if (propose->a != 0 || self->base.scene.state != 0) {
      propose->accepted = 0;
    } else {
      XuiClass_Scene__Close(&self->base.scene);
    }
  }
  XuiClass_Scene_Pinata__GameMessageHandler(&self->base, msg);
}
DETIP_NATIVE(sub_82603CA0, HistoryAnimal__GameMessageHandler);

// uiXuiIngameHistoryAnimalRegisterClasses(): the history scene, its event list (an XuiList) and its details text (an
// XuiEdit) registered.
void uiXuiIngameHistoryAnimalRegisterClasses() {
  RegisterSceneClass(u"HistoryAnimal", HistoryAnimal__CreateInstance);  // 0x82153194
  RegisterElementClass(u"HistoryAnimal_List_Events", u"XuiList", HistoryAnimal_List_Events__CreateInstance, JournalVillageGossipList__DestroyInstance);  // 0x821531B0, 0x82127F9C
  RegisterElementClass(kNameEditDetails, kNameXuiEdit, HistoryAnimal_Edit_Details__CreateInstance, XuiClassPinataGamerTag__DestroyInstance);
}
DETIP_NATIVE(sub_826041F8, uiXuiIngameHistoryAnimalRegisterClasses);

// ---------------------------------------------------------------------------------------------------------------------
// HistoryAnimal_List_Events
// ---------------------------------------------------------------------------------------------------------------------

// HistoryAnimal_List_Events's vtable (vtbl_HistoryAnimal_List_Events 0x82153358): XuiClassList_c's with the hyper list's
// message map, its item text and its count.
const uiXuiListFuncs_s* HistoryAnimal_List_EventsGetFuncs() {
  static const uiXuiListFuncs_s* const table = [] {
    uiXuiListFuncs_s* funcs = New<uiXuiListFuncs_s>();
    *funcs = *XuiClassList_cGetFuncs();
    funcs->impl.dispatchMessageMap = XuiClassPinataHyperList_c__DispatchMessageMap;
    funcs->deletingDestructor = HistoryAnimal_List_Events__ScalarDeletingDestructor;
    funcs->initListItem = HistoryAnimal_List_Events__InitListItem;
    funcs->getItemCount = HistoryAnimal_List_Events__GetItemCount;
    return funcs;
  }();
  return table;
}

// HistoryAnimal_List_Events::CreateInstance(hObj, out): a new event list. S_OK, or E_OUTOFMEMORY.
int32_t HistoryAnimal_List_Events__CreateInstance(uiXuiHandle object, void** out) {
  HistoryAnimal_List_Events_s* events = NewSceneInstance<HistoryAnimal_List_Events_s>(out);
  if (events == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClassList_c__XuiClassList_c(&events->list);
  events->list.vtable = HistoryAnimal_List_EventsGetFuncs();
  events->list.handle = object;
  *out = events;
  return kXuiOk;
}
DETIP_NATIVE(sub_82603A58, HistoryAnimal_List_Events__CreateInstance);

// XuiClassList_c's scalar deleting destructor (this, flags), which the event list shares: back to the list's vtable,
// its item block freed, then the list itself when bit 0 of flags is set. Returns the list.
void* HistoryAnimal_List_Events__ScalarDeletingDestructor(void* self, uint32_t flags) {
  uiXuiList_s* list = static_cast<uiXuiList_s*>(self);
  list->vtable = XuiClassList_cGetFuncs();
  gl::glMemFree(list->items);
  list->items = nullptr;
  if ((flags & 1) != 0) {
    gl::glMemFree(self);
  }
  return self;
}
DETIP_NATIVE(sub_82603D38, HistoryAnimal_List_Events__ScalarDeletingDestructor);

// HistoryAnimal_List_Events::InitListItem(this, index, item): the item's text, an html text of the kind's name with its
// icons expanded. Returns 1.
int32_t HistoryAnimal_List_Events__InitListItem([[maybe_unused]] void* self, uint32_t index, uiXuiListItem_s* item) {
  const char16_t* name = kEventKindNames[index];
  uiXuiHtmlText_s* html = uiXuiHtmlTextCreate();
  item->slots[0].text = html;
  uiTextExpandIconTokens(html, name, 0, 0, 8, 0);
  return 1;
}
DETIP_NATIVE(sub_82603DA8, HistoryAnimal_List_Events__InitListItem);

// HistoryAnimal_List_Events::GetItemCount(this): the 24 event kinds.
int32_t HistoryAnimal_List_Events__GetItemCount([[maybe_unused]] void* self) {
  return kEventKinds;
}
DETIP_NATIVE(sub_82603E28, HistoryAnimal_List_Events__GetItemCount);

// ---------------------------------------------------------------------------------------------------------------------
// HistoryAnimal_Edit_Details
// ---------------------------------------------------------------------------------------------------------------------

// HistoryAnimal_Edit_Details's vtable (vtbl_HistoryAnimal_Edit_Details 0x821533B0): the object procedure, a message map
// that handles nothing (rex_Null) and its deleting destructor.
const uiXuiElementFuncs_s* HistoryAnimal_Edit_DetailsGetFuncs() {
  static const uiXuiElementFuncs_s* const table = [] {
    uiXuiElementFuncs_s* funcs = New<uiXuiElementFuncs_s>();
    funcs->impl.objectProc = CXuiElementImplBase__ObjectProc;
    funcs->impl.dispatchMessageMap = +[]([[maybe_unused]] void* self, [[maybe_unused]] uiXuiMessage_s* msg) { return 0; };
    funcs->deletingDestructor = HistoryAnimal_Edit_Details__scalar_deleting_dtor;
    return funcs;
  }();
  return table;
}

// HistoryAnimal_Edit_Details::CreateInstance(hObj, out): a new details text. S_OK, or E_OUTOFMEMORY.
int32_t HistoryAnimal_Edit_Details__CreateInstance(uiXuiHandle object, void** out) {
  HistoryAnimal_Edit_Details_s* details = NewSceneInstance<HistoryAnimal_Edit_Details_s>(out);
  if (details == nullptr) {
    return kXuiOutOfMemory;
  }
  details->impl.handle = 0;
  details->impl.vtable = &HistoryAnimal_Edit_DetailsGetFuncs()->impl;
  details->impl.handle = object;
  *out = details;
  return kXuiOk;
}
DETIP_NATIVE(sub_82603AC8, HistoryAnimal_Edit_Details__CreateInstance);

// HistoryAnimal_Edit_Details::scalar_deleting_dtor(this, flags): back to its vtable, then freed when bit 0 of flags is
// set. Returns this.
void* HistoryAnimal_Edit_Details__scalar_deleting_dtor(void* self, uint32_t flags) {
  static_cast<HistoryAnimal_Edit_Details_s*>(self)->impl.vtable = &HistoryAnimal_Edit_DetailsGetFuncs()->impl;
  if ((flags & 1) != 0) {
    gl::glMemFree(self);
  }
  return self;
}
DETIP_NATIVE(sub_82603E30, HistoryAnimal_Edit_Details__scalar_deleting_dtor);

// HistoryAnimal_Edit_Details::ParseTextFromAvatar(this, avatar, kind): the number of the animal's remembered events of a
// kind, and for the kinds 6 to 10 the tags they involve, written as the details.
void HistoryAnimal_Edit_Details__ParseTextFromAvatar(HistoryAnimal_Edit_Details_s* self, avatar::avatarInst_s* avatar, uint32_t kind) {
  char16_t text[kDetailsSize];
  int32_t count[2];  // { kind, count }, as meGetEventCount takes it
  uiSetText(self->impl.handle, kEmptyText);
  const pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(avatar);
  count[0] = static_cast<int32_t>(kind);
  text[0] = 0;
  count[1] = 0;
  const requirements::requirementsMemoryUnit_s* history = juice->memoryRequirements;
  char16_t* buffer = uiTextBuffer();
  buffer[0] = 0;
  ds::dsListIterateAll(history->memory, +[](void* block, void* data) { requirements::meGetEventCount(static_cast<const requirements::requirementsMemory_s*>(block), static_cast<int32_t*>(data)); }, count);
  const uint32_t events = static_cast<uint32_t>(count[1]);
  gl::glStringUnicodePrintf(buffer, kUiTextBufferSize, u"Total count = %u\n", events);  // 0x82153260
  libcmt::wcsncat_s(text, kDetailsSize, buffer, kDetailsSize - 1);
  if (static_cast<int32_t>(kind) >= static_cast<int32_t>(kTaggedKindFirst) && static_cast<int32_t>(kind) <= static_cast<int32_t>(kTaggedKindLast) && events != 0) {
    HistoryAnimal_Edit_Details___MeCountTags(self, text, kDetailsSize, history, kind, events);
  }
  uiSetText(self->impl.handle, text);
}
DETIP_NATIVE(sub_82603E80, HistoryAnimal_Edit_Details__ParseTextFromAvatar);

// meIterateTagCount(event, counts): an event of the counts' kind adds its count to its tag's entry (a new entry for a
// new tag, the list grown by its grow size when full).
void meIterateTagCount(const requirements::requirementsMemory_s* event, HistoryTagCounts_s* counts) {
  if (event->eventId != counts->kind) {
    return;
  }
  ds::dsList2_s* list = &counts->list;
  const uint32_t entries = list->listSize;
  for (uint32_t i = 0; i < entries; ++i) {
    HistoryTagCount_s* entry = reinterpret_cast<HistoryTagCount_s*>(list->base.get() + static_cast<uint32_t>(list->blockSize) * i);
    if (entry->tag == event->tag) {
      entry->count += static_cast<uint32_t>(event->count);
      return;
    }
  }
  if (list->top == list->max) {
    ds::meRealloc(list, list->allocSize);
  }
  HistoryTagCount_s* entry = reinterpret_cast<HistoryTagCount_s*>(list->top.get());
  list->listSize = static_cast<uint16_t>(list->listSize + 1u);
  list->top = list->top.get() + list->blockSize;
  entry->tag = event->tag;
  entry->count = static_cast<uint32_t>(event->count);
}
DETIP_NATIVE(sub_82604118, meIterateTagCount);

// HistoryAnimal_Edit_Details::_MeCountTags(this, text, size, history, kind, count): the tags of the history's events of
// a kind counted into a list (a copy of it handed to meIterateTagCount with the kind), then for each number of times from
// 1 on a "\n%u time%s:\n" heading and the tags seen that often, until `count` events are written into the text. The
// counts go into the copy but the original list is read back, whose entries stay at none: with events to write the loop
// never ends, as in the original (stage 1 keeps the same bug).
void HistoryAnimal_Edit_Details___MeCountTags([[maybe_unused]] HistoryAnimal_Edit_Details_s* self, char16_t* text, [[maybe_unused]] uint32_t size, const requirements::requirementsMemoryUnit_s* history, uint32_t kind, uint32_t count) {
  char16_t* buffer = uiTextBuffer();
  ds::dsList2_s list;
  HistoryTagCounts_s counts;
  buffer[0] = 0;
  ds::dsList2ConstructX(&list, sizeof(HistoryTagCount_s), 10, 0);
  counts.kind = static_cast<int32_t>(kind);
  counts.list = list;
  ds::dsListIterateAll(history->memory, +[](void* block, void* data) { meIterateTagCount(static_cast<const requirements::requirementsMemory_s*>(block), static_cast<HistoryTagCounts_s*>(data)); }, &counts);
  const uint32_t entries = list.listSize;
  uint8_t* const base = list.base;
  uint32_t written = 0;
  uint32_t times = 1;
  const uint32_t blockSize = list.blockSize;
  while (written < count) {
    bool first = true;
    uint8_t* block = base;
    for (uint32_t left = entries; left != 0; --left, block += blockSize) {
      const HistoryTagCount_s* entry = reinterpret_cast<const HistoryTagCount_s*>(block);
      if (entry->count != times) {
        continue;
      }
      const char16_t* prefix = u", ";  // 0x821532A4
      if (first) {
        gl::glStringUnicodePrintf(buffer, kUiTextBufferSize, u"\n%u time%s:\n", times, times == 1 ? kEmptyText : u"s");  // 0x82153288, 0x82153284
        libcmt::wcsncat_s(text, kDetailsSize, buffer, kDetailsSize - 1);
        prefix = kEmptyText;
      }
      const char* name = support::supportPinataTagGetShortestName(entry->tag);
      gl::glStringUnicodePrintf(buffer, kUiTextBufferSize, u"%s%hs", prefix, name);  // 0x821532AC
      libcmt::wcsncat_s(text, kDetailsSize, buffer, kDetailsSize - 1);
      first = false;
      written += times;
    }
    ++times;
  }
  if (base != nullptr && ds::meKeepSpareList(&list) == 0) {
    gl::glMemFree(base);
  }
}
DETIP_NATIVE(sub_82603F60, HistoryAnimal_Edit_Details___MeCountTags);

// ---------------------------------------------------------------------------------------------------------------------
// HistoryCursor (names proposed)
// ---------------------------------------------------------------------------------------------------------------------

// The cursor's place over a cell: the cell's image position with the cursor centred on the cell.
void HistoryCursor_meGetCellPosition(HistoryCursor_s* self, const HarvestMenuPortraitRow_s* cell, ml::mlVec* out) {
  float cellWidth = 0.0f;
  float cellHeight = 0.0f;
  float cursorWidth = 0.0f;
  float cursorHeight = 0.0f;
  uiXuiElementGetBounds(cell->image, &cellWidth, &cellHeight);
  uiXuiElementGetBounds(self->element, &cursorWidth, &cursorHeight);
  uiXuiElementGetPosition(cell->image, out);
  const float halfCursorWidth = cursorWidth * 0.5f;
  const float halfCursorHeight = cursorHeight * 0.5f;
  const float y = cellHeight * 0.5f - halfCursorHeight;
  out->x += cellWidth * 0.5f - halfCursorWidth;
  out->y += y;
}
DETIP_NATIVE(sub_82603918, HistoryCursor_meGetCellPosition);

// The cursor set on a cell: placed over it, and the menu shows the name of its effect's class. (The original reads the
// class of a cell without an effect from address 0; natively the name is left as it was.)
void HistoryCursor_meSetCell(HistoryCursor_s* self, int32_t column, int32_t row) {
  self->column = column;
  self->row = row;
  HarvestMenuPortraitRow_s* cell = CellAt(self, column, row);
  self->cell = cell;
  HistoryCursor_meGetCellPosition(self, cell, &self->position);
  uiXuiElementSetPosition(self->element, &self->position);
  const HarvestMenuEffect_s* effect = self->cell->effect;
  if (effect == nullptr) {
    return;
  }
  const char16_t* name = support::supportPinataTagClassifyGetLocName(effect->type);
  uiXuiTextElementSetText(self->menu->textClass, name);
}
DETIP_NATIVE(sub_826037A8, HistoryCursor_meSetCell);

// The cursor moved along its row: toward the cell `step` columns on, when that cell is on the grid and has an effect.
void HistoryCursor_meMove(HistoryCursor_s* self, int32_t step) {
  const int32_t column = self->column + step;
  const int32_t row = self->row;
  self->toColumn = column;
  self->toRow = row;
  if (column < 0 || column >= kCursorColumns || row < 0 || row >= kCursorRows) {
    return;
  }
  const HarvestMenuPortraitRow_s* cell = CellAt(self, column, row);
  if (cell->effect == nullptr) {
    return;
  }
  self->moving = 1;
  ml::mlVec target;
  HistoryCursor_meGetCellPosition(self, cell, &target);
  self->move = target - self->position;
  self->progress = 0.0f;
}
DETIP_NATIVE(sub_82603840, HistoryCursor_meMove);

// The cursor's tick: it spins by the step, and while moving slides toward its cell at 3 a second, landing on it at the
// end.
void HistoryCursor_meTick(HistoryCursor_s* self, float step) {
  const float spin = step + self->spin;
  self->spin = spin;
  ml::mlQuat rotation;
  d3dx::D3DXQuaternionRotationYawPitchRoll(&rotation, 0.0f, 0.0f, spin);
  uiXuiElementSetRotation(self->element, &rotation);
  if (self->moving == 0) {
    return;
  }
  const float progress = self->progress + step * kMoveSpeed;
  self->progress = progress;
  if (progress < 1.0f) {
    ml::mlVec position;
    position = self->position + self->move * progress;
    uiXuiElementSetPosition(self->element, &position);
    return;
  }
  HistoryCursor_meSetCell(self, self->toColumn, self->toRow);
  self->moving = 0;
}
DETIP_NATIVE(sub_826036B0, HistoryCursor_meTick);

// ---------------------------------------------------------------------------------------------------------------------
// HarvestMenu's parts
// ---------------------------------------------------------------------------------------------------------------------

// HarvestMenu::_MeInitEffects(effects, menu): of the five synced garden effects, each with a class icon texture
// ("aid_texture_pinata_ui_icon_class_<class>", "Unknown" for class 46) is kept with that texture opened and whether the
// effect is on in the top garden; the rest of the five slots are emptied (class 46, no texture).
void HarvestMenu___MeInitEffects(HarvestMenuEffects_s* effects, HarvestMenu_s* menu) {
  effects->menu = menu;
  effects->count = 0;
  for (const int32_t type : kSyncedTypes) {
    const char* name = type == kHarvestMenuEffectNone ? kUnknownClass : support::supportPinataTagClassName(type);
    char aid[128] = {};
    uint8_t statsAid[8] = {};
    asset::assetIdPrintf(aid, kIconFormat, name);
    asset::statsCommonGetStatsAidFromTag(aid, statsAid);
    if (asset::assetDbExists(statsAid) == 0) {
      continue;
    }
    HarvestMenuEffect_s& entry = effects->entries[effects->count];
    entry.type = type;
    entry.texture = asset::assetManOpen(aid);
    entry.active = garden::gardenGlobalEffectsIsSyncedEffectActive(TopGarden(), type);
    ++effects->count;
  }
  for (int32_t slot = effects->count; slot < static_cast<int32_t>(kHarvestMenuEffects); ++slot) {
    effects->entries[slot].type = kHarvestMenuEffectNone;
    effects->entries[slot].texture = nullptr;
  }
}
DETIP_NATIVE(sub_82602FD0, HarvestMenu___MeInitEffects);

// HarvestMenu::_MeInitPortraits(portraits, menu): the five rows' image, backdrop and cross elements found by their
// numbered ids, the image's and backdrop's positions kept, the page count worked out from the menu's effects (five to a
// page) and the first page shown. The original reads each position from the element's object once the XuiElement class
// is known (0x83E9D28C) and returns what _MeSetPortraitsPage leaves in r3, which no caller reads.
void HarvestMenu___MeInitPortraits(HarvestMenuPortraits_s* portraits, HarvestMenu_s* menu) {
  portraits->menu = menu;
  char16_t* buffer = uiTextBuffer();
  buffer[0] = 0;
  const uiXuiHandle scene = menu->base.scene.handle;
  for (uint32_t index = 0; index < kHarvestMenuRows; ++index) {
    HarvestMenuPortraitRow_s& row = portraits->rows[index];
    gl::glStringUnicodePrintf(buffer, kUiTextBufferSize, u"portrait_image_%02d", index);  // 0x8214FFA0
    uiXuiElementGetChildById(scene, buffer, &row.image);
    gl::glStringUnicodePrintf(buffer, kUiTextBufferSize, u"portrait_backdrop_%02d", index);  // 0x8214FFC8
    uiXuiElementGetChildById(scene, buffer, &row.backdrop);
    gl::glStringUnicodePrintf(buffer, kUiTextBufferSize, u"portrait_cross_%02d", index);  // 0x8214FFF8
    uiXuiElementGetChildById(scene, buffer, &row.cross);
    if (row.image != 0) {
      uiXuiElementGetPosition(row.image, &row.imagePosition);
    }
    if (row.backdrop != 0) {
      uiXuiElementGetPosition(row.backdrop, &row.backdropPosition);
    }
    row.effect = nullptr;
  }
  const int32_t effects = menu->effects.count;
  portraits->slideProgress = 0.0f;
  portraits->page = 0;
  portraits->turnTo = 0;
  portraits->turning = 0;
  portraits->pageCount = (effects + 4) / 5;
  HarvestMenu___MeSetPortraitsPage(portraits, 0);
}
DETIP_NATIVE(sub_82603128, HarvestMenu___MeInitPortraits);

// HarvestMenu::_MeTickPortraits(portraits, seconds): while turning, the rows slide by the slide vector at 3 a second
// (each image to its position plus the slide, the backdrop and cross to the backdrop's); at the end the page turned to
// is shown and the turn stops.
void HarvestMenu___MeTickPortraits(HarvestMenuPortraits_s* portraits, float seconds) {
  if (portraits->turning == 0) {
    return;
  }
  const float progress = portraits->slideProgress + seconds * kMoveSpeed;
  portraits->slideProgress = progress;
  if (!(progress < 1.0f)) {
    HarvestMenu___MeSetPortraitsPage(portraits, portraits->turnTo);
    portraits->turning = 0;
    return;
  }
  for (HarvestMenuPortraitRow_s& row : portraits->rows) {
    const ml::mlVec slide = portraits->slide;
    const float p = portraits->slideProgress;
    ml::mlVec imagePosition = row.imagePosition + slide * p;
    ml::mlVec backdropPosition = row.backdropPosition + slide * p;
    uiXuiElementSetPosition(row.image, &imagePosition);
    uiXuiElementSetPosition(row.backdrop, &backdropPosition);
    uiXuiElementSetPosition(row.cross, &backdropPosition);
  }
}
DETIP_NATIVE(sub_82603300, HarvestMenu___MeTickPortraits);

// HarvestMenu::_MeSetPortraitsPage(portraits, page) (name proposed): the rows put back in place and filled from the
// page's five effects: an effect shows its texture, image and backdrop, and its cross while it is on in the top garden
// (counted as shown); an empty one hides the row. Only page 0 exists (at most five effects); the original reads past
// the effects for any other. It returns what its last call leaves in r3, which no caller reads.
void HarvestMenu___MeSetPortraitsPage(HarvestMenuPortraits_s* portraits, uint32_t page) {
  portraits->page = page;
  portraits->shown = 0;
  for (uint32_t index = 0; index < kHarvestMenuRows; ++index) {
    HarvestMenuPortraitRow_s& row = portraits->rows[index];
    uiXuiElementSetPosition(row.image, &row.imagePosition);
    uiXuiElementSetPosition(row.backdrop, &row.backdropPosition);
    uiXuiElementSetPosition(row.cross, &row.backdropPosition);
    HarvestMenuEffect_s* effect = &portraits->menu->effects.entries[page * kHarvestMenuRows + index];
    if (effect->type == kHarvestMenuEffectNone) {
      row.effect = nullptr;
      uiXuiElementSetShow(row.image, 0);
      uiXuiElementSetShow(row.backdrop, 0);
      uiXuiElementSetShow(row.cross, 0);
      continue;
    }
    row.effect = effect;
    uiXuiSystemControlSetTexture_Obj(row.image, effect->texture);
    uiXuiElementSetShow(row.image, 1);
    uiXuiElementSetShow(row.backdrop, 1);
    garden::gardenMain_s* garden = TopGarden();
    const uint32_t active = garden::gardenGlobalEffectsIsSyncedEffectActive(garden, row.effect->type);
    uiXuiElementSetShow(row.cross, active);
    ++portraits->shown;
  }
}
DETIP_NATIVE(sub_82603420, HarvestMenu___MeSetPortraitsPage);

// HarvestMenu::_MeInitPages(cursor, menu): the history cursor over the portraits set up: its icon found and given the
// alerts cursor texture, its position kept, its move cleared, the four cursor buttons found, and the cursor put on the
// first cell, then marked moving.
void HarvestMenu___MeInitPages(HistoryCursor_s* cursor, HarvestMenu_s* menu) {
  cursor->menu = menu;
  cursor->column = 0;
  cursor->row = 0;
  cursor->toColumn = 0;
  cursor->toRow = 0;
  cursor->cell = nullptr;
  uiXuiElementGetChildById(menu->base.scene.handle, u"cursor_icon", &cursor->element);  // 0x821500DC
  char aid[128] = {};
  asset::assetIdPrintf(aid, kCursorTexture);
  const void* texture = asset::assetManOpen(aid);
  cursor->texture = texture;
  uiXuiSystemControlSetTexture_Obj(cursor->element, texture);
  uiXuiElementGetPosition(cursor->element, &cursor->position);
  cursor->moving = 0;
  cursor->move = {0.0f, 0.0f, 0.0f};
  cursor->progress = 0.0f;
  cursor->spin = 0.0f;
  const uiXuiHandle scene = cursor->menu->base.scene.handle;
  uiXuiElementGetChildById(scene, u"cursor_button_L", &cursor->buttonLeft);   // 0x821500F4
  uiXuiElementGetChildById(scene, u"cursor_button_R", &cursor->buttonRight);  // 0x82150114
  uiXuiElementGetChildById(scene, u"cursor_button_U", &cursor->buttonUp);     // 0x82150134
  uiXuiElementGetChildById(scene, u"cursor_button_D", &cursor->buttonDown);   // 0x82150154
  HistoryCursor_meSetCell(cursor, 0, 0);
  cursor->moving = 1;
}
DETIP_NATIVE(sub_82603578, HarvestMenu___MeInitPages);

}  // namespace detip::native::ui
