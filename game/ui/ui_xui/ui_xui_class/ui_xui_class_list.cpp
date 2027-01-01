// ui_xui_class_list, native: XuiClassList_c, the game's list control: its items (uiXuiListItem_s blocks in a dsList_s,
// up to four images each), their image loading and purging, and the XDK list helpers stage 1 inlined.

#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/asset/asset.h"
#include "game/db/db.h"
#include "game/ds/ds_list.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_module_pending.h"

namespace detip::native::ui {

namespace {

constexpr float kNoSelection = -1.0f;  // 0xBF800000 at 0x820F5ABC
constexpr int32_t kPurgeFrames = 30;
constexpr uint32_t kItemCountAll = 0;
constexpr uint32_t kItemCountChecked = 2;
constexpr uint32_t kKeyLeftShoulder = 22534;   // VK_PAD_LSHOULDER and VK_PAD_RSHOULDER, which the list eats
constexpr uint32_t kKeyRightShoulder = 22535;
constexpr uint32_t kDiscardAll = 5;

const uiXuiListFuncs_s* Funcs(const uiXuiList_s* self) {
  return self->vtable;
}

// Item `index` of the list (no range check, as inlined).
uiXuiListItem_s* Item(const uiXuiList_s* self, uint32_t index) {
  const ds::dsList_s* items = self->items;
  return reinterpret_cast<uiXuiListItem_s*>(items->base + items->blockSize * index);
}

}  // namespace

// XuiClassList_c::XuiClassList_c(this): an empty list: no selection value (-1) and room for 10 items. Returns this.
uiXuiList_s* XuiClassList_c__XuiClassList_c(uiXuiList_s* self) {
  self->handle = 0;
  self->vtable = XuiClassList_cGetFuncs();
  self->selectionValue = kNoSelection;
  self->inserting = 0;
  self->keepsShoulders = 0;
  self->locked = 0;
  self->items = ds::dsListAllocX(static_cast<int32_t>(sizeof(uiXuiListItem_s)), 10);
  return self;
}
DETIP_NATIVE(sub_82291B60, XuiClassList_c__XuiClassList_c);

// XuiClassList_c::GetWantFocus(this): 1 when the list is shown and has items, else 0.
int32_t XuiClassList_c__GetWantFocus(void* instance) {
  uiXuiList_s* self = static_cast<uiXuiList_s*>(instance);
  if (uiXuiElementIsShown(self->handle) == 0) {
    return 0;
  }
  return static_cast<int32_t>(self->items->listSize) > 0 ? 1 : 0;
}
DETIP_NATIVE(sub_82291BD0, XuiClassList_c__GetWantFocus);

// XuiClassList_c::_MeOnGhouliesTick(this, msg): every item with a control has its images loaded; the images of the
// others are purged after 30 frames. Then, unless the scenes are active, the list's own tick.
int32_t XuiClassList_c___MeOnGhouliesTick(uiXuiList_s* self, const uiXuiGameMessage_s* msg) {
  const int32_t count = Funcs(self)->getItemCount(self);
  for (int32_t index = 0; index < count; ++index) {
    const uint32_t itemIndex = static_cast<uint32_t>(index);
    uiXuiListItem_s* item = Item(self, itemIndex);
    if (CXuiList__GetItemControl(self->handle, index) != 0) {
      uiXuiListItem_s* shown = Item(self, itemIndex);
      for (uiXuiListItemSlot_s& slot : shown->slots) {
        uiXuiListImage_s* image = slot.image;
        if (image != nullptr) {
          meLoadImageItem(image);
        }
      }
      continue;
    }
    for (uiXuiListItemSlot_s& slot : item->slots) {
      uiXuiListImage_s* image = slot.image;
      if (image == nullptr) {
        continue;
      }
      void* data = image->data;
      if (data == nullptr) {
        continue;
      }
      const int32_t timer = image->timer;
      if (timer == 0) {
        image->timer = kPurgeFrames;
      } else if (timer > 0) {
        image->timer = timer - 1;
      }
      if (image->timer != 0) {
        continue;
      }
      const uint32_t kind = image->kind;
      if (kind < 3) {
        if (kind == kXuiListImageAsset) {
          asset::assetManCloseUnitX(asset::meFindUnitByData(data));
        } else if (kind == kXuiListImageLabel) {
          db::dbTextureReleaseDbTexture(static_cast<db::dbTexture_s*>(data));
          render::Release(image->texture);
          image->texture = render::TextureId{};
        } else {
          db::dbTextureReleaseDbTexture(static_cast<db::dbTexture_s*>(data));
        }
        image->data = nullptr;
      }
      image->uses = 0;
      image->url[0] = 0;
      image->loaded = 0;
      image->timer = 0;
    }
  }
  if (msg->active == 0) {
    Funcs(self)->onTick(self);
  }
  return kXuiOk;
}
DETIP_NATIVE(sub_82291C20, XuiClassList_c___MeOnGhouliesTick);

// XuiClassList_c::GetSelectedItem(this): the selected item when the selection's control is valid and shown, else null.
uiXuiListItem_s* XuiClassList_c__GetSelectedItem(uiXuiList_s* self) {
  uiXuiHandle control = 0;
  const int32_t selection = XuiContainerGetCurSelItem(self->handle, &control);
  if (selection == -1) {
    return nullptr;
  }
  if (uiXuiHandleIsValid(control) == 0 || uiXuiElementIsShown(control) == 0) {
    return nullptr;
  }
  return Item(self, static_cast<uint32_t>(selection));
}
DETIP_NATIVE(sub_82291DA0, XuiClassList_c__GetSelectedItem);

// XuiClassList_c::_MeOnGetSourceDataImage(this, data, handled): the url of the item's image `index` (null without an
// image). Handled, S_OK.
int32_t XuiClassList_c___MeOnGetSourceDataImage(void* instance, uiXuiSourceData_s* data, uint32_t* handled) {
  uiXuiList_s* self = static_cast<uiXuiList_s*>(instance);
  uiXuiListItem_s* item = Item(self, static_cast<uint32_t>(data->item));
  uiXuiListImage_s* image = item->slots[data->index].image;
  data->image = image != nullptr ? image->url : nullptr;
  *handled = 1;
  return kXuiOk;
}
DETIP_NATIVE(sub_82291E28, XuiClassList_c___MeOnGetSourceDataImage);

// XuiClassList_c::_MeOnInsertItems(this, data): `data[1]` items asked for from index `data[0]` on: each one the list
// fills is inserted at its place (the items after it moved up), the others are killed. The selection goes to the
// first item, or none when the list is empty. S_OK.
int32_t XuiClassList_c___MeOnInsertItems(uiXuiList_s* self, const int32_t* data) {
  uiXuiListItem_s item;
  const int32_t first = data[0];
  const int32_t end = data[1] + first;
  uint32_t at = static_cast<uint32_t>(first);
  uint32_t after = at + 1;
  for (int32_t index = first; index < end; ++index) {
    item.check = 0;
    item.enable = 1;
    item.unknown_28 = 0;
    std::memset(item.slots, 0, sizeof(item.slots));
    if (Funcs(self)->initListItem(self, static_cast<uint32_t>(index), &item) == 0) {
      uiXuiClassListItemKill(&item);
      continue;
    }
    const uint32_t countBefore = self->items->listSize;
    uint8_t* block = static_cast<uint8_t*>(ds::dsListInsert(&self->items));
    if (at != countBefore) {
      ds::dsList_s* list = self->items;
      const uint32_t blockSize = list->blockSize;
      uint8_t* blocks = list->base;
      block = blocks + blockSize * at;
      std::memmove(block + blockSize, block, static_cast<size_t>((list->top - blocks) - after * blockSize));
    }
    if (block != reinterpret_cast<uint8_t*>(&item)) {
      std::memcpy(block, &item, sizeof(uiXuiListItem_s));
    }
    ++at;
    ++after;
  }
  const int32_t hasItems = static_cast<int32_t>(self->items->listSize) > 0 ? 0 : -1;
  XuiContainerSetCurSel(self->handle, hasItems);
  return kXuiOk;
}
DETIP_NATIVE(sub_82291E78, XuiClassList_c___MeOnInsertItems);

// XuiClassList_c::_MeOnDeleteItems(this, data): `data[1]` items deleted from index `data[0]` on (each told to the
// list and killed, the items after it moved down). An emptied list loses its selection; the list's resources are
// discarded, and when the renderer is idle its unused textures are freed and its fonts restarted. S_OK.
int32_t XuiClassList_c___MeOnDeleteItems(uiXuiList_s* self, const int32_t* data) {
  int32_t index = data[0];
  const int32_t end = data[1] + index;
  for (; index < end; ++index) {
    // Every pass deletes the block at the first index, as the items after it moved down.
    uiXuiListItem_s* block = Item(self, static_cast<uint32_t>(data[0]));
    Funcs(self)->killListItem(self, static_cast<uint32_t>(index), block);
    uiXuiClassListItemKill(block);
    ds::dsList_s* list = self->items;
    const uint32_t blockSize = list->blockSize;
    uint8_t* last = list->top - blockSize;
    uint8_t* at = reinterpret_cast<uint8_t*>(block);
    if (at < last) {
      std::memmove(at, at + blockSize, static_cast<size_t>(last - at));
    }
    --list->listSize;
    list->top -= list->blockSize;
  }
  if (self->items->listSize == 0) {
    XuiContainerSetCurSel(self->handle, -1);
  }
  const uiXuiHandle handle = self->handle;
  if (handle != 0) {
    uiXuiMessage_s msg;
    uint32_t discard[4];
    uiXuiMessageDiscardResources(&msg, discard, kDiscardAll);
    uiXuiBroadcastMessage(handle, &msg);
  }
  uiXuiRenderDeviceResetIfIdle();
  if (uiXuiFontRenderIsIdle() != 0) {
    uiXuiFreeUnusedTextures();
    uiXuiFontRenderAttemptRestart();
  }
  return kXuiOk;
}
DETIP_NATIVE(sub_82291FC8, XuiClassList_c___MeOnDeleteItems);

// XuiMessageGetCurSel(msg, data): an XM_GET_CURSEL message with its 8 bytes of data.
void XuiMessageGetCurSel(uiXuiMessage_s* msg, int32_t* data) {
  uiXuiMessageInit(msg, kXmGetCurSel);
  uiXuiMessageExtra(msg, data, 8);
}
DETIP_NATIVE(sub_82292400, XuiMessageGetCurSel);

// CXuiList::GetItemControl(hObj, iItem): the control showing item `iItem`, through an XM_GET_ITEMCONTROL.
uiXuiHandle CXuiList__GetItemControl(uiXuiHandle object, int32_t item) {
  uiXuiMessage_s msg;
  int32_t data[2] = {};
  XuiContainerGetItemControl(&msg, data, item);
  uiXuiSendMessage(object, &msg);
  return static_cast<uiXuiHandle>(data[1]);
}
DETIP_NATIVE(sub_82292438, CXuiList__GetItemControl);

// XuiContainerGetItemControl(msg, data, iItem): an XM_GET_ITEMCONTROL message with its 8 bytes of data.
void XuiContainerGetItemControl(uiXuiMessage_s* msg, int32_t* data, int32_t item) {
  uiXuiMessageInit(msg, kXmGetItemControl);
  uiXuiMessageExtra(msg, data, 8);
  data[0] = item;
}
DETIP_NATIVE(sub_82292480, XuiContainerGetItemControl);

namespace {

// The list's handling of a notification: a check change kept on its item and passed on, a selection change of this
// list while it is not changing it itself passed on with both items. Marks the message handled except when the
// selection change is passed on.
int32_t OnNotify(uiXuiList_s* self, uiXuiMessage_s* msg) {
  const uiXuiNotify_s* data = static_cast<const uiXuiNotify_s*>(msg->data.get());
  if (data->action == kXuiNotifyCheck) {
    const uiXuiNotifyCheck_s* check = static_cast<const uiXuiNotifyCheck_s*>(data->extra.get());
    Item(self, static_cast<uint32_t>(check->item))->check = check->check;
    Funcs(self)->onCheckChanged(self, static_cast<uint32_t>(check->item));
    msg->handled = 1;
    return 0;
  }
  if (data->action != kXuiNotifySelChanged) {
    return 0;
  }
  const uiXuiNotifySelChanged_s* change = static_cast<const uiXuiNotifySelChanged_s*>(data->extra.get());
  bool passOn = data->source == self->handle && self->inserting == 0 && self->locked == 0;
  const int32_t item = passOn ? change->item : -1;
  passOn = passOn && item != -1;
  const int32_t old = passOn ? change->old : -1;
  passOn = passOn && old != -1;
  if (passOn && static_cast<int32_t>(self->items->listSize) > 0) {
    uiXuiListItem_s* itemBlock = Item(self, static_cast<uint32_t>(item));
    uiXuiListItem_s* oldBlock = Item(self, static_cast<uint32_t>(old));
    Funcs(self)->onItemNavigate(self, itemBlock, item, oldBlock, old);
    return 0;
  }
  msg->handled = 1;
  return 0;
}

}  // namespace

// XuiClassList_c::DispatchMessageMap(this, msg): the list's messages: init (the items inserted and the first selected)
// and destroy (every item deleted), an item's source text (with the selection value) and image, inserts and deletes,
// the item, enabled and checked counts, notifications, the current selection and focus, the render, the shoulder keys
// (eaten unless the list keeps them) and the game's tick, keys and messages. Returns what the image source, insert,
// delete or tick handlers return, else 0.
int32_t XuiClassList_c__DispatchMessageMap(void* instance, uiXuiMessage_s* msg) {
  uiXuiList_s* self = static_cast<uiXuiList_s*>(instance);
  const uiXuiListFuncs_s* funcs = Funcs(self);
  const uint32_t id = msg->id;
  switch (id) {
    case kXmInit: {
      funcs->onInit(self);
      const int32_t count = funcs->getItemCount(self);
      if (count > 0) {
        self->inserting = 1;
        XuiListInsertItems(self->handle, 0, count);
        self->inserting = 0;
        XuiContainerSetCurSel(self->handle, 0);
      }
      return 0;
    }
    case kXmDestroy: {
      funcs->onDestroy(self);
      const int32_t count = static_cast<int32_t>(self->items->listSize);
      if (count > 0) {
        XuiListDeleteItems(self->handle, 0, count);
      }
      return 0;
    }
    case kXmGetSourceText: {
      uiXuiSourceData_s* data = static_cast<uiXuiSourceData_s*>(msg->data.get());
      uiXuiListItem_s* item = Item(self, static_cast<uint32_t>(data->item));
      data->text = item->slots[data->index].text.get();
      msg->handled = 1;
      data->value = self->selectionValue;
      return 0;
    }
    case kXmGetSourceImage:
      return funcs->getSourceImage(self, static_cast<uiXuiSourceData_s*>(msg->data.get()), &msg->handled);
    case kXmInsertItems:
      return XuiClassList_c___MeOnInsertItems(self, static_cast<const int32_t*>(msg->data.get()));
    case kXmDeleteItems:
      return XuiClassList_c___MeOnDeleteItems(self, static_cast<const int32_t*>(msg->data.get()));
    case kXmGetItemCountAll: {
      int32_t* data = static_cast<int32_t*>(msg->data.get());
      if (data[0] == static_cast<int32_t>(kItemCountAll)) {
        data[1] = static_cast<int32_t>(self->items->listSize);
        msg->handled = 1;
        return 0;
      }
      if (data[0] != static_cast<int32_t>(kItemCountChecked)) {
        return 0;
      }
      const int32_t count = static_cast<int32_t>(self->items->listSize);
      uint32_t checked = 0;
      for (int32_t index = 0; index < count; ++index) {
        if (Item(self, static_cast<uint32_t>(index))->check != 0) {
          ++checked;
        }
      }
      data[1] = static_cast<int32_t>(checked);
      msg->handled = 1;
      return 0;
    }
    case kXmGetItemEnable:
    case kXmGetItemCheck: {
      int32_t* data = static_cast<int32_t*>(msg->data.get());
      const uiXuiListItem_s* item = Item(self, static_cast<uint32_t>(data[0]));
      data[1] = static_cast<int32_t>(id == kXmGetItemEnable ? item->enable : item->check);
      msg->handled = 1;
      return 0;
    }
    case kXmNotify:
      return OnNotify(self, msg);
    case kXmSetCurSel: {
      const int32_t* data = static_cast<const int32_t*>(msg->data.get());
      if (self->locked != 0 || uiXuiControlIsEnabled(self->handle) == 0) {
        msg->handled = 1;
        return 0;
      }
      if (self->inserting != 0) {
        return 0;
      }
      const int32_t selection = data[0];
      if (selection == -1) {
        return 0;
      }
      const int32_t taken = funcs->onSetCurrentSelection(self, static_cast<uint32_t>(selection));
      msg->handled = taken == 0 ? 1u : 0u;
      return 0;
    }
    case kXmGetFocusable: {
      uint32_t* data = static_cast<uint32_t*>(msg->data.get());
      data[0] = static_cast<uint32_t>(funcs->getWantFocus(self));
      msg->handled = 1;
      return 0;
    }
    case kXmSetFocus:
      funcs->onSetFocus(self, *static_cast<const uint32_t*>(msg->data.get()));
      return 0;
    case kXmKillFocus: {
      const uint32_t other = *static_cast<const uint32_t*>(msg->data.get());
      funcs->onKillFocus(self, other);
      uiXuiHandle parent = 0;
      uiXuiElementGetParent(self->handle, &parent);
      uiXuiScene_s* scene = XuiClass_Scene__GetObjectFromHandle(parent);
      msg->handled = scene->vtable->onKillFocus(scene, other);
      return 0;
    }
    case kXmRender:
      funcs->onRender(self);
      return 0;
    case kXmKeyDown: {
      if (self->keepsShoulders != 0) {
        return 0;
      }
      const uint32_t key = *static_cast<const uint32_t*>(msg->data.get());
      if (key < kKeyLeftShoulder || key > kKeyRightShoulder) {
        return 0;
      }
      msg->handled = 1;
      return 0;
    }
    case kXuiGameTick:
      return XuiClassList_c___MeOnGhouliesTick(self, reinterpret_cast<const uiXuiGameMessage_s*>(msg));
    case kXuiGameKeyDown:
    case kXuiGameKeyUp: {
      uiXuiGameMessage_s* game = reinterpret_cast<uiXuiGameMessage_s*>(msg);
      if (game->active == 0 && game->result == 0) {
        const uiXuiGameKey_s* key = static_cast<const uiXuiGameKey_s*>(msg->data.get());
        if (id == kXuiGameKeyDown) {
          game->result = funcs->onKeyDown(self, key->key, key->user);
        } else {
          game->result = funcs->onKeyUp(self, key->key, key->user);
        }
      }
      return 0;
    }
    case kXuiGameMessage:
      funcs->onNotify(self, reinterpret_cast<uiXuiGameMessage_s*>(msg)->gameMsg);
      return 0;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_822914F0, XuiClassList_c__DispatchMessageMap);

namespace {

void NullList(void*) {}
void NullGameMessage(void*, obj::objMsg_s*) {}
int32_t ZeroAnswer(void*) {
  return 0;
}
int32_t ZeroWord(void*, uint32_t) {
  return 0;
}
int32_t OneWord(void*, uint32_t) {
  return 1;
}
uint32_t ZeroKey(void*, uint32_t, uint32_t) {
  return 0;
}
int32_t ZeroItem(void*, uint32_t, uiXuiListItem_s*) {
  return 0;
}
void NullNavigate(void*, uiXuiListItem_s*, int32_t, uiXuiListItem_s*, int32_t) {}

// XuiClassList_c's deleting destructor (0x82603D38, named HistoryAnimal_List_Events::ScalarDeletingDestructor in the
// IDB, not in stage 1): the list's vtable back, its items list freed and cleared, the list freed when asked.
void* DeletingDestructorSlot(void* instance, uint32_t flags) {
  uiXuiList_s* self = static_cast<uiXuiList_s*>(instance);
  self->vtable = XuiClassList_cGetFuncs();
  gl::glMemFree(self->items);
  self->items = nullptr;
  if ((flags & 1) != 0) {
    gl::glMemFree(self);
  }
  return self;
}

}  // namespace

const uiXuiListFuncs_s* XuiClassList_cGetFuncs() {
  static const uiXuiListFuncs_s* const table = [] {
    uiXuiListFuncs_s* funcs = New<uiXuiListFuncs_s>();
    funcs->impl.objectProc = CXuiElementImplBase__ObjectProc;
    funcs->impl.dispatchMessageMap = XuiClassList_c__DispatchMessageMap;
    funcs->onInit = NullList;
    funcs->onDestroy = NullList;
    funcs->onTick = NullList;
    funcs->onNotify = NullGameMessage;
    funcs->slot18 = NullList;
    funcs->slot1C = NullList;
    funcs->getSourceImage = XuiClassList_c___MeOnGetSourceDataImage;
    funcs->deletingDestructor = DeletingDestructorSlot;
    funcs->initListItem = ZeroItem;
    funcs->killListItem = ZeroItem;
    funcs->getItemCount = ZeroAnswer;
    funcs->onCheckChanged = ZeroWord;
    funcs->onItemNavigate = NullNavigate;
    funcs->onSetCurrentSelection = OneWord;
    funcs->onRender = NullList;
    funcs->onKeyDown = ZeroKey;
    funcs->onKeyUp = ZeroKey;
    funcs->getWantFocus = XuiClassList_c__GetWantFocus;
    funcs->onSetFocus = ZeroWord;
    funcs->onKillFocus = ZeroWord;
    return funcs;
  }();
  return table;
}

}  // namespace detip::native::ui
