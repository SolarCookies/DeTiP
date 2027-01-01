// ui_xui_class_pinata_competitionlist, native: XuiClassPinataCompetitionList, a list of competition entries (36 bytes
// each) over XuiClassList_c.

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/ds/ds_list2.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_lists.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_lists_pending.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kHtmlIconSize = 8;

}  // namespace

// XuiClassPinataCompetitionList::scalar_deleting_dtor(this, flags): its entries destroyed, then the XuiClassList_c
// part (its items freed), and the list freed when bit 0 of flags is set. Returns this.
void* XuiClassPinataCompetitionList__scalar_deleting_dtor(void* instance, uint32_t flags) {
  uiXuiBlockList_s* self = static_cast<uiXuiBlockList_s*>(instance);
  self->list.vtable = XuiClassPinataCompetitionListGetFuncs();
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
DETIP_NATIVE(sub_825BB938, XuiClassPinataCompetitionList__scalar_deleting_dtor);

// XuiClassPinataCompetitionList::InitListItem(this, index, item): entry `index`'s name as the item's html text. Returns
// 1.
int32_t XuiClassPinataCompetitionList__InitListItem(void* instance, uint32_t index, uiXuiListItem_s* item) {
  uiXuiBlockList_s* self = static_cast<uiXuiBlockList_s*>(instance);
  const uiXuiCompetitionListEntry_s* entry = reinterpret_cast<const uiXuiCompetitionListEntry_s*>(self->entries.base + self->entries.blockSize * index);
  uiXuiHtmlText_s* html = uiXuiHtmlTextCreate();
  item->slots[0].text = html;
  uiTextExpandIconTokens(html, entry->name, 0, 0, kHtmlIconSize, 0);
  return 1;
}
DETIP_NATIVE(sub_825BB9A8, XuiClassPinataCompetitionList__InitListItem);

namespace {

void NullList(void*) {}
int32_t ZeroWord(void*, uint32_t) {
  return 0;
}
int32_t OneWord(void*, uint32_t) {
  return 1;
}
int32_t ZeroItem(void*, uint32_t, uiXuiListItem_s*) {
  return 0;
}
uint32_t ZeroKey(void*, uint32_t, uint32_t) {
  return 0;
}
void NullNavigate(void*, uiXuiListItem_s*, int32_t, uiXuiListItem_s*, int32_t) {}

// The entries shown.
int32_t GetItemCount(void* self) {
  return static_cast<int32_t>(static_cast<uiXuiBlockList_s*>(self)->count);
}

}  // namespace

// vtbl_XuiClassPinataCompetitionList (0x8214AAD8): XuiClassList_c's with the hyper list's message map, the deleting
// destructor, the item fill and the item count (the guest shares ExperienceBarBead::GetCentreX, which reads the word
// after the entries; a local one reads this list's count). The other slots do nothing (nullsub_1, rex_Null) or answer
// 1 (ReturnOne).
const uiXuiListFuncs_s* XuiClassPinataCompetitionListGetFuncs() {
  static const uiXuiListFuncs_s* const table = [] {
    uiXuiListFuncs_s* funcs = New<uiXuiListFuncs_s>();
    *funcs = *XuiClassList_cGetFuncs();
    funcs->impl.dispatchMessageMap = XuiClassPinataHyperList_c__DispatchMessageMap;
    funcs->onInit = NullList;
    funcs->onDestroy = NullList;
    funcs->onTick = NullList;
    funcs->deletingDestructor = XuiClassPinataCompetitionList__scalar_deleting_dtor;
    funcs->initListItem = XuiClassPinataCompetitionList__InitListItem;
    funcs->killListItem = ZeroItem;
    funcs->getItemCount = GetItemCount;
    funcs->onCheckChanged = ZeroWord;
    funcs->onItemNavigate = NullNavigate;
    funcs->onSetCurrentSelection = OneWord;
    funcs->onRender = NullList;
    funcs->onKeyDown = ZeroKey;
    funcs->onKeyUp = ZeroKey;
    funcs->onSetFocus = ZeroWord;
    funcs->onKillFocus = ZeroWord;
    return funcs;
  }();
  return table;
}

}  // namespace detip::native::ui
