// ui_xui_class_basiclist, native: XuiClassBasicList_c, the game's simple list control, and the XDK list and container
// message helpers stage 1 inlined, which build their messages and send them through the UI service.

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_module_pending.h"

namespace detip::native::ui {

namespace {

// The scene class XuiClass_Scene::_MeEnsureXuiClass_Scene looks up once (0x83A5608C) and its base (0x83A56088).
uiXuiClass_s* g_sceneClass = nullptr;
uiXuiClass_s* g_sceneBaseClass = nullptr;

const uiXuiBasicListFuncs_s* Funcs(const uiXuiBasicList_s* self) {
  return self->vtable;
}

constexpr uint32_t kXmSetItemCheckId = 2020;  // XM_SET_ITEM_CHECK, data: {the item, checked}

}  // namespace

uiXuiClass_s* XuiClass_SceneClass() {
  return g_sceneClass;
}

uiXuiClass_s* XuiClass_SceneBaseClass() {
  return g_sceneBaseClass;
}

// XuiClassBasicList_c::scalar_deleting_dtor(this, flags): the base vtable back, the list freed when bit 0 of flags is
// set. Returns this.
void* XuiClassBasicList_c__scalar_deleting_dtor(void* instance, uint32_t flags) {
  uiXuiBasicList_s* self = static_cast<uiXuiBasicList_s*>(instance);
  self->vtable = XuiClassBasicList_cGetFuncs();
  if ((flags & 1) != 0) {
    gl::glMemFree(self);
  }
  return self;
}
DETIP_NATIVE(sub_8228E8F8, XuiClassBasicList_c__scalar_deleting_dtor);

// XuiClassBasicList_c::GetWantFocus(this): 1 when the list is shown and has items, else 0.
int32_t XuiClassBasicList_c__GetWantFocus(void* instance) {
  uiXuiBasicList_s* self = static_cast<uiXuiBasicList_s*>(instance);
  if (uiXuiElementIsShown(self->handle) == 0) {
    return 0;
  }
  return Funcs(self)->getItemCount(self) > 0 ? 1 : 0;
}
DETIP_NATIVE(sub_8228E948, XuiClassBasicList_c__GetWantFocus);

// XuiClassBasicList_c::_MeOnGetSourceDataImage(this, data, handled): the list's image path for an item; handled when
// it gave one. Always S_OK.
int32_t XuiClassBasicList_c___MeOnGetSourceDataImage(void* instance, uiXuiSourceData_s* data, uint32_t* handled) {
  uiXuiBasicList_s* self = static_cast<uiXuiBasicList_s*>(instance);
  if (Funcs(self)->getImagePath(self, &data->image, static_cast<uint32_t>(data->item), static_cast<uint32_t>(data->index)) != 0) {
    *handled = 1;
  }
  return kXuiOk;
}
DETIP_NATIVE(sub_8228E9A8, XuiClassBasicList_c___MeOnGetSourceDataImage);

// CXuiElementImplBase::ObjectProc(this, msg): the object's message map on the message. Every class's vtable starts
// with uiXuiImplFuncs_s.
int32_t CXuiElementImplBase__ObjectProc(void* self, uiXuiMessage_s* msg) {
  const uiXuiImplFuncs_s* funcs = static_cast<uiXuiElementImpl_s*>(self)->vtable;
  return funcs->dispatchMessageMap(self, msg);
}
DETIP_NATIVE(sub_8228EA08, CXuiElementImplBase__ObjectProc);

// XuiListInsertItems(hObj, iAt, cItems): an XM_INSERT_ITEMS sent to the list. The send's result.
int32_t XuiListInsertItems(uiXuiHandle object, int32_t at, int32_t count) {
  uiXuiMessage_s msg;
  int32_t data[2];
  XuiMessageInsertItems(&msg, data, at, count);
  return uiXuiSendMessage(object, &msg);
}
DETIP_NATIVE(sub_8228EA18, XuiListInsertItems);

// XuiMessageInsertItems(msg, data, iAt, cItems): an XM_INSERT_ITEMS message with its 8 bytes of data.
void XuiMessageInsertItems(uiXuiMessage_s* msg, int32_t* data, int32_t at, int32_t count) {
  uiXuiMessageInit(msg, kXmInsertItems);
  uiXuiMessageExtra(msg, data, 8);
  data[0] = at;
  data[1] = count;
}
DETIP_NATIVE(sub_8228EA60, XuiMessageInsertItems);

// XuiListDeleteItems(hObj, iAt, cItems): an XM_DELETE_ITEMS sent to the list. The send's result.
int32_t XuiListDeleteItems(uiXuiHandle object, int32_t at, int32_t count) {
  uiXuiMessage_s msg;
  int32_t data[2];
  XuiMessageDeleteItems(&msg, data, at, count);
  return uiXuiSendMessage(object, &msg);
}
DETIP_NATIVE(sub_8228EAA0, XuiListDeleteItems);

// XuiMessageDeleteItems(msg, data, iAt, cItems): an XM_DELETE_ITEMS message with its 8 bytes of data.
void XuiMessageDeleteItems(uiXuiMessage_s* msg, int32_t* data, int32_t at, int32_t count) {
  uiXuiMessageInit(msg, kXmDeleteItems);
  uiXuiMessageExtra(msg, data, 8);
  data[0] = at;
  data[1] = count;
}
DETIP_NATIVE(sub_8228EAE8, XuiMessageDeleteItems);

// XuiClass_Scene::_MeEnsureXuiClass_Scene(): the scene class and its base looked up by name on the first call.
void XuiClass_Scene___MeEnsureXuiClass_Scene() {
  if (g_sceneClass == nullptr) {
    g_sceneClass = uiXuiFindClass(u"XuiClass_Scene");
    g_sceneBaseClass = uiXuiFindClass(u"XuiScene");
  }
}
DETIP_NATIVE(sub_8228EB28, XuiClass_Scene___MeEnsureXuiClass_Scene);

// XuiMessageGetShowstate(msg, data): an XM_GET_SHOWSTATE message with its 4 bytes of data.
void XuiMessageGetShowstate(uiXuiMessage_s* msg, uint32_t* data) {
  uiXuiMessageInit(msg, kXmGetShowstate);
  uiXuiMessageExtra(msg, data, 4);
}
DETIP_NATIVE(sub_8228EB80, XuiMessageGetShowstate);

// XuiContainerGetCurSel(hObj): the container's current selection, through an XM_GET_CURSEL.
int32_t XuiContainerGetCurSel(uiXuiHandle object) {
  uiXuiMessage_s msg;
  int32_t data[2] = {};
  XuiMessageGetCurSel(&msg, data);
  uiXuiSendMessage(object, &msg);
  return data[0];
}
DETIP_NATIVE(sub_8228EBB8, XuiContainerGetCurSel);

// XuiContainerSetCurSel(hObj, iSel): an XM_SET_CURSEL sent to the container. The send's result.
int32_t XuiContainerSetCurSel(uiXuiHandle object, int32_t selection) {
  uiXuiMessage_s msg;
  int32_t data[2];
  XuiMessageSetCurSel(&msg, data, selection);
  return uiXuiSendMessage(object, &msg);
}
DETIP_NATIVE(sub_8228EC00, XuiContainerSetCurSel);

// XuiMessageSetItemEnable(msg, data, iItem, bEnable): an XM_SET_ITEM_ENABLE message with its 8 bytes of data.
void XuiMessageSetItemEnable(uiXuiMessage_s* msg, int32_t* data, int32_t item, int32_t enable) {
  uiXuiMessageInit(msg, kXmSetItemEnable);
  uiXuiMessageExtra(msg, data, 8);
  data[0] = item;
  data[1] = enable;
}
DETIP_NATIVE(sub_82292360, XuiMessageSetItemEnable);

// XuiMessageGetItemEnable(msg, data, iItem): an XM_GET_ITEM_ENABLE message with its 8 bytes of data, the answer
// cleared.
void XuiMessageGetItemEnable(uiXuiMessage_s* msg, int32_t* data, int32_t item) {
  uiXuiMessageInit(msg, kXmGetItemEnable);
  uiXuiMessageExtra(msg, data, 8);
  data[0] = item;
  data[1] = 0;
}
DETIP_NATIVE(sub_822922C8, XuiMessageGetItemEnable);

// XuiMessageGetItemCheck(msg, data, iItem): an XM_GET_ITEM_CHECK message with its 8 bytes of data, the answer cleared.
void XuiMessageGetItemCheck(uiXuiMessage_s* msg, int32_t* data, int32_t item) {
  uiXuiMessageInit(msg, kXmGetItemCheck);
  uiXuiMessageExtra(msg, data, 8);
  data[0] = item;
  data[1] = 0;
}
DETIP_NATIVE(sub_822921A8, XuiMessageGetItemCheck);

// XuiMessageSetItemCheck(msg, data, iItem, bCheck): an XM_SET_ITEM_CHECK message with its 8 bytes of data.
void XuiMessageSetItemCheck(uiXuiMessage_s* msg, int32_t* data, int32_t item, int32_t check) {
  uiXuiMessageInit(msg, kXmSetItemCheckId);
  uiXuiMessageExtra(msg, data, 8);
  data[0] = item;
  data[1] = check;
}
DETIP_NATIVE(sub_82292240, XuiMessageSetItemCheck);

// XuiListIsItemEnabled(hObj, iItem): whether the list's item is enabled, through an XM_GET_ITEM_ENABLE.
int32_t XuiListIsItemEnabled(uiXuiHandle list, int32_t item) {
  uiXuiMessage_s msg;
  int32_t data[2];
  XuiMessageGetItemEnable(&msg, data, item);
  uiXuiSendMessage(list, &msg);
  return data[1];
}
DETIP_NATIVE(sub_82292280, XuiListIsItemEnabled);

// XuiListSetItemEnable(hObj, iItem, bEnable): an XM_SET_ITEM_ENABLE sent to the list. The send's result.
int32_t XuiListSetItemEnable(uiXuiHandle list, int32_t item, int32_t enable) {
  uiXuiMessage_s msg;
  int32_t data[2];
  XuiMessageSetItemEnable(&msg, data, item, enable);
  return uiXuiSendMessage(list, &msg);
}
DETIP_NATIVE(sub_82292318, XuiListSetItemEnable);

// XuiListIsItemChecked(hObj, iItem): whether the list's item is checked, through an XM_GET_ITEM_CHECK.
int32_t XuiListIsItemChecked(uiXuiHandle list, int32_t item) {
  uiXuiMessage_s msg;
  int32_t data[2];
  XuiMessageGetItemCheck(&msg, data, item);
  uiXuiSendMessage(list, &msg);
  return data[1];
}
DETIP_NATIVE(sub_82292160, XuiListIsItemChecked);

// XuiListSetItemCheck(hObj, iItem, bCheck): an XM_SET_ITEM_CHECK sent to the list. The send's result.
int32_t XuiListSetItemCheck(uiXuiHandle list, int32_t item, int32_t check) {
  uiXuiMessage_s msg;
  int32_t data[2];
  XuiMessageSetItemCheck(&msg, data, item, check);
  return uiXuiSendMessage(list, &msg);
}
DETIP_NATIVE(sub_822921F8, XuiListSetItemCheck);

// XuiContainerGetCurSel(hObj, pItem): the container's current selection, and its item control into pItem when asked.
int32_t XuiContainerGetCurSelItem(uiXuiHandle object, uiXuiHandle* item) {
  uiXuiMessage_s msg;
  int32_t data[2] = {};
  XuiMessageGetCurSel(&msg, data);
  uiXuiSendMessage(object, &msg);
  if (item != nullptr) {
    *item = static_cast<uiXuiHandle>(data[1]);
  }
  return data[0];
}
DETIP_NATIVE(sub_822923A0, XuiContainerGetCurSelItem);

// XuiClassBasicList_c::DispatchMessageMap(this, msg): the list's messages routed to its handlers: init and destroy
// (selecting the first item, or deleting every item), inserts and deletes keeping the selection in range, the source
// text and image, the item count, a selection change notification, the current selection and focus, the render and
// the game's tick, keys and messages. Returns what the image source returns, else 0.
int32_t XuiClassBasicList_c__DispatchMessageMap(void* instance, uiXuiMessage_s* msg) {
  uiXuiBasicList_s* self = static_cast<uiXuiBasicList_s*>(instance);
  const uiXuiBasicListFuncs_s* funcs = Funcs(self);
  const uint32_t id = msg->id;
  const uiXuiHandle handle = self->handle;
  switch (id) {
    case kXmInit:
      funcs->onInit(self);
      if (funcs->getItemCount(self) > 0) {
        XuiContainerSetCurSel(self->handle, 0);
      }
      return 0;
    case kXmDestroy: {
      funcs->onDestroy(self);
      const int32_t count = funcs->getItemCount(self);
      if (count > 0) {
        XuiListDeleteItems(self->handle, 0, count);
      }
      return 0;
    }
    case kXmInsertItems:
      if (!(funcs->getItemCount(self) > 0)) {
        XuiContainerSetCurSel(self->handle, -1);
        return 0;
      }
      if (XuiContainerGetCurSel(self->handle) == -1) {
        XuiContainerSetCurSel(self->handle, 0);
      }
      return 0;
    case kXmDeleteItems: {
      if (funcs->getItemCount(self) == 0) {
        XuiContainerSetCurSel(self->handle, -1);
        return 0;
      }
      const int32_t selection = XuiContainerGetCurSel(self->handle);
      if (selection < funcs->getItemCount(self)) {
        return 0;
      }
      const int32_t last = funcs->getItemCount(self) - 1;
      XuiContainerSetCurSel(self->handle, last);
      return 0;
    }
    case kXmGetSourceText: {
      uiXuiSourceData_s* data = static_cast<uiXuiSourceData_s*>(msg->data.get());
      if (funcs->getSourceText(self, &data->text, static_cast<uint32_t>(data->item), static_cast<uint32_t>(data->index)) != 0) {
        msg->handled = 1;
      }
      return 0;
    }
    case kXmGetSourceImage:
      return funcs->getSourceImage(self, static_cast<uiXuiSourceData_s*>(msg->data.get()), &msg->handled);
    case kXmGetItemCountAll: {
      int32_t* data = static_cast<int32_t*>(msg->data.get());
      if (data[0] == 0) {
        data[1] = funcs->getItemCount(self);
        msg->handled = 1;
      }
      return 0;
    }
    case kXmNotify: {
      const uiXuiNotify_s* data = static_cast<const uiXuiNotify_s*>(msg->data.get());
      if (data->action != kXuiNotifySelChanged) {
        return 0;
      }
      const uiXuiNotifySelChanged_s* change = static_cast<const uiXuiNotifySelChanged_s*>(data->extra.get());
      if (data->source != handle || self->locked != 0) {
        return 0;
      }
      const int32_t item = change->item;
      if (item == -1) {
        return 0;
      }
      const int32_t old = change->old;
      if (old == -1) {
        return 0;
      }
      funcs->onSelectionChanged(self, item, old);
      return 0;
    }
    case kXmSetCurSel: {
      const int32_t* data = static_cast<const int32_t*>(msg->data.get());
      if (self->locked != 0) {
        msg->handled = 1;
        return 0;
      }
      const int32_t selection = data[0];
      if (selection != -1) {
        funcs->onSetCurSel(self, static_cast<uint32_t>(selection));
      }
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
    case kXuiGameTick:
      if (reinterpret_cast<const uiXuiGameMessage_s*>(msg)->active == 0) {
        funcs->onTick(self);
      }
      return 0;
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
DETIP_NATIVE(sub_8228E3E0, XuiClassBasicList_c__DispatchMessageMap);

namespace {

void NullList(void*) {}
void NullGameMessage(void*, obj::objMsg_s*) {}
int32_t ZeroAnswer(void*) {
  return 0;
}
void NullSelection(void*, int32_t, int32_t) {}
int32_t NullWord(void*, uint32_t) {
  return 0;
}
uint32_t ZeroKey(void*, uint32_t, uint32_t) {
  return 0;
}
int32_t ZeroSourceText(void*, Ptr<const void>*, uint32_t, uint32_t) {
  return 0;
}
int32_t ZeroImagePath(void*, Ptr<const char16_t>*, uint32_t, uint32_t) {
  return 0;
}

}  // namespace

const uiXuiBasicListFuncs_s* XuiClassBasicList_cGetFuncs() {
  static const uiXuiBasicListFuncs_s* const table = [] {
    uiXuiBasicListFuncs_s* funcs = New<uiXuiBasicListFuncs_s>();
    funcs->impl.objectProc = CXuiElementImplBase__ObjectProc;
    funcs->impl.dispatchMessageMap = XuiClassBasicList_c__DispatchMessageMap;
    funcs->onInit = NullList;
    funcs->onDestroy = NullList;
    funcs->onTick = NullList;
    funcs->onNotify = NullGameMessage;
    funcs->slot18 = NullList;
    funcs->slot1C = NullList;
    funcs->getSourceImage = XuiClassBasicList_c___MeOnGetSourceDataImage;
    funcs->deletingDestructor = XuiClassBasicList_c__scalar_deleting_dtor;
    funcs->getItemCount = ZeroAnswer;
    funcs->onSelectionChanged = NullSelection;
    funcs->onSetCurSel = NullWord;
    funcs->onRender = NullList;
    funcs->onKeyDown = ZeroKey;
    funcs->onKeyUp = ZeroKey;
    funcs->getWantFocus = XuiClassBasicList_c__GetWantFocus;
    funcs->onSetFocus = NullWord;
    funcs->onKillFocus = NullWord;
    funcs->getSourceText = ZeroSourceText;
    funcs->getImagePath = ZeroImagePath;
    return funcs;
  }();
  return table;
}

}  // namespace detip::native::ui
