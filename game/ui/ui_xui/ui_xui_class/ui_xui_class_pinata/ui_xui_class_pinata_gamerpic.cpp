// ui_xui_class_pinata_gamerpic, native: XuiClassPinataGamerPic, a player's gamer picture with its tool icon, and the
// copy of the XDK's CXuiControl::AttachVisual the link placed beside it.

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_views.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_views_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert_types.h"
#include "game/ui/ui_xui/ui_xui_module_pending.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kSceneAlertsBar = 127;    // the alerts bar's scene id, whose handle list the field is read through
constexpr uint32_t kNoHandle = 0xFFFFFFFFu;

}  // namespace

// The alerts bar's award subject line (name proposed: XuiClassPinataGamerPic___MeGetAlertsBarField)(): the object of
// the first handle of the alerts bar's handle list in the XUI system's handle manager, read as an IngameAlertsBar, and
// its +628; null without one. The original reads the bar's field without checking the bar; natively a missing bar
// gives null.
IngameAlertSubjectLine_s* XuiClassPinataGamerPic___MeGetAlertsBarField() {
  uiXuiHandleManager_s* manager = uiSystemInstGetXuiSystem()->handleManager;
  const uiXuiHandleList_s* holder = manager->lists[kSceneAlertsBar];
  if (holder == nullptr) {
    return nullptr;
  }
  const ds::dsList_s* list = holder->list;
  uint32_t handle = kNoHandle;
  if (list != nullptr && list->listSize > 0) {
    handle = reinterpret_cast<const uiXuiHandleNode_s*>(list->base.get())->handle;
  }
  if (handle == kNoHandle) {
    return nullptr;
  }
  const uint32_t object = uiXuiHandleManagerGetObj(manager, handle);
  IngameAlertsBar_s* bar = IngameAlertsBar__GetObjectFromHandle(object);
  if (bar == nullptr) {
    return nullptr;
  }
  return bar->subjectLineOnBar;
}
DETIP_NATIVE(sub_825BC380, XuiClassPinataGamerPic___MeGetAlertsBarField);

// CXuiControl::AttachVisual(control): the control element of the handle at `control` attaches its visual. Its result,
// or kXuiNoElement when the handle is not a control.
int32_t CXuiControl__AttachVisual(const uiXuiHandle* control) {
  const uiXuiHandle handle = *control;
  if (handle == 0) {
    return kXuiNoElement;
  }
  const uiXuiClass_s* controlClass = uiXuiControlClass();
  if (controlClass == nullptr) {
    return kXuiNoElement;
  }
  const uiXuiHandle element = uiXuiDynamicCast(handle, controlClass);
  if (element == 0) {
    return kXuiNoElement;
  }
  void* object = nullptr;
  if (uiXuiObjectFromHandle(element, &object) < 0) {
    return kXuiNoElement;
  }
  if (object == nullptr) {
    return kXuiNoElement;
  }
  return uiXuiControlAttachVisual(element);
}
DETIP_NATIVE(sub_825BC408, CXuiControl__AttachVisual);

// XuiClassPinataGamerPic::DispatchMessageMap(this, msg): XM_INIT attaches the visual and hides its tool icon; the
// source image query answers with the picture's brush when it has one (the block's +20). S_OK.
int32_t XuiClassPinataGamerPic__DispatchMessageMap(void* instance, uiXuiMessage_s* msg) {
  uiXuiGamerPic_s* self = static_cast<uiXuiGamerPic_s*>(instance);
  const uint32_t id = msg->id;
  if (id == kXmInit) {
    uiXuiHandle visual = 0;
    CXuiControl__AttachVisual(&self->impl.handle);
    uiXuiControlGetVisual(self->impl.handle, &visual);
    uiXuiElementGetChildById(visual, u"tool", &self->tool);
    XuiElementSetShow(self->tool, 0);
  } else if (id == kXmGetSourceImage) {
    const uiXuiHandle brush = self->brush;
    if (brush != 0) {
      static_cast<uiXuiSourceData_s*>(msg->data.get())->brush = brush;
      msg->handled = 1;
    }
  }
  return kXuiOk;
}
DETIP_NATIVE(sub_825BC490, XuiClassPinataGamerPic__DispatchMessageMap);

// XuiClassPinataGamerPic::vector_deleting_dtor(this, flags): the picture destroyed, and freed when bit 0 of flags is
// set. Returns this.
void* XuiClassPinataGamerPic__vector_deleting_dtor(void* instance, uint32_t flags) {
  uiXuiGamerPic_s* self = static_cast<uiXuiGamerPic_s*>(instance);
  self->impl.vtable = &XuiClassPinataGamerPicGetFuncs()->impl;
  XuiClassPinataGamerPic__dtor(self);
  if ((flags & 1) != 0) {
    gl::glMemFree(self);
  }
  return self;
}
DETIP_NATIVE(sub_825BC528, XuiClassPinataGamerPic__vector_deleting_dtor);

// XuiClassPinataGamerPic::dtor(this): its texture released and its brush let go.
void XuiClassPinataGamerPic__dtor(uiXuiGamerPic_s* self) {
  const render::TextureId texture = self->texture;
  if (texture != render::TextureId{}) {
    render::Release(texture);
    self->texture = render::TextureId{};
  }
  const uiXuiHandle brush = self->brush;
  if (brush != 0) {
    uiXuiDestroyBrush(brush);
    self->brush = 0;
  }
}
DETIP_NATIVE(sub_825BC588, XuiClassPinataGamerPic__dtor);

const uiXuiElementFuncs_s* XuiClassPinataGamerPicGetFuncs() {
  static const uiXuiElementFuncs_s* const table = [] {
    uiXuiElementFuncs_s* funcs = New<uiXuiElementFuncs_s>();
    funcs->impl.objectProc = CXuiElementImplBase__ObjectProc;
    funcs->impl.dispatchMessageMap = XuiClassPinataGamerPic__DispatchMessageMap;
    funcs->deletingDestructor = XuiClassPinataGamerPic__vector_deleting_dtor;
    return funcs;
  }();
  return table;
}

}  // namespace detip::native::ui
