// ui_xui_ingame_partymap, native: the party map scene (a list of countries to send the party to) and its country list,
// the search list helpers that link beside them, and the copies of the XDK's show state helpers the file has. The
// photo slideshow of the same stage 1 file is in ui_xui_ingame_partymap_photos.cpp.

#include <algorithm>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/asset/asset.h"
#include "game/ds/ds_list2.h"
#include "game/game_event/game_event_send.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_accessory_types.h"
#include "game/scene/scene_sfx.h"
#include "game/support/support_pinata_msg.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_controls_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_partymap.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_partymap_pending.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kTextChars = 2048;
constexpr uint32_t kMsgGetShowstate = 17;

// The party map.
constexpr uint32_t kScenePartyMap = 31;
constexpr uint32_t kActivityPartyMap = 16;
constexpr int32_t kKindCountry = 2;
constexpr int32_t kKindSpecial = 3;
constexpr int32_t kDestinationNone = 4;
constexpr uint32_t kMsgCountryState = 646;   // asks the player about a country (5173 + its index)
constexpr uint32_t kFirstCountryKey = 5173;
constexpr uint32_t kMsgPlayerActivity = 650;
constexpr uint32_t kMsgUiAction = 295;
constexpr uint32_t kMsgPromotedFromJournal = 672;
constexpr int32_t kNoAction = 220;
constexpr uint32_t kRegionCount = 7;
constexpr uint32_t kCueBytes = 128;
constexpr uint32_t kPipParamsBytes = 16;
constexpr uint32_t kFreedHandle = 0xEEEEEEEEu;
constexpr uint32_t kHandleLimit = 0x00960000u;

// The abilities the party map offers (their words in the scene's abilities).
constexpr uint32_t kAbilityBack = 80;
constexpr uint32_t kAbilityGo = 84;
constexpr uint32_t kAbilityTake = 85;
constexpr uint32_t kAbilityJournal = 117;

// The country list.
constexpr int32_t kCountryListCapacity = 43;
constexpr uint32_t kFirstListCountryKey = 5172;
constexpr int32_t kLinkKindCountry = 13;

uiXuiClassStatics_s g_partyMapClass;      // 0x83D21590, 0x83D2158C
uiXuiClassStatics_s g_countryListClass;   // 0x83D21598, 0x83D21594
uiXuiClassStatics_s g_speechBubbleClass;  // 0x83A56094, 0x83A56090
uiXuiClassStatics_s g_reqsListClass;      // 0x83D1F8A8, 0x83D1F8A4

// pipParams (0x83D2157C, 16 bytes): copied from their asset when the classes register.
uint8_t g_pipParams[kPipParamsBytes];

// The description bubble's init block (0x82BA1228, in the image's data): no callbacks and seven lines shown; the party
// map puts each destination's description in its text before it hands it to the bubble.
uiXuiSpeechBubbleInit_s g_descriptionBubbleInit = {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, 7};

// The scene the map belongs to (its owner's, a scene controller's +108).
app::appScene_s* OwnerScene(const uiPartyMap_s* self) {
  return reinterpret_cast<const scene::sceneControlObjInst_s*>(self->scene.scene.owner.get())->scene;
}

// The label element of a country: "map" for none (index 0), else the country's flag.
uiXuiHandle CountryLabel(const uiPartyMap_s* self, uint32_t index) {
  return index == 0 ? self->map : self->flags[index - 1];
}

// A country's chain words: the next country to try after it (its value) and whether it is hidden (every entry of it
// passed). The original reads them as the first two words of the record after it, the last country's as the two words
// past the countries.
int32_t ChainNext(const uiPartyMapData_s* data, int32_t index) {
  return static_cast<int32_t>(data->countries[index].value);
}

int32_t ChainHidden(const uiPartyMapData_s* data, int32_t index) {
  return static_cast<int32_t>(data->countries[index].allPassed);
}

// The special destination's entry (the tutorial entry open), null without one.
const uiPartyMapSpecial_s* SpecialEntry(const uiPartyMapData_s* data) {
  const int32_t index = data->open;
  if (index == -1) {
    return nullptr;
  }
  return reinterpret_cast<const uiPartyMapSpecial_s*>(data->tutorials.base.get() + static_cast<int32_t>(data->tutorials.blockSize) * index);
}

// The open requirements of a country and of the special destination.
const requirements::reqAnimal_Structure_s* OpenRequirements(const uiPartyMapCountry_s& country) {
  return static_cast<const requirements::reqAnimal_Structure_s*>(country.openAsset.get());
}

const requirements::reqAnimal_Structure_s* OpenRequirements(const uiPartyMapSpecial_s& special) {
  return static_cast<const requirements::reqAnimal_Structure_s*>(special.asset.get());
}

// The requirements list shows a destination's open requirements and the max candiosity one.
void ShowRequirements(uiPartyMap_s* self, const requirements::reqAnimal_Structure_s* reqs, const uint8_t* textAid, uint8_t* iconAid, uint8_t* locAid) {
  XuiClassPinataReqsList_c__ParseOpenReqs(self->requirementsList, reqs, textAid, u"partymap_reqs_list_entry");
  game::gameAssetRefGetAid("floaticon_maxcandiosity", iconAid);
  game::gameAssetRefGetAid("challengeMiscLoctext", locAid);
  const char16_t* text = uiLocTextGetTextById(locAid, "text", "maxCandiosity");
  XuiClassPinataReqsList_c__AddManualRequirement(self->requirementsList, 16, text, iconAid);
}

// The speech bubble shown with the destination's description.
void ShowDescription(uiPartyMap_s* self, const uint8_t* locText) {
  XuiElementSetShow(self->speechBubble, 1);
  g_descriptionBubbleInit.text = uiLocTextGetTextById(locText, "text", "description");
  XuiClass_SpeechBubble__OnInit(self->speechBubbleObject, &g_descriptionBubbleInit, g_pipParams);
}

// The owner told its answer to a choice, when there is the callback.
void Answer(uiPartyMap_s* self, uint32_t choice, const uiPartyMapDestination_s* data) {
  if (self->answer != nullptr) {
    self->answer(self->owner, choice, data);
  }
}

// The countries ready as the skip question's close callback: the pip calls it with the map, its result and the chosen
// answer (0 for yes, 1 for no, -1 when backed out), which _MeCountriesReady reads as its failed word.
void CountriesReadyFromPip(void* user, uint32_t result, uint32_t answer) {
  PartyMap___MeCountriesReady(static_cast<uiPartyMap_s*>(user), result, answer);
}

// vtbl_CountryList: the hyper list's table with the journal entry option list's message map, the list's destructor,
// the search list's item count, and its own selection and unit initialiser.
const uiXuiHyperListFuncs_s* CountryListVtable() {
  return ClassTable<uiXuiHyperListFuncs_s>([](uiXuiHyperListFuncs_s& table) {
    table = *XuiClassPinataHyperList_cGetFuncs();
    table.list.impl.dispatchMessageMap = JournalEntryOptionList__DispatchMessageMap;
    table.list.deletingDestructor = +[](void* list, uint32_t flags) -> void* { return CountryList__vector_deleting_dtor(static_cast<uiCountryList_s*>(list), flags); };
    table.list.getItemCount = +[](void* list) { return static_cast<int32_t>(FrontendSearchListItems__GetItemCount(static_cast<uiFrontendSearchListItems_s*>(list))); };
    table.list.onSetCurrentSelection = +[](void* list, uint32_t item) { return static_cast<int32_t>(CountryList__OnSetCurrentSelection(static_cast<uiCountryList_s*>(list), static_cast<int32_t>(item))); };
    table.initHyperListUnit = +[](void* list, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t index) { return CountryList___MeInitHyperListUnit(static_cast<uiCountryList_s*>(list), unit, item, index); };
  });
}

// vtbl_PartyMap: the pinata scene's table with the party map's init, destroy, tick, navigation and message handler.
const uiXuiSceneFuncs_s* PartyMapVtable() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClass_Scene_PinataGetFuncs();
    table.onInit = +[](uiXuiScene_s* scene, void* params) { return PartyMap__OnInit(SceneAs<uiPartyMap_s>(scene), static_cast<const uiPartyMapInit_s*>(params)); };
    table.onDestroy = +[](uiXuiScene_s* scene) { PartyMap__OnDestroy(SceneAs<uiPartyMap_s>(scene)); };
    table.onTick = +[](uiXuiScene_s* scene, float seconds) { PartyMap__OnTick(SceneAs<uiPartyMap_s>(scene), seconds); };
    table.onControlNavigate = +[](uiXuiScene_s* scene, uiXuiHandle to, uiXuiHandle from) { return PartyMap__OnControlNavigate(SceneAs<uiPartyMap_s>(scene), to, from); };
    table.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { PartyMap__GameMessageHandler(SceneAs<uiPartyMap_s>(scene), msg); };
  });
}

}  // namespace

// FrontendSearchListItems::GetItemCount(this): the items in the list.
uint32_t FrontendSearchListItems__GetItemCount(uiFrontendSearchListItems_s* self) {
  return static_cast<uint32_t>(self->count);
}
DETIP_NATIVE(sub_825B7138, FrontendSearchListItems__GetItemCount);

// FrontendSearchListItems::UpdateItems(this, avatar) (name proposed; really the info card's accessories list,
// XuiClassPinataAccessoriesList, which AvatarInfoTabAnimalAccessories::ShowInfo fills): the list emptied and refilled
// with the accessories the avatar wears, each item its tag and value (tag 1904 left out; a missing accessory counts as
// tag 1 without a value), then inserted as items.
void FrontendSearchListItems__UpdateItems(uiFrontendSearchListItems_s* self, const void* search) {
  const auto* const avatar = static_cast<const avatar::avatarInst_s*>(search);
  const uint32_t shown = self->hyper.list.items->listSize;
  if (static_cast<int32_t>(shown) > 0) {
    XuiListDeleteItems(self->hyper.list.handle, 0, static_cast<int32_t>(shown));
  }
  ds::dsList2_s* list = &self->entries;
  self->count = 0;
  list->top = list->base;
  list->listSize = 0;
  const ds::dsList_s* accessories = pinataactor::pinataactorGetAccessoryList(avatar);
  const uint32_t count = accessories != nullptr ? accessories->listSize : 0u;
  // The accessory `index` of the avatar's list, null past its end or without a list.
  const auto accessoryAt = [avatar](uint32_t index) -> const pinataactor::pinataactorAccessory_s* {
    const ds::dsList_s* found = pinataactor::pinataactorGetAccessoryList(avatar);
    if (found == nullptr || found->listSize <= index) {
      return nullptr;
    }
    return reinterpret_cast<const pinataactor::pinataactorAccessory_s*>(found->base.get() + found->blockSize * index);
  };
  for (uint32_t index = 0; index < count; ++index) {
    const pinataactor::pinataactorAccessory_s* accessory = accessoryAt(index);
    int32_t kind = 1;
    if (accessory != nullptr) {
      kind = accessory->tag;
      if (kind == 1904) {
        continue;
      }
    }
    if (list->top.get() == list->max.get()) {
      ds::meRealloc(list, list->allocSize);
    }
    auto* entry = reinterpret_cast<uiFrontendSearchListEntry_s*>(list->top.get());
    list->listSize = static_cast<uint16_t>(list->listSize + 1u);
    list->top = list->top.get() + list->blockSize;
    entry->kind = kind;
    const pinataactor::pinataactorAccessory_s* again = accessoryAt(index);
    entry->data = again != nullptr ? static_cast<uint32_t>(again->value) : 0u;
    ++self->count;
  }
  const int32_t total = self->count;
  if (total > 0) {
    self->hyper.list.inserting = 1;
    XuiListInsertItems(self->hyper.list.handle, 0, total);
    self->hyper.list.inserting = 0;
  }
}
DETIP_NATIVE(sub_825B7140, FrontendSearchListItems__UpdateItems);

// CountryList::CreateInstance(handle, out): a new country list, its entry visual named, room for 43 countries.
// kXuiOk, or kXuiOutOfMemory.
int32_t CountryList__CreateInstance(uiXuiHandle object, void** out) {
  uiCountryList_s* list = AllocInstance<uiCountryList_s>(out);
  if (list == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClassList_c__XuiClassList_c(&list->hyper.list);
  list->hyper.selectionChanged = nullptr;
  list->hyper.entryName[0] = 0;
  list->hyper.tickWhileTransitioning = 0;
  list->hyper.list.vtable = &CountryListVtable()->list;
  libcmt::wcsncpy_s(list->hyper.entryName, 32, u"country_list_entry", 31);
  list->count = 0;
  list->followFocus = 1;
  list->selection = -1;
  list->hyper.tickWhileTransitioning = 1;
  list->settingSelection = 0;
  ds::dsList2ConstructX(&list->countries, static_cast<int32_t>(sizeof(uiCountryListEntry_s)), kCountryListCapacity, 0);
  list->hyper.list.handle = object;
  *out = list;
  return kXuiOk;
}
DETIP_NATIVE(sub_82622358, CountryList__CreateInstance);

// CountryList::vector_deleting_dtor(this, flags): the items deleted, the countries freed, the item blocks of the list
// control let go, the list freed when bit 0 of the flags asks. Returns this.
uiCountryList_s* CountryList__vector_deleting_dtor(uiCountryList_s* self, uint32_t flags) {
  self->hyper.list.vtable = &CountryListVtable()->list;
  const uint32_t shown = self->hyper.list.items->listSize;
  if (static_cast<int32_t>(shown) > 0) {
    XuiListDeleteItems(self->hyper.list.handle, 0, static_cast<int32_t>(shown));
  }
  self->count = 0;
  uint8_t* base = self->countries.base;
  self->countries.listSize = 0;
  self->countries.top = base;
  ds::dsList2Destruct(&self->countries);
  self->hyper.list.vtable = XuiClassList_cGetFuncs();
  FreeInstance(self->hyper.list.items);
  self->hyper.list.items = nullptr;
  if ((flags & 1) != 0) {
    FreeInstance(self);
  }
  return self;
}
DETIP_NATIVE(sub_826238F0, CountryList__vector_deleting_dtor);

// CountryList::_MeInitHyperListUnit(this, unit, item, index): the country's name as html text and the unit marked a
// country (link kind 13). Returns 1.
uint32_t CountryList___MeInitHyperListUnit(uiCountryList_s* self, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t index) {
  auto* country = reinterpret_cast<uiCountryListEntry_s*>(self->countries.base.get() + self->countries.blockSize * index);
  uiXuiHtmlText_s* html = uiXuiHtmlTextCreate();
  item->slots[0].text = html;
  uiTextExpandIconTokens(html, country->text, 0, 0, 8, 0);
  uiXuiHyperListLink_s& link = unit->links[0];
  link.data = 1;
  link.kind = kLinkKindCountry;
  link.shown = 1;
  link.gameId.key = 0xFF;
  link.gameId.id = 0;
  link.gameId.unknown_03 = 0;
  link.gameId.save = 0;
  const uint32_t links = unit->linkCount;
  unit->data.pointer = country;
  if (links < 1) {
    unit->linkCount = 1;
  }
  return 1;
}
DETIP_NATIVE(sub_82623988, CountryList___MeInitHyperListUnit);

// CountryList::OnSetCurrentSelection(this, item): refused (0) while the list does not follow the focus, the player's
// focus is inside it and the code is not setting it; otherwise the hyper list's selection, kept when it is one. Returns
// 1. (Retail reads the player of an uncleared frame slot when the parent has no scene object; natively that is no
// player.)
uint32_t CountryList__OnSetCurrentSelection(uiCountryList_s* self, int32_t item) {
  uiXuiHandle parent = 0;
  uiXuiElementGetParent(self->hyper.list.handle, &parent);
  XuiClass_Scene___MeEnsureXuiClass_Scene();
  void* object = nullptr;
  uiXuiObjectFromHandle(parent, &object);
  const uint32_t player = object != nullptr ? static_cast<const uiXuiScene_s*>(object)->user : 4u;
  uiXuiHandle focus = 0;
  if (player < 4 || player == 255) {
    focus = uiXuiGetFocus(player);
  }
  // Whether the focus is inside the list (Xui::XuiElementIsDescendantEx, sub_826B47F8: the focus's parents are walked,
  // so the list itself does not count).
  uiXuiHandle focusParent = 0;
  const bool focusInList = focus != 0 && uiXuiElementGetParent(focus, &focusParent) >= 0 && uiXuiElementIsDescendant(focusParent, self->hyper.list.handle) != 0;
  if (self->followFocus == 0 && focusInList && self->settingSelection == 0) {
    return 0;
  }
  XuiClassPinataHyperList_c__OnSetCurrentSelection(&self->hyper, item);
  if (item >= 0) {
    self->selection = item;
  }
  return 1;
}
DETIP_NATIVE(sub_82623D30, CountryList__OnSetCurrentSelection);

// CountryList::InitItems(this, destination): the list emptied and refilled from the party map data: the special
// destination alone when there is one ("title" of its loc text, a tutorial entry), else for each of the three groups
// the first country of the group whose chain of hidden countries ends in a shown one (its name from the country loc
// text, its tag, its key 5172 + index). The entry of the destination is selected (the first without one) and kept
// unlinked.
void CountryList__InitItems(uiCountryList_s* self, const uiPartyMapDestination_s* destination) {
  uint8_t aid[8];
  int32_t selection = -1;
  const uint32_t shown = self->hyper.list.items->listSize;
  if (static_cast<int32_t>(shown) > 0) {
    XuiListDeleteItems(self->hyper.list.handle, 0, static_cast<int32_t>(shown));
  }
  ds::dsList2_s* entries = &self->countries;
  self->count = 0;
  self->countries.top = self->countries.base;
  self->countries.listSize = 0;
  const char16_t* entryName = u"country_list_entry";
  const uiPartyMapSpecial_s* first = SpecialEntry(self->mapData);
  if (first != nullptr && OpenRequirements(*first) != nullptr) {
    auto* entry = static_cast<uiCountryListEntry_s*>(ds::dsList2InsertAndClear(entries));
    const uiPartyMapSpecial_s* again = SpecialEntry(self->mapData);
    const uint8_t* locText = again != nullptr ? again->aid10 : nullptr;
    entry->kind = kKindSpecial;
    libcmt::wcsncpy_s(entry->text, 128, uiLocTextGetTextById(locText, "text", "title"), 127);
    entry->linked = 0;
    if (destination != nullptr && destination->type == kKindSpecial) {
      selection = self->count;
    }
    ++self->count;
    entryName = u"tutorial_list_entry";
  } else {
    for (uint32_t group = 0; group < 3; ++group) {
      const uiPartyMapData_s* data = self->mapData;
      int32_t index = 1;
      while (index < static_cast<int32_t>(kPartyMapCountries) && !(data->countries[index].inUse != 0 && static_cast<uint32_t>(data->countries[index].number) == group)) {
        ++index;
      }
      if (index >= static_cast<int32_t>(kPartyMapCountries)) {
        continue;
      }
      while (index != 0) {
        if (data->countries[index].inUse == 0 || ChainHidden(data, index) == 0) {
          break;
        }
        index = ChainNext(data, index);
      }
      if (index == 0) {
        continue;
      }
      auto* entry = static_cast<uiCountryListEntry_s*>(ds::dsList2InsertAndClear(entries));
      entry->kind = kKindCountry;
      entry->index = index;
      game::gameAssetRefGetAid("challengeCountryLoctext", aid);
      const char16_t* text = uiLocTextGetTextById(aid, "country", challenge::challengeGetCountryName(static_cast<uint32_t>(index)));
      libcmt::wcsncpy_s(entry->text, 128, text, 127);
      entry->key = static_cast<uint32_t>(index) + kFirstListCountryKey;
      const uiPartyMapCountry_s& country = self->mapData->countries[index];
      entry->tag = country.inUse != 0 ? country.continent : 0;
      if (destination != nullptr) {
        entry->linked = 1;
        if (destination->type == kKindCountry && index == destination->detail) {
          selection = self->count;
          entry->linked = 0;
        }
      } else {
        entry->linked = 0;
      }
      ++self->count;
    }
  }
  libcmt::wcsncpy_s(self->hyper.entryName, 32, entryName, 31);
  const int32_t count = self->count;
  if (count > 0) {
    self->hyper.list.inserting = 1;
    XuiListInsertItems(self->hyper.list.handle, 0, count);
    self->hyper.list.inserting = 0;
  }
  selection = std::max(0, selection);
  self->settingSelection = 1;
  XuiContainerSetCurSel(self->hyper.list.handle, selection);
  self->settingSelection = 0;
}
DETIP_NATIVE(sub_82623A38, CountryList__InitItems);

// PartyMap::CreateInstance(handle, out): a new party map (scene 31) with its handles cleared. kXuiOk, or
// kXuiOutOfMemory.
int32_t PartyMap__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiPartyMap_s>(object, out, kScenePartyMap, PartyMapVtable(), [](uiPartyMap_s* map) {
    map->cursorButton = 0;
    map->statusText = 0;
    map->acceptedBackground = 0;
    map->map = 0;
    for (uiXuiHandle& flag : map->flags) {
      flag = 0;
    }
    map->speechBubble = 0;
    map->tutorialImage = 0;
    map->noCountriesPanel = 0;
    map->monitor = 0;
    map->screenBack = 0;
    map->backgroundBits = 0;
    map->background = 0;
    map->headGroup = 0;
  });
}
DETIP_NATIVE(sub_82622420, PartyMap__CreateInstance);

// PartyMap::OnDestroy(this): the current set's counts stepped back (never below 0), the cursor deleted, the party map
// activity ended and the map's sound released.
void PartyMap__OnDestroy(uiPartyMap_s* self) {
  const int32_t set = uiGameCanDoGetCurrentSet();
  if (set == 0 || set == 1) {
    int32_t& opened = uiGameCanDoCount(static_cast<uint32_t>(set), 148);
    if (opened > 0) {
      --opened;
    }
    int32_t& total = uiGameCanDoCount(static_cast<uint32_t>(set), 244);
    if (total > 0) {
      --total;
    }
  }
  Free(self->cursor.get());
  self->cursor = nullptr;
  support::supportPinataMsg_Send_SetPlayerActivity(kActivityPartyMap, 0);
  scene::sceneSfxUnitRelease(app::appSceneGetSfx(OwnerScene(self)), &self->sfxUnit);
}
DETIP_NATIVE(sub_82622BE0, PartyMap__OnDestroy);

// PartyMap::OnTick(this, seconds): the cursor ticks, the abilities are updated and a shown speech bubble ticks.
void PartyMap__OnTick(uiPartyMap_s* self, float seconds) {
  JournalCursor__Tick(self->cursor, seconds);
  PartyMap___MeUpdateAbilities(self);
  if (uiXuiElementIsShown(self->speechBubble) != 0) {
    XuiClass_SpeechBubble__OnTick(self->speechBubbleObject, seconds);
  }
}
DETIP_NATIVE(sub_82622CE8, PartyMap__OnTick);

// PartyMap::OnControlNavigate(this, to, from): navigation to a hidden element stays (returns from); navigation onto
// the country list puts its kept selection back. Returns to otherwise.
uiXuiHandle PartyMap__OnControlNavigate(uiPartyMap_s* self, uiXuiHandle to, uiXuiHandle from) {
  if (uiXuiHandleIsValid(to) != 0 && XuiMessages_XuiElementIsShown(to) == 0) {
    return from;
  }
  uiCountryList_s* list = self->countryList;
  if (to == list->hyper.list.handle && list->selection >= 0) {
    list->settingSelection = 1;
    XuiContainerSetCurSel(list->hyper.list.handle, list->selection);
    list->settingSelection = 0;
  }
  return to;
}
DETIP_NATIVE(sub_82622D48, PartyMap__OnControlNavigate);

// PartyMap::_MeCountriesReady(this, a, failed) (name proposed): the countries in, the owner told and the list filled
// (unless they failed); no destination pip open any more.
void PartyMap___MeCountriesReady(uiPartyMap_s* self, uint32_t, uint32_t failed) {
  if (failed == 0) {
    if (self->countriesReady != nullptr) {
      self->countriesReady(self->owner, &self->destination, failed);
    }
    CountryList__InitItems(self->countryList, &self->destination);
  }
  self->destinationPip = 0xFFFFFFFFu;
}
DETIP_NATIVE(sub_82623058, PartyMap___MeCountriesReady);

// uiXuiIngamePartyMapRegisterClasses(): PartyMap (a XuiScene) and CountryList (a XuiList) registered, then the pip
// params copied from their asset.
void uiXuiIngamePartyMapRegisterClasses() {
  const uiXuiClassRegistration_s classes[] = {
      {u"PartyMap", u"XuiScene", PartyMap__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_partyMapClass},
      {u"CountryList", u"XuiList", CountryList__CreateInstance, JournalVillageGossipList__DestroyInstance, &g_countryListClass},
  };
  RegisterClasses(classes);
  uint8_t aid[8];
  game::gameAssetRefGetAid("pipParams", aid);
  const auto* params = static_cast<const uiXuiSpeechBubbleParams_s*>(asset::assetManOpen_821D1CD0(aid));
  std::memcpy(g_pipParams, params, sizeof(uiXuiSpeechBubbleParams_s));
  asset::assetManCloseUnitX(asset::meFindUnitByData(params));
}
DETIP_NATIVE(sub_82623E18, uiXuiIngamePartyMapRegisterClasses);

const uint8_t* PartyMapGetPipParams() {
  return g_pipParams;
}

// PartyMap::RefreshClassHandle(element, item, unit, position, x, y, z): the lists' selection callback, passing the
// change on to the party map the list sits in.
void PartyMap__RefreshClassHandle(uiXuiHandle element, uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float x, float y, float z) {
  uiXuiHandle parent = 0;
  uiXuiElementGetParent(element, &parent);
  auto* map = static_cast<uiPartyMap_s*>(ObjectOfClass(parent, g_partyMapClass, u"PartyMap", u"XuiScene"));
  PartyMap__SelectionChanged(map, element, item, unit, position, x, y, z);
}
DETIP_NATIVE(sub_82623FB8, PartyMap__RefreshClassHandle);

// XuiMessage(msg) with the message id 17 folded in: the message cleared, its size and id set.
void XuiMessages_XuiMessageShowstateHeader(uiXuiMessage_s* msg) {
  *msg = uiXuiMessage_s{};
  msg->size = static_cast<uint32_t>(sizeof(uiXuiMessage_s));
  msg->id = kMsgGetShowstate;
}
DETIP_NATIVE(sub_82624070, XuiMessages_XuiMessageShowstateHeader);

// XuiMessageGetShowstate(msg, data): a get show state message answering into data (four bytes).
void XuiMessages_XuiMessageGetShowstate(uiXuiMessage_s* msg, uint32_t* data) {
  XuiMessages_XuiMessageShowstateHeader(msg);
  uiXuiMessageExtra(msg, data, static_cast<uint32_t>(sizeof(*data)));
}
DETIP_NATIVE(sub_826240E0, XuiMessages_XuiMessageGetShowstate);

// XuiElementIsShown(handle): the element's answer to a get show state message. (The original's answer is a frame slot
// nothing clears; natively it starts at 0.)
uint32_t XuiMessages_XuiElementIsShown(uiXuiHandle handle) {
  uint32_t shown = 0;
  uiXuiMessage_s msg;
  XuiMessages_XuiMessageGetShowstate(&msg, &shown);
  uiXuiSendMessage(handle, &msg);
  return shown;
}
DETIP_NATIVE(sub_826240A0, XuiMessages_XuiElementIsShown);

// PartyMap::SelectionChanged(this, element, a, item, position, x, y, z): the cursor sent to the selected entry (lit
// while it is live); on the country list the country becomes the current destination (the go action 27 for a
// country), on the requirements list the unit is kept (action 26). Then the abilities.
void PartyMap__SelectionChanged(uiPartyMap_s* self, uiXuiHandle element, uiXuiListItem_s*, uiXuiHyperListUnit_s* item, const ml::mlVec2* position, float x, float y, float z) {
  const uiXuiHyperListLink_s& link = item->links[item->selected];
  const uint32_t live = link.shown != 0 && link.kind != 0 ? 1u : 0u;
  JournalCursor_s* cursor = self->cursor;
  if (cursor != nullptr) {
    JournalCursor__SetWanted(cursor, 0, 1, position, x, y, z, 1.0, live, static_cast<uint32_t>(self->cursorLit), 1);
    XuiElementSetShow(self->cursorButton, 1);
    self->cursorLit = 0;
  }
  self->live = static_cast<int32_t>(live);
  if (element == self->countryList->hyper.list.handle) {
    const auto* country = static_cast<const uiCountryListEntry_s*>(item->data.pointer.get());
    PartyMap___MeSetCurrentDestination(self, country->kind, static_cast<uint32_t>(country->index), live);
    self->selectedUnit = nullptr;
    const uint32_t action = country->kind == kKindCountry ? 27u : 0u;
    XuiClass_Scene_Pinata___MeSetActions(&self->scene, action);
  } else if (element == self->requirementsList->hyper.list.handle) {
    self->selectedUnit = item;
    XuiClass_Scene_Pinata___MeSetActions(&self->scene, 26);
  }
  PartyMap___MeUpdateAbilities(self);
}
DETIP_NATIVE(sub_826230B8, PartyMap__SelectionChanged);

// PartyMap::_MeSetCurrentDestination(this, kind, index, live): leaving a country lets its label play "Normal"; a
// country (kind 2) plays "Selected", shows its requirements while live (else none) and its description, with the
// labels shown and the tutorial image hidden; the special destination (kind 3) shows its requirements and description
// with the labels hidden and the tutorial image shown.
void PartyMap___MeSetCurrentDestination(uiPartyMap_s* self, int32_t kind, uint32_t index, uint32_t live) {
  uint8_t aidA[8];
  uint8_t aidB[8];
  if (self->destination.type == kKindCountry) {
    XuiClass_Scene___MePlayNamedFrames(&self->scene.scene, CountryLabel(self, static_cast<uint32_t>(self->destination.detail)), u"Normal", u"NormalEnd", 0);
  }
  self->destination.type = kind;
  if (kind == kKindCountry) {
    self->destination.detail = static_cast<int32_t>(index);
    XuiClass_Scene___MePlayNamedFrames(&self->scene.scene, CountryLabel(self, index), u"Selected", u"SelectedEnd", 1);
    const uiPartyMapCountry_s& country = self->mapData->countries[index];
    const uint8_t* locText = country.inUse != 0 ? country.openAid : nullptr;
    if (live != 0) {
      const requirements::reqAnimal_Structure_s* reqs = country.inUse != 0 ? OpenRequirements(country) : nullptr;
      ShowRequirements(self, reqs, locText, aidA, aidB);
    } else {
      XuiClassPinataReqsList_c___MeClearReqs(self->requirementsList);
    }
    ShowDescription(self, locText);
    XuiElementSetShow(self->map, 1);
    XuiElementSetShow(self->tutorialImage, 0);
    return;
  }
  if (kind != kKindSpecial) {
    return;
  }
  const uiPartyMapData_s* data = self->mapData;
  const uiPartyMapSpecial_s* special = SpecialEntry(data);
  const uint8_t* requirements = special != nullptr ? special->aid10 : nullptr;
  const uiPartyMapSpecial_s* again = SpecialEntry(data);
  const requirements::reqAnimal_Structure_s* reqs = again != nullptr ? OpenRequirements(*again) : nullptr;
  ShowRequirements(self, reqs, requirements, aidB, aidA);
  ShowDescription(self, requirements);
  XuiElementSetShow(self->map, 0);
  XuiElementSetShow(self->tutorialImage, 1);
}
DETIP_NATIVE(sub_82623628, PartyMap___MeSetCurrentDestination);

// PartyMap::_MeUpdateAbilities(this): the owner's callback (when there is one) says what is possible; changed
// countries refill the list and are shown again: without countries everything fades and the no countries panel (or in
// just for fun the completed status) shows, else the status text by the challenge, and each country's flag shows while
// the player's state for it is below 5. Then on the requirements list focus moves to the country list or the journal
// ability (117) follows the live flag; elsewhere the back (80), take (85) and go (84) abilities follow the answers.
void PartyMap___MeUpdateAbilities(uiPartyMap_s* self) {
  uint32_t back = 0;
  uint32_t take = 0;
  uint32_t changed = 0;
  uint32_t info = 0;
  uint32_t go = 0;
  uint32_t selection = 0;
  if (self->abilities != nullptr) {
    self->abilities(self->owner, &self->destination, &back, &take, &go, &selection, &changed, &info);
    self->countryList->followFocus = static_cast<int32_t>(selection);
    bool refresh = false;
    if (changed != 0) {
      CountryList__InitItems(self->countryList, &self->destination);
      refresh = changed != 0;
    }
    if (refresh || self->countriesChanged != 0) {
      if (self->countryList->count == 0) {
        const uiXuiHandle faded[] = {self->requirementsList->hyper.list.handle, self->acceptedBackground, self->map, self->cursorButton, self->speechBubble, self->headGroup};
        for (const uiXuiHandle element : faded) {
          uiXuiElementSetOpacity(element, 0.0f);
        }
        uiXuiElementSetOpacity(self->countryList->hyper.list.handle, 0.0f);
        if (player::playerInstGetJustForFunFlag() != 0) {
          XuiClass_Scene_Pinata__SetElementLocText(&self->scene, &self->statusText, "statusCompletedChallenges");
        } else {
          for (const uiXuiHandle element : {self->monitor, self->screenBack, self->statusText, self->backgroundBits, self->background}) {
            uiXuiElementSetOpacity(element, 0.0f);
          }
          XuiElementSetShow(self->noCountriesPanel, 1);
        }
        self->live = 0;
      } else {
        const char* status = "statusNoChallenge";
        const uiXuiHandle list = self->requirementsList->hyper.list.handle;
        if (info != 0) {
          XuiElementSetShow(list, 1);
          XuiElementSetShow(self->acceptedBackground, 1);
          status = "statusAcceptedChallenge";
        } else {
          XuiElementSetShow(list, 0);
          XuiElementSetShow(self->acceptedBackground, 0);
          const uiPartyMapSpecial_s* special = SpecialEntry(self->mapData);
          if (special != nullptr && OpenRequirements(*special) != nullptr) {
            status = "statusNoTutorialChallenge";
          }
        }
        XuiClass_Scene_Pinata__SetElementLocText(&self->scene, &self->statusText, status);
      }
      for (uint32_t index = 0; index < kPartyMapCountryCount; ++index) {
        uiXuiHandle image = 0;
        uiXuiElementGetChildById(self->flags[index], u"XuiImage1", &image);
        player::playerInst_s* player = player::playerInstGetCurrentPlayer();
        uint32_t show = 1;
        if (player != nullptr) {
          uiObjMsgCountryState_s msg;
          obj::objMsgInit(&msg.head, kMsgCountryState);
          msg.state = 0;
          msg.key = index + kFirstCountryKey;
          player::playerInstSendMessage(player, &msg);
          show = msg.state < 5 ? 1u : 0u;
        }
        XuiElementSetShow(image, show);
      }
      self->countriesChanged = 0;
    }
  }
  const auto ability = [self](uint32_t index) -> int32_t {
    const uint32_t* abilities = self->scene.abilities;
    return abilities != nullptr ? static_cast<int32_t>(abilities[index]) : 0;
  };
  if (self->selectedUnit != nullptr) {
    if (changed != 0 && info == 0) {
      uiXuiElementSetFocus(self->countryList->hyper.list.handle, self->scene.scene.user);
    } else if (ability(kAbilityJournal) != self->live) {
      XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityJournal, static_cast<uint32_t>(self->live));
    }
    return;
  }
  const uint32_t canBack = static_cast<uint32_t>(self->live) & back;
  if (static_cast<int32_t>(canBack) != ability(kAbilityBack)) {
    XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityBack, canBack);
  }
  const uint32_t notStarted = self->partyStarted == 0 ? 1u : 0u;
  const uint32_t canTake = notStarted & static_cast<uint32_t>(self->live) & take;
  if (static_cast<int32_t>(canTake) != ability(kAbilityTake)) {
    XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityTake, canTake);
  }
  const uint32_t canGo = static_cast<uint32_t>(self->live) & go;
  if (static_cast<int32_t>(canGo) != ability(kAbilityGo)) {
    XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityGo, canGo);
  }
}
DETIP_NATIVE(sub_82623200, PartyMap___MeUpdateAbilities);

// PartyMap::GameMessageHandler(this, msg): an app scene promoted from the journal (672) is handled by the scene; with
// no destination pip open a ui action: 80 starts the party (the owner told 1 with the destination), 81 goes back (told
// 2) to the scene it came from (else closes), 82 closes (told 3), 84 sends the destination to the countries callback,
// 85 asks the character pip (173, line 35) whose close refills the countries, 117 opens the journal page of the
// selected unit. Then the scene's own handling; with a pip open the message is left alone.
void PartyMap__GameMessageHandler(uiPartyMap_s* self, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id == kMsgPromotedFromJournal) {
    XuiClass_Scene_Pinata___MeHandleAppScenePromotedFromJournal(&self->scene, msg);
    XuiClass_Scene_Pinata__GameMessageHandler(&self->scene, msg);
    return;
  }
  if (id != kMsgUiAction) {
    XuiClass_Scene_Pinata__GameMessageHandler(&self->scene, msg);
    return;
  }
  if (static_cast<int32_t>(self->destinationPip) != -1) {
    return;
  }
  auto* action = reinterpret_cast<uiObjMsgUiAction_s*>(msg);
  switch (action->action != nullptr ? *action->action : kNoAction) {
    case 80:
      Answer(self, 1, &self->destination);
      self->partyStarted = 1;
      break;
    case 81: {
      Answer(self, 2, nullptr);
      const uint32_t backTo = static_cast<uint32_t>(self->scene.scene.childScene);
      if (static_cast<int32_t>(backTo) != -1 && backTo != kFreedHandle && (backTo & 0xFFFF0000u) < kHandleLimit) {
        XuiClass_Scene__NavigateBackToScene(&self->scene.scene, backTo);
      } else {
        XuiClass_Scene__Close(&self->scene.scene);
      }
      break;
    }
    case 82:
      Answer(self, 3, nullptr);
      XuiClass_Scene__Close(&self->scene.scene);
      break;
    case 84:
      if (self->countriesReady != nullptr) {
        self->countriesReady(self->owner, &self->destination, 1);
      }
      break;
    case 85:
      self->destinationPip = game::gameEventSendCharacterFromTablePipCallback(173, 35, 0, self->scene.scene.owner.get(), 0, CountriesReadyFromPip, self, 0xFFFFFFFFu);
      break;
    case 117:
      if (self->scene.scene.focusGiven != 0) {
        XuiFocusManager___MeRemoveHandle(self->scene.scene.system->focusManager, self->scene.scene.id);
        self->scene.scene.focusGiven = 0;
      }
      uiSystemPinataOpenJournalPageForHyperListUnit(self->selectedUnit, self->scene.scene.id, 1);
      break;
    default:
      XuiClass_Scene_Pinata__GameMessageHandler(&self->scene, msg);
      return;
  }
  action->handled = 1;
  XuiClass_Scene_Pinata__GameMessageHandler(&self->scene, msg);
}
DETIP_NATIVE(sub_82622DD0, PartyMap__GameMessageHandler);

// PartyMap::OnInit(this, params): the owner's callbacks and map data kept, every element found (the 22 country labels,
// the 7 region trophies hidden, the speech bubble, the status text set to the completed challenges), the cursor made,
// the country list filled from the params and the requirements list hidden, the current set's counts stepped up, the
// party map activity started and the menu sound requested. Returns 1.
uint32_t PartyMap__OnInit(uiPartyMap_s* self, const uiPartyMapInit_s* params) {
  char16_t* buffer = uiTextBuffer();
  uiXuiHandle listHandle = 0;
  uiXuiHandle reqsHandle = 0;
  uiXuiHandle countries = 0;
  uiXuiHandle found = 0;
  self->owner = params->context;
  self->answer = params->finished;
  self->countriesReady = params->skip;
  self->abilities = params->abilities;
  self->destination.type = kDestinationNone;
  self->destination.detail = 0;
  self->mapData = static_cast<uiPartyMapData_s*>(params->reqs.get());
  self->selectedUnit = nullptr;
  self->live = 0;
  self->destinationPip = 0xFFFFFFFFu;
  self->partyStarted = 0;
  // XuiClass_Scene +360: the scene pauses the scene timer while it has the focus (stage 1 says only that the scene's
  // OnInit sets it).
  self->scene.scene.pauseSceneTimer = 1;
  uiXuiHandle bubbleHandle = 0;
  uiXuiHandle statusText = 0;

  // The elements of the scene.
  uiXuiElementGetChildById(self->scene.scene.handle, u"head_group", &self->headGroup);
  uiXuiElementGetChildById(self->scene.scene.handle, u"countryList", &listHandle);
  uiXuiElementGetChildById(self->scene.scene.handle, u"reqsList", &reqsHandle);
  uiXuiElementGetChildById(self->scene.scene.handle, u"button_Cursor", &self->cursorButton);
  uiXuiElementGetChildById(self->scene.scene.handle, u"statusText", &self->statusText);
  uiXuiElementGetChildById(self->scene.scene.handle, u"acceptedBackground", &self->acceptedBackground);
  uiXuiElementGetChildById(self->scene.scene.handle, u"finished", &self->noCountriesPanel);
  uiXuiElementGetChildById(self->scene.scene.handle, u"monitor", &self->monitor);
  uiXuiElementGetChildById(self->scene.scene.handle, u"screenBack", &self->screenBack);
  uiXuiElementGetChildById(self->scene.scene.handle, u"backgroundBits", &self->backgroundBits);
  uiXuiElementGetChildById(self->scene.scene.handle, u"background", &self->background);
  uiXuiTextElementSetText(self->statusText, u"");
  XuiElementSetShow(self->acceptedBackground, 0);
  self->countriesChanged = 1;
  uiXuiElementGetChildById(self->scene.scene.handle, u"map", &self->map);
  uiXuiElementGetChildById(self->map, u"countries", &countries);
  for (uint32_t country = 0; country < kPartyMapCountryCount; ++country) {
    gl::glStringUnicodePrintf(buffer, kTextChars, u"%hs", challenge::challengeGetCountryName(country + 1));
    uiXuiElementGetChildById(countries, buffer, &self->flags[country]);
  }
  uiXuiElementGetChildById(self->map, u"continentTrophies", &found);
  const uiXuiHandle trophies = found;
  for (uint32_t region = 0; region < kRegionCount; ++region) {
    found = 0;
    gl::glStringUnicodePrintf(buffer, kTextChars, u"%hs", challenge::challengeGetRegionName(region + 1));
    uiXuiElementGetChildById(trophies, buffer, &found);
    XuiElementSetShow(found, 0);
  }

  // The speech bubble of the destination. (Each object lookup here lands in the original's slot of the handle found
  // before it, so a failed lookup keeps that handle as the object; natively it is null.)
  uiXuiElementGetChildById(self->scene.scene.handle, u"special", &self->speechBubble);
  uiXuiElementGetChildById(self->headGroup, u"tutorialImage", &self->tutorialImage);
  uiXuiElementGetChildById(self->speechBubble, u"specialDescription", &bubbleHandle);
  self->speechBubbleObject = ObjectOfClass(bubbleHandle, g_speechBubbleClass, u"XuiClass_SpeechBubble", u"XuiHtmlControl");
  XuiElementSetShow(self->map, 0);
  XuiElementSetShow(self->speechBubble, 0);
  XuiElementSetShow(self->tutorialImage, 0);
  uiXuiElementGetChildById(self->noCountriesPanel, u"statusText", &statusText);
  XuiClass_Scene_Pinata__GetTextForElement(&self->scene, buffer, kTextChars, &statusText, "statusCompletedChallenges");
  uiXuiTextElementSetText(statusText, buffer);

  // The cursor. Retail quirk: its fields are set even when its allocation failed (at address 0); natively they are
  // set only on a cursor.
  void* memory = Allocate(JournalCursorSize());
  JournalCursor_s* cursor = memory != nullptr ? JournalCursor__JournalCursor(static_cast<JournalCursor_s*>(memory), self->cursorButton, nullptr) : nullptr;
  self->cursor = cursor;
  if (cursor != nullptr) {
    JournalCursorSetLit(cursor, 1);
    JournalCursorSetWantedOpacity(cursor, 1.0f);
  }
  XuiElementSetShow(self->cursorButton, 0);
  self->cursorLit = 1;

  // The country list, filled from the params, and the requirements list, hidden.
  auto* list = static_cast<uiCountryList_s*>(ObjectOfClass(listHandle, g_countryListClass, u"CountryList", u"XuiList"));
  self->countryList = list;
  list->goal = params->goal;
  list->mapData = static_cast<uiPartyMapData_s*>(params->reqs.get());
  CountryList__InitItems(self->countryList, params->destination);
  self->countryList->hyper.selectionChanged = PartyMap__RefreshClassHandle;
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityBack, 0);
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityTake, 0);
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityGo, 0);
  auto* requirements = static_cast<uiXuiReqsList_s*>(ObjectOfClass(reqsHandle, g_reqsListClass, u"XuiClassPinataReqsList_c", u"XuiList"));
  self->requirementsList = requirements;
  requirements->hyper.selectionChanged = PartyMap__RefreshClassHandle;
  XuiElementSetShow(self->requirementsList->hyper.list.handle, 0);

  // The current set's counts stepped up, as OnDestroy steps them back.
  const int32_t set = uiGameCanDoGetCurrentSet();
  if (set == 0 || set == 1) {
    uiGameCanDoCount(static_cast<uint32_t>(set), 148) += 1;
    uiGameCanDoCount(static_cast<uint32_t>(set), 244) += 1;
  }
  self->scene.scene.vtable->onControlNavigate(&self->scene.scene, 0, 0);

  // The party map activity started for the player the pinata code talks to (supportPinataMsg_Send_SetPlayerActivity
  // inlined).
  player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  if (player != nullptr) {
    uiObjMsgPlayerActivity_s msg;
    obj::objMsgInit(&msg.head, kMsgPlayerActivity);
    msg.on = 1;
    msg.activity = kActivityPartyMap;
    player::playerInstSendMessage(player, &msg);
  }

  // The menu sound: its unit cleared and set up, the cue's token requested at full volume.
  char cue[kCueBytes];
  std::memset(cue, 0, sizeof(cue));
  std::memcpy(cue, "XACT_CUE_MENU_COMPUTER_MENU", 28);
  gl::glMemClear1(&self->sfxUnit, 0, sizeof(self->sfxUnit));
  self->sfxUnit.isFirstFrame = 1;
  self->sfxUnit.sfxRef = 0;
  self->sfxUnit.rpc.variable[0] = 0;
  self->sfxUnit.rpc.value = -1.0f;
  app::appScene_s* scene = OwnerScene(self);
  const uint32_t token = audio::audioCueIdGetToken(cue);
  scene::sceneSfxUnitRequestHash(app::appSceneGetSfx(scene), &self->sfxUnit, 0, nullptr, &token, 1, nullptr, 0, 1.0f);
  return 1;
}
DETIP_NATIVE(sub_826224E0, PartyMap__OnInit);

}  // namespace detip::native::ui
