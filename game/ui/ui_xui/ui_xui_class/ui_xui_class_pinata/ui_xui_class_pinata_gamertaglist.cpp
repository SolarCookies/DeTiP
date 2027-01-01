// ui_xui_class_pinata_gamertaglist, native: XuiClassPinataGamertagList, a list of gamer tags (48 byte entries) over
// XuiClassList_c, filled from a friends or players enumeration.

#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/ds/ds_list2.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/live/live_types.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_lists.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_lists_pending.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kHtmlIconSize = 8;

uiXuiGamertagListEntry_s* Entry(uiXuiBlockList_s* self, uint32_t index) {
  return reinterpret_cast<uiXuiGamertagListEntry_s*>(self->entries.base + self->entries.blockSize * index);
}

}  // namespace

// XuiClassPinataGamertagList::vector_deleting_dtor(this, flags): its entries destroyed, then the XuiClassList_c part
// (its items freed), and the list freed when bit 0 of flags is set. Returns this.
void* XuiClassPinataGamertagList__vector_deleting_dtor(void* instance, uint32_t flags) {
  uiXuiBlockList_s* self = static_cast<uiXuiBlockList_s*>(instance);
  self->list.vtable = XuiClassPinataGamertagListGetFuncs();
  ds::dsList2Destruct(&self->entries);
  ds::dsList_s* items = self->list.items;
  self->count = 0;
  self->list.vtable = XuiClassList_cGetFuncs();
  gl::glMemFree(items);
  self->list.items = nullptr;
  if ((flags & 1) != 0) {
    gl::glMemFree(self);
  }
  return self;
}
DETIP_NATIVE(sub_825BCD60, XuiClassPinataGamertagList__vector_deleting_dtor);

// XuiClassPinataGamertagList::InitListItem(this, index, item): entry `index`'s gamer tag as the item's html text.
// Returns 1.
int32_t XuiClassPinataGamertagList__InitListItem(void* instance, uint32_t index, uiXuiListItem_s* item) {
  uiXuiBlockList_s* self = static_cast<uiXuiBlockList_s*>(instance);
  const uiXuiGamertagListEntry_s* entry = Entry(self, index);
  uiXuiHtmlText_s* html = uiXuiHtmlTextCreate();
  item->slots[0].text = html;
  uiTextExpandIconTokens(html, entry->gamertag, 0, 0, kHtmlIconSize, 0);
  return 1;
}
DETIP_NATIVE(sub_825BCDD0, XuiClassPinataGamertagList__InitListItem);

// XuiClassPinataGamertagList::GetSelectedGamertag(this): the selected entry, null without a selection.
uiXuiGamertagListEntry_s* XuiClassPinataGamertagList__GetSelectedGamertag(uiXuiBlockList_s* self) {
  const int32_t selection = XuiContainerGetCurSel(self->list.handle);
  if (selection < 0) {
    return nullptr;
  }
  return Entry(self, static_cast<uint32_t>(selection));
}
DETIP_NATIVE(sub_825BD008, XuiClassPinataGamertagList__GetSelectedGamertag);

// XuiClassPinataGamertagList::PopulateList(this, friends): the list emptied, then an entry per friend of the friends
// list (their xuid and gamertag, and whether it is the user's own entry, when the list includes the user), and the
// items inserted. The guest reads the list's words in place (+0x4 the count, +0xC the properties, +0x38 the records);
// natively the list's own fields, whose offsets differ in the 64 bit layout.
void XuiClassPinataGamertagList__PopulateList(uiXuiBlockList_s* self, const live::liveFriendsListInst_s* friends) {
  const int32_t items = static_cast<int32_t>(self->list.items->listSize);
  if (items > 0) {
    XuiListDeleteItems(self->list.handle, 0, items);
  }
  self->count = 0;
  self->entries.top = self->entries.base;
  self->entries.listSize = 0;
  self->count = friends->numOfFriends;
  const live::liveFriend_s* record = friends->friends;
  for (int32_t index = 0; index < static_cast<int32_t>(self->count); ++index, ++record) {
    // Stage 1 inlines dsList2Insert.
    uiXuiGamertagListEntry_s* entry = static_cast<uiXuiGamertagListEntry_s*>(ds::dsList2Insert(&self->entries));
    const uint64_t recordXuid = record->xuid;
    uint32_t isUser = 0;
    if ((friends->properties & live::kFriendsListIncludeMyself) != 0) {
      uint64_t xuid = 0;
      if (platform::online::liveUserGroupGetMember(friends->userIndex) != 0) {
        xuid = platform::online::liveUserGroupGetUserXuid(friends->userIndex);
      }
      isUser = xuid == recordXuid ? 1u : 0u;
    }
    entry->isUser = isUser;
    entry->xuid = recordXuid;
    gl::glStringUnicodeConvertAnsi2Unicode(entry->gamertag, record->gamertag, kGamertagListChars);
  }
  if (static_cast<int32_t>(self->count) > 0) {
    self->list.inserting = 1;
    XuiListInsertItems(self->list.handle, 0, static_cast<int32_t>(self->count));
    self->list.inserting = 0;
  }
}
DETIP_NATIVE(sub_825BCE50, XuiClassPinataGamertagList__PopulateList);

// vtbl_XuiClassPinataGamertagList (0x8214AD70): the competition list's table (the same slots) with the gamer tag
// list's deleting destructor and item fill.
const uiXuiListFuncs_s* XuiClassPinataGamertagListGetFuncs() {
  static const uiXuiListFuncs_s* const table = [] {
    uiXuiListFuncs_s* funcs = New<uiXuiListFuncs_s>();
    *funcs = *XuiClassPinataCompetitionListGetFuncs();
    funcs->deletingDestructor = XuiClassPinataGamertagList__vector_deleting_dtor;
    funcs->initListItem = XuiClassPinataGamertagList__InitListItem;
    return funcs;
  }();
  return table;
}

}  // namespace detip::native::ui
