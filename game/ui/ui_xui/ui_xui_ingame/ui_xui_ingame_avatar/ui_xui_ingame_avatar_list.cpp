// ui_xui_ingame_avatar_list, native: AvatarList, the list shown over an avatar, its list control AvatarList_List, and
// their registration.

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/ds/ds_list2.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "lib/crt/crt.h"
#include "ml/ml_fpu.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kLocatorOverHead = 17;  // the locator type the list rises to
constexpr float kRowHeight = 45.0f;
constexpr float kSettled = 0.01f;    // 0x3C23D70A
constexpr float kRiseSpeed = 100.0f; // a second

uiXuiClassStatics_s g_avatarListClass;      // 0x83D1FA14, 0x83D1FA10
uiXuiClassStatics_s g_avatarListListClass;  // 0x83D1FA1C, 0x83D1FA18

// Whether a float is infinite or NaN (all exponent bits set), as the list tests its height.
bool IsNotFinite(float value) {
  return (std::bit_cast<uint32_t>(value) & 0x7F800000u) == 0x7F800000u;
}

// vtbl_AvatarList_List: the list control's table with the hyper list's message map, the entries' destructor, item
// texts and count.
const uiXuiListFuncs_s* AvatarListListVtable() {
  return ClassTable<uiXuiListFuncs_s>([](uiXuiListFuncs_s& table) {
    table = *XuiClassList_cGetFuncs();
    table.impl.dispatchMessageMap = XuiClassPinataHyperList_c__DispatchMessageMap;
    table.deletingDestructor = +[](void* list, uint32_t flags) -> void* { return AvatarList_List__vector_deleting_dtor(static_cast<uiAvatarListList_s*>(list), flags); };
    table.initListItem = +[](void* list, uint32_t index, uiXuiListItem_s* item) { return static_cast<int32_t>(AvatarList_List__InitListItem(static_cast<uiAvatarListList_s*>(list), index, item)); };
    table.getItemCount = +[](void* list) { return static_cast<int32_t>(AvatarList_List__GetItemCount(static_cast<uiAvatarListList_s*>(list))); };
  });
}

// vtbl_AvatarList: the avatar display's table with the list's init, y offset and update.
const uiAvatarDisplayVtable_s* AvatarListVtable() {
  return ClassTable<uiAvatarDisplayVtable_s>([](uiAvatarDisplayVtable_s& table) {
    table = *AvatarDisplay_GetVtable();
    table.scene.onInit = +[](uiXuiScene_s* scene, void* params) { return AvatarList__OnInit(SceneAs<uiAvatarList_s>(scene), static_cast<const uiAvatarCountInit_s*>(params)); };
    table.getYOffset = +[](uiAvatarDisplay_s* display) { return AvatarList___MeGetYOffset(reinterpret_cast<uiAvatarList_s*>(display)); };
    table.updateDisplay = +[](uiAvatarDisplay_s* display) { AvatarList__UpdateDisplay(reinterpret_cast<uiAvatarList_s*>(display)); };
  });
}

// An entry block of the list control's entries.
Ptr<void>* EntryAt(ds::dsList2_s* entries, uint32_t index) {
  return reinterpret_cast<Ptr<void>*>(entries->base.get() + entries->blockSize * index);
}

}  // namespace

// AvatarList_List::CreateInstance(hObj, out): a new avatar list control. kXuiOk, or kXuiOutOfMemory.
int32_t AvatarList_List__CreateInstance(uiXuiHandle object, void** out) {
  uiAvatarListList_s* list = AllocInstance<uiAvatarListList_s>(out);
  if (list == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClassList_c__XuiClassList_c(&list->list);
  list->entries = nullptr;
  list->count = 0;
  list->capacity = 0;
  list->list.vtable = AvatarListListVtable();
  list->list.handle = object;
  *out = list;
  return kXuiOk;
}
DETIP_NATIVE(sub_825DFDA0, AvatarList_List__CreateInstance);

// AvatarList::CreateInstance(hObj, out): a new avatar list (scene 4). kXuiOk, or kXuiOutOfMemory.
int32_t AvatarList__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiAvatarList_s>(object, out, 4, AvatarListVtable(), [](uiAvatarList_s* scene) { scene->listChild = 0; });
}
DETIP_NATIVE(sub_825DFE20, AvatarList__CreateInstance);

// AvatarList::_MeGetYOffset(this): its height, 0 for an infinite or NaN one.
float AvatarList___MeGetYOffset(uiAvatarList_s* self) {
  const float height = self->shown;
  if (IsNotFinite(height)) {
    return 0.0f;
  }
  return height;
}
DETIP_NATIVE(sub_825E0108, AvatarList___MeGetYOffset);

// AvatarList_List::vector_deleting_dtor(this, flags): its entries destroyed and freed, then the XuiClassList_c part
// (its items freed), and the list freed when bit 0 of flags is set. Returns this.
uiAvatarListList_s* AvatarList_List__vector_deleting_dtor(uiAvatarListList_s* self, uint32_t flags) {
  ds::dsList2_s* entries = self->entries;
  self->list.vtable = AvatarListListVtable();
  if (entries != nullptr) {
    ds::dsList2Destruct(entries);
    FreeInstance(entries);
    self->entries = nullptr;
  }
  self->count = 0;
  self->capacity = 0;
  ds::dsList_s* items = self->list.items;
  self->list.vtable = XuiClassList_cGetFuncs();
  FreeInstance(items);
  self->list.items = nullptr;
  if ((flags & 1) != 0) {
    FreeInstance(self);
  }
  return self;
}
DETIP_NATIVE(sub_825E0260, AvatarList_List__vector_deleting_dtor);

// AvatarList_List::OnInitEx(this, entry): an entry added and its item inserted at the end of the list.
void AvatarList_List__OnInitEx(uiAvatarListList_s* self, void* entry) {
  *static_cast<Ptr<void>*>(ds::dsList2Insert(self->entries)) = entry;
  ds::dsList_s* items = self->list.items;
  const uiXuiHandle handle = self->list.handle;
  self->list.inserting = 1;
  ++self->count;
  XuiListInsertItems(handle, static_cast<int32_t>(items->listSize), 1);
  self->list.inserting = 0;
}
DETIP_NATIVE(sub_825E02F0, AvatarList_List__OnInitEx);

// The avatar list's entry count (name proposed: AvatarList_List::GetItemCount)(this).
uint32_t AvatarList_List__GetItemCount(uiAvatarListList_s* self) {
  return self->count;
}
DETIP_NATIVE(sub_825E04D0, AvatarList_List__GetItemCount);

// AvatarList_List::RemoveEntry (name proposed)(this, entry): every entry equal to `entry` taken out of the list (the
// blocks after it moved down) and its item deleted. Retail quirk: the walk steps on after a removal, so of two equal
// entries in a row the second stays.
void AvatarList_List__RemoveEntry(uiAvatarListList_s* self, void* entry) {
  for (uint32_t i = 0; i < self->count; ++i) {
    ds::dsList2_s* list = self->entries;
    uint8_t* block = reinterpret_cast<uint8_t*>(EntryAt(list, i));
    if (reinterpret_cast<Ptr<void>*>(block)->get() != entry) {
      continue;
    }
    uint8_t* end = list->top.get() - list->blockSize;
    if (block < end) {
      const uint32_t size = list->blockSize;
      std::memmove(block, block + size, static_cast<size_t>(end - block));
    }
    list->listSize = static_cast<uint16_t>(list->listSize - 1u);
    list->top = list->top.get() - list->blockSize;
    const uiXuiHandle handle = self->list.handle;
    const uint32_t count = self->count;
    self->list.inserting = 1;
    self->count = count - 1;
    XuiListDeleteItems(handle, static_cast<int32_t>(i), 1);
    self->list.inserting = 0;
  }
}
DETIP_NATIVE(sub_825E0360, AvatarList_List__RemoveEntry);

// AvatarList_List::InitListItem(this, index, item): the item's text, the avatar's own name or its species name (35
// characters at most), or "Empty" past the end of the list. Returns 1.
uint32_t AvatarList_List__InitListItem(uiAvatarListList_s* self, uint32_t index, uiXuiListItem_s* item) {
  char16_t name[40];
  const char16_t* text = u"Empty";
  if (index < self->count) {
    const auto* avatar = static_cast<const avatar::avatarInst_s*>(EntryAt(self->entries, index)->get());
    const char16_t* shown = pinatajuice::pinatajuiceStatusGetUserDefinedNameAndStatus(pinatajuice::JuiceOf(avatar));
    if (shown == nullptr) {
      shown = pinataobj::pinataobjGetLocName(avatar->_pinata.tag);
    }
    libcmt::wcsncpy_s(name, 36, shown, 35);
    text = name;
  }
  uiXuiClassListItemSetText(item, 0, text);
  return 1;
}
DETIP_NATIVE(sub_825E0430, AvatarList_List__InitListItem);

// meListChanged(avatar, entry, added): the avatar's list (the AvatarList whose id its juice's display keeps) gets the
// entry added or removed.
void meListChanged(avatar::avatarInst_s* avatar, void* entry, uint32_t added) {
  const uint32_t id = static_cast<uint32_t>(pinatajuice::JuiceOf(avatar)->display.unknown_24);
  uiXuiSystem_s* system = uiSystemInstGetXuiSystem();
  if (system == nullptr) {
    return;
  }
  const uiXuiHandle object = uiXuiHandleManagerGetObj(system->handleManager, id);
  if (uiXuiHandleIsValid(object) == 0) {
    return;
  }
  auto* scene = static_cast<uiAvatarList_s*>(ObjectOfClass(object, g_avatarListClass, u"AvatarList", u"XuiScene"));
  uiAvatarListList_s* list = scene->list;
  if (added != 0) {
    AvatarList_List__OnInitEx(list, entry);
  } else {
    AvatarList_List__RemoveEntry(list, entry);
  }
}
DETIP_NATIVE(sub_825E04D8, meListChanged);

// AvatarList::OnInit(this, initData): the list element and its list control found, the avatar display's init, then
// the list filled with the avatar's entries (as many as the init data's count, from the juice's getter) and told of
// changes through meListChanged; it rises to the avatar's locator 17 when it has one (height mode 4), else by half its
// height (mode 2), and is placed at once on its first update. Returns 1.
uint32_t AvatarList__OnInit(uiAvatarList_s* self, const uiAvatarCountInit_s* initData) {
  uiXuiElementGetChildById(self->display.scene.scene.handle, u"list_Items", &self->listChild);
  const uiXuiHandle child = self->listChild;
  self->list = static_cast<uiAvatarListList_s*>(ObjectOfClass(child, g_avatarListListClass, u"AvatarList_List", u"XuiList"));
  AvatarDisplay__OnInit(&self->display, &initData->display);
  avatar::avatarInst_s* avatar = self->display.avatar;
  uiAvatarListList_s* list = self->list;
  const uint32_t capacity = initData->count;
  list->avatar = avatar;
  list->capacity = capacity;
  auto* entries = static_cast<ds::dsList2_s*>(gl::glMemAlloc(sizeof(ds::dsList2_s)));
  ds::dsList2ConstructX(entries, static_cast<int32_t>(sizeof(Ptr<void>)), static_cast<int32_t>(capacity), 0);
  list->entries = entries;
  pinatajuice::pinatajuiceInstSetListChanged(pinatajuice::JuiceOf(list->avatar), meListChanged);
  for (uint32_t index = 0; index < list->capacity; ++index) {
    const pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(list->avatar);
    const pinatajuice::pinatajuiceListEntryFunc getEntry = pinatajuice::pinatajuiceInstGetListEntry(juice);
    if (getEntry != nullptr) {
      void* entry = getEntry(juice->avatar, index);
      if (entry != nullptr) {
        AvatarList_List__OnInitEx(list, entry);
      }
    }
  }
  const db::dbLocatorUnit_s* locator = avatar::avatarModelLocatorGetFirst(self->display.avatar, kLocatorOverHead);
  self->display.locator = locator;
  self->display.heightMode = locator != nullptr ? 4 : 2;
  self->shown = std::numeric_limits<float>::quiet_NaN();
  self->display.scene.scene.takesFocus = 0;
  reinterpret_cast<const uiAvatarDisplayVtable_s*>(self->display.scene.scene.vtable.get())->updateDisplay(&self->display);
  return 1;
}
DETIP_NATIVE(sub_825DFE98, AvatarList__OnInit);

// AvatarList::UpdateDisplay(this): the list rises above its avatar by a row (45) for each entry; its y is set at once
// the first time (while NaN or infinite), else moves toward that at 100 a second, settling within 0.01.
void AvatarList__UpdateDisplay(uiAvatarList_s* self) {
  uiAvatarListList_s* list = self->list;
  const int32_t count = list->list.vtable->getItemCount(&list->list);
  const float shown = self->shown;
  const float wanted = -(static_cast<float>(count) * kRowHeight);
  self->wanted = wanted;
  if (IsNotFinite(shown)) {
    self->shown = wanted;
    return;
  }
  if (!(shown < wanted - kSettled) && !(shown > wanted + kSettled)) {
    return;
  }
  const float current = self->shown;
  const float gap = wanted - current;
  const float maxStep = app::appGetDeltaTick() * kRiseSpeed;
  const float beyond = std::fabs(gap) - maxStep;
  const float step = beyond >= 0.0f ? maxStep : 0.0f;
  const float signedStep = wanted >= current ? step : -step;
  const float moved = signedStep + current;
  self->shown = beyond >= 0.0f ? moved : wanted;
}
DETIP_NATIVE(sub_825E0010, AvatarList__UpdateDisplay);

// uiXuiIngameAvatarListRegisterClasses(): AvatarList over XuiScene and AvatarList_List over XuiList registered with
// XUI.
void uiXuiIngameAvatarListRegisterClasses() {
  const uiXuiClassRegistration_s listClasses[] = {
      {u"AvatarList", u"XuiScene", AvatarList__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_avatarListClass},
      {u"AvatarList_List", u"XuiList", AvatarList_List__CreateInstance, JournalVillageGossipList__DestroyInstance, &g_avatarListListClass},
  };
  RegisterClasses(listClasses);
}
DETIP_NATIVE(sub_825E0130, uiXuiIngameAvatarListRegisterClasses);

}  // namespace detip::native::ui
