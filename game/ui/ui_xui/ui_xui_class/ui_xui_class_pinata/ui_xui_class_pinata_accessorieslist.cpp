// ui_xui_class_pinata_accessorieslist, native: XuiClassPinataAccessoriesList, the hyper list of a pinata's accessories.

#include "core/native.h"

#include <algorithm>
#include "core/native_alloc.h"
#include "game/ds/ds_list2.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_lists.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_lists_pending.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kAidTextSize = 128;
constexpr uint32_t kImageAidSize = 8;
constexpr uint32_t kHtmlIconSize = 8;
constexpr int32_t kLinkTag = 1;

}  // namespace

// XuiClassPinataAccessoriesList::scalar_deleting_dtor(this, flags): its accessories destroyed, then the XuiClassList_c
// part (its items freed), and the list freed when bit 0 of flags is set. Returns this.
void* XuiClassPinataAccessoriesList__scalar_deleting_dtor(void* instance, uint32_t flags) {
  uiXuiAccessoriesList_s* self = static_cast<uiXuiAccessoriesList_s*>(instance);
  self->hyper.list.vtable = &XuiClassPinataAccessoriesListGetFuncs()->list;
  ds::dsList2Destruct(&self->accessories);
  ds::dsList_s* items = self->hyper.list.items;
  self->count = 0;
  self->hyper.list.vtable = XuiClassList_cGetFuncs();
  gl::glMemFree(items);
  self->hyper.list.items = nullptr;
  if ((flags & 1) != 0) {
    gl::glMemFree(self);
  }
  return self;
}
DETIP_NATIVE(sub_825B6F68, XuiClassPinataAccessoriesList__scalar_deleting_dtor);

// XuiClassPinataAccessoriesList::_MeInitHyperListUnit(this, unit, item, index): accessory `index` shown in the item:
// its value as the "value_colon" text and its tag's image; the unit's first link points at the tag. Returns 1.
uint32_t XuiClassPinataAccessoriesList___MeInitHyperListUnit(void* instance, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t index) {
  uiXuiAccessoriesList_s* self = static_cast<uiXuiAccessoriesList_s*>(instance);
  char aid[kAidTextSize];
  uint8_t imageId[kImageAidSize];
  char16_t* buffer = uiTextBuffer();
  buffer[0] = 0;
  const uiXuiAccessoriesListEntry_s* accessory = reinterpret_cast<const uiXuiAccessoriesListEntry_s*>(self->accessories.base + self->accessories.blockSize * index);
  game::gameAssetRefGetAidString("avatarinfo_loctext", aid);
  // Stage 1 inlines uiLocTextArgListInit (a 20 byte list of 4 byte blocks, 3 at a time).
  uiLocTextArgList_s* args = uiLocTextArgListInit();
  gl::glStringUnicodePrintf(buffer, kUiTextBufferSize, u"%d", accessory->value);
  const int32_t length = xapi::lstrlenW(buffer);
  uiLocTextArgListAddTextArg(args, buffer, static_cast<uint32_t>(length + 1));
  const char16_t* text = uiLocTextPinataGetParsedText(aid, "avatarinfo", "value_colon", args);
  uiXuiHtmlText_s* html = uiXuiHtmlTextCreate();
  item->slots[0].text = html;
  uiTextExpandIconTokens(html, text, 0, 0, kHtmlIconSize, 0);
  uiLocTextArgListRelease(args);
  const int32_t tag = accessory->tag;
  uiGameGetImageFromTag(tag, imageId);
  uiXuiClassListItemSetImage(item, 0, imageId);
  uiXuiHyperListLink_s& link = unit->links[0];
  link.data = tag;
  link.kind = kLinkTag;
  link.shown = 1;
  link.gameId.key = 0xFF;
  link.gameId.id = 0;
  link.gameId.unknown_03 = 0;
  link.gameId.save = 0;
  unit->linkCount = std::max(unit->linkCount, 1u);
  return 1;
}
DETIP_NATIVE(sub_825B6FD8, XuiClassPinataAccessoriesList___MeInitHyperListUnit);

namespace {

// The accessories shown.
int32_t GetItemCount(void* self) {
  return static_cast<int32_t>(static_cast<uiXuiAccessoriesList_s*>(self)->count);
}

}  // namespace

// vtbl_XuiClassPinataAccessoriesList (0x8214A6D0): the hyper list's with the shared journal list message map
// (sub_825BF250), its deleting destructor, the item count (the guest shares FrontendSearchListItems::GetItemCount,
// which reads the count after the list; a local one reads this list's) and its unit fill.
const uiXuiHyperListFuncs_s* XuiClassPinataAccessoriesListGetFuncs() {
  static const uiXuiHyperListFuncs_s* const table = [] {
    uiXuiHyperListFuncs_s* funcs = New<uiXuiHyperListFuncs_s>();
    *funcs = *XuiClassPinataHyperList_cGetFuncs();
    funcs->list.impl.dispatchMessageMap = Ingame_Journal_LeaderboardMenu_List__DispatchMessageMap;
    funcs->list.deletingDestructor = XuiClassPinataAccessoriesList__scalar_deleting_dtor;
    funcs->list.getItemCount = GetItemCount;
    funcs->initHyperListUnit = XuiClassPinataAccessoriesList___MeInitHyperListUnit;
    return funcs;
  }();
  return table;
}

}  // namespace detip::native::ui
